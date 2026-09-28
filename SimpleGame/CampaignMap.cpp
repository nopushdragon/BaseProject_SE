#include "stdafx.h"
#include "FarmingMap.h"
#include "CampaignData.h"

namespace proto
{
    void FarmingMap::GenerateCampaign()
    {
        start = dungeon ? V3{0, 0, 12} : TownPosition(0) + V3{0, 0, 5};
        bossRoom = dungeon ? V3{0, 0, -8} : EntrancePosition(5);
        for (int z = 0; z < dimension; ++z)
        {
            for (int x = 0; x < dimension; ++x)
            {
                auto p = Center(z * dimension + x);
                bool wall;
                if (dungeon)
                {
                    wall = std::abs(p.x) > 13 || std::abs(p.z) > 17 ||
                           (std::abs(p.x) > 10 && std::abs(p.z) > 6);
                }
                else
                {
                    int region = RegionAt(p.x);
                    auto town = TownPosition(region);
                    bool road = std::abs(p.z) < 3;
                    bool clearing = std::abs(p.x - town.x) < 13 && std::abs(p.z) < 14;
                    bool special =
                        Dot(p - CluePosition(region), p - CluePosition(region)) < 20 ||
                        Dot(p - EntrancePosition(region), p - EntrancePosition(region)) < 28 ||
                        Dot(p - SidePosition(region), p - SidePosition(region)) < 20;
                    wall = std::abs(p.z) > 21 || p.x < -172 || p.x > 196 ||
                           (!road && !clearing && !special && Hash(x, z, seed) % 100 < 12);
                    for (const auto& house : VillageBuildings(region))
                    {
                        if (std::abs(p.x - town.x - house.position.x) < house.width * .5f + .4f &&
                            std::abs(p.z - house.position.z) < house.depth * .5f + .4f)
                        {
                            wall = true;
                        }
                    }
                    if (region == 1 && std::abs(p.x - town.x) < 1.4f && std::abs(p.z + 10) < 1.4f)
                    {
                        wall = true;
                    }
                    if (region == 3 && std::abs(p.x - town.x + 8) < 4 && std::abs(p.z - 10) < 4)
                    {
                        wall = true;
                    }
                }
                blocked[z * dimension + x] = wall;
            }
        }
    }

    ChunkData FarmingMap::BuildCampaign(int cx, int cz) const
    {
        ChunkData data;
        auto& g = data.vertices;
        auto belongs = [&](V3 p)
        {
            return int(std::floor(p.x / ChunkSize)) == cx && int(std::floor(p.z / ChunkSize)) == cz;
        };
        // Generate only this chunk, independent of the authored world's total size.
        for (int z = cz * ChunkSize; z < (cz + 1) * ChunkSize; z += 2)
        {
            for (int x = cx * ChunkSize; x < (cx + 1) * ChunkSize; x += 2)
            {
                V3 p{float(x), 0, float(z)};
                int r = dungeon ? campaignRegion : RegionAt(p.x);
                const auto& region = Regions()[r];
                float tx = TownPosition(r).x;
                bool town = !dungeon && std::abs(p.x - tx) < 14 && std::abs(p.z) < 15;
                bool road = !dungeon && std::abs(p.z) < 3;
                V3 color = dungeon ? region.ground * .65f
                                   : (town || road ? region.ground * 1.35f : region.ground);
                {
                    MeshSection section(data, "Campaign terrain", p);
                    Quad(g,
                         p + V3{-1, 0, -1},
                         p + V3{-1, 0, 1},
                         p + V3{1, 0, 1},
                         p + V3{1, 0, -1},
                         color,
                         road || town || dungeon ? 2.f : 1.f);
                }
                int cell = Cell(p.x, p.z);
                bool wall = cell < 0 || blocked[cell];
                if (wall && !town)
                {
                    MeshSection section(data, dungeon ? "Dungeon wall" : "Regional vegetation", p);
                    if (dungeon)
                    {
                        Box(g, p + V3{-.9f, 0, -.9f}, {1.8f, 2.8f, 1.8f}, region.roof * .7f, 2);
                    }
                    else if (r == 1)
                    {
                        Box(g, p + V3{-.8f, 0, -.65f}, {1.6f, .9f, 1.3f}, {.58f, .46f, .23f}, 4);
                        for (float band : {-.45f, .4f})
                        {
                            Box(g, p + V3{band, 0, -.7f}, {.1f, 1.f, 1.4f}, {.29f, .22f, .12f}, 4);
                        }
                    }
                    else if (r == 2)
                    {
                        Box(g, p + V3{-.8f, 0, -.8f}, {1.6f, 1.3f, 1.6f}, {.27f, .28f, .29f}, 2);
                        Triangle(g,
                                 p + V3{-.9f, 1.2f, 0},
                                 p + V3{0, 2.2f, 0},
                                 p + V3{.9f, 1.2f, 0},
                                 {.48f, .37f, .22f},
                                 2);
                    }
                    else if (r == 3)
                    {
                        Box(g, p + V3{-.9f, 0, -.9f}, {1.8f, .12f, 1.8f}, {.15f, .29f, .33f}, 5);
                        for (int n = 0; n < 7; ++n)
                        {
                            float shift = (n - 3) * .24f;
                            Triangle(g,
                                     p + V3{shift - .1f, 0, 0},
                                     p + V3{shift, 1.7f, 0},
                                     p + V3{shift + .1f, 0, 0},
                                     {.31f, .44f, .30f},
                                     7);
                        }
                    }
                    else if (r == 4)
                    {
                        Box(g, p + V3{-.55f, 0, -.25f}, {1.1f, 1.4f, .5f}, {.42f, .43f, .43f}, 2);
                        Box(g, p + V3{-.3f, .35f, .26f}, {.6f, .04f, .03f}, {.17f, .18f, .18f}, 2);
                    }
                    else if (r == 5)
                    {
                        Box(g, p + V3{-.9f, 0, -.65f}, {1.8f, 1.5f, 1.3f}, {.30f, .32f, .29f}, 2);
                        Box(g, p + V3{-.75f, 1.5f, -.5f}, {.65f, .6f, 1}, {.32f, .33f, .29f}, 2);
                    }
                    else
                    {
                        Box(g, p + V3{-.12f, 0, -.12f}, {.24f, 2.5f, .24f}, {.24f, .19f, .13f}, 4);
                        for (int n = 0; n < 3; ++n)
                        {
                            float w = 1.1f - n * .22f, h = 1.1f + n * .7f;
                            for (int q = 0; q < 6; ++q)
                            {
                                float a = q * Pi / 3, b = (q + 1) * Pi / 3;
                                Triangle(g,
                                         p + V3{std::cos(a) * w, h, std::sin(a) * w},
                                         p + V3{0, h + 1.6f, 0},
                                         p + V3{std::cos(b) * w, h, std::sin(b) * w},
                                         region.foliage,
                                         7);
                            }
                        }
                    }
                }
                else if (!town && !road && !dungeon)
                {
                    MeshSection section(data, "Reeds and grass", p);
                    for (int n = 0; n < 4; ++n)
                    {
                        float shift = float(Hash(x + n, z, seed) % 100) / 100 - .5f;
                        Triangle(g,
                                 p + V3{shift - .05f, 0, shift},
                                 p + V3{shift, .3f + (r == 1 || r == 3 ? .35f : 0), shift},
                                 p + V3{shift + .05f, 0, shift},
                                 region.foliage * 1.25f,
                                 7);
                    }
                }
            }
        }
        if (!dungeon)
        {
            for (int r = 0; r < RegionCount; ++r)
            {
                const auto& region = Regions()[r];
                for (const auto& house : VillageBuildings(r))
                {
                    V3 p = TownPosition(r) + house.position;
                    if (!belongs(p))
                    {
                        continue;
                    }
                    float w = house.width * .5f, d = house.depth * .5f, h = house.height;
                    MeshSection section(data, "Village architecture", p);
                    Box(g, p + V3{-w, 0, -d}, {w * 2, h, d * 2}, region.ground * 1.6f, 2);
                    for (float beam : {-w, 0.f, w - .18f})
                    {
                        Box(g, p + V3{beam, 0, d - .04f}, {.18f, h, .18f}, {.22f, .16f, .11f}, 4);
                    }
                    Quad(g,
                         p + V3{-w - .4f, h, -d - .4f},
                         p + V3{w + .4f, h, -d - .4f},
                         p + V3{w + .4f, h + 2, 0},
                         p + V3{-w - .4f, h + 2, 0},
                         region.roof,
                         3);
                    Quad(g,
                         p + V3{-w - .4f, h + 2, 0},
                         p + V3{w + .4f, h + 2, 0},
                         p + V3{w + .4f, h, d + .4f},
                         p + V3{-w - .4f, h, d + .4f},
                         region.roof,
                         3);
                    Triangle(g,
                             p + V3{-w, h, -d},
                             p + V3{-w, h + 2, 0},
                             p + V3{-w, h, d},
                             region.ground * 1.5f,
                             2);
                    Triangle(g,
                             p + V3{w, h, d},
                             p + V3{w, h + 2, 0},
                             p + V3{w, h, -d},
                             region.ground * 1.5f,
                             2);
                    Box(g, p + V3{-.7f, 0, d + .02f}, {1.3f, 2.4f, .12f}, {.18f, .12f, .08f}, 4);
                    Box(g, p + V3{w - 1.3f, 1.5f, d + .08f}, {.8f, 1, .05f}, {.86f, .49f, .17f}, 6);
                    if (r == 2)
                    {
                        Box(g, p + V3{1, h - 1, -1}, {1, h, 1}, {.22f, .21f, .2f}, 2);
                        Box(g, p + V3{-w - .2f, 0, -1}, {.4f, 1.5f, 2}, {.8f, .28f, .07f}, 6);
                    }
                    if (r == 3)
                    {
                        Box(g,
                            p + V3{-w - .5f, .05f, -d - .5f},
                            {2 * w + 1, .16f, 2 * d + 1},
                            {.26f, .22f, .17f},
                            4);
                    }
                    if (r == 4)
                    {
                        Box(g, p + V3{-.2f, h + 2, -.2f}, {.4f, 1.8f, .4f}, region.roof, 2);
                        Box(g, p + V3{-.8f, h + 3, -.2f}, {1.6f, .3f, .4f}, region.roof, 2);
                    }
                    if (r == 5)
                    {
                        for (float bx : {-w, w})
                        {
                            Box(g,
                                p + V3{bx - .25f, 0, d},
                                {.5f, h + 1, .5f},
                                {.32f, .33f, .29f},
                                2);
                        }
                    }
                }
                V3 feature = TownPosition(r) + V3{r == 3 ? -8.f : 0.f, 0, r == 3 ? 10.f : -10.f};
                if (belongs(feature))
                {
                    MeshSection section(data, "Village landmark", feature);
                    if (r == 0)
                    {
                        for (int n = 0; n < 4; ++n)
                        {
                            Box(g,
                                feature + V3{-2.f + n, 0, 0},
                                {.6f, .4f, 1.6f},
                                {.35f, .23f, .13f},
                                4);
                        }
                    }
                    if (r == 1)
                    {
                        Box(g, feature + V3{-1, 0, -1}, {2, 6, 2}, {.52f, .45f, .3f}, 2);
                        for (int n = 0; n < 4; ++n)
                        {
                            float a = n * Pi / 2 + .6f;
                            V3 tip{std::cos(a) * 3.5f, 5 + std::sin(a) * 3.5f, 1.3f};
                            Triangle(g,
                                     feature + V3{0, 5, 1.3f},
                                     feature + tip,
                                     feature + tip + V3{.6f, .6f, 0},
                                     {.71f, .64f, .43f},
                                     4);
                        }
                    }
                    if (r == 3)
                    {
                        Quad(g,
                             feature + V3{-4, .02f, -4},
                             feature + V3{-4, .02f, 4},
                             feature + V3{4, .02f, 4},
                             feature + V3{4, .02f, -4},
                             {.16f, .32f, .39f},
                             5);
                        Box(g, feature + V3{3.2f, .1f, -4}, {1, .18f, 8}, {.35f, .28f, .19f}, 4);
                    }
                }
                V3 portal = EntrancePosition(r);
                if (belongs(portal))
                {
                    MeshSection section(data, "Dungeon entrance", portal);
                    for (float side : {-2.5f, 2.5f})
                    {
                        Box(g, portal + V3{side, 0, -1.5f}, {.65f, 4, .7f}, region.roof, 2);
                    }
                    Box(g, portal + V3{-2.5f, 3.8f, -1.5f}, {5.65f, .7f, .7f}, region.roof, 2);
                }
                V3 hearth = TownPosition(r) + V3{0, 0, -5};
                if (belongs(hearth))
                {
                    MeshSection section(data, "Communal lantern", hearth);
                    Box(g, hearth + V3{-.6f, 0, -.6f}, {1.2f, .7f, 1.2f}, region.roof, 2);
                    Box(g, hearth + V3{-.3f, .7f, -.3f}, {.6f, .7f, .6f}, {1, .59f, .18f}, 6);
                }
            }
        }
        else if (belongs(bossRoom))
        {
            MeshSection section(data, "Boss altar", bossRoom);
            for (float x : {-9.f, 9.f})
            {
                Box(g, bossRoom + V3{x, 0, 0}, {1, 4, 1}, Regions()[campaignRegion].roof, 2);
                Box(g, bossRoom + V3{x, 4, 0}, {1, .6f, 1}, {.9f, .4f, .16f}, 6);
            }
        }
        return data;
    }
} // namespace proto
