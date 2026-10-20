#pragma once
#include "RenderTypes.h"
#include <string>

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
        struct Object
        {
            std::string name;
            V3 origin;
            size_t first = 0, count = 0;
            int model = 0;
            V3 scale{1, 1, 1};
            float rotation = 0;
        };

        Geometry vertices;
        std::vector<Obstacle> obstacles;
        std::vector<Object> objects;
    };

    // Generation records object slices; only the main thread creates actors/GL resources.
    class MeshSection
    {
    public:

        MeshSection(ChunkData& data, const char* name, V3 origin = {})
            : data(data), name(name), origin(origin), first(data.vertices.size())
        {
        }

        ~MeshSection()
        {
            if (data.vertices.size() > first)
            {
                data.objects.push_back({name, origin, first, data.vertices.size() - first});
            }
        }

        MeshSection(const MeshSection&) = delete;
        MeshSection& operator=(const MeshSection&) = delete;

    private:

        ChunkData& data;
        std::string name;
        V3 origin;
        size_t first;
    };

    ChunkData BuildChunk(int cx, int cz);
    float Ground(float x, float z);
    bool Walkable(float x, float z);
    int Direction(float dx, float dz);
} // namespace proto
