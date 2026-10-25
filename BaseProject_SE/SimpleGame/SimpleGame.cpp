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
#include <sstream>
#include "Dependencies\glew.h"
#include "Dependencies\freeglut.h"
#include "Renderer.h"

namespace
{
    const int kInitialWindowWidth = 960;
    const int kInitialWindowHeight = 640;
    const float kWorldHalfWidth = 4400.0f;
    const float kWorldHalfHeight = 2800.0f;
    const float kOpenRegionHalfWidth = 1150.0f;
    const float kOpenRegionHalfHeight = 820.0f;
    const float kExpandedRegionHalfWidth = 2050.0f;
    const float kExpandedRegionHalfHeight = 1350.0f;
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
    float g_FacingX = 0.0f;
    float g_FacingY = -1.0f;
    float g_SceneTime = 0.0f;
    float g_WalkTime = 0.0f;
    float g_AttackFlash = 0.0f;
    float g_PlayerAttackTimer = 0.0f;
    float g_PlayerAttackCooldown = 0.0f;
    float g_PlayerAttackFacingX = 0.0f;
    float g_PlayerAttackFacingY = -1.0f;
    float g_PlayerHealth = 5.0f;
    float g_PlayerInvulnerableTimer = 0.0f;
    float g_PlayerHitFlash = 0.0f;
    float g_RespawnMessageTimer = 0.0f;
    float g_MonsterHitTimer = 0.0f;
    float g_MonsterImpactTimer = 0.0f;
    WorldPoint g_MonsterImpactPoint = { 335.0f, 15.0f };
    float g_TotoAttackTimer = 0.0f;
    float g_TotoAttackCooldown = 0.8f;
    bool g_TotoAttackHitApplied = false;
    WorldPoint g_TotoAttackStart = { 0.0f, 0.0f };
    WorldPoint g_TotoAttackTarget = { 0.0f, 0.0f };
    float g_TotoImpactTimer = 0.0f;
    WorldPoint g_TotoImpactPoint = { 0.0f, 0.0f };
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
    int g_PlayerLevel = 1;
    int g_Experience = 0;
    int g_NextLevelExperience = 30;
    int g_FarmCharmCount = 0;
    int g_WeaponShardCount = 0;
    int g_HealingHerbCount = 0;
    float g_FarmDropNoticeTimer = 0.0f;
    std::wstring g_ItemNotice;
    float g_ItemNoticeTimer = 0.0f;
    int g_PlayerDirection = 0; // down, left, right, up
    int g_PlayerAttackDirection = 0;
    int g_MonsterHealth = 3;

    enum MonsterAttackState { MonsterWaiting, MonsterTelegraph, MonsterCharging, MonsterRecovering, MonsterDefeated };
    MonsterAttackState g_MonsterAttackState = MonsterWaiting;
    float g_MonsterAttackTimer = 0.8f;
    float g_MonsterChargeDirectionX = 0.0f;
    float g_MonsterChargeDirectionY = 0.0f;
    bool g_MonsterDamageApplied = false;
    WorldPoint g_MonsterChargeTarget = { 0.0f, 0.0f };

    const WorldPoint kCompass = { -430.0f, -45.0f };
    const WorldPoint kMole = { -180.0f, -390.0f };
    const WorldPoint kFarm = { 55.0f, -170.0f };
    const float kFarmHalfWidth = 172.0f;
    const float kFarmHalfHeight = 118.0f;
    bool g_TilledPlots[3][3] = {};
    bool g_PlantedPlots[3][3] = {};
    float g_PlotGrowth[3][3] = {};
    struct WorldDrop { bool active; int type; WorldPoint position; };
    WorldDrop g_WorldDrops[12] = {};
    const WorldPoint kMonster = { 335.0f, 15.0f };
    const WorldPoint kSluice = { 500.0f, -100.0f };
    const WorldPoint kBackdropCenter = { -96.0f, 41.0f };
    const WorldPoint kStartingCamp = { -475.0f, -130.0f };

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

    float ClampUnit(float value)
    {
        return value < 0.0f ? 0.0f : (value > 1.0f ? 1.0f : value);
    }

    float MaxFloat(float a, float b) { return a > b ? a : b; }
    float MinFloat(float a, float b) { return a < b ? a : b; }
    float ClampFloat(float value, float low, float high)
    {
        return value < low ? low : (value > high ? high : value);
    }

    void AddExperience(int amount)
    {
        if (amount <= 0 || g_PlayerLevel >= 3) return;
        g_Experience += amount;
        while (g_PlayerLevel < 3 && g_Experience >= g_NextLevelExperience)
        {
            g_Experience -= g_NextLevelExperience;
            ++g_PlayerLevel;
            g_NextLevelExperience = 85;
            g_ItemNotice = g_PlayerLevel == 2 ? L"레벨 2 달성 · 밭 관리가 익숙해졌습니다" : L"레벨 3 달성 · 수문 지역 진입 조건 달성";
            g_ItemNoticeTimer = 5.0f;
        }
    }

    void SpawnDrop(int type, float x, float y)
    {
        for (int i = 0; i < 12; ++i)
        {
            if (g_WorldDrops[i].active) continue;
            g_WorldDrops[i].active = true;
            g_WorldDrops[i].type = type;
            g_WorldDrops[i].position.x = x;
            g_WorldDrops[i].position.y = y;
            return;
        }
    }

    void CollectDrop(int type)
    {
        if (type == 0)
        {
            ++g_FarmCharmCount;
            g_ItemNotice = L"퇴비 부적 획득 · 작물 성장 시간 단축";
        }
        else if (type == 1)
        {
            ++g_WeaponShardCount;
            g_ItemNotice = L"뿌리 파편 획득 · 무기 공격력 강화";
        }
        else
        {
            ++g_HealingHerbCount;
            g_ItemNotice = L"회복 약초 획득 · H 키로 사용";
        }
        g_ItemNoticeTimer = 4.0f;
    }

    void WorldToFarmScreen(float x, float y, float* sx, float* sy)
    {
        const float dx = x - kFarm.x, dy = y - kFarm.y;
        *sx = (dx - dy) * kInvSqrtTwo;
        *sy = (dx + dy) * kInvSqrtTwo;
    }

    WorldPoint FarmScreenToWorld(float x, float y)
    {
        WorldPoint point = { kFarm.x + (x + y) * kInvSqrtTwo, kFarm.y + (y - x) * kInvSqrtTwo };
        return point;
    }

    bool IsInsideFarm(float x, float y)
    {
        float screenX, screenY;
        WorldToFarmScreen(x, y, &screenX, &screenY);
        return std::abs(screenX) <= kFarmHalfWidth && std::abs(screenY) <= kFarmHalfHeight;
    }

    WorldPoint MapScreenToWorld(float screenX, float screenY)
    {
        WorldPoint point = {
            kBackdropCenter.x + (screenX + screenY) * kInvSqrtTwo,
            kBackdropCenter.y + (screenY - screenX) * kInvSqrtTwo
        };
        return point;
    }

    void DrawFrontierRubble()
    {
        const float halfWidth = g_WaterFlowing ? kExpandedRegionHalfWidth : kOpenRegionHalfWidth;
        const float halfHeight = g_WaterFlowing ? kExpandedRegionHalfHeight : kOpenRegionHalfHeight;
        const float spacing = 95.0f;
        const int columns = static_cast<int>((halfWidth * 2.0f) / spacing);
        const int rows = static_cast<int>((halfHeight * 2.0f) / spacing);
        for (int i = 0; i <= columns; ++i)
        {
            const float x = -halfWidth + spacing * i;
            const WorldPoint top = MapScreenToWorld(x, -halfHeight);
            const WorldPoint bottom = MapScreenToWorld(x, halfHeight);
            float sx, sy;
            WorldToScreen(top.x, top.y, &sx, &sy);
            g_Renderer->DrawSolidRectSized(sx, sy, 46.0f, 24.0f, 0.25f, 0.22f, 0.17f, 1.0f);
            g_Renderer->DrawEllipse(sx, sy + 16.0f, 46.0f, 12.0f, 0.38f, 0.34f, 0.27f, 1.0f);
            WorldToScreen(bottom.x, bottom.y, &sx, &sy);
            g_Renderer->DrawSolidRectSized(sx, sy, 46.0f, 24.0f, 0.25f, 0.22f, 0.17f, 1.0f);
            g_Renderer->DrawEllipse(sx, sy + 16.0f, 46.0f, 12.0f, 0.38f, 0.34f, 0.27f, 1.0f);
        }
        for (int i = 0; i <= rows; ++i)
        {
            const float y = -halfHeight + spacing * i;
            const WorldPoint left = MapScreenToWorld(-halfWidth, y);
            const WorldPoint right = MapScreenToWorld(halfWidth, y);
            float sx, sy;
            WorldToScreen(left.x, left.y, &sx, &sy);
            g_Renderer->DrawSolidRectSized(sx, sy, 46.0f, 24.0f, 0.25f, 0.22f, 0.17f, 1.0f);
            g_Renderer->DrawEllipse(sx, sy + 16.0f, 46.0f, 12.0f, 0.38f, 0.34f, 0.27f, 1.0f);
            WorldToScreen(right.x, right.y, &sx, &sy);
            g_Renderer->DrawSolidRectSized(sx, sy, 46.0f, 24.0f, 0.25f, 0.22f, 0.17f, 1.0f);
            g_Renderer->DrawEllipse(sx, sy + 16.0f, 46.0f, 12.0f, 0.38f, 0.34f, 0.27f, 1.0f);
        }
    }

    void DrawFarm()
    {
        float sx, sy;
        WorldToScreen(kFarm.x, kFarm.y, &sx, &sy);
        g_Renderer->DrawShadow(sx, sy - 4.0f, 155.0f, 105.0f, 0.62f);
        g_Renderer->DrawSolidRectSized(sx, sy, 142.0f, 92.0f, 0.20f, 0.12f, 0.075f, 0.98f);
        for (int row = 0; row < 3; ++row)
        {
            const float plotY = (row - 1) * 52.0f;
            for (int column = 0; column < 3; ++column)
            {
                const float plotX = (column - 1) * 82.0f;
                float plotSX, plotSY;
                const WorldPoint plot = FarmScreenToWorld(plotX, plotY);
                WorldToScreen(plot.x, plot.y, &plotSX, &plotSY);
                const bool planted = g_PlantedPlots[row][column];
                const bool tilled = g_TilledPlots[row][column];
                const float maturity = planted ? ClampUnit(g_PlotGrowth[row][column] /
                    MaxFloat(1.8f, 5.0f - 0.65f * g_FarmCharmCount)) : 0.0f;
                g_Renderer->DrawSolidRectSized(plotSX, plotSY, 29.0f, 16.0f,
                    planted ? 0.21f : (tilled ? 0.27f : 0.34f), planted ? 0.27f : 0.20f, 0.12f, 1.0f);
                g_Renderer->DrawSolidRectSized(plotSX, plotSY - 15.0f, 29.0f, 2.0f, 0.55f, 0.42f, 0.24f, 1.0f);
                if (planted)
                {
                    for (int sprout = -1; sprout <= 1; ++sprout)
                    {
                        const float cropX = plotSX + sprout * 14.0f;
                        const float sway = std::sin(g_SceneTime * 2.0f + sprout + row) * 2.0f;
                        const float plantHeight = 4.0f + maturity * 8.0f;
                        g_Renderer->DrawSolidRectSized(cropX, plotSY + 2.0f + plantHeight * 0.5f + sway,
                            2.0f, plantHeight * 0.5f, 0.22f, 0.48f, 0.22f, 1.0f);
                        if (maturity > 0.3f)
                        {
                            const float leafSize = 2.0f + maturity * 4.0f;
                            g_Renderer->DrawEllipse(cropX - leafSize, plotSY + 4.0f + plantHeight + sway,
                                leafSize, 2.0f + maturity * 1.5f, 0.43f, 0.64f, 0.28f, 1.0f);
                            g_Renderer->DrawEllipse(cropX + leafSize, plotSY + 7.0f + plantHeight + sway,
                                leafSize, 2.0f + maturity * 1.5f, 0.52f, 0.72f, 0.32f, 1.0f);
                        }
                        if (maturity >= 1.0f)
                            g_Renderer->DrawEllipse(cropX, plotSY + 11.0f + plantHeight, 3.0f, 3.0f, 0.92f, 0.75f, 0.25f, 1.0f);
                    }
                }
            }
        }
        const float labelX = sx + g_WindowWidth * 0.5f - 72.0f;
        const float labelY = g_WindowHeight * 0.5f - sy - kFarmHalfHeight - 44.0f;
        g_Renderer->DrawHudText(L"경작지 · F 경작/수확", labelX, labelY, 150.0f);
    }

    void DrawFrontierFog()
    {
        const float viewHalfWidth = g_WindowWidth * 0.5f;
        const float viewHalfHeight = g_WindowHeight * 0.5f;
        const float backdropHalfWidth = g_WaterFlowing ? kExpandedRegionHalfWidth : 1350.0f;
        const float backdropHalfHeight = g_WaterFlowing ? kExpandedRegionHalfHeight : 900.0f;
        const float cameraOffsetX = g_PlayerX - kBackdropCenter.x;
        const float cameraOffsetY = g_PlayerY - kBackdropCenter.y;
        const float cameraScreenX = (cameraOffsetX - cameraOffsetY) * kInvSqrtTwo;
        const float cameraScreenY = (cameraOffsetX + cameraOffsetY) * kInvSqrtTwo;
        const float sceneHalfExtentX = backdropHalfWidth;
        const float sceneHalfExtentY = backdropHalfHeight;
        const float edgeX = sceneHalfExtentX - std::abs(cameraScreenX);
        const float edgeY = sceneHalfExtentY - std::abs(cameraScreenY);
        const float leftExtent = cameraScreenX < 0.0f ? MinFloat(viewHalfWidth, MaxFloat(0.0f, viewHalfWidth - edgeX)) : 0.0f;
        const float rightExtent = cameraScreenX > 0.0f ? MinFloat(viewHalfWidth, MaxFloat(0.0f, viewHalfWidth - edgeX)) : 0.0f;
        const float topExtent = cameraScreenY > 0.0f ? MinFloat(viewHalfHeight, MaxFloat(0.0f, viewHalfHeight - edgeY)) : 0.0f;
        const float bottomExtent = cameraScreenY < 0.0f ? MinFloat(viewHalfHeight, MaxFloat(0.0f, viewHalfHeight - edgeY)) : 0.0f;
        // Continuous, layered fog curtain: soft wisps plus a low-contrast veil over locked land.
        if (leftExtent > 0.0f)
        {
            g_Renderer->DrawSolidRectSized(-viewHalfWidth + leftExtent * 0.5f, 0.0f,
                leftExtent * 0.5f, viewHalfHeight, 0.38f, 0.48f, 0.50f, 0.18f);
            for (int i = 0; i < 6; ++i)
            {
                const float x = -viewHalfWidth + leftExtent + 8.0f + 18.0f * std::sin(g_SceneTime * 0.45f + i * 2.1f);
                const float y = -viewHalfHeight + 45.0f + i * (g_WindowHeight - 90.0f) / 5.0f;
                const float phase = 0.5f + 0.5f * std::sin(g_SceneTime * 0.55f + i * 1.8f);
                g_Renderer->DrawFrontierFog(x, y, 126.0f, 45.0f + 12.0f * phase, 0.31f, g_SceneTime * 0.012f, 1.5708f);
            }
        }
        if (rightExtent > 0.0f)
        {
            g_Renderer->DrawSolidRectSized(viewHalfWidth - rightExtent * 0.5f, 0.0f, rightExtent * 0.5f, viewHalfHeight, 0.38f, 0.48f, 0.50f, 0.18f);
            for (int i = 0; i < 6; ++i)
                g_Renderer->DrawFrontierFog(viewHalfWidth - rightExtent - 8.0f, -viewHalfHeight + 45.0f + i * (g_WindowHeight - 90.0f) / 5.0f,
                    126.0f, 52.0f, 0.34f, -g_SceneTime * 0.01f, 1.5708f);
        }
        if (topExtent > 0.0f)
        {
            g_Renderer->DrawSolidRectSized(0.0f, viewHalfHeight - topExtent * 0.5f, viewHalfWidth, topExtent * 0.5f, 0.38f, 0.48f, 0.50f, 0.18f);
            for (int i = 0; i < 8; ++i)
                g_Renderer->DrawFrontierFog(-viewHalfWidth + i * g_WindowWidth / 7.0f, viewHalfHeight - topExtent - 8.0f,
                    98.0f, 52.0f, 0.32f, g_SceneTime * 0.01f);
        }
        if (bottomExtent > 0.0f)
        {
            g_Renderer->DrawSolidRectSized(0.0f, -viewHalfHeight + bottomExtent * 0.5f, viewHalfWidth, bottomExtent * 0.5f, 0.38f, 0.48f, 0.50f, 0.18f);
            for (int i = 0; i < 8; ++i)
                g_Renderer->DrawFrontierFog(-viewHalfWidth + i * g_WindowWidth / 7.0f, -viewHalfHeight + bottomExtent + 8.0f,
                    98.0f, 52.0f, 0.32f, -g_SceneTime * 0.01f);
        }
    }

    void GetMonsterWorldPosition(float* x, float* y)
    {
        float lungeProgress = 0.0f;
        if (g_MonsterAttackState == MonsterCharging)
            lungeProgress = 1.0f - ClampUnit(g_MonsterAttackTimer / 0.34f);
        else if (g_MonsterAttackState == MonsterRecovering)
            lungeProgress = ClampUnit(g_MonsterAttackTimer / 0.42f);
        *x = kMonster.x + g_MonsterChargeDirectionX * 250.0f * lungeProgress;
        *y = kMonster.y + g_MonsterChargeDirectionY * 250.0f * lungeProgress;
    }

    float ScreenAttackAngle(float faceX, float faceY)
    {
        return std::atan2(faceY, faceX);
    }

    bool IsInFrontArc(float targetX, float targetY, float range, float halfWidth,
        float facingX, float facingY)
    {
        float screenX, screenY;
        WorldToScreen(targetX, targetY, &screenX, &screenY);
        const float forward = screenX * facingX + screenY * facingY;
        const float side = std::abs(screenX * facingY - screenY * facingX);
        return forward >= 0.0f && forward <= range && side <= halfWidth;
    }

    void GetTotoWorldPosition(float* x, float* y)
    {
        if (!g_TotoFollowing)
        {
            *x = g_TotoWorldX;
            *y = g_TotoWorldY;
            return;
        }
        const float screenX = -g_FacingX * 82.0f;
        const float screenY = -g_FacingY * 46.0f - 26.0f;
        *x = g_PlayerX + (screenX + screenY) * kInvSqrtTwo;
        *y = g_PlayerY + (screenY - screenX) * kInvSqrtTwo;
    }

    void DrawWorld()
    {
        float sx, sy;
        WorldToScreen(kBackdropCenter.x, kBackdropCenter.y, &sx, &sy);
        const float worldBackdropHalfWidth = g_WaterFlowing ? kExpandedRegionHalfWidth : 1350.0f;
        const float worldBackdropHalfHeight = g_WaterFlowing ? kExpandedRegionHalfHeight : 900.0f;
        g_Renderer->DrawBackdrop(sx, sy, worldBackdropHalfWidth, worldBackdropHalfHeight);
        DrawFrontierRubble();

        WorldToScreen(-630.0f, 30.0f, &sx, &sy);
        g_Renderer->DrawShadow(sx, sy - 25.0f, 100.0f, 27.0f, 0.62f);
        g_Renderer->DrawProp(1, 1, sx, sy + 56.0f, 93.0f, 112.0f);

        WorldToScreen(kCompass.x, kCompass.y, &sx, &sy);
        g_Renderer->DrawShadow(sx, sy - 12.0f, 44.0f, 18.0f, 0.70f);
        g_Renderer->DrawProp(0, g_CompassAwake ? 2 : 0, sx, sy + 15.0f, 43.0f, 52.0f);
        if (g_CompassAwake) g_Renderer->AddPointLight(sx, sy + 15.0f, 220.0f, 1.0f, 0.55f, 0.20f, 0.52f);

        DrawFarm();

        for (int i = 0; i < 12; ++i)
        {
            if (!g_WorldDrops[i].active) continue;
            WorldToScreen(g_WorldDrops[i].position.x, g_WorldDrops[i].position.y, &sx, &sy);
            g_Renderer->DrawShadow(sx, sy - 9.0f, 15.0f, 6.0f, 0.55f);
            if (g_WorldDrops[i].type == 0)
                g_Renderer->DrawEllipse(sx, sy + 9.0f, 10.0f, 9.0f, 0.73f, 0.50f, 0.22f, 1.0f);
            else if (g_WorldDrops[i].type == 1)
            {
                g_Renderer->DrawSolidRectSized(sx, sy + 9.0f, 5.0f, 12.0f, 0.32f, 0.72f, 0.66f, 1.0f);
                g_Renderer->DrawEllipse(sx, sy + 9.0f, 4.0f, 8.0f, 0.80f, 0.95f, 0.72f, 1.0f);
            }
            else
                g_Renderer->DrawEllipse(sx, sy + 9.0f, 9.0f, 8.0f, 0.75f, 0.22f, 0.20f, 1.0f);
        }

        if (!g_MoleRescued)
        {
            WorldToScreen(kMole.x, kMole.y, &sx, &sy);
            g_Renderer->DrawShadow(sx, sy - 19.0f, 39.0f, 15.0f, 0.68f);
            g_Renderer->DrawCharacter(1, 0, static_cast<int>(g_SceneTime * 4.0f) % 4,
                sx, sy + 22.0f, 39.0f, 47.0f);
            g_Renderer->DrawTextBitmap(L"토토", sx + g_WindowWidth * 0.5f - 18.0f,
                sy + g_WindowHeight * 0.5f + 66.0f);
        }

        if (!g_MonsterDefeated && g_CompassAwake && g_MoleRescued && g_SeedPlanted)
        {
            float monsterX, monsterY;
            GetMonsterWorldPosition(&monsterX, &monsterY);
            WorldToScreen(monsterX, monsterY, &sx, &sy);

            if (g_MonsterAttackState == MonsterTelegraph)
            {
                float warningX, warningY;
                WorldToScreen(g_MonsterChargeTarget.x, g_MonsterChargeTarget.y, &warningX, &warningY);
                const float warningPulse = 0.34f + 0.28f * std::sin(g_SceneTime * 18.0f);
                g_Renderer->DrawCombatEffect(2, warningX, warningY, 74.0f, 42.0f,
                    ScreenAttackAngle(g_MonsterChargeDirectionX - g_MonsterChargeDirectionY,
                        g_MonsterChargeDirectionX + g_MonsterChargeDirectionY), warningPulse,
                    1.0f, 0.35f, 0.28f);
                g_Renderer->AddPointLight(warningX, warningY, 150.0f, 0.95f, 0.15f, 0.10f, warningPulse * 0.55f);
            }
            else if (g_MonsterAttackState == MonsterCharging)
            {
                const float faceX = (g_MonsterChargeDirectionX - g_MonsterChargeDirectionY) * kInvSqrtTwo;
                const float faceY = (g_MonsterChargeDirectionX + g_MonsterChargeDirectionY) * kInvSqrtTwo;
                g_Renderer->DrawCombatEffect(2, sx + faceX * 46.0f, sy + faceY * 24.0f,
                    69.0f, 35.0f, ScreenAttackAngle(faceX, faceY), 0.88f, 1.0f, 0.55f, 0.45f);
            }

            g_Renderer->DrawShadow(sx, sy - 28.0f, 54.0f, 23.0f, 0.78f);
            g_Renderer->DrawProp(3, (g_MonsterHealth < 3 || g_MonsterAttackState == MonsterCharging) ? 2 : 1,
                sx, sy + 42.0f, 58.0f, 73.0f);
            if (g_MonsterHitTimer > 0.0f)
                g_Renderer->AddPointLight(sx, sy + 38.0f, 125.0f, 1.0f, 0.54f, 0.20f, g_MonsterHitTimer * 2.6f);
            g_Renderer->DrawSolidRectSized(sx, sy + 96.0f, 31.0f, 4.0f, 0.20f, 0.08f, 0.06f, 0.92f);
            const float monsterHealthRatio = ClampUnit(g_MonsterHealth / 3.0f);
            g_Renderer->DrawSolidRectSized(sx - 31.0f + 62.0f * monsterHealthRatio, sy + 96.0f,
                62.0f * monsterHealthRatio, 3.0f, 0.76f, 0.23f, 0.10f, 0.95f);
        }

        if (g_MonsterImpactTimer > 0.0f)
        {
            float impactX, impactY;
            WorldToScreen(g_MonsterImpactPoint.x, g_MonsterImpactPoint.y, &impactX, &impactY);
            const float fade = ClampUnit(g_MonsterImpactTimer / 0.22f);
            g_Renderer->DrawCombatEffect(0, impactX, impactY, 70.0f, 42.0f,
                ScreenAttackAngle(g_PlayerAttackFacingX, g_PlayerAttackFacingY), fade);
        }

        WorldToScreen(kSluice.x, kSluice.y, &sx, &sy);
        g_Renderer->DrawShadow(sx, sy - 20.0f, 57.0f, 21.0f, 0.72f);
        g_Renderer->DrawProp(2, g_WaterFlowing ? 3 : 0, sx, sy + 32.0f, 62.0f, 74.0f);
        if (g_WaterFlowing) g_Renderer->AddPointLight(sx, sy + 25.0f, 245.0f, 0.22f, 0.77f, 0.84f, 0.36f);

        WorldToScreen(g_PlayerX, g_PlayerY, &sx, &sy);
        if (g_IsMoving && static_cast<int>(g_WalkTime * 7.0f) % 3 == 0)
            g_Renderer->AddPointLight(sx, sy + 28.0f, 90.0f, 0.82f, 0.54f, 0.30f, 0.08f);
        g_Renderer->DrawShadow(sx, sy - 24.0f, 33.0f, 17.0f, 0.86f);
        float playerDrawX = sx;
        float playerDrawY = sy + 31.0f;
        int playerFrame = g_IsMoving ? static_cast<int>(g_WalkTime * 8.0f) % 4 : 0;
        if (g_PlayerAttackTimer > 0.0f)
        {
            const float progress = 1.0f - ClampUnit(g_PlayerAttackTimer / 0.30f);
            const float lunge = std::sin(progress * 3.14159265f) * 15.0f;
            playerDrawX += g_PlayerAttackFacingX * lunge;
            playerDrawY += g_PlayerAttackFacingY * lunge;
            playerFrame = progress < 0.48f ? 1 : 2;
            const float effectX = sx + g_PlayerAttackFacingX * 72.0f;
            const float effectY = sy + 28.0f + g_PlayerAttackFacingY * 50.0f;
            const float fade = std::sin(progress * 3.14159265f);
            const bool verticalSwing = std::abs(g_PlayerAttackFacingY) > 0.5f;
            g_Renderer->DrawCombatEffect(0, effectX, effectY,
                verticalSwing ? 42.0f : 88.0f, verticalSwing ? 88.0f : 42.0f,
                ScreenAttackAngle(g_PlayerAttackFacingX, g_PlayerAttackFacingY), fade);
            g_Renderer->AddPointLight(effectX, effectY, 125.0f, 0.95f, 0.60f, 0.20f, fade * 0.70f);
        }
        if (g_PlayerHitFlash > 0.0f && static_cast<int>(g_PlayerHitFlash * 30.0f) % 2 == 0)
            g_Renderer->AddPointLight(sx, sy + 20.0f, 110.0f, 1.0f, 0.10f, 0.08f, 0.72f);
        // Keep the original portrait display ratio and align each pose by its feet.
        const int playerDirection = g_PlayerAttackTimer > 0.0f ? g_PlayerAttackDirection : g_PlayerDirection;
        g_Renderer->DrawCharacter(0, playerDirection, playerFrame, playerDrawX, playerDrawY, 42.0f, 56.0f);
        if (g_AttackFlash > 0.0f)
        {
            g_Renderer->AddPointLight(sx + g_PlayerAttackFacingX * 44.0f,
                sy + 20.0f + g_PlayerAttackFacingY * 30.0f, 125.0f, 1.0f, 0.70f, 0.28f, 0.48f);
        }

        if (g_MoleRescued)
        {
            float totoWorldX = 0.0f, totoWorldY = 0.0f;
            float totoSX = 0.0f, totoSY = 0.0f;
            if (g_TotoAttackTimer > 0.0f)
            {
                const float progress = 1.0f - ClampUnit(g_TotoAttackTimer / 0.58f);
                const float burrowProgress = ClampUnit(progress / 0.74f);
                totoWorldX = g_TotoAttackStart.x + (g_TotoAttackTarget.x - g_TotoAttackStart.x) * burrowProgress;
                totoWorldY = g_TotoAttackStart.y + (g_TotoAttackTarget.y - g_TotoAttackStart.y) * burrowProgress;
                WorldToScreen(totoWorldX, totoWorldY, &totoSX, &totoSY);
                const float dustPulse = std::sin(progress * 3.14159265f);
                g_Renderer->DrawCombatEffect(1, totoSX, totoSY - 8.0f,
                    72.0f, 54.0f, 0.0f, dustPulse);
                if (progress > 0.72f)
                    g_Renderer->DrawCharacter(1, 0, static_cast<int>(g_SceneTime * 8.0f) % 4,
                        totoSX, totoSY + 20.0f, 39.0f, 46.0f);
            }
            else
            {
                GetTotoWorldPosition(&totoWorldX, &totoWorldY);
                if (g_TotoImpactTimer > 0.0f)
                {
                    totoWorldX = g_TotoAttackTarget.x;
                    totoWorldY = g_TotoAttackTarget.y;
                }
                WorldToScreen(totoWorldX, totoWorldY, &totoSX, &totoSY);
                g_Renderer->DrawShadow(totoSX, totoSY - 18.0f, 38.0f, 15.0f, 0.73f);
                const int totoDirection = g_TotoFollowing ? g_PlayerDirection : 0;
                g_Renderer->DrawCharacter(1, totoDirection, static_cast<int>(g_SceneTime * 4.0f) % 4,
                    totoSX, totoSY + 20.0f, 39.0f, 46.0f);
            }
            if (g_TotoImpactTimer > 0.0f)
            {
                float impactX, impactY;
                WorldToScreen(g_TotoImpactPoint.x, g_TotoImpactPoint.y, &impactX, &impactY);
                const float fade = ClampUnit(g_TotoImpactTimer / 0.22f);
                g_Renderer->DrawCombatEffect(1, impactX, impactY - 8.0f, 82.0f, 58.0f, 0.0f, fade);
            }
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
        case 3: return L"[스페이스] 뿌리 농기구 베기로 마물 처치";
        case 4: return g_PlayerLevel < 3
            ? L"밭과 전투로 레벨 3 달성 · 수문 지역 해금"
            : L"[G] 수문을 열어 다음 지역으로 이동";
        default: return L"물길 복구 완료 · 안개숲으로 향하세요";
        }
    }

    std::wstring ControlHint()
    {
        std::wstring hint = L"WASD 이동 · G 조사 · F 경작/수확 · Space 공격 · H 회복";
        if (g_MoleRescued) hint += L" · Q 토토 대기/합류";
        return hint;
    }

    void DrawHud()
    {
        const float panelWidth = g_WindowWidth * 0.52f;
        const float textMaxWidth = panelWidth - 56.0f;
        g_Renderer->DrawHudPanel(12.0f, 10.0f, panelWidth, 132.0f);
        g_Renderer->DrawHudPanel(12.0f, g_WindowHeight - 101.0f, panelWidth, 88.0f);
        g_Renderer->DrawHudText(L"생명의 경작자 · 잿바람 변경지", 30.0f, 27.0f, textMaxWidth);
        g_Renderer->DrawHudText(QuestObjective(), 30.0f, 51.0f, textMaxWidth);
        g_Renderer->DrawHudText(ControlHint(), 30.0f, g_WindowHeight - 94.0f, textMaxWidth);
        std::wstringstream status;
        status << L"생명력 " << static_cast<int>(g_PlayerHealth) << L" / 5";
        if (g_QuestStep == 3 && g_MonsterAttackState == MonsterTelegraph)
            status << L" · 돌진! 옆으로 피하세요";
        else if (g_RespawnMessageTimer > 0.0f)
            status << L" · 야영지에서 회복";
        status << (g_MoleRescued ? (g_TotoFollowing ? L" · 토토 동행" : L" · 토토 대기") : L" · 토토를 찾아보세요");
        g_Renderer->DrawHudText(status.str(), 30.0f, 75.0f, textMaxWidth);
        std::wstringstream progress;
        progress << L"레벨 " << g_PlayerLevel << L" · 경험치 " << g_Experience << L" / " << g_NextLevelExperience;
        progress << L" · 경작 부적 " << g_FarmCharmCount << L" · 무기 파편 " << g_WeaponShardCount << L" · 약초 " << g_HealingHerbCount;
        g_Renderer->DrawHudText(progress.str(), 30.0f, 99.0f, textMaxWidth);
        if (g_ItemNoticeTimer > 0.0f)
                g_Renderer->DrawHudText(g_ItemNotice, 30.0f, g_WindowHeight - 70.0f, textMaxWidth);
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
            if (g_PlayerLevel < 3)
            {
                g_ItemNotice = L"수문 장치가 반응하지 않습니다 · 레벨 3 필요";
                g_ItemNoticeTimer = 3.5f;
                return;
            }
            g_WaterFlowing = true; g_QuestStep = 5;
            g_ItemNotice = L"레벨 3 달성 · 안개숲 길이 열렸습니다!";
            g_ItemNoticeTimer = 5.0f;
        }
    }

    void PlantSeed()
    {
        if (!IsInsideFarm(g_PlayerX, g_PlayerY)) return;
        float farmX, farmY;
        WorldToFarmScreen(g_PlayerX, g_PlayerY, &farmX, &farmY);
        const int column = static_cast<int>(std::round(farmX / 82.0f)) + 1;
        const int row = static_cast<int>(std::round(farmY / 52.0f)) + 1;
        if (row >= 0 && row < 3 && column >= 0 && column < 3)
        {
            if (!g_PlantedPlots[row][column])
            {
                g_TilledPlots[row][column] = true;
                g_PlantedPlots[row][column] = true;
                g_PlotGrowth[row][column] = 0.0f;
                g_SeedPlanted = true;
                AddExperience(5);
                if (g_QuestStep == 2) g_QuestStep = 3;
                g_ItemNotice = L"씨앗을 심었습니다 · 작물이 자라면 F로 수확";
                g_ItemNoticeTimer = 2.5f;
            }
            else
            {
                const float growTime = MaxFloat(1.8f, 5.0f - 0.65f * g_FarmCharmCount);
                if (g_PlotGrowth[row][column] < growTime)
                {
                    g_ItemNotice = L"작물이 자라는 중입니다";
                    g_ItemNoticeTimer = 1.5f;
                    return;
                }
                g_PlantedPlots[row][column] = false;
                g_PlotGrowth[row][column] = 0.0f;
                AddExperience(15);
                g_ItemNotice = L"작물 수확 · 경험치 +15";
                g_ItemNoticeTimer = 2.5f;
                const float roll = std::sin(g_SceneTime * 13.7f + row * 4.1f + column * 9.3f) * 0.5f + 0.5f;
                if (roll < 0.34f) SpawnDrop(0, g_PlayerX + 95.0f, g_PlayerY - 35.0f);
                else if (roll < 0.52f) SpawnDrop(2, g_PlayerX + 95.0f, g_PlayerY - 35.0f);
            }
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

    void DamageMonster(float x, float y)
    {
        if (g_QuestStep != 3 || g_MonsterDefeated) return;
        const int damage = 1 + (g_WeaponShardCount > 0 ? 1 : 0);
        g_MonsterHealth -= damage;
        AddExperience(6);
        g_MonsterHitTimer = 0.22f;
        g_MonsterImpactTimer = 0.22f;
        g_MonsterImpactPoint.x = x;
        g_MonsterImpactPoint.y = y;
        if (g_MonsterHealth <= 0)
        {
            AddExperience(30);
            SpawnDrop(1, x + 92.0f, y + 30.0f);
            SpawnDrop(2, x - 92.0f, y - 30.0f);
            g_MonsterDefeated = true;
            g_MonsterAttackState = MonsterDefeated;
            g_QuestStep = 4;
        }
    }

    void DamagePlayer()
    {
        if (g_PlayerInvulnerableTimer > 0.0f) return;
        --g_PlayerHealth;
        g_PlayerHitFlash = 0.42f;
        g_PlayerInvulnerableTimer = 0.88f;
        g_PlayerX -= g_MonsterChargeDirectionX * 82.0f;
        g_PlayerY -= g_MonsterChargeDirectionY * 82.0f;
        if (g_PlayerHealth <= 0.0f)
        {
            g_PlayerHealth = 5.0f;
            g_PlayerX = kStartingCamp.x;
            g_PlayerY = kStartingCamp.y;
            g_RespawnMessageTimer = 2.5f;
            g_PlayerInvulnerableTimer = 2.0f;
        }
    }

    void StartTotoAttack()
    {
        GetTotoWorldPosition(&g_TotoAttackStart.x, &g_TotoAttackStart.y);
        GetMonsterWorldPosition(&g_TotoAttackTarget.x, &g_TotoAttackTarget.y);
        g_TotoAttackTimer = 0.58f;
        g_TotoAttackCooldown = 1.75f;
        g_TotoAttackHitApplied = false;
    }

    void Attack()
    {
        if (g_PlayerAttackCooldown > 0.0f || g_PlayerHitFlash > 0.25f) return;
        g_PlayerAttackFacingX = g_FacingX;
        g_PlayerAttackFacingY = g_FacingY;
        g_PlayerAttackDirection = g_PlayerDirection;
        g_PlayerAttackTimer = 0.30f;
        g_PlayerAttackCooldown = 0.44f;
        g_AttackFlash = 0.24f;
        float monsterX, monsterY;
        GetMonsterWorldPosition(&monsterX, &monsterY);
        if (g_QuestStep == 3 && IsInFrontArc(monsterX, monsterY, 172.0f, 92.0f,
            g_PlayerAttackFacingX, g_PlayerAttackFacingY))
            DamageMonster(monsterX, monsterY);
    }

    void UpdateCombat(float dt)
    {
        if (g_PlayerAttackTimer > 0.0f) g_PlayerAttackTimer -= dt;
        if (g_PlayerAttackCooldown > 0.0f) g_PlayerAttackCooldown -= dt;
        if (g_AttackFlash > 0.0f) g_AttackFlash -= dt;
        if (g_PlayerInvulnerableTimer > 0.0f) g_PlayerInvulnerableTimer -= dt;
        if (g_PlayerHitFlash > 0.0f) g_PlayerHitFlash -= dt;
        if (g_RespawnMessageTimer > 0.0f) g_RespawnMessageTimer -= dt;
        if (g_MonsterHitTimer > 0.0f) g_MonsterHitTimer -= dt;
        if (g_MonsterImpactTimer > 0.0f) g_MonsterImpactTimer -= dt;
        if (g_TotoImpactTimer > 0.0f) g_TotoImpactTimer -= dt;

        if (g_TotoAttackTimer > 0.0f)
        {
            g_TotoAttackTimer -= dt;
            if (!g_TotoAttackHitApplied && g_TotoAttackTimer <= 0.18f)
            {
                g_TotoAttackHitApplied = true;
                g_TotoImpactPoint = g_TotoAttackTarget;
                g_TotoImpactTimer = 0.22f;
                DamageMonster(g_TotoAttackTarget.x, g_TotoAttackTarget.y);
            }
            if (g_TotoAttackTimer < 0.0f) g_TotoAttackTimer = 0.0f;
        }

        if (g_QuestStep != 3 || g_MonsterDefeated) return;

        if (g_MoleRescued && g_TotoAttackTimer <= 0.0f)
        {
            if (g_TotoAttackCooldown > 0.0f) g_TotoAttackCooldown -= dt;
            float totoX, totoY;
            GetTotoWorldPosition(&totoX, &totoY);
            float monsterX, monsterY;
            GetMonsterWorldPosition(&monsterX, &monsterY);
            if (g_TotoAttackCooldown <= 0.0f && Distance(totoX, totoY, monsterX, monsterY) < 350.0f)
                StartTotoAttack();
        }

        switch (g_MonsterAttackState)
        {
        case MonsterWaiting:
            g_MonsterAttackTimer -= dt;
            if (g_MonsterAttackTimer <= 0.0f && Distance(g_PlayerX, g_PlayerY, kMonster.x, kMonster.y) < 670.0f)
            {
                const float dx = g_PlayerX - kMonster.x;
                const float dy = g_PlayerY - kMonster.y;
                const float distance = std::sqrt(dx * dx + dy * dy);
                if (distance > 0.001f)
                {
                    g_MonsterChargeDirectionX = dx / distance;
                    g_MonsterChargeDirectionY = dy / distance;
                }
                g_MonsterChargeTarget.x = g_PlayerX;
                g_MonsterChargeTarget.y = g_PlayerY;
                g_MonsterAttackTimer = 0.68f;
                g_MonsterAttackState = MonsterTelegraph;
            }
            break;
        case MonsterTelegraph:
            g_MonsterAttackTimer -= dt;
            if (g_MonsterAttackTimer <= 0.0f)
            {
                g_MonsterAttackTimer = 0.34f;
                g_MonsterDamageApplied = false;
                g_MonsterAttackState = MonsterCharging;
            }
            break;
        case MonsterCharging:
        {
            g_MonsterAttackTimer -= dt;
            const float progress = 1.0f - ClampUnit(g_MonsterAttackTimer / 0.34f);
            float currentX, currentY;
            GetMonsterWorldPosition(&currentX, &currentY);
            if (!g_MonsterDamageApplied && progress > 0.30f &&
                Distance(g_PlayerX, g_PlayerY, currentX, currentY) < 102.0f)
            {
                g_MonsterDamageApplied = true;
                DamagePlayer();
            }
            if (g_MonsterAttackTimer <= 0.0f)
            {
                g_MonsterAttackTimer = 0.42f;
                g_MonsterAttackState = MonsterRecovering;
            }
            break;
        }
        case MonsterRecovering:
            g_MonsterAttackTimer -= dt;
            if (g_MonsterAttackTimer <= 0.0f)
            {
                g_MonsterAttackTimer = 1.05f;
                g_MonsterAttackState = MonsterWaiting;
            }
            break;
        case MonsterDefeated:
            break;
        }
    }

    void Update(int)
    {
        const int now = glutGet(GLUT_ELAPSED_TIME);
        float dt = static_cast<float>(now - g_LastUpdateTime) / 1000.0f;
        g_LastUpdateTime = now;
        if (dt > 0.05f) dt = 0.05f;
        g_SceneTime += dt;
        if (g_ItemNoticeTimer > 0.0f) g_ItemNoticeTimer -= dt;
        UpdateCombat(dt);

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
        const float backdropHalfWidth = g_WaterFlowing ? kExpandedRegionHalfWidth : kOpenRegionHalfWidth;
        const float backdropHalfHeight = g_WaterFlowing ? kExpandedRegionHalfHeight : kOpenRegionHalfHeight;
        const float cameraMarginX = g_WindowWidth * 0.5f - 80.0f;
        const float cameraMarginY = g_WindowHeight * 0.5f - 80.0f;
        const float worldLimitX = MaxFloat(0.0f, backdropHalfWidth - cameraMarginX);
        const float worldLimitY = MaxFloat(0.0f, backdropHalfHeight - cameraMarginY);
        const float relativeX = g_PlayerX - kBackdropCenter.x;
        const float relativeY = g_PlayerY - kBackdropCenter.y;
        const float cameraX = (relativeX - relativeY) * kInvSqrtTwo;
        const float cameraY = (relativeX + relativeY) * kInvSqrtTwo;
        const float clampedX = ClampFloat(cameraX, -worldLimitX, worldLimitX);
        const float clampedY = ClampFloat(cameraY, -worldLimitY, worldLimitY);
        if (clampedX != cameraX || clampedY != cameraY)
        {
            g_PlayerX = kBackdropCenter.x + (clampedX + clampedY) * kInvSqrtTwo;
            g_PlayerY = kBackdropCenter.y + (clampedY - clampedX) * kInvSqrtTwo;
        }
        const float growTime = MaxFloat(1.8f, 5.0f - 0.65f * g_FarmCharmCount);
        for (int row = 0; row < 3; ++row)
            for (int column = 0; column < 3; ++column)
                if (g_PlantedPlots[row][column] && g_PlotGrowth[row][column] < growTime)
                    g_PlotGrowth[row][column] = MinFloat(growTime, g_PlotGrowth[row][column] + dt);
        for (int i = 0; i < 12; ++i)
        {
            if (g_WorldDrops[i].active && Distance(g_PlayerX, g_PlayerY,
                g_WorldDrops[i].position.x, g_WorldDrops[i].position.y) < 78.0f)
            {
                CollectDrop(g_WorldDrops[i].type);
                g_WorldDrops[i].active = false;
            }
        }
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
        DrawFrontierFog();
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
        if (!wasDown && (key == 'h' || key == 'H') && g_HealingHerbCount > 0 && g_PlayerHealth < 5.0f)
        {
            --g_HealingHerbCount;
            g_PlayerHealth = MinFloat(5.0f, g_PlayerHealth + 2.0f);
            g_ItemNotice = L"회복 약초를 사용했습니다 · 생명력 +2";
            g_ItemNoticeTimer = 2.5f;
        }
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
