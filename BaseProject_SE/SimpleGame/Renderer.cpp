#include "stdafx.h"
#include <windows.h>
#undef DrawText
#include "Renderer.h"
#include <vector>
#include <algorithm>
#include <cmath>
#include <cstring>

namespace
{
    const int kTextureSize = 64;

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
    for (std::map<std::string, CachedMesh>::iterator it = m_MeshCache.begin(); it != m_MeshCache.end(); ++it)
        if (it->second.vertexBuffer != 0) glDeleteBuffers(1, &it->second.vertexBuffer);
    if (m_SolidRectShader != 0) glDeleteProgram(m_SolidRectShader);
    if (m_MaterialShader != 0) glDeleteProgram(m_MaterialShader);
    if (m_PostProcessShader != 0) glDeleteProgram(m_PostProcessShader);
    if (m_RenderTarget != 0) glDeleteFramebuffers(1, &m_RenderTarget);
    if (m_SceneTexture != 0) glDeleteTextures(1, &m_SceneTexture);
    if (m_SceneDepth != 0) glDeleteRenderbuffers(1, &m_SceneDepth);
    glDeleteTextures(5, m_MaterialTextures);

    for (std::map<std::wstring, CachedTextTexture>::iterator it = m_TextTextures.begin(); it != m_TextTextures.end(); ++it)
        if (it->second.texture != 0) glDeleteTextures(1, &it->second.texture);
}

void Renderer::Initialize(int windowSizeX, int windowSizeY)
{
    m_WindowSizeX = windowSizeX > 0 ? static_cast<unsigned int>(windowSizeX) : 1;
    m_WindowSizeY = windowSizeY > 0 ? static_cast<unsigned int>(windowSizeY) : 1;

    m_SolidRectShader = CompileShaders("SolidRect.vs", "SolidRect.fs");
    m_MaterialShader = CompileShaders("Material.vs", "Material.fs");
    m_PostProcessShader = CompileShaders("PostProcess.vs", "PostProcess.fs");
    CreateMeshCache();
    CreateMaterialTextures();
    CreateRenderTarget();

    m_Initialized = m_SolidRectShader != 0 && m_MaterialShader != 0 &&
        m_PostProcessShader != 0 && m_MeshCache.find("quad") != m_MeshCache.end() &&
        m_MeshCache.find("ellipse") != m_MeshCache.end() && m_RenderTarget != 0;
    if (!m_Initialized)
        std::cerr << "Renderer initialization incomplete. Some shaders or framebuffer resources are unavailable." << std::endl;
}

bool Renderer::IsInitialized()
{
    return m_Initialized;
}

bool Renderer::LoadModelAssets(const std::string& catalogPath)
{
    const bool loaded = m_ModelAssetLoader.LoadCatalog(catalogPath);
    if (loaded)
    {
        std::size_t clipCount = 0;
        const std::vector<ModelAssets::ModelAsset>& assets = m_ModelAssetLoader.GetAssets();
        for (std::size_t i = 0; i < assets.size(); ++i) clipCount += assets[i].animations.size();
        std::cout << "[ModelLoader] Loaded " << assets.size() << " model meshes and " << clipCount << " animation clips." << std::endl;
    }
    const std::vector<std::string>& errors = m_ModelAssetLoader.GetErrors();
    for (std::size_t i = 0; i < errors.size(); ++i)
        std::cerr << "[ModelLoader] " << errors[i] << std::endl;
    return loaded;
}

const ModelAssets::ModelAsset* Renderer::GetModelAsset(const std::string& id) const
{
    return m_ModelAssetLoader.Find(id);
}

std::size_t Renderer::GetModelAssetCount() const
{
    return m_ModelAssetLoader.GetAssets().size();
}

unsigned int Renderer::GetDrawCallsThisFrame() const
{
    return m_DrawCallsThisFrame;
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
    m_DrawCallsThisFrame = 0;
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
    const CachedMesh& quad = m_MeshCache.find("quad")->second;
    glBindBuffer(GL_ARRAY_BUFFER, quad.vertexBuffer);
    glEnableVertexAttribArray(static_cast<GLuint>(position));
    glEnableVertexAttribArray(static_cast<GLuint>(uv));
    glVertexAttribPointer(static_cast<GLuint>(position), 3, GL_FLOAT, GL_FALSE, sizeof(float) * 5, 0);
    glVertexAttribPointer(static_cast<GLuint>(uv), 2, GL_FLOAT, GL_FALSE, sizeof(float) * 5, reinterpret_cast<void*>(sizeof(float) * 3));
    IssueDrawCall(quad.primitive, 0, quad.vertexCount);
    glDisableVertexAttribArray(static_cast<GLuint>(position));
    glDisableVertexAttribArray(static_cast<GLuint>(uv));
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindTexture(GL_TEXTURE_2D, 0);
    glUseProgram(0);
}

void Renderer::IssueDrawCall(GLenum primitive, GLint first, GLsizei count)
{
    glDrawArrays(primitive, first, count);
    ++m_DrawCallsThisFrame;
}

void Renderer::CacheMesh(const std::string& key, const std::vector<float>& vertices, GLenum primitive, GLsizei vertexCount)
{
    if (m_MeshCache.find(key) != m_MeshCache.end() || vertices.empty() || vertexCount <= 0)
        return;
    CachedMesh mesh = {};
    mesh.primitive = primitive;
    mesh.vertexCount = vertexCount;
    glGenBuffers(1, &mesh.vertexBuffer);
    glBindBuffer(GL_ARRAY_BUFFER, mesh.vertexBuffer);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(vertices.size() * sizeof(float)),
        &vertices[0], GL_STATIC_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    m_MeshCache.insert(std::make_pair(key, mesh));
}

void Renderer::CreateMeshCache()
{
    const float quadData[] = {
        -1.0f, -1.0f, 0.0f, 0.0f, 0.0f,
        -1.0f,  1.0f, 0.0f, 0.0f, 1.0f,
         1.0f,  1.0f, 0.0f, 1.0f, 1.0f,
        -1.0f, -1.0f, 0.0f, 0.0f, 0.0f,
         1.0f,  1.0f, 0.0f, 1.0f, 1.0f,
         1.0f, -1.0f, 0.0f, 1.0f, 0.0f
    };
    std::vector<float> quad(quadData, quadData + sizeof(quadData) / sizeof(quadData[0]));
    CacheMesh("quad", quad, GL_TRIANGLES, 6);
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
    CacheMesh("ellipse", vertices, GL_TRIANGLE_FAN, segments + 2);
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
    const CachedMesh& quad = m_MeshCache.find("quad")->second;
    glBindBuffer(GL_ARRAY_BUFFER, quad.vertexBuffer);
    glEnableVertexAttribArray(static_cast<GLuint>(position));
    glVertexAttribPointer(static_cast<GLuint>(position), 3, GL_FLOAT, GL_FALSE, sizeof(float) * 5, 0);
    IssueDrawCall(quad.primitive, 0, quad.vertexCount);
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
    const CachedMesh& quad = m_MeshCache.find("quad")->second;
    glBindBuffer(GL_ARRAY_BUFFER, quad.vertexBuffer);
    glEnableVertexAttribArray(static_cast<GLuint>(position));
    glEnableVertexAttribArray(static_cast<GLuint>(uv));
    glVertexAttribPointer(static_cast<GLuint>(position), 3, GL_FLOAT, GL_FALSE, sizeof(float) * 5, 0);
    glVertexAttribPointer(static_cast<GLuint>(uv), 2, GL_FLOAT, GL_FALSE, sizeof(float) * 5, reinterpret_cast<void*>(sizeof(float) * 3));
    IssueDrawCall(quad.primitive, 0, quad.vertexCount);
    glDisableVertexAttribArray(static_cast<GLuint>(position));
    glDisableVertexAttribArray(static_cast<GLuint>(uv));
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindTexture(GL_TEXTURE_2D, 0);
    glUseProgram(0);
}

// Simple geometric character and prop drawing intentionally uses only solid OpenGL primitives.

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

void Renderer::DrawCharacter(int type, int direction, int frame, float x, float y, float halfWidth, float halfHeight,
    float animationPhase, bool moving, bool attacking)
{
    (void)frame;
    const float stride = moving ? std::sin(animationPhase) : 0.0f;
    const float bounce = moving ? std::abs(std::sin(animationPhase)) * halfHeight * 0.045f :
        std::sin(animationPhase * 0.35f) * halfHeight * 0.009f;
    const float facing = direction == 1 ? -1.0f : 1.0f;
    const bool sideView = direction == 1 || direction == 2;
    const float bodyX = x + (sideView ? facing * halfWidth * 0.035f : 0.0f);
    y += bounce;
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    if (type == 1)
    {
        // Toto's compact mole rig: animated feet, layered fur, cheek, and a readable digging face.
        const float squash = attacking ? 0.86f : 1.0f;
        const float pawSwing = moving ? stride * halfHeight * 0.075f : 0.0f;
        const float headX = bodyX + (sideView ? facing * halfWidth * 0.13f : 0.0f);
        DrawEllipse(bodyX, y - halfHeight * 0.39f, halfWidth * 0.73f, halfHeight * 0.18f,
            0.18f, 0.11f, 0.075f, 0.30f);
        DrawEllipse(bodyX, y - halfHeight * 0.25f, halfWidth * 0.58f, halfHeight * 0.38f * squash,
            0.30f, 0.18f, 0.105f, 1.0f);
        // Rear paws animate opposite one another instead of sliding with the body.
        DrawEllipse(bodyX - halfWidth * 0.34f, y - halfHeight * 0.48f - pawSwing,
            halfWidth * 0.23f, halfHeight * 0.12f, 0.25f, 0.145f, 0.085f, 1.0f);
        DrawEllipse(bodyX + halfWidth * 0.34f, y - halfHeight * 0.48f + pawSwing,
            halfWidth * 0.23f, halfHeight * 0.12f, 0.25f, 0.145f, 0.085f, 1.0f);
        DrawEllipse(bodyX, y + halfHeight * 0.11f, halfWidth * 0.73f, halfHeight * 0.54f * squash,
            0.43f, 0.27f, 0.15f, 1.0f);
        DrawEllipse(bodyX - halfWidth * 0.20f, y + halfHeight * 0.30f,
            halfWidth * 0.34f, halfHeight * 0.27f, 0.53f, 0.35f, 0.20f, 0.92f);
        DrawEllipse(bodyX + halfWidth * 0.18f, y + halfHeight * 0.27f,
            halfWidth * 0.30f, halfHeight * 0.23f, 0.36f, 0.21f, 0.12f, 0.92f);
        const float earY = y + halfHeight * 0.48f;
        DrawEllipse(headX - halfWidth * 0.48f, earY, halfWidth * 0.24f, halfHeight * 0.27f,
            0.31f, 0.18f, 0.13f, 1.0f);
        DrawEllipse(headX + halfWidth * 0.48f, earY, halfWidth * 0.24f, halfHeight * 0.27f,
            0.31f, 0.18f, 0.13f, 1.0f);
        DrawEllipse(headX - halfWidth * 0.48f, earY, halfWidth * 0.13f, halfHeight * 0.16f,
            0.69f, 0.38f, 0.31f, 1.0f);
        DrawEllipse(headX + halfWidth * 0.48f, earY, halfWidth * 0.13f, halfHeight * 0.16f,
            0.69f, 0.38f, 0.31f, 1.0f);
        DrawEllipse(headX, y + halfHeight * 0.18f, halfWidth * 0.64f, halfHeight * 0.48f,
            0.52f, 0.34f, 0.20f, 1.0f);
        DrawEllipse(headX - halfWidth * 0.22f, y + halfHeight * 0.30f,
            halfWidth * 0.23f, halfHeight * 0.13f, 0.62f, 0.42f, 0.26f, 0.82f);
        DrawEllipse(headX + halfWidth * 0.22f, y + halfHeight * 0.30f,
            halfWidth * 0.23f, halfHeight * 0.13f, 0.62f, 0.42f, 0.26f, 0.82f);
        DrawEllipse(headX + (sideView ? facing * halfWidth * 0.12f : 0.0f), y - halfHeight * 0.02f,
            halfWidth * 0.34f, halfHeight * 0.21f, 0.78f, 0.59f, 0.39f, 1.0f);
        if (!sideView || direction != 3)
        {
            const float eyeOffset = sideView ? facing * halfWidth * 0.21f : halfWidth * 0.23f;
            DrawEllipse(headX + eyeOffset, y + halfHeight * 0.22f,
                halfWidth * 0.055f, halfHeight * 0.075f, 0.10f, 0.065f, 0.045f, 1.0f);
            if (!sideView)
                DrawEllipse(headX - halfWidth * 0.23f, y + halfHeight * 0.22f,
                    halfWidth * 0.055f, halfHeight * 0.075f, 0.10f, 0.065f, 0.045f, 1.0f);
        }
        DrawEllipse(headX + (sideView ? facing : 0.0f) * halfWidth * 0.40f,
            y - halfHeight * 0.045f, halfWidth * 0.085f, halfHeight * 0.075f,
            0.84f, 0.25f, 0.22f, 1.0f);
        // The little tool-belt badge gives Toto a consistent companion silhouette.
        DrawEllipse(bodyX, y - halfHeight * 0.24f, halfWidth * 0.15f, halfHeight * 0.12f,
            0.75f, 0.57f, 0.25f, 1.0f);
    }
    else
    {
        const float gait = moving ? stride : 0.0f;
        const float step = gait * halfHeight * 0.075f;
        const float lean = attacking ? facing * halfWidth * 0.12f : (sideView ? facing * halfWidth * 0.035f : 0.0f);
        const float torsoX = bodyX + lean;
        const float torsoY = y + halfHeight * 0.02f;
        const float legSwing = attacking ? halfWidth * 0.10f : step * 0.72f;

        // Legs, boots and coat are layered as a single readable silhouette.
        DrawEllipse(x, y - halfHeight * 0.52f, halfWidth * 0.55f, halfHeight * 0.13f,
            0.16f, 0.105f, 0.075f, 0.34f);
        DrawSolidRectSized(torsoX - halfWidth * 0.18f - legSwing, y - halfHeight * 0.31f + step,
            halfWidth * 0.13f, halfHeight * 0.26f, 0.24f, 0.20f, 0.16f, 1.0f);
        DrawSolidRectSized(torsoX + halfWidth * 0.18f + legSwing, y - halfHeight * 0.31f - step,
            halfWidth * 0.13f, halfHeight * 0.26f, 0.24f, 0.20f, 0.16f, 1.0f);
        DrawSolidRectSized(torsoX - halfWidth * 0.18f - legSwing, y - halfHeight * 0.49f + step,
            halfWidth * 0.21f, halfHeight * 0.09f, 0.14f, 0.095f, 0.065f, 1.0f);
        DrawSolidRectSized(torsoX + halfWidth * 0.18f + legSwing, y - halfHeight * 0.49f - step,
            halfWidth * 0.21f, halfHeight * 0.09f, 0.14f, 0.095f, 0.065f, 1.0f);
        // Back pack and shoulder silhouette sit behind the coat.
        DrawSolidRectSized(torsoX - facing * halfWidth * 0.33f, y + halfHeight * 0.02f,
            halfWidth * 0.17f, halfHeight * 0.27f, 0.37f, 0.24f, 0.14f, 1.0f);
        DrawSolidRectSized(torsoX, torsoY, halfWidth * 0.42f, halfHeight * 0.35f,
            0.12f, 0.34f, 0.31f, 1.0f);
        DrawSolidRectSized(torsoX, torsoY - halfHeight * 0.08f, halfWidth * 0.30f, halfHeight * 0.25f,
            0.16f, 0.43f, 0.38f, 1.0f);
        DrawSolidRectSized(torsoX, y - halfHeight * 0.20f, halfWidth * 0.34f, halfHeight * 0.055f,
            0.72f, 0.52f, 0.24f, 1.0f);
        DrawEllipse(torsoX + facing * halfWidth * 0.04f, y - halfHeight * 0.20f,
            halfWidth * 0.075f, halfHeight * 0.085f, 0.87f, 0.70f, 0.36f, 1.0f);

        // Alternating arms follow the gait; during a strike the lead arm reaches out.
        const float armSwing = attacking ? -facing * halfWidth * 0.19f : gait * halfWidth * 0.13f;
        const float armY = y + halfHeight * 0.04f;
        DrawSolidRectSized(torsoX - halfWidth * 0.47f, armY - armSwing,
            halfWidth * 0.12f, halfHeight * (attacking ? 0.21f : 0.17f),
            0.66f, 0.43f, 0.29f, 1.0f);
        DrawSolidRectSized(torsoX + halfWidth * 0.47f, armY + armSwing,
            halfWidth * 0.12f, halfHeight * (attacking ? 0.21f : 0.17f),
            0.66f, 0.43f, 0.29f, 1.0f);
        DrawEllipse(torsoX, y + halfHeight * 0.48f, halfWidth * 0.30f, halfHeight * 0.27f,
            0.69f, 0.46f, 0.30f, 1.0f);
        DrawEllipse(torsoX - halfWidth * 0.07f, y + halfHeight * 0.60f,
            halfWidth * 0.29f, halfHeight * 0.12f, 0.25f, 0.17f, 0.12f, 1.0f);
        if (direction == 3)
            DrawEllipse(torsoX, y + halfHeight * 0.64f, halfWidth * 0.25f, halfHeight * 0.13f,
                0.24f, 0.16f, 0.12f, 1.0f);
        DrawSolidRectSized(torsoX, y + halfHeight * 0.28f, halfWidth * 0.35f, halfHeight * 0.045f,
            0.73f, 0.55f, 0.25f, 1.0f);
        DrawEllipse(torsoX + facing * halfWidth * 0.23f, y + halfHeight * 0.51f,
            halfWidth * 0.035f, halfHeight * 0.055f, 0.12f, 0.08f, 0.06f, 1.0f);
        if (!sideView && direction != 3)
            DrawEllipse(torsoX - halfWidth * 0.23f, y + halfHeight * 0.51f,
                halfWidth * 0.035f, halfHeight * 0.055f, 0.12f, 0.08f, 0.06f, 1.0f);
        // A short warm glint on the compass/belt reacts to the attack pose.
        if (attacking)
            DrawEllipse(torsoX + facing * halfWidth * 0.50f, y + halfHeight * 0.05f,
                halfWidth * 0.08f, halfHeight * 0.08f, 0.96f, 0.73f, 0.33f, 0.95f);
    }
    glDisable(GL_BLEND);
}

void Renderer::DrawBackdrop(float x, float y, float halfWidth, float halfHeight)
{
    DrawMaterialRect(x, y, halfWidth, halfHeight, 0, halfWidth / 54.0f, halfHeight / 54.0f);
    const int marks = static_cast<int>((halfWidth + halfHeight) / 46.0f);
    for (int i = 0; i < marks; ++i)
    {
        const float nx = std::sin(i * 12.9898f + 4.17f) * 0.92f;
        const float ny = std::sin(i * 78.233f + 0.91f) * 0.92f;
        const float px = x + nx * halfWidth;
        const float py = y + ny * halfHeight;
        const float size = 3.0f + (i % 5) * 1.4f;
        if (i % 4 == 0)
            DrawEllipse(px, py, size * 1.6f, size, 0.42f, 0.34f, 0.25f, 0.42f);
        else if (i % 3 == 0)
            DrawSolidRectSized(px, py, size * 1.5f, size * 0.6f, 0.62f, 0.48f, 0.27f, 0.35f);
    }
}

void Renderer::DrawCombatEffect(int effect, float x, float y, float halfWidth, float halfHeight,
    float rotationRadians, float opacity, float tintR, float tintG, float tintB)
{
    if (opacity <= 0.0f) return;
    const float alpha = opacity > 1.0f ? 1.0f : opacity;
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    const float c = std::cos(rotationRadians), s = std::sin(rotationRadians);
    if (effect == 0)
    {
        DrawEllipse(x, y, halfWidth * 0.78f, halfHeight * 0.30f, tintR, tintG, tintB, alpha * 0.30f);
        DrawSolidRectSized(x, y, halfWidth * 0.83f, halfHeight * 0.075f, tintR, tintG, tintB, alpha);
        DrawEllipse(x - c * halfWidth * 0.62f, y - s * halfHeight * 0.62f,
            halfWidth * 0.15f, halfHeight * 0.15f, 1.0f, 0.82f, 0.45f, alpha);
        DrawEllipse(x + c * halfWidth * 0.62f, y + s * halfHeight * 0.62f,
            halfWidth * 0.15f, halfHeight * 0.15f, 1.0f, 0.82f, 0.45f, alpha);
    }
    else if (effect == 1)
    {
        for (int i = 0; i < 7; ++i)
        {
            const float a = i * 0.8976f + rotationRadians;
            const float pulse = 0.72f + 0.28f * std::sin(i * 3.1f + opacity * 8.0f);
            DrawEllipse(x + std::cos(a) * halfWidth * 0.64f, y + std::sin(a) * halfHeight * 0.58f,
                halfWidth * 0.24f * pulse, halfHeight * 0.20f * pulse,
                tintR * 0.84f, tintG * 0.72f, tintB * 0.51f, alpha * 0.72f);
        }
    }
    else
    {
        DrawEllipse(x, y, halfWidth, halfHeight * 0.70f, tintR, tintG, tintB, alpha * 0.23f);
        for (int i = 0; i < 6; ++i)
        {
            const float offset = (i - 2.5f) / 2.5f;
            DrawSolidRectSized(x + c * offset * halfWidth * 0.72f,
                y + s * offset * halfWidth * 0.72f, halfWidth * 0.12f, halfHeight * 0.72f,
                tintR, tintG * (0.58f + i * 0.055f), tintB, alpha * 0.72f);
        }
    }
    glDisable(GL_BLEND);
}

void Renderer::DrawFrontierFog(float x, float y, float halfWidth, float halfHeight, float opacity, float drift, float rotationRadians)
{
    (void)rotationRadians;
    if (opacity <= 0.0f) return;
    const float driftX = std::sin(drift) * 12.0f;
    const float driftY = std::cos(drift * 0.7f) * 5.0f;
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    for (int i = 0; i < 9; ++i)
    {
        const float phase = i * 1.71f + drift;
        const float px = x + driftX + std::sin(phase) * halfWidth * 0.53f;
        const float py = y + driftY + std::cos(phase * 0.77f) * halfHeight * 0.31f;
        const float scale = 0.25f + 0.16f * (i % 3);
        const float alpha = opacity * (0.18f + 0.035f * (i % 4));
        DrawEllipse(px, py, halfWidth * scale, halfHeight * (0.45f + 0.08f * (i % 2)),
            0.67f, 0.72f, 0.70f, alpha);
    }
    glDisable(GL_BLEND);
}

void Renderer::DrawProp(int row, int column, float x, float y, float halfWidth, float halfHeight,
    float animationPhase, float facing, bool attacking, bool moving)
{
    (void)column;
    if (facing < 0.0f) facing = -1.0f;
    else facing = 1.0f;
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    if (row == 0) // Root compass / ancient marker
    {
        DrawEllipse(x, y - halfHeight * 0.36f, halfWidth * 0.62f, halfHeight * 0.14f, 0.12f, 0.09f, 0.06f, 1.0f);
        DrawSolidRectSized(x, y, halfWidth * 0.14f, halfHeight * 0.65f, 0.36f, 0.24f, 0.12f, 1.0f);
        DrawEllipse(x, y + halfHeight * 0.52f, halfWidth * 0.44f, halfHeight * 0.34f,
            column == 2 ? 0.24f : 0.27f, column == 2 ? 0.78f : 0.48f, column == 2 ? 0.74f : 0.48f, 1.0f);
        DrawEllipse(x, y + halfHeight * 0.52f, halfWidth * 0.24f, halfHeight * 0.20f, 0.88f, 0.68f, 0.30f, 1.0f);
        DrawEllipse(x, y + halfHeight * 0.54f, halfWidth * 0.09f, halfHeight * 0.15f,
            column == 2 ? 0.20f : 0.55f, column == 2 ? 0.88f : 0.24f, column == 2 ? 0.90f : 0.12f, 1.0f);
    }
    else if (row == 1) // Abandoned shelter
    {
        DrawSolidRectSized(x, y - halfHeight * 0.24f, halfWidth * 0.80f, halfHeight * 0.55f, 0.35f, 0.25f, 0.17f, 1.0f);
        DrawSolidRectSized(x, y + halfHeight * 0.48f, halfWidth * 1.02f, halfHeight * 0.34f, 0.24f, 0.16f, 0.12f, 1.0f);
        DrawSolidRectSized(x, y - halfHeight * 0.43f, halfWidth * 0.18f, halfHeight * 0.35f, 0.13f, 0.11f, 0.10f, 1.0f);
        DrawSolidRectSized(x - halfWidth * 0.38f, y - halfHeight * 0.12f, halfWidth * 0.16f, halfHeight * 0.42f, 0.19f, 0.14f, 0.10f, 1.0f);
        DrawSolidRectSized(x + halfWidth * 0.35f, y - halfHeight * 0.03f, halfWidth * 0.12f, halfHeight * 0.31f, 0.12f, 0.10f, 0.08f, 1.0f);
    }
    else if (row == 2) // Irrigation sluice
    {
        DrawSolidRectSized(x - halfWidth * 0.69f, y, halfWidth * 0.20f, halfHeight * 0.78f, 0.29f, 0.25f, 0.18f, 1.0f);
        DrawSolidRectSized(x + halfWidth * 0.69f, y, halfWidth * 0.20f, halfHeight * 0.78f, 0.29f, 0.25f, 0.18f, 1.0f);
        DrawSolidRectSized(x, y + halfHeight * 0.63f, halfWidth * 0.84f, halfHeight * 0.15f, 0.39f, 0.30f, 0.19f, 1.0f);
        DrawSolidRectSized(x, y - halfHeight * 0.23f, halfWidth * 0.53f, halfHeight * 0.35f,
            column == 3 ? 0.12f : 0.17f, column == 3 ? 0.61f : 0.28f, column == 3 ? 0.72f : 0.28f, 1.0f);
        DrawSolidRectSized(x, y - halfHeight * 0.61f, halfWidth * 0.72f, halfHeight * 0.12f, 0.31f, 0.22f, 0.14f, 1.0f);
        if (column == 3) DrawEllipse(x, y - halfHeight * 0.17f, halfWidth * 0.36f, halfHeight * 0.20f, 0.25f, 0.85f, 0.90f, 0.6f);
    }
    else if (row == 4) // ashland crawler
    {
        const float bodyR = column == 1 ? 0.20f : (column == 2 ? 0.29f : 0.38f);
        const float bodyG = column == 1 ? 0.40f : (column == 2 ? 0.38f : 0.29f);
        const float bodyB = column == 1 ? 0.25f : (column == 2 ? 0.31f : 0.20f);
        const float gait = moving ? std::sin(animationPhase) : 0.0f;
        const float bob = attacking ? -halfHeight * 0.09f : std::abs(gait) * halfHeight * 0.035f +
            std::sin(animationPhase * 0.5f) * halfHeight * 0.018f;
        const float lunge = attacking ? facing * halfWidth * 0.17f : 0.0f;
        const float bodyY = y + bob;
        DrawEllipse(x, y - halfHeight * 0.58f, halfWidth * 0.78f, halfHeight * 0.20f,
            0.035f, 0.025f, 0.018f, 0.28f);
        // Six jointed feet use a three-beat gait instead of gliding beneath a static shell.
        for (int legPair = -1; legPair <= 1; ++legPair)
        {
            const float pairSwing = gait * ((legPair == 0) ? -1.0f : 1.0f) * halfHeight * 0.085f;
            for (int side = -1; side <= 1; side += 2)
            {
                const float hipX = x + side * halfWidth * (0.34f + (legPair == 0 ? 0.18f : 0.0f));
                const float hipY = bodyY - halfHeight * (0.13f + legPair * 0.12f);
                const float kneeX = hipX + side * halfWidth * 0.13f;
                const float footX = kneeX + pairSwing + (attacking && side == facing ? facing * halfWidth * 0.14f : 0.0f);
                DrawEllipse(hipX, hipY, halfWidth * 0.10f, halfHeight * 0.13f,
                    bodyR * 0.70f, bodyG * 0.62f, bodyB * 0.55f, 1.0f);
                DrawSolidRectSized(kneeX, hipY - halfHeight * 0.12f + pairSwing * 0.35f,
                    halfWidth * 0.075f, halfHeight * 0.18f,
                    bodyR * 0.57f, bodyG * 0.51f, bodyB * 0.45f, 1.0f);
                DrawEllipse(footX, y - halfHeight * 0.40f + pairSwing,
                    halfWidth * 0.15f, halfHeight * 0.085f, 0.17f, 0.13f, 0.095f, 1.0f);
            }
        }
        // Overlapping carapace plates give each regional variant a clean silhouette.
        DrawEllipse(x, bodyY - halfHeight * 0.10f, halfWidth * 0.76f, halfHeight * 0.49f,
            bodyR * 0.54f, bodyG * 0.50f, bodyB * 0.48f, 1.0f);
        DrawEllipse(x - facing * halfWidth * 0.10f, bodyY + halfHeight * 0.02f,
            halfWidth * 0.69f, halfHeight * (attacking ? 0.40f : 0.45f), bodyR, bodyG, bodyB, 1.0f);
        DrawEllipse(x - facing * halfWidth * 0.10f, bodyY + halfHeight * 0.25f,
            halfWidth * 0.60f, halfHeight * 0.25f, bodyR * 1.18f, bodyG * 1.13f, bodyB * 0.98f, 1.0f);
        DrawEllipse(x + facing * halfWidth * 0.34f + lunge, bodyY + halfHeight * 0.35f,
            halfWidth * 0.35f, halfHeight * 0.28f, bodyR * 1.15f, bodyG * 1.10f, bodyB * 0.92f, 1.0f);
        for (int plate = -1; plate <= 1; ++plate)
        {
            const float plateX = x + plate * halfWidth * 0.34f - facing * halfWidth * 0.06f;
            DrawEllipse(plateX, bodyY + halfHeight * (0.25f - std::abs(plate) * 0.035f),
                halfWidth * 0.23f, halfHeight * 0.15f,
                bodyR * 1.22f, bodyG * 1.16f, bodyB * 1.04f, 1.0f);
            DrawEllipse(plateX - halfWidth * 0.035f, bodyY + halfHeight * 0.29f,
                halfWidth * 0.11f, halfHeight * 0.035f, 0.86f, 0.68f, 0.40f, 0.34f);
        }
        if (column == 1) // mosswood root mite: moss plates and pale spores
        {
            DrawEllipse(x - halfWidth * 0.10f, bodyY + halfHeight * 0.42f,
                halfWidth * 0.48f, halfHeight * 0.16f, 0.31f, 0.52f, 0.27f, 1.0f);
            DrawEllipse(x + facing * halfWidth * 0.42f + lunge, bodyY + halfHeight * 0.38f,
                halfWidth * 0.075f, halfHeight * 0.06f, 0.68f, 0.91f, 0.55f, 1.0f);
        }
        else if (column == 2) // floodplain mireling: reed fronds and wet blue eyes
        {
            for (int reed = -1; reed <= 1; ++reed)
            {
                const float sway = std::sin(animationPhase * 0.55f + reed * 1.4f) * halfWidth * 0.08f;
                DrawSolidRectSized(x + reed * halfWidth * 0.28f + sway, bodyY + halfHeight * 0.62f,
                    halfWidth * 0.045f, halfHeight * 0.23f, 0.47f, 0.58f, 0.29f, 1.0f);
                DrawEllipse(x + reed * halfWidth * 0.28f + sway * 1.4f, bodyY + halfHeight * 0.81f,
                    halfWidth * 0.09f, halfHeight * 0.10f, 0.72f, 0.68f, 0.39f, 1.0f);
            }
            DrawEllipse(x + facing * halfWidth * 0.43f + lunge, bodyY + halfHeight * 0.34f,
                halfWidth * 0.07f, halfHeight * 0.07f, 0.36f, 0.85f, 0.90f, 1.0f);
        }
        else
        {
            DrawEllipse(x + facing * halfWidth * 0.43f + lunge, bodyY + halfHeight * 0.34f,
                halfWidth * 0.075f, halfHeight * 0.07f, 0.98f, 0.68f, 0.20f, 1.0f);
        }
        DrawEllipse(x + facing * halfWidth * 0.52f + lunge, bodyY + halfHeight * 0.23f,
            halfWidth * 0.12f, halfHeight * 0.10f, 0.17f, 0.12f, 0.085f, 1.0f);
    }
    else // thorn beast
    {
        const float bodyR = column == 2 ? 0.43f : 0.28f;
        const float bodyG = column == 2 ? 0.16f : 0.27f;
        const float bodyB = column == 2 ? 0.12f : 0.31f;
        const float breathing = std::sin(animationPhase * 0.5f);
        const float crouch = attacking ? halfHeight * 0.11f : 0.0f;
        const float bossY = y - crouch + breathing * halfHeight * 0.025f;
        DrawEllipse(x, y - halfHeight * 0.62f, halfWidth * 0.78f, halfHeight * 0.21f,
            0.035f, 0.025f, 0.018f, 0.33f);
        DrawEllipse(x, bossY - halfHeight * 0.25f, halfWidth * 0.66f, halfHeight * 0.50f,
            bodyR * 0.56f, bodyG * 0.50f, bodyB * 0.48f, 1.0f);
        DrawEllipse(x, bossY - halfHeight * 0.12f, halfWidth * 0.72f, halfHeight * 0.53f,
            bodyR, bodyG, bodyB, 1.0f);
        DrawEllipse(x - facing * halfWidth * 0.35f, bossY + halfHeight * 0.02f,
            halfWidth * 0.28f, halfHeight * 0.38f, bodyR * 0.80f, bodyG * 0.77f, bodyB * 0.78f, 1.0f);
        DrawEllipse(x + facing * halfWidth * 0.34f, bossY + halfHeight * 0.02f,
            halfWidth * 0.29f, halfHeight * 0.39f, bodyR * 0.86f, bodyG * 0.80f, bodyB * 0.80f, 1.0f);
        for (int thorn = -2; thorn <= 2; ++thorn)
        {
            const float sway = attacking ? facing * halfWidth * 0.045f : breathing * halfWidth * 0.035f;
            DrawSolidRectSized(x + thorn * halfWidth * 0.25f + sway, bossY + halfHeight * 0.36f + (thorn % 2) * 5.0f,
                halfWidth * 0.075f, halfHeight * 0.18f, 0.18f, 0.34f, 0.22f, 1.0f);
        }
        DrawEllipse(x + facing * halfWidth * 0.30f, bossY - halfHeight * 0.18f,
            halfWidth * 0.09f, halfHeight * 0.085f, 0.96f, 0.67f, 0.22f, 1.0f);
        DrawEllipse(x + facing * halfWidth * 0.35f, bossY - halfHeight * 0.16f,
            halfWidth * 0.035f, halfHeight * 0.055f, 0.12f, 0.075f, 0.035f, 1.0f);
        DrawEllipse(x + facing * halfWidth * 0.60f, bossY - halfHeight * 0.06f,
            halfWidth * 0.16f, halfHeight * 0.12f, 0.72f, 0.36f, 0.20f, 1.0f);
    }
    glDisable(GL_BLEND);
}

void Renderer::DrawShadow(float x, float y, float halfWidth, float halfHeight, float opacity)
{
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    DrawEllipse(x, y, halfWidth, halfHeight, 0.035f, 0.025f, 0.018f, opacity * 0.48f);
    DrawEllipse(x, y, halfWidth * 0.72f, halfHeight * 0.72f, 0.025f, 0.020f, 0.015f, opacity * 0.30f);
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
    if (halfWidth <= 0.0f || halfHeight <= 0.0f) return;
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    DrawSolidRectSized(x, y, halfWidth, halfHeight, 0.10f, 0.075f, 0.052f, 0.94f);
    DrawSolidRectSized(x, y + halfHeight - 3.0f, halfWidth - 5.0f, 2.5f, 0.71f, 0.52f, 0.25f, 0.95f);
    DrawSolidRectSized(x, y - halfHeight + 3.0f, halfWidth - 5.0f, 2.5f, 0.38f, 0.25f, 0.12f, 0.95f);
    DrawSolidRectSized(x - halfWidth + 3.0f, y, 2.5f, halfHeight - 5.0f, 0.55f, 0.37f, 0.18f, 0.95f);
    DrawSolidRectSized(x + halfWidth - 3.0f, y, 2.5f, halfHeight - 5.0f, 0.55f, 0.37f, 0.18f, 0.95f);
    glDisable(GL_BLEND);
}

void Renderer::DrawHudPanel(float left, float top, float width, float height)
{
    if (width <= 0.0f || height <= 0.0f) return;
    const float centerX = left + width * 0.5f - m_WindowSizeX * 0.5f;
    const float centerY = m_WindowSizeY * 0.5f - top - height * 0.5f;
    DrawUiPanel(centerX, centerY, width * 0.5f, height * 0.5f);
}

void Renderer::DrawEllipse(float x, float y, float halfWidth, float halfHeight, float r, float g, float b, float a)
{
    const std::map<std::string, CachedMesh>::const_iterator cached = m_MeshCache.find("ellipse");
    if (m_SolidRectShader == 0 || cached == m_MeshCache.end()) return;
    const CachedMesh& ellipse = cached->second;
    float glX = 0.0f, glY = 0.0f;
    GetGLPosition(x, y, &glX, &glY);
    glUseProgram(m_SolidRectShader);
    glUniform4f(glGetUniformLocation(m_SolidRectShader, "u_Trans"), glX, glY,
        2.0f * halfWidth / static_cast<float>(m_WindowSizeX),
        2.0f * halfHeight / static_cast<float>(m_WindowSizeY));
    glUniform4f(glGetUniformLocation(m_SolidRectShader, "u_Color"), r, g, b, a);
    const GLint position = glGetAttribLocation(m_SolidRectShader, "a_Position");
    glBindBuffer(GL_ARRAY_BUFFER, ellipse.vertexBuffer);
    glEnableVertexAttribArray(static_cast<GLuint>(position));
    glVertexAttribPointer(static_cast<GLuint>(position), 3, GL_FLOAT, GL_FALSE, sizeof(float) * 5, 0);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    IssueDrawCall(ellipse.primitive, 0, ellipse.vertexCount);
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

    const int rasterScale = 3;
    const int fontHeight = 16 * rasterScale;
    HFONT font = CreateFontW(fontHeight, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_OUTLINE_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY,
        DEFAULT_PITCH | FF_DONTCARE, L"Malgun Gothic");
    HGDIOBJ oldFont = SelectObject(memoryDC, font);
    SIZE extent = {};
    GetTextExtentPoint32W(memoryDC, text.c_str(), static_cast<int>(text.size()), &extent);
    const int rasterWidth = extent.cx + 36;
    const int rasterHeight = 72;

    BITMAPINFO bitmapInfo = {};
    bitmapInfo.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bitmapInfo.bmiHeader.biWidth = rasterWidth;
    bitmapInfo.bmiHeader.biHeight = rasterHeight;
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
    std::memset(bits, 0, static_cast<size_t>(rasterWidth) * rasterHeight * 4);
    SetBkMode(memoryDC, TRANSPARENT);
    RECT textRect = { 18, 0, rasterWidth - 18, rasterHeight };
    // Rasterize once at triple resolution so the final downsample preserves
    // smooth Hangul strokes instead of enlarging a small bitmap at draw time.
    SetTextColor(memoryDC, RGB(45, 29, 17));
    for (int dy = -2; dy <= 2; ++dy)
        for (int dx = -2; dx <= 2; ++dx)
        {
            if (dx * dx + dy * dy > 5) continue;
            RECT outlineRect = { textRect.left + dx, textRect.top + dy,
                textRect.right + dx, textRect.bottom + dy };
            ::DrawTextW(memoryDC, text.c_str(), static_cast<int>(text.size()), &outlineRect,
                DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        }
    SetTextColor(memoryDC, RGB(255, 246, 218));
    ::DrawTextW(memoryDC, text.c_str(), static_cast<int>(text.size()), &textRect, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

    unsigned char* data = static_cast<unsigned char*>(bits);
    *width = (rasterWidth + rasterScale - 1) / rasterScale;
    *height = (rasterHeight + rasterScale - 1) / rasterScale;
    std::vector<unsigned char> rgba(static_cast<size_t>(*width) * *height * 4, 0);
    for (int y = 0; y < *height; ++y)
        for (int x = 0; x < *width; ++x)
        {
            unsigned int fillCoverage = 0;
            unsigned int outlineCoverage = 0;
            for (int sy = 0; sy < rasterScale; ++sy)
                for (int sx = 0; sx < rasterScale; ++sx)
                {
                    const int sourceX = x * rasterScale + sx;
                    const int sourceY = y * rasterScale + sy;
                    if (sourceX >= rasterWidth || sourceY >= rasterHeight) continue;
                    const size_t sourceIndex = (static_cast<size_t>(sourceY) * rasterWidth + sourceX) * 4;
                    const unsigned char coverage = data[sourceIndex + 0] > data[sourceIndex + 1]
                        ? (data[sourceIndex + 0] > data[sourceIndex + 2] ? data[sourceIndex + 0] : data[sourceIndex + 2])
                        : (data[sourceIndex + 1] > data[sourceIndex + 2] ? data[sourceIndex + 1] : data[sourceIndex + 2]);
                    if (coverage == 0) continue;
                    const bool darkStroke = data[sourceIndex + 2] < 80;
                    if (darkStroke) outlineCoverage += coverage;
                    else fillCoverage += coverage;
                }
            const unsigned int samples = rasterScale * rasterScale;
            const unsigned int fillAlpha = fillCoverage / samples;
            const unsigned int outlineAlpha = outlineCoverage / samples;
            const unsigned int combinedAlpha = fillAlpha + outlineAlpha * (255 - fillAlpha) / 255;
            const size_t targetIndex = (static_cast<size_t>(y) * *width + x) * 4;
            rgba[targetIndex + 0] = fillAlpha > 0 ? 255 : 40;
            rgba[targetIndex + 1] = fillAlpha > 0 ? 239 : 27;
            rgba[targetIndex + 2] = fillAlpha > 0 ? 201 : 16;
            rgba[targetIndex + 3] = static_cast<unsigned char>(combinedAlpha > 255 ? 255 : combinedAlpha);
        }

    GLuint texture = 0;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, *width, *height, 0, GL_RGBA, GL_UNSIGNED_BYTE, &rgba[0]);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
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
    const float naturalScale = 1.0f;
    const float textScale = cached.width * naturalScale > safeMaxWidth
        ? safeMaxWidth / cached.width : naturalScale;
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

void Renderer::DrawHudText(const std::wstring& text, float left, float top, float maxWidth)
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
    const float safeWidth = maxWidth > 0.0f ? maxWidth : static_cast<float>(m_WindowSizeX);
    const float naturalScale = 1.0f;
    const float scale = cached.width * naturalScale > safeWidth
        ? safeWidth / cached.width : naturalScale;
    const float width = cached.width * scale;
    const float height = cached.height * scale;
    const float centerX = left + width * 0.5f - m_WindowSizeX * 0.5f;
    const float centerY = m_WindowSizeY * 0.5f - top - height * 0.5f;
    const float uv[4] = { 0.0f, 0.0f, 1.0f, 1.0f };
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    DrawTexturedQuad(centerX, centerY, width * 0.5f, height * 0.5f, cached.texture, uv, 1.0f, 1.0f, 1.0f, 1.0f);
    glDisable(GL_BLEND);
}
