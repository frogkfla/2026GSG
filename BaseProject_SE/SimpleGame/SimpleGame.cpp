/*
Copyright 2022 Lee Taek Hee (Tech University of Korea)

This program is free software: you can redistribute it and/or modify
it under the terms of the What The Hell License. Do it plz.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY.
*/

#include "stdafx.h"
#include <Windows.h>
#include <iostream>
#include <cmath>
#include <string>
#include "Dependencies\glew.h"
#include "Dependencies\freeglut.h"
#include "Renderer.h"

namespace
{
    const int kInitialWindowWidth = 960;
    const int kInitialWindowHeight = 640;
    const float kWorldHalfWidth = 4400.0f;
    const float kWorldHalfHeight = 2800.0f;
    const float kPlayerSpeed = 230.0f;
    const float kInteractionRange = 115.0f;
    const float kInvSqrtTwo = 0.70710678f;
    struct WorldPoint { float x; float y; };
    Renderer* g_Renderer = NULL;
    int g_WindowWidth = kInitialWindowWidth;
    int g_WindowHeight = kInitialWindowHeight;
    int g_LastUpdateTime = 0;
    bool g_Keys[256] = {};
    bool g_SpecialKeys[256] = {};
    float g_PlayerX = -475.0f;
    float g_PlayerY = -130.0f;
    float g_FacingX = 1.0f;
    float g_FacingY = 0.0f;
    float g_SceneTime = 0.0f;
    float g_WalkTime = 0.0f;
    float g_AttackFlash = 0.0f;
    bool g_IsMoving = false;
    int g_QuestStep = 0;
    bool g_CompassAwake = false;
    bool g_MoleRescued = false;
    bool g_SeedPlanted = false;
    bool g_MonsterDefeated = false;
    bool g_WaterFlowing = false;
    bool g_TotoFollowing = true;
    float g_TotoWorldX = -180.0f;
    float g_TotoWorldY = -390.0f;
    int g_PlayerDirection = 0; // down, left, right, up
    int g_MonsterHealth = 3;

    const WorldPoint kCompass = { -430.0f, -45.0f };
    const WorldPoint kMole = { -180.0f, -390.0f };
    const WorldPoint kFarm = { 55.0f, -170.0f };
    const WorldPoint kMonster = { 335.0f, 15.0f };
    const WorldPoint kSluice = { 570.0f, 185.0f };

    float Distance(float x1, float y1, float x2, float y2)
    {
        const float dx = x1 - x2, dy = y1 - y2;
        return std::sqrt(dx * dx + dy * dy);
    }

    void WorldToScreen(float x, float y, float* sx, float* sy)
    {
        const float dx = x - g_PlayerX, dy = y - g_PlayerY;
        *sx = (dx - dy) * kInvSqrtTwo;
        *sy = (dx + dy) * kInvSqrtTwo;
    }

    unsigned int TileHash(int x, int y)
    {
        unsigned int value = static_cast<unsigned int>(x) * 374761393u + static_cast<unsigned int>(y) * 668265263u;
        value = (value ^ (value >> 13)) * 1274126177u;
        return value ^ (value >> 16);
    }

    void DrawWorld()
    {
        const float cameraX = (g_PlayerX - g_PlayerY) * kInvSqrtTwo;
        const float cameraY = (g_PlayerX + g_PlayerY) * kInvSqrtTwo;
        const float cameraColumn = (cameraX / 36.0f + cameraY / 18.0f) * 0.5f;
        const float cameraRow = (cameraY / 18.0f - cameraX / 36.0f) * 0.5f;
        const float tileMargin = g_WindowWidth / 144.0f + g_WindowHeight / 72.0f + 2.0f;
        const int firstColumn = static_cast<int>(std::floor(cameraColumn - tileMargin));
        const int lastColumn = static_cast<int>(std::ceil(cameraColumn + tileMargin));
        const int firstRow = static_cast<int>(std::floor(cameraRow - tileMargin));
        const int lastRow = static_cast<int>(std::ceil(cameraRow + tileMargin));
        std::vector<AtlasTile> visibleTiles;
        visibleTiles.reserve(700);

        // A fixed, world-anchored isometric tile grid; atlas rows hold loam, path, stone,
        // dry grass, debris, scrub, channel and field variants.
        for (int row = firstRow; row <= lastRow; ++row)
        {
            for (int column = firstColumn; column <= lastColumn; ++column)
            {
                const float mapX = (column - row) * 36.0f;
                const float mapY = (column + row) * 18.0f;
                const float worldX = (mapX + mapY) * kInvSqrtTwo;
                const float worldY = (mapY - mapX) * kInvSqrtTwo;
                const float screenX = mapX - cameraX;
                const float screenY = mapY - cameraY;
                if (std::abs(screenX) > g_WindowWidth * 0.5f + 36.0f ||
                    std::abs(screenY) > g_WindowHeight * 0.5f + 18.0f) continue;
                if (std::abs(worldX) > kWorldHalfWidth || std::abs(worldY) > kWorldHalfHeight) continue;

                const unsigned int hash = TileHash(column, row);
                int atlasRow = 0;
                int atlasColumn = static_cast<int>(hash % 8u);
                if (std::abs(worldY + 8.0f) < 42.0f && std::abs(worldX) < 760.0f)
                {
                    atlasRow = 1; atlasColumn = static_cast<int>((hash >> 4) % 8u);
                }
                if (std::abs(worldX + 630.0f) < 150.0f && std::abs(worldY - 30.0f) < 105.0f)
                {
                    atlasRow = 2; atlasColumn = static_cast<int>((hash >> 5) % 8u);
                }
                if (std::abs(worldY - 220.0f) < 48.0f && std::abs(worldX) < 1510.0f)
                {
                    if (std::abs(worldY - 220.0f) < 18.0f)
                    {
                        atlasRow = 6;
                        atlasColumn = g_WaterFlowing ? 4 + static_cast<int>((hash >> 6) % 4u) : static_cast<int>((hash >> 6) % 4u);
                    }
                    else { atlasRow = 2; atlasColumn = static_cast<int>((hash >> 8) % 8u); }
                }
                if (std::abs(worldX - kFarm.x) < 145.0f && std::abs(worldY - kFarm.y) < 100.0f)
                {
                    atlasRow = 7;
                    atlasColumn = g_SeedPlanted ? 4 + static_cast<int>((hash >> 9) % 4u) : static_cast<int>((hash >> 9) % 4u);
                }
                if (atlasRow == 0 && hash % 7u == 0u) atlasRow = 3;
                if (atlasRow == 0 && hash % 41u == 0u) atlasRow = 4;
                if (atlasRow == 0 && hash % 53u == 0u) atlasRow = 5;

                AtlasTile tile = { atlasColumn, atlasRow, screenX, screenY };
                visibleTiles.push_back(tile);
            }
        }
        g_Renderer->DrawTileBatch(visibleTiles, 36.0f, 18.0f);

        float sx, sy;
        WorldToScreen(-630.0f, 30.0f, &sx, &sy);
        g_Renderer->DrawShadow(sx, sy - 25.0f, 100.0f, 27.0f, 0.62f);
        g_Renderer->DrawProp(1, 1, sx, sy + 56.0f, 93.0f, 112.0f);

        WorldToScreen(kCompass.x, kCompass.y, &sx, &sy);
        g_Renderer->DrawShadow(sx, sy - 12.0f, 44.0f, 18.0f, 0.70f);
        g_Renderer->DrawProp(0, g_CompassAwake ? 2 : 0, sx, sy + 15.0f, 43.0f, 52.0f);
        if (g_CompassAwake) g_Renderer->AddPointLight(sx, sy + 15.0f, 220.0f, 1.0f, 0.55f, 0.20f, 0.52f);

        if (!g_MoleRescued)
        {
            WorldToScreen(kMole.x, kMole.y, &sx, &sy);
            g_Renderer->DrawShadow(sx, sy - 19.0f, 39.0f, 15.0f, 0.68f);
            g_Renderer->DrawCharacter(1, 0, static_cast<int>(g_SceneTime * 3.0f) % 3,
                sx, sy - 2.0f, 58.0f, 23.0f);
            g_Renderer->DrawTextBitmap(L"토토", sx + g_WindowWidth * 0.5f - 18.0f,
                sy + g_WindowHeight * 0.5f + 66.0f);
        }

        if (!g_MonsterDefeated && g_CompassAwake && g_MoleRescued && g_SeedPlanted)
        {
            WorldToScreen(kMonster.x, kMonster.y, &sx, &sy);
            g_Renderer->DrawShadow(sx, sy - 28.0f, 54.0f, 23.0f, 0.78f);
            g_Renderer->DrawProp(3, g_MonsterHealth < 3 ? 2 : 1, sx, sy + 42.0f, 58.0f, 73.0f);
            g_Renderer->DrawSolidRectSized(sx, sy + 96.0f, 31.0f, 4.0f, 0.20f, 0.08f, 0.06f, 0.92f);
            g_Renderer->DrawSolidRectSized(sx - 31.0f + 62.0f * g_MonsterHealth / 3.0f, sy + 96.0f,
                62.0f * g_MonsterHealth / 3.0f, 3.0f, 0.76f, 0.23f, 0.10f, 0.95f);
        }

        WorldToScreen(kSluice.x, kSluice.y, &sx, &sy);
        g_Renderer->DrawShadow(sx, sy - 20.0f, 57.0f, 21.0f, 0.72f);
        g_Renderer->DrawProp(2, g_WaterFlowing ? 3 : 0, sx, sy + 32.0f, 62.0f, 74.0f);
        if (g_WaterFlowing) g_Renderer->AddPointLight(sx, sy + 25.0f, 245.0f, 0.22f, 0.77f, 0.84f, 0.36f);

        WorldToScreen(g_PlayerX, g_PlayerY, &sx, &sy);
        if (g_IsMoving && static_cast<int>(g_WalkTime * 7.0f) % 3 == 0)
            g_Renderer->AddPointLight(sx, sy + 28.0f, 90.0f, 0.82f, 0.54f, 0.30f, 0.08f);
        g_Renderer->DrawShadow(sx, sy - 24.0f, 33.0f, 17.0f, 0.86f);
        const int playerFrame = g_IsMoving ? static_cast<int>(g_WalkTime * 6.0f) % 3 : 0;
        // Keep the atlas artwork's natural wide silhouette and align all poses by
        // their feet instead of squeezing the 320x192 source cell into a tall quad.
        g_Renderer->DrawCharacter(0, g_PlayerDirection, playerFrame, sx, sy + 20.0f, 68.0f, 44.0f);
        if (g_AttackFlash > 0.0f)
        {
            g_Renderer->AddPointLight(sx + g_FacingX * 44.0f, sy + 20.0f, 125.0f, 1.0f, 0.70f, 0.28f, 0.48f);
        }

        if (g_MoleRescued)
        {
            float totoSX, totoSY;
            if (g_TotoFollowing)
            {
                totoSX = sx - g_FacingX * 82.0f;
                totoSY = sy - g_FacingY * 46.0f - 26.0f;
            }
            else WorldToScreen(g_TotoWorldX, g_TotoWorldY, &totoSX, &totoSY);
            g_Renderer->DrawShadow(totoSX, totoSY - 18.0f, 38.0f, 15.0f, 0.73f);
            const int totoDirection = g_TotoFollowing ? g_PlayerDirection : 0;
            g_Renderer->DrawCharacter(1, totoDirection, static_cast<int>(g_SceneTime * 3.0f) % 3,
                totoSX, totoSY - 2.0f, 58.0f, 23.0f);
            g_Renderer->DrawTextBitmap(L"토토", totoSX + g_WindowWidth * 0.5f - 18.0f,
                totoSY + g_WindowHeight * 0.5f + 64.0f);
        }
    }

    std::wstring QuestObjective()
    {
        switch (g_QuestStep)
        {
        case 0: return L"[G] 뿌리나침반 조사";
        case 1: return L"[G] 토토 돕기";
        case 2: return L"[F] 밭에 씨앗 심기";
        case 3: return L"[Space] 가시 마물 처치";
        case 4: return L"[G] 수문을 열어 물길 복구";
        default: return L"물길 복구 완료 · 안개숲으로 향하세요";
        }
    }

    std::wstring ControlHint()
    {
        std::wstring hint = L"WASD 이동";
        if (g_QuestStep == 0 || g_QuestStep == 1 || g_QuestStep == 4 || g_QuestStep == 5)
            hint += L"    G 조사·대화";
        if (g_QuestStep == 2) hint += L"    F 씨앗 심기";
        if (g_QuestStep == 3) hint += L"    스페이스 공격";
        if (g_MoleRescued) hint += L"    Q 토토 대기·합류";
        hint += L"    ESC 나가기";
        return hint;
    }

    void DrawHud()
    {
        g_Renderer->DrawUiPanel(0.0f, g_WindowHeight * 0.5f - 78.0f,
            g_WindowWidth * 0.5f - 10.0f, 76.0f);
        g_Renderer->DrawUiPanel(0.0f, -g_WindowHeight * 0.5f + 37.0f,
            g_WindowWidth * 0.5f - 10.0f, 36.0f);
        const float textMaxWidth = g_WindowWidth - 72.0f;
        g_Renderer->DrawTextBitmap(L"생명의 경작자  ·  잿바람 변경지", 22.0f, g_WindowHeight - 39.0f, textMaxWidth);
        g_Renderer->DrawTextBitmap(QuestObjective(), 22.0f, g_WindowHeight - 72.0f, textMaxWidth);
        g_Renderer->DrawTextBitmap(ControlHint(), 22.0f, 20.0f, textMaxWidth);
        g_Renderer->DrawTextBitmap(!g_MoleRescued ? L"토토를 찾아보세요" : (g_TotoFollowing ? L"토토 · 동행 중" : L"토토 · 대기 중"),
            22.0f, g_WindowHeight - 105.0f, textMaxWidth);
        if (g_QuestStep == 5) g_Renderer->DrawTextBitmap(L"지역 회복 완료", g_WindowWidth - 190.0f, g_WindowHeight - 39.0f);
    }

    void Interact()
    {
        if (g_QuestStep == 0 && Distance(g_PlayerX, g_PlayerY, kCompass.x, kCompass.y) < kInteractionRange)
        {
            g_CompassAwake = true; g_QuestStep = 1;
        }
        else if (g_QuestStep == 1 && Distance(g_PlayerX, g_PlayerY, kMole.x, kMole.y) < kInteractionRange)
        {
            g_MoleRescued = true; g_TotoFollowing = true;
            g_TotoWorldX = kMole.x; g_TotoWorldY = kMole.y; g_QuestStep = 2;
        }
        else if (g_QuestStep == 4 && Distance(g_PlayerX, g_PlayerY, kSluice.x, kSluice.y) < kInteractionRange + 30.0f)
        {
            g_WaterFlowing = true; g_QuestStep = 5;
        }
    }

    void PlantSeed()
    {
        if (g_QuestStep == 2 && Distance(g_PlayerX, g_PlayerY, kFarm.x, kFarm.y) < kInteractionRange + 25.0f)
        {
            g_SeedPlanted = true;
            g_QuestStep = 3;
        }
    }

    void ToggleTotoFollow()
    {
        if (!g_MoleRescued) return;
        if (g_TotoFollowing)
        {
            const float screenX = -g_FacingX * 82.0f;
            const float screenY = -g_FacingY * 46.0f - 26.0f;
            g_TotoWorldX = g_PlayerX + (screenX + screenY) * kInvSqrtTwo;
            g_TotoWorldY = g_PlayerY + (screenY - screenX) * kInvSqrtTwo;
            g_TotoFollowing = false;
        }
        else g_TotoFollowing = true;
    }

    void Attack()
    {
        if (g_QuestStep != 3 || Distance(g_PlayerX, g_PlayerY, kMonster.x, kMonster.y) > 155.0f) return;
        g_AttackFlash = 0.16f;
        if (--g_MonsterHealth <= 0)
        {
            g_MonsterDefeated = true; g_QuestStep = 4;
        }
    }

    void Update(int)
    {
        const int now = glutGet(GLUT_ELAPSED_TIME);
        float dt = static_cast<float>(now - g_LastUpdateTime) / 1000.0f;
        g_LastUpdateTime = now;
        if (dt > 0.05f) dt = 0.05f;
        g_SceneTime += dt;
        if (g_AttackFlash > 0.0f) g_AttackFlash -= dt;

        float sx = 0.0f, sy = 0.0f;
        if (g_Keys['w'] || g_Keys['W'] || g_SpecialKeys[GLUT_KEY_UP]) sy += 1.0f;
        if (g_Keys['s'] || g_Keys['S'] || g_SpecialKeys[GLUT_KEY_DOWN]) sy -= 1.0f;
        if (g_Keys['a'] || g_Keys['A'] || g_SpecialKeys[GLUT_KEY_LEFT]) sx -= 1.0f;
        if (g_Keys['d'] || g_Keys['D'] || g_SpecialKeys[GLUT_KEY_RIGHT]) sx += 1.0f;
        g_IsMoving = sx != 0.0f || sy != 0.0f;
        if (g_IsMoving)
        {
            const float magnitude = std::sqrt(sx * sx + sy * sy);
            sx /= magnitude; sy /= magnitude;
            g_PlayerX += (sx + sy) * kInvSqrtTwo * kPlayerSpeed * dt;
            g_PlayerY += (sy - sx) * kInvSqrtTwo * kPlayerSpeed * dt;
            g_FacingX = sx; g_FacingY = sy; g_WalkTime += dt;
            if (std::abs(sx) > std::abs(sy)) g_PlayerDirection = sx < 0.0f ? 1 : 2;
            else g_PlayerDirection = sy < 0.0f ? 0 : 3;
        }
        if (g_PlayerX < -kWorldHalfWidth) g_PlayerX = -kWorldHalfWidth;
        if (g_PlayerX > kWorldHalfWidth) g_PlayerX = kWorldHalfWidth;
        if (g_PlayerY < -kWorldHalfHeight) g_PlayerY = -kWorldHalfHeight;
        if (g_PlayerY > kWorldHalfHeight) g_PlayerY = kWorldHalfHeight;
        glutPostRedisplay();
        glutTimerFunc(16, Update, 0);
    }

    void RenderScene()
    {
        if (!g_Renderer || !g_Renderer->IsInitialized())
        {
            glClearColor(0.16f, 0.13f, 0.10f, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
            glutSwapBuffers(); return;
        }
        g_Renderer->BeginFrame(0.16f, 0.13f, 0.10f);
        DrawWorld();
        g_Renderer->Present(g_SceneTime);
        DrawHud();
        glutSwapBuffers();
    }

    void KeyDown(unsigned char key, int, int)
    {
        if (key == 27) glutLeaveMainLoop();
        const bool wasDown = key < 256 ? g_Keys[key] : false;
        g_Keys[key] = true;
        if (!wasDown && (key == 'g' || key == 'G')) Interact();
        if (!wasDown && (key == 'f' || key == 'F')) PlantSeed();
        if (!wasDown && (key == 'q' || key == 'Q')) ToggleTotoFollow();
        if (!wasDown && key == ' ') Attack();
        glutPostRedisplay();
    }
    void KeyUp(unsigned char key, int, int) { g_Keys[key] = false; }
    void SpecialDown(int key, int, int) { if (key >= 0 && key < 256) g_SpecialKeys[key] = true; }
    void SpecialUp(int key, int, int) { if (key >= 0 && key < 256) g_SpecialKeys[key] = false; }
    void Reshape(int width, int height)
    {
        g_WindowWidth = width > 0 ? width : 1;
        g_WindowHeight = height > 0 ? height : 1;
        glViewport(0, 0, g_WindowWidth, g_WindowHeight);
        if (g_Renderer) g_Renderer->Resize(g_WindowWidth, g_WindowHeight);
        glutPostRedisplay();
    }
}

int main(int argc, char** argv)
{
    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DEPTH | GLUT_DOUBLE | GLUT_RGBA);
    glutInitWindowPosition(80, 60);
    glutInitWindowSize(kInitialWindowWidth, kInitialWindowHeight);
    char title[256] = {};
    WideCharToMultiByte(CP_ACP, 0, L"생명의 경작자 - 잿바람 변경지", -1, title, sizeof(title), NULL, NULL);
    glutCreateWindow(title);
    glutSetOption(GLUT_ACTION_ON_WINDOW_CLOSE, GLUT_ACTION_GLUTMAINLOOP_RETURNS);

    const GLenum glewStatus = glewInit();
    if (glewStatus != GLEW_OK)
        std::cerr << "GLEW initialization failed: " << glewGetErrorString(glewStatus) << std::endl;
    else
        std::cout << "OpenGL: " << glGetString(GL_VERSION) << std::endl;

    g_Renderer = new Renderer(g_WindowWidth, g_WindowHeight);
    if (!g_Renderer->IsInitialized())
        std::cerr << "Renderer initialization failed. See shader path diagnostics above." << std::endl;
    glutDisplayFunc(RenderScene);
    glutReshapeFunc(Reshape);
    glutKeyboardFunc(KeyDown);
    glutKeyboardUpFunc(KeyUp);
    glutSpecialFunc(SpecialDown);
    glutSpecialUpFunc(SpecialUp);
    g_LastUpdateTime = glutGet(GLUT_ELAPSED_TIME);
    glutTimerFunc(16, Update, 0);
    glutMainLoop();
    delete g_Renderer;
    return 0;
}
