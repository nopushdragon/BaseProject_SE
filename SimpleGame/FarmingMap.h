#pragma once
#include "World.h"
#include <array>

namespace proto
{
    struct FarmingMap
    {
        static constexpr int Size = 41;
        static constexpr float CellSize = 2.f;
        uint32_t seed = 1;
        std::array<unsigned char, Size * Size> blocked{};
        V3 start{0, 0, 28};
        V3 bossRoom{0, 0, -28};

        explicit FarmingMap(uint32_t seedValue);
        int Cell(float x, float z) const;
        V3 Center(int cell) const;
        bool Open(int x, int z) const;
        bool CanStand(V3 position, float radius = .32f) const;
        bool LineOfSight(V3 from, V3 to, float radius = .08f) const;
        std::array<int, Size * Size> Distances(V3 from) const;
        bool Connected() const;
        ChunkData Build(int cx, int cz) const;
    };

} // namespace proto
