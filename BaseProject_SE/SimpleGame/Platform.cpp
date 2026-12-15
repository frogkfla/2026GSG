#include "Platform.h"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <climits>
#include <system_error>
#include <ctime>
#include <filesystem>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#elif defined(__APPLE__)
#include <mach-o/dyld.h>
#else
#include <unistd.h>
#endif

namespace Platform
{
    std::string ExecutablePathUtf8()
    {
#if defined(_WIN32)
        std::wstring wide(32768, L'\0');
        const DWORD size = GetModuleFileNameW(NULL, &wide[0], static_cast<DWORD>(wide.size()));
        if (size == 0 || size >= wide.size()) return std::string();
        wide.resize(size);
        if (wide.empty()) return std::string();
        const int bytes = WideCharToMultiByte(CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()), NULL, 0, NULL, NULL);
        std::string result(static_cast<std::size_t>(bytes), '\0');
        if (bytes > 0) WideCharToMultiByte(CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()), &result[0], bytes, NULL, NULL);
        return result;
#elif defined(__APPLE__)
        uint32_t size = 0;
        _NSGetExecutablePath(NULL, &size);
        std::string result(size, '\0');
        if (_NSGetExecutablePath(&result[0], &size) != 0) return std::string();
        result.resize(std::char_traits<char>::length(result.c_str()));
        return std::filesystem::weakly_canonical(std::filesystem::u8path(result)).u8string();
#else
        std::vector<char> path(4096, '\0');
        const ssize_t size = readlink("/proc/self/exe", &path[0], path.size() - 1);
        if (size <= 0) return std::string();
        return std::string(path.data(), static_cast<std::size_t>(size));
#endif
    }

    std::string ExecutableDirectoryUtf8()
    {
        const std::string path = ExecutablePathUtf8();
        return path.empty() ? std::string() : std::filesystem::u8path(path).parent_path().u8string();
    }

    std::string UtcTimestamp()
    {
        const std::time_t now = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
        std::tm utc = {};
#if defined(_WIN32)
        gmtime_s(&utc, &now);
#else
        gmtime_r(&now, &utc);
#endif
        char value[32] = {};
        std::strftime(value, sizeof(value), "%Y-%m-%dT%H:%M:%SZ", &utc);
        return value;
    }

    bool AtomicReplaceFile(const std::string& sourceUtf8, const std::string& destinationUtf8)
    {
#if defined(_WIN32)
        const std::wstring source = std::filesystem::u8path(sourceUtf8).wstring();
        const std::wstring destination = std::filesystem::u8path(destinationUtf8).wstring();
        // The monitoring snapshot is replaced atomically and is regenerated
        // regularly. Avoid forcing a disk flush on the game thread.
        return MoveFileExW(source.c_str(), destination.c_str(), MOVEFILE_REPLACE_EXISTING) != 0;
#else
        std::error_code error;
        std::filesystem::rename(std::filesystem::u8path(sourceUtf8), std::filesystem::u8path(destinationUtf8), error);
        return !error;
#endif
    }

    std::vector<std::uint32_t> WideToCodepoints(const std::wstring& value)
    {
        std::vector<std::uint32_t> result;
        for (std::size_t i = 0; i < value.size(); ++i)
        {
            std::uint32_t cp = static_cast<std::uint32_t>(value[i]);
#if WCHAR_MAX <= 0xFFFF
            if (cp >= 0xD800 && cp <= 0xDBFF && i + 1 < value.size())
            {
                const std::uint32_t low = static_cast<std::uint32_t>(value[i + 1]);
                if (low >= 0xDC00 && low <= 0xDFFF)
                {
                    cp = 0x10000 + ((cp - 0xD800) << 10) + (low - 0xDC00);
                    ++i;
                }
            }
#endif
            result.push_back(cp);
        }
        return result;
    }

    std::string WideToUtf8(const std::wstring& value)
    {
        const std::vector<std::uint32_t> codepoints = WideToCodepoints(value);
        std::string utf8;
        for (std::size_t i = 0; i < codepoints.size(); ++i)
        {
            const std::uint32_t cp = codepoints[i];
            if (cp <= 0x7F) utf8.push_back(static_cast<char>(cp));
            else if (cp <= 0x7FF)
            {
                utf8.push_back(static_cast<char>(0xC0 | (cp >> 6)));
                utf8.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
            }
            else if (cp <= 0xFFFF)
            {
                utf8.push_back(static_cast<char>(0xE0 | (cp >> 12)));
                utf8.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
                utf8.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
            }
            else
            {
                utf8.push_back(static_cast<char>(0xF0 | (cp >> 18)));
                utf8.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
                utf8.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
                utf8.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
            }
        }
        return utf8;
    }
}
