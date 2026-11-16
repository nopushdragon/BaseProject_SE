#include "stdafx.h"
#include "FarmingMap.h"
#include "CampaignData.h"
#include "EnvironmentArt.h"
#include "LowPoly.h"

namespace proto
{
    void FarmingMap::GenerateCampaign()
    {
        start = dungeon ? V3{0, 0, 12} : TownPosition(0) + V3{0, 0, 5};
        bossRoom = dungeon ? V3{0, 0, -8} : EntrancePosition(RegionCount - 1);
        for (int z = 0; z < rows; ++z)
        {
            for (int x = 0; x < dimension; ++x)
            {
                auto p = Center(z * dimension + x);
                bool wall;
                if (dungeon)
                {
                    const bool final = campaignRegion == FinalInstance;
                    wall = std::abs(p.x) > (final ? 17 : 13) || std::abs(p.z) > (final ? 20 : 17) ||
                           (std::abs(p.x) > (final ? 14 : 10) && std::abs(p.z) > 7);
                }
                else
                {
                    int r = RegionAt(p);
                    auto d = p - TownPosition(r);
                    float edge = WorldHalfDepth - 10.f + 3.f * std::sin(p.x * .021f);
                    bool clearing = Dot(d, d) < 50.f * 50.f || TrailDistance(p) < 5.f ||
                                    BuildingClearance(p, r);
                    wall = std::abs(p.z) > edge || std::abs(p.x) > WorldHalfWidth - 4 ||
                           (!clearing && Hash(x, z, seed) % 100 < 6);
                    wall = wall || BuildingFootprint(p, r) ||
                           (TownWater(p) && TrailDistance(p) > 3.8f);
                    V3 stone = p - WaystonePosition(r);
                    if (Dot(stone, stone) < 36)
                    {
                        wall = std::abs(stone.x) < 1.1f && std::abs(stone.z) < 1.1f;
                    }
                    if (r == 1 && std::abs(d.x) < 1.4f && std::abs(d.z + 10) < 1.4f)
                    {
                        wall = true;
                    }
                }
                blocked[z * dimension + x] = wall;
            }
        }
        PlaceProps();
        // Seeded vegetation cannot leave inaccessible pockets available for spawning.
        auto reachable = Distances(start);
        for (size_t i = 0; i < blocked.size(); ++i)
        {
            if (reachable[i] < 0)
            {
                blocked[i] = 1;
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
                int r = dungeon ? (campaignRegion == FinalInstance ? FinalRegion : campaignRegion)
                                : RegionAt(p);
                const auto& region = Regions()[r];
                float blend = dungeon ? 0.f : VillageBlend(p, r);
                bool town = blend > .5f;
                float trail = dungeon ? 0.f : TrailDistance(p);
                bool road = !dungeon && trail < 2.2f;
                V3 ground = region.ground;
                const auto& vegetation = region;
                int vegetationRegion = r;
                float pathBlend = std::clamp((4.f - trail) / 4.f, 0.f, 1.f);
                V3 color = campaignRegion == FinalInstance ? V3{.23f, .13f, .26f}
                           : dungeon ? region.ground * .65f
                                     : ground * (1.f + blend * .16f + pathBlend * .18f);
                {
                    MeshSection section(data, "Campaign terrain", p);
                    if (!dungeon)
                    {
                        GroundTile(g, p);
                    }
                    else
                    {
                        Quad(g,
                             p + V3{-1, 0, -1},
                             p + V3{-1, 0, 1},
                             p + V3{1, 0, 1},
                             p + V3{1, 0, -1},
                             color,
                             2.f);
                    }
                }
                int cell = Cell(p.x, p.z);
                bool wall = cell < 0 || blocked[cell];
                bool propSpace = !propClearance.empty() && cell >= 0 && propClearance[cell];
                bool water = !dungeon && TownWater(p);
                bool clearance = !dungeon && (BuildingClearance(p, r) || propSpace || water);
                if (water)
                {
                    MeshSection section(data, "Village waterway", p);
                    Box(g, p + V3{-1, .015f, -1}, {2, .04f, 2}, {.19f, .38f, .40f}, 5);
                    if (trail <= 3.8f)
                    {
                        for (int plank = 0; plank < 5; ++plank)
                        {
                            Box(g,
                                p + V3{-1, .08f, -1 + plank * .4f},
                                {2, .12f, .35f},
                                {.43f, .32f, .20f},
                                4);
                        }
                    }
                }
                if (!propAnchors.empty() && cell >= 0 && propAnchors[cell] >= 0)
                {
                    EmitProp(data, props[propAnchors[cell]]);
                }
                if (!dungeon && !wall && !water && !propSpace && trail > 3.5f &&
                    VillageBlend(p, r) > .05f && Hash(x, z, seed + 444) % 5 == 0)
                {
                    MeshSection section(data, "Village groundcover", p);
                    for (int stem = 0; stem < 3; ++stem)
                    {
                        V3 flower = p + V3{-.6f + stem * .45f, 0, .2f};
                        Triangle(g,
                                 flower + V3{-.12f, 0, 0},
                                 flower + V3{0, .38f, 0},
                                 flower + V3{.12f, 0, 0},
                                 region.foliage * 1.2f,
                                 7);
                        if (stem == 1)
                        {
                            Box(g,
                                flower + V3{-.09f, .28f, -.09f},
                                {.18f, .14f, .18f},
                                r == 3 ? V3{.62f, .59f, .77f} : V3{.84f, .70f, .32f},
                                7);
                        }
                    }
                }
                if (wall && !clearance && (!town || dungeon))
                {
                    MeshSection section(data, dungeon ? "Dungeon wall" : "Regional vegetation", p);
                    if (dungeon)
                    {
                        Box(g, p + V3{-.9f, 0, -.9f}, {1.8f, 2.8f, 1.8f}, region.roof * .7f, 2);
                    }
                    else if (std::abs(p.z) > WorldHalfDepth - 14 ||
                             std::abs(p.x) > WorldHalfWidth - 8)
                    {
                        float h = 3.f + float(Hash(x, z, seed) % 40) * .1f;
                        V3 stone = ground * .4f + V3{.24f, .26f, .25f};
                        Box(g, p + V3{-1, 0, -1}, {2, h * .55f, 2}, stone, 0);
                        V3 peak = p + V3{.25f, h, -.2f};
                        const V3 corners[] = {{-1, h * .55f, -1},
                                              {-1, h * .55f, 1},
                                              {1, h * .55f, 1},
                                              {1, h * .55f, -1}};
                        for (int face = 0; face < 4; ++face)
                        {
                            Triangle(
                                g, p + corners[face], p + corners[(face + 1) % 4], peak, stone, 0);
                        }
                    }
                    else
                    {
                        const int trees[] = {40000, 40003, 40001, 40004, 40005, 40017};
                        int id = trees[vegetationRegion % 6];
                        const auto* model = LowPolyLibrary::Get().Model(id);
                        V3 size = model->maximum - model->minimum;
                        float fit =
                            std::min(1.9f / std::max(size.x, size.z), 4.f / std::max(size.y, .1f));
                        data.objects.push_back({"Regional vegetation",
                                                p,
                                                0,
                                                0,
                                                id,
                                                {fit, fit, fit},
                                                float(Hash(x, z, seed) % 8) * Pi / 4});
                    }
                }
                else if (!wall && !clearance && !town && !road && !dungeon)
                {
                    MeshSection section(data, "Reeds and grass", p);
                    for (int n = 0; n < 4; ++n)
                    {
                        float shift = float(Hash(x + n, z, seed) % 100) / 100 - .5f;
                        Triangle(g,
                                 p + V3{shift - .05f, 0, shift},
                                 p + V3{shift,
                                        .3f + (vegetationRegion == 1 || vegetationRegion == 3 ? .35f
                                                                                              : 0),
                                        shift},
                                 p + V3{shift + .05f, 0, shift},
                                 vegetation.foliage * 1.25f,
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
                V3 stone = WaystonePosition(r);
                if (belongs(stone))
                {
                    MeshSection section(data, "Village waystone", stone);
                    Box(g, stone + V3{-1, 0, -1}, {2, .35f, 2}, {.30f, .34f, .35f}, 2);
                    Box(g,
                        stone + V3{-.65f, .35f, -.65f},
                        {1.3f, .45f, 1.3f},
                        {.42f, .47f, .45f},
                        2);
                    const V3 corners[] = {{-.55f, 1.4f, -.55f},
                                          {-.55f, 1.4f, .55f},
                                          {.55f, 1.4f, .55f},
                                          {.55f, 1.4f, -.55f}};
                    for (int face = 0; face < 4; ++face)
                    {
                        V3 color = V3{.26f, .76f, .82f} * (1.f - face * .10f);
                        Triangle(g,
                                 stone + corners[face],
                                 stone + corners[(face + 1) % 4],
                                 stone + V3{0, 2.8f, 0},
                                 color,
                                 6);
                        Triangle(g,
                                 stone + corners[(face + 1) % 4],
                                 stone + corners[face],
                                 stone + V3{0, .8f, 0},
                                 color,
                                 6);
                    }
                }
                for (const auto& house : VillageBuildings(r))
                {
                    V3 p = TownPosition(r) + house.position;
                    if (!belongs(p))
                    {
                        continue;
                    }
                    MeshSection section(data, "Village architecture", p);
                    int id = 30000 + RegionArt(r) * 100 + house.variant % 3;
                    const auto* model = LowPolyLibrary::Get().Model(id);
                    if (model)
                    {
                        V3 size = model->maximum - model->minimum;
                        V3 fit{house.width * .94f / size.x,
                               house.height / size.y,
                               house.depth * .94f / size.z};
                        V3 offset{-(model->minimum.x + model->maximum.x) * .5f * fit.x,
                                  -model->minimum.y * fit.y,
                                  -(model->minimum.z + model->maximum.z) * .5f * fit.z};
                        data.objects.push_back(
                            {"Village architecture", p + offset, 0, 0, id, fit, 0});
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
                Box(g,
                    bossRoom + V3{x, 0, 0},
                    {1, 4, 1},
                    Regions()[campaignRegion == FinalInstance ? FinalRegion : campaignRegion].roof,
                    2);
                Box(g, bossRoom + V3{x, 4, 0}, {1, .6f, 1}, {.9f, .4f, .16f}, 6);
            }
        }
        return data;
    }
} // namespace proto
