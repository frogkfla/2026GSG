/*
Copyright 2022 Lee Taek Hee (Tech University of Korea)

This program is free software: you can redistribute it and/or modify
it under the terms of the What The Hell License. Do it plz.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY.
*/

#include <iostream>
#include <cmath>
#include <cstring>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <string>
#include <sstream>
#include <GL/glew.h>
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>
#include "Renderer.h"
#include "Platform.h"
#include <filesystem>

namespace
{
    const float kInvSqrtTwo = 0.70710678f;
    struct WorldPoint { float x; float y; };
    const WorldPoint kBackdropCenter = { -96.0f, 41.0f };
    WorldPoint PointAtMapScreen(float screenX, float screenY)
    {
        WorldPoint point = { kBackdropCenter.x + (screenX + screenY) * kInvSqrtTwo,
            kBackdropCenter.y + (screenY - screenX) * kInvSqrtTwo };
        return point;
    }
    const int kInitialWindowWidth = 960;
    const int kInitialWindowHeight = 640;
    const float kWorldHalfWidth = 4400.0f;
    const float kWorldHalfHeight = 2800.0f;
    const float kOpenRegionHalfWidth = 1150.0f;
    const float kOpenRegionHalfHeight = 820.0f;
    const float kExpandedRegionHalfWidth = 2700.0f;
    const float kExpandedRegionHalfHeight = 1500.0f;
    const float kMistwoodRegionHalfWidth = 8500.0f;
    const float kMistwoodRegionHalfHeight = 2300.0f;
    const float kFloodplainRegionHalfWidth = 11900.0f;
    const float kFloodplainRegionHalfHeight = 2100.0f;
    const int kRegionCount = 7;
    const float kRegionTravelDistance = 4600.0f;
    const float kPlayerSpeed = 230.0f;
    const float kInteractionRange = 115.0f;
    Renderer* g_Renderer = NULL;
    int g_WindowWidth = kInitialWindowWidth;
    int g_WindowHeight = kInitialWindowHeight;
    int g_LastUpdateTime = 0;
    int g_ProfileWindowStartMs = -1;
    unsigned int g_ProfileFrameCount = 0;
    unsigned long long g_ProfileDrawCallSum = 0;
    bool g_Keys[256] = {};
    bool g_SpecialKeys[GLFW_KEY_LAST + 1] = {};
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
    const int kNoEnemyTarget = -2;
    const int kBossTarget = -1;
    enum CompanionMode { CompanionAuto = 1, CompanionAssist = 2, CompanionHold = 3 };
    CompanionMode g_CompanionMode = CompanionAssist;
    enum CompanionKind { CompanionMole = 0, CompanionHawk, CompanionBoar, CompanionFox, CompanionCount };
    CompanionKind g_ActiveCompanion = CompanionMole;
    bool g_CompanionRecruited[CompanionCount] = {};
    bool g_CompanionHintShown[CompanionCount] = {};
    // 0: not met, 1: helping, 2: return to the animal, 3: joined.
    int g_CompanionQuestState[CompanionCount] = {};
    int g_CompanionQuestProgress[CompanionCount] = {};
    bool g_ExplorationDiscovered[kRegionCount][2] = {};
    int g_FoxGatherMask = 0;
    int g_TotoAttackTargetId = kNoEnemyTarget;
    float g_TotoImpactTimer = 0.0f;
    WorldPoint g_TotoImpactPoint = { 0.0f, 0.0f };
    bool g_IsMoving = false;
    int g_QuestStep = 0;
    bool g_CompassAwake = false;
    bool g_MoleRescued = false;
    bool g_SeedPlanted = false;
    bool g_MonsterDefeated = false;
    bool g_BossPlayerAggro = false;
    bool g_BossRetaliating = false;
    bool g_WaterFlowing = false;
    bool g_MistwoodEntered = false;
    bool g_FloodplainEntered = false;
    bool g_AdditionalRegionUnlocked[4] = {};
    bool g_RegionRestored[7] = { false, false, false, false, false, false, false };
    float g_TownMigrationTimer = 0.0f;
    int g_ResidentMigrationCount = 0;
    std::wstring g_RegionLetter[7];
    int g_RegionRumorVersion[7] = {};
    bool g_FloodplainWaterBalanced = false;
    bool g_FloodCropsHarvested[2] = {};
    int g_FloodCropHarvestCount[2] = {};
    int g_DesertResidentQuest = 0; // 0 available, 1 collecting, 2 report, 3 complete
    int g_DesertCoreCount = 0;
    int g_MistResidentQuest = 0; // 0 available, 1 collecting, 2 report, 3 complete
    int g_FloodResidentQuest = 0; // 0 available, 1 collecting, 2 report, 3 complete
    bool g_MistSeedsUnlocked = false;
    bool g_FloodSeedsUnlocked = false;
    bool g_HighlandSeedsUnlocked = false;
    bool g_HighlandHarvested[2] = {};
    bool g_CitySeedsUnlocked = false;
    bool g_CityHarvested[2] = {};
    bool g_CityBossDefeated = false;
    bool g_ScarSeedsUnlocked = false;
    bool g_ScarHarvested[2] = {};
    bool g_ScarBossDefeated = false;
    bool g_SourceSeedUnlocked = false;
    bool g_SourceSeedHarvested = false;
    int g_EndingChoice = 0;
    bool g_MistCropsHarvested[2] = {};
    float g_SoilHealth = 35.0f;
    float g_MonitorWriteTimer = 0.0f;
    int g_SelectedSeed = 0;
    int g_HarvestedCropCount = 0;
    int g_MistwoodHarvestTarget = 0;
    bool g_TotoFollowing = true;
    float g_TotoWorldX = -180.0f;
    float g_TotoWorldY = -390.0f;
    float g_TotoFacingYaw = 0.0f;
    int g_PlayerLevel = 1;
    int g_Experience = 0;
    int g_NextLevelExperience = 30;
    int g_FarmCharmCount = 0;
    int g_WeaponShardCount = 0;
    int g_HealingHerbCount = 0;
    int g_HarvestMaterials = 0;
    int g_OrganicMaterials = 0;
    bool g_VillageGardenRestored[kRegionCount] = {};
    struct VillageJob { int state; int harvestStart; int monsterStart; int gatherStart; int cycle; int type; float cooldown; };
    VillageJob g_VillageJobs[kRegionCount] = {};
    int g_MonstersDefeatedTotal = 0;
    int g_GatheredTotal = 0;
    float g_VillageRestCooldown[kRegionCount] = {};
    float g_GatherCooldown[kRegionCount][3] = {};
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
    const WorldPoint kFloodplainFarm = PointAtMapScreen(kRegionTravelDistance * 2.0f - 160.0f, 245.0f);
    const float kFarmHalfWidth = 172.0f;
    const float kFarmHalfHeight = 118.0f;
    bool g_TilledPlots[3][3] = {};
    bool g_PlantedPlots[3][3] = {};
    float g_PlotGrowth[3][3] = {};
    int g_PlotCropType[3][3] = { {-1,-1,-1}, {-1,-1,-1}, {-1,-1,-1} };
    bool g_MistTilledPlots[3][3] = {};
    bool g_MistPlantedPlots[3][3] = {};
    float g_MistPlotGrowth[3][3] = {};
    int g_MistPlotCropType[3][3] = { {-1,-1,-1}, {-1,-1,-1}, {-1,-1,-1} };
    bool g_FloodTilledPlots[3][3] = {};
    bool g_FloodPlantedPlots[3][3] = {};
    float g_FloodPlotGrowth[3][3] = {};
    int g_FloodPlotCropType[3][3] = { {-1,-1,-1}, {-1,-1,-1}, {-1,-1,-1} };
    bool g_HighlandTilled[3][3] = {};
    bool g_HighlandPlanted[3][3] = {};
    float g_HighlandGrowth[3][3] = {};
    int g_HighlandCrop[3][3] = { {-1,-1,-1}, {-1,-1,-1}, {-1,-1,-1} };
    bool g_CityTilled[3][3] = {};
    bool g_CityPlanted[3][3] = {};
    float g_CityGrowth[3][3] = {};
    int g_CityCrop[3][3] = { {-1,-1,-1}, {-1,-1,-1}, {-1,-1,-1} };
    bool g_LateTilled[2][3][3] = {};
    bool g_LatePlanted[2][3][3] = {};
    float g_LateGrowth[2][3][3] = {};
    int g_LateCrop[2][3][3] = {
        {{-1,-1,-1},{-1,-1,-1},{-1,-1,-1}},
        {{-1,-1,-1},{-1,-1,-1},{-1,-1,-1}}
    };
    struct WorldDrop { bool active; int type; WorldPoint position; };
    WorldDrop g_WorldDrops[12] = {};
    const WorldPoint kMonster = { 335.0f, 15.0f };
    struct SmallMonster { WorldPoint position; int health; int variant; bool active; bool playerAggro; };
    SmallMonster g_SmallMonsters[] = {
        { {-930.0f, -470.0f}, 2, 0, true, false },
        { {-860.0f, 520.0f}, 2, 0, true, false },
        { { 170.0f, 650.0f}, 2, 0, true, false },
        { { 920.0f, -420.0f}, 2, 0, true, false },
        { { 1120.0f, -260.0f}, 2, 0, false, false },
        { { 1240.0f, -650.0f}, 2, 0, false, false },
        { PointAtMapScreen(4100.0f, -320.0f), 2, 1, false, false },
        { PointAtMapScreen(4400.0f, 280.0f), 2, 1, false, false },
        { PointAtMapScreen(4900.0f, -520.0f), 2, 1, false, false },
        { PointAtMapScreen(5100.0f, 700.0f), 2, 1, false, false },
        { PointAtMapScreen(8650.0f, -400.0f), 2, 2, false, false },
        { PointAtMapScreen(9000.0f, 500.0f), 2, 2, false, false },
        { PointAtMapScreen(9500.0f, -550.0f), 2, 2, false, false },
        { PointAtMapScreen(9800.0f, 450.0f), 2, 2, false, false },
        { { 0.0f, 0.0f}, 2, 0, false, false }, { { 0.0f, 0.0f}, 2, 0, false, false },
        { { 0.0f, 0.0f}, 2, 0, false, false }, { { 0.0f, 0.0f}, 2, 0, false, false },
        { { 0.0f, 0.0f}, 2, 0, false, false }, { { 0.0f, 0.0f}, 2, 0, false, false },
        { { 0.0f, 0.0f}, 2, 0, false, false }, { { 0.0f, 0.0f}, 2, 0, false, false },
        { { 0.0f, 0.0f}, 2, 0, false, false }, { { 0.0f, 0.0f}, 2, 0, false, false }
    };
    const int kSmallMonsterCount = sizeof(g_SmallMonsters) / sizeof(g_SmallMonsters[0]);
    const int kAmbientMonsterFirst = 14;
    const int kAmbientMonsterCount = 10;
    float g_MonsterSpawnTimer = 2.0f;
    float g_SmallMonsterAttackCooldown[24] = {};
    float g_SmallMonsterWindup[24] = {};
    float g_SmallMonsterMovePhase[24] = {};
    float g_SmallMonsterMoveBlend[24] = {};
    float g_SmallMonsterFacing[24] = {};
    bool g_SmallMonsterMoving[24] = {};
    bool g_SmallMonsterAttackApplied[24] = {};
    bool g_SmallMonsterRetaliating[24] = {};
    unsigned int g_MonsterRandomState = 0xA53C9E17u;
    const wchar_t* SmallMonsterName(int variant)
    {
        return variant == 1 ? L"이끼등껍질" : (variant == 2 ? L"갈대늪지기" : L"잿바람 땅파괴자");
    }
    const wchar_t* kRegionNames[kRegionCount] = { L"잿바람 변경지", L"안개숲", L"범람원", L"산악 고원", L"고대 관개도시", L"뿌리 상흔지", L"생명수 근원" };
    const wchar_t* kResidentNames[kRegionCount][10] = {
        {L"아라",L"마루",L"연우",L"태오",L"미나",L"건",L"해솔",L"라온",L"단비",L"우진"},
        {L"세린",L"이솔",L"나린",L"도하",L"초롱",L"이든",L"소담",L"가온",L"유리",L"하람"},
        {L"도윤",L"보람",L"지후",L"은결",L"다온",L"새봄",L"주원",L"해나",L"시온",L"누리"},
        {L"모래",L"노을",L"별하",L"재희",L"산들",L"이레",L"온유",L"여울",L"다래",L"찬"},
        {L"바위",L"솔",L"시우",L"하늬",L"태림",L"은호",L"다솜",L"로운",L"초아",L"가람"},
        {L"매화",L"유하",L"아진",L"도겸",L"이안",L"수아",L"하늘",L"정우",L"세아",L"봄"},
        {L"샘",L"해온",L"다인",L"윤슬",L"태리",L"아람",L"수현",L"하랑",L"재인",L"은별"}
    };
    const wchar_t* kResidentRoles[5] = { L"농부", L"수리공", L"채집꾼", L"상인", L"탐험가" };
    enum { kResidentsPerRegion = 10, kResidentCount = kRegionCount * kResidentsPerRegion };
    struct TownResident { int region; int homeSlot; int personality; int heardRegion; float migrationCooldown; };
    TownResident g_TownResidents[kResidentCount] = {};
    bool g_ResidentIntroduced[kResidentCount] = {};
    const int kHomesPerRegion = 12;
    // Houses and residents form an outer ring, leaving the central plots and quest props clear.
    const float kHouseOffsets[kHomesPerRegion][2] = { {-700,-480},{-350,-520},{0,-550},{350,-520},{700,-480},{750,-100},{700,350},{350,520},{-50,540},{-500,420},{-750,120},{-700,-180} };
    bool IsRegionUnlocked(int region)
    {
        if (region <= 0) return true;
        if (region == 1) return g_MistwoodEntered;
        if (region == 2) return g_FloodplainEntered;
        if (region >= 3 && region < kRegionCount) return g_AdditionalRegionUnlocked[region - 3];
        return false;
    }
    int CountTownResidents(int region)
    {
        int count = 0;
        for (int i = 0; i < kResidentCount; ++i) if (g_TownResidents[i].region == region) ++count;
        return count;
    }
    void InitializeTownResidents()
    {
        for (int i = 0; i < kResidentCount; ++i)
        {
            g_TownResidents[i].region = i / kResidentsPerRegion;
            g_TownResidents[i].homeSlot = i % kResidentsPerRegion;
            g_TownResidents[i].personality = i % 5;
            g_TownResidents[i].heardRegion = -1;
            g_TownResidents[i].migrationCooldown = 0.0f;
        }
    }
    WorldPoint RegionCenter(int region) { return PointAtMapScreen(region * kRegionTravelDistance, 0.0f); }
    void PublishRegionNews(int region, const std::wstring& news)
    {
        if (region < 0 || region >= kRegionCount) return;
        g_RegionLetter[region] = news;
        ++g_RegionRumorVersion[region];
        for (int i = 0; i < kResidentCount; ++i)
            if (std::abs(g_TownResidents[i].region - region) <= 1) g_TownResidents[i].heardRegion = region;
    }
    void UpdateTownMigration(float dt)
    {
        g_TownMigrationTimer += dt;
        if (g_TownMigrationTimer < 25.0f) return;
        g_TownMigrationTimer = 0.0f;
        for (int i = 0; i < kResidentCount; ++i)
        {
            TownResident& resident = g_TownResidents[i];
            if (resident.migrationCooldown > 0.0f) { resident.migrationCooldown -= 25.0f; continue; }
            if (i % kResidentsPerRegion == 0 || resident.heardRegion < 0) continue; // Keep quest givers in their home regions.
            const int destination = resident.heardRegion;
            if (destination == resident.region || std::abs(destination - resident.region) != 1 || !IsRegionUnlocked(destination)) continue;
            const bool prospering = destination == 0 ? g_WaterFlowing : (destination == 1 ? g_MistSeedsUnlocked : (destination == 2 ? g_FloodplainWaterBalanced : g_RegionRestored[destination]));
            const bool curious = resident.personality == 4;
            const bool safetySeeking = resident.personality == 2;
            const bool tradeSeeking = resident.personality == 3;
            const int sourceCount = CountTownResidents(resident.region);
            const int destinationCount = CountTownResidents(destination);
            const bool reasonToMove = prospering ? (curious || tradeSeeking || i % 4 == 0) : (curious && destinationCount < kHomesPerRegion);
            if (!reasonToMove || sourceCount <= 7 || destinationCount >= kHomesPerRegion || (safetySeeking && !prospering)) continue;
            int used[kHomesPerRegion] = {};
            for (int j = 0; j < kResidentCount; ++j)
                if (g_TownResidents[j].region == destination && g_TownResidents[j].homeSlot >= 0 && g_TownResidents[j].homeSlot < kHomesPerRegion) used[g_TownResidents[j].homeSlot] = 1;
            int newHome = -1;
            for (int slot = 0; slot < kHomesPerRegion; ++slot) if (!used[slot]) { newHome = slot; break; }
            if (newHome < 0) continue;
            resident.region = destination;
            resident.homeSlot = newHome;
            resident.heardRegion = -1;
            resident.migrationCooldown = 90.0f;
            ++g_ResidentMigrationCount;
            std::wstring name = kResidentNames[i / kResidentsPerRegion][i % kResidentsPerRegion];
            PublishRegionNews(destination, name + L"이(가) " + kRegionNames[destination] + L"의 새 집으로 이사했습니다.");
            g_ItemNotice = name + L" 이주 · " + kRegionNames[destination] + L"에 새 보금자리를 마련했습니다";
            g_ItemNoticeTimer = 5.0f;
            break; // A single letter/decision produces at most one move per check.
        }
    }
    const WorldPoint kSluice = { 500.0f, -100.0f };
    const WorldPoint kMistwoodGate = PointAtMapScreen(kRegionTravelDistance * 0.5f, 0.0f);
    const WorldPoint kMistwoodStart = PointAtMapScreen(kRegionTravelDistance, 0.0f);
    const WorldPoint kMistwoodFarm = PointAtMapScreen(kRegionTravelDistance - 140.0f, 245.0f);
    const WorldPoint kMistSpring = PointAtMapScreen(kRegionTravelDistance + 130.0f, 25.0f);
    const WorldPoint kMistwoodValve = PointAtMapScreen(kRegionTravelDistance * 1.5f, 0.0f);
    const WorldPoint kFloodplainStart = PointAtMapScreen(kRegionTravelDistance * 2.0f, 0.0f);
    const WorldPoint kFloodplainValve = PointAtMapScreen(kRegionTravelDistance * 2.0f + 210.0f, 40.0f);
    const WorldPoint kHighlandFarm = PointAtMapScreen(kRegionTravelDistance * 3.0f - 140.0f, 245.0f);
    const WorldPoint kHighlandChannel = PointAtMapScreen(kRegionTravelDistance * 3.0f + 200.0f, 60.0f);
    const WorldPoint kCompanionMeeting[CompanionCount] = {
        kMole, PointAtMapScreen(kRegionTravelDistance - 500.0f, -300.0f),
        PointAtMapScreen(kRegionTravelDistance * 2.0f + 500.0f, -340.0f),
        PointAtMapScreen(kRegionTravelDistance * 3.0f + 500.0f, -340.0f)
    };
    const WorldPoint kHawkNest = PointAtMapScreen(kRegionTravelDistance - 1050.0f, -610.0f);
    const wchar_t* CompanionName(CompanionKind kind)
    {
        static const wchar_t* names[] = { L"토토", L"솔", L"멧돼지", L"여우" };
        return names[static_cast<int>(kind)];
    }
    const WorldPoint kCityFarm = PointAtMapScreen(kRegionTravelDistance * 4.0f - 140.0f, 245.0f);
    const WorldPoint kCityRecords = PointAtMapScreen(kRegionTravelDistance * 4.0f + 210.0f, 40.0f);
    const WorldPoint kCityBoss = PointAtMapScreen(kRegionTravelDistance * 4.0f + 500.0f, -130.0f);
    const WorldPoint kCityCore = PointAtMapScreen(kRegionTravelDistance * 4.0f + 630.0f, -130.0f);
    const WorldPoint kScarFarm = PointAtMapScreen(kRegionTravelDistance * 5.0f - 140.0f, 245.0f);
    const WorldPoint kScarRoot = PointAtMapScreen(kRegionTravelDistance * 5.0f + 210.0f, 40.0f);
    const WorldPoint kScarBoss = PointAtMapScreen(kRegionTravelDistance * 5.0f + 500.0f, -130.0f);
    const WorldPoint kSourceFarm = PointAtMapScreen(kRegionTravelDistance * 6.0f - 140.0f, 245.0f);
    const WorldPoint kSourceCore = PointAtMapScreen(kRegionTravelDistance * 6.0f + 300.0f, 40.0f);
    const WorldPoint kStartingCamp = { -475.0f, -130.0f };
    const WorldPoint kDesertResident = PointAtMapScreen(-700.0f, -480.0f);
    const WorldPoint kMistResident = PointAtMapScreen(kRegionTravelDistance - 1350.0f, 900.0f);
    const WorldPoint kFloodResident = PointAtMapScreen(kRegionTravelDistance * 2.0f + 1350.0f, -900.0f);
    float CropGrowTime(int seed);

    std::string JsonString(const std::wstring& value)
    {
        if (value.empty()) return "\"\"";
        const std::string utf8 = Platform::WideToUtf8(value);
        std::string escaped = "\"";
        for (size_t i = 0; i < utf8.size(); ++i)
        {
            const unsigned char ch = static_cast<unsigned char>(utf8[i]);
            if (ch == '"' || ch == '\\') { escaped += '\\'; escaped += static_cast<char>(ch); }
            else if (ch == '\n') escaped += "\\n";
            else if (ch == '\r') escaped += "\\r";
            else if (ch < 0x20) escaped += ' ';
            else escaped += static_cast<char>(ch);
        }
        escaped += '"';
        return escaped;
    }

    const wchar_t* QuestStateName(int state)
    {
        return state >= 3 ? L"완료" : (state == 2 ? L"보고 가능" : (state == 1 ? L"진행 중" : L"미수락"));
    }

    int CountFarmCrops(bool planted[3][3], float growth[3][3], int cropType[3][3], int defaultSeed)
    {
        int count = 0;
        for (int row = 0; row < 3; ++row)
            for (int column = 0; column < 3; ++column)
            {
                const int seed = cropType[row][column] < 0 ? defaultSeed : cropType[row][column];
                if (planted[row][column] && growth[row][column] >= CropGrowTime(seed)) ++count;
            }
        return count;
    }

    int CountMonstersInRegion(int region)
    {
        int count = 0;
        for (int i = 0; i < kSmallMonsterCount; ++i)
        {
            if (!g_SmallMonsters[i].active) continue;
            const float dx = g_SmallMonsters[i].position.x - kBackdropCenter.x;
            const float dy = g_SmallMonsters[i].position.y - kBackdropCenter.y;
            const int monsterRegion = static_cast<int>(std::round(((dx - dy) * kInvSqrtTwo) / kRegionTravelDistance));
            if (monsterRegion == region) ++count;
        }
        if ((region == 0 && g_QuestStep == 3 && !g_MonsterDefeated) ||
            (region == 4 && g_QuestStep == 19 && !g_CityBossDefeated) ||
            (region == 5 && g_QuestStep == 24 && !g_ScarBossDefeated)) ++count;
        return count;
    }

    std::string BuildMonitorJson()
    {
        std::ostringstream json;
        int npcCount = 0, monsterCount = 0;
        for (int r = 0; r < kRegionCount; ++r)
        {
            if (IsRegionUnlocked(r)) npcCount += CountTownResidents(r);
            monsterCount += CountMonstersInRegion(r);
        }
        const wchar_t* companionMode = g_CompanionMode == CompanionAuto ? L"자동 공격" :
            (g_CompanionMode == CompanionAssist ? L"교전 지원" : L"공격 금지");
        json << "{\"schemaVersion\":1,\"generatedAt\":\"" << Platform::UtcTimestamp() << "\",\"gameRunning\":true,";
        json << "\"player\":{\"level\":" << g_PlayerLevel << ",\"experience\":" << g_Experience
            << ",\"nextLevelExperience\":" << g_NextLevelExperience << ",\"health\":" << g_PlayerHealth
            << ",\"maxHealth\":5,\"x\":" << g_PlayerX << ",\"y\":" << g_PlayerY
            << ",\"mainQuestStep\":" << g_QuestStep << "},";
        json << "\"companion\":{\"name\":" << JsonString(CompanionName(g_ActiveCompanion)) << ",\"rescued\":" << (g_MoleRescued ? "true" : "false")
            << ",\"following\":" << (g_TotoFollowing ? "true" : "false")
            << ",\"command\":" << JsonString(companionMode)
            << ",\"attacking\":" << (g_TotoAttackTimer > 0.0f ? "true" : "false") << ",\"unlockedCount\":"
            << (static_cast<int>(g_CompanionRecruited[0]) + static_cast<int>(g_CompanionRecruited[1]) +
                static_cast<int>(g_CompanionRecruited[2]) + static_cast<int>(g_CompanionRecruited[3])) << "},";
        json << "\"counts\":{\"npcs\":" << npcCount << ",\"monsters\":" << monsterCount << ",\"residentMigrations\":" << g_ResidentMigrationCount << "},";
        json << "\"regions\":[";
        for (int r = 0; r < kRegionCount; ++r)
        {
            if (r) json << ',';
            const bool unlocked = IsRegionUnlocked(r);
            const bool recovered = r == 0 ? g_WaterFlowing : (r == 1 ? g_MistSeedsUnlocked : (r == 2 ? g_FloodplainWaterBalanced : g_RegionRestored[r]));
            json << "{\"id\":\"region_" << r << "\",\"name\":" << JsonString(kRegionNames[r])
                << ",\"unlocked\":" << (unlocked ? "true" : "false") << ",\"recovered\":" << (recovered ? "true" : "false")
                << ",\"villageStatus\":" << JsonString(!unlocked ? L"미개방" : (recovered ? L"회복됨" : L"정착 중"))
                << ",\"npcCount\":" << (unlocked ? CountTownResidents(r) : 0) << ",\"homeCount\":" << (unlocked ? kHomesPerRegion : 0)
                << ",\"monsterCount\":" << CountMonstersInRegion(r) << ",\"waterFlowing\":" << (recovered ? "true" : "false")
                << ",\"gardenRestored\":" << (g_VillageGardenRestored[r] ? "true" : "false")
                << ",\"villageJob\":" << JsonString(g_VillageJobs[r].state == 0 ? L"의뢰 가능" : (g_VillageJobs[r].state == 1 ? L"진행 중" : L"완료"))
                << ",\"letter\":" << JsonString(g_RegionLetter[r]) << '}';
        }
        json << "],\"npcs\":[";
        bool firstNpc = true;
        for (int i = 0; i < kResidentCount; ++i)
        {
            const TownResident& resident = g_TownResidents[i];
            if (!IsRegionUnlocked(resident.region)) continue;
            if (!firstNpc) json << ',';
            firstNpc = false;
            std::wstring role = kResidentRoles[resident.personality];
            int questState = -1;
            std::wstring objective = L"마을 생활";
            if (i == 0) { role = L"조사원"; questState = g_DesertResidentQuest; objective = g_DesertResidentQuest == 0 ? L"의뢰 대기" : (g_DesertResidentQuest >= 3 ? L"잿바람 물길 복구 확인" : L"잿껍질 핵 수집"); }
            if (i == 10) { role = L"약초꾼"; questState = g_MistResidentQuest; objective = g_MistResidentQuest == 0 ? L"의뢰 대기" : (g_MistResidentQuest >= 3 ? L"약초 전달 완료" : L"이끼약초와 뿌리콩 수확"); }
            if (i == 20) { role = L"둑지기"; questState = g_FloodResidentQuest; objective = g_FloodResidentQuest == 0 ? L"의뢰 대기" : (g_FloodResidentQuest >= 3 ? L"논 수확 의뢰 완료" : L"갈대벼와 물잠자리풀 수확"); }
            json << "{\"id\":\"resident_" << i << "\",\"name\":" << JsonString(kResidentNames[i / 10][i % 10])
                << ",\"role\":" << JsonString(role) << ",\"region\":" << JsonString(kRegionNames[resident.region])
                << ",\"home\":\"집 " << (resident.homeSlot + 1) << "\",\"personality\":" << JsonString(kResidentRoles[resident.personality])
                << ",\"available\":true,\"questStatus\":" << JsonString(questState < 0 ? L"주민" : QuestStateName(questState))
                << ",\"questObjective\":" << JsonString(objective) << '}';
        }
        json << "],";
        json << "\"farming\":{\"soilHealth\":" << g_SoilHealth << ",\"plantedCount\":";
        int planted = 0;
        for (int region = 0; region < 7; ++region)
            for (int row = 0; row < 3; ++row)
                for (int column = 0; column < 3; ++column)
                    if (region == 0 ? g_PlantedPlots[row][column] : (region == 1 ? g_MistPlantedPlots[row][column] : (region == 2 ? g_FloodPlantedPlots[row][column] : (region == 3 ? g_HighlandPlanted[row][column] : (region == 4 ? g_CityPlanted[row][column] : g_LatePlanted[region - 5][row][column]))))) ++planted;
        json << planted << ",\"readyToHarvest\":" << (CountFarmCrops(g_PlantedPlots, g_PlotGrowth, g_PlotCropType, 0) +
            CountFarmCrops(g_MistPlantedPlots, g_MistPlotGrowth, g_MistPlotCropType, 1) + CountFarmCrops(g_FloodPlantedPlots, g_FloodPlotGrowth, g_FloodPlotCropType, 3) +
            CountFarmCrops(g_HighlandPlanted, g_HighlandGrowth, g_HighlandCrop, 5) + CountFarmCrops(g_CityPlanted, g_CityGrowth, g_CityCrop, 7) +
            CountFarmCrops(g_LatePlanted[0], g_LateGrowth[0], g_LateCrop[0], 9) + CountFarmCrops(g_LatePlanted[1], g_LateGrowth[1], g_LateCrop[1], 11)) << "},";
        json << "\"ending\":{\"choice\":" << g_EndingChoice << ",\"completed\":" << (g_QuestStep == 30 ? "true" : "false") << "},";
        json << "\"receivedMessage\":{\"type\":\"world_state\",\"payloadVersion\":1}}";
        return json.str();
    }

    void WriteMonitorJson()
    {
        const std::string executableDirectory = Platform::ExecutableDirectoryUtf8();
        if (executableDirectory.empty()) return;
        const std::string statePath = executableDirectory + "/monitor_state.json";
        const std::string temporaryPath = statePath + ".tmp";
        {
            std::ofstream file(std::filesystem::u8path(temporaryPath), std::ios::binary | std::ios::trunc);
            if (!file) return;
            const std::string payload = BuildMonitorJson();
            file.write(payload.data(), static_cast<std::streamsize>(payload.size()));
            file.flush();
            if (!file) return;
        }
        Platform::AtomicReplaceFile(temporaryPath, statePath);
    }

    float Distance(float x1, float y1, float x2, float y2)
    {
        const float dx = x1 - x2, dy = y1 - y2;
        return std::sqrt(dx * dx + dy * dy);
    }

    unsigned int NextMonsterRandom()
    {
        g_MonsterRandomState ^= g_MonsterRandomState << 13;
        g_MonsterRandomState ^= g_MonsterRandomState >> 17;
        g_MonsterRandomState ^= g_MonsterRandomState << 5;
        return g_MonsterRandomState;
    }

    float RandomRange(float minimum, float maximum)
    {
        const float unit = static_cast<float>(NextMonsterRandom() & 0x00FFFFFFu) / 16777215.0f;
        return minimum + (maximum - minimum) * unit;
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

    float FacingYaw(int direction)
    {
        const float quarterTurn = 1.57079632679f;
        if (direction == 1) return -quarterTurn;
        if (direction == 2) return quarterTurn;
        if (direction == 3) return 3.14159265359f;
        return 0.0f;
    }

    float UnlockedRegionHalfWidth()
    {
        int farthest = g_FloodplainEntered ? 2 : (g_MistwoodEntered ? 1 : 0);
        for (int i = 0; i < 4 && g_AdditionalRegionUnlocked[i]; ++i) farthest = 3 + i;
        float halfWidth = farthest >= 3 ? kRegionTravelDistance * (farthest + 0.5f) :
            (g_FloodplainEntered ? kFloodplainRegionHalfWidth : (g_MistwoodEntered ? kMistwoodRegionHalfWidth :
            (g_WaterFlowing ? kExpandedRegionHalfWidth : kOpenRegionHalfWidth)));
        if (g_WaterFlowing || farthest > 0)
        {
            const float nextGateX = (farthest + 0.5f) * kRegionTravelDistance;
            const float cameraMargin = MaxFloat(0.0f, g_WindowWidth * 0.5f - 80.0f);
            halfWidth = MaxFloat(halfWidth, nextGateX + cameraMargin + 150.0f);
        }
        return halfWidth;
    }

    float UnlockedRegionHalfHeight()
    {
        int farthest = g_FloodplainEntered ? 2 : (g_MistwoodEntered ? 1 : 0);
        for (int i = 0; i < 4 && g_AdditionalRegionUnlocked[i]; ++i) farthest = 3 + i;
        return farthest >= 2 ? kFloodplainRegionHalfHeight : (g_WaterFlowing ? kExpandedRegionHalfHeight : kOpenRegionHalfHeight);
    }

    void LogPerformanceFrame(unsigned int drawCalls)
    {
        const int now = static_cast<int>(glfwGetTime() * 1000.0);
        if (g_ProfileWindowStartMs < 0) g_ProfileWindowStartMs = now;
        ++g_ProfileFrameCount;
        g_ProfileDrawCallSum += drawCalls;
        const int elapsed = now - g_ProfileWindowStartMs;
        if (elapsed < 1000) return;

        const float fps = static_cast<float>(g_ProfileFrameCount) * 1000.0f / elapsed;
        const float averageDrawCalls = static_cast<float>(g_ProfileDrawCallSum) / g_ProfileFrameCount;
        std::cout << "[Profile] FPS=" << fps
            << " | DrawCalls/frame(avg)=" << averageDrawCalls
            << " | last=" << drawCalls << std::endl;
        g_ProfileWindowStartMs = now;
        g_ProfileFrameCount = 0;
        g_ProfileDrawCallSum = 0;
    }

    void AddExperience(int amount)
    {
        if (amount <= 0 || g_PlayerLevel >= 50) return;
        g_Experience += amount;
        while (g_PlayerLevel < 50 && g_Experience >= g_NextLevelExperience)
        {
            g_Experience -= g_NextLevelExperience;
            ++g_PlayerLevel;
            g_NextLevelExperience = g_PlayerLevel == 3 ? 100 : 45 + (g_PlayerLevel - 3) * 8;
            g_ItemNotice = g_PlayerLevel == 2 ? L"레벨 2 달성 · 밭 관리가 익숙해졌습니다" :
                (g_PlayerLevel == 3 ? L"레벨 3 달성 · 수문 지역 진입 조건 달성" :
                (g_PlayerLevel == 10 ? L"레벨 10 달성 · 범람원 진입 조건 달성" :
                (g_PlayerLevel == 20 ? L"레벨 20 달성 · 산악 고원 진입 조건 달성" : L"레벨 상승 · 탐험 준비가 갖춰졌습니다")));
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
        const WorldPoint centers[] = { kFarm, kMistwoodFarm, kFloodplainFarm, kHighlandFarm, kCityFarm, kScarFarm, kSourceFarm };
        const int count = IsRegionUnlocked(6) ? 7 : (IsRegionUnlocked(5) ? 6 : (IsRegionUnlocked(4) ? 5 : (IsRegionUnlocked(3) ? 4 : (g_FloodplainEntered ? 3 : (g_MistwoodEntered ? 2 : 1)))));
        for (int i = 0; i < count; ++i)
        {
            const float dx = x - centers[i].x, dy = y - centers[i].y;
            const float screenX = (dx - dy) * kInvSqrtTwo;
            const float screenY = (dx + dy) * kInvSqrtTwo;
            if (std::abs(screenX) <= kFarmHalfWidth && std::abs(screenY) <= kFarmHalfHeight) return true;
        }
        return false;
    }

    const wchar_t* SeedName(int seed)
    {
        switch (seed)
        {
        case 1: return L"이끼약초";
        case 2: return L"뿌리콩";
        case 3: return L"갈대벼";
        case 4: return L"물잠자리풀";
        case 5: return L"돌감자";
        case 6: return L"바람보리";
        case 7: return L"호박뿌리";
        case 8: return L"기억씨앗";
        case 9: return L"정화무";
        case 10: return L"잿빛덩굴";
        case 11: return L"근원 씨앗";
        default: return L"기본 곡물";
        }
    }

    float CropGrowTime(int seed)
    {
        const float base = seed == 0 ? 5.0f : (seed == 1 ? 4.0f : (seed == 2 ? 6.0f : (seed == 3 ? 6.5f : (seed == 5 ? 7.0f : (seed == 6 ? 6.0f : 4.5f)))));
        return MaxFloat(1.8f, base - 0.65f * g_FarmCharmCount);
    }

    float CompanionGrowthMultiplier(WorldPoint farm)
    {
        return g_MoleRescued && g_TotoFollowing && g_ActiveCompanion == CompanionMole &&
            Distance(g_PlayerX, g_PlayerY, farm.x, farm.y) < 210.0f ? 1.25f : 1.0f;
    }

    int UnlockedSeedCount()
    {
        return g_SourceSeedUnlocked ? 12 : (g_ScarSeedsUnlocked ? 11 : (g_CitySeedsUnlocked ? 9 : (g_HighlandSeedsUnlocked ? 7 : (g_FloodSeedsUnlocked ? 5 : (g_MistSeedsUnlocked ? 3 : 1)))));
    }

    WorldPoint MapScreenToWorld(float screenX, float screenY)
    {
        WorldPoint point = {
            kBackdropCenter.x + (screenX + screenY) * kInvSqrtTwo,
            kBackdropCenter.y + (screenY - screenX) * kInvSqrtTwo
        };
        return point;
    }

    WorldPoint VillageGardenPosition(int region)
    {
        return MapScreenToWorld(region * kRegionTravelDistance - 560.0f, 360.0f);
    }

    WorldPoint VillageActivityPosition(int region, int activity)
    {
        const float scale = region == 0 ? 1.0f : 1.8f;
        static const float offsets[][2] = {
            { 620.0f, -410.0f }, // market
            { -440.0f, 455.0f }, // bench
            { 480.0f, 420.0f } // request post
        };
        return MapScreenToWorld(region * kRegionTravelDistance + offsets[activity][0] * scale,
            offsets[activity][1] * scale);
    }

    WorldPoint GatherPosition(int region, int index)
    {
        static const float offsets[][2] = { {-640.0f, 470.0f}, {640.0f, 470.0f}, {-520.0f, -320.0f} };
        const float scale = region == 0 ? 1.0f : 1.45f;
        return MapScreenToWorld(region * kRegionTravelDistance + offsets[index][0] * scale, offsets[index][1] * scale);
    }

    WorldPoint ExplorationPosition(int region, int index)
    {
        const float offsets[2][2] = { { -150.0f, -530.0f }, { 400.0f, -520.0f } };
        return MapScreenToWorld(region * kRegionTravelDistance + offsets[index][0], offsets[index][1]);
    }

    int RegionAtWorld(float x, float y)
    {
        const float mapX = ((x - kBackdropCenter.x) - (y - kBackdropCenter.y)) * kInvSqrtTwo;
        return static_cast<int>(ClampFloat(std::round(mapX / kRegionTravelDistance), 0.0f, static_cast<float>(kRegionCount - 1)));
    }

    void AdvanceCompanionQuest(int kind)
    {
        if (g_CompanionQuestState[kind] != 1) return;
        ++g_CompanionQuestProgress[kind];
        if (g_CompanionQuestProgress[kind] >= 2)
        {
            g_CompanionQuestState[kind] = 2;
            g_ItemNotice = std::wstring(CompanionName(static_cast<CompanionKind>(kind))) + L"의 부탁 완료 · 동물에게 돌아가 G로 대화하세요";
        }
        else
            g_ItemNotice = std::wstring(CompanionName(static_cast<CompanionKind>(kind))) + L"의 부탁 · 1 / 2";
        g_ItemNoticeTimer = 5.0f;
    }

    WorldPoint ResidentPosition(int id)
    {
        const TownResident& resident = g_TownResidents[id];
        const float scale = resident.region == 0 ? 1.0f : 1.8f;
        const float phase = g_SceneTime * 0.34f + id * 1.7f;
        return MapScreenToWorld(resident.region * kRegionTravelDistance +
            kHouseOffsets[resident.homeSlot][0] * scale + std::sin(phase) * 34.0f,
            kHouseOffsets[resident.homeSlot][1] * scale + std::sin(g_SceneTime * 0.7f + id) * 5.0f);
    }

    int ActiveAmbientMonsterCount()
    {
        int active = 0;
        for (int i = kAmbientMonsterFirst; i < kSmallMonsterCount; ++i)
            if (g_SmallMonsters[i].active) ++active;
        return active;
    }

    void TrySpawnAmbientMonster()
    {
        if (ActiveAmbientMonsterCount() >= 4) return;
        int slot = -1;
        for (int i = kAmbientMonsterFirst; i < kSmallMonsterCount; ++i)
            if (!g_SmallMonsters[i].active) { slot = i; break; }
        if (slot < 0) return;

        const float relativeX = g_PlayerX - kBackdropCenter.x;
        const float relativeY = g_PlayerY - kBackdropCenter.y;
        float centerX = (relativeX - relativeY) * kInvSqrtTwo;
        float centerY = (relativeX + relativeY) * kInvSqrtTwo;
        const float angle = RandomRange(0.0f, 6.2831853f);
        const float distance = RandomRange(450.0f, 620.0f);
        const float halfWidth = MaxFloat(0.0f, UnlockedRegionHalfWidth() - 150.0f);
        const float halfHeight = MaxFloat(0.0f, UnlockedRegionHalfHeight() - 150.0f);
        centerX = ClampFloat(centerX + std::cos(angle) * distance, -halfWidth, halfWidth);
        centerY = ClampFloat(centerY + std::sin(angle) * distance, -halfHeight, halfHeight);

        // Keep ambient spawns on the currently reachable side of story gates.
        if (!g_MistwoodEntered && centerX > 1480.0f) centerX = 1480.0f;
        if (g_MistwoodEntered && !g_FloodplainEntered)
        {
            const float valveX = ((kMistwoodValve.x - kBackdropCenter.x) - (kMistwoodValve.y - kBackdropCenter.y)) * kInvSqrtTwo;
            if (centerX > valveX + 65.0f) centerX = valveX + 65.0f;
        }
        const int farthestUnlocked = g_FloodplainEntered ? 2 : (g_MistwoodEntered ? 1 : 0);
        float nextGateX = (farthestUnlocked + 0.5f) * kRegionTravelDistance;
        for (int r = 0; r < 4 && g_AdditionalRegionUnlocked[r]; ++r) nextGateX = (3 + r + 0.5f) * kRegionTravelDistance;
        if (farthestUnlocked < kRegionCount - 1 && centerX > nextGateX - 150.0f) centerX = nextGateX - 150.0f;
        const WorldPoint spawn = MapScreenToWorld(centerX, centerY);
        if (Distance(spawn.x, spawn.y, g_PlayerX, g_PlayerY) < 330.0f) return;
        g_SmallMonsters[slot].position = spawn;
        const int spawnRegion = static_cast<int>(ClampFloat(std::round(centerX / kRegionTravelDistance), 0.0f, static_cast<float>(kRegionCount - 1)));
        g_SmallMonsters[slot].variant = spawnRegion % 3;
        g_SmallMonsters[slot].health = 2;
        g_SmallMonsters[slot].playerAggro = false;
        g_SmallMonsterRetaliating[slot] = false;
        g_SmallMonsterAttackCooldown[slot] = 0.0f;
        g_SmallMonsters[slot].active = true;
    }

    void UpdateAmbientMonsterSpawning(float dt)
    {
        g_MonsterSpawnTimer -= dt;
        if (g_MonsterSpawnTimer > 0.0f) return;
        g_MonsterSpawnTimer = 4.0f;
        TrySpawnAmbientMonster();
    }

    void DrawFrontierRubble()
    {
        const float halfWidth = UnlockedRegionHalfWidth();
        const float halfHeight = UnlockedRegionHalfHeight();
        const float cameraOffsetX = g_PlayerX - kBackdropCenter.x;
        const float cameraOffsetY = g_PlayerY - kBackdropCenter.y;
        const float cameraX = (cameraOffsetX - cameraOffsetY) * kInvSqrtTwo;
        const float cameraY = (cameraOffsetX + cameraOffsetY) * kInvSqrtTwo;
        const float visibleX = g_WindowWidth * 0.5f + 130.0f;
        const float visibleY = g_WindowHeight * 0.5f + 130.0f;
        const float spacing = 115.0f;
        const float firstX = MaxFloat(-halfWidth, cameraX - visibleX);
        const float lastX = MinFloat(halfWidth, cameraX + visibleX);
        const int columns = static_cast<int>((lastX - firstX) / spacing);
        for (int i = 0; i <= columns; ++i)
        {
            const float x = firstX + spacing * i;
            const WorldPoint top = MapScreenToWorld(x, -halfHeight);
            const WorldPoint bottom = MapScreenToWorld(x, halfHeight);
            float sx, sy;
            WorldToScreen(top.x, top.y, &sx, &sy);
            if (std::abs(sy) < visibleY + 65.0f) {
                g_Renderer->DrawSolidRectSized(sx, sy, 46.0f, 24.0f, 0.25f, 0.22f, 0.17f, 1.0f);
                g_Renderer->DrawEllipse(sx, sy + 16.0f, 46.0f, 12.0f, 0.38f, 0.34f, 0.27f, 1.0f);
            }
            WorldToScreen(bottom.x, bottom.y, &sx, &sy);
            if (std::abs(sy) < visibleY + 65.0f) {
                g_Renderer->DrawSolidRectSized(sx, sy, 46.0f, 24.0f, 0.25f, 0.22f, 0.17f, 1.0f);
                g_Renderer->DrawEllipse(sx, sy + 16.0f, 46.0f, 12.0f, 0.38f, 0.34f, 0.27f, 1.0f);
            }
        }
        const float firstY = MaxFloat(-halfHeight, cameraY - visibleY);
        const float lastY = MinFloat(halfHeight, cameraY + visibleY);
        const int rows = static_cast<int>((lastY - firstY) / spacing);
        for (int i = 0; i <= rows; ++i)
        {
            const float y = firstY + spacing * i;
            const WorldPoint left = MapScreenToWorld(-halfWidth, y);
            const WorldPoint right = MapScreenToWorld(halfWidth, y);
            float sx, sy;
            WorldToScreen(left.x, left.y, &sx, &sy);
            if (std::abs(sx) < visibleX + 65.0f) {
                g_Renderer->DrawSolidRectSized(sx, sy, 46.0f, 24.0f, 0.25f, 0.22f, 0.17f, 1.0f);
                g_Renderer->DrawEllipse(sx, sy + 16.0f, 46.0f, 12.0f, 0.38f, 0.34f, 0.27f, 1.0f);
            }
            WorldToScreen(right.x, right.y, &sx, &sy);
            if (std::abs(sx) < visibleX + 65.0f) {
                g_Renderer->DrawSolidRectSized(sx, sy, 46.0f, 24.0f, 0.25f, 0.22f, 0.17f, 1.0f);
                g_Renderer->DrawEllipse(sx, sy + 16.0f, 46.0f, 12.0f, 0.38f, 0.34f, 0.27f, 1.0f);
            }
        }
    }

    void DrawFarmAt(WorldPoint farmCenter, int region)
    {
        const bool floodplain = region == 2;
        float sx, sy;
        WorldToScreen(farmCenter.x, farmCenter.y, &sx, &sy);
        g_Renderer->DrawShadow(sx, sy - 4.0f, 155.0f, 105.0f, 0.62f);
        g_Renderer->DrawSolidRectSized(sx, sy, 142.0f, 92.0f,
            floodplain ? 0.22f : 0.20f, floodplain ? 0.20f : 0.12f, floodplain ? 0.13f : 0.075f, 0.98f);
        for (int row = 0; row < 3; ++row)
        {
            const float plotY = (row - 1) * 52.0f;
            for (int column = 0; column < 3; ++column)
            {
                const float plotX = (column - 1) * 82.0f;
                float plotSX, plotSY;
                const WorldPoint plot = { farmCenter.x + (plotX + plotY) * kInvSqrtTwo,
                    farmCenter.y + (plotY - plotX) * kInvSqrtTwo };
                WorldToScreen(plot.x, plot.y, &plotSX, &plotSY);
                const bool planted = region >= 5 ? g_LatePlanted[region - 5][row][column] : region == 4 ? g_CityPlanted[row][column] : region == 3 ? g_HighlandPlanted[row][column] : region == 2 ? g_FloodPlantedPlots[row][column] :
                    (region == 1 ? g_MistPlantedPlots[row][column] : g_PlantedPlots[row][column]);
                const bool tilled = region >= 5 ? g_LateTilled[region - 5][row][column] : region == 4 ? g_CityTilled[row][column] : region == 3 ? g_HighlandTilled[row][column] : region == 2 ? g_FloodTilledPlots[row][column] :
                    (region == 1 ? g_MistTilledPlots[row][column] : g_TilledPlots[row][column]);
                const int storedCropType = region >= 5 ? g_LateCrop[region - 5][row][column] : region == 4 ? g_CityCrop[row][column] : region == 3 ? g_HighlandCrop[row][column] : region == 2 ? g_FloodPlotCropType[row][column] :
                    (region == 1 ? g_MistPlotCropType[row][column] : g_PlotCropType[row][column]);
                const int cropType = storedCropType < 0 ? 0 : storedCropType;
                const float growth = region >= 5 ? g_LateGrowth[region - 5][row][column] : region == 4 ? g_CityGrowth[row][column] : region == 3 ? g_HighlandGrowth[row][column] : region == 2 ? g_FloodPlotGrowth[row][column] :
                    (region == 1 ? g_MistPlotGrowth[row][column] : g_PlotGrowth[row][column]);
                const float maturity = planted ? ClampUnit(growth / CropGrowTime(cropType)) : 0.0f;
                const float modelOriginX = !tilled && !planted ? 0.0f :
                    (planted ? (maturity >= 1.0f ? 10.75f : (maturity > 0.0f ? 8.60f : 6.45f)) :
                        ((floodplain && g_FloodplainWaterBalanced) ? 4.30f : 2.15f));
                const char* plotModel = !tilled && !planted ? "FARM_PLOT_DRY_Tile" :
                    (planted ? (maturity >= 1.0f ? "FARM_PLOT_HARVEST_READY_Tile" :
                        (maturity > 0.0f ? "FARM_PLOT_GROWING_Tile" : "FARM_PLOT_PLANTED_Tile")) :
                        ((floodplain && g_FloodplainWaterBalanced) ? "FARM_PLOT_IRRIGATED_Tile" : "FARM_PLOT_TILLED_Tile"));
                g_Renderer->DrawModel(plotModel, plotSX, plotSY, 34.0f, g_SceneTime,
                    NULL, 1.0f, 1.0f, 1.0f, modelOriginX, 0.0f, true);
                if (tilled && !planted)
                {
                    if (floodplain && g_FloodplainWaterBalanced)
                        g_Renderer->DrawModel("FARM_PLOT_IRRIGATED_WaterChannel", plotSX, plotSY, 34.0f,
                            g_SceneTime, NULL, 1.0f, 1.0f, 1.0f, 4.30f, 0.0f, true);
                    else
                        for (int furrow = 0; furrow < 5; ++furrow)
                            g_Renderer->DrawModel("FARM_TILLED_Furrow_0" + std::to_string(furrow),
                                plotSX, plotSY, 34.0f, g_SceneTime, NULL, 1.0f, 1.0f, 1.0f, 2.15f, 0.0f, true);
                }
                if (planted)
                {
                    const bool ready = maturity >= 1.0f;
                    const bool growing = maturity > 0.0f;
                    const float stateOrigin = ready ? 10.75f : (growing ? 8.60f : 6.45f);
                    if (growing)
                    {
                        const std::string stage = ready ? "HARVEST_READY" : "GROWING";
                        g_Renderer->DrawModel(ready ? "FARM_PLOT_HARVEST_READY_WaterChannel" : "FARM_PLOT_GROWING_WaterChannel",
                            plotSX, plotSY, 34.0f, g_SceneTime, NULL, 1.0f, 1.0f, 1.0f, stateOrigin, 0.0f, true);
                        const std::string stem = "FARM_CROP_STEM_PLOT_" + stage + "_" + std::to_string(row) + "_" + std::to_string(column);
                        const std::string leafPrefix = "FARM_CROP_LEAF_PLOT_" + stage + "_" + std::to_string(row) + "_" + std::to_string(column) + "_";
                        g_Renderer->DrawModel(stem, plotSX, plotSY, 34.0f, g_SceneTime, NULL,
                            1.0f, 1.0f, 1.0f, stateOrigin, 0.0f, true);
                        g_Renderer->DrawModel(leafPrefix + "-1", plotSX, plotSY, 34.0f, g_SceneTime, NULL,
                            1.0f, 1.0f, 1.0f, stateOrigin, 0.0f, true);
                        g_Renderer->DrawModel(leafPrefix + "1", plotSX, plotSY, 34.0f, g_SceneTime, NULL,
                            1.0f, 1.0f, 1.0f, stateOrigin, 0.0f, true);
                        if (ready)
                            g_Renderer->DrawModel("FARM_CROP_POD_" + std::to_string(row) + "_" + std::to_string(column),
                                plotSX, plotSY, 34.0f, g_SceneTime, NULL, 1.0f, 1.0f, 1.0f, stateOrigin, 0.0f, true);
                    }
                    else
                        g_Renderer->DrawModel("FARM_SEED_MOUND_" + std::to_string(row) + "_" + std::to_string(column),
                            plotSX, plotSY, 34.0f, g_SceneTime, NULL, 1.0f, 1.0f, 1.0f, stateOrigin, 0.0f, true);
                }
            }
        }
        const float labelX = sx + g_WindowWidth * 0.5f - 72.0f;
        const float labelY = g_WindowHeight * 0.5f - sy - kFarmHalfHeight - 44.0f;
        std::wstring label = region == 6 ? L"근원 밭 · " : (region == 5 ? L"상흔지 정화밭 · " : (region == 4 ? L"관개도시 유적밭 · " : (region == 3 ? L"산악 고원 계단밭 · " : (floodplain ? L"범람원 논밭 · " : (region == 1 ? L"안개숲 약초밭 · " : L"잿바람 밭 · ")))));
        label += SeedName(g_SelectedSeed);
        label += L" · F 심기/수확";
        g_Renderer->DrawHudText(label, labelX, labelY, 210.0f);
    }

    void DrawFarm()
    {
        DrawFarmAt(kFarm, 0);
        if (g_MistwoodEntered) DrawFarmAt(kMistwoodFarm, 1);
        if (g_FloodplainEntered) DrawFarmAt(kFloodplainFarm, 2);
        if (IsRegionUnlocked(3)) DrawFarmAt(kHighlandFarm, 3);
        if (IsRegionUnlocked(4)) DrawFarmAt(kCityFarm, 4);
        if (IsRegionUnlocked(5)) DrawFarmAt(kScarFarm, 5);
        if (IsRegionUnlocked(6)) DrawFarmAt(kSourceFarm, 6);
    }

    void DrawResident(WorldPoint position, int style, const wchar_t* name, int questState)
    {
        float sx, sy;
        WorldToScreen(position.x, position.y, &sx, &sy);
        const float clothR = style == 0 ? 0.55f : (style == 1 ? 0.20f : 0.32f);
        const float clothG = style == 0 ? 0.35f : (style == 1 ? 0.43f : 0.45f);
        const float clothB = style == 0 ? 0.20f : (style == 1 ? 0.33f : 0.48f);
        g_Renderer->DrawShadow(sx, sy - 6.0f, 20.0f, 9.0f, 0.62f);
        g_Renderer->DrawSolidRectSized(sx, sy + 12.0f, 12.0f, 16.0f, clothR, clothG, clothB, 1.0f);
        g_Renderer->DrawEllipse(sx, sy + 30.0f, 9.0f, 10.0f, 0.72f, 0.54f, 0.39f, 1.0f);
        g_Renderer->DrawSolidRectSized(sx - 3.0f, sy - 3.0f, 3.0f, 8.0f, 0.26f, 0.20f, 0.15f, 1.0f);
        g_Renderer->DrawSolidRectSized(sx + 17.0f, sy + 14.0f, 2.0f, 21.0f,
            style == 1 ? 0.40f : 0.58f, style == 1 ? 0.68f : 0.49f, style == 1 ? 0.49f : 0.26f, 1.0f);
        if (questState < 3)
        {
            g_Renderer->DrawEllipse(sx, sy + 50.0f, 8.0f, 8.0f,
                questState == 2 ? 0.31f : 0.89f, questState == 2 ? 0.80f : 0.68f,
                questState == 2 ? 0.59f : 0.22f, 0.96f);
            g_Renderer->DrawHudText(questState == 2 ? L"?" : L"!",
                sx + g_WindowWidth * 0.5f - 3.0f, g_WindowHeight * 0.5f - sy - 57.0f, 24.0f);
        }
        g_Renderer->DrawHudText(name, sx + g_WindowWidth * 0.5f - 35.0f,
            g_WindowHeight * 0.5f - sy - 47.0f, 92.0f);
    }

    void DrawResidents()
    {
        DrawResident(kDesertResident, 0, L"아라 · 조사원", g_DesertResidentQuest);
        if (g_MistwoodEntered) DrawResident(kMistResident, 1, L"세린 · 약초꾼", g_MistResidentQuest);
        if (g_FloodplainEntered) DrawResident(kFloodResident, 2, L"도윤 · 둑지기", g_FloodResidentQuest);
    }

    void DrawSettlements()
    {
        struct VillageDecoration { const char* asset; float x; float y; float size; };
        static const VillageDecoration decorations[] = {
            { "VILLAGE_MARKET", 620.0f, -410.0f, 22.0f },
            { "VILLAGE_CRATE", 690.0f, -400.0f, 16.0f },
            { "VILLAGE_BARREL", 730.0f, -420.0f, 16.0f },
            { "VILLAGE_BENCH", -440.0f, 455.0f, 21.0f },
            { "VILLAGE_PLANTER", -620.0f, 445.0f, 17.0f },
            { "VILLAGE_SIGN", 570.0f, 310.0f, 20.0f },
            { "VILLAGE_LANTERN", -710.0f, 225.0f, 19.0f },
            { "VILLAGE_LANTERN", 710.0f, 220.0f, 19.0f },
            { "VILLAGE_FENCE", -720.0f, -350.0f, 18.0f },
            { "VILLAGE_FENCE", 720.0f, -315.0f, 18.0f }
        };
        for (int region = 0; region < kRegionCount; ++region)
        {
            if (!IsRegionUnlocked(region)) continue;
            const WorldPoint center = RegionCenter(region);
            float cx, cy;
            WorldToScreen(center.x, center.y, &cx, &cy);
            if (std::abs(cx) > g_WindowWidth * 0.5f + 2500.0f || std::abs(cy) > g_WindowHeight * 0.5f + 2000.0f) continue;
            const float decorationScale = region == 0 ? 1.0f : 1.8f;
            // Two peripheral lanes connect the houses while leaving the shared fields open.
            for (int lane = -1; lane <= 1; lane += 2)
            {
                const WorldPoint road = MapScreenToWorld(region * kRegionTravelDistance, lane * 500.0f * decorationScale);
                float roadX, roadY;
                WorldToScreen(road.x, road.y, &roadX, &roadY);
                if (std::abs(roadY) < g_WindowHeight * 0.5f + 50.0f)
                    g_Renderer->DrawMaterialRect(roadX, roadY, 760.0f * decorationScale, 25.0f, 1, 18.0f * decorationScale, 1.0f);
            }
            for (const VillageDecoration& decoration : decorations)
            {
                const WorldPoint point = MapScreenToWorld(region * kRegionTravelDistance + decoration.x * decorationScale,
                    decoration.y * decorationScale);
                float dx, dy;
                WorldToScreen(point.x, point.y, &dx, &dy);
                if (std::abs(dx) > g_WindowWidth * 0.5f + 100.0f ||
                    std::abs(dy) > g_WindowHeight * 0.5f + 100.0f) continue;
                g_Renderer->DrawShadow(dx, dy - 3.0f, decoration.size * 1.2f, decoration.size * 0.4f, 0.48f);
                g_Renderer->DrawModel(decoration.asset, dx, dy, decoration.size, g_SceneTime,
                    NULL, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, true);
                if (std::strcmp(decoration.asset, "VILLAGE_LANTERN") == 0)
                    g_Renderer->AddPointLight(dx, dy + 18.0f, 120.0f, 1.0f, 0.68f, 0.32f, 0.32f);
            }
            for (int slot = 0; slot < kHomesPerRegion; ++slot)
            {
                int residentId = -1;
                for (int i = 0; i < kResidentCount; ++i)
                    if (g_TownResidents[i].region == region && g_TownResidents[i].homeSlot == slot) { residentId = i; break; }
                const float townScale = region == 0 ? 1.0f : 1.8f;
                float homeOffsetX = kHouseOffsets[slot][0] * townScale;
                float homeOffsetY = kHouseOffsets[slot][1] * townScale;
                if (slot == 0 && region == 1) { homeOffsetX = -1350.0f; homeOffsetY = 900.0f; }
                if (slot == 0 && region == 2) { homeOffsetX = 1350.0f; homeOffsetY = -900.0f; }
                const WorldPoint house = MapScreenToWorld(region * kRegionTravelDistance + homeOffsetX, homeOffsetY);
                float hx, hy;
                WorldToScreen(house.x, house.y, &hx, &hy);
                if (std::abs(hx) < g_WindowWidth * 0.5f + 130.0f && std::abs(hy) < g_WindowHeight * 0.5f + 110.0f)
                {
                    g_Renderer->DrawShadow(hx, hy - 9.0f, 57.0f, 23.0f, 0.58f);
                    g_Renderer->DrawModelAssembly("BLDG_VILLAGE_COTTAGE_", hx, hy + 4.0f, 18.0f,
                        g_SceneTime, NULL, region == 1 ? 0.90f : 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, true);
                    if (residentId >= 0)
                    {
                        for (int index = 0; index < 2; ++index)
            {
                if (g_ExplorationDiscovered[region][index]) continue;
                const WorldPoint point = ExplorationPosition(region, index);
                float ex, ey;
                WorldToScreen(point.x, point.y, &ex, &ey);
                if (std::abs(ex) > g_WindowWidth * 0.5f + 55.0f || std::abs(ey) > g_WindowHeight * 0.5f + 55.0f) continue;
                g_Renderer->DrawShadow(ex, ey - 3.0f, 18.0f, 7.0f, 0.4f);
                g_Renderer->DrawModel("VILLAGE_SIGN", ex, ey, 14.0f, g_SceneTime, NULL, 0.9f, 0.85f, 0.7f, 0.0f, 0.0f, true);
                if (Distance(g_PlayerX, g_PlayerY, point.x, point.y) < 140.0f)
                    g_Renderer->DrawHudText(L"여행자의 흔적 · G 조사", ex + g_WindowWidth * 0.5f - 55.0f, g_WindowHeight * 0.5f - ey - 48.0f, 140.0f);
            }
            const bool recovered = region == 0 ? g_WaterFlowing : (region == 1 ? g_MistSeedsUnlocked : (region == 2 ? g_FloodplainWaterBalanced : g_RegionRestored[region]));
                        const char* prop = recovered ? "VILLAGE_PLANTER" : (slot % 2 == 0 ? "VILLAGE_BARREL" : "VILLAGE_CRATE");
                        g_Renderer->DrawModel(prop, hx + 48.0f, hy - 12.0f, 11.0f, g_SceneTime,
                            NULL, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, true);
                    }
                }
                if (residentId >= 0)
                {
                    const bool keyResident = (residentId == 0 || residentId == 10 || residentId == 20);
                    const bool questActive = (residentId == 0 && g_DesertResidentQuest > 0 && g_DesertResidentQuest < 3) ||
                        (residentId == 10 && g_MistResidentQuest > 0 && g_MistResidentQuest < 3) ||
                        (residentId == 20 && g_FloodResidentQuest > 0 && g_FloodResidentQuest < 3);
                    const WorldPoint residentPos = keyResident ? house : ResidentPosition(residentId);
                    float rx, ry;
                    WorldToScreen(residentPos.x, residentPos.y, &rx, &ry);
                    if (!keyResident && std::abs(hx) < g_WindowWidth * 0.5f + 150.0f && std::abs(hy) < g_WindowHeight * 0.5f + 120.0f)
                    {
                        const float wx = rx;
                        const float wy = ry;
                        const float velocity = std::cos(g_SceneTime * 0.34f + residentId * 1.7f);
                        const bool walking = std::abs(velocity) > 0.25f;
                        const char* animation = walking ? "NPC_Walk" : "NPC_Idle";
                        const float yaw = walking ? FacingYaw(velocity < 0.0f ? 1 : 2) : 0.0f;
                        const float hue = 0.18f + 0.13f * (g_TownResidents[residentId].personality % 4);
                        g_Renderer->DrawShadow(wx, wy - 3.0f, 15.0f, 6.0f, 0.45f);
                        const char* residentModel = residentId % 3 == 0 ? "NPC_BODY_MALE_BASE" : "NPC_BODY_FEMALE_BASE";
                        const int outfitIndex = g_TownResidents[residentId].personality % 3;
                        const char* outfitModel = outfitIndex == 0 ? "NPC_OUTFIT_PANTS_WORKWEAR" :
                            (outfitIndex == 1 ? "NPC_OUTFIT_ARMOR_GUARD" : "NPC_OUTFIT_ARCHER_RANGER");
                        const char* hairModel = residentId % 2 == 0 ? "NPC_HAIR_SHORT_BROWN" : "NPC_HAIR_LONG_BLACK";
                        const float tint = 0.88f + hue * 0.12f;
                        g_Renderer->DrawModel(residentModel, wx, wy + 16.0f, 13.0f, g_SceneTime,
                            animation, tint, 0.94f, 0.88f, 0.0f, 0.0f, false, yaw);
                        g_Renderer->DrawModel(outfitModel, wx, wy + 16.0f, 13.0f, g_SceneTime,
                            animation, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, false, yaw);
                        g_Renderer->DrawModel(hairModel, wx, wy + 16.0f, 13.0f, g_SceneTime,
                            animation, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, false, yaw);
                        if (std::abs(wx) < 72.0f && std::abs(wy) < 90.0f)
                            g_Renderer->DrawHudText(kResidentNames[residentId / 10][residentId % 10],
                                wx + g_WindowWidth * 0.5f - 30.0f, g_WindowHeight * 0.5f - wy - 34.0f, 76.0f);
                    }
                    (void)questActive;
                }
            }
            for (int activity = 0; activity < 3; ++activity)
            {
                const WorldPoint station = VillageActivityPosition(region, activity);
                float ax, ay;
                WorldToScreen(station.x, station.y, &ax, &ay);
                if (std::abs(ax) > g_WindowWidth * 0.5f + 100.0f || std::abs(ay) > g_WindowHeight * 0.5f + 100.0f) continue;
                if (activity == 2)
                {
                    g_Renderer->DrawShadow(ax, ay - 5.0f, 25.0f, 10.0f, 0.45f);
                    g_Renderer->DrawModel("VILLAGE_SIGN", ax, ay, 20.0f, g_SceneTime,
                        NULL, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, true);
                }
                if (activity == 2 || Distance(g_PlayerX, g_PlayerY, station.x, station.y) < 145.0f)
                {
                    const wchar_t* label = activity == 0 ? L"교환 상점 · G" : (activity == 1 ? L"휴식 벤치 · G" :
                        (g_VillageJobs[region].state == 1 ? L"마을 의뢰 진행 중 · G" : L"마을 의뢰 · G"));
                    g_Renderer->DrawHudText(label, ax + g_WindowWidth * 0.5f - 52.0f,
                        g_WindowHeight * 0.5f - ay - 65.0f, 125.0f);
                }
            }
            for (int index = 0; index < 3; ++index)
            {
                const WorldPoint patch = GatherPosition(region, index);
                float px, py;
                WorldToScreen(patch.x, patch.y, &px, &py);
                if (std::abs(px) > g_WindowWidth * 0.5f + 55.0f || std::abs(py) > g_WindowHeight * 0.5f + 55.0f) continue;
                const bool available = g_GatherCooldown[region][index] <= 0.0f;
                g_Renderer->DrawShadow(px, py - 3.0f, 22.0f, 8.0f, 0.4f);
                g_Renderer->DrawModel("VILLAGE_PLANTER", px, py, 16.0f, g_SceneTime, NULL,
                    available ? 1.0f : 0.55f, available ? 1.0f : 0.55f, available ? 1.0f : 0.55f,
                    0.0f, 0.0f, true);
                const float revealRange = g_MoleRescued && g_TotoFollowing && g_ActiveCompanion == CompanionFox ? 360.0f : 120.0f;
                if (available && Distance(g_PlayerX, g_PlayerY, patch.x, patch.y) < revealRange)
                    g_Renderer->DrawHudText(L"약초 채집 · G", px + g_WindowWidth * 0.5f - 40.0f,
                        g_WindowHeight * 0.5f - py - 45.0f, 100.0f);
            }
            const bool recovered = region == 0 ? g_WaterFlowing : (region == 1 ? g_MistSeedsUnlocked : (region == 2 ? g_FloodplainWaterBalanced : g_RegionRestored[region]));
            if (recovered)
            {
                const float wander = std::sin(g_SceneTime * 0.55f + region) * 45.0f;
                const WorldPoint wildlife = MapScreenToWorld(region * kRegionTravelDistance - 260.0f + wander, -390.0f);
                float wx, wy;
                WorldToScreen(wildlife.x, wildlife.y, &wx, &wy);
                if (std::abs(wx) < g_WindowWidth * 0.5f + 50.0f && std::abs(wy) < g_WindowHeight * 0.5f + 50.0f)
                {
                    g_Renderer->DrawShadow(wx, wy - 5.0f, 18.0f, 6.0f, 0.4f);
                    g_Renderer->DrawModel("MOB_BRAMBLEHARE", wx, wy + 9.0f, 16.0f, g_SceneTime,
                        "MOB_Walk", 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, false,
                        FacingYaw(std::cos(g_SceneTime * 0.55f + region) < 0.0f ? 1 : 2));
                }
            }
            const WorldPoint board = MapScreenToWorld(region * kRegionTravelDistance, 260.0f);
            float bx, by;
            WorldToScreen(board.x, board.y, &bx, &by);
            if (std::abs(bx) < g_WindowWidth * 0.5f + 80.0f && std::abs(by) < g_WindowHeight * 0.5f + 80.0f)
            {
                g_Renderer->DrawShadow(bx, by - 8.0f, 30.0f, 12.0f, 0.50f);
                g_Renderer->DrawModelAssembly("PROP_VILLAGE_QUEST", bx, by + 3.0f, 20.0f,
                    g_SceneTime, NULL, 1.0f, 1.0f, 1.0f, 7.25f, 0.0f, true);
                g_Renderer->DrawHudText(kRegionNames[region], bx + g_WindowWidth * 0.5f - 44.0f,
                    g_WindowHeight * 0.5f - by - 55.0f, 100.0f);
            }

            const WorldPoint garden = VillageGardenPosition(region);
            float gx, gy;
            WorldToScreen(garden.x, garden.y, &gx, &gy);
            if (std::abs(gx) < g_WindowWidth * 0.5f + 110.0f && std::abs(gy) < g_WindowHeight * 0.5f + 100.0f)
            {
                const bool restored = g_VillageGardenRestored[region];
                g_Renderer->DrawShadow(gx, gy - 8.0f, 84.0f, 30.0f, 0.50f);
                g_Renderer->DrawMaterialRect(gx, gy, 75.0f, 37.0f, restored ? 2 : 0, 2.0f, 1.0f);
                for (int plant = 0; plant < 5; ++plant)
                {
                    const float px = gx - 55.0f + plant * 26.0f;
                    const float py = gy + (plant % 2 ? 9.0f : -7.0f);
                    g_Renderer->DrawEllipse(px, py, 11.0f, 5.0f, 0.24f, 0.18f, 0.11f, 0.85f);
                    if (restored)
                    {
                        g_Renderer->DrawSolidRectSized(px, py + 8.0f, 2.0f, 9.0f, 0.28f, 0.50f, 0.23f, 1.0f);
                        g_Renderer->DrawEllipse(px - 4.0f, py + 13.0f, 6.0f, 4.0f, 0.38f, 0.64f, 0.27f, 1.0f);
                        g_Renderer->DrawEllipse(px + 4.0f, py + 17.0f, 6.0f, 4.0f, 0.50f, 0.72f, 0.32f, 1.0f);
                    }
                }
                g_Renderer->DrawHudText(restored ? L"공동 정원 · 회복됨" : L"공동 정원 · G 복구",
                    gx + g_WindowWidth * 0.5f - 58.0f, g_WindowHeight * 0.5f - gy - 67.0f, 150.0f);
            }
        }
    }

    bool IsVillageThreatNearby()
    {
        for (int i = 0; i < kSmallMonsterCount; ++i)
            if (g_SmallMonsters[i].active && Distance(g_PlayerX, g_PlayerY,
                g_SmallMonsters[i].position.x, g_SmallMonsters[i].position.y) < 280.0f) return true;
        if ((g_QuestStep == 3 && !g_MonsterDefeated && Distance(g_PlayerX, g_PlayerY, kMonster.x, kMonster.y) < 340.0f) ||
            (g_QuestStep == 19 && !g_CityBossDefeated && Distance(g_PlayerX, g_PlayerY, kCityBoss.x, kCityBoss.y) < 340.0f) ||
            (g_QuestStep == 24 && !g_ScarBossDefeated && Distance(g_PlayerX, g_PlayerY, kScarBoss.x, kScarBoss.y) < 340.0f)) return true;
        return false;
    }

    bool TryInteractWithVillageActivity()
    {
        for (int region = 0; region < kRegionCount; ++region)
        {
            if (!IsRegionUnlocked(region)) continue;
            for (int activity = 0; activity < 3; ++activity)
            {
                const WorldPoint point = VillageActivityPosition(region, activity);
                if (Distance(g_PlayerX, g_PlayerY, point.x, point.y) >= 80.0f) continue;
                if (activity == 0)
                {
                    if (g_HarvestMaterials < 2)
                        g_ItemNotice = L"교환 상점 · 수확물 2개로 회복 약초 2개를 교환할 수 있습니다";
                    else
                    {
                        g_HarvestMaterials -= 2;
                        g_HealingHerbCount += 2;
                        g_ItemNotice = L"상인과 교환 · 수확물 2개 → 회복 약초 2개";
                    }
                }
                else if (activity == 1)
                {
                    if (IsVillageThreatNearby()) g_ItemNotice = L"주변 마물이 사라진 뒤에 쉴 수 있습니다";
                    else if (g_PlayerHealth >= 5.0f) g_ItemNotice = L"벤치에서 잠시 쉬었습니다 · 생명력이 가득합니다";
                    else if (g_VillageRestCooldown[region] > 0.0f) g_ItemNotice = L"벤치에서 충분히 쉰 뒤 다시 회복할 수 있습니다";
                    else
                    {
                        g_PlayerHealth = MinFloat(5.0f, g_PlayerHealth + 2.0f);
                        g_VillageRestCooldown[region] = 60.0f;
                        g_ItemNotice = L"마을에서 휴식 · 생명력 2 회복";
                    }
                }
                else
                {
                    VillageJob& job = g_VillageJobs[region];
                    if (job.state == 0)
                    {
                        job.state = 1;
                        job.harvestStart = g_HarvestedCropCount;
                        job.monsterStart = g_MonstersDefeatedTotal;
                        job.gatherStart = g_GatheredTotal;
                        job.type = (region + job.cycle) % 3;
                        g_ItemNotice = job.type == 0 ? L"마을 의뢰 수락 · 마물 3마리 처치 후 보고하세요" :
                            (job.type == 1 ? L"마을 의뢰 수락 · 채집 2회와 마물 2마리 처치 후 보고하세요" :
                                L"마을 의뢰 수락 · 채집 2회와 수확 2회 후 보고하세요");
                    }
                    else if (job.state == 1)
                    {
                        const int harvests = g_HarvestedCropCount - job.harvestStart;
                        const int monsters = g_MonstersDefeatedTotal - job.monsterStart;
                        const int gathers = g_GatheredTotal - job.gatherStart;
                        const int first = job.type == 0 ? monsters : gathers;
                        const int second = job.type == 2 ? harvests : monsters;
                        const int firstNeeded = job.type == 0 ? 3 : 2;
                        const int secondNeeded = job.type == 0 ? 0 : 2;
                        if (first >= firstNeeded && second >= secondNeeded)
                        {
                            job.state = 2;
                            job.cooldown = 90.0f;
                            ++job.cycle;
                            AddExperience(90 + region * 15);
                            g_HealingHerbCount += 2;
                            ++g_OrganicMaterials;
                            PublishRegionNews(region, std::wstring(kRegionNames[region]) + L" 주민들이 함께 작물을 거두고 주변 길을 지켰습니다.");
                            g_ItemNotice = L"마을 의뢰 완료 · 경험치와 회복 약초 2개, 유기물 획득";
                        }
                        else
                        {
                            g_ItemNotice = std::wstring(L"마을 의뢰 · ") + (job.type == 0 ? L"마물 " : L"채집 ") +
                                std::to_wstring(first < firstNeeded ? first : firstNeeded) + L"/" + std::to_wstring(firstNeeded);
                            if (secondNeeded) g_ItemNotice += std::wstring(L" · ") + (job.type == 2 ? L"수확 " : L"마물 ") +
                                std::to_wstring(second < 2 ? second : 2) + L"/2";
                        }
                    }
                    else g_ItemNotice = L"주민들이 다음 의뢰를 준비하고 있습니다 · 잠시 후 다시 찾아오세요";
                }
                g_ItemNoticeTimer = 5.0f;
                return true;
            }
            for (int index = 0; index < 3; ++index)
            {
                const WorldPoint point = GatherPosition(region, index);
                if (Distance(g_PlayerX, g_PlayerY, point.x, point.y) >= 70.0f) continue;
                if (g_GatherCooldown[region][index] > 0.0f) g_ItemNotice = L"채집지가 다시 자라고 있습니다";
                else
                {
                    g_GatherCooldown[region][index] = 75.0f;
                    ++g_GatheredTotal;
                    const int amount = g_MoleRescued && g_TotoFollowing && g_ActiveCompanion == CompanionFox ? 2 : 1;
                    if (index == 1) { g_OrganicMaterials += amount; g_ItemNotice = amount == 2 ? L"여우가 재료를 찾았습니다 · 유기물 +2" : L"야생 재료 채집 · 유기물 +1"; }
                    else { g_HealingHerbCount += amount; g_ItemNotice = amount == 2 ? L"여우가 약초를 찾았습니다 · 회복 약초 +2" : L"야생 약초 채집 · 회복 약초 +1 · H 사용"; }
                    AddExperience(18 + region * 4);
                    if (region == 3 && g_CompanionQuestState[CompanionFox] == 1 && !(g_FoxGatherMask & (1 << index)))
                    {
                        g_FoxGatherMask |= 1 << index;
                        AdvanceCompanionQuest(CompanionFox);
                    }
                }
                g_ItemNoticeTimer = 3.0f;
                return true;
            }
        }
        return false;
    }

    bool TryInteractWithTown()
    {
        for (int region = 0; region < kRegionCount; ++region)
        {
            if (!IsRegionUnlocked(region)) continue;
            const WorldPoint garden = VillageGardenPosition(region);
            if (Distance(g_PlayerX, g_PlayerY, garden.x, garden.y) < 95.0f)
            {
                if (g_VillageGardenRestored[region])
                    g_ItemNotice = L"주민들이 함께 가꾸는 정원입니다 · 새싹이 자라고 있습니다";
                else if (g_HarvestMaterials < 2 || g_OrganicMaterials < 2)
                    g_ItemNotice = L"공동 정원 복구 · 수확물 2개와 마물 유기물 2개가 필요합니다";
                else
                {
                    g_HarvestMaterials -= 2;
                    g_OrganicMaterials -= 2;
                    g_VillageGardenRestored[region] = true;
                    g_SoilHealth = MinFloat(100.0f, g_SoilHealth + 10.0f);
                    ++g_HealingHerbCount;
                    AddExperience(35);
                    PublishRegionNews(region, std::wstring(kRegionNames[region]) + L" 주민들이 공동 정원을 되살렸습니다.");
                    g_ItemNotice = L"공동 정원 복구 · 토양 회복 · 약초와 경험치 획득";
                }
                g_ItemNoticeTimer = 5.0f;
                return true;
            }
            const WorldPoint board = MapScreenToWorld(region * kRegionTravelDistance, 260.0f);
            if (Distance(g_PlayerX, g_PlayerY, board.x, board.y) > kInteractionRange + 12.0f) continue;
            if (region < 3) {
                g_ItemNotice = g_RegionLetter[region].empty() ? (std::wstring(kRegionNames[region]) + L" 마을 게시판 · 주민에게 소식을 전하고 편지를 남길 수 있습니다") : g_RegionLetter[region];
                g_ItemNoticeTimer = 5.0f;
                return true;
            }
            if (region == 3 && g_QuestStep >= 14 && g_QuestStep < 16)
            {
                g_ItemNotice = L"고원 주민: 무너진 관개 시설을 살리고 계단밭의 두 작물을 길러 주세요";
                g_ItemNoticeTimer = 5.0f;
                return true;
            }
            if (region == 4 && g_QuestStep >= 17 && g_QuestStep < 21)
            {
                g_ItemNotice = L"도시 기록관: 왕국의 물길 기록과 유적밭을 조사해 주세요";
                g_ItemNoticeTimer = 5.0f;
                return true;
            }
            if ((region == 5 && g_QuestStep >= 22 && g_QuestStep < 25) ||
                (region == 6 && g_QuestStep >= 26 && g_QuestStep < 29))
            {
                g_ItemNotice = L"마을 주민: 뿌리와 물길을 살리는 일이 먼저입니다. 목표를 따라가 주세요";
                g_ItemNoticeTimer = 5.0f;
                return true;
            }
            if (!g_RegionRestored[region])
            {
                g_RegionRestored[region] = true;
                AddExperience(35);
                PublishRegionNews(region, std::wstring(kRegionNames[region]) + L"의 우물과 공동 밭이 되살아났습니다. 새 이주자를 맞이합니다.");
                g_ItemNotice = std::wstring(kRegionNames[region]) + L" 정착지 복구 · 주변 마을에 편지를 보냈습니다";
                g_ItemNoticeTimer = 5.0f;
            }
            else
            {
                PublishRegionNews(region, std::wstring(kRegionNames[region]) + L"의 교역로와 공동 밭이 안정되었습니다.");
                g_ItemNotice = std::wstring(kRegionNames[region]) + L"에서 온 편지와 소문을 확인했습니다";
                g_ItemNoticeTimer = 5.0f;
            }
            return true;
        }
        for (int destination = 1; destination < kRegionCount; ++destination)
        {
            const WorldPoint gate = PointAtMapScreen((destination - 0.5f) * kRegionTravelDistance, 0.0f);
            if (Distance(g_PlayerX, g_PlayerY, gate.x, gate.y) > kInteractionRange + 20.0f) continue;
            if (destination == 1 && !g_MistwoodEntered)
            {
                if (g_QuestStep == 7) return false; // Run the established quest gate interaction below.
                g_ItemNotice = L"안개숲 관문은 수로 복구 후 원정 준비와 길목 수호 마물 처치를 마치면 열립니다";
                g_ItemNoticeTimer = 4.5f;
                return true;
            }
            if (destination == 2 && !g_FloodplainEntered)
            {
                if (g_QuestStep == 10 && g_PlayerLevel >= 10) return false; // Keep the established level gate.
                g_ItemNotice = g_PlayerLevel < 10 ? L"범람원 관문은 레벨 10 달성과 안개숲 물길 복구 후 열립니다" :
                    L"범람원 관문은 안개숲 재배·수확 의뢰 후 조사할 수 있습니다";
                g_ItemNoticeTimer = 4.5f;
                return true;
            }
            if (destination == 3 && !IsRegionUnlocked(3))
            {
                if (g_QuestStep != 13 || g_PlayerLevel < 20)
                {
                    g_ItemNotice = g_QuestStep < 13 ? L"산악 고원 길목 · 범람원 수위 조절과 두 작물 수확이 필요합니다" :
                        L"산악 고원 길목 · 레벨 20을 달성해 주세요";
                }
                else
                {
                    g_AdditionalRegionUnlocked[0] = true;
                    g_QuestStep = 14;
                    PublishRegionNews(3, L"범람원에서 산악 고원으로 가는 길이 열렸습니다.");
                    g_ItemNotice = L"산악 고원 길목 개방 · 관개 시설을 조사하세요";
                }
                g_ItemNoticeTimer = 5.0f;
                return true;
            }
            if (destination == 4 && !IsRegionUnlocked(4))
            {
                if (g_QuestStep < 16 || g_PlayerLevel < 30)
                    g_ItemNotice = g_QuestStep < 16 ? L"관개도시 길목 · 산악 고원 관개 시설과 계단밭을 먼저 복구하세요" : L"관개도시 길목 · 레벨 30이 필요합니다";
                else
                {
                    g_AdditionalRegionUnlocked[1] = true;
                    g_QuestStep = 17;
                    PublishRegionNews(4, L"고원의 물길을 따라 고대 관개도시로 가는 길이 열렸습니다.");
                    g_ItemNotice = L"고대 관개도시 개방 · 왕국의 물길 기록을 조사하세요";
                }
                g_ItemNoticeTimer = 5.0f;
                return true;
            }
            if (destination == 5 && !IsRegionUnlocked(5))
            {
                if (g_QuestStep < 21 || g_PlayerLevel < 40)
                    g_ItemNotice = g_QuestStep < 21 ? L"상흔지 길목 · 관개도시 장치를 먼저 복구하세요" : L"상흔지 길목 · 레벨 40이 필요합니다";
                else
                {
                    g_AdditionalRegionUnlocked[2] = true;
                    g_QuestStep = 22;
                    PublishRegionNews(5, L"고대 관개도시에서 뿌리 상흔지로 가는 길이 열렸습니다.");
                    g_ItemNotice = L"뿌리 상흔지 개방 · 오염된 뿌리를 조사하세요";
                }
                g_ItemNoticeTimer = 5.0f;
                return true;
            }
            if (destination == 6 && !IsRegionUnlocked(6))
            {
                if (g_QuestStep < 25 || g_PlayerLevel < 50)
                    g_ItemNotice = g_QuestStep < 25 ? L"생명수 근원 길목 · 상흔지 뿌리 오염을 먼저 정화하세요" : L"생명수 근원 길목 · 레벨 50이 필요합니다";
                else
                {
                    g_AdditionalRegionUnlocked[3] = true;
                    g_QuestStep = 26;
                    PublishRegionNews(6, L"상흔지를 지나 생명수 근원으로 가는 길이 열렸습니다.");
                    g_ItemNotice = L"생명수 근원 개방 · 장치를 조사하세요";
                }
                g_ItemNoticeTimer = 5.0f;
                return true;
            }
            const bool previousReady = destination == 1 ? g_WaterFlowing : (destination == 2 ? g_MistSeedsUnlocked : (destination == 3 ? g_FloodplainWaterBalanced : g_RegionRestored[destination - 1]));
            if (!previousReady)
            {
                g_ItemNotice = std::wstring(kRegionNames[destination]) + L" 방면 길목 · 이전 지역의 물길과 정착지를 먼저 복구하세요";
                g_ItemNoticeTimer = 4.0f;
                return true;
            }
            if (!IsRegionUnlocked(destination))
            {
                if (destination == 1) { g_MistwoodEntered = true; g_QuestStep = 8; }
                else if (destination == 2) { g_FloodplainEntered = true; g_FloodSeedsUnlocked = true; g_QuestStep = 11; }
                else g_AdditionalRegionUnlocked[destination - 3] = true;
                PublishRegionNews(destination, std::wstring(kRegionNames[destination]) + L" 정착지 개방 · 길목 편지로 이웃 마을에 소식을 전했습니다.");
                g_ItemNotice = std::wstring(kRegionNames[destination]) + L" 지역이 개방되었습니다 · 마을 게시판과 주민 집을 찾아보세요";
                g_ItemNoticeTimer = 5.0f;
            }
            else { g_ItemNotice = std::wstring(kRegionNames[destination]) + L" 방면 길목입니다"; g_ItemNoticeTimer = 3.0f; }
            return true;
        }
        return false;
    }

    bool TryTalkWithVillager()
    {
        for (int i = 0; i < kResidentCount; ++i)
        {
            TownResident& resident = g_TownResidents[i];
            if (!IsRegionUnlocked(resident.region) || i == 0 || i == 10 || i == 20) continue;
            const WorldPoint position = ResidentPosition(i);
            if (Distance(g_PlayerX, g_PlayerY, position.x, position.y) >= kInteractionRange) continue;
            const std::wstring name = kResidentNames[i / 10][i % 10];
            if (!g_ResidentIntroduced[i])
            {
                g_ResidentIntroduced[i] = true;
                AddExperience(8);
                if (resident.personality == 0)
                {
                    ++g_HarvestMaterials;
                    g_ItemNotice = name + L": 함께 밭을 돌봐요 · 수확물 +1 · 경험치 +8";
                }
                else if (resident.personality == 1)
                {
                    ++g_OrganicMaterials;
                    g_ItemNotice = name + L": 수리하고 남은 재료예요 · 유기물 +1 · 경험치 +8";
                }
                else if (resident.personality == 2)
                {
                    ++g_HealingHerbCount;
                    g_ItemNotice = name + L": 길에서 쓸 약초를 드릴게요 · 회복 약초 +1 · 경험치 +8";
                }
                else if (resident.personality == 3)
                    g_ItemNotice = name + L": 상점에서 수확물을 약초로 바꿔 드려요 · 경험치 +8";
                else
                    g_ItemNotice = name + L": 마을 바깥의 채집지를 살펴보세요 · 경험치 +8";
            }
            else if (resident.heardRegion >= 0)
            {
                const int source = resident.heardRegion;
                g_ItemNotice = name + L": " + (g_RegionLetter[source].empty() ? (std::wstring(kRegionNames[source]) + L"에서 온 소식입니다.") : g_RegionLetter[source]);
            }
            else g_ItemNotice = name + L" · " + kRegionNames[resident.region] + L"의 " + kResidentRoles[resident.personality] + L" · 우리 집은 이 길목에 있어요";
            g_ItemNoticeTimer = 5.0f;
            return true;
        }
        return false;
    }

    void DrawFrontierFog()
    {
        const float viewHalfWidth = g_WindowWidth * 0.5f;
        const float viewHalfHeight = g_WindowHeight * 0.5f;
        const float backdropHalfWidth = UnlockedRegionHalfWidth();
        const float backdropHalfHeight = UnlockedRegionHalfHeight();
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
        const WorldPoint origin = g_QuestStep == 24 ? kScarBoss : (g_QuestStep == 19 ? kCityBoss : kMonster);
        *x = origin.x + g_MonsterChargeDirectionX * 250.0f * lungeProgress;
        *y = origin.y + g_MonsterChargeDirectionY * 250.0f * lungeProgress;
    }

    const wchar_t* GetObjectiveTarget(WorldPoint* target)
    {
        switch (g_QuestStep)
        {
        case 0: *target = kCompass; return L"뿌리나침반";
        case 1: *target = kMole; return L"토토";
        case 2: *target = kFarm; return L"잿바람 밭";
        case 3: GetMonsterWorldPosition(&target->x, &target->y); return L"마물";
        case 4: *target = g_PlayerLevel < 3 ? kFarm : kSluice; return g_PlayerLevel < 3 ? L"잿바람 밭" : L"수문";
        case 5: *target = kFarm; return L"잿바람 밭";
        case 6: *target = !g_SmallMonsters[4].active ? g_SmallMonsters[5].position : g_SmallMonsters[4].position;
            return L"길목 수호 마물";
        case 7: *target = kMistwoodGate; return L"안개숲 관문";
        case 8: *target = kMistSpring; return L"안개샘";
        case 9: *target = kMistwoodFarm; return L"안개숲 밭";
        case 10: *target = g_PlayerLevel < 10 ? kMistwoodFarm : kMistwoodValve;
            return g_PlayerLevel < 10 ? L"안개숲 밭" : L"물길 관문";
        case 11: *target = kFloodplainValve; return L"수위 조절기";
        case 12: *target = kFloodplainFarm; return L"범람원 논밭";
        case 13: *target = g_PlayerLevel < 20 ? kFloodplainFarm : PointAtMapScreen(kRegionTravelDistance * 2.5f, 0.0f);
            return g_PlayerLevel < 20 ? L"범람원 논밭" : L"산악 고원 길목";
        case 14: *target = kHighlandChannel; return L"고원 관개 시설";
        case 15: *target = kHighlandFarm; return L"고원 계단밭";
        case 16: *target = g_PlayerLevel < 30 ? kHighlandFarm : PointAtMapScreen(kRegionTravelDistance * 3.5f, 0.0f);
            return g_PlayerLevel < 30 ? L"고원 계단밭" : L"관개도시 길목";
        case 17: *target = kCityRecords; return L"도시 기록";
        case 18: *target = kCityFarm; return L"도시 유적밭";
        case 19: GetMonsterWorldPosition(&target->x, &target->y); return L"물길의 파수자";
        case 20: *target = kCityCore; return L"관개 핵심 장치";
        case 21: *target = g_PlayerLevel < 40 ? kCityFarm : PointAtMapScreen(kRegionTravelDistance * 4.5f, 0.0f);
            return g_PlayerLevel < 40 ? L"도시 유적밭" : L"뿌리 상흔지 길목";
        case 22: *target = kScarRoot; return L"오염된 뿌리";
        case 23: *target = kScarFarm; return L"상흔지 정화밭";
        case 24: GetMonsterWorldPosition(&target->x, &target->y); return L"뿌리 오염체";
        case 25: *target = g_PlayerLevel < 50 ? kScarFarm : PointAtMapScreen(kRegionTravelDistance * 5.5f, 0.0f);
            return g_PlayerLevel < 50 ? L"상흔지 정화밭" : L"생명수 근원 길목";
        case 26: case 28: case 29: *target = kSourceCore; return L"생명수 근원";
        case 27: *target = kSourceFarm; return L"근원 밭";
        default: return NULL;
        }
    }

    void GetTotoWorldPosition(float* x, float* y);

    bool IsEnemyAlive(int targetId)
    {
        if (targetId == kBossTarget)
            return (g_QuestStep == 3 && !g_MonsterDefeated) || (g_QuestStep == 19 && !g_CityBossDefeated) ||
                (g_QuestStep == 24 && !g_ScarBossDefeated);
        return targetId >= 0 && targetId < kSmallMonsterCount && g_SmallMonsters[targetId].active;
    }

    void GetEnemyWorldPosition(int targetId, float* x, float* y)
    {
        if (targetId == kBossTarget) GetMonsterWorldPosition(x, y);
        else { *x = g_SmallMonsters[targetId].position.x; *y = g_SmallMonsters[targetId].position.y; }
    }

    bool IsEnemyPlayerAggro(int targetId)
    {
        if (targetId == kBossTarget) return g_BossPlayerAggro || g_BossRetaliating;
        return targetId >= 0 && targetId < kSmallMonsterCount && g_SmallMonsters[targetId].playerAggro;
    }

    int FindCompanionTarget()
    {
        if (g_CompanionMode == CompanionHold) return kNoEnemyTarget;
        float totoX, totoY;
        GetTotoWorldPosition(&totoX, &totoY);
        int bestTarget = kNoEnemyTarget;
        float bestDistance = 540.0f;
        for (int targetId = kBossTarget; targetId < kSmallMonsterCount; ++targetId)
        {
            if (!IsEnemyAlive(targetId)) continue;
            const bool retaliation = targetId == kBossTarget ? g_BossRetaliating :
                (targetId >= 0 && targetId < kSmallMonsterCount && g_SmallMonsterRetaliating[targetId]);
            if (g_CompanionMode == CompanionAssist && !IsEnemyPlayerAggro(targetId)) continue;
            float enemyX, enemyY;
            GetEnemyWorldPosition(targetId, &enemyX, &enemyY);
            const float distance = Distance(totoX, totoY, enemyX, enemyY);
            const float targetRange = retaliation ? 540.0f : 350.0f;
            if (distance < targetRange && distance < bestDistance) { bestDistance = distance; bestTarget = targetId; }
        }
        return bestTarget;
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

    void DrawCompanionModel(CompanionKind kind, float x, float y, bool moving, float yaw)
    {
        if (kind == CompanionMole)
            g_Renderer->DrawModelAssembly("NPC_TOTO_MOLE_", x, y + 12.0f, 27.0f,
                g_SceneTime, NULL, 1.0f, 0.96f, 0.88f, 0.0f, 0.0f, true, yaw);
        else if (kind == CompanionHawk)
            g_Renderer->DrawModel("MOB_DUSKWING_HARRIER", x, y + 42.0f + std::sin(g_SceneTime * 3.0f) * 4.0f,
                24.0f, g_SceneTime, "MOB_Fly", 1.0f, 0.94f, 0.83f, 0.0f, 0.0f, true, yaw);
        else if (kind == CompanionBoar)
            g_Renderer->DrawModel("MOB_ASHBACK_BOAR", x, y + 12.0f, 23.0f, g_SceneTime,
                moving ? "MOB_Run" : "MOB_Idle", 1.0f, 0.94f, 0.86f, 0.0f, 0.0f, true, yaw);
        else
            g_Renderer->DrawModel("COMPANION_FOX", x, y + 12.0f, 24.0f, g_SceneTime,
                moving ? (g_TotoAttackTimer > 0.0f ? "Fox_Run" : "Fox_Walk") : NULL,
                1.0f, 1.0f, 1.0f, 0.0f, 0.0f, true, yaw);
    }

    bool TryRecruitCompanion()
    {
        if (!g_MoleRescued) return false;
        for (int i = 1; i < CompanionCount; ++i)
        {
            if (!IsRegionUnlocked(i) || g_CompanionRecruited[i] ||
                Distance(g_PlayerX, g_PlayerY, kCompanionMeeting[i].x, kCompanionMeeting[i].y) >= 90.0f) continue;
            if (g_CompanionQuestState[i] == 0)
            {
                g_CompanionQuestState[i] = 1;
                g_ItemNotice = i == CompanionHawk ? L"솔의 부탁 · 안개숲의 둥지를 G로 조사하세요" :
                    (i == CompanionBoar ? L"멧돼지의 부탁 · 범람원의 마물 2마리를 처치하세요" :
                        L"여우의 부탁 · 고원의 서로 다른 채집지 2곳을 조사하세요");
                g_ItemNoticeTimer = 7.0f;
                return true;
            }
            if (g_CompanionQuestState[i] == 1)
            {
                g_ItemNotice = i == CompanionHawk ? L"솔이 둥지 소식을 기다립니다 · 화면의 방향 안내를 따라 조사하세요" :
                    (i == CompanionBoar ? L"멧돼지가 범람원의 마물 처치를 기다립니다" : L"여우가 고원의 채집지 조사를 기다립니다");
                g_ItemNoticeTimer = 5.0f;
                return true;
            }
            g_CompanionRecruited[i] = true;
            g_ActiveCompanion = static_cast<CompanionKind>(i);
            g_TotoFollowing = true;
            g_TotoAttackTimer = 0.0f;
            g_TotoAttackTargetId = kNoEnemyTarget;
            g_TotoAttackCooldown = 1.0f;
            AddExperience(100 + i * 20);
            g_ItemNotice = std::wstring(CompanionName(g_ActiveCompanion)) + L" 합류 · " +
                (g_ActiveCompanion == CompanionHawk ? L"근처 적 표시와 공중 공격" :
                (g_ActiveCompanion == CompanionBoar ? L"돌진 강화와 마물 유기물 보너스" : L"채집지 발견과 채집 보너스")) +
                L" · V 동료 변경";
            g_ItemNoticeTimer = 6.0f;
            return true;
        }
        return false;
    }

    void DrawWorld()
    {
        float sx, sy;
        WorldToScreen(kBackdropCenter.x, kBackdropCenter.y, &sx, &sy);
        const float worldBackdropHalfWidth = UnlockedRegionHalfWidth();
        const float worldBackdropHalfHeight = UnlockedRegionHalfHeight();
        g_Renderer->DrawBackdrop(sx, sy, worldBackdropHalfWidth, worldBackdropHalfHeight);
        if (g_MistwoodEntered)
        {
            float forestX, forestY;
            WorldToScreen(kMistwoodStart.x, kMistwoodStart.y, &forestX, &forestY);
            g_Renderer->DrawMaterialRect(forestX, forestY, 1120.0f, 820.0f, 2, 21.0f, 16.0f);
            for (int tree = 0; tree < 28; ++tree)
            {
                const float offsetX = std::sin(tree * 12.71f + 2.2f) * 920.0f;
                const float offsetY = std::sin(tree * 34.19f + 0.6f) * 650.0f;
                if (std::abs(offsetX) < 270.0f && std::abs(offsetY) < 230.0f) continue;
                const float treeX = forestX + offsetX;
                const float treeY = forestY + offsetY;
                if (tree % 2 != 0) continue;
                const float size = 31.0f + (tree % 4) * 3.0f;
                g_Renderer->DrawShadow(treeX, treeY - 17.0f, size * 1.35f, size * 0.58f, 0.56f);
                g_Renderer->DrawModelAssembly("NATURE_FOGWOOD_OLDTREE_", treeX, treeY + 20.0f,
                    size, g_SceneTime, NULL, 0.93f, 1.0f, 0.88f, 0.0f, 0.0f, true);
            }
            const float herbOffsets[][2] = { {-320.0f, 90.0f}, {270.0f, -110.0f}, {450.0f, 170.0f} };
            for (int herb = 0; herb < 3; ++herb)
            {
                const float herbX = forestX + herbOffsets[herb][0];
                const float herbY = forestY + herbOffsets[herb][1];
                g_Renderer->DrawModelAssembly("NATURE_FOGWOOD_MUSHROOM_", herbX, herbY + 4.0f,
                    23.0f, g_SceneTime, NULL, 1.0f, 0.93f, 0.86f, 0.0f, 0.0f, true);
            }
            g_Renderer->DrawModelAssembly("NATURE_FOGWOOD_MOONHERB_", forestX + 120.0f,
                forestY + 120.0f, 26.0f, g_SceneTime, NULL, 0.86f, 1.0f, 0.80f, 2.0f, 0.0f, true);
        }
        if (g_FloodplainEntered)
        {
            float floodX, floodY;
            WorldToScreen(kFloodplainStart.x, kFloodplainStart.y, &floodX, &floodY);
            g_Renderer->DrawMaterialRect(floodX, floodY, 1540.0f, 1050.0f, 3, 28.0f, 20.0f);
            WorldToScreen(kFloodplainStart.x + 380.0f, kFloodplainStart.y - 260.0f, &floodX, &floodY);
            g_Renderer->DrawModelAssembly("TERRAIN_FLOODPLAIN_", floodX, floodY + 8.0f, 44.0f,
                g_SceneTime, NULL, 1.0f, 1.0f, 1.0f, 5.95f, 0.0f, true);
            g_Renderer->DrawModelAssembly("NATURE_FLOODPLAIN_RICE_", floodX, floodY + 6.0f, 40.0f,
                g_SceneTime, NULL, 0.90f, 1.0f, 0.83f, 5.95f, 0.0f, true);
            g_Renderer->DrawModelAssembly("NATURE_FLOODPLAIN_REED_", floodX + 160.0f, floodY + 10.0f,
                24.0f, g_SceneTime, NULL, 1.0f, 0.98f, 0.79f, 10.0f, 0.0f, true);
            for (int reed = 0; reed < 32; ++reed)
            {
                const float offsetX = std::sin(reed * 13.7f + 0.8f) * 1330.0f;
                const float offsetY = std::sin(reed * 27.3f + 1.4f) * 860.0f;
                if (std::abs(offsetX) < 300.0f && std::abs(offsetY) < 230.0f) continue;
                const float reedX = floodX + offsetX, reedY = floodY + offsetY;
                if (reed % 3 == 0)
                {
                    g_Renderer->DrawShadow(reedX, reedY - 8.0f, 25.0f, 8.0f, 0.5f);
                    g_Renderer->DrawModelAssembly("NATURE_FLOODPLAIN_REED_", reedX, reedY + 10.0f,
                        22.0f, g_SceneTime, NULL, 0.98f, 1.0f, 0.77f, 10.0f, 0.0f, true);
                }
            }
        }
        for (int region = 3; region < kRegionCount; ++region)
        {
            if (!IsRegionUnlocked(region)) continue;
            const WorldPoint center = RegionCenter(region);
            float terrainX, terrainY;
            WorldToScreen(center.x, center.y, &terrainX, &terrainY);
            const int terrainMaterial = region == 4 ? 3 : (region == 5 ? (g_RegionRestored[5] ? 2 : 3) : (region == 6 ? 2 : region % 5));
            g_Renderer->DrawMaterialRect(terrainX, terrainY, 1810.0f, 1290.0f, terrainMaterial, 33.0f, 24.0f);
            g_Renderer->DrawMaterialRect(terrainX, terrainY - 410.0f, 1550.0f, 62.0f,
                region % 5 == 0 ? 3 : 0, 31.0f, 2.0f);
        }
        DrawFrontierRubble();

        WorldToScreen(-630.0f, 30.0f, &sx, &sy);
        g_Renderer->DrawShadow(sx, sy - 25.0f, 100.0f, 27.0f, 0.62f);
        g_Renderer->DrawProp(1, 1, sx, sy + 56.0f, 93.0f, 112.0f);

        WorldToScreen(kCompass.x, kCompass.y, &sx, &sy);
        g_Renderer->DrawShadow(sx, sy - 12.0f, 44.0f, 18.0f, 0.70f);
        g_Renderer->DrawProp(0, g_CompassAwake ? 2 : 0, sx, sy + 15.0f, 43.0f, 52.0f);
        if (g_CompassAwake) g_Renderer->AddPointLight(sx, sy + 15.0f, 220.0f, 1.0f, 0.55f, 0.20f, 0.52f);

        // Scatter the authored rubble kit around the old settlement and show a
        // modeled well at the village center. The kit's preview layout is
        // normalized by its Blender staging origin.
        for (int rubble = 0; rubble < 5; ++rubble)
        {
            const float rx = -740.0f + (rubble % 3) * 92.0f;
            const float ry = 440.0f + (rubble / 3) * 86.0f;
            WorldToScreen(rx, ry, &sx, &sy);
            g_Renderer->DrawModel("PROP_WASTELAND_RUBBLE_0" + std::to_string(rubble),
                sx, sy, 24.0f, g_SceneTime, NULL, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, true);
        }
        WorldToScreen(RegionCenter(0).x + 190.0f, RegionCenter(0).y - 210.0f, &sx, &sy);
        g_Renderer->DrawShadow(sx, sy - 7.0f, 44.0f, 18.0f, 0.50f);
        g_Renderer->DrawModelAssembly("PROP_VILLAGE_WELL_", sx, sy + 5.0f, 19.0f,
            g_SceneTime, NULL, 1.0f, 1.0f, 1.0f, 4.0f, 0.0f, true);

        DrawFarm();
        DrawSettlements();
        DrawResidents();
        for (int i = 1; i < CompanionCount; ++i)
        {
            if (!g_MoleRescued || !IsRegionUnlocked(i) || g_CompanionRecruited[i]) continue;
            float animalX, animalY;
            WorldToScreen(kCompanionMeeting[i].x, kCompanionMeeting[i].y, &animalX, &animalY);
            if (std::abs(animalX) > g_WindowWidth * 0.5f + 80.0f || std::abs(animalY) > g_WindowHeight * 0.5f + 80.0f) continue;
            g_Renderer->DrawShadow(animalX, animalY - 8.0f, 28.0f, 10.0f, 0.5f);
            DrawCompanionModel(static_cast<CompanionKind>(i), animalX, animalY, false, 0.0f);
            g_Renderer->DrawHudText(std::wstring(CompanionName(static_cast<CompanionKind>(i))) +
                (g_CompanionQuestState[i] == 0 ? L" · G 대화" : (g_CompanionQuestState[i] == 1 ? L" · 부탁 진행 중" : L" · G 보고")),
                animalX + g_WindowWidth * 0.5f - 50.0f, g_WindowHeight * 0.5f - animalY - 88.0f, 130.0f);
        }

        if (g_CompanionQuestState[CompanionHawk] == 1)
        {
            float nx, ny;
            WorldToScreen(kHawkNest.x, kHawkNest.y, &nx, &ny);
            if (std::abs(nx) < g_WindowWidth * 0.5f + 60.0f && std::abs(ny) < g_WindowHeight * 0.5f + 60.0f)
            {
                g_Renderer->DrawModel("VILLAGE_PLANTER", nx, ny, 20.0f, g_SceneTime, NULL, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, true);
                g_Renderer->DrawHudText(L"솔의 둥지 · G 조사", nx + g_WindowWidth * 0.5f - 50.0f, g_WindowHeight * 0.5f - ny - 50.0f, 130.0f);
            }
        }
        for (int i = 0; i < 12; ++i)
        {
            if (!g_WorldDrops[i].active) continue;
            WorldToScreen(g_WorldDrops[i].position.x, g_WorldDrops[i].position.y, &sx, &sy);
            g_Renderer->DrawShadow(sx, sy - 9.0f, 15.0f, 6.0f, 0.55f);
            if (g_WorldDrops[i].type == 0)
                g_Renderer->DrawModelAssembly("DROP_SEED_", sx, sy + 8.0f, 18.0f,
                    g_SceneTime, NULL, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, true);
            else if (g_WorldDrops[i].type == 1)
                g_Renderer->DrawModelAssembly("DROP_WEAPON_UPGRADE_", sx, sy + 8.0f, 18.0f,
                    g_SceneTime, NULL, 1.0f, 1.0f, 1.0f, 9.0f, 0.0f, true);
            else
                g_Renderer->DrawModelAssembly("DROP_HEALING_POTION_", sx, sy + 8.0f, 18.0f,
                    g_SceneTime, NULL, 1.0f, 1.0f, 1.0f, 7.0f, 0.0f, true);
        }

        for (int i = 0; i < kSmallMonsterCount; ++i)
        {
            if (!g_SmallMonsters[i].active) continue;
            WorldToScreen(g_SmallMonsters[i].position.x, g_SmallMonsters[i].position.y, &sx, &sy);
            if (g_MoleRescued && g_TotoFollowing && g_ActiveCompanion == CompanionHawk &&
                Distance(g_PlayerX, g_PlayerY, g_SmallMonsters[i].position.x, g_SmallMonsters[i].position.y) < 420.0f)
                g_Renderer->DrawEllipse(sx, sy - 8.0f, 30.0f, 12.0f, 0.95f, 0.72f, 0.28f, 0.55f);
            g_Renderer->DrawShadow(sx, sy - 12.0f, 25.0f, 10.0f, 0.66f);
            if (g_SmallMonsterWindup[i] > 0.0f)
            {
                const float warning = 0.48f + 0.32f * std::sin(g_SceneTime * 22.0f);
                g_Renderer->DrawCombatEffect(2, sx, sy + 8.0f, 54.0f, 38.0f, 0.0f, warning,
                    0.95f, 0.30f, 0.18f);
            }
            const float monsterPhase = g_SmallMonsterMoving[i] ? g_SmallMonsterMovePhase[i] : g_SceneTime * 1.8f;
            const int variant = g_SmallMonsters[i].variant;
            if (variant == 0)
                g_Renderer->DrawModel("MOB_THORNWOLF", sx, sy + 16.0f, 26.0f, monsterPhase,
                    g_SmallMonsterMoving[i] ? "MOB_Run" : "MOB_Idle");
            else if (variant == 1)
                g_Renderer->DrawModel("MOB_MUDBACK_TORTOISE", sx, sy + 16.0f, 26.0f, monsterPhase,
                    g_SmallMonsterMoving[i] ? "MOB_Walk" : "MOB_Idle");
            else
                g_Renderer->DrawModel("MOB_CINDER_VIPER", sx, sy + 16.0f, 26.0f, monsterPhase,
                    g_SmallMonsterMoving[i] ? "MOB_Run" : "MOB_Idle");
            g_Renderer->DrawHudText(SmallMonsterName(g_SmallMonsters[i].variant),
                sx + g_WindowWidth * 0.5f - 48.0f, g_WindowHeight * 0.5f - sy - 37.0f, 112.0f);
            g_Renderer->DrawSolidRectSized(sx, sy + 49.0f, 17.0f, 2.5f, 0.16f, 0.07f, 0.05f, 0.92f);
            g_Renderer->DrawSolidRectSized(sx - 17.0f + 34.0f * g_SmallMonsters[i].health / 2.0f,
                sy + 49.0f, 34.0f * g_SmallMonsters[i].health / 2.0f, 2.0f, 0.73f, 0.32f, 0.16f, 0.95f);
        }

        if (!g_MoleRescued)
        {
            WorldToScreen(kMole.x, kMole.y, &sx, &sy);
            g_Renderer->DrawShadow(sx, sy - 19.0f, 39.0f, 15.0f, 0.68f);
            g_Renderer->DrawModelAssembly("NPC_TOTO_MOLE_", sx, sy + 12.0f, 27.0f,
                g_SceneTime, NULL, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, true);
            g_Renderer->DrawTextBitmap(L"토토", sx + g_WindowWidth * 0.5f - 18.0f,
                sy + g_WindowHeight * 0.5f + 66.0f);
        }

        if ((g_QuestStep == 3 && !g_MonsterDefeated) || (g_QuestStep == 19 && !g_CityBossDefeated) ||
            (g_QuestStep == 24 && !g_ScarBossDefeated))
        {
            float monsterX, monsterY;
            GetMonsterWorldPosition(&monsterX, &monsterY);
            WorldToScreen(monsterX, monsterY, &sx, &sy);
            if (g_MoleRescued && g_TotoFollowing && g_ActiveCompanion == CompanionHawk &&
                Distance(g_PlayerX, g_PlayerY, monsterX, monsterY) < 420.0f)
                g_Renderer->DrawEllipse(sx, sy - 12.0f, 58.0f, 21.0f, 0.95f, 0.72f, 0.28f, 0.55f);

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
            float bossFacing = ((g_PlayerX - monsterX) - (g_PlayerY - monsterY)) * kInvSqrtTwo < 0.0f ? -1.0f : 1.0f;
            if (g_MonsterAttackState == MonsterCharging)
                bossFacing = (g_MonsterChargeDirectionX - g_MonsterChargeDirectionY) < 0.0f ? -1.0f : 1.0f;
            if (g_QuestStep == 24)
                g_Renderer->DrawModel("BOSS_ROOT_CORRUPTOR", sx, sy, 30.0f, g_SceneTime,
                    NULL, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, true);
            else if (g_QuestStep == 19)
                g_Renderer->DrawModel("BOSS_IRRIGATION_SENTINEL", sx, sy, 30.0f, g_SceneTime,
                    NULL, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, true);
            else
                g_Renderer->DrawModelAssembly("BOSS_GATEKEEPER_", sx, sy + 30.0f, 50.0f,
                    g_SceneTime * 2.2f, NULL,
                    (g_MonsterHealth < 3 || g_MonsterAttackState == MonsterCharging) ? 1.0f : 0.94f,
                    0.90f, 0.82f, 0.0f, -6.0f, true);
            if (g_MonsterHitTimer > 0.0f)
                g_Renderer->AddPointLight(sx, sy + 38.0f, 125.0f, 1.0f, 0.54f, 0.20f, g_MonsterHitTimer * 2.6f);
            const float healthBarY = sy + (g_QuestStep == 19 || g_QuestStep == 24 ? 132.0f : 96.0f);
            g_Renderer->DrawSolidRectSized(sx, healthBarY, 31.0f, 4.0f, 0.20f, 0.08f, 0.06f, 0.92f);
            const float monsterHealthRatio = ClampUnit(g_MonsterHealth / (g_QuestStep == 24 ? 16.0f : (g_QuestStep == 19 ? 12.0f : 3.0f)));
            g_Renderer->DrawSolidRectSized(sx - 31.0f + 62.0f * monsterHealthRatio, healthBarY,
                62.0f * monsterHealthRatio, 3.0f, 0.76f, 0.23f, 0.10f, 0.95f);
            if (g_QuestStep == 19)
                g_Renderer->DrawHudText(L"물길의 파수자", sx + g_WindowWidth * 0.5f - 45.0f,
                    g_WindowHeight * 0.5f - sy - 160.0f, 110.0f);
            else if (g_QuestStep == 24)
                g_Renderer->DrawHudText(L"뿌리 오염체", sx + g_WindowWidth * 0.5f - 45.0f,
                    g_WindowHeight * 0.5f - sy - 160.0f, 110.0f);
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
        g_Renderer->DrawModelAssembly("SITE_SLUICE_", sx, sy + 16.0f, 32.0f,
            g_SceneTime, NULL, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, true);
        if (g_WaterFlowing) g_Renderer->AddPointLight(sx, sy + 25.0f, 245.0f, 0.22f, 0.77f, 0.84f, 0.36f);

        if (g_WaterFlowing)
        {
            WorldToScreen(kMistwoodGate.x, kMistwoodGate.y, &sx, &sy);
            g_Renderer->DrawShadow(sx, sy - 14.0f, 78.0f, 24.0f, 0.75f);
            g_Renderer->DrawModelAssembly("SITE_FOGWOOD_", sx, sy + 22.0f, 34.0f,
                g_SceneTime, NULL, 1.0f, g_MistwoodEntered ? 1.0f : 0.88f, 0.92f, 0.0f, -5.0f, true);
            g_Renderer->DrawHudText(g_MistwoodEntered ? L"안개숲 관문" : L"안개숲 관문 · G 조사",
                sx + g_WindowWidth * 0.5f - 42.0f,
                g_WindowHeight * 0.5f - sy - 91.0f, 110.0f);
        }
        if (g_MistwoodEntered)
        {
            WorldToScreen(kMistSpring.x, kMistSpring.y, &sx, &sy);
            g_Renderer->DrawShadow(sx, sy - 8.0f, 48.0f, 23.0f, 0.70f);
            g_Renderer->DrawEllipse(sx, sy + 8.0f, 44.0f, 27.0f, 0.31f, 0.34f, 0.27f, 1.0f);
            g_Renderer->DrawEllipse(sx, sy + 12.0f, 32.0f, 17.0f, 0.20f, 0.62f, 0.62f, 0.9f);
            g_Renderer->DrawEllipse(sx, sy + 13.0f, 19.0f, 9.0f, 0.44f, 0.83f, 0.76f, 0.92f);
            g_Renderer->AddPointLight(sx, sy + 12.0f, 210.0f, 0.34f, 0.81f, 0.74f, 0.38f);
            g_Renderer->DrawHudText(L"안개샘", sx + g_WindowWidth * 0.5f - 22.0f,
                g_WindowHeight * 0.5f - sy - 49.0f, 80.0f);

            WorldToScreen(kMistwoodValve.x, kMistwoodValve.y, &sx, &sy);
            // A clear stone arch marks the passage into the floodplain.
            g_Renderer->DrawShadow(sx, sy - 13.0f, 91.0f, 26.0f, 0.76f);
            g_Renderer->DrawModelAssembly("SITE_FLOODPLAIN_", sx, sy + 26.0f, 34.0f,
                g_SceneTime, NULL, 1.0f, 1.0f, 1.0f, 0.0f, -10.0f, true);
            g_Renderer->DrawShadow(sx, sy - 10.0f, 56.0f, 18.0f, 0.70f);
            g_Renderer->DrawModelAssembly("SITE_FLOODPLAIN_", sx, sy + 22.0f, 26.0f,
                g_SceneTime, NULL, 1.0f, 1.0f, 1.0f, 0.0f, -10.0f, true);
            g_Renderer->DrawEllipse(sx, sy + 15.0f, 12.0f, 12.0f,
                g_QuestStep >= 10 && g_PlayerLevel >= 10 ? 0.25f : 0.38f, 0.73f, 0.69f, 0.95f);
            g_Renderer->AddPointLight(sx, sy + 15.0f, 150.0f, 0.26f, 0.75f, 0.69f, 0.25f);
            g_Renderer->DrawHudText(L"범람원 물길 관문", sx + g_WindowWidth * 0.5f - 58.0f,
                g_WindowHeight * 0.5f - sy - 60.0f, 130.0f);
        }

        if (g_FloodplainEntered)
        {
            WorldToScreen(kFloodplainStart.x + 380.0f, kFloodplainStart.y - 260.0f, &sx, &sy);
            g_Renderer->DrawMaterialRect(sx, sy, 250.0f, 150.0f, 3, 8.0f, 5.0f);
            g_Renderer->DrawSolidRectSized(sx, sy + 18.0f, 258.0f, 16.0f, 0.43f, 0.35f, 0.22f, 1.0f);
            g_Renderer->DrawSolidRectSized(sx, sy + 8.0f, 252.0f, 6.0f, 0.58f, 0.49f, 0.31f, 1.0f);
            for (int channel = 0; channel < 3; ++channel)
                g_Renderer->DrawSolidRectSized(sx, sy - 16.0f - channel * 10.0f, 218.0f - channel * 32.0f, 3.0f,
                    0.28f, g_FloodplainWaterBalanced ? 0.68f : 0.38f, g_FloodplainWaterBalanced ? 0.72f : 0.40f, 0.8f);
            g_Renderer->DrawHudText(g_FloodplainWaterBalanced ? L"범람원 · 물이 흐르는 둑과 배수로" : L"범람원 · 마른 둑과 배수로",
                sx + g_WindowWidth * 0.5f - 55.0f,
                g_WindowHeight * 0.5f - sy - 48.0f, 130.0f);

            WorldToScreen(kFloodplainValve.x, kFloodplainValve.y, &sx, &sy);
            g_Renderer->DrawShadow(sx, sy - 13.0f, 58.0f, 18.0f, 0.72f);
            g_Renderer->DrawSolidRectSized(sx, sy + 20.0f, 55.0f, 30.0f, 0.30f, 0.31f, 0.26f, 1.0f);
            g_Renderer->DrawSolidRectSized(sx, sy + 10.0f, 40.0f, 8.0f, 0.43f, 0.40f, 0.30f, 1.0f);
            g_Renderer->DrawSolidRectSized(sx, sy - 4.0f, 6.0f, 28.0f, 0.64f, 0.53f, 0.31f, 1.0f);
            g_Renderer->DrawEllipse(sx, sy - 8.0f, 12.0f, 12.0f,
                g_FloodplainWaterBalanced ? 0.31f : 0.72f,
                g_FloodplainWaterBalanced ? 0.79f : 0.44f,
                g_FloodplainWaterBalanced ? 0.77f : 0.25f, 1.0f);
            if (g_FloodplainWaterBalanced)
                g_Renderer->AddPointLight(sx, sy + 7.0f, 180.0f, 0.25f, 0.78f, 0.75f, 0.32f);
            g_Renderer->DrawHudText(L"범람원 수위 조절기", sx + g_WindowWidth * 0.5f - 58.0f,
                g_WindowHeight * 0.5f - sy - 65.0f, 132.0f);
        }

        if (IsRegionUnlocked(3))
        {
            WorldToScreen(kHighlandChannel.x, kHighlandChannel.y, &sx, &sy);
            if (std::abs(sx) < g_WindowWidth * 0.5f + 120.0f && std::abs(sy) < g_WindowHeight * 0.5f + 120.0f)
            {
                g_Renderer->DrawShadow(sx, sy - 12.0f, 65.0f, 23.0f, 0.6f);
                g_Renderer->DrawModelAssembly("SITE_SLUICE_", sx, sy + 16.0f, 32.0f,
                    g_SceneTime, NULL, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, true);
                if (g_HighlandSeedsUnlocked)
                    g_Renderer->AddPointLight(sx, sy + 20.0f, 160.0f, 0.30f, 0.75f, 0.80f, 0.35f);
                g_Renderer->DrawHudText(g_HighlandSeedsUnlocked ? L"고원 관개 시설 · 복구" : L"고원 관개 시설 · G 조사",
                    sx + g_WindowWidth * 0.5f - 70.0f, g_WindowHeight * 0.5f - sy - 78.0f, 160.0f);
            }
        }

        if (IsRegionUnlocked(4))
        {
            WorldToScreen(kCityRecords.x, kCityRecords.y, &sx, &sy);
            if (std::abs(sx) < g_WindowWidth * 0.5f + 100.0f && std::abs(sy) < g_WindowHeight * 0.5f + 100.0f)
            {
                g_Renderer->DrawShadow(sx, sy - 8.0f, 48.0f, 18.0f, 0.55f);
                g_Renderer->DrawModelAssembly("PROP_VILLAGE_QUEST", sx, sy + 3.0f, 24.0f,
                    g_SceneTime, NULL, 1.0f, 1.0f, 1.0f, 7.25f, 0.0f, true);
                g_Renderer->DrawHudText(L"왕국의 물길 기록 · G 조사", sx + g_WindowWidth * 0.5f - 70.0f,
                    g_WindowHeight * 0.5f - sy - 65.0f, 170.0f);
            }
            WorldToScreen(kCityCore.x, kCityCore.y, &sx, &sy);
            if (std::abs(sx) < g_WindowWidth * 0.5f + 130.0f && std::abs(sy) < g_WindowHeight * 0.5f + 130.0f)
            {
                g_Renderer->DrawShadow(sx, sy - 16.0f, 60.0f, 22.0f, 0.62f);
                g_Renderer->DrawModelAssembly("SITE_SLUICE_", sx, sy + 16.0f, 32.0f,
                    g_SceneTime, NULL, 0.84f, 0.94f, 0.92f, 0.0f, 0.0f, true);
                if (g_RegionRestored[4])
                    g_Renderer->AddPointLight(sx, sy + 20.0f, 180.0f, 0.28f, 0.80f, 0.82f, 0.42f);
                g_Renderer->DrawHudText(g_RegionRestored[4] ? L"관개 핵심 장치 · 복구" : L"관개 핵심 장치",
                    sx + g_WindowWidth * 0.5f - 65.0f, g_WindowHeight * 0.5f - sy - 80.0f, 150.0f);
            }
        }

        if (IsRegionUnlocked(5))
        {
            WorldToScreen(kScarRoot.x, kScarRoot.y, &sx, &sy);
            if (std::abs(sx) < g_WindowWidth * 0.5f + 130.0f && std::abs(sy) < g_WindowHeight * 0.5f + 130.0f)
            {
                g_Renderer->DrawShadow(sx, sy - 12.0f, 65.0f, 23.0f, 0.6f);
                g_Renderer->DrawModel("NATURE_ROOT_VINE_ANCIENT", sx, sy, 35.0f,
                    g_SceneTime, NULL, g_RegionRestored[5] ? 0.7f : 0.8f, g_RegionRestored[5] ? 1.0f : 0.6f, 0.7f, 0.0f, 0.0f, true);
                g_Renderer->DrawHudText(g_RegionRestored[5] ? L"상흔의 뿌리 · 정화" : L"오염된 뿌리 · G 조사",
                    sx + g_WindowWidth * 0.5f - 65.0f, g_WindowHeight * 0.5f - sy - 85.0f, 150.0f);
            }
        }
        if (IsRegionUnlocked(6))
        {
            WorldToScreen(kSourceCore.x, kSourceCore.y, &sx, &sy);
            if (std::abs(sx) < g_WindowWidth * 0.5f + 140.0f && std::abs(sy) < g_WindowHeight * 0.5f + 140.0f)
            {
                g_Renderer->DrawShadow(sx, sy - 14.0f, 80.0f, 28.0f, 0.55f);
                g_Renderer->DrawModel("LIFEWELL_CORE", sx, sy, 35.0f, g_SceneTime,
                    NULL, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, true);
                g_Renderer->AddPointLight(sx, sy + 42.0f, 220.0f, 0.36f, 0.83f, 0.72f, g_EndingChoice == 1 ? 0.72f : 0.42f);
                g_Renderer->DrawHudText(L"생명수 근원 · G 조사", sx + g_WindowWidth * 0.5f - 65.0f,
                    g_WindowHeight * 0.5f - sy - 145.0f, 150.0f);
            }
        }

        for (int region = 3; region < kRegionCount; ++region)
        {
            if (!IsRegionUnlocked(region)) continue;
            const WorldPoint center = RegionCenter(region);
            float terrainX, terrainY;
            WorldToScreen(center.x, center.y, &terrainX, &terrainY);
            if (region == 3 || region == 4)
            {
                for (int rock = 0; rock < 12; ++rock)
                {
                    const float rx = terrainX + (rock - 5.5f) * 92.0f;
                    const float ry = terrainY + std::sin(rock * 5.17f + region) * 490.0f;
                    if (std::abs(rx - terrainX) < 520.0f && std::abs(ry - terrainY) < 500.0f) continue;
                    g_Renderer->DrawShadow(rx, ry - 5.0f, 45.0f, 14.0f, 0.53f);
                    g_Renderer->DrawEllipse(rx, ry + 8.0f, 28.0f, 16.0f, 0.39f, 0.36f, 0.31f, 1.0f);
                    g_Renderer->DrawEllipse(rx - 8.0f, ry + 13.0f, 13.0f, 10.0f, 0.52f, 0.48f, 0.40f, 1.0f);
                }
            }
            else if (region == 5 || region == 6)
            {
                for (int growth = 0; growth < 10; ++growth)
                {
                    const float gx = terrainX + (growth - 4.5f) * 110.0f;
                    const float gy = terrainY + std::sin(growth * 3.13f + region) * 390.0f;
                    if (std::abs(gx - terrainX) < 520.0f && std::abs(gy - terrainY) < 500.0f) continue;
                    g_Renderer->DrawShadow(gx, gy - 4.0f, 23.0f, 7.0f, 0.42f);
                    g_Renderer->DrawSolidRectSized(gx, gy + 14.0f, 4.0f, 24.0f, 0.30f, 0.40f, 0.25f, 1.0f);
                    g_Renderer->DrawEllipse(gx, gy + 31.0f, 13.0f, 12.0f,
                        region == 6 ? 0.29f : 0.61f, region == 6 ? 0.62f : 0.42f, region == 6 ? 0.57f : 0.22f, 1.0f);
                }
            }
        }

        int farthestUnlocked = g_FloodplainEntered ? 2 : (g_MistwoodEntered ? 1 : 0);
        for (int r = 0; r < 4 && g_AdditionalRegionUnlocked[r]; ++r) farthestUnlocked = 3 + r;
        if (farthestUnlocked + 1 >= 3 && farthestUnlocked + 1 < kRegionCount)
        {
            const int destination = farthestUnlocked + 1;
            const WorldPoint gate = PointAtMapScreen((destination - 0.5f) * kRegionTravelDistance, 0.0f);
            WorldToScreen(gate.x, gate.y, &sx, &sy);
            g_Renderer->DrawShadow(sx, sy - 14.0f, 84.0f, 24.0f, 0.62f);
            g_Renderer->DrawSolidRectSized(sx - 46.0f, sy + 34.0f, 15.0f, 57.0f, 0.31f, 0.29f, 0.22f, 1.0f);
            g_Renderer->DrawSolidRectSized(sx + 46.0f, sy + 34.0f, 15.0f, 57.0f, 0.31f, 0.29f, 0.22f, 1.0f);
            g_Renderer->DrawSolidRectSized(sx, sy + 76.0f, 65.0f, 11.0f, 0.42f, 0.37f, 0.27f, 1.0f);
            g_Renderer->DrawEllipse(sx, sy + 38.0f, 28.0f, 36.0f, 0.45f, 0.58f, 0.56f, 0.72f);
            g_Renderer->DrawHudText(std::wstring(L"길목 · ") + kRegionNames[destination], sx + g_WindowWidth * 0.5f - 64.0f,
                g_WindowHeight * 0.5f - sy - 94.0f, 140.0f);
        }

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
        const char* playerAnimation = g_IsMoving ? "NPC_Walk" : "NPC_Idle";
        const float playerAnimationTime = g_IsMoving ? g_WalkTime : g_SceneTime;
        const float playerYaw = FacingYaw(g_PlayerDirection);
        g_Renderer->DrawModel("NPC_BODY_MALE_BASE", playerDrawX, playerDrawY, 34.0f,
            playerAnimationTime, playerAnimation, 0.88f, 0.97f, 0.96f,
            0.0f, 0.0f, false, playerYaw, true);
        g_Renderer->DrawModel("NPC_OUTFIT_PANTS_WORKWEAR", playerDrawX, playerDrawY, 34.0f,
            playerAnimationTime, playerAnimation, 1.0f, 1.0f, 1.0f,
            0.0f, 0.0f, false, playerYaw, true);
        g_Renderer->DrawModel("NPC_HAIR_SHORT_BROWN", playerDrawX, playerDrawY, 34.0f,
            playerAnimationTime, playerAnimation, 1.0f, 1.0f, 1.0f,
            0.0f, 0.0f, false, playerYaw, true);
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
                g_Renderer->DrawCombatEffect(g_ActiveCompanion == CompanionHawk ? 0 : 1, totoSX, totoSY - 8.0f,
                    72.0f, 54.0f, 0.0f, dustPulse);
                if (g_ActiveCompanion != CompanionMole || progress > 0.72f)
                    DrawCompanionModel(g_ActiveCompanion, totoSX,
                        totoSY - (g_ActiveCompanion == CompanionHawk ? dustPulse * 22.0f : 0.0f), true, g_TotoFacingYaw);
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
                DrawCompanionModel(g_ActiveCompanion, totoSX, totoSY,
                    g_TotoFollowing && g_IsMoving, g_TotoFacingYaw);
            }
            if (g_TotoImpactTimer > 0.0f)
            {
                float impactX, impactY;
                WorldToScreen(g_TotoImpactPoint.x, g_TotoImpactPoint.y, &impactX, &impactY);
                const float fade = ClampUnit(g_TotoImpactTimer / 0.22f);
                g_Renderer->DrawCombatEffect(1, impactX, impactY - 8.0f, 82.0f, 58.0f, 0.0f, fade);
            }
            g_Renderer->DrawTextBitmap(CompanionName(g_ActiveCompanion), totoSX + g_WindowWidth * 0.5f - 18.0f,
                totoSY + g_WindowHeight * 0.5f + 64.0f);
        }
        WorldPoint objective = {};
        const wchar_t* objectiveName = GetObjectiveTarget(&objective);
        if (objectiveName && Distance(g_PlayerX, g_PlayerY, objective.x, objective.y) > 120.0f)
        {
            float ox, oy;
            WorldToScreen(objective.x, objective.y, &ox, &oy);
            if (std::abs(ox) < g_WindowWidth * 0.5f - 65.0f &&
                oy > -g_WindowHeight * 0.5f + 35.0f && oy < g_WindowHeight * 0.5f - 90.0f)
            {
                const float pulse = 0.5f + 0.5f * std::sin(g_SceneTime * 3.0f);
                g_Renderer->DrawEllipse(ox, oy - 8.0f, 22.0f + pulse * 3.0f, 8.0f,
                    0.72f, 0.53f, 0.20f, 0.42f);
                g_Renderer->DrawEllipse(ox, oy + 65.0f, 9.0f, 9.0f, 0.19f, 0.13f, 0.07f, 1.0f);
                g_Renderer->DrawEllipse(ox, oy + 65.0f, 6.0f, 6.0f, 0.94f, 0.74f, 0.33f, 1.0f);
                g_Renderer->DrawHudText(objectiveName, ox + g_WindowWidth * 0.5f - 45.0f,
                    g_WindowHeight * 0.5f - oy - 94.0f, 100.0f);
            }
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
        case 5:
        {
            const int harvested = g_HarvestedCropCount - (g_MistwoodHarvestTarget - 1);
            std::wstringstream objective;
            objective << L"원정 식량 준비 · 작물 수확 " << (harvested > 0 ? 1 : 0) << L" / 1";
            return objective.str();
        }
        case 6:
        {
            const int defeated = (g_SmallMonsters[4].active ? 0 : 1) + (g_SmallMonsters[5].active ? 0 : 1);
            std::wstringstream objective;
            objective << L"안개숲 길목 수호 마물 처치 " << defeated << L" / 2";
            return objective.str();
        }
        case 7: return L"[G] 안개숲 관문을 조사하고 통과하세요";
        case 8: return L"안개숲 도착 · [G] 안개샘을 조사하세요";
        case 9:
        {
            const int found = (g_MistCropsHarvested[0] ? 1 : 0) + (g_MistCropsHarvested[1] ? 1 : 0);
            std::wstringstream objective;
            objective << L"안개숲 씨앗 재배·수확 · 이끼약초/뿌리콩 " << found << L" / 2 (C 씨앗 선택)";
            return objective.str();
        }
        case 10: return g_PlayerLevel < 10
            ? L"안개샘 뿌리맥 복구 완료 · 레벨 10 달성 후 [G] 물길 관문 조사"
            : L"[G] 물길 관문을 열어 범람원으로 이동";
        case 11: return L"범람원 수문으로 이동 · [G] 수위 조절 장치 작동";
        case 12:
        {
            const int harvested = (g_FloodCropsHarvested[0] ? 1 : 0) + (g_FloodCropsHarvested[1] ? 1 : 0);
            std::wstringstream objective;
            objective << L"범람원 논밭에서 작물 수확 · 갈대벼/물잠자리풀 " << harvested << L" / 2";
            return objective.str();
        }
        case 13: return g_PlayerLevel < 20 ? L"범람원 복구 완료 · 농사와 전투로 레벨 20 달성" : L"[G] 산악 고원 길목 조사";
        case 14: return L"산악 고원 · [G] 무너진 관개 시설 조사";
        case 15:
        {
            const int harvested = (g_HighlandHarvested[0] ? 1 : 0) + (g_HighlandHarvested[1] ? 1 : 0);
            std::wstringstream objective;
            objective << L"고원 계단밭 · 돌감자와 바람보리 수확 " << harvested << L" / 2";
            return objective.str();
        }
        case 16: return g_PlayerLevel < 30 ? L"고원 복구 완료 · 농사와 전투로 레벨 30 달성" : L"[G] 고대 관개도시 길목 조사";
        case 17: return L"[G] 관개도시의 오래된 물길 기록 조사";
        case 18:
        {
            const int count = (g_CityHarvested[0] ? 1 : 0) + (g_CityHarvested[1] ? 1 : 0);
            std::wstringstream objective;
            objective << L"유적밭 · 호박뿌리와 기억씨앗 수확 " << count << L" / 2";
            return objective.str();
        }
        case 19: return L"[Space] 물길의 파수자 격파 · 돌진 경고를 피하세요";
        case 20: return L"[G] 관개 핵심 장치를 조사해 도시의 물길 복구";
        case 21: return g_PlayerLevel < 40 ? L"관개도시 복구 완료 · 레벨 40 달성" : L"[G] 뿌리 상흔지 길목 조사";
        case 22: return L"[G] 상흔지의 오염된 뿌리를 조사하세요";
        case 23:
        {
            const int count = (g_ScarHarvested[0] ? 1 : 0) + (g_ScarHarvested[1] ? 1 : 0);
            std::wstringstream objective;
            objective << L"상흔지 정화밭 · 정화무와 잿빛덩굴 수확 " << count << L" / 2";
            return objective.str();
        }
        case 24: return L"[Space] 뿌리 오염체를 처치하고 정화하세요";
        case 25: return g_PlayerLevel < 50 ? L"상흔지 정화 완료 · 레벨 50 달성" : L"[G] 생명수 근원 길목 조사";
        case 26: return L"[G] 생명수 근원을 조사하세요";
        case 27: return L"근원 밭에서 근원 씨앗을 심고 수확하세요";
        case 28: return L"[G] 생명수 장치로 돌아가 선택을 준비하세요";
        case 29: return L"생명력의 흐름 선택 · [1] 집중 · [2] 나눔";
        case 30: return g_EndingChoice == 1 ? L"결말 · 생명력이 근원에 집중되었습니다" : L"결말 · 생명력이 여러 지역에 나누어졌습니다";
        default: return L"범람원 정착지와 물길을 살펴보세요";
        }
    }

    std::wstring ResidentQuestObjective()
    {
        if (g_FloodplainEntered && g_FloodResidentQuest > 0 && g_FloodResidentQuest < 3)
        {
            std::wstringstream text;
            text << L"둑지기 의뢰 · 갈대벼 " << (g_FloodCropHarvestCount[0] > 2 ? 2 : g_FloodCropHarvestCount[0])
                << L"/2 · 물잠자리풀 " << (g_FloodCropHarvestCount[1] > 2 ? 2 : g_FloodCropHarvestCount[1]) << L"/2";
            if (g_FloodCropHarvestCount[0] >= 2 && g_FloodCropHarvestCount[1] >= 2) text << L" · [G] 보고";
            return text.str();
        }
        if (g_MistwoodEntered && g_MistResidentQuest > 0 && g_MistResidentQuest < 3)
            return g_MistCropsHarvested[0] && g_MistCropsHarvested[1]
                ? L"약초꾼 의뢰 완료 · 세린에게 [G] 보고" : L"약초꾼 의뢰 · 이끼약초와 뿌리콩 각 1회 수확";
        if (g_DesertResidentQuest > 0 && g_DesertResidentQuest < 3)
        {
            std::wstringstream text;
            text << L"조사원 의뢰 · 잿껍질 핵 " << (g_DesertCoreCount > 3 ? 3 : g_DesertCoreCount) << L"/3";
            if (g_DesertCoreCount >= 3) text << L" · [G] 보고";
            return text.str();
        }
        return L"";
    }

    bool TryInteractWithResident()
    {
        if (Distance(g_PlayerX, g_PlayerY, kDesertResident.x, kDesertResident.y) < kInteractionRange)
        {
            if (!g_CompassAwake || !g_MoleRescued)
                g_ItemNotice = L"아라: 뿌리나침반을 깨우고 토토를 도운 뒤 다시 와 주세요";
            else if (g_DesertResidentQuest == 0)
            {
                g_DesertResidentQuest = 1;
                g_ItemNotice = L"아라의 의뢰: 잿바람 마물에게서 잿껍질 핵 3개를 모아 주세요";
            }
            else if (g_DesertResidentQuest == 1 && g_DesertCoreCount >= 3)
            {
                g_DesertResidentQuest = 3;
                ++g_FarmCharmCount;
                AddExperience(45);
                g_ItemNotice = L"아라에게 잿껍질 핵 전달 · 경작 부적과 경험치 획득";
            }
            else if (g_DesertResidentQuest == 3) g_ItemNotice = L"아라: 물길이 돌아왔어요. 밭도 다시 살릴 수 있겠네요";
            else g_ItemNotice = L"아라: 잿바람 마물을 처치해 잿껍질 핵을 모아 주세요";
            g_ItemNoticeTimer = 4.0f;
            return true;
        }
        if (g_MistwoodEntered && Distance(g_PlayerX, g_PlayerY, kMistResident.x, kMistResident.y) < kInteractionRange)
        {
            if (g_MistResidentQuest == 0)
            {
                g_MistResidentQuest = 1;
                g_ItemNotice = L"세린의 의뢰: 안개숲 밭에서 이끼약초와 뿌리콩을 수확해 주세요";
            }
            else if (g_MistResidentQuest == 1 && g_MistCropsHarvested[0] && g_MistCropsHarvested[1])
            {
                g_MistResidentQuest = 3;
                ++g_FarmCharmCount;
                g_HealingHerbCount += 2;
                AddExperience(55);
                g_ItemNotice = L"세린에게 약초 전달 · 경작 부적과 회복 약초 획득";
            }
            else if (g_MistResidentQuest == 3) g_ItemNotice = L"세린: 샘물이 숲 밭까지 스며들고 있어요";
            else g_ItemNotice = L"세린: 이끼약초와 뿌리콩을 각각 한 번 수확해 주세요";
            g_ItemNoticeTimer = 4.0f;
            return true;
        }
        if (g_FloodplainEntered && Distance(g_PlayerX, g_PlayerY, kFloodResident.x, kFloodResident.y) < kInteractionRange)
        {
            if (g_FloodResidentQuest == 0)
            {
                g_FloodResidentQuest = 1;
                g_ItemNotice = L"도윤의 의뢰: 논에서 갈대벼와 물잠자리풀을 각각 두 번 수확해 주세요";
            }
            else if (g_FloodResidentQuest == 1 && g_FloodCropHarvestCount[0] >= 2 && g_FloodCropHarvestCount[1] >= 2)
            {
                g_FloodResidentQuest = 3;
                g_WeaponShardCount += 2;
                g_HealingHerbCount += 2;
                AddExperience(85);
                g_ItemNotice = L"도윤에게 수확물 전달 · 무기 파편, 회복 약초, 경험치 획득";
            }
            else if (g_FloodResidentQuest == 3) g_ItemNotice = L"도윤: 둑이 버텨 주니 마을터를 복구할 수 있겠습니다";
            else g_ItemNotice = L"도윤: 갈대벼와 물잠자리풀을 논에서 각각 두 번 수확해 주세요";
            g_ItemNoticeTimer = 4.0f;
            return true;
        }
        return false;
    }

    std::wstring ControlHint()
    {
        return L"WASD / 방향키 이동 · G 조사 · F 심기/수확 · Space 공격";
    }

    std::wstring ObjectiveDirection()
    {
        WorldPoint target = {};
        const wchar_t* name = GetObjectiveTarget(&target);
        if (!name) return L"";
        float x, y;
        WorldToScreen(target.x, target.y, &x, &y);
        if (std::abs(x) < 100.0f && std::abs(y) < 85.0f) return std::wstring(L"목표 · ") + name + L" · 주변을 살펴보세요";
        const wchar_t* direction = std::abs(x) > std::abs(y) * 1.8f ? (x < 0 ? L"왼쪽" : L"오른쪽") :
            (std::abs(y) > std::abs(x) * 1.8f ? (y > 0 ? L"위쪽" : L"아래쪽") :
                (y > 0 ? (x < 0 ? L"왼쪽 위" : L"오른쪽 위") : (x < 0 ? L"왼쪽 아래" : L"오른쪽 아래")));
        return std::wstring(L"목표 방향 · ") + direction + L" · " + name;
    }

    void DrawOffscreenObjective(float panelWidth, float panelHeight)
    {
        WorldPoint target = {};
        const wchar_t* name = GetObjectiveTarget(&target);
        if (!name) return;
        float x, y;
        WorldToScreen(target.x, target.y, &x, &y);
        const float halfWidth = g_WindowWidth * 0.5f;
        const float halfHeight = g_WindowHeight * 0.5f;
        if (std::abs(x) < halfWidth - 65.0f && y > -halfHeight + 35.0f && y < halfHeight - 90.0f) return;

        // Intersect the direction from the player with a safe rectangle inside the viewport.
        const float markerWidth = MinFloat(184.0f, static_cast<float>(g_WindowWidth) - 24.0f);
        const float markerHeight = 54.0f;
        const float safeX = MaxFloat(1.0f, halfWidth - markerWidth * 0.5f - 12.0f);
        const float safeY = MaxFloat(1.0f, halfHeight - markerHeight * 0.5f - 12.0f);
        const float scaleX = std::abs(x) > 0.001f ? safeX / std::abs(x) : 1.0e9f;
        const float scaleY = std::abs(y) > 0.001f ? safeY / std::abs(y) : 1.0e9f;
        const float scale = MinFloat(scaleX, scaleY);
        float left = halfWidth + x * scale - markerWidth * 0.5f;
        float top = halfHeight - y * scale - markerHeight * 0.5f;
        // The left HUD panels occupy the top and bottom corners.
        if (left < panelWidth + 12.0f && top < panelHeight + 10.0f)
            top = panelHeight + 16.0f;
        if (left < panelWidth + 12.0f && top + markerHeight > g_WindowHeight - 178.0f)
            top = g_WindowHeight - 178.0f - markerHeight - 6.0f;
        top = ClampFloat(top, 12.0f, static_cast<float>(g_WindowHeight) - markerHeight - 12.0f);
        left = ClampFloat(left, 12.0f, static_cast<float>(g_WindowWidth) - markerWidth - 12.0f);

        const wchar_t* direction = std::abs(x) > std::abs(y) * 1.8f ? (x < 0 ? L"← 왼쪽" : L"→ 오른쪽") :
            (std::abs(y) > std::abs(x) * 1.8f ? (y > 0 ? L"↑ 위쪽" : L"↓ 아래쪽") :
                (y > 0 ? (x < 0 ? L"↖ 왼쪽 위" : L"↗ 오른쪽 위") : (x < 0 ? L"↙ 왼쪽 아래" : L"↘ 오른쪽 아래")));
        g_Renderer->DrawHudPanel(left, top, markerWidth, markerHeight);
        g_Renderer->DrawHudWrappedText(std::wstring(direction) + L" · " + name,
            left + 9.0f, top + 4.0f, markerWidth - 18.0f, 2);
    }

    void DrawHud()
    {
        const float panelWidth = MinFloat(510.0f, static_cast<float>(g_WindowWidth) - 24.0f);
        const float textMaxWidth = panelWidth - 32.0f;
        const std::wstring residentObjective = ResidentQuestObjective();
        const float panelHeight = residentObjective.empty() ? 168.0f : 192.0f;
        g_Renderer->DrawHudPanel(12.0f, 10.0f, panelWidth, panelHeight);
        g_Renderer->DrawHudPanel(12.0f, g_WindowHeight - 70.0f, panelWidth, 58.0f);
        const float playerMapX = ((g_PlayerX - kBackdropCenter.x) - (g_PlayerY - kBackdropCenter.y)) * kInvSqrtTwo;
        const int playerRegion = static_cast<int>(ClampFloat(std::round(playerMapX / kRegionTravelDistance), 0.0f, static_cast<float>(kRegionCount - 1)));
        const std::wstring regionTitle = std::wstring(L"생명의 경작자 · ") + kRegionNames[playerRegion];
        g_Renderer->DrawHudWrappedText(regionTitle, 28.0f, 15.0f, textMaxWidth - 76.0f, 1);
        // Health pips and experience bar use the same screen coordinates as the HUD.
        for (int i = 0; i < 5; ++i)
        {
            const float px = 12.0f + panelWidth - 20.0f - (4 - i) * 12.0f - g_WindowWidth * 0.5f;
            const float py = g_WindowHeight * 0.5f - 27.0f;
            const bool filled = i < static_cast<int>(g_PlayerHealth);
            g_Renderer->DrawSolidRectSized(px, py, 4.5f, 5.0f,
                filled ? 0.78f : 0.25f, filled ? 0.30f : 0.19f, filled ? 0.20f : 0.14f, 1.0f);
        }
        g_Renderer->DrawHudWrappedText(QuestObjective(), 28.0f, 39.0f, textMaxWidth, 2);
        g_Renderer->DrawHudWrappedText(ControlHint(), 28.0f, g_WindowHeight - 68.0f, textMaxWidth, 1);
        const std::wstring controls = L"C 씨앗 · H 회복 · B 퇴비 · R 제작 · Q 대기 · V 동료 · 1/2/3 명령";
        g_Renderer->DrawHudWrappedText(controls, 28.0f, g_WindowHeight - 44.0f, textMaxWidth, 1);
        if (g_ItemNoticeTimer > 0.0f && !g_ItemNotice.empty())
        {
            g_Renderer->DrawHudPanel(12.0f, g_WindowHeight - 138.0f, panelWidth, 62.0f);
            g_Renderer->DrawHudWrappedText(g_ItemNotice, 28.0f, g_WindowHeight - 132.0f, textMaxWidth, 2);
        }
        std::wstringstream status;
        status << L"생명력 " << static_cast<int>(g_PlayerHealth) << L" / 5";
        if ((g_QuestStep == 3 || g_QuestStep == 19 || g_QuestStep == 24) && g_MonsterAttackState == MonsterTelegraph)
            status << L" · 돌진! 옆으로 피하세요";
        else if (g_RespawnMessageTimer > 0.0f)
            status << L" · 야영지에서 회복";
        if (g_MoleRescued)
        {
            status << L" · " << CompanionName(g_ActiveCompanion) << (g_TotoFollowing ? L" 동행" : L" 대기");
            status << (g_CompanionMode == CompanionAuto ? L" · 자동" : (g_CompanionMode == CompanionAssist ? L" · 지원" : L" · 공격 금지"));
        }
        else status << L" · 토토를 찾아보세요";
        g_Renderer->DrawHudWrappedText(status.str(), 28.0f, 87.0f, textMaxWidth, 1);
        std::wstringstream progress;
        progress << L"레벨 " << g_PlayerLevel << L" · 경험치 " << g_Experience << L" / " << g_NextLevelExperience;
        progress << L" · 토양 " << static_cast<int>(g_SoilHealth) << L"%";
        g_Renderer->DrawHudWrappedText(progress.str(), 28.0f, 111.0f, textMaxWidth, 1);
        const float barWidth = textMaxWidth;
        const float barX = 28.0f + barWidth * 0.5f - g_WindowWidth * 0.5f;
        const float barY = g_WindowHeight * 0.5f - 137.0f;
        const float xpRatio = g_PlayerLevel >= 50 ? 1.0f : ClampUnit(static_cast<float>(g_Experience) / MaxFloat(1.0f, static_cast<float>(g_NextLevelExperience)));
        g_Renderer->DrawSolidRectSized(barX, barY, barWidth * 0.5f, 1.5f, 0.25f, 0.20f, 0.14f, 1.0f);
        if (xpRatio > 0.0f)
            g_Renderer->DrawSolidRectSized(barX - barWidth * 0.5f + barWidth * xpRatio * 0.5f,
                barY, barWidth * xpRatio * 0.5f, 1.5f, 0.38f, 0.71f, 0.56f, 1.0f);
        g_Renderer->DrawHudWrappedText(ObjectiveDirection(), 28.0f, 143.0f, textMaxWidth, 1);
        if (!residentObjective.empty())
            g_Renderer->DrawHudWrappedText(residentObjective, 28.0f, 167.0f, textMaxWidth, 1);
        if (IsInsideFarm(g_PlayerX, g_PlayerY))
        {
            std::wstringstream supplies;
            supplies << L"수확물 " << g_HarvestMaterials << L" · 유기물 " << g_OrganicMaterials << L" · 회복 약초 " << g_HealingHerbCount;
            g_Renderer->DrawHudPanel(12.0f, g_WindowHeight - 178.0f, panelWidth, 36.0f);
            g_Renderer->DrawHudWrappedText(supplies.str(), 28.0f, g_WindowHeight - 174.0f, textMaxWidth, 1);
        }
        int activeAnimalQuest = 0;
        for (int i = 1; i < CompanionCount; ++i)
            if (!g_CompanionRecruited[i] && g_CompanionQuestState[i] > 0) { activeAnimalQuest = i; break; }
        if (activeAnimalQuest && g_QuestStep != 29 && g_QuestStep != 30)
        {
            const int state = g_CompanionQuestState[activeAnimalQuest];
            const WorldPoint target = state == 2 ? kCompanionMeeting[activeAnimalQuest] :
                (activeAnimalQuest == CompanionHawk ? kHawkNest : kCompanionMeeting[activeAnimalQuest]);
            float tx, ty;
            WorldToScreen(target.x, target.y, &tx, &ty);
            const wchar_t* direction = std::abs(tx) > std::abs(ty) ? (tx < 0 ? L"왼쪽" : L"오른쪽") : (ty > 0 ? L"위쪽" : L"아래쪽");
            std::wstring detail;
            if (state == 2) detail = std::wstring(L"돌아가 G 보고 · ") + direction;
            else if (activeAnimalQuest == CompanionHawk) detail = std::wstring(L"둥지 조사 · ") + direction;
            else detail = std::wstring(activeAnimalQuest == CompanionBoar ? L"범람원 마물 " : L"고원 채집지 ") +
                std::to_wstring(g_CompanionQuestProgress[activeAnimalQuest]) + L"/2";
            const float width = 205.0f;
            const float left = g_WindowWidth - width - 12.0f;
            const float top = panelHeight + 20.0f;
            g_Renderer->DrawHudPanel(left, top, width, 56.0f);
            g_Renderer->DrawHudWrappedText(std::wstring(CompanionName(static_cast<CompanionKind>(activeAnimalQuest))) + L"의 부탁", left + 9.0f, top + 3.0f, width - 18.0f, 1);
            g_Renderer->DrawHudWrappedText(detail, left + 9.0f, top + 26.0f, width - 18.0f, 1);
        }
        int activeJobRegion = g_VillageJobs[playerRegion].state == 1 ? playerRegion : -1;
        if (activeJobRegion < 0)
            for (int region = 0; region < kRegionCount; ++region)
                if (g_VillageJobs[region].state == 1) { activeJobRegion = region; break; }
        if (activeJobRegion >= 0 && !activeAnimalQuest && g_QuestStep != 29 && g_QuestStep != 30)
        {
            const VillageJob& job = g_VillageJobs[activeJobRegion];
            const int harvests = g_HarvestedCropCount - job.harvestStart;
            const int monsters = g_MonstersDefeatedTotal - job.monsterStart;
            const int gathers = g_GatheredTotal - job.gatherStart;
            const int first = job.type == 0 ? monsters : gathers;
            const int second = job.type == 2 ? harvests : monsters;
            const int firstNeeded = job.type == 0 ? 3 : 2;
            const int secondNeeded = job.type == 0 ? 0 : 2;
            std::wstringstream detail;
            detail << (job.type == 0 ? L"마물 " : L"채집 ") << (first < firstNeeded ? first : firstNeeded) << L"/" << firstNeeded;
            if (secondNeeded) detail << L" · " << (job.type == 2 ? L"수확 " : L"마물 ") << (second < 2 ? second : 2) << L"/2";
            if (first >= firstNeeded && second >= secondNeeded) detail << L" · G 보고";
            const float width = 205.0f;
            const float left = g_WindowWidth - width - 12.0f;
            const float top = panelHeight + 20.0f;
            g_Renderer->DrawHudPanel(left, top, width, 56.0f);
            g_Renderer->DrawHudWrappedText(std::wstring(L"마을 의뢰 · ") + kRegionNames[activeJobRegion], left + 9.0f, top + 3.0f, width - 18.0f, 1);
            g_Renderer->DrawHudWrappedText(detail.str(), left + 9.0f, top + 26.0f, width - 18.0f, 1);
        }
        if (g_QuestStep == 29 || g_QuestStep == 30)
        {
            const float storyWidth = MinFloat(380.0f, static_cast<float>(g_WindowWidth) - 24.0f);
            const float left = g_WindowWidth - storyWidth - 12.0f;
            const float top = 12.0f;
            g_Renderer->DrawHudPanel(left, top, storyWidth, 132.0f);
            if (g_QuestStep == 29)
            {
                g_Renderer->DrawHudWrappedText(L"생명수의 선택", left + 12.0f, top + 5.0f, storyWidth - 24.0f, 1);
                g_Renderer->DrawHudWrappedText(L"[1] 근원에 집중 · 한곳을 강하게 회복", left + 12.0f, top + 29.0f, storyWidth - 24.0f, 2);
                g_Renderer->DrawHudWrappedText(L"[2] 여러 지역에 나눔 · 마을과 정원 회복", left + 12.0f, top + 77.0f, storyWidth - 24.0f, 2);
            }
            else
            {
                g_Renderer->DrawHudWrappedText(g_EndingChoice == 1 ? L"결말 · 근원의 빛" : L"결말 · 이어진 뿌리",
                    left + 12.0f, top + 5.0f, storyWidth - 24.0f, 1);
                g_Renderer->DrawHudWrappedText(g_EndingChoice == 1 ?
                    L"강한 생명력이 근원을 밝힙니다. 토토와 주민들은 다시 땅을 가꿀 방법을 찾습니다." :
                    L"생명수가 마을마다 흐릅니다. 주민들과 토토가 돌본 정원에 새싹이 돌아옵니다.",
                    left + 12.0f, top + 31.0f, storyWidth - 24.0f, 3);
            }
        }
        DrawOffscreenObjective(panelWidth, panelHeight);
    }

    void Interact()
    {
        if (TryRecruitCompanion()) return;
        if (g_CompanionQuestState[CompanionHawk] == 1 && Distance(g_PlayerX, g_PlayerY, kHawkNest.x, kHawkNest.y) < 85.0f)
        {
            g_CompanionQuestState[CompanionHawk] = 2;
            AddExperience(55);
            g_ItemNotice = L"솔의 둥지 조사 완료 · 솔에게 돌아가 G로 알려주세요 · 경험치 +55";
            g_ItemNoticeTimer = 6.0f;
            return;
        }
        for (int region = 0; region < kRegionCount; ++region)
        {
            if (!IsRegionUnlocked(region)) continue;
            for (int index = 0; index < 2; ++index)
            {
                const WorldPoint point = ExplorationPosition(region, index);
                if (g_ExplorationDiscovered[region][index] || Distance(g_PlayerX, g_PlayerY, point.x, point.y) >= 65.0f) continue;
                g_ExplorationDiscovered[region][index] = true;
                const int reward = 60 + region * 15;
                AddExperience(reward);
                ++g_HealingHerbCount;
                g_ItemNotice = std::wstring(L"여행자의 흔적 발견 · 경험치 +") + std::to_wstring(reward) + L" · 회복 약초 +1";
                g_ItemNoticeTimer = 5.0f;
                return;
            }
        }
        if (TryInteractWithResident()) return;
        if (TryInteractWithVillageActivity()) return;
        if (TryInteractWithTown()) return;
        if (TryTalkWithVillager()) return;
        if (g_QuestStep == 0 && Distance(g_PlayerX, g_PlayerY, kCompass.x, kCompass.y) < kInteractionRange)
        {
            g_CompassAwake = true; g_QuestStep = 1;
            g_ItemNotice = L"뿌리나침반이 깨어났습니다 · 토토의 흔적을 따라가세요";
            g_ItemNoticeTimer = 4.0f;
        }
        else if (g_QuestStep == 1 && Distance(g_PlayerX, g_PlayerY, kMole.x, kMole.y) < kInteractionRange)
        {
            g_MoleRescued = true; g_TotoFollowing = true;
            g_CompanionRecruited[CompanionMole] = true;
            g_TotoWorldX = kMole.x; g_TotoWorldY = kMole.y; g_QuestStep = 2;
            g_ItemNotice = L"토토가 동행합니다 · 밭에서 [F]로 씨앗을 심으세요";
            g_ItemNoticeTimer = 4.0f;
        }
        else if (g_QuestStep == 4 && Distance(g_PlayerX, g_PlayerY, kSluice.x, kSluice.y) < kInteractionRange + 30.0f)
        {
            if (g_PlayerLevel < 3)
            {
                g_ItemNotice = L"수문 장치가 반응하지 않습니다 · 레벨 3 필요";
                g_ItemNoticeTimer = 3.5f;
                return;
            }
            g_WaterFlowing = true;
            g_SoilHealth = MinFloat(100.0f, g_SoilHealth + 15.0f);
            g_QuestStep = 5;
            g_MistwoodHarvestTarget = g_HarvestedCropCount + 1;
            g_ItemNotice = L"수로가 흐릅니다 · 안개숲 원정용 작물을 수확하세요";
            g_ItemNoticeTimer = 5.0f;
        }
        else if (g_QuestStep == 7 && Distance(g_PlayerX, g_PlayerY, kMistwoodGate.x, kMistwoodGate.y) < kInteractionRange + 25.0f)
        {
            g_MistwoodEntered = true;
            g_QuestStep = 8;
            // Crossing the restored gate transitions directly into the Mistwood area.
            g_PlayerX = kMistwoodStart.x;
            g_PlayerY = kMistwoodStart.y;
            g_FacingX = 1.0f;
            g_FacingY = 0.0f;
            g_PlayerDirection = 2;
            if (!g_TotoFollowing)
            {
                const WorldPoint totoArrival = PointAtMapScreen(kRegionTravelDistance - 70.0f, 45.0f);
                g_TotoWorldX = totoArrival.x;
                g_TotoWorldY = totoArrival.y;
            }
            PublishRegionNews(1, L"안개숲 관문이 열렸습니다. 안개샘과 약초밭을 찾는 길이 안전해졌습니다.");
            g_ItemNotice = L"안개숲에 도착했습니다 · 안개샘을 조사하세요";
            g_ItemNoticeTimer = 5.0f;
            for (int i = 6; i <= 9; ++i)
            {
                g_SmallMonsters[i].active = true;
                g_SmallMonsters[i].health = 2;
            }
        }
        else if (g_QuestStep == 8 && Distance(g_PlayerX, g_PlayerY, kMistSpring.x, kMistSpring.y) < kInteractionRange)
        {
            g_MistSeedsUnlocked = true;
            g_SoilHealth = MinFloat(100.0f, g_SoilHealth + 20.0f);
            g_SelectedSeed = 1;
            g_QuestStep = 9;
            AddExperience(45);
            g_ItemNotice = L"샘물이 토양을 적셨습니다 · 이끼약초와 뿌리콩 씨앗 해금";
            g_ItemNoticeTimer = 5.0f;
        }
        else if (g_QuestStep == 10 && g_PlayerLevel >= 10 &&
            Distance(g_PlayerX, g_PlayerY, kMistwoodValve.x, kMistwoodValve.y) < kInteractionRange + 35.0f)
        {
            g_FloodplainEntered = true;
            g_FloodSeedsUnlocked = true;
            g_SoilHealth = MinFloat(100.0f, g_SoilHealth + 15.0f);
            g_SelectedSeed = 3;
            g_QuestStep = 11;
            // Opening the passage transfers the player into the floodplain immediately.
            g_PlayerX = kFloodplainStart.x;
            g_PlayerY = kFloodplainStart.y;
            g_FacingX = 1.0f;
            g_FacingY = 0.0f;
            g_PlayerDirection = 2;
            if (!g_TotoFollowing)
            {
                const WorldPoint totoArrival = PointAtMapScreen(kRegionTravelDistance * 2.0f - 70.0f, 45.0f);
                g_TotoWorldX = totoArrival.x;
                g_TotoWorldY = totoArrival.y;
            }
            PublishRegionNews(2, L"범람원 물길 관문이 열렸습니다. 둑지기가 새 정착민을 기다립니다.");
            AddExperience(60);
            g_ItemNotice = L"물길 관문 개방 · 범람원과 갈대벼/물잠자리풀 씨앗 해금";
            g_ItemNoticeTimer = 6.0f;
            for (int i = 10; i <= 13; ++i)
            {
                g_SmallMonsters[i].active = true;
                g_SmallMonsters[i].health = 2;
            }
        }
        else if (g_QuestStep == 11 && g_FloodplainEntered &&
            Distance(g_PlayerX, g_PlayerY, kFloodplainValve.x, kFloodplainValve.y) < kInteractionRange + 30.0f)
        {
            g_FloodplainWaterBalanced = true;
            g_SoilHealth = MinFloat(100.0f, g_SoilHealth + 20.0f);
            g_QuestStep = 12;
            AddExperience(50);
            g_ItemNotice = L"범람원의 수위가 안정됐습니다 · 배수로와 논밭에 물이 흐릅니다";
            g_ItemNoticeTimer = 5.0f;
        }
        else if (g_QuestStep == 14 && IsRegionUnlocked(3) &&
            Distance(g_PlayerX, g_PlayerY, kHighlandChannel.x, kHighlandChannel.y) < kInteractionRange + 30.0f)
        {
            g_HighlandSeedsUnlocked = true;
            g_SelectedSeed = 5;
            g_QuestStep = 15;
            g_SoilHealth = MinFloat(100.0f, g_SoilHealth + 10.0f);
            AddExperience(80);
            g_ItemNotice = L"고원 관개 시설 복구 · 돌감자와 바람보리 씨앗 해금";
            g_ItemNoticeTimer = 5.0f;
            PublishRegionNews(3, L"고원 관개 시설이 돌아가고 계단밭에 물이 흐릅니다.");
        }
        else if (g_QuestStep == 17 && IsRegionUnlocked(4) &&
            Distance(g_PlayerX, g_PlayerY, kCityRecords.x, kCityRecords.y) < kInteractionRange)
        {
            g_CitySeedsUnlocked = true;
            g_SelectedSeed = 7;
            g_QuestStep = 18;
            AddExperience(80);
            g_ItemNotice = L"왕국 기록 발견 · 물길이 한곳으로 모이면서 뿌리가 약해졌다 · 씨앗 해금";
            g_ItemNoticeTimer = 7.0f;
        }
        else if (g_QuestStep == 20 && g_CityBossDefeated &&
            Distance(g_PlayerX, g_PlayerY, kCityCore.x, kCityCore.y) < kInteractionRange)
        {
            g_QuestStep = 21;
            g_RegionRestored[4] = true;
            g_SoilHealth = MinFloat(100.0f, g_SoilHealth + 15.0f);
            AddExperience(150);
            PublishRegionNews(4, L"관개도시의 장치가 다시 가동되어 주변 마을로 물을 나눕니다.");
            g_ItemNotice = L"관개도시 물길 복구 · 뿌리 단절의 기록을 확보했습니다";
            g_ItemNoticeTimer = 6.0f;
        }
        else if (g_QuestStep == 22 && Distance(g_PlayerX, g_PlayerY, kScarRoot.x, kScarRoot.y) < kInteractionRange)
        {
            g_ScarSeedsUnlocked = true;
            g_SelectedSeed = 9;
            g_QuestStep = 23;
            AddExperience(100);
            g_ItemNotice = L"끊긴 뿌리에서 왕국 장치의 오염 발견 · 정화무와 잿빛덩굴 씨앗 확보";
            g_ItemNoticeTimer = 7.0f;
        }
        else if (g_QuestStep == 26 && Distance(g_PlayerX, g_PlayerY, kSourceCore.x, kSourceCore.y) < kInteractionRange)
        {
            g_SourceSeedUnlocked = true;
            g_SelectedSeed = 11;
            g_QuestStep = 27;
            g_ItemNotice = L"근원의 기록: 생명력을 한곳에 모으거나 여러 땅에 나눌 수 있다 · 근원 씨앗 확보";
            g_ItemNoticeTimer = 8.0f;
        }
        else if (g_QuestStep == 28 && Distance(g_PlayerX, g_PlayerY, kSourceCore.x, kSourceCore.y) < kInteractionRange)
        {
            g_QuestStep = 29;
            g_ItemNotice = L"[1] 근원에 생명력 집중 · [2] 여러 지역에 나누기";
            g_ItemNoticeTimer = 12.0f;
        }
        else if (g_QuestStep == 29 && Distance(g_PlayerX, g_PlayerY, kSourceCore.x, kSourceCore.y) < kInteractionRange)
        {
            g_ItemNotice = L"[1] 근원에 생명력 집중 · [2] 여러 지역에 나누기";
            g_ItemNoticeTimer = 8.0f;
        }
        else
        {
            g_ItemNotice = L"조사할 대상이 가까이에 없습니다 · HUD의 목표 방향을 따라가세요";
            g_ItemNoticeTimer = 2.5f;
        }
    }

    void PlantSeed()
    {
        if (!IsInsideFarm(g_PlayerX, g_PlayerY))
        {
            g_ItemNotice = L"밭 위에서 [F]를 눌러 심거나 수확하세요";
            g_ItemNoticeTimer = 2.5f;
            return;
        }
        const WorldPoint candidates[] = { kFarm, kMistwoodFarm, kFloodplainFarm, kHighlandFarm, kCityFarm, kScarFarm, kSourceFarm };
        const int regionCount = IsRegionUnlocked(6) ? 7 : (IsRegionUnlocked(5) ? 6 : (IsRegionUnlocked(4) ? 5 : (IsRegionUnlocked(3) ? 4 : (g_FloodplainEntered ? 3 : (g_MistwoodEntered ? 2 : 1)))));
        int farmRegion = 0;
        for (int i = 0; i < regionCount; ++i)
        {
            const float dx = g_PlayerX - candidates[i].x, dy = g_PlayerY - candidates[i].y;
            if (std::abs((dx - dy) * kInvSqrtTwo) <= kFarmHalfWidth &&
                std::abs((dx + dy) * kInvSqrtTwo) <= kFarmHalfHeight) { farmRegion = i; break; }
        }
        const bool floodplainFarm = farmRegion == 2;
        const WorldPoint farmCenter = candidates[farmRegion];
        float farmX = (g_PlayerX - farmCenter.x - (g_PlayerY - farmCenter.y)) * kInvSqrtTwo;
        float farmY = (g_PlayerX - farmCenter.x + (g_PlayerY - farmCenter.y)) * kInvSqrtTwo;
        const int column = static_cast<int>(std::round(farmX / 82.0f)) + 1;
        const int row = static_cast<int>(std::round(farmY / 52.0f)) + 1;
        if (row >= 0 && row < 3 && column >= 0 && column < 3)
        {
            bool& planted = farmRegion >= 5 ? g_LatePlanted[farmRegion - 5][row][column] : farmRegion == 4 ? g_CityPlanted[row][column] : farmRegion == 3 ? g_HighlandPlanted[row][column] : farmRegion == 2 ? g_FloodPlantedPlots[row][column] :
                (farmRegion == 1 ? g_MistPlantedPlots[row][column] : g_PlantedPlots[row][column]);
            bool& tilled = farmRegion >= 5 ? g_LateTilled[farmRegion - 5][row][column] : farmRegion == 4 ? g_CityTilled[row][column] : farmRegion == 3 ? g_HighlandTilled[row][column] : farmRegion == 2 ? g_FloodTilledPlots[row][column] :
                (farmRegion == 1 ? g_MistTilledPlots[row][column] : g_TilledPlots[row][column]);
            float& growth = farmRegion >= 5 ? g_LateGrowth[farmRegion - 5][row][column] : farmRegion == 4 ? g_CityGrowth[row][column] : farmRegion == 3 ? g_HighlandGrowth[row][column] : farmRegion == 2 ? g_FloodPlotGrowth[row][column] :
                (farmRegion == 1 ? g_MistPlotGrowth[row][column] : g_PlotGrowth[row][column]);
            int& cropType = farmRegion >= 5 ? g_LateCrop[farmRegion - 5][row][column] : farmRegion == 4 ? g_CityCrop[row][column] : farmRegion == 3 ? g_HighlandCrop[row][column] : farmRegion == 2 ? g_FloodPlotCropType[row][column] :
                (farmRegion == 1 ? g_MistPlotCropType[row][column] : g_PlotCropType[row][column]);
            if (!planted && farmRegion == 1 && (g_SelectedSeed < 1 || g_SelectedSeed > 2))
            {
                g_ItemNotice = L"안개숲 밭에는 이끼약초 또는 뿌리콩을 심어 주세요 · C 씨앗 선택";
                g_ItemNoticeTimer = 3.0f;
                return;
            }
            if (!planted && floodplainFarm && (g_SelectedSeed < 3 || g_SelectedSeed > 4))
            {
                g_ItemNotice = L"범람원 논에는 갈대벼 또는 물잠자리풀을 심어 주세요 · C 씨앗 선택";
                g_ItemNoticeTimer = 3.0f;
                return;
            }
            if (!planted && farmRegion == 3 && (!g_HighlandSeedsUnlocked || g_SelectedSeed < 5 || g_SelectedSeed > 6))
            {
                g_ItemNotice = g_HighlandSeedsUnlocked ? L"산악 밭에는 돌감자 또는 바람보리를 심으세요 · C 씨앗 선택" : L"고원의 관개 시설을 먼저 조사하세요";
                g_ItemNoticeTimer = 3.0f;
                return;
            }
            if (!planted && farmRegion == 4 && (!g_CitySeedsUnlocked || g_SelectedSeed < 7 || g_SelectedSeed > 8))
            {
                g_ItemNotice = g_CitySeedsUnlocked ? L"유적밭에는 호박뿌리 또는 기억씨앗을 심으세요 · C 씨앗 선택" : L"관개도시 기록을 먼저 조사하세요";
                g_ItemNoticeTimer = 3.0f;
                return;
            }
            if (!planted && farmRegion == 5 && (!g_ScarSeedsUnlocked || g_SelectedSeed < 9 || g_SelectedSeed > 10))
            {
                g_ItemNotice = g_ScarSeedsUnlocked ? L"상흔지에는 정화무와 잿빛덩굴을 심으세요 · C 씨앗 선택" : L"오염된 뿌리를 먼저 조사하세요";
                g_ItemNoticeTimer = 3.0f;
                return;
            }
            if (!planted && farmRegion == 6 && (!g_SourceSeedUnlocked || g_SelectedSeed != 11))
            {
                g_ItemNotice = g_SourceSeedUnlocked ? L"근원 씨앗을 선택하세요 · C 씨앗 선택" : L"생명수 근원을 먼저 조사하세요";
                g_ItemNoticeTimer = 3.0f;
                return;
            }
            if (!planted)
            {
                if (g_SelectedSeed >= UnlockedSeedCount()) g_SelectedSeed = 0;
                tilled = true;
                planted = true;
                growth = 0.0f;
                cropType = g_SelectedSeed;
                g_SeedPlanted = true;
                AddExperience(g_SelectedSeed == 0 ? 5 : 8);
                if (g_QuestStep == 2) g_QuestStep = 3;
                g_ItemNotice = std::wstring(SeedName(g_SelectedSeed)) + L" 씨앗을 심었습니다";
                g_ItemNoticeTimer = 2.5f;
            }
            else
            {
                const int harvestedSeed = cropType < 0 ? 0 : cropType;
                const float growTime = CropGrowTime(harvestedSeed);
                if (growth < growTime)
                {
                    g_ItemNotice = L"작물이 자라는 중입니다";
                    g_ItemNoticeTimer = 1.5f;
                    return;
                }
                planted = false;
                growth = 0.0f;
                cropType = -1;
                if (farmRegion == 2 && harvestedSeed == 3) g_FloodCropsHarvested[0] = true;
                if (farmRegion == 2 && harvestedSeed == 4) g_FloodCropsHarvested[1] = true;
                if (farmRegion == 3 && harvestedSeed >= 5 && harvestedSeed <= 6) g_HighlandHarvested[harvestedSeed - 5] = true;
                if (farmRegion == 4 && harvestedSeed >= 7 && harvestedSeed <= 8) g_CityHarvested[harvestedSeed - 7] = true;
                if (farmRegion == 5 && harvestedSeed >= 9 && harvestedSeed <= 10) g_ScarHarvested[harvestedSeed - 9] = true;
                if (farmRegion == 6 && harvestedSeed == 11) g_SourceSeedHarvested = true;
                const bool firstHarvest = farmRegion == 1 && (harvestedSeed == 1 || harvestedSeed == 2) && !g_MistCropsHarvested[harvestedSeed - 1];
                if (farmRegion == 1 && (harvestedSeed == 1 || harvestedSeed == 2)) g_MistCropsHarvested[harvestedSeed - 1] = true;
                if (farmRegion == 2 && harvestedSeed == 3 && g_FloodCropHarvestCount[0] < 2) ++g_FloodCropHarvestCount[0];
                if (farmRegion == 2 && harvestedSeed == 4 && g_FloodCropHarvestCount[1] < 2) ++g_FloodCropHarvestCount[1];
                AddExperience(firstHarvest ? 35 : (g_SoilHealth >= 70.0f ? 12 : 10));
                const int qualityBonus = g_SoilHealth >= 70.0f ? 2 : (g_WaterFlowing ? 1 : 0);
                if (harvestedSeed == 1) g_HealingHerbCount += 1 + qualityBonus;
                else if (harvestedSeed == 2) g_WeaponShardCount += qualityBonus;
                else if (harvestedSeed == 4) g_HealingHerbCount += 1 + qualityBonus;
                else if (harvestedSeed == 3) g_HealingHerbCount += qualityBonus;
                ++g_HarvestedCropCount;
                ++g_HarvestMaterials;
                g_ItemNotice = std::wstring(SeedName(harvestedSeed)) + L" 수확 · 수확물 +1 · [R] 회복 약초 제작";
                g_ItemNoticeTimer = 2.5f;
                if (g_QuestStep == 5 && g_HarvestedCropCount >= g_MistwoodHarvestTarget)
                {
                    g_QuestStep = 6;
                    g_SmallMonsters[4].active = true;
                    g_SmallMonsters[5].active = true;
                    g_SmallMonsters[4].health = 2;
                    g_SmallMonsters[5].health = 2;
                    g_SmallMonsters[4].playerAggro = false;
                    g_SmallMonsters[5].playerAggro = false;
                    g_ItemNotice = L"원정 식량을 챙겼습니다 · 안개숲 길목을 지키는 마물을 처치하세요";
                    g_ItemNoticeTimer = 4.0f;
                }
                if (g_QuestStep == 9 && g_MistCropsHarvested[0] && g_MistCropsHarvested[1])
                {
                    g_QuestStep = 10;
                    g_SoilHealth = MinFloat(100.0f, g_SoilHealth + 25.0f);
                    AddExperience(70);
                    g_ItemNotice = L"안개숲 뿌리맥 복구 완료 · 범람원 관문과 다음 씨앗의 조건이 열렸습니다";
                    g_ItemNoticeTimer = 5.0f;
                }
                if (g_QuestStep == 12 && g_FloodCropsHarvested[0] && g_FloodCropsHarvested[1])
                {
                    g_QuestStep = 13;
                    g_SoilHealth = MinFloat(100.0f, g_SoilHealth + 15.0f);
                    AddExperience(60);
                    g_ItemNotice = L"범람원 첫 수확 완료 · 수위 조절과 두 품종 재배를 마쳤습니다";
                    g_ItemNoticeTimer = 5.0f;
                }
                if (g_QuestStep == 15 && g_HighlandHarvested[0] && g_HighlandHarvested[1])
                {
                    g_QuestStep = 16;
                    g_RegionRestored[3] = true;
                    g_SoilHealth = MinFloat(100.0f, g_SoilHealth + 15.0f);
                    AddExperience(100);
                    PublishRegionNews(3, L"산악 고원의 관개 시설과 계단밭이 되살아났습니다.");
                    g_ItemNotice = L"산악 고원 복구 · 두 작물 수확과 물길 복구 완료";
                    g_ItemNoticeTimer = 5.0f;
                }
                if (g_QuestStep == 18 && g_CityHarvested[0] && g_CityHarvested[1])
                {
                    g_QuestStep = 19;
                    g_MonsterHealth = 12;
                    g_MonsterAttackState = MonsterWaiting;
                    g_MonsterAttackTimer = 1.0f;
                    g_BossPlayerAggro = false;
                    g_BossRetaliating = false;
                    g_ItemNotice = L"두 작물의 생명력이 장치를 깨웠습니다 · 물길의 파수자를 막으세요";
                    g_ItemNoticeTimer = 6.0f;
                }
                if (g_QuestStep == 23 && g_ScarHarvested[0] && g_ScarHarvested[1])
                {
                    g_QuestStep = 24;
                    g_MonsterHealth = 16;
                    g_MonsterAttackState = MonsterWaiting;
                    g_MonsterAttackTimer = 1.0f;
                    g_BossPlayerAggro = false;
                    g_BossRetaliating = false;
                    g_ItemNotice = L"정화 작물의 기운에 뿌리 오염체가 깨어났습니다";
                    g_ItemNoticeTimer = 6.0f;
                }
                if (g_QuestStep == 27 && g_SourceSeedHarvested)
                {
                    g_QuestStep = 28;
                    g_ItemNotice = L"근원 씨앗 수확 완료 · 생명수 장치로 돌아가세요";
                    g_ItemNoticeTimer = 5.0f;
                }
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

    void DamageMonster(float x, float y, int bonusDamage = 0)
    {
        if (!IsEnemyAlive(kBossTarget)) return;
        const bool cityBoss = g_QuestStep == 19;
        const bool scarBoss = g_QuestStep == 24;
        const int damage = 1 + (g_WeaponShardCount > 0 ? 1 : 0) + bonusDamage;
        g_MonsterHealth -= damage;
        AddExperience(6);
        g_MonsterHitTimer = 0.22f;
        g_MonsterImpactTimer = 0.22f;
        g_MonsterImpactPoint.x = x;
        g_MonsterImpactPoint.y = y;
        if (g_MonsterHealth <= 0)
        {
            ++g_MonstersDefeatedTotal;
            AddExperience(30);
            SpawnDrop(1, x + 92.0f, y + 30.0f);
            SpawnDrop(2, x - 92.0f, y - 30.0f);
            g_MonsterAttackState = MonsterDefeated;
            if (scarBoss)
            {
                g_ScarBossDefeated = true;
                g_RegionRestored[5] = true;
                g_QuestStep = 25;
                g_SoilHealth = MinFloat(100.0f, g_SoilHealth + 15.0f);
                PublishRegionNews(5, L"뿌리 오염체가 사라지고 상흔지에 정화된 물이 흐르기 시작했습니다.");
                g_ItemNotice = L"상흔지 정화 완료 · 생명수 근원으로 가는 길을 찾으세요";
                g_ItemNoticeTimer = 6.0f;
            }
            else if (cityBoss)
            {
                g_CityBossDefeated = true;
                g_QuestStep = 20;
                g_ItemNotice = L"물길의 파수자를 멈췄습니다 · 핵심 장치를 조사하세요";
                g_ItemNoticeTimer = 5.0f;
            }
            else
            {
                g_MonsterDefeated = true;
                g_QuestStep = 4;
            }
        }
    }

    void DamageSmallMonster(int targetId, float x, float y, int bonusDamage = 0)
    {
        if (targetId < 0 || targetId >= kSmallMonsterCount || !g_SmallMonsters[targetId].active) return;
        const int damage = 1 + (g_WeaponShardCount > 0 ? 1 : 0) + bonusDamage;
        SmallMonster& monster = g_SmallMonsters[targetId];
        monster.health -= damage;
        g_MonsterHitTimer = 0.18f;
        g_MonsterImpactTimer = 0.18f;
        g_MonsterImpactPoint.x = x;
        g_MonsterImpactPoint.y = y;
        if (monster.health <= 0)
        {
            monster.active = false;
            ++g_MonstersDefeatedTotal;
            g_OrganicMaterials += g_MoleRescued && g_TotoFollowing && g_ActiveCompanion == CompanionBoar ? 2 : 1;
            g_SmallMonsterRetaliating[targetId] = false;
            const int experience = 35 + monster.variant * 8;
            AddExperience(experience);
            if (monster.variant == 0 && g_DesertResidentQuest == 1 && g_DesertCoreCount < 3)
            {
                ++g_DesertCoreCount;
                if (g_DesertCoreCount >= 3)
                    g_ItemNotice = L"잿껍질 핵 3개를 모았습니다 · 아라에게 돌아가 [G]로 전달하세요";
                else
                    g_ItemNotice = L"잿껍질 핵 획득 · 조사원 의뢰 " + std::to_wstring(g_DesertCoreCount) + L" / 3";
                g_ItemNoticeTimer = 3.0f;
            }
            const float dropRoll = std::sin(g_SceneTime * 17.3f + targetId * 8.1f) * 0.5f + 0.5f;
            if (dropRoll < 0.48f) SpawnDrop(2, x + 30.0f, y);
            else if (dropRoll > 0.78f) SpawnDrop(0, x - 30.0f, y);
            if (!(monster.variant == 0 && g_DesertResidentQuest == 1 && g_DesertCoreCount <= 3))
            {
                g_ItemNotice = g_MoleRescued && g_TotoFollowing && g_ActiveCompanion == CompanionBoar ?
                    L"마물 처치 · 멧돼지가 재료를 찾았습니다 · 유기물 +2" : std::wstring(L"마물 처치 · 경험치 +") + std::to_wstring(experience) + L" · 유기물 +1";
                g_ItemNoticeTimer = 2.4f;
            }
            if (RegionAtWorld(x, y) == 2) AdvanceCompanionQuest(CompanionBoar);
            if (g_QuestStep == 6 && !g_SmallMonsters[4].active && !g_SmallMonsters[5].active)
            {
                g_QuestStep = 7;
                g_ItemNotice = L"길목이 안전해졌습니다 · 안개숲 관문으로 가세요";
                g_ItemNoticeTimer = 4.0f;
            }
        }
    }

    void DamagePlayer(float knockX, float knockY)
    {
        if (g_PlayerInvulnerableTimer > 0.0f) return;
        --g_PlayerHealth;
        g_PlayerHitFlash = 0.42f;
        g_PlayerInvulnerableTimer = 0.88f;
        g_PlayerX += knockX * 82.0f;
        g_PlayerY += knockY * 82.0f;
        if (g_PlayerHealth <= 0.0f)
        {
            g_PlayerHealth = 5.0f;
            g_PlayerX = kStartingCamp.x;
            g_PlayerY = kStartingCamp.y;
            g_RespawnMessageTimer = 2.5f;
            g_PlayerInvulnerableTimer = 2.0f;
        }
    }

    void StartTotoAttack(int targetId)
    {
        if (!IsEnemyAlive(targetId)) return;
        GetTotoWorldPosition(&g_TotoAttackStart.x, &g_TotoAttackStart.y);
        GetEnemyWorldPosition(targetId, &g_TotoAttackTarget.x, &g_TotoAttackTarget.y);
        g_TotoAttackTargetId = targetId;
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
        if (IsEnemyAlive(kBossTarget) && IsInFrontArc(monsterX, monsterY, 172.0f, 92.0f,
            g_PlayerAttackFacingX, g_PlayerAttackFacingY))
        {
            g_BossPlayerAggro = true;
            DamageMonster(monsterX, monsterY);
        }
        for (int i = 0; i < kSmallMonsterCount; ++i)
        {
            if (!g_SmallMonsters[i].active) continue;
            monsterX = g_SmallMonsters[i].position.x;
            monsterY = g_SmallMonsters[i].position.y;
            if (IsInFrontArc(monsterX, monsterY, 172.0f, 92.0f,
                g_PlayerAttackFacingX, g_PlayerAttackFacingY))
            {
                g_SmallMonsters[i].playerAggro = true;
                DamageSmallMonster(i, monsterX, monsterY);
            }
        }
    }

    void UpdateSmallMonsterCombat(float dt)
    {
        for (int i = 0; i < kSmallMonsterCount; ++i)
        {
            SmallMonster& monster = g_SmallMonsters[i];
            g_SmallMonsterMoving[i] = false;
            if (!monster.active) continue;
            if (g_SmallMonsterAttackCooldown[i] > 0.0f) g_SmallMonsterAttackCooldown[i] -= dt;
            const float dx = g_PlayerX - monster.position.x;
            const float dy = g_PlayerY - monster.position.y;
            const float distance = std::sqrt(dx * dx + dy * dy);
            if (i >= kAmbientMonsterFirst && distance > 680.0f)
            {
                monster.active = false;
                g_SmallMonsterWindup[i] = 0.0f;
                g_SmallMonsterRetaliating[i] = false;
                continue;
            }
            const float detectionRange = monster.variant == 2 ? 285.0f : (monster.variant == 1 ? 245.0f : 265.0f);
            const float loseInterestRange = monster.variant == 2 ? 500.0f : 460.0f;
            if (distance > loseInterestRange)
            {
                monster.playerAggro = false;
                g_SmallMonsterRetaliating[i] = false;
                g_SmallMonsterWindup[i] = 0.0f;
                g_SmallMonsterMoveBlend[i] = MaxFloat(0.0f, g_SmallMonsterMoveBlend[i] - dt * 5.0f);
                continue;
            }
            if (distance > detectionRange && !monster.playerAggro)
            {
                g_SmallMonsterWindup[i] = 0.0f;
                continue;
            }
            if (!monster.playerAggro) g_SmallMonsterRetaliating[i] = true;
            monster.playerAggro = true;
            const float screenDirection = (dx - dy) * kInvSqrtTwo;
            if (std::abs(screenDirection) > 0.001f)
                g_SmallMonsterFacing[i] = screenDirection < 0.0f ? -1.0f : 1.0f;
            if (distance > 92.0f && distance > 0.001f)
            {
                const float speed = monster.variant == 2 ? 118.0f : (monster.variant == 1 ? 96.0f : 108.0f);
                const float desiredMove = ClampUnit((distance - 72.0f) / 112.0f);
                g_SmallMonsterMoveBlend[i] += (desiredMove - g_SmallMonsterMoveBlend[i]) * MinFloat(1.0f, dt * 5.5f);
                const float moveSpeed = speed * g_SmallMonsterMoveBlend[i];
                monster.position.x += dx / distance * moveSpeed * dt;
                monster.position.y += dy / distance * moveSpeed * dt;
                g_SmallMonsterMoving[i] = g_SmallMonsterMoveBlend[i] > 0.12f;
                if (g_SmallMonsterMoving[i]) g_SmallMonsterMovePhase[i] += dt * (7.0f + g_SmallMonsterMoveBlend[i] * 5.0f);
                g_SmallMonsterWindup[i] = 0.0f;
                continue;
            }
            g_SmallMonsterMoveBlend[i] = MaxFloat(0.0f, g_SmallMonsterMoveBlend[i] - dt * 6.0f);
            if (g_SmallMonsterAttackCooldown[i] <= 0.0f && g_SmallMonsterWindup[i] <= 0.0f)
            {
                g_SmallMonsterWindup[i] = 0.46f;
                g_SmallMonsterAttackApplied[i] = false;
            }
            if (g_SmallMonsterWindup[i] > 0.0f)
            {
                g_SmallMonsterWindup[i] -= dt;
                if (g_SmallMonsterWindup[i] <= 0.0f && !g_SmallMonsterAttackApplied[i])
                {
                    g_SmallMonsterAttackApplied[i] = true;
                    const float hitDistance = Distance(g_PlayerX, g_PlayerY, monster.position.x, monster.position.y);
                    if (hitDistance < 128.0f)
                    {
                        const float pushX = hitDistance > 0.001f ? (g_PlayerX - monster.position.x) / hitDistance : 0.0f;
                        const float pushY = hitDistance > 0.001f ? (g_PlayerY - monster.position.y) / hitDistance : 1.0f;
                        g_MonsterChargeDirectionX = -pushX;
                        g_MonsterChargeDirectionY = -pushY;
                        DamagePlayer(pushX, pushY);
                    }
                    g_SmallMonsterAttackCooldown[i] = monster.variant == 2 ? 1.55f : 1.8f;
                }
            }
        }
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
        UpdateSmallMonsterCombat(dt);

        if (g_TotoAttackTimer > 0.0f)
        {
            g_TotoAttackTimer -= dt;
            if (!g_TotoAttackHitApplied && g_TotoAttackTimer <= 0.18f)
            {
                g_TotoAttackHitApplied = true;
                g_TotoImpactPoint = g_TotoAttackTarget;
                g_TotoImpactTimer = 0.22f;
                if (IsEnemyAlive(g_TotoAttackTargetId))
                {
                    if (g_TotoAttackTargetId == kBossTarget)
                    {
                        g_BossPlayerAggro = true;
                        DamageMonster(g_TotoAttackTarget.x, g_TotoAttackTarget.y, g_ActiveCompanion == CompanionBoar ? 1 : 0);
                    }
                    else DamageSmallMonster(g_TotoAttackTargetId, g_TotoAttackTarget.x, g_TotoAttackTarget.y,
                        g_ActiveCompanion == CompanionBoar ? 1 : 0);
                }
            }
            if (g_TotoAttackTimer < 0.0f) { g_TotoAttackTimer = 0.0f; g_TotoAttackTargetId = kNoEnemyTarget; }
        }

        if (g_MoleRescued && g_TotoAttackTimer <= 0.0f)
        {
            if (g_TotoAttackCooldown > 0.0f) g_TotoAttackCooldown -= dt;
            const int targetId = FindCompanionTarget();
            const bool urgentDefense = targetId == kBossTarget ? g_BossRetaliating :
                (targetId >= 0 && targetId < kSmallMonsterCount && g_SmallMonsterRetaliating[targetId]);
            if (urgentDefense && g_TotoAttackCooldown > 0.28f) g_TotoAttackCooldown = 0.28f;
            if (g_TotoAttackCooldown <= 0.0f && targetId != kNoEnemyTarget)
                StartTotoAttack(targetId);
        }

        if (!IsEnemyAlive(kBossTarget)) return;
        const WorldPoint bossOrigin = g_QuestStep == 24 ? kScarBoss : (g_QuestStep == 19 ? kCityBoss : kMonster);

        switch (g_MonsterAttackState)
        {
        case MonsterWaiting:
            g_MonsterAttackTimer -= dt;
            if (g_MonsterAttackTimer <= 0.0f && Distance(g_PlayerX, g_PlayerY, bossOrigin.x, bossOrigin.y) < 340.0f)
            {
                const float dx = g_PlayerX - bossOrigin.x;
                const float dy = g_PlayerY - bossOrigin.y;
                const float distance = std::sqrt(dx * dx + dy * dy);
                if (distance > 0.001f)
                {
                    g_MonsterChargeDirectionX = dx / distance;
                    g_MonsterChargeDirectionY = dy / distance;
                }
                g_MonsterChargeTarget.x = g_PlayerX;
                g_MonsterChargeTarget.y = g_PlayerY;
                g_BossRetaliating = true;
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
                DamagePlayer(-g_MonsterChargeDirectionX, -g_MonsterChargeDirectionY);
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

    void Update()
    {
        const int now = static_cast<int>(glfwGetTime() * 1000.0);
        float dt = static_cast<float>(now - g_LastUpdateTime) / 1000.0f;
        g_LastUpdateTime = now;
        if (dt > 0.05f) dt = 0.05f;
        g_SceneTime += dt;
        for (int region = 0; region < kRegionCount; ++region)
        {
            g_VillageRestCooldown[region] = MaxFloat(0.0f, g_VillageRestCooldown[region] - dt);
            VillageJob& job = g_VillageJobs[region];
            if (job.state == 2)
            {
                job.cooldown -= dt;
                if (job.cooldown <= 0.0f) job.state = 0;
            }
            for (int index = 0; index < 3; ++index)
                g_GatherCooldown[region][index] = MaxFloat(0.0f, g_GatherCooldown[region][index] - dt);
        }
        const float totoYawDelta = FacingYaw(g_PlayerDirection) - g_TotoFacingYaw;
        float wrappedTotoYawDelta = totoYawDelta;
        while (wrappedTotoYawDelta > 3.14159265f) wrappedTotoYawDelta -= 6.2831853f;
        while (wrappedTotoYawDelta < -3.14159265f) wrappedTotoYawDelta += 6.2831853f;
        g_TotoFacingYaw += ClampFloat(wrappedTotoYawDelta, -6.0f * dt, 6.0f * dt);
        UpdateTownMigration(dt);
        g_MonitorWriteTimer -= dt;
        if (g_MonitorWriteTimer <= 0.0f)
        {
            WriteMonitorJson();
            g_MonitorWriteTimer = 0.5f;
        }
        if (g_ItemNoticeTimer > 0.0f) g_ItemNoticeTimer -= dt;
        if (g_MoleRescued && g_ItemNoticeTimer <= 0.0f)
        {
            for (int i = 1; i < CompanionCount; ++i)
            {
                if (!IsRegionUnlocked(i) || g_CompanionRecruited[i] || g_CompanionHintShown[i] ||
                    Distance(g_PlayerX, g_PlayerY, kCompanionMeeting[i].x, kCompanionMeeting[i].y) > 1100.0f) continue;
                float dx, dy;
                WorldToScreen(kCompanionMeeting[i].x, kCompanionMeeting[i].y, &dx, &dy);
                const wchar_t* direction = std::abs(dx) > std::abs(dy) ? (dx < 0.0f ? L"왼쪽" : L"오른쪽") : (dy > 0.0f ? L"위쪽" : L"아래쪽");
                g_ItemNotice = std::wstring(CompanionName(static_cast<CompanionKind>(i))) + L"의 기척 · " + direction + L"을 살펴보고 G로 만나세요";
                g_ItemNoticeTimer = 6.0f;
                g_CompanionHintShown[i] = true;
                break;
            }
        }
        UpdateCombat(dt);
        UpdateAmbientMonsterSpawning(dt);

        float sx = 0.0f, sy = 0.0f;
        if (g_Keys['w'] || g_Keys['W'] || g_SpecialKeys[GLFW_KEY_UP]) sy += 1.0f;
        if (g_Keys['s'] || g_Keys['S'] || g_SpecialKeys[GLFW_KEY_DOWN]) sy -= 1.0f;
        if (g_Keys['a'] || g_Keys['A'] || g_SpecialKeys[GLFW_KEY_LEFT]) sx -= 1.0f;
        if (g_Keys['d'] || g_Keys['D'] || g_SpecialKeys[GLFW_KEY_RIGHT]) sx += 1.0f;
        g_IsMoving = sx != 0.0f || sy != 0.0f;
        if (g_IsMoving)
        {
            const float previousX = g_PlayerX;
            const float previousY = g_PlayerY;
            const float magnitude = std::sqrt(sx * sx + sy * sy);
            sx /= magnitude; sy /= magnitude;
            g_PlayerX += (sx + sy) * kInvSqrtTwo * kPlayerSpeed * dt;
            g_PlayerY += (sy - sx) * kInvSqrtTwo * kPlayerSpeed * dt;
            const float mapScreenX = ((g_PlayerX - kBackdropCenter.x) - (g_PlayerY - kBackdropCenter.y)) * kInvSqrtTwo;
            int farthestUnlocked = g_FloodplainEntered ? 2 : (g_MistwoodEntered ? 1 : 0);
            for (int r = 0; r < 4 && g_AdditionalRegionUnlocked[r]; ++r) farthestUnlocked = 3 + r;
            const float nextGateX = (farthestUnlocked + 0.5f) * kRegionTravelDistance;
            const bool blockedByLockedRegion = farthestUnlocked < kRegionCount - 1 && mapScreenX > nextGateX;
            if (blockedByLockedRegion)
            {
                g_PlayerX = previousX;
                g_PlayerY = previousY;
            }
            g_FacingX = sx; g_FacingY = sy; g_WalkTime += dt;
            const int newDirection = std::abs(sx) > std::abs(sy) ? (sx < 0.0f ? 1 : 2) : (sy < 0.0f ? 0 : 3);
            g_PlayerDirection = newDirection;
        }
        const float backdropHalfWidth = UnlockedRegionHalfWidth();
        const float backdropHalfHeight = UnlockedRegionHalfHeight();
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
        for (int row = 0; row < 3; ++row)
            for (int column = 0; column < 3; ++column)
            {
                const int crop = g_PlotCropType[row][column] < 0 ? 0 : g_PlotCropType[row][column];
                const float growTime = CropGrowTime(crop);
                if (g_PlantedPlots[row][column] && g_PlotGrowth[row][column] < growTime)
                    g_PlotGrowth[row][column] = MinFloat(growTime, g_PlotGrowth[row][column] + dt * CompanionGrowthMultiplier(kFarm));
            }
        for (int row = 0; row < 3; ++row)
            for (int column = 0; column < 3; ++column)
            {
                const int crop = g_MistPlotCropType[row][column] < 0 ? 1 : g_MistPlotCropType[row][column];
                const float mistGrowTime = CropGrowTime(crop);
                if (g_MistPlantedPlots[row][column] && g_MistPlotGrowth[row][column] < mistGrowTime)
                    g_MistPlotGrowth[row][column] = MinFloat(mistGrowTime, g_MistPlotGrowth[row][column] + dt * CompanionGrowthMultiplier(kMistwoodFarm));
            }
        for (int row = 0; row < 3; ++row)
            for (int column = 0; column < 3; ++column)
            {
                const int crop = g_FloodPlotCropType[row][column] < 0 ? 3 : g_FloodPlotCropType[row][column];
                const float floodGrowTime = CropGrowTime(crop);
                if (g_FloodPlantedPlots[row][column] && g_FloodPlotGrowth[row][column] < floodGrowTime)
                    g_FloodPlotGrowth[row][column] = MinFloat(floodGrowTime, g_FloodPlotGrowth[row][column] + dt * CompanionGrowthMultiplier(kFloodplainFarm));
            }
        for (int row = 0; row < 3; ++row)
            for (int column = 0; column < 3; ++column)
            {
                const int crop = g_HighlandCrop[row][column] < 0 ? 5 : g_HighlandCrop[row][column];
                const float growTime = CropGrowTime(crop);
                if (g_HighlandPlanted[row][column] && g_HighlandGrowth[row][column] < growTime)
                    g_HighlandGrowth[row][column] = MinFloat(growTime, g_HighlandGrowth[row][column] + dt * CompanionGrowthMultiplier(kHighlandFarm));
            }
        for (int row = 0; row < 3; ++row)
            for (int column = 0; column < 3; ++column)
            {
                const int crop = g_CityCrop[row][column] < 0 ? 7 : g_CityCrop[row][column];
                const float growTime = CropGrowTime(crop);
                if (g_CityPlanted[row][column] && g_CityGrowth[row][column] < growTime)
                    g_CityGrowth[row][column] = MinFloat(growTime, g_CityGrowth[row][column] + dt * CompanionGrowthMultiplier(kCityFarm));
            }
        for (int region = 0; region < 2; ++region)
            for (int row = 0; row < 3; ++row)
                for (int column = 0; column < 3; ++column)
                {
                    const int seed = g_LateCrop[region][row][column] < 0 ? (region == 0 ? 9 : 11) : g_LateCrop[region][row][column];
                    const float growTime = CropGrowTime(seed);
                    if (g_LatePlanted[region][row][column] && g_LateGrowth[region][row][column] < growTime)
                        g_LateGrowth[region][row][column] = MinFloat(growTime, g_LateGrowth[region][row][column] + dt * CompanionGrowthMultiplier(region == 0 ? kScarFarm : kSourceFarm));
                }
        for (int i = 0; i < 12; ++i)
        {
            if (g_WorldDrops[i].active && Distance(g_PlayerX, g_PlayerY,
                g_WorldDrops[i].position.x, g_WorldDrops[i].position.y) < 78.0f)
            {
                CollectDrop(g_WorldDrops[i].type);
                g_WorldDrops[i].active = false;
            }
        }
    }

    void RenderScene()
    {
        if (!g_Renderer || !g_Renderer->IsInitialized())
        {
            glClearColor(0.16f, 0.13f, 0.10f, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
            LogPerformanceFrame(0);
            return;
        }
        g_Renderer->BeginFrame(0.16f, 0.13f, 0.10f);
        DrawWorld();
        g_Renderer->Present(g_SceneTime);
        DrawFrontierFog();
        DrawHud();
        LogPerformanceFrame(g_Renderer->GetDrawCallsThisFrame());
    }

    void KeyDown(unsigned char key, int, int)
    {
        const bool wasDown = key < 256 ? g_Keys[key] : false;
        g_Keys[key] = true;
        if (!wasDown && g_QuestStep == 29 && (key == '1' || key == '2'))
        {
            g_EndingChoice = key - '0';
            g_QuestStep = 30;
            g_RegionRestored[6] = true;
            if (g_EndingChoice == 2)
            {
                for (int region = 0; region < kRegionCount; ++region)
                {
                    g_RegionRestored[region] = true;
                    g_VillageGardenRestored[region] = true;
                }
                g_SoilHealth = 100.0f;
                g_ItemNotice = L"나눔의 결말 · 생명수의 흐름이 각 마을로 돌아갑니다";
                PublishRegionNews(6, L"생명수의 흐름이 여러 지역으로 돌아가고 마을의 정원이 피어납니다.");
            }
            else
            {
                g_ItemNotice = L"집중의 결말 · 근원이 빛나고 생명력은 한곳에 모입니다";
                PublishRegionNews(6, L"생명력이 근원에 집중되어 고대 장치가 강한 빛을 냅니다.");
            }
            g_ItemNoticeTimer = 12.0f;
            return;
        }
        if (!wasDown && g_MoleRescued && key >= '1' && key <= '3')
        {
            g_CompanionMode = static_cast<CompanionMode>(key - '0');
            // A new order takes effect immediately, including attacks already in motion.
            g_TotoAttackTimer = 0.0f;
            g_TotoAttackTargetId = kNoEnemyTarget;
            g_TotoAttackCooldown = 0.0f;
            g_ItemNotice = key == '1' ? L"동료 명령: 주변 마물을 자동 공격합니다" :
                (key == '2' ? L"동료 명령: 내가 공격하거나 나를 노리는 마물을 돕습니다" : L"동료 명령: 공격하지 않습니다");
            g_ItemNoticeTimer = 2.8f;
        }
        if (!wasDown && (key == 'g' || key == 'G')) Interact();
        if (!wasDown && (key == 'f' || key == 'F')) PlantSeed();
        if (!wasDown && (key == 'c' || key == 'C'))
        {
            g_SelectedSeed = (g_SelectedSeed + 1) % UnlockedSeedCount();
            g_ItemNotice = std::wstring(L"선택 씨앗 · ") + SeedName(g_SelectedSeed);
            g_ItemNoticeTimer = 2.2f;
        }
        if (!wasDown && (key == 'q' || key == 'Q')) ToggleTotoFollow();
        if (!wasDown && (key == 'v' || key == 'V') && g_MoleRescued)
        {
            const int current = static_cast<int>(g_ActiveCompanion);
            for (int offset = 1; offset <= CompanionCount; ++offset)
            {
                const int next = (current + offset) % CompanionCount;
                if (!g_CompanionRecruited[next]) continue;
                g_ActiveCompanion = static_cast<CompanionKind>(next);
                g_TotoFollowing = true;
                g_TotoAttackTimer = 0.0f;
                g_TotoAttackTargetId = kNoEnemyTarget;
                g_TotoAttackCooldown = 1.0f;
                g_ItemNotice = std::wstring(L"동행 변경 · ") + CompanionName(g_ActiveCompanion) +
                    (g_ActiveCompanion == CompanionMole ? L" · 가까운 밭의 작물 성장 보조" :
                    (g_ActiveCompanion == CompanionHawk ? L" · 가까운 적을 표시" :
                    (g_ActiveCompanion == CompanionBoar ? L" · 돌진과 유기물 보너스" : L" · 채집 보너스")));
                g_ItemNoticeTimer = 5.0f;
                break;
            }
        }
        if (!wasDown && key == 'b')
        {
            if (!IsInsideFarm(g_PlayerX, g_PlayerY)) g_ItemNotice = L"밭에 서서 [B]를 눌러 퇴비를 사용하세요";
            else if (g_OrganicMaterials < 2) g_ItemNotice = L"퇴비 재료가 부족합니다 · 마물에게서 유기물 2개를 모으세요";
            else if (g_SoilHealth >= 100.0f) g_ItemNotice = L"토양의 생명력이 이미 충분합니다";
            else
            {
                g_OrganicMaterials -= 2;
                g_SoilHealth = MinFloat(100.0f, g_SoilHealth + 10.0f);
                AddExperience(8);
                g_ItemNotice = L"유기물 2개로 퇴비 사용 · 토양 +10 · 경험치 +8";
            }
            g_ItemNoticeTimer = 4.0f;
        }
        if (!wasDown && key == 'r')
        {
            if (g_HarvestMaterials < 2) g_ItemNotice = L"수확물 2개가 필요합니다 · 작물을 수확하세요";
            else
            {
                g_HarvestMaterials -= 2;
                ++g_HealingHerbCount;
                g_ItemNotice = L"수확물 2개로 회복 약초 제작 · [H] 사용";
            }
            g_ItemNoticeTimer = 4.0f;
        }
        if (!wasDown && (key == 'h' || key == 'H') && g_HealingHerbCount > 0 && g_PlayerHealth < 5.0f)
        {
            --g_HealingHerbCount;
            g_PlayerHealth = MinFloat(5.0f, g_PlayerHealth + 2.0f);
            g_ItemNotice = L"회복 약초를 사용했습니다 · 생명력 +2";
            g_ItemNoticeTimer = 2.5f;
        }
        if (!wasDown && key == ' ') Attack();
    }
    void KeyUp(unsigned char key) { g_Keys[key] = false; }
    void Reshape(int width, int height)
    {
        g_WindowWidth = width > 0 ? width : 1;
        g_WindowHeight = height > 0 ? height : 1;
        glViewport(0, 0, g_WindowWidth, g_WindowHeight);
        if (g_Renderer) g_Renderer->Resize(g_WindowWidth, g_WindowHeight);
    }
    void FramebufferSizeCallback(GLFWwindow*, int width, int height) { Reshape(width, height); }
    void WindowFocusCallback(GLFWwindow*, int focused)
    {
        if (focused) return;
        std::memset(g_Keys, 0, sizeof(g_Keys));
        std::memset(g_SpecialKeys, 0, sizeof(g_SpecialKeys));
        g_IsMoving = false;
    }
    void KeyCallback(GLFWwindow* window, int key, int, int action, int)
    {
        if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS)
        {
            glfwSetWindowShouldClose(window, GLFW_TRUE);
            return;
        }
        if (key == GLFW_KEY_UP || key == GLFW_KEY_DOWN || key == GLFW_KEY_LEFT || key == GLFW_KEY_RIGHT)
        {
            if (action == GLFW_PRESS || action == GLFW_REPEAT) g_SpecialKeys[key] = true;
            else if (action == GLFW_RELEASE) g_SpecialKeys[key] = false;
            return;
        }
        if (key >= GLFW_KEY_A && key <= GLFW_KEY_Z)
        {
            const unsigned char ascii = static_cast<unsigned char>('a' + key - GLFW_KEY_A);
            if (action == GLFW_PRESS) KeyDown(ascii, 0, 0);
            else if (action == GLFW_RELEASE) KeyUp(ascii);
        }
        else if ((key >= GLFW_KEY_0 && key <= GLFW_KEY_9) || key == GLFW_KEY_SPACE)
        {
            const unsigned char ascii = key == GLFW_KEY_SPACE ? ' ' : static_cast<unsigned char>('0' + key - GLFW_KEY_0);
            if (action == GLFW_PRESS) KeyDown(ascii, 0, 0);
            else if (action == GLFW_RELEASE) KeyUp(ascii);
        }
    }
}

int main()
{
    InitializeTownResidents();
    if (!glfwInit())
    {
        std::cerr << "GLFW initialization failed. Check the platform OpenGL/window-system dependencies." << std::endl;
        return 1;
    }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_DEPTH_BITS, 24);
#if defined(__APPLE__)
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
#endif
    GLFWwindow* window = glfwCreateWindow(kInitialWindowWidth, kInitialWindowHeight,
        u8"생명의 경작자 - 잿바람 변경지", NULL, NULL);
    if (!window)
    {
        std::cerr << "GLFW window creation failed. A desktop OpenGL 3.3 driver is required." << std::endl;
        glfwTerminate();
        return 1;
    }
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);
    glewExperimental = GL_TRUE;
    const GLenum glewStatus = glewInit();
    if (glewStatus != GLEW_OK)
        std::cerr << "GLEW initialization failed: " << glewGetErrorString(glewStatus) << std::endl;
    else
        std::cout << "OpenGL: " << glGetString(GL_VERSION) << std::endl;
    // GLEW may emit GL_INVALID_ENUM while probing a core profile context.
    glGetError();

    glfwSetKeyCallback(window, KeyCallback);
    glfwSetFramebufferSizeCallback(window, FramebufferSizeCallback);
    glfwSetWindowFocusCallback(window, WindowFocusCallback);
    glfwSetWindowSizeLimits(window, 640, 480, GLFW_DONT_CARE, GLFW_DONT_CARE);
    int framebufferWidth = 0, framebufferHeight = 0;
    glfwGetFramebufferSize(window, &framebufferWidth, &framebufferHeight);
    Reshape(framebufferWidth, framebufferHeight);

    g_Renderer = new Renderer(g_WindowWidth, g_WindowHeight);
    if (!g_Renderer->IsInitialized())
        std::cerr << "Renderer initialization failed. See shader path diagnostics above." << std::endl;
    if (!g_Renderer->LoadModelAssets("Assets/Models/model_assets.txt"))
        std::cerr << "[ModelLoader] No model assets were loaded; check Assets/Models/model_assets.txt." << std::endl;
    g_LastUpdateTime = static_cast<int>(glfwGetTime() * 1000.0);
    while (!glfwWindowShouldClose(window))
    {
        Update();
        RenderScene();
        glfwSwapBuffers(window);
        glfwPollEvents();
    }
    delete g_Renderer;
    g_Renderer = NULL;
    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
