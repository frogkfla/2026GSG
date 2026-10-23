#pragma once

#include <string>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <map>
#include <vector>

#include "Dependencies\glew.h"

struct AtlasTile
{
	int column;
	int row;
	float x;
	float y;
};

class Renderer
{
public:
	Renderer(int windowSizeX, int windowSizeY);
	~Renderer();

	bool IsInitialized();
	void Resize(int windowSizeX, int windowSizeY);
	void BeginFrame(float clearR, float clearG, float clearB);
	void Present(float timeSeconds);
	void AddPointLight(float x, float y, float radius, float r, float g, float b, float intensity);
	void DrawSolidRect(float x, float y, float z, float size, float r, float g, float b, float a);
	void DrawSolidRectSized(float x, float y, float halfWidth, float halfHeight, float r, float g, float b, float a);
	void DrawMaterialRect(float x, float y, float halfWidth, float halfHeight, int material, float repeatX, float repeatY);
	void DrawSprite(int type, int frame, float x, float y, float halfWidth, float halfHeight, bool flipX = false);
	void DrawCharacter(int type, int direction, int frame, float x, float y, float halfWidth, float halfHeight);
	void DrawBackdrop(float x, float y, float halfWidth, float halfHeight);
	void DrawCombatEffect(int effect, float x, float y, float halfWidth, float halfHeight,
		float rotationRadians, float opacity, float tintR = 1.0f, float tintG = 1.0f, float tintB = 1.0f);
	void DrawAtlasTile(int column, int row, float x, float y, float halfWidth, float halfHeight);
	void DrawTileBatch(const std::vector<AtlasTile>& tiles, float halfWidth, float halfHeight);
	void DrawProp(int row, int column, float x, float y, float halfWidth, float halfHeight);
	void DrawShadow(float x, float y, float halfWidth, float halfHeight, float opacity);
	void DrawUiPanel(float x, float y, float halfWidth, float halfHeight);
	void DrawEllipse(float x, float y, float halfWidth, float halfHeight, float r, float g, float b, float a);
	void DrawTextBitmap(const std::wstring& text, float x, float y);
	void DrawTextBitmap(const std::wstring& text, float x, float y, float maxWidth);

private:
	void Initialize(int windowSizeX, int windowSizeY);
	bool ReadFile(const char* filename, std::string *target);
	GLuint CompileShaders(const char* filenameVS, const char* filenameFS);
	void CreateVertexBufferObjects();
	void CreateEllipseBuffer();
	void CreateMaterialTextures();
	void CreateSpriteAtlas();
	bool LoadImageTexture(const wchar_t* relativePath, GLuint* texture, int* width, int* height);
	void CreateShadowTexture();
	void CreateRenderTarget();
	void GetGLPosition(float x, float y, float *newX, float *newY);
	std::string ResolveShaderPath(const char* filename);
	void DrawTexturedQuad(float x, float y, float halfWidth, float halfHeight, GLuint texture,
		const float uvRect[4], float tintR, float tintG, float tintB, float tintA,
		bool diamond = false, float rotationRadians = 0.0f);
	GLuint CreateTextTexture(const std::wstring& text, int* width, int* height);

	struct CachedTextTexture
	{
		GLuint texture;
		int width;
		int height;
	};

	bool m_Initialized = false;
	
	unsigned int m_WindowSizeX = 0;
	unsigned int m_WindowSizeY = 0;

	GLuint m_VBORect = 0;
	GLuint m_VBOEllipse = 0;
	GLuint m_VBOAtlasTiles = 0;
	GLuint m_SolidRectShader = 0;
	GLuint m_MaterialShader = 0;
	GLuint m_PostProcessShader = 0;
	GLuint m_RenderTarget = 0;
	GLuint m_SceneTexture = 0;
	GLuint m_SceneDepth = 0;
	GLuint m_MaterialTextures[5] = {};
	GLuint m_SpriteAtlas = 0;
	GLuint m_TerrainAtlas = 0;
	GLuint m_CharacterAtlas = 0;
	GLuint m_BackdropTexture = 0;
	GLuint m_RootSlashTexture = 0;
	GLuint m_TotoBurstTexture = 0;
	GLuint m_ThornChargeTexture = 0;
	GLuint m_PropAtlas = 0;
	GLuint m_UiAtlas = 0;
	GLuint m_ShadowTexture = 0;
	int m_CharacterAtlasWidth = 0;
	int m_CharacterAtlasHeight = 0;
	unsigned long long m_GdiPlusToken = 0;
	struct SceneLight { float x; float y; float radius; float r; float g; float b; float intensity; };
	std::vector<SceneLight> m_SceneLights;
	std::vector<float> m_AtlasTileVertices;
	std::map<std::wstring, CachedTextTexture> m_TextTextures;
};

