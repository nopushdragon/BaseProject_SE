#pragma once
#include "World.h"
#include <array>
#include "WorldProps.h"

namespace proto
{
    struct FarmingMap
    {
        static constexpr int Size = 41;
        static constexpr float CellSize = 2.f;
        uint32_t seed = 1;
        int dimension = Size, rows = Size;
        int campaignRegion = -1;
        bool campaign = false, dungeon = false;
        std::vector<unsigned char> blocked;
        std::vector<WorldProp> props;
        std::vector<int> propAnchors;
        std::vector<unsigned char> propClearance;
        V3 start{0, 0, 28};
        V3 bossRoom{0, 0, -28};

        explicit FarmingMap(uint32_t seedValue, bool campaignWorld = false, int dungeonRegion = -1);
        void GenerateCampaign();
        void PlaceProps();
        ChunkData BuildCampaign(int cx, int cz) const;
        int Cell(float x, float z) const;
        V3 Center(int cell) const;
        bool Open(int x, int z) const;
        bool CanStand(V3 position, float radius = .32f) const;
        bool LineOfSight(V3 from, V3 to, float radius = .08f) const;
        std::vector<int> Distances(V3 from, int maxSteps = -1) const;
        void UpdateDistances(V3 from,
                             int maxSteps,
                             std::vector<int>& distances,
                             std::vector<int>& visited,
                             bool reset = false) const;
        bool Connected() const;
        ChunkData Build(int cx, int cz) const;
    };

} // namespace proto
