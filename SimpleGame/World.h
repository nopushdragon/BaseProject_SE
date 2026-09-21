#pragma once
#include "RenderTypes.h"

namespace proto
{
    constexpr int ChunkSize = 16;
    constexpr int ChunkRadius = 3;

    struct Obstacle
    {
        float x, z, radius;
    };

    struct ChunkData
    {
        Geometry vertices;
        std::vector<Obstacle> obstacles;
    };

    ChunkData BuildChunk(int cx, int cz);
    float Ground(float x, float z);
    bool Walkable(float x, float z);
    int Direction(float dx, float dz);
} // namespace proto
