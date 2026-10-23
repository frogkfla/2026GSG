#include "stdafx.h"
#include <windows.h>
#include <gdiplus.h>
#undef DrawText
#include "Renderer.h"
#include <vector>
#include <algorithm>
#include <cmath>
#include <cstring>

#pragma comment(lib, "Gdiplus.lib")

namespace
{
    const int kTextureSize = 64;
    const int kSpriteWidth = 24;
    const int kSpriteHeight = 32;
    const int kSpriteFrames = 4;

    unsigned char ClampColor(int value)
    {
        return static_cast<unsigned char>(value < 0 ? 0 : (value > 255 ? 255 : value));
    }
}

Renderer::Renderer(int windowSizeX, int windowSizeY)
{
    Initialize(windowSizeX, windowSizeY);
}

Renderer::~Renderer()
{
    if (m_VBORect != 0) glDeleteBuffers(1, &m_VBORect);
    if (m_VBOEllipse != 0) glDeleteBuffers(1, &m_VBOEllipse);
    if (m_VBOAtlasTiles != 0) glDeleteBuffers(1, &m_VBOAtlasTiles);
    if (m_SolidRectShader != 0) glDeleteProgram(m_SolidRectShader);
    if (m_MaterialShader != 0) glDeleteProgram(m_MaterialShader);
    if (m_PostProcessShader != 0) glDeleteProgram(m_PostProcessShader);
    if (m_RenderTarget != 0) glDeleteFramebuffers(1, &m_RenderTarget);
    if (m_SceneTexture != 0) glDeleteTextures(1, &m_SceneTexture);
    if (m_SceneDepth != 0) glDeleteRenderbuffers(1, &m_SceneDepth);
    glDeleteTextures(5, m_MaterialTextures);
    if (m_SpriteAtlas != 0) glDeleteTextures(1, &m_SpriteAtlas);
    if (m_TerrainAtlas != 0) glDeleteTextures(1, &m_TerrainAtlas);
    if (m_CharacterAtlas != 0) glDeleteTextures(1, &m_CharacterAtlas);
    if (m_BackdropTexture != 0) glDeleteTextures(1, &m_BackdropTexture);
    if (m_RootSlashTexture != 0) glDeleteTextures(1, &m_RootSlashTexture);
    if (m_TotoBurstTexture != 0) glDeleteTextures(1, &m_TotoBurstTexture);
    if (m_ThornChargeTexture != 0) glDeleteTextures(1, &m_ThornChargeTexture);
    if (m_PropAtlas != 0) glDeleteTextures(1, &m_PropAtlas);
    if (m_UiAtlas != 0) glDeleteTextures(1, &m_UiAtlas);
    if (m_ShadowTexture != 0) glDeleteTextures(1, &m_ShadowTexture);

    for (std::map<std::wstring, CachedTextTexture>::iterator it = m_TextTextures.begin(); it != m_TextTextures.end(); ++it)
        if (it->second.texture != 0) glDeleteTextures(1, &it->second.texture);
    if (m_GdiPlusToken != 0) Gdiplus::GdiplusShutdown(static_cast<ULONG_PTR>(m_GdiPlusToken));
}

void Renderer::Initialize(int windowSizeX, int windowSizeY)
{
    m_WindowSizeX = windowSizeX > 0 ? static_cast<unsigned int>(windowSizeX) : 1;
    m_WindowSizeY = windowSizeY > 0 ? static_cast<unsigned int>(windowSizeY) : 1;

    Gdiplus::GdiplusStartupInput gdiplusStartupInput;
    ULONG_PTR gdiplusToken = 0;
    if (Gdiplus::GdiplusStartup(&gdiplusToken, &gdiplusStartupInput, NULL) == Gdiplus::Ok)
        m_GdiPlusToken = static_cast<unsigned long long>(gdiplusToken);
    else
        std::cerr << "GDI+ startup failed; image assets cannot be loaded." << std::endl;

    m_SolidRectShader = CompileShaders("SolidRect.vs", "SolidRect.fs");
    m_MaterialShader = CompileShaders("Material.vs", "Material.fs");
    m_PostProcessShader = CompileShaders("PostProcess.vs", "PostProcess.fs");
    CreateVertexBufferObjects();
    CreateEllipseBuffer();
    int atlasWidth = 0, atlasHeight = 0;
    // Keep the previous drawing API available while callers migrate to the image atlases.
    CreateMaterialTextures();
    CreateSpriteAtlas();
    LoadImageTexture(L"WastelandTiles.png", &m_TerrainAtlas, &atlasWidth, &atlasHeight);
    LoadImageTexture(L"CharacterSprites.png", &m_CharacterAtlas, &m_CharacterAtlasWidth, &m_CharacterAtlasHeight);
    LoadImageTexture(L"WastelandBackdrop.png", &m_BackdropTexture, &atlasWidth, &atlasHeight);
    LoadImageTexture(L"RootSlash.png", &m_RootSlashTexture, &atlasWidth, &atlasHeight);
    LoadImageTexture(L"TotoSoilBurst.png", &m_TotoBurstTexture, &atlasWidth, &atlasHeight);
    LoadImageTexture(L"ThornCharge.png", &m_ThornChargeTexture, &atlasWidth, &atlasHeight);
    LoadImageTexture(L"FrontierProps.png", &m_PropAtlas, &atlasWidth, &atlasHeight);
    LoadImageTexture(L"FantasyPanel.png", &m_UiAtlas, &atlasWidth, &atlasHeight);
    CreateShadowTexture();
    CreateRenderTarget();

    m_Initialized = m_SolidRectShader != 0 && m_MaterialShader != 0 &&
        m_PostProcessShader != 0 && m_VBORect != 0 && m_RenderTarget != 0 &&
        m_TerrainAtlas != 0 && m_CharacterAtlas != 0 && m_PropAtlas != 0 && m_UiAtlas != 0 &&
        m_BackdropTexture != 0 && m_RootSlashTexture != 0 && m_TotoBurstTexture != 0 && m_ThornChargeTexture != 0;
    if (!m_Initialized)
        std::cerr << "Renderer initialization incomplete. Some shaders or framebuffer resources are unavailable." << std::endl;
}

bool Renderer::IsInitialized()
{
    return m_Initialized;
}

void Renderer::Resize(int windowSizeX, int windowSizeY)
{
    if (windowSizeX <= 0 || windowSizeY <= 0 ||
        (windowSizeX == static_cast<int>(m_WindowSizeX) && windowSizeY == static_cast<int>(m_WindowSizeY)))
        return;

    m_WindowSizeX = static_cast<unsigned int>(windowSizeX);
    m_WindowSizeY = static_cast<unsigned int>(windowSizeY);
    CreateRenderTarget();
}

void Renderer::BeginFrame(float clearR, float clearG, float clearB)
{
    m_SceneLights.clear();
    glBindFramebuffer(GL_FRAMEBUFFER, m_RenderTarget);
    glViewport(0, 0, m_WindowSizeX, m_WindowSizeY);
    glClearColor(clearR, clearG, clearB, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
}

void Renderer::Present(float timeSeconds)
{
    if (m_RenderTarget == 0 || m_PostProcessShader == 0)
        return;

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, m_WindowSizeX, m_WindowSizeY);
    glDisable(GL_BLEND);
    glUseProgram(m_PostProcessShader);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, m_SceneTexture);
    glUniform1i(glGetUniformLocation(m_PostProcessShader, "u_Scene"), 0);
    glUniform2f(glGetUniformLocation(m_PostProcessShader, "u_Resolution"),
        static_cast<float>(m_WindowSizeX), static_cast<float>(m_WindowSizeY));
    glUniform1f(glGetUniformLocation(m_PostProcessShader, "u_Time"), timeSeconds);
    const int lightCount = static_cast<int>(std::min<size_t>(m_SceneLights.size(), 8));
    float lightData[8 * 4] = {};
    float lightColors[8 * 3] = {};
    for (int i = 0; i < lightCount; ++i)
    {
        const SceneLight& light = m_SceneLights[i];
        lightData[i * 4 + 0] = 0.5f + light.x / static_cast<float>(m_WindowSizeX);
        lightData[i * 4 + 1] = 0.5f + light.y / static_cast<float>(m_WindowSizeY);
        lightData[i * 4 + 2] = light.radius;
        lightData[i * 4 + 3] = light.intensity;
        lightColors[i * 3 + 0] = light.r;
        lightColors[i * 3 + 1] = light.g;
        lightColors[i * 3 + 2] = light.b;
    }
    glUniform1i(glGetUniformLocation(m_PostProcessShader, "u_LightCount"), lightCount);
    glUniform4fv(glGetUniformLocation(m_PostProcessShader, "u_Lights[0]"), lightCount, lightData);
    glUniform3fv(glGetUniformLocation(m_PostProcessShader, "u_LightColors[0]"), lightCount, lightColors);

    const GLint position = glGetAttribLocation(m_PostProcessShader, "a_Position");
    const GLint uv = glGetAttribLocation(m_PostProcessShader, "a_UV");
    glBindBuffer(GL_ARRAY_BUFFER, m_VBORect);
    glEnableVertexAttribArray(static_cast<GLuint>(position));
    glEnableVertexAttribArray(static_cast<GLuint>(uv));
    glVertexAttribPointer(static_cast<GLuint>(position), 3, GL_FLOAT, GL_FALSE, sizeof(float) * 5, 0);
    glVertexAttribPointer(static_cast<GLuint>(uv), 2, GL_FLOAT, GL_FALSE, sizeof(float) * 5, reinterpret_cast<void*>(sizeof(float) * 3));
    glDrawArrays(GL_TRIANGLES, 0, 6);
    glDisableVertexAttribArray(static_cast<GLuint>(position));
    glDisableVertexAttribArray(static_cast<GLuint>(uv));
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindTexture(GL_TEXTURE_2D, 0);
    glUseProgram(0);
}

void Renderer::CreateVertexBufferObjects()
{
    const float quad[] = {
        -1.0f, -1.0f, 0.0f, 0.0f, 0.0f,
        -1.0f,  1.0f, 0.0f, 0.0f, 1.0f,
         1.0f,  1.0f, 0.0f, 1.0f, 1.0f,
        -1.0f, -1.0f, 0.0f, 0.0f, 0.0f,
         1.0f,  1.0f, 0.0f, 1.0f, 1.0f,
         1.0f, -1.0f, 0.0f, 1.0f, 0.0f
    };
    glGenBuffers(1, &m_VBORect);
    glBindBuffer(GL_ARRAY_BUFFER, m_VBORect);
    glBufferData(GL_ARRAY_BUFFER, sizeof(quad), quad, GL_STATIC_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

void Renderer::CreateEllipseBuffer()
{
    const int segments = 32;
    std::vector<float> vertices;
    vertices.reserve((segments + 2) * 5);
    const float center[] = { 0.0f, 0.0f, 0.0f, 0.5f, 0.5f };
    vertices.insert(vertices.end(), center, center + 5);
    for (int i = 0; i <= segments; ++i)
    {
        const float angle = 6.28318530718f * i / segments;
        const float x = std::cos(angle);
        const float y = std::sin(angle);
        vertices.push_back(x);
        vertices.push_back(y);
        vertices.push_back(0.0f);
        vertices.push_back((x + 1.0f) * 0.5f);
        vertices.push_back((y + 1.0f) * 0.5f);
    }
    glGenBuffers(1, &m_VBOEllipse);
    glBindBuffer(GL_ARRAY_BUFFER, m_VBOEllipse);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(vertices.size() * sizeof(float)), &vertices[0], GL_STATIC_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

std::string Renderer::ResolveShaderPath(const char* filename)
{
    std::vector<std::string> candidates;
    candidates.push_back(std::string("Shaders\\") + filename);
    candidates.push_back(std::string("SimpleGame\\Shaders\\") + filename);

    char modulePath[MAX_PATH] = {};
    const DWORD length = GetModuleFileNameA(NULL, modulePath, MAX_PATH);
    if (length > 0 && length < MAX_PATH)
    {
        std::string executableDirectory(modulePath, length);
        const size_t separator = executableDirectory.find_last_of("\\/");
        if (separator != std::string::npos)
            executableDirectory.resize(separator);

        const char* relativeDirectories[] = {
            "\\Shaders\\",
            "\\..\\Shaders\\",
            "\\..\\..\\Shaders\\",
            "\\..\\..\\SimpleGame\\Shaders\\",
            "\\..\\..\\..\\SimpleGame\\Shaders\\",
            "\\..\\..\\..\\..\\SimpleGame\\Shaders\\"
        };
        for (size_t i = 0; i < sizeof(relativeDirectories) / sizeof(relativeDirectories[0]); ++i)
            candidates.push_back(executableDirectory + relativeDirectories[i] + filename);
    }

    for (size_t i = 0; i < candidates.size(); ++i)
    {
        std::ifstream file(candidates[i].c_str(), std::ios::in | std::ios::binary);
        if (file.good()) return candidates[i];
    }

    std::cerr << "Shader file not found: " << filename << std::endl;
    for (size_t i = 0; i < candidates.size(); ++i)
        std::cerr << "  searched: " << candidates[i] << std::endl;
    return std::string();
}

bool Renderer::ReadFile(const char* filename, std::string* target)
{
    const std::string resolvedPath = ResolveShaderPath(filename);
    if (resolvedPath.empty()) return false;

    std::ifstream file(resolvedPath.c_str(), std::ios::in | std::ios::binary);
    if (!file)
    {
        std::cerr << "Shader file loading failed: " << resolvedPath << std::endl;
        return false;
    }
    target->assign((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    return true;
}

GLuint Renderer::CompileShaders(const char* filenameVS, const char* filenameFS)
{
    std::string vertexSource;
    std::string fragmentSource;
    if (!ReadFile(filenameVS, &vertexSource) || !ReadFile(filenameFS, &fragmentSource)) return 0;

    const GLuint program = glCreateProgram();
    if (program == 0)
    {
        std::cerr << "Error creating shader program" << std::endl;
        return 0;
    }

    const char* sources[] = { vertexSource.c_str(), fragmentSource.c_str() };
    const GLenum types[] = { GL_VERTEX_SHADER, GL_FRAGMENT_SHADER };
    GLuint shaders[2] = { 0, 0 };
    for (int i = 0; i < 2; ++i)
    {
        shaders[i] = glCreateShader(types[i]);
        glShaderSource(shaders[i], 1, &sources[i], NULL);
        glCompileShader(shaders[i]);
        GLint compiled = GL_FALSE;
        glGetShaderiv(shaders[i], GL_COMPILE_STATUS, &compiled);
        if (compiled != GL_TRUE)
        {
            char log[2048] = {};
            glGetShaderInfoLog(shaders[i], sizeof(log), NULL, log);
            std::cerr << "Shader compilation failed (" << (i == 0 ? filenameVS : filenameFS) << "): " << log << std::endl;
            if (shaders[0] != 0) glDeleteShader(shaders[0]);
            if (shaders[1] != 0) glDeleteShader(shaders[1]);
            glDeleteProgram(program);
            return 0;
        }
        glAttachShader(program, shaders[i]);
    }

    glLinkProgram(program);
    GLint linked = GL_FALSE;
    glGetProgramiv(program, GL_LINK_STATUS, &linked);
    glDeleteShader(shaders[0]);
    glDeleteShader(shaders[1]);
    if (linked != GL_TRUE)
    {
        char log[2048] = {};
        glGetProgramInfoLog(program, sizeof(log), NULL, log);
        std::cerr << "Shader program link failed: " << log << std::endl;
        glDeleteProgram(program);
        return 0;
    }
    std::cout << "Shader program ready: " << filenameVS << " + " << filenameFS << std::endl;
    return program;
}

bool Renderer::LoadImageTexture(const wchar_t* relativePath, GLuint* texture, int* width, int* height)
{
    if (m_GdiPlusToken == 0 || !texture) return false;
    wchar_t modulePath[MAX_PATH] = {};
    const DWORD length = GetModuleFileNameW(NULL, modulePath, MAX_PATH);
    if (length == 0 || length >= MAX_PATH) return false;
    std::wstring path(modulePath, length);
    const size_t separator = path.find_last_of(L"\\/");
    if (separator != std::wstring::npos) path.resize(separator);
    path += L"\\Assets\\";
    path += relativePath;

    Gdiplus::Bitmap bitmap(path.c_str(), FALSE);
    if (bitmap.GetLastStatus() != Gdiplus::Ok)
    {
        std::wcerr << L"Image asset loading failed: " << path << std::endl;
        return false;
    }

    const UINT imageWidth = bitmap.GetWidth();
    const UINT imageHeight = bitmap.GetHeight();
    Gdiplus::Rect rect(0, 0, imageWidth, imageHeight);
    Gdiplus::BitmapData data = {};
    if (bitmap.LockBits(&rect, Gdiplus::ImageLockModeRead, PixelFormat32bppARGB, &data) != Gdiplus::Ok)
    {
        std::wcerr << L"Image asset decoding failed: " << path << std::endl;
        return false;
    }

    std::vector<unsigned char> rgba(static_cast<size_t>(imageWidth) * imageHeight * 4);
    for (UINT y = 0; y < imageHeight; ++y)
    {
        const unsigned char* source = static_cast<const unsigned char*>(data.Scan0) + y * data.Stride;
        for (UINT x = 0; x < imageWidth; ++x)
        {
            const size_t sourceIndex = static_cast<size_t>(x) * 4;
            const size_t targetIndex = (static_cast<size_t>(y) * imageWidth + x) * 4;
            rgba[targetIndex + 0] = source[sourceIndex + 2];
            rgba[targetIndex + 1] = source[sourceIndex + 1];
            rgba[targetIndex + 2] = source[sourceIndex + 0];
            rgba[targetIndex + 3] = source[sourceIndex + 3];
        }
    }
    bitmap.UnlockBits(&data);

    glGenTextures(1, texture);
    glBindTexture(GL_TEXTURE_2D, *texture);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, imageWidth, imageHeight, 0, GL_RGBA, GL_UNSIGNED_BYTE, &rgba[0]);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D, 0);
    if (width) *width = static_cast<int>(imageWidth);
    if (height) *height = static_cast<int>(imageHeight);
    std::wcout << L"Image asset ready: " << relativePath << L" (" << imageWidth << L"x" << imageHeight << L")" << std::endl;
    return true;
}

void Renderer::CreateShadowTexture()
{
    const int width = 128, height = 64;
    std::vector<unsigned char> pixels(width * height * 4, 0);
    for (int y = 0; y < height; ++y)
    {
        for (int x = 0; x < width; ++x)
        {
            const float dx = (x + 0.5f - width * 0.5f) / (width * 0.5f);
            const float dy = (y + 0.5f - height * 0.5f) / (height * 0.5f);
            const float distance = dx * dx + dy * dy;
            const float alpha = distance < 1.0f ? std::exp(-distance * 3.2f) * (1.0f - distance) : 0.0f;
            const int index = (y * width + x) * 4;
            pixels[index + 0] = 12; pixels[index + 1] = 9; pixels[index + 2] = 8;
            pixels[index + 3] = static_cast<unsigned char>(alpha * 220.0f);
        }
    }
    glGenTextures(1, &m_ShadowTexture);
    glBindTexture(GL_TEXTURE_2D, m_ShadowTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, &pixels[0]);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D, 0);
}

void Renderer::CreateMaterialTextures()
{
    unsigned char pixels[kTextureSize * kTextureSize * 4];
    const int baseColors[5][3] = {
        { 126, 92, 61 }, { 151, 116, 75 }, { 73, 91, 48 }, { 91, 81, 65 }, { 38, 102, 116 }
    };

    glGenTextures(5, m_MaterialTextures);
    for (int material = 0; material < 5; ++material)
    {
        for (int y = 0; y < kTextureSize; ++y)
        {
            for (int x = 0; x < kTextureSize; ++x)
            {
                const float u = 6.28318530718f * x / kTextureSize;
                const float v = 6.28318530718f * y / kTextureSize;
                const float broadNoise = 0.65f * std::sin(u + 1.6f * std::cos(v * 2.0f + material)) +
                    0.25f * std::cos(v + 1.3f * std::sin(u * 2.0f)) + 0.10f * std::sin(u * 3.0f + v * 2.0f);
                const float grain = std::sin(u * 8.0f + std::cos(v * 7.0f)) * std::cos(v * 9.0f - u * 3.0f);
                int variation = static_cast<int>(broadNoise * 7.0f + grain * 2.0f);
                if (material == 2 && std::sin(u * 5.0f + std::cos(v * 3.0f)) > 0.82f) variation += 9;
                if (material == 3 && (x % 16 == 0 || x % 16 == 15 || y % 16 == 0 || y % 16 == 15)) variation -= 16;
                if (material == 4) variation = static_cast<int>(std::sin(v * 5.0f + std::sin(u * 2.0f)) * 8.0f + grain);
                const int index = (y * kTextureSize + x) * 4;
                for (int channel = 0; channel < 3; ++channel)
                    pixels[index + channel] = ClampColor(baseColors[material][channel] + variation);
                pixels[index + 3] = 255;
            }
        }
        glBindTexture(GL_TEXTURE_2D, m_MaterialTextures[material]);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, kTextureSize, kTextureSize, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    }
    glBindTexture(GL_TEXTURE_2D, 0);
}

void Renderer::CreateSpriteAtlas()
{
    const int atlasWidth = kSpriteWidth * kSpriteFrames;
    const int atlasHeight = kSpriteHeight * 2;
    std::vector<unsigned char> pixels(atlasWidth * atlasHeight * 4, 0);
    const int legOffset[4] = { 0, 2, 0, -2 };
    const auto setPixel = [&pixels, atlasWidth, atlasHeight](int x, int y, int r, int g, int b, int a)
    {
        if (x < 0 || x >= atlasWidth || y < 0 || y >= atlasHeight) return;
        const int offset = (y * atlasWidth + x) * 4;
        pixels[offset + 0] = static_cast<unsigned char>(r);
        pixels[offset + 1] = static_cast<unsigned char>(g);
        pixels[offset + 2] = static_cast<unsigned char>(b);
        pixels[offset + 3] = static_cast<unsigned char>(a);
    };

    for (int frame = 0; frame < kSpriteFrames; ++frame)
    {
        const int originX = frame * kSpriteWidth;
        for (int y = 0; y < kSpriteHeight; ++y)
        {
            for (int x = 0; x < kSpriteWidth; ++x)
            {
                const int leftBoot = 6 + legOffset[frame];
                const int rightBoot = 13 - legOffset[frame];
                const bool boots = y >= 1 && y <= 7 &&
                    ((x >= leftBoot && x <= leftBoot + 4) || (x >= rightBoot && x <= rightBoot + 4));
                const bool body = y >= 8 && y <= 20 && x >= 5 && x <= 18;
                const bool arms = y >= 10 && y <= 18 && ((x >= 3 && x <= 5) || (x >= 18 && x <= 20));
                const bool head = y >= 20 && y <= 29 && x >= 7 && x <= 16;
                const bool hair = (y >= 27 && y <= 31 && x >= 6 && x <= 17) ||
                    (y >= 21 && y <= 28 && (x == 6 || x == 17));
                if (!(boots || body || arms || head || hair)) continue;

                const bool edge = (body && (x == 5 || x == 18 || y == 8 || y == 20)) ||
                    (head && (x == 7 || x == 16 || y == 20 || y == 29)) || boots;
                int r = 48, g = 38, b = 35;
                if (!edge && boots) { r = 88; g = 57; b = 36; }
                if (!edge && body) { r = 59 + (y > 15 ? 7 : 0); g = 132; b = 112; }
                if (!edge && arms) { r = 208; g = 157; b = 113; }
                if (!edge && head) { r = 220; g = 174; b = 130; }
                if (hair) { r = 68; g = 47; b = 35; }
                if (y == 25 && (x == 9 || x == 14)) { r = 38; g = 31; b = 27; }
                if (y == 12 && x >= 7 && x <= 16) { r = 202; g = 166; b = 77; }
                setPixel(originX + x, y, r, g, b, 255);
            }
        }

        const int moleOriginX = frame * kSpriteWidth;
        for (int y = 0; y < kSpriteHeight; ++y)
        {
            for (int x = 0; x < kSpriteWidth; ++x)
            {
                const float nx = (x - 11.5f) / 9.0f;
                const float ny = (y - 13.0f) / 9.5f;
                const float d = nx * nx + ny * ny;
                const bool ear = y >= 21 && y <= 26 && (x >= 4 && x <= 8 || x >= 15 && x <= 19);
                if (d > 1.0f && !ear) continue;
                const bool edge = d > 0.78f;
                int r = edge ? 65 : 151;
                int g = edge ? 46 : 103;
                int b = edge ? 34 : 61;
                if (y >= 4 && y <= 8 && (x >= 6 && x <= 9 || x >= 14 && x <= 17))
                {
                    r = edge ? 88 : 197; g = edge ? 48 : 112; b = edge ? 40 : 88;
                }
                if (y == 14 && (x == 8 || x == 15)) { r = 244; g = 219; b = 162; }
                if (y == 13 && (x == 9 || x == 16)) { r = 38; g = 29; b = 26; }
                if (y == 10 && x >= 10 && x <= 13) { r = 229; g = 128; b = 121; }
                if (y <= 5 && (x >= 6 + legOffset[frame] && x <= 9 + legOffset[frame] ||
                    x >= 14 - legOffset[frame] && x <= 17 - legOffset[frame]))
                {
                    r = 94; g = 62; b = 39;
                }
                setPixel(moleOriginX + x, kSpriteHeight + y, r, g, b, 255);
            }
        }
    }

    glGenTextures(1, &m_SpriteAtlas);
    glBindTexture(GL_TEXTURE_2D, m_SpriteAtlas);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, atlasWidth, atlasHeight, 0, GL_RGBA, GL_UNSIGNED_BYTE, &pixels[0]);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D, 0);
}

void Renderer::CreateRenderTarget()
{
    if (m_RenderTarget != 0) glDeleteFramebuffers(1, &m_RenderTarget);
    if (m_SceneTexture != 0) glDeleteTextures(1, &m_SceneTexture);
    if (m_SceneDepth != 0) glDeleteRenderbuffers(1, &m_SceneDepth);

    glGenFramebuffers(1, &m_RenderTarget);
    glBindFramebuffer(GL_FRAMEBUFFER, m_RenderTarget);

    glGenTextures(1, &m_SceneTexture);
    glBindTexture(GL_TEXTURE_2D, m_SceneTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, m_WindowSizeX, m_WindowSizeY, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, m_SceneTexture, 0);

    glGenRenderbuffers(1, &m_SceneDepth);
    glBindRenderbuffer(GL_RENDERBUFFER, m_SceneDepth);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, m_WindowSizeX, m_WindowSizeY);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, m_SceneDepth);

    const GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    if (status != GL_FRAMEBUFFER_COMPLETE)
    {
        std::cerr << "Scene framebuffer is incomplete: 0x" << std::hex << status << std::dec << std::endl;
        glDeleteFramebuffers(1, &m_RenderTarget);
        m_RenderTarget = 0;
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glBindTexture(GL_TEXTURE_2D, 0);
    glBindRenderbuffer(GL_RENDERBUFFER, 0);
}

void Renderer::GetGLPosition(float x, float y, float* newX, float* newY)
{
    *newX = x * 2.0f / static_cast<float>(m_WindowSizeX);
    *newY = y * 2.0f / static_cast<float>(m_WindowSizeY);
}

void Renderer::DrawSolidRect(float x, float y, float, float size, float r, float g, float b, float a)
{
    DrawSolidRectSized(x, y, size, size, r, g, b, a);
}

void Renderer::DrawSolidRectSized(float x, float y, float halfWidth, float halfHeight, float r, float g, float b, float a)
{
    if (!m_Initialized && m_SolidRectShader == 0) return;
    float glX = 0.0f, glY = 0.0f;
    GetGLPosition(x, y, &glX, &glY);
    const float scaleX = 2.0f * halfWidth / static_cast<float>(m_WindowSizeX);
    const float scaleY = 2.0f * halfHeight / static_cast<float>(m_WindowSizeY);
    glUseProgram(m_SolidRectShader);
    glUniform4f(glGetUniformLocation(m_SolidRectShader, "u_Trans"), glX, glY, scaleX, scaleY);
    glUniform4f(glGetUniformLocation(m_SolidRectShader, "u_Color"), r, g, b, a);
    const GLint position = glGetAttribLocation(m_SolidRectShader, "a_Position");
    glBindBuffer(GL_ARRAY_BUFFER, m_VBORect);
    glEnableVertexAttribArray(static_cast<GLuint>(position));
    glVertexAttribPointer(static_cast<GLuint>(position), 3, GL_FLOAT, GL_FALSE, sizeof(float) * 5, 0);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    glDisableVertexAttribArray(static_cast<GLuint>(position));
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

void Renderer::DrawTexturedQuad(float x, float y, float halfWidth, float halfHeight, GLuint texture,
    const float uvRect[4], float tintR, float tintG, float tintB, float tintA, bool diamond, float rotationRadians)
{
    if (m_MaterialShader == 0 || texture == 0) return;
    float glX = 0.0f, glY = 0.0f;
    GetGLPosition(x, y, &glX, &glY);
    const float scaleX = 2.0f * halfWidth / static_cast<float>(m_WindowSizeX);
    const float scaleY = 2.0f * halfHeight / static_cast<float>(m_WindowSizeY);
    glUseProgram(m_MaterialShader);
    glUniform4f(glGetUniformLocation(m_MaterialShader, "u_Trans"), glX, glY, scaleX, scaleY);
    glUniform4f(glGetUniformLocation(m_MaterialShader, "u_UVRect"), uvRect[0], uvRect[1], uvRect[2], uvRect[3]);
    glUniform4f(glGetUniformLocation(m_MaterialShader, "u_Tint"), tintR, tintG, tintB, tintA);
    glUniform1i(glGetUniformLocation(m_MaterialShader, "u_Diamond"), diamond ? 1 : 0);
    glUniform1f(glGetUniformLocation(m_MaterialShader, "u_Rotation"), rotationRadians);
    glUniform1i(glGetUniformLocation(m_MaterialShader, "u_Texture"), 0);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, texture);

    const GLint position = glGetAttribLocation(m_MaterialShader, "a_Position");
    const GLint uv = glGetAttribLocation(m_MaterialShader, "a_UV");
    glBindBuffer(GL_ARRAY_BUFFER, m_VBORect);
    glEnableVertexAttribArray(static_cast<GLuint>(position));
    glEnableVertexAttribArray(static_cast<GLuint>(uv));
    glVertexAttribPointer(static_cast<GLuint>(position), 3, GL_FLOAT, GL_FALSE, sizeof(float) * 5, 0);
    glVertexAttribPointer(static_cast<GLuint>(uv), 2, GL_FLOAT, GL_FALSE, sizeof(float) * 5, reinterpret_cast<void*>(sizeof(float) * 3));
    glDrawArrays(GL_TRIANGLES, 0, 6);
    glDisableVertexAttribArray(static_cast<GLuint>(position));
    glDisableVertexAttribArray(static_cast<GLuint>(uv));
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindTexture(GL_TEXTURE_2D, 0);
    glUseProgram(0);
}

void Renderer::DrawMaterialRect(float x, float y, float halfWidth, float halfHeight, int material, float repeatX, float repeatY)
{
    if (material < 0) material = 0;
    if (material > 4) material = 4;
    const float uvRect[4] = { 0.0f, 0.0f, repeatX, repeatY };
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    DrawTexturedQuad(x, y, halfWidth, halfHeight, m_MaterialTextures[material], uvRect, 1.0f, 1.0f, 1.0f, 1.0f);
    glDisable(GL_BLEND);
}

void Renderer::DrawSprite(int type, int frame, float x, float y, float halfWidth, float halfHeight, bool flipX)
{
    frame %= kSpriteFrames;
    if (frame < 0) frame += kSpriteFrames;
    if (type < 0) type = 0;
    if (type > 1) type = 1;
    const float frameWidth = 1.0f / kSpriteFrames;
    const float uvRect[4] = {
        (frame + (flipX ? 1.0f : 0.0f)) * frameWidth,
        type == 0 ? 0.0f : 0.5f,
        flipX ? -frameWidth : frameWidth,
        0.5f
    };
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    DrawTexturedQuad(x, y, halfWidth, halfHeight, m_SpriteAtlas, uvRect, 1.0f, 1.0f, 1.0f, 1.0f);
    glDisable(GL_BLEND);
}

void Renderer::DrawCharacter(int type, int direction, int frame, float x, float y, float halfWidth, float halfHeight)
{
    if (m_CharacterAtlas == 0 || m_CharacterAtlasWidth <= 0 || m_CharacterAtlasHeight <= 0) return;
    if (type < 0) type = 0;
    if (type > 1) type = 1;
    if (direction < 0) direction = 0;
    if (direction > 3) direction = 3;
    // The authored cells are 240 px wide inside the 1280 px atlas (the last
    // 320 px are unused); dividing the atlas into quarters mixed neighboring poses.
    const int animationFrames = 4;
    frame %= animationFrames;
    if (frame < 0) frame += animationFrames;
    const int row = type * 4 + direction;
    const float cellW = 3.0f / 16.0f, cellH = 0.125f;
    const float insetX = 1.0f / m_CharacterAtlasWidth;
    const float insetY = 1.0f / m_CharacterAtlasHeight;
    const float uv[4] = { frame * cellW + insetX, (row + 1) * cellH - insetY,
        cellW - insetX * 2.0f, -cellH + insetY * 2.0f };
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    DrawTexturedQuad(x, y, halfWidth, halfHeight, m_CharacterAtlas, uv, 1.0f, 1.0f, 1.0f, 1.0f);
    glDisable(GL_BLEND);
}

void Renderer::DrawBackdrop(float x, float y, float halfWidth, float halfHeight)
{
    if (m_BackdropTexture == 0) return;
    const float uv[4] = { 0.0f, 0.0f, 1.0f, 1.0f };
    DrawTexturedQuad(x, y, halfWidth, halfHeight, m_BackdropTexture, uv, 1.0f, 1.0f, 1.0f, 1.0f);
}

void Renderer::DrawCombatEffect(int effect, float x, float y, float halfWidth, float halfHeight,
    float rotationRadians, float opacity, float tintR, float tintG, float tintB)
{
    GLuint texture = 0;
    if (effect == 0) texture = m_RootSlashTexture;
    else if (effect == 1) texture = m_TotoBurstTexture;
    else if (effect == 2) texture = m_ThornChargeTexture;
    if (texture == 0 || opacity <= 0.0f) return;
    const float uv[4] = { 0.0f, 0.0f, 1.0f, 1.0f };
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    DrawTexturedQuad(x, y, halfWidth, halfHeight, texture, uv, tintR, tintG, tintB,
        opacity > 1.0f ? 1.0f : opacity, false, rotationRadians);
    glDisable(GL_BLEND);
}

void Renderer::DrawAtlasTile(int column, int row, float x, float y, float halfWidth, float halfHeight)
{
    if (m_TerrainAtlas == 0) return;
    column = (column % 8 + 8) % 8;
    row = (row % 8 + 8) % 8;
    const float inset = 1.0f / 1024.0f;
    const float cell = 0.125f;
    const float uv[4] = { column * cell + inset, (row + 1) * cell - inset,
        cell - 2.0f * inset, -cell + 2.0f * inset };
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    DrawTexturedQuad(x, y, halfWidth, halfHeight, m_TerrainAtlas, uv, 1.0f, 1.0f, 1.0f, 1.0f, true);
    glDisable(GL_BLEND);
}

void Renderer::DrawTileBatch(const std::vector<AtlasTile>& tiles, float halfWidth, float halfHeight)
{
    if (tiles.empty() || m_TerrainAtlas == 0 || m_MaterialShader == 0) return;
    std::vector<float>& vertices = m_AtlasTileVertices;
    vertices.clear();
    const size_t requiredVertexData = tiles.size() * 12 * 5;
    if (vertices.capacity() < requiredVertexData) vertices.reserve(requiredVertexData);
    // A sub-pixel overlap closes rasterization cracks where adjacent diamond tiles
    // meet while preserving the atlas coordinates and the world-anchored grid.
    const float glHalfWidth = 2.0f * (halfWidth + 0.65f) / static_cast<float>(m_WindowSizeX);
    const float glHalfHeight = 2.0f * (halfHeight + 0.4f) / static_cast<float>(m_WindowSizeY);
    for (size_t i = 0; i < tiles.size(); ++i)
    {
        int column = (tiles[i].column % 8 + 8) % 8;
        int row = (tiles[i].row % 8 + 8) % 8;
        float centerX = 0.0f, centerY = 0.0f;
        GetGLPosition(tiles[i].x, tiles[i].y, &centerX, &centerY);
        const float u0 = column * 0.125f + 0.5f / 1024.0f;
        const float u1 = (column + 1) * 0.125f - 0.5f / 1024.0f;
        const float v0 = row * 0.125f + 0.5f / 1024.0f;
        const float v1 = (row + 1) * 0.125f - 0.5f / 1024.0f;
        const float um = (u0 + u1) * 0.5f;
        const float vm = (v0 + v1) * 0.5f;
        const float positions[5][2] = {
            { centerX, centerY }, { centerX, centerY + glHalfHeight },
            { centerX + glHalfWidth, centerY }, { centerX, centerY - glHalfHeight },
            { centerX - glHalfWidth, centerY }
        };
        const float uvs[5][2] = { { um, vm }, { um, v0 }, { u1, vm }, { um, v1 }, { u0, vm } };
        const int triangles[12] = { 0,1,2, 0,2,3, 0,3,4, 0,4,1 };
        for (int vertex = 0; vertex < 12; ++vertex)
        {
            const int index = triangles[vertex];
            vertices.push_back(positions[index][0]);
            vertices.push_back(positions[index][1]);
            vertices.push_back(0.0f);
            vertices.push_back(uvs[index][0]);
            vertices.push_back(uvs[index][1]);
        }
    }

    if (m_VBOAtlasTiles == 0) glGenBuffers(1, &m_VBOAtlasTiles);
    glUseProgram(m_MaterialShader);
    glUniform4f(glGetUniformLocation(m_MaterialShader, "u_Trans"), 0.0f, 0.0f, 1.0f, 1.0f);
    glUniform4f(glGetUniformLocation(m_MaterialShader, "u_UVRect"), 0.0f, 0.0f, 1.0f, 1.0f);
    glUniform1i(glGetUniformLocation(m_MaterialShader, "u_Diamond"), 0);
    glUniform4f(glGetUniformLocation(m_MaterialShader, "u_Tint"), 1.0f, 1.0f, 1.0f, 1.0f);
    glUniform1i(glGetUniformLocation(m_MaterialShader, "u_Texture"), 0);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, m_TerrainAtlas);
    glBindBuffer(GL_ARRAY_BUFFER, m_VBOAtlasTiles);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(vertices.size() * sizeof(float)), &vertices[0], GL_STREAM_DRAW);
    const GLint position = glGetAttribLocation(m_MaterialShader, "a_Position");
    const GLint uv = glGetAttribLocation(m_MaterialShader, "a_UV");
    glEnableVertexAttribArray(static_cast<GLuint>(position));
    glEnableVertexAttribArray(static_cast<GLuint>(uv));
    glVertexAttribPointer(static_cast<GLuint>(position), 3, GL_FLOAT, GL_FALSE, sizeof(float) * 5, 0);
    glVertexAttribPointer(static_cast<GLuint>(uv), 2, GL_FLOAT, GL_FALSE, sizeof(float) * 5,
        reinterpret_cast<void*>(sizeof(float) * 3));
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(tiles.size() * 12));
    glDisable(GL_BLEND);
    glDisableVertexAttribArray(static_cast<GLuint>(position));
    glDisableVertexAttribArray(static_cast<GLuint>(uv));
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindTexture(GL_TEXTURE_2D, 0);
    glUseProgram(0);
}

void Renderer::DrawProp(int row, int column, float x, float y, float halfWidth, float halfHeight)
{
    if (m_PropAtlas == 0) return;
    row = (row % 4 + 4) % 4;
    column = (column % 4 + 4) % 4;
    const float cell = 0.25f;
    const float inset = 1.0f / 1024.0f;
    const float uv[4] = { column * cell + inset, (row + 1) * cell - inset,
        cell - 2.0f * inset, -cell + 2.0f * inset };
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    DrawTexturedQuad(x, y, halfWidth, halfHeight, m_PropAtlas, uv, 1.0f, 1.0f, 1.0f, 1.0f);
    glDisable(GL_BLEND);
}

void Renderer::DrawShadow(float x, float y, float halfWidth, float halfHeight, float opacity)
{
    if (m_ShadowTexture == 0) return;
    const float uv[4] = { 0.0f, 1.0f, 1.0f, -1.0f };
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    DrawTexturedQuad(x, y, halfWidth, halfHeight, m_ShadowTexture, uv, 1.0f, 1.0f, 1.0f, opacity);
    glDisable(GL_BLEND);
}

void Renderer::AddPointLight(float x, float y, float radius, float r, float g, float b, float intensity)
{
    if (m_SceneLights.size() >= 8 || radius <= 0.0f) return;
    SceneLight light = { x, y, radius, r, g, b, intensity };
    m_SceneLights.push_back(light);
}

void Renderer::DrawUiPanel(float x, float y, float halfWidth, float halfHeight)
{
    if (m_UiAtlas == 0 || halfWidth < 48.0f || halfHeight < 24.0f) return;
    const float splitX = 0.10f, splitY = 0.22f;
    const float sourceX[3] = { 0.0f, splitX, 1.0f - splitX };
    const float sourceW[3] = { splitX, 1.0f - splitX * 2.0f, splitX };
    const float sourceY[3] = { 0.0f, splitY, 1.0f - splitY };
    const float sourceH[3] = { splitY, 1.0f - splitY * 2.0f, splitY };
    const float edgeX = halfWidth * 0.28f < 68.0f ? halfWidth * 0.28f : 68.0f;
    const float edgeY = halfHeight * 0.48f < 29.0f ? halfHeight * 0.48f : 29.0f;
    const float destX[3] = { edgeX, halfWidth * 2.0f - edgeX * 2.0f, edgeX };
    const float destY[3] = { edgeY, halfHeight * 2.0f - edgeY * 2.0f, edgeY };
    const float startX[3] = { x - halfWidth + destX[0] * 0.5f, x, x + halfWidth - destX[2] * 0.5f };
    const float startY[3] = { y + halfHeight - destY[0] * 0.5f, y, y - halfHeight + destY[2] * 0.5f };
    const float imageInset = 0.5f / 1536.0f;
    const float imageInsetY = 0.5f / 512.0f;
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    for (int row = 0; row < 3; ++row)
    {
        for (int column = 0; column < 3; ++column)
        {
            const float uv[4] = { sourceX[column] + imageInset,
                sourceY[row] + sourceH[row] - imageInsetY,
                sourceW[column] - imageInset * 2.0f, -sourceH[row] + imageInsetY * 2.0f };
            DrawTexturedQuad(startX[column], startY[row], destX[column] * 0.5f, destY[row] * 0.5f,
                m_UiAtlas, uv, 1.0f, 1.0f, 1.0f, 1.0f);
        }
    }
    glDisable(GL_BLEND);
}

void Renderer::DrawEllipse(float x, float y, float halfWidth, float halfHeight, float r, float g, float b, float a)
{
    if (m_SolidRectShader == 0 || m_VBOEllipse == 0) return;
    float glX = 0.0f, glY = 0.0f;
    GetGLPosition(x, y, &glX, &glY);
    glUseProgram(m_SolidRectShader);
    glUniform4f(glGetUniformLocation(m_SolidRectShader, "u_Trans"), glX, glY,
        2.0f * halfWidth / static_cast<float>(m_WindowSizeX),
        2.0f * halfHeight / static_cast<float>(m_WindowSizeY));
    glUniform4f(glGetUniformLocation(m_SolidRectShader, "u_Color"), r, g, b, a);
    const GLint position = glGetAttribLocation(m_SolidRectShader, "a_Position");
    glBindBuffer(GL_ARRAY_BUFFER, m_VBOEllipse);
    glEnableVertexAttribArray(static_cast<GLuint>(position));
    glVertexAttribPointer(static_cast<GLuint>(position), 3, GL_FLOAT, GL_FALSE, sizeof(float) * 5, 0);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDrawArrays(GL_TRIANGLE_FAN, 0, 34);
    glDisable(GL_BLEND);
    glDisableVertexAttribArray(static_cast<GLuint>(position));
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

GLuint Renderer::CreateTextTexture(const std::wstring& text, int* width, int* height)
{
    HDC screenDC = GetDC(NULL);
    if (!screenDC) return 0;
    HDC memoryDC = CreateCompatibleDC(screenDC);
    if (!memoryDC) { ReleaseDC(NULL, screenDC); return 0; }

    HFONT font = CreateFontW(21, 0, 0, 0, FW_MEDIUM, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_OUTLINE_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY,
        DEFAULT_PITCH | FF_DONTCARE, L"Malgun Gothic");
    HGDIOBJ oldFont = SelectObject(memoryDC, font);
    SIZE extent = {};
    GetTextExtentPoint32W(memoryDC, text.c_str(), static_cast<int>(text.size()), &extent);
    *width = extent.cx + 12;
    *height = 32;

    BITMAPINFO bitmapInfo = {};
    bitmapInfo.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bitmapInfo.bmiHeader.biWidth = *width;
    bitmapInfo.bmiHeader.biHeight = *height;
    bitmapInfo.bmiHeader.biPlanes = 1;
    bitmapInfo.bmiHeader.biBitCount = 32;
    bitmapInfo.bmiHeader.biCompression = BI_RGB;
    void* bits = NULL;
    HBITMAP bitmap = CreateDIBSection(memoryDC, &bitmapInfo, DIB_RGB_COLORS, &bits, NULL, 0);
    if (!bitmap || !bits)
    {
        if (bitmap) DeleteObject(bitmap);
        SelectObject(memoryDC, oldFont);
        DeleteObject(font);
        DeleteDC(memoryDC);
        ReleaseDC(NULL, screenDC);
        return 0;
    }

    HGDIOBJ oldBitmap = SelectObject(memoryDC, bitmap);
    std::memset(bits, 0, static_cast<size_t>(*width) * *height * 4);
    SetBkMode(memoryDC, TRANSPARENT);
    SetTextColor(memoryDC, RGB(244, 236, 216));
    RECT textRect = { 6, 0, *width - 6, *height };
    ::DrawTextW(memoryDC, text.c_str(), static_cast<int>(text.size()), &textRect, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

    unsigned char* data = static_cast<unsigned char*>(bits);
    const size_t pixelCount = static_cast<size_t>(*width) * *height;
    for (size_t i = 0; i < pixelCount; ++i)
    {
        unsigned char intensity = data[i * 4 + 0];
        if (data[i * 4 + 1] > intensity) intensity = data[i * 4 + 1];
        if (data[i * 4 + 2] > intensity) intensity = data[i * 4 + 2];
        data[i * 4 + 0] = 48;
        data[i * 4 + 1] = 35;
        data[i * 4 + 2] = 23;
        data[i * 4 + 3] = intensity;
    }

    GLuint texture = 0;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, *width, *height, 0, GL_BGRA, GL_UNSIGNED_BYTE, bits);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D, 0);

    SelectObject(memoryDC, oldBitmap);
    DeleteObject(bitmap);
    SelectObject(memoryDC, oldFont);
    DeleteObject(font);
    DeleteDC(memoryDC);
    ReleaseDC(NULL, screenDC);
    return texture;
}

void Renderer::DrawTextBitmap(const std::wstring& text, float x, float y)
{
    DrawTextBitmap(text, x, y, static_cast<float>(m_WindowSizeX));
}

void Renderer::DrawTextBitmap(const std::wstring& text, float x, float y, float maxWidth)
{
    if (text.empty()) return;
    std::map<std::wstring, CachedTextTexture>::iterator found = m_TextTextures.find(text);
    if (found == m_TextTextures.end())
    {
        CachedTextTexture cached = {};
        cached.texture = CreateTextTexture(text, &cached.width, &cached.height);
        if (cached.texture == 0) return;
        found = m_TextTextures.insert(std::make_pair(text, cached)).first;
    }

    const CachedTextTexture& cached = found->second;
    const float safeMaxWidth = maxWidth > 0.0f ? maxWidth : static_cast<float>(m_WindowSizeX);
    const float textScale = cached.width > safeMaxWidth ? safeMaxWidth / cached.width : 1.0f;
    const float drawWidth = cached.width * textScale;
    const float drawHeight = cached.height * textScale;
    const float centerX = x + drawWidth * 0.5f - static_cast<float>(m_WindowSizeX) * 0.5f;
    const float centerY = y + drawHeight * 0.5f - static_cast<float>(m_WindowSizeY) * 0.5f;
    const float uvRect[4] = { 0.0f, 0.0f, 1.0f, 1.0f };
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    DrawTexturedQuad(centerX, centerY, drawWidth * 0.5f, drawHeight * 0.5f,
        cached.texture, uvRect, 1.0f, 1.0f, 1.0f, 1.0f);
    glDisable(GL_BLEND);
}
