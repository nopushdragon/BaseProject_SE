#pragma once
#include "RenderTypes.h"
#include <array>
#include <string>

namespace proto
{
    constexpr int RegionCount = 7;
    constexpr int RegionArtCount = 6;
    constexpr float RegionSpacing = 320.f;
    constexpr float WorldHalfWidth = RegionCount * RegionSpacing * .5f;
    constexpr float WorldHalfDepth = 144.f;
    constexpr float TownSafeRadius = 44.f;
    constexpr int ResidentsPerTown = 50;
    constexpr int HomesPerTown = 26;
    constexpr int InitialHouseholdsPerTown = 20;
    constexpr int MonstersPerRegion = 60;
    float RoadZ(float x);
    V3 GatePosition(int region);
    float RidgeX(int region, float z);
    float TrailDistance(V3 p);
    bool TownWater(V3 p);
    std::array<V3, 7> VillageLane(int region);
    float VillageBlend(V3 p, int region);

    struct RegionSpec
    {
        const wchar_t* name;
        const wchar_t* mood;
        const wchar_t* field;
        const wchar_t* dungeon;
        const wchar_t* boss;
        const wchar_t* quest;
        const wchar_t* clue;
        const wchar_t* giver;
        const wchar_t* request;
        const wchar_t* discovery;
        const wchar_t* conclusion;
        const wchar_t* sideName;
        const wchar_t* sideNpc;
        const wchar_t* sideRequest;
        const wchar_t* sideItem;
        const wchar_t* choiceA;
        const wchar_t* choiceB;
        const wchar_t* responseA;
        const wchar_t* responseB;
        V3 ground, foliage, roof;
    };

    struct HouseSpec
    {
        V3 position;
        float width, depth, height;
        int variant = 0;
    };

    const std::vector<HouseSpec>& VillageBuildings(int region);
    bool BuildingFootprint(V3 p, int region);
    bool BuildingClearance(V3 p, int region);
    const std::array<RegionSpec, RegionCount>& Regions();
    V3 TownPosition(int region);
    V3 WaystonePosition(int region);
    int RegionArt(int region);
    V3 CluePosition(int region);
    V3 EntrancePosition(int region);
    V3 SidePosition(int region);
    int RegionAt(float x);
    const wchar_t* MonsterName(int kind);
} // namespace proto
