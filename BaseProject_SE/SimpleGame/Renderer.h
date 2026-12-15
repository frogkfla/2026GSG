#pragma once

#include <string>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <map>
#include <vector>

#include <GL/glew.h>
#include "ModelAssetLoader.h"

class Renderer
{
public:
	Renderer(int windowSizeX, int windowSizeY);
	~Renderer();

	bool IsInitialized();
	bool LoadModelAssets(const std::string& catalogPath);
	const ModelAssets::ModelAsset* GetModelAsset(const std::string& id) const;
	std::size_t GetModelAssetCount() const;
	unsigned int GetDrawCallsThisFrame() const;
	void Resize(int windowSizeX, int windowSizeY);
	void BeginFrame(float clearR, float clearG, float clearB);
	void Present(float timeSeconds);
	void AddPointLight(float x, float y, float radius, float r, float g, float b, float intensity);
	void DrawSolidRect(float x, float y, float z, float size, float r, float g, float b, float a);
	void DrawSolidRectSized(float x, float y, float halfWidth, float halfHeight, float r, float g, float b, float a);
	void DrawMaterialRect(float x, float y, float halfWidth, float halfHeight, int material, float repeatX, float repeatY);
	void DrawCharacter(int type, int direction, int frame, float x, float y, float halfWidth, float halfHeight,
		float animationPhase = 0.0f, bool moving = false, bool attacking = false);
	void DrawBackdrop(float x, float y, float halfWidth, float halfHeight);
	void DrawCombatEffect(int effect, float x, float y, float halfWidth, float halfHeight,
		float rotationRadians, float opacity, float tintR = 1.0f, float tintG = 1.0f, float tintB = 1.0f);
	void DrawFrontierFog(float x, float y, float halfWidth, float halfHeight, float opacity, float drift, float rotationRadians = 0.0f);
	void DrawProp(int row, int column, float x, float y, float halfWidth, float halfHeight,
		float animationPhase = 0.0f, float facing = 1.0f, bool attacking = false, bool moving = false);
	void DrawShadow(float x, float y, float halfWidth, float halfHeight, float opacity);
	void DrawUiPanel(float x, float y, float halfWidth, float halfHeight);
	void DrawHudPanel(float left, float top, float width, float height);
	void DrawEllipse(float x, float y, float halfWidth, float halfHeight, float r, float g, float b, float a);
	void DrawTextBitmap(const std::wstring& text, float x, float y);
	void DrawTextBitmap(const std::wstring& text, float x, float y, float maxWidth);
	void DrawHudText(const std::wstring& text, float left, float top, float maxWidth);
	void DrawHudWrappedText(const std::wstring& text, float left, float top, float maxWidth, int maxLines);
	void DrawModel(const std::string& assetId, float x, float y, float size, float timeSeconds,
		const char* animationName = "MOB_Idle", float tintR = 1.0f, float tintG = 1.0f, float tintB = 1.0f,
		float originX = 0.0f, float originZ = 0.0f, bool isometric = false,
		float yawRadians = 0.0f, bool loopAnimation = true);
	void DrawModelAssembly(const std::string& idPrefix, float x, float y, float size, float timeSeconds,
		const char* animationName = NULL, float tintR = 1.0f, float tintG = 1.0f, float tintB = 1.0f,
		float originX = 0.0f, float originZ = 0.0f, bool isometric = true,
		float yawRadians = 0.0f, bool loopAnimation = true);

private:
	void Initialize(int windowSizeX, int windowSizeY);
	bool ReadFile(const char* filename, std::string *target);
	GLuint CompileShaders(const char* filenameVS, const char* filenameFS);
	GLuint CompileModelShader();
	void CreateMeshCache();
	void CacheMesh(const std::string& key, const std::vector<float>& vertices, GLenum primitive, GLsizei vertexCount);
	void IssueDrawCall(GLenum primitive, GLint first, GLsizei count);
	void CreateMaterialTextures();
	void CreateRenderTarget();
	void GetGLPosition(float x, float y, float *newX, float *newY);
	std::string ResolveShaderPath(const char* filename);
	void DrawTexturedQuad(float x, float y, float halfWidth, float halfHeight, GLuint texture,
		const float uvRect[4], float tintR, float tintG, float tintB, float tintA,
		bool diamond = false, float rotationRadians = 0.0f);
	GLuint CreateTextTexture(const std::wstring& text, int* width, int* height);
	void DrawTextTexture(GLuint texture, float left, float top, float width, float height);

	struct CachedTextTexture
	{
		GLuint texture;
		int width;
		int height;
	};

	bool m_Initialized = false;
	unsigned int m_DrawCallsThisFrame = 0;
	
	unsigned int m_WindowSizeX = 0;
	unsigned int m_WindowSizeY = 0;

	GLuint m_SolidRectShader = 0;
	GLuint m_MaterialShader = 0;
	GLuint m_PostProcessShader = 0;
	GLuint m_ModelShader = 0;
	GLuint m_VertexArray = 0;
	GLuint m_RenderTarget = 0;
	GLuint m_SceneTexture = 0;
	GLuint m_SceneDepth = 0;
	GLuint m_MaterialTextures[5] = {};
	struct CachedMesh
	{
		GLuint vertexBuffer;
		GLenum primitive;
		GLsizei vertexCount;
	};
	std::map<std::string, CachedMesh> m_MeshCache;
	struct SceneLight { float x; float y; float radius; float r; float g; float b; float intensity; };
	std::vector<SceneLight> m_SceneLights;
	std::map<std::wstring, CachedTextTexture> m_TextTextures;
	struct CachedModelPrimitive
	{
		GLuint vertexBuffer;
		GLuint indexBuffer;
		GLsizei indexCount;
		bool preTransformed;
		float baseColor[4];
		float bounds[6];
	};
	std::map<std::string, std::vector<CachedModelPrimitive> > m_ModelMeshes;
	std::map<std::string, float> m_ModelScales;
	ModelAssets::ModelAssetLoader m_ModelAssetLoader;
};

