#include "Renderer.h"
#include "Platform.h"
#define STB_TRUETYPE_IMPLEMENTATION
#include "../../third_party/stb_truetype.h"
#include <filesystem>
#include <fstream>
#include <vector>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <cstddef>
#include <sstream>
#include <tuple>

namespace
{
    const int kTextureSize = 64;

    struct Matrix4 { float value[16]; };

    void IdentityMatrix(float matrix[16])
    {
        std::fill(matrix, matrix + 16, 0.0f);
        matrix[0] = matrix[5] = matrix[10] = matrix[15] = 1.0f;
    }

    void MultiplyMatrix(const float a[16], const float b[16], float result[16])
    {
        Matrix4 output = {};
        for (int column = 0; column < 4; ++column)
            for (int row = 0; row < 4; ++row)
                for (int k = 0; k < 4; ++k)
                    output.value[column * 4 + row] += a[k * 4 + row] * b[column * 4 + k];
        std::copy(output.value, output.value + 16, result);
    }

    void ComposeNodeMatrix(const ModelAssets::NodeTransform& node, float matrix[16])
    {
        const float x = node.rotation[0], y = node.rotation[1], z = node.rotation[2], w = node.rotation[3];
        const float sx = node.scale[0], sy = node.scale[1], sz = node.scale[2];
        IdentityMatrix(matrix);
        matrix[0] = (1.0f - 2.0f * (y * y + z * z)) * sx;
        matrix[1] = (2.0f * (x * y + z * w)) * sx;
        matrix[2] = (2.0f * (x * z - y * w)) * sx;
        matrix[4] = (2.0f * (x * y - z * w)) * sy;
        matrix[5] = (1.0f - 2.0f * (x * x + z * z)) * sy;
        matrix[6] = (2.0f * (y * z + x * w)) * sy;
        matrix[8] = (2.0f * (x * z + y * w)) * sz;
        matrix[9] = (2.0f * (y * z - x * w)) * sz;
        matrix[10] = (1.0f - 2.0f * (x * x + y * y)) * sz;
        matrix[12] = node.translation[0];
        matrix[13] = node.translation[1];
        matrix[14] = node.translation[2];
    }

    void BuildNodeMatrix(std::size_t index, const std::vector<ModelAssets::NodeTransform>& nodes,
        std::vector<Matrix4>& globals, std::vector<unsigned char>& state)
    {
        if (index >= nodes.size() || state[index] == 2) return;
        if (state[index] == 1) { IdentityMatrix(globals[index].value); state[index] = 2; return; }
        state[index] = 1;
        Matrix4 local = {};
        ComposeNodeMatrix(nodes[index], local.value);
        if (nodes[index].parent >= 0 && static_cast<std::size_t>(nodes[index].parent) < nodes.size())
        {
            const std::size_t parent = static_cast<std::size_t>(nodes[index].parent);
            BuildNodeMatrix(parent, nodes, globals, state);
            MultiplyMatrix(globals[parent].value, local.value, globals[index].value);
        }
        else std::copy(local.value, local.value + 16, globals[index].value);
        state[index] = 2;
    }

    void TransformPosition(const float matrix[16], const float input[3], float output[3])
    {
        for (int row = 0; row < 3; ++row)
            output[row] = matrix[row] * input[0] + matrix[4 + row] * input[1] +
                matrix[8 + row] * input[2] + matrix[12 + row];
    }

    void TransformNormal(const float matrix[16], const float input[3], float output[3])
    {
        for (int row = 0; row < 3; ++row)
            output[row] = matrix[row] * input[0] + matrix[4 + row] * input[1] + matrix[8 + row] * input[2];
    }

    bool LoadFont(stbtt_fontinfo* font)
    {
        static std::vector<unsigned char> cachedBytes;
        static stbtt_fontinfo cachedFont = {};
        static bool attempted = false;
        static bool loaded = false;
        if (!attempted)
        {
            attempted = true;
            const std::string root = Platform::ExecutableDirectoryUtf8();
            const std::string paths[] = {
                root + "/Assets/Fonts/NotoSansKR.ttf",
                "Assets/Fonts/NotoSansKR.ttf",
                "BaseProject_SE/SimpleGame/Assets/Fonts/NotoSansKR.ttf"
            };
            for (std::size_t i = 0; i < sizeof(paths) / sizeof(paths[0]); ++i)
            {
                std::ifstream file(std::filesystem::u8path(paths[i]), std::ios::binary);
                if (!file) continue;
                cachedBytes.assign(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
                if (!cachedBytes.empty() && stbtt_InitFont(&cachedFont, &cachedBytes[0], 0))
                {
                    loaded = true;
                    break;
                }
            }
        }
        if (!loaded) return false;
        *font = cachedFont;
        return true;
    }

    float MeasureHudText(const std::wstring& text)
    {
        stbtt_fontinfo font = {};
        if (!LoadFont(&font)) return 0.0f;
        const float scale = stbtt_ScaleForPixelHeight(&font, 48.0f);
        const std::vector<std::uint32_t> codepoints = Platform::WideToCodepoints(text);
        int width = 36;
        for (std::size_t i = 0; i < codepoints.size(); ++i)
        {
            int advance = 0, bearing = 0;
            stbtt_GetCodepointHMetrics(&font, static_cast<int>(codepoints[i]), &advance, &bearing);
            width += static_cast<int>(advance * scale) + 1;
        }
        return static_cast<float>((width + 2) / 3);
    }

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
    if (m_ModelShader != 0) glDeleteProgram(m_ModelShader);
    if (m_RenderTarget != 0) glDeleteFramebuffers(1, &m_RenderTarget);
    if (m_SceneTexture != 0) glDeleteTextures(1, &m_SceneTexture);
    if (m_SceneDepth != 0) glDeleteRenderbuffers(1, &m_SceneDepth);
    glDeleteTextures(5, m_MaterialTextures);
    if (m_VertexArray != 0) glDeleteVertexArrays(1, &m_VertexArray);
	for (std::map<std::string, std::vector<CachedModelPrimitive> >::iterator mesh = m_ModelMeshes.begin(); mesh != m_ModelMeshes.end(); ++mesh)
		for (std::size_t i = 0; i < mesh->second.size(); ++i)
		{
			if (mesh->second[i].vertexBuffer) glDeleteBuffers(1, &mesh->second[i].vertexBuffer);
			if (mesh->second[i].indexBuffer) glDeleteBuffers(1, &mesh->second[i].indexBuffer);
		}

    for (std::map<std::wstring, CachedTextTexture>::iterator it = m_TextTextures.begin(); it != m_TextTextures.end(); ++it)
        if (it->second.texture != 0) glDeleteTextures(1, &it->second.texture);
}

void Renderer::Initialize(int windowSizeX, int windowSizeY)
{
    // OpenGL core profile requires a bound VAO for vertex attribute setup and draws.
    glGenVertexArrays(1, &m_VertexArray);
    glBindVertexArray(m_VertexArray);

    m_WindowSizeX = windowSizeX > 0 ? static_cast<unsigned int>(windowSizeX) : 1;
    m_WindowSizeY = windowSizeY > 0 ? static_cast<unsigned int>(windowSizeY) : 1;

    m_SolidRectShader = CompileShaders("SolidRect.vs", "SolidRect.fs");
    m_MaterialShader = CompileShaders("Material.vs", "Material.fs");
    m_PostProcessShader = CompileShaders("PostProcess.vs", "PostProcess.fs");
	m_ModelShader = CompileModelShader();
    CreateMeshCache();
    CreateMaterialTextures();
    CreateRenderTarget();

    m_Initialized = m_VertexArray != 0 && m_SolidRectShader != 0 && m_MaterialShader != 0 &&
        m_PostProcessShader != 0 && m_ModelShader != 0 && m_MeshCache.find("quad") != m_MeshCache.end() &&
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
		for (std::size_t ai = 0; ai < assets.size(); ++ai)
		{
			const ModelAssets::ModelAsset& asset = assets[ai];
			const bool canPreTransform = asset.skinIndex < 0 || asset.animations.empty();
			std::vector<Matrix4> restNodeGlobals(asset.nodes.size());
			std::vector<unsigned char> restNodeState(asset.nodes.size(), 0);
			if (canPreTransform)
				for (std::size_t ni = 0; ni < asset.nodes.size(); ++ni)
					BuildNodeMatrix(ni, asset.nodes, restNodeGlobals, restNodeState);
			std::vector<CachedModelPrimitive> cachedPrimitives;
			for (std::size_t pi = 0; pi < asset.primitives.size(); ++pi)
			{
				const ModelAssets::Primitive& primitive = asset.primitives[pi];
				CachedModelPrimitive cached = {};
				cached.indexCount = static_cast<GLsizei>(primitive.indices.size());
				cached.preTransformed = canPreTransform && asset.meshNodeIndex >= 0 &&
					static_cast<std::size_t>(asset.meshNodeIndex) < restNodeGlobals.size();
				std::copy(primitive.baseColor, primitive.baseColor + 4, cached.baseColor);
				cached.bounds[0] = cached.bounds[2] = cached.bounds[4] = 1.0e30f;
				cached.bounds[1] = cached.bounds[3] = cached.bounds[5] = -1.0e30f;
				for (std::size_t vi = 0; vi < primitive.vertices.size(); ++vi)
					for (int axis = 0; axis < 3; ++axis)
					{
						cached.bounds[axis * 2] = std::min(cached.bounds[axis * 2], primitive.vertices[vi].position[axis]);
						cached.bounds[axis * 2 + 1] = std::max(cached.bounds[axis * 2 + 1], primitive.vertices[vi].position[axis]);
					}
				std::vector<ModelAssets::Vertex> initialVertices = primitive.vertices;
				if (cached.preTransformed)
					for (std::size_t vi = 0; vi < initialVertices.size(); ++vi)
					{
						float position[3] = {}, normal[3] = {};
						TransformPosition(restNodeGlobals[asset.meshNodeIndex].value, primitive.vertices[vi].position, position);
						TransformNormal(restNodeGlobals[asset.meshNodeIndex].value, primitive.vertices[vi].normal, normal);
						for (int axis = 0; axis < 3; ++axis)
						{
							initialVertices[vi].position[axis] = position[axis];
							initialVertices[vi].normal[axis] = normal[axis];
						}
					}
				glGenBuffers(1, &cached.vertexBuffer);
				glBindBuffer(GL_ARRAY_BUFFER, cached.vertexBuffer);
				glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(initialVertices.size() * sizeof(ModelAssets::Vertex)),
					initialVertices.empty() ? NULL : &initialVertices[0], GL_STATIC_DRAW);
				glGenBuffers(1, &cached.indexBuffer);
				glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, cached.indexBuffer);
				glBufferData(GL_ELEMENT_ARRAY_BUFFER, static_cast<GLsizeiptr>(primitive.indices.size() * sizeof(std::uint32_t)),
					primitive.indices.empty() ? NULL : &primitive.indices[0], GL_STATIC_DRAW);
				cachedPrimitives.push_back(cached);
			}
			m_ModelMeshes[asset.id] = cachedPrimitives;
			float minBounds[3] = { 1.0e30f, 1.0e30f, 1.0e30f };
			float maxBounds[3] = { -1.0e30f, -1.0e30f, -1.0e30f };
			for (std::size_t pi = 0; pi < cachedPrimitives.size(); ++pi)
				for (int axis = 0; axis < 3; ++axis)
				{
					minBounds[axis] = std::min(minBounds[axis], cachedPrimitives[pi].bounds[axis * 2]);
					maxBounds[axis] = std::max(maxBounds[axis], cachedPrimitives[pi].bounds[axis * 2 + 1]);
				}
			const float largestExtent = std::max(maxBounds[0] - minBounds[0], std::max(maxBounds[1] - minBounds[1], maxBounds[2] - minBounds[2]));
			m_ModelScales[asset.id] = largestExtent > 0.0f ? 2.0f / largestExtent : 1.0f;
		}
		glBindBuffer(GL_ARRAY_BUFFER, 0);
		glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    }
    const std::vector<std::string>& errors = m_ModelAssetLoader.GetErrors();
    for (std::size_t i = 0; i < errors.size(); ++i)
        std::cerr << "[ModelLoader] " << errors[i] << std::endl;
    return loaded;
}

GLuint Renderer::CompileModelShader()
{
	std::string vertexSource, fragmentSource;
	if (!ReadFile("Model.vs", &vertexSource) || !ReadFile("Model.fs", &fragmentSource)) return 0;
	const GLuint program = glCreateProgram();
	const GLenum types[2] = { GL_VERTEX_SHADER, GL_FRAGMENT_SHADER };
	const char* sources[2] = { vertexSource.c_str(), fragmentSource.c_str() };
	GLuint shaders[2] = {};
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
			std::cerr << "Model shader compilation failed: " << log << std::endl;
			glDeleteShader(shaders[0]); glDeleteShader(shaders[1]); glDeleteProgram(program);
			return 0;
		}
		glAttachShader(program, shaders[i]);
	}
	glLinkProgram(program);
	GLint linked = GL_FALSE;
	glGetProgramiv(program, GL_LINK_STATUS, &linked);
	glDeleteShader(shaders[0]); glDeleteShader(shaders[1]);
	if (linked != GL_TRUE)
	{
		char log[2048] = {};
		glGetProgramInfoLog(program, sizeof(log), NULL, log);
		std::cerr << "Model shader link failed: " << log << std::endl;
		glDeleteProgram(program);
		return 0;
	}
	return program;
}

void Renderer::DrawModel(const std::string& assetId, float x, float y, float size, float timeSeconds,
	const char* animationName, float tintR, float tintG, float tintB,
	float originX, float originZ, bool isometric, float yawRadians, bool loopAnimation)
{
	const ModelAssets::ModelAsset* asset = GetModelAsset(assetId);
	std::map<std::string, std::vector<CachedModelPrimitive> >::const_iterator cached = m_ModelMeshes.find(assetId);
	if (!asset || cached == m_ModelMeshes.end() || size <= 0.0f || asset->meshNodeIndex < 0) return;
	const float screenPadding = size * 3.0f + 24.0f;
	if (x < -static_cast<float>(m_WindowSizeX) * 0.5f - screenPadding ||
		x > static_cast<float>(m_WindowSizeX) * 0.5f + screenPadding ||
		y < -static_cast<float>(m_WindowSizeY) * 0.5f - screenPadding ||
		y > static_cast<float>(m_WindowSizeY) * 0.5f + screenPadding) return;
	const bool preTransformed = !cached->second.empty() && cached->second.front().preTransformed;
	std::vector<Matrix4> nodeGlobals;
	std::vector<Matrix4> jointMatrices;
	if (!preTransformed)
	{
		std::vector<ModelAssets::NodeTransform> pose = asset->nodes;
		if (animationName && asset->skinIndex >= 0)
			m_ModelAssetLoader.SampleAnimation(assetId, animationName, timeSeconds, &pose, loopAnimation);
		nodeGlobals.resize(pose.size());
		std::vector<unsigned char> nodeState(pose.size(), 0);
		for (std::size_t i = 0; i < pose.size(); ++i) BuildNodeMatrix(i, pose, nodeGlobals, nodeState);
		jointMatrices.resize(asset->bones.size());
		for (std::size_t i = 0; i < asset->bones.size(); ++i)
		{
			const int nodeIndex = asset->bones[i].nodeIndex;
			if (nodeIndex >= 0 && static_cast<std::size_t>(nodeIndex) < nodeGlobals.size())
				MultiplyMatrix(nodeGlobals[nodeIndex].value, asset->bones[i].inverseBindMatrix, jointMatrices[i].value);
			else IdentityMatrix(jointMatrices[i].value);
		}
	}
	// Static Blender rigs (such as Toto and the Gatekeeper) have skin bindings
	// but no animation clips. Their exported mesh vertices already represent the
	// authored rest pose; applying joint matrices without a sampled pose can
	// rotate/offset those rigid parts. Only skin assets that contain animation
	// data; static assets use their node transforms below.
	const bool useSkinning = asset->skinIndex >= 0 && !jointMatrices.empty() && !asset->animations.empty();
	const float pixelsPerMeter = size * (30.0f / 34.0f);
	float mvp[16] = {};
	const float diagonal = isometric ? 0.70710678118f : 0.0f;
	mvp[0] = pixelsPerMeter * (isometric ? diagonal : 1.0f) * 2.0f / m_WindowSizeX;
	mvp[5] = pixelsPerMeter * 2.0f / m_WindowSizeY;
	if (isometric)
	{
		// GLB uses Y-up. Keep Y as vertical height, and project the ground
		// plane (X/Z) onto the two diagonal screen axes. The old matrix mixed
		// Y into screen X and treated Z as height, making upright assets appear
		// laid over on their side.
		mvp[1] = pixelsPerMeter * diagonal * 2.0f / m_WindowSizeY;
		mvp[8] = pixelsPerMeter * diagonal * 2.0f / m_WindowSizeX;
		mvp[9] = -pixelsPerMeter * diagonal * 2.0f / m_WindowSizeY;
		mvp[12] = 2.0f * (x + m_WindowSizeX * 0.5f - (originX + originZ) * diagonal * pixelsPerMeter) / m_WindowSizeX - 1.0f;
		mvp[13] = 2.0f * (y + m_WindowSizeY * 0.5f - (originX - originZ) * diagonal * pixelsPerMeter) / m_WindowSizeY - 1.0f;
	}
	else
	{
		mvp[12] = 2.0f * (x + m_WindowSizeX * 0.5f - originX * pixelsPerMeter) / m_WindowSizeX - 1.0f;
		mvp[13] = 2.0f * (y + m_WindowSizeY * 0.5f + originZ * 0.0f) / m_WindowSizeY - 1.0f;
	}
	mvp[15] = 1.0f;
	glUseProgram(m_ModelShader);
	glUniformMatrix4fv(glGetUniformLocation(m_ModelShader, "u_MVP"), 1, GL_FALSE, mvp);
	glUniform1f(glGetUniformLocation(m_ModelShader, "u_Yaw"), yawRadians);
	glUniform3f(glGetUniformLocation(m_ModelShader, "u_Tint"), tintR, tintG, tintB);
	glDisable(GL_DEPTH_TEST);
	glDisable(GL_CULL_FACE);
	for (std::size_t i = 0; i < cached->second.size(); ++i)
	{
		const CachedModelPrimitive& primitive = cached->second[i];
		glUniform4f(glGetUniformLocation(m_ModelShader, "u_Color"), primitive.baseColor[0], primitive.baseColor[1], primitive.baseColor[2], primitive.baseColor[3]);
		const ModelAssets::Primitive& source = asset->primitives[i];
		if (!primitive.preTransformed)
		{
			std::vector<ModelAssets::Vertex> skinned = source.vertices;
			if (useSkinning)
			for (std::size_t vertexIndex = 0; vertexIndex < skinned.size(); ++vertexIndex)
			{
				const ModelAssets::Vertex& original = source.vertices[vertexIndex];
				ModelAssets::Vertex& output = skinned[vertexIndex];
				float position[3] = {}, normal[3] = {};
				for (int influence = 0; influence < 4; ++influence)
				{
					const std::size_t joint = original.joints[influence];
					const float weight = original.weights[influence];
					if (joint >= jointMatrices.size() || weight <= 0.0f) continue;
					float transformedPosition[3] = {}, transformedNormal[3] = {};
					TransformPosition(jointMatrices[joint].value, original.position, transformedPosition);
					TransformNormal(jointMatrices[joint].value, original.normal, transformedNormal);
					for (int axis = 0; axis < 3; ++axis)
					{
						position[axis] += transformedPosition[axis] * weight;
						normal[axis] += transformedNormal[axis] * weight;
					}
				}
				for (int axis = 0; axis < 3; ++axis)
				{
					output.position[axis] = position[axis];
					output.normal[axis] = normal[axis];
				}
			}
			else
			for (std::size_t vertexIndex = 0; vertexIndex < skinned.size(); ++vertexIndex)
			{
				float position[3] = {}, normal[3] = {};
				TransformPosition(nodeGlobals[asset->meshNodeIndex].value, source.vertices[vertexIndex].position, position);
				TransformNormal(nodeGlobals[asset->meshNodeIndex].value, source.vertices[vertexIndex].normal, normal);
				for (int axis = 0; axis < 3; ++axis)
				{
					skinned[vertexIndex].position[axis] = position[axis];
					skinned[vertexIndex].normal[axis] = normal[axis];
				}
			}
			glBindBuffer(GL_ARRAY_BUFFER, primitive.vertexBuffer);
			if (!skinned.empty())
				glBufferSubData(GL_ARRAY_BUFFER, 0, static_cast<GLsizeiptr>(skinned.size() * sizeof(ModelAssets::Vertex)), &skinned[0]);
		}
		glBindBuffer(GL_ARRAY_BUFFER, primitive.vertexBuffer);
		glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, primitive.indexBuffer);
		glEnableVertexAttribArray(0); glEnableVertexAttribArray(1); glEnableVertexAttribArray(2);
		glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(ModelAssets::Vertex), reinterpret_cast<void*>(offsetof(ModelAssets::Vertex, position)));
		glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(ModelAssets::Vertex), reinterpret_cast<void*>(offsetof(ModelAssets::Vertex, normal)));
		glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(ModelAssets::Vertex), reinterpret_cast<void*>(offsetof(ModelAssets::Vertex, uv)));
		glDrawElements(GL_TRIANGLES, primitive.indexCount, GL_UNSIGNED_INT, NULL);
		++m_DrawCallsThisFrame;
	}
	glBindBuffer(GL_ARRAY_BUFFER, 0);
	glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
	glUseProgram(0);
}

void Renderer::DrawModelAssembly(const std::string& idPrefix, float x, float y, float size, float timeSeconds,
	const char* animationName, float tintR, float tintG, float tintB, float originX, float originZ, bool isometric,
	float yawRadians, bool loopAnimation)
{
	for (std::map<std::string, std::vector<CachedModelPrimitive> >::const_iterator it = m_ModelMeshes.lower_bound(idPrefix);
		it != m_ModelMeshes.end() && it->first.compare(0, idPrefix.size(), idPrefix) == 0; ++it)
	{
		DrawModel(it->first, x, y, size, timeSeconds, animationName, tintR, tintG, tintB,
			originX, originZ, isometric, yawRadians, loopAnimation);
	}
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
    glBindVertexArray(m_VertexArray);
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

    glBindVertexArray(m_VertexArray);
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
    const std::string executableDirectory = Platform::ExecutableDirectoryUtf8();
    const std::string candidates[] = {
        std::string("Shaders/") + filename,
        std::string("SimpleGame/Shaders/") + filename,
        executableDirectory + "/Shaders/" + filename,
        executableDirectory + "/../Shaders/" + filename,
        executableDirectory + "/../../Shaders/" + filename,
        executableDirectory + "/../../SimpleGame/Shaders/" + filename,
        executableDirectory + "/../../../SimpleGame/Shaders/" + filename,
        executableDirectory + "/../../../../SimpleGame/Shaders/" + filename
    };
    for (std::size_t i = 0; i < sizeof(candidates) / sizeof(candidates[0]); ++i)
    {
        std::ifstream file(std::filesystem::u8path(candidates[i]), std::ios::in | std::ios::binary);
        if (file.good()) return candidates[i];
    }
    std::cerr << "Shader file not found: " << filename << std::endl;
    for (std::size_t i = 0; i < sizeof(candidates) / sizeof(candidates[0]); ++i)
        std::cerr << "  searched: " << candidates[i] << std::endl;
    return std::string();
}

bool Renderer::ReadFile(const char* filename, std::string* target)
{
    const std::string resolvedPath = ResolveShaderPath(filename);
    if (resolvedPath.empty()) return false;

    std::ifstream file(std::filesystem::u8path(resolvedPath), std::ios::in | std::ios::binary);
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
    const float viewHalfWidth = static_cast<float>(m_WindowSizeX) * 0.5f;
    const float viewHalfHeight = static_cast<float>(m_WindowSizeY) * 0.5f;
    for (int i = 0; i < marks; ++i)
    {
        const float nx = std::sin(i * 12.9898f + 4.17f) * 0.92f;
        const float ny = std::sin(i * 78.233f + 0.91f) * 0.92f;
        const float px = x + nx * halfWidth;
        const float py = y + ny * halfHeight;
        const float size = 3.0f + (i % 5) * 1.4f;
        // The backdrop can span several unlocked regions. Skip decoration
        // outside the viewport instead of submitting hundreds of invisible GL draws.
        if (px + size * 2.0f < -viewHalfWidth || px - size * 2.0f > viewHalfWidth ||
            py + size * 2.0f < -viewHalfHeight || py - size * 2.0f > viewHalfHeight) continue;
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
    stbtt_fontinfo font = {};
    if (!LoadFont(&font))
    {
        std::cerr << "Korean font not found: Assets/Fonts/NotoSansKR.ttf" << std::endl;
        return 0;
    }

    const int rasterScale = 3;
    const int fontHeight = 16 * rasterScale;
    const float scale = stbtt_ScaleForPixelHeight(&font, static_cast<float>(fontHeight));
    int ascent = 0, descent = 0, lineGap = 0;
    stbtt_GetFontVMetrics(&font, &ascent, &descent, &lineGap);
    const int baseline = 18 + static_cast<int>(ascent * scale);
    const std::vector<std::uint32_t> codepoints = Platform::WideToCodepoints(text);
    int advanceWidth = 0;
    for (std::size_t i = 0; i < codepoints.size(); ++i)
    {
        int advance = 0, bearing = 0;
        stbtt_GetCodepointHMetrics(&font, static_cast<int>(codepoints[i]), &advance, &bearing);
        advanceWidth += static_cast<int>(advance * scale) + 1;
    }
    const int rasterWidth = std::max(3, advanceWidth + 36);
    const int rasterHeight = 72;
    std::vector<unsigned char> fill(static_cast<std::size_t>(rasterWidth) * rasterHeight, 0);
    int penX = 18;
    for (std::size_t i = 0; i < codepoints.size(); ++i)
    {
        const int codepoint = static_cast<int>(codepoints[i]);
        int advance = 0, bearing = 0;
        stbtt_GetCodepointHMetrics(&font, codepoint, &advance, &bearing);
        int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
        stbtt_GetCodepointBitmapBox(&font, codepoint, scale, scale, &x0, &y0, &x1, &y1);
        const int glyphWidth = x1 - x0;
        const int glyphHeight = y1 - y0;
        if (glyphWidth > 0 && glyphHeight > 0)
        {
            std::vector<unsigned char> glyph(static_cast<std::size_t>(glyphWidth) * glyphHeight, 0);
            stbtt_MakeCodepointBitmap(&font, &glyph[0], glyphWidth, glyphHeight, glyphWidth, scale, scale, codepoint);
            const int originX = penX + static_cast<int>(bearing * scale) + x0;
            const int originY = baseline + y0;
            for (int gy = 0; gy < glyphHeight; ++gy)
                for (int gx = 0; gx < glyphWidth; ++gx)
                {
                    const int dx = originX + gx, dy = originY + gy;
                    if (dx >= 0 && dx < rasterWidth && dy >= 0 && dy < rasterHeight)
                        fill[static_cast<std::size_t>(dy) * rasterWidth + dx] = glyph[static_cast<std::size_t>(gy) * glyphWidth + gx];
                }
        }
        penX += static_cast<int>(advance * scale) + 1;
    }

    std::vector<unsigned char> outline(fill.size(), 0);
    for (int y = 0; y < rasterHeight; ++y)
        for (int x = 0; x < rasterWidth; ++x)
        {
            unsigned char coverage = 0;
            for (int dy = -2; dy <= 2; ++dy)
                for (int dx = -2; dx <= 2; ++dx)
                {
                    if (dx * dx + dy * dy > 5) continue;
                    const int sx = x + dx, sy = y + dy;
                    if (sx >= 0 && sx < rasterWidth && sy >= 0 && sy < rasterHeight)
                        coverage = std::max(coverage, fill[static_cast<std::size_t>(sy) * rasterWidth + sx]);
                }
            outline[static_cast<std::size_t>(y) * rasterWidth + x] = coverage;
        }

    *width = (rasterWidth + rasterScale - 1) / rasterScale;
    *height = (rasterHeight + rasterScale - 1) / rasterScale;
    std::vector<unsigned char> rgba(static_cast<std::size_t>(*width) * *height * 4, 0);
    for (int y = 0; y < *height; ++y)
        for (int x = 0; x < *width; ++x)
        {
            unsigned int fillCoverage = 0, outlineCoverage = 0;
            for (int sy = 0; sy < rasterScale; ++sy)
                for (int sx = 0; sx < rasterScale; ++sx)
                {
                    const int px = x * rasterScale + sx, py = y * rasterScale + sy;
                    if (px >= rasterWidth || py >= rasterHeight) continue;
                    const std::size_t index = static_cast<std::size_t>(py) * rasterWidth + px;
                    fillCoverage += fill[index];
                    outlineCoverage += outline[index];
                }
            const unsigned int samples = rasterScale * rasterScale;
            const unsigned int fillAlpha = fillCoverage / samples;
            const unsigned int outerAlpha = outlineCoverage / samples;
            const unsigned int combined = fillAlpha + outerAlpha * (255 - fillAlpha) / 255;
            const std::size_t target = (static_cast<std::size_t>(y) * *width + x) * 4;
            rgba[target + 0] = fillAlpha ? 255 : 40;
            rgba[target + 1] = fillAlpha ? 239 : 27;
            rgba[target + 2] = fillAlpha ? 201 : 16;
            rgba[target + 3] = static_cast<unsigned char>(std::min(255u, combined));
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
    return texture;
}

void Renderer::DrawTextBitmap(const std::wstring& text, float x, float y)
{
    DrawTextBitmap(text, x, y, static_cast<float>(m_WindowSizeX));
}

void Renderer::DrawTextTexture(GLuint texture, float left, float top, float width, float height)
{
	const float centerX = left + width * 0.5f - m_WindowSizeX * 0.5f;
	const float centerY = m_WindowSizeY * 0.5f - top - height * 0.5f;
	const float uv[4] = { 0.0f, 1.0f, 1.0f, -1.0f };
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	DrawTexturedQuad(centerX, centerY, width * 0.5f, height * 0.5f, texture, uv, 1.0f, 1.0f, 1.0f, 1.0f);
	glDisable(GL_BLEND);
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
    DrawTextTexture(cached.texture, x, y, drawWidth, drawHeight);
}

void Renderer::DrawHudText(const std::wstring& text, float left, float top, float maxWidth)
{
    if (text.empty() || top >= static_cast<float>(m_WindowSizeY) || top + 24.0f <= 0.0f ||
        left >= static_cast<float>(m_WindowSizeX) || (maxWidth > 0.0f && left + maxWidth <= 0.0f)) return;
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
    DrawTextTexture(cached.texture, left, top, width, height);
}

void Renderer::DrawHudWrappedText(const std::wstring& text, float left, float top, float maxWidth, int maxLines)
{
    if (text.empty() || maxWidth < 24.0f || maxLines <= 0) return;
    using LayoutKey = std::tuple<std::wstring, int, int>;
    static std::map<LayoutKey, std::vector<std::wstring>> layouts;
    const LayoutKey key(text, static_cast<int>(maxWidth), maxLines);
    const auto found = layouts.find(key);
    if (found != layouts.end())
    {
        for (std::size_t i = 0; i < found->second.size(); ++i)
            DrawHudText(found->second[i], left, top + static_cast<float>(i) * 24.0f, maxWidth);
        return;
    }
    std::vector<std::wstring> lines;
    std::size_t start = 0;
    for (int line = 0; line < maxLines && start < text.size(); ++line)
    {
        while (start < text.size() && text[start] == L' ') ++start;
        if (start == text.size()) break;
        std::size_t end = start;
        std::size_t lastSpace = std::wstring::npos;
        while (end < text.size() && text[end] != L'\n')
        {
            if (MeasureHudText(text.substr(start, end - start + 1)) > maxWidth) break;
            if (text[end] == L' ') lastSpace = end;
            ++end;
        }
        if (end == start) ++end;
        if (end < text.size() && text[end] != L'\n' && lastSpace != std::wstring::npos && lastSpace > start)
            end = lastSpace;
        std::wstring part = text.substr(start, end - start);
        if (line == maxLines - 1 && end < text.size())
        {
            while (!part.empty() && MeasureHudText(part + L"…") > maxWidth) part.pop_back();
            part += L"…";
        }
        lines.push_back(part);
        start = end;
        if (start < text.size() && text[start] == L'\n') ++start;
    }
    if (layouts.size() >= 512) layouts.clear();
    layouts.emplace(key, lines);
    for (std::size_t i = 0; i < lines.size(); ++i)
        DrawHudText(lines[i], left, top + static_cast<float>(i) * 24.0f, maxWidth);
}
