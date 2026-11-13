#pragma once
#include <string>
#include <vector>
#include <cstdint>

namespace Platform
{
    std::string ExecutablePathUtf8();
    std::string ExecutableDirectoryUtf8();
    std::string UtcTimestamp();
    bool AtomicReplaceFile(const std::string& sourceUtf8, const std::string& destinationUtf8);
    std::string WideToUtf8(const std::wstring& value);
    std::vector<std::uint32_t> WideToCodepoints(const std::wstring& value);
}
