#include "stdafx.h"
#include "FarmingMap.h"
#include "CampaignData.h"
#include <queue>
#include <iostream>
#include <stdexcept>

namespace proto
{
    namespace
    {
        float Distance(V3 a, V3 b)
        {
            return std::sqrt(Dot(a - b, a - b));
        }

        void ConeMesh(Geometry& g, V3 p, float r, float h, V3 color, float material)
        {
            for (int i = 0; i < 8; i++)
            {
                float a = i * Pi / 4, b = (i + 1) * Pi / 4;
                Triangle(g,
                         p + V3{std::cos(a) * r, 0, std::sin(a) * r},
                         p + V3{0, h, 0},
                         p + V3{std::cos(b) * r, 0, std::sin(b) * r},
                         color,
                         material);
            }
        }
    } // namespace

    FarmingMap::FarmingMap(uint32_t seedValue, bool campaignWorld, int dungeonRegion)
        : seed(seedValue), campaign(campaignWorld), dungeon(dungeonRegion >= 0),
          campaignRegion(dungeonRegion)
    {
        dimension = campaign && !dungeon ? int(WorldHalfWidth * 2 / CellSize) + 1 : Size;
        rows = campaign && !dungeon ? int(WorldHalfDepth * 2 / CellSize) + 1 : Size;
        blocked.resize(dimension * rows);
        if (campaign)
        {
            GenerateCampaign();
            return;
        }
        uint32_t rng = seed;
        for (int z = 0; z < rows; z++)
        {
            for (int x = 0; x < dimension; x++)
            {
                int index = z * dimension + x;
                V3 p = Center(index);
                bool border = x == 0 || z == 0 || x == dimension - 1 || z == dimension - 1;
                bool corridor =
                    std::abs(p.x) < 4 || std::abs(p.z - 12) < 3 || std::abs(p.z + 8) < 3;
                bool room = Distance(p, start) < 7 || Distance(p, bossRoom) < 9;
                blocked[index] = border || (!corridor && !room && Rand(rng) < .23f);
            }
        }
        // Only retain floor connected to the start. Never spawn in a discarded pocket.
        auto connected = Distances(start);
        for (int i = 0; i < dimension * rows; i++)
        {
            if (connected[i] < 0)
            {
                blocked[i] = 1;
            }
        }
    }

    int FarmingMap::Cell(float x, float z) const
    {
        int ix = int(std::floor(x / CellSize + .5f)) + dimension / 2;
        int iz = int(std::floor(z / CellSize + .5f)) + rows / 2;
        if (ix < 0 || iz < 0 || ix >= dimension || iz >= rows)
        {
            return -1;
        }
        return iz * dimension + ix;
    }

    V3 FarmingMap::Center(int cell) const
    {
        return {float(cell % dimension - dimension / 2) * CellSize,
                0,
                float(cell / dimension - rows / 2) * CellSize};
    }

    bool FarmingMap::Open(int x, int z) const
    {
        return x >= 0 && z >= 0 && x < dimension && z < rows && !blocked[z * dimension + x];
    }

    bool FarmingMap::CanStand(V3 p, float r) const
    {
        for (float dx : {-r, r})
        {
            for (float dz : {-r, r})
            {
                int c = Cell(p.x + dx, p.z + dz);
                if (c < 0 || blocked[c])
                {
                    return false;
                }
            }
        }
        return true;
    }

    bool FarmingMap::LineOfSight(V3 from, V3 to, float radius) const
    {
        int steps = std::max(1, int(std::ceil(Distance(from, to) / .18f)));
        for (int i = 0; i <= steps; i++)
        {
            if (!CanStand(from + (to - from) * (float(i) / steps), radius))
            {
                return false;
            }
        }
        return true;
    }

    std::vector<int> FarmingMap::Distances(V3 from, int maxSteps) const
    {
        std::vector<int> distances, visited;
        UpdateDistances(from, maxSteps, distances, visited, true);
        return distances;
    }

    void FarmingMap::UpdateDistances(V3 from,
                                     int maxSteps,
                                     std::vector<int>& distances,
                                     std::vector<int>& visited,
                                     bool reset) const
    {
        if (reset || distances.size() != blocked.size())
        {
            distances.assign(blocked.size(), -1);
        }
        else
        {
            for (int cell : visited)
            {
                distances[cell] = -1;
            }
        }
        visited.clear();
        int first = Cell(from.x, from.z);
        if (first < 0 || blocked[first])
        {
            return;
        }
        visited.push_back(first);
        distances[first] = 0;
        for (size_t head = 0; head < visited.size(); ++head)
        {
            int current = visited[head];
            if (maxSteps >= 0 && distances[current] >= maxSteps)
            {
                continue;
            }
            int x = current % dimension, z = current / dimension;
            const int dx[] = {1, -1, 0, 0}, dz[] = {0, 0, 1, -1};
            for (int d = 0; d < 4; ++d)
            {
                int X = x + dx[d], Z = z + dz[d];
                if (!Open(X, Z))
                {
                    continue;
                }
                int next = Z * dimension + X;
                if (distances[next] >= 0)
                {
                    continue;
                }
                distances[next] = distances[current] + 1;
                visited.push_back(next);
            }
        }
    }

    bool FarmingMap::Connected() const
    {
        auto distances = Distances(start);
        for (int i = 0; i < dimension * rows; i++)
        {
            if (!blocked[i] && (distances[i] < 0 || !CanStand(Center(i))))
            {
                return false;
            }
        }
        return CanStand(start) && CanStand(bossRoom) &&
               distances[Cell(bossRoom.x, bossRoom.z)] >= 0;
    }

    ChunkData FarmingMap::Build(int cx, int cz) const
    {
        if (campaign)
        {
            return BuildCampaign(cx, cz);
        }
        ChunkData data;
        auto& g = data.vertices;
        for (int z = -12; z < rows + 12; z++)
        {
            for (int x = -12; x < dimension + 12; x++)
            {
                V3 p{float(x - dimension / 2) * CellSize, 0, float(z - dimension / 2) * CellSize};
                if (int(std::floor(p.x / ChunkSize)) != cx ||
                    int(std::floor(p.z / ChunkSize)) != cz)
                {
                    continue;
                }
                uint32_t rng = Hash(x, z, seed);
                const int mapCell = Cell(p.x, p.z);
                const bool outside = mapCell < 0;
                bool path = !outside &&
                            (std::abs(p.x) < 3 || std::abs(p.z - 12) < 2 || std::abs(p.z + 8) < 2);
                bool arena = Distance(p, bossRoom) < 8;
                V3 floor = arena ? V3{.31f, .32f, .28f}
                                 : (path ? V3{.40f, .38f, .28f} : V3{.23f, .31f, .16f});
                {
                    MeshSection ground(data, "Terrain", p);
                    Quad(g,
                         p + V3{-1, 0, -1},
                         p + V3{-1, 0, 1},
                         p + V3{1, 0, 1},
                         p + V3{1, 0, -1},
                         floor * (.93f + Rand(rng) * .12f),
                         path || arena ? 2.f : 1.f);
                }
                if (outside || blocked[mapCell])
                {
                    MeshSection obstacle(data, "Tree or rock", p);
                    Box(g, p + V3{-.88f, 0, -.88f}, {1.76f, .48f, 1.76f}, {.25f, .29f, .19f}, 2);
                    bool tree = Rand(rng) > .25f;
                    if (tree)
                    {
                        Box(g, p + V3{-.13f, 0, -.13f}, {.26f, 2.4f, .26f}, {.23f, .17f, .10f}, 4);
                        for (int t = 0; t < 3; t++)
                        {
                            ConeMesh(g,
                                     p + V3{0, 1.0f + t * .85f, 0},
                                     1.14f - t * .22f,
                                     2.1f,
                                     {.12f, .24f, .17f},
                                     7);
                        }
                    }
                    else
                    {
                        ConeMesh(g, p, 1.1f, 1.1f + Rand(rng) * .8f, {.36f, .39f, .33f}, 2);
                    }
                    continue;
                }
                if (!path && !arena)
                {
                    MeshSection foliage(data, "Grass patch", p);
                    for (int i = 0; i < 8; i++)
                    {
                        V3 grass = p + V3{Rand(rng) * 1.8f - .9f, 0, Rand(rng) * 1.8f - .9f};
                        float h = .16f + Rand(rng) * .25f;
                        Triangle(g,
                                 grass + V3{-.06f, 0, 0},
                                 grass + V3{.02f, h, .03f},
                                 grass + V3{.06f, 0, 0},
                                 {.32f, .40f, .19f},
                                 7);
                    }
                }
            }
        }
        if (cx == 0 && cz == 1)
        {
            MeshSection lamp(data, "Lantern", {2.7f, 0, 29});
            Box(g, {2.7f, 0, 29}, {.2f, 2.4f, .2f}, {.21f, .17f, .11f}, 4);
            Box(g, {2.48f, 2.4f, 28.78f}, {.64f, .6f, .64f}, {1, .57f, .16f}, 6);
        }
        if (cx == 0 && cz == -2)
        {
            for (int i = 0; i < 12; i++)
            {
                float a = i * 2 * Pi / 12;
                V3 p = bossRoom + V3{std::cos(a) * 6.7f, 0, std::sin(a) * 6.7f};
                MeshSection stone(data, "Ritual stone", p);
                // Low ritual stones are decorative and do not obstruct the arena.
                Box(g, p + V3{-.22f, 0, -.22f}, {.44f, .22f, .44f}, {.40f, .34f, .33f}, 2);
            }
        }
        return data;
    }

} // namespace proto
