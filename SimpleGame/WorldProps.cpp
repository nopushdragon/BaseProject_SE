#include "stdafx.h"
#include "WorldProps.h"
#include "CampaignData.h"
#include "LowPoly.h"
#include <iostream>

namespace proto
{
    const char* PropName(PropKind kind)
    {
        static const char* names[] = {
            "Village well",   "Market awning",  "Smith forge",    "Stable shelter", "Supply cart",
            "Trade crates",   "Water barrels",  "Rest bench",     "Herb garden",    "Campfire",
            "Wayside shrine", "Traveller tent", "Firewood",       "Lantern post",   "Fishing rack",
            "Ancient ruin",   "Notice board",   "Drying laundry", "Beehive",        "Grain sacks"};
        return names[int(kind)];
    }

    V3 PropExtent(PropKind kind)
    {
        switch (kind)
        {
            case PropKind::Market:
                return {1.7f, 2.4f, 1.4f};
            case PropKind::Stable:
                return {2.4f, 2.7f, 1.6f};
            case PropKind::Cart:
                return {1.4f, 1.5f, 1.f};
            case PropKind::Tent:
                return {1.7f, 1.8f, 1.4f};
            case PropKind::Laundry:
                return {1.8f, 2.1f, .5f};
            case PropKind::FishingRack:
                return {1.4f, 2.f, .6f};
            case PropKind::Garden:
                return {1.6f, .4f, 1.6f};
            default:
                return {.85f, 2.5f, .85f};
        }
    }

    bool PropSolid(PropKind kind)
    {
        return kind != PropKind::Garden && kind != PropKind::Camp;
    }

    namespace
    {
        Geometry BuildProp(PropKind kind)
        {
            Geometry g;
            const V3 wood{.38f, .26f, .16f}, stone{.41f, .43f, .42f}, cloth{.65f, .54f, .35f},
                iron{.21f, .24f, .25f};
            auto box = [&](V3 p, V3 size, V3 color, float mat = 4.f)
            {
                Box(g, p, size, color, mat);
            };
            auto post = [&](float x, float z, float h)
            {
                box({x - .09f, 0, z - .09f}, {.18f, h, .18f}, wood);
            };
            auto roof = [&](float x, float z, float y, V3 color)
            {
                Quad(g, {-x, y, -z}, {-x, y, z}, {0, y + .5f, z}, {0, y + .5f, -z}, color, 4);
                Quad(g, {0, y + .5f, -z}, {0, y + .5f, z}, {x, y, z}, {x, y, -z}, color, 4);
            };
            switch (kind)
            {
                case PropKind::Well:
                    for (int side = 0; side < 4; ++side)
                    {
                        bool along = side < 2;
                        box({along ? -.8f : (side == 2 ? -.8f : .55f),
                             0,
                             along ? (side == 0 ? -.8f : .55f) : -.55f},
                            {along ? 1.6f : .25f, .75f, along ? .25f : 1.1f},
                            stone,
                            2);
                    }
                    box({-.5f, .3f, -.5f}, {1, .03f, 1}, {.18f, .35f, .36f}, 5);
                    post(-.7f, 0, 2);
                    post(.7f, 0, 2);
                    roof(.85f, .8f, 1.9f, wood);
                    break;
                case PropKind::Market:
                    for (float x : {-1.5f, 1.5f})
                    {
                        for (float z : {-1.2f, 1.2f})
                        {
                            post(x, z, 1.9f);
                        }
                    }
                    roof(1.7f, 1.4f, 1.9f, cloth);
                    box({-1.4f, 0, -.6f}, {2.8f, .9f, 1}, wood);
                    for (int i = 0; i < 6; ++i)
                    {
                        box({-1.2f + i * .42f, .9f, -.5f},
                            {.3f, .22f, .55f},
                            {.51f, .51f, .23f},
                            7);
                    }
                    break;
                case PropKind::Forge:
                    box({-.8f, 0, -.8f}, {1.6f, .8f, 1.6f}, stone, 2);
                    box({-.6f, .8f, -.65f}, {1.2f, .15f, 1.1f}, {.9f, .34f, .1f}, 6);
                    box({-.7f, .9f, -.8f}, {1.4f, 1.6f, .4f}, stone, 2);
                    box({-.5f, 1.4f, -.4f}, {1, .35f, 1.1f}, iron);
                    break;
                case PropKind::Stable:
                    for (float x : {-2.2f, 2.2f})
                    {
                        for (float z : {-1.4f, 1.4f})
                        {
                            post(x, z, 2.2f);
                        }
                    }
                    roof(2.4f, 1.6f, 2.2f, wood);
                    box({-2.2f, .4f, -1.45f}, {4.4f, .22f, .2f}, wood);
                    for (float x : {-1.4f, 0.f, 1.4f})
                    {
                        box({x - .5f, 0, -.8f}, {1, .65f, 1.4f}, {.66f, .55f, .27f}, 7);
                    }
                    break;
                case PropKind::Cart:
                    box({-1.1f, .55f, -.8f}, {2.2f, .25f, 1.6f}, wood);
                    for (float z : {-.82f, .66f})
                    {
                        box({-1.1f, .8f, z}, {2.2f, .6f, .16f}, wood);
                    }
                    for (float x : {-.8f, .6f})
                    {
                        for (float z : {-1.f, .8f})
                        {
                            box({x, .1f, z}, {.4f, .75f, .2f}, iron);
                        }
                    }
                    box({-.6f, .8f, -.5f}, {1.1f, .6f, 1}, {.58f, .46f, .29f});
                    break;
                case PropKind::Crates:
                    box({-.8f, 0, -.7f}, {1.2f, 1.2f, 1.4f}, wood);
                    box({.1f, 1.2f, -.4f}, {.7f, .6f, .8f}, cloth);
                    for (float x : {-.7f, .25f})
                    {
                        box({x, 0, .71f}, {.12f, 1.2f, .05f}, cloth);
                    }
                    break;
                case PropKind::Barrels:
                case PropKind::Beehive:
                    for (int layer = 0; layer < 5; ++layer)
                    {
                        float w = layer == 0 || layer == 4 ? 1.1f : 1.4f;
                        box({-w * .5f, layer * .23f, -w * .5f},
                            {w, .22f, w},
                            layer % 2 ? wood : cloth);
                    }
                    if (kind == PropKind::Beehive)
                    {
                        box({-.25f, .4f, .71f}, {.5f, .16f, .05f}, iron);
                    }
                    break;
                case PropKind::Bench:
                    for (float x : {-.6f, .4f})
                    {
                        box({x, 0, -.4f}, {.2f, .55f, .8f}, wood);
                    }
                    box({-.8f, .5f, -.45f}, {1.6f, .15f, .9f}, cloth);
                    box({-.8f, .65f, -.45f}, {1.6f, .55f, .12f}, wood);
                    break;
                case PropKind::Garden:
                    box({-1.6f, 0, -1.6f}, {3.2f, .05f, 3.2f}, {.24f, .20f, .13f}, 2);
                    for (int x = 0; x < 5; ++x)
                    {
                        for (int z = 0; z < 5; ++z)
                        {
                            V3 p{-1.2f + x * .6f, 0, -1.2f + z * .6f};
                            Triangle(g,
                                     p + V3{-.2f, 0, 0},
                                     p + V3{0, .4f, 0},
                                     p + V3{.2f, 0, 0},
                                     {.42f, .54f, .29f},
                                     7);
                        }
                    }
                    break;
                case PropKind::Camp:
                    for (float z : {-.35f, .2f})
                    {
                        box({-.7f, .02f, z}, {1.4f, .18f, .2f}, wood);
                    }
                    for (float x : {-.4f, 0.f, .4f})
                    {
                        Triangle(g,
                                 {x - .2f, .15f, 0},
                                 {x, .85f, 0},
                                 {x + .2f, .15f, 0},
                                 {1, .5f, .12f},
                                 6);
                    }
                    break;
                case PropKind::Shrine:
                    box({-.8f, 0, -.8f}, {1.6f, .25f, 1.6f}, stone, 2);
                    box({-.55f, .25f, -.5f}, {1.1f, 1.3f, 1}, stone, 2);
                    roof(.8f, .65f, 1.5f, wood);
                    box({-.2f, .8f, .51f}, {.4f, .5f, .05f}, {1, .65f, .25f}, 6);
                    break;
                case PropKind::Tent:
                    roof(1.7f, 1.4f, 1.2f, cloth);
                    Quad(g,
                         {-1.7f, 0, 1.4f},
                         {-1.7f, 1.2f, 1.4f},
                         {0, 1.7f, 1.4f},
                         {0, 0, 1.4f},
                         cloth,
                         4);
                    Quad(g,
                         {.35f, 0, 1.4f},
                         {.35f, 1.6f, 1.4f},
                         {1.7f, 1.2f, 1.4f},
                         {1.7f, 0, 1.4f},
                         cloth,
                         4);
                    break;
                case PropKind::Woodpile:
                    for (int y = 0; y < 3; ++y)
                    {
                        for (int x = 0; x < 3 - y; ++x)
                        {
                            box({-.7f + x * .48f + y * .24f, y * .3f, -.7f},
                                {.4f, .28f, 1.4f},
                                wood);
                        }
                    }
                    break;
                case PropKind::Lamp:
                    post(0, 0, 2.5f);
                    box({-.45f, 2.2f, -.12f}, {.55f, .15f, .24f}, wood);
                    box({-.47f, 1.72f, -.18f}, {.36f, .42f, .36f}, {1, .65f, .23f}, 6);
                    break;
                case PropKind::FishingRack:
                case PropKind::Laundry:
                    for (float x : {-1.3f, 1.3f})
                    {
                        post(x, 0, 2);
                    }
                    box({-1.4f, 1.8f, -.06f}, {2.8f, .1f, .12f}, wood);
                    for (int i = 0; i < 4; ++i)
                    {
                        box({-1.1f + i * .6f, .85f, -.05f},
                            {kind == PropKind::Laundry ? .48f : .2f, .85f, .1f},
                            kind == PropKind::Laundry ? cloth : stone);
                    }
                    break;
                case PropKind::Ruin:
                    box({-.8f, 0, -.8f}, {1.6f, .3f, 1.6f}, stone, 2);
                    box({-.6f, .3f, -.6f}, {.8f, 1.6f, 1.2f}, stone, 2);
                    box({.2f, .3f, -.4f}, {.55f, .75f, 1}, stone, 2);
                    break;
                case PropKind::Notice:
                    post(-.6f, 0, 1.9f);
                    post(.6f, 0, 1.9f);
                    box({-.8f, .9f, -.12f}, {1.6f, .9f, .24f}, wood);
                    box({-.5f, 1.05f, .13f}, {.7f, .55f, .02f}, cloth);
                    break;
                case PropKind::Grain:
                    for (float x : {-.8f, 0.f})
                    {
                        box({x, 0, -.6f}, {.7f, .8f, 1.2f}, cloth);
                    }
                    box({-.4f, .8f, -.4f}, {.65f, .5f, .8f}, cloth);
                    break;
                default:
                    break;
            }
            return g;
        }

        const auto& Library()
        {
            static const auto models = []
            {
                std::array<Geometry, int(PropKind::Count)> result;
                size_t vertices = 0;
                for (int i = 0; i < int(PropKind::Count); ++i)
                {
                    result[i] = BuildProp(PropKind(i));
                    vertices += result[i].size();
                }
                std::cout << "[WORLD_PROPS] cached_models=" << result.size()
                          << " vertices=" << vertices << " rebuild_per_frame=0\n";
                return result;
            }();
            return models;
        }
    } // namespace

    void EmitProp(ChunkData& chunk, const WorldProp& prop)
    {
        const int id = 50000 + int(prop.kind);
        const auto* model = LowPolyLibrary::Get().Model(id);
        if (model)
        {
            V3 size = model->maximum - model->minimum, extent = PropExtent(prop.kind);
            float fit = std::min({extent.x * 1.8f / std::max(size.x, .1f),
                                  extent.z * 1.8f / std::max(size.z, .1f),
                                  extent.y / std::max(size.y, .1f)});
            V3 offset{-(model->minimum.x + model->maximum.x) * .5f * fit,
                      -model->minimum.y * fit,
                      -(model->minimum.z + model->maximum.z) * .5f * fit};
            float angle = -prop.rotation * Pi * .5f, c = std::cos(angle), s = std::sin(angle);
            offset = {offset.x * c + offset.z * s, offset.y, -offset.x * s + offset.z * c};
            chunk.objects.push_back(
                {PropName(prop.kind), prop.position + offset, 0, 0, id, {fit, fit, fit}, angle});
            return;
        }
        MeshSection object(chunk, PropName(prop.kind), prop.position);
        const auto& source = Library()[int(prop.kind)];
        const float angle = prop.rotation * Pi * .5f, c = std::cos(angle), s = std::sin(angle);
        const V3 tint = Regions()[prop.region].roof * .25f + V3{.88f, .88f, .88f};
        for (auto vertex : source)
        {
            // The library owns canonical immutable geometry. Each chunk bakes it once into its
            // cached batch.
            V3 p = vertex.p, n = vertex.n;
            vertex.p = prop.position + V3{p.x * c - p.z * s, p.y, p.x * s + p.z * c};
            vertex.n = {n.x * c - n.z * s, n.y, n.x * s + n.z * c};
            vertex.color = {
                vertex.color.x * tint.x, vertex.color.y * tint.y, vertex.color.z * tint.z};
            chunk.vertices.push_back(vertex);
        }
    }
} // namespace proto
