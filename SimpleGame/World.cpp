#include "stdafx.h"
#include "World.h"

namespace proto
{
    namespace
    {
        struct House
        {
            float x, z, w, d, h;
            V3 roof;
        };

        const House Houses[] = {{-10, -5, 5.4f, 4.7f, 4.1f, {.19f, .29f, .27f}},
                                {-2, -10, 5.0f, 4.5f, 4.7f, {.24f, .32f, .29f}},
                                {7, -7, 5.4f, 4.5f, 3.9f, {.31f, .23f, .18f}},
                                {-16, 3, 4.1f, 4.0f, 3.5f, {.27f, .32f, .23f}},
                                {15, 1, 4.3f, 4.0f, 3.8f, {.22f, .30f, .29f}},
                                {8, -18, 4.7f, 4.4f, 4.0f, {.22f, .28f, .24f}},
                                {-13, -17, 4.5f, 4.3f, 4.3f, {.28f, .24f, .20f}}};

        bool NearHouse(float x, float z, float pad)
        {
            for (const auto& h : Houses)
            {
                if (std::abs(x - h.x) < h.w * .5f + pad && std::abs(z - h.z) < h.d * .5f + pad)
                {
                    return true;
                }
            }

            return false;
        }

        bool Path(float x, float z)
        {
            return std::abs(x) < 1.7f || std::abs(z + 1) < 1.6f ||
                   (z < -3 && z > -7 && x > -12 && x < 10);
        }

        void Cone(Geometry& g, V3 c, float r, float height, V3 color, int sides = 7, float mat = 7)
        {
            for (int i = 0; i < sides; ++i)
            {
                float a = i * 2 * Pi / sides, b = (i + 1) * 2 * Pi / sides;
                Triangle(g,
                         {c.x + std::cos(a) * r, c.y, c.z + std::sin(a) * r},
                         {c.x, c.y + height, c.z},
                         {c.x + std::cos(b) * r, c.y, c.z + std::sin(b) * r},
                         color,
                         mat);
            }
        }

        void Tree(Geometry& g, float x, float z, float size, uint32_t& rng)
        {
            float y = Ground(x, z);
            Box(g,
                {x - .13f * size, y, z - .13f * size},
                {.26f * size, 2.1f * size, .26f * size},
                {.23f, .18f, .12f},
                4);

            for (int tier = 0; tier < 4; ++tier)
            {
                float tone = .85f + Rand(rng) * .3f;
                Cone(g,
                     {x, y + (1 + tier * .68f) * size, z},
                     (1.45f - tier * .27f) * size,
                     (2.1f - tier * .2f) * size,
                     V3{.17f, .27f, .16f} * tone,
                     8);
            }
        }

        void Building(Geometry& g, const House& h)
        {
            float x = h.x - h.w / 2, z = h.z - h.d / 2, y = Ground(h.x, h.z);
            const V3 wood{.19f, .13f, .09f}, plaster{.66f, .59f, .43f}, stone{.37f, .39f, .32f};
            Box(g, {x, y, z}, {h.w, .65f, h.d}, stone, 2);
            Box(g,
                {x + .06f, y + .65f, z + .06f},
                {h.w - .12f, h.h - .65f, h.d - .12f},
                plaster,
                0);

            for (int i = 0; i <= 4; ++i)
            {
                const float xx = x + h.w * i / 4;
                Box(g, {xx - .09f, y + .6f, z - .03f}, {.18f, h.h - .5f, .18f}, wood, 4);
                Box(g, {xx - .09f, y + .6f, z + h.d - .15f}, {.18f, h.h - .5f, .18f}, wood, 4);
            }

            for (int i = 0; i < 3; ++i)
            {
                float zz = z + h.d * i / 2;
                Box(g, {x - .03f, y + .6f, zz - .07f}, {.16f, h.h - .5f, .16f}, wood, 4);
                Box(g, {x + h.w - .13f, y + .6f, zz - .07f}, {.16f, h.h - .5f, .16f}, wood, 4);
            }

            for (float yy : {y + .7f, y + 2.3f, y + h.h - .12f})
            {
                Box(g, {x - .08f, yy, z - .08f}, {h.w + .16f, .18f, h.d + .16f}, wood, 4);
            }

            const float e = y + h.h, r = e + 2.25f;
            Quad(g,
                 {x - .4f, e, z - .45f},
                 {x - .4f, e, z + h.d + .45f},
                 {h.x, r, z + h.d + .45f},
                 {h.x, r, z - .45f},
                 h.roof,
                 3);
            Quad(g,
                 {h.x, r, z - .45f},
                 {h.x, r, z + h.d + .45f},
                 {x + h.w + .4f, e, z + h.d + .45f},
                 {x + h.w + .4f, e, z - .45f},
                 h.roof,
                 3);
            Triangle(g, {x, e, z + h.d}, {h.x, r, z + h.d}, {x + h.w, e, z + h.d}, plaster, 0);
            Triangle(g, {x + h.w, e, z}, {h.x, r, z}, {x, e, z}, plaster, 0);
            Box(g, {h.x - .09f, e, z + h.d - .02f}, {.18f, 2.25f, .15f}, wood, 4);
            Box(g, {x - .45f, e - .1f, z - .5f}, {.18f, .2f, h.d + 1}, wood, 4);
            Box(g, {x + h.w + .26f, e - .1f, z - .5f}, {.18f, .2f, h.d + 1}, wood, 4);
            Box(g, {h.x - .10f, r - .07f, z - .48f}, {.2f, .2f, h.d + .96f}, wood, 4);
            Box(g, {x + .7f, e - .4f, z + .8f}, {.7f, 2.7f, .7f}, stone, 2);
            Box(g, {x + .61f, e + 2.25f, z + .71f}, {.88f, .2f, .88f}, stone * .8f, 2);
            // Door and warm, recessed windowpanes are actual facade geometry.
            Box(g, {h.x - .5f, y + .08f, z + h.d + .015f}, {1, 1.95f, .12f}, wood, 4);
            Box(g, {h.x + .26f, y + 1, z + h.d + .15f}, {.09f, .09f, .06f}, {.8f, .57f, .18f}, 6);

            for (float wx : {x + .55f, x + h.w - 1.35f})
            {
                Box(g, {wx - .13f, y + 1.04f, z + h.d + .015f}, {1.06f, 1.4f, .18f}, wood, 4);
                Box(g, {wx, y + 1.17f, z + h.d + .21f}, {.8f, 1.1f, .025f}, {1, .57f, .19f}, 6);
                Box(g, {wx + .36f, y + 1.13f, z + h.d + .25f}, {.07f, 1.2f, .04f}, wood, 4);
                Box(g, {wx, y + 1.65f, z + h.d + .25f}, {.8f, .08f, .04f}, wood, 4);
                Box(g, {wx - .15f, y + .85f, z + h.d + .2f}, {1.1f, .24f, .48f}, wood, 4);

                for (int j = 0; j < 5; ++j)
                {
                    Cone(g,
                         {wx + j * .18f, y + 1.1f, z + h.d + .42f},
                         .16f,
                         .28f,
                         {.33f, .40f, .22f},
                         5);
                }
            }

            for (int s = 0; s < 3; ++s)
            {
                Box(g,
                    {h.x - .65f, y + s * .10f, z + h.d + .65f - s * .19f},
                    {1.3f, .13f, .24f},
                    stone,
                    2);
            }
        }

        void Lantern(Geometry& g, float x, float z)
        {
            float y = Ground(x, z);
            Box(g, {x - .08f, y, z - .08f}, {.16f, 2.65f, .16f}, {.13f, .13f, .10f}, 4);
            Box(g, {x - .30f, y + 2.55f, z - .29f}, {.60f, .15f, .58f}, {.15f, .14f, .10f});
            Box(g, {x - .21f, y + 2.7f, z - .20f}, {.42f, .55f, .4f}, {1, .60f, .23f}, 6);
            Cone(g, {x, y + 3.25f, z}, .45f, .34f, {.18f, .2f, .15f}, 4, 0);
        }

        void Bridge(Geometry& g)
        {
            const V3 stone{.43f, .43f, .35f}, wood{.28f, .21f, .13f};

            for (int i = 0; i < 24; ++i)
            {
                float z = 4.5f + i * .30f;
                Box(g, {-1.55f, Ground(0, z) - .14f, z}, {3.1f, .16f, .28f}, wood, 4);
            }

            for (float x : {-1.6f, 1.6f})
            {
                for (int i = 0; i < 8; ++i)
                {
                    float z = 4.65f + i * .95f, y = Ground(0, z);
                    Box(g, {x - .10f, y, z - .1f}, {.2f, 1.0f, .2f}, wood, 4);
                }

                for (int i = 0; i < 24; ++i)
                {
                    float z = 4.5f + i * .3f;
                    Box(g, {x - .07f, Ground(0, z) + .78f, z}, {.14f, .13f, .33f}, wood, 4);
                }

                Box(g, {x - .25f, -.75f, 6.0f}, {.5f, 1.6f, .8f}, stone, 2);
                Box(g, {x - .25f, -.75f, 9.2f}, {.5f, 1.6f, .8f}, stone, 2);
            }
        }
    } // namespace

    float Ground(float x, float z)
    {
        if (std::abs(z - 8) < 3.6f && std::abs(x) < 1.65f)
        {
            return std::min(.70f, (3.6f - std::abs(z - 8)) * .5f);
        }

        if (std::abs(z - 8) < 2.25f)
        {
            return -.8f;
        }

        float outside = std::clamp((std::max(std::abs(x), std::abs(z)) - 20) / 18, 0.f, 1.f);

        return outside * (.7f + std::sin(x * .14f) * std::cos(z * .11f) * 1.2f);
    }

    bool Walkable(float x, float z)
    {
        if (std::abs(z - 8) < 2.5f && std::abs(x) > 1.30f)
        {
            return false;
        }

        if (std::abs(z - 8) < 3.5f && std::abs(x) > 1.30f && std::abs(x) < 1.95f)
        {
            return false;
        }

        if (NearHouse(x, z, .30f))
        {
            return false;
        }

        if (x > 3.55f && x < 6.6f && z > .65f && z < 1.48f)
        {
            return false;
        }

        if (x > -6.4f && x < -3.6f && z > -3.5f && z < -2.3f)
        {
            return false;
        }

        const V3 lamps[] = {{2.5f, 0, 3.1f}, {3, 0, -4}, {10, 0, -2}, {-4, 0, -1}};

        for (auto p : lamps)
        {
            if ((x - p.x) * (x - p.x) + (z - p.z) * (z - p.z) < .37f * .37f)
            {
                return false;
            }
        }

        return true;
    }

    int Direction(float dx, float dz)
    {
        return (int(std::floor(std::atan2(dx, dz) / (Pi / 4) + .5f)) + 8) % 8;
    }

    ChunkData BuildChunk(int cx, int cz)
    {
        ChunkData result;
        Geometry& g = result.vertices;
        g.reserve(45000);
        uint32_t rng = Hash(cx, cz, 149);
        float ox = float(cx * ChunkSize), oz = float(cz * ChunkSize);

        for (int iz = 0; iz < ChunkSize; ++iz)
        {
            for (int ix = 0; ix < ChunkSize; ++ix)
            {
                float x = ox + ix, z = oz + iz, t = .92f + Rand(rng) * .13f;
                MeshSection tile(result, "Terrain / water", {x, 0, z});
                bool path = Path(x + .5f, z + .5f);
                V3 color = path ? V3{.43f, .43f, .35f} : V3{.26f, .33f, .18f};
                auto height = [](float xx, float zz)
                {
                    if (std::abs(zz - 8) < 2.25f)
                    {
                        return -.8f;
                    }

                    return Ground(xx, zz);
                };
                Quad(g,
                     {x, height(x, z), z},
                     {x, height(x, z + 1), z + 1},
                     {x + 1, height(x + 1, z + 1), z + 1},
                     {x + 1, height(x + 1, z), z},
                     color * t,
                     path ? 2.f : 1.f);

                if (std::abs(z + .5f - 8) < 2.5f)
                {
                    Quad(g,
                         {x, -.31f, z},
                         {x, -.31f, z + 1},
                         {x + 1, -.31f, z + 1},
                         {x + 1, -.31f, z},
                         {.16f, .34f, .32f},
                         5);
                }
            }
        }

        for (int i = 0; i < 280; ++i)
        {
            float x = ox + Rand(rng) * 16, z = oz + Rand(rng) * 16;

            if (Path(x, z) || NearHouse(x, z, .55f) || std::abs(z - 8) < 2.65f)
            {
                continue;
            }

            MeshSection grass(result, "Grass patch", {x, Ground(x, z), z});
            float y = Ground(x, z), s = .15f + Rand(rng) * .34f;
            V3 color{.29f + Rand(rng) * .13f, .37f + Rand(rng) * .12f, .17f};

            for (int blade = 0; blade < 3; ++blade)
            {
                float a = blade * Pi / 3;
                V3 d{std::cos(a) * .08f, 0, std::sin(a) * .08f};
                Triangle(
                    g, V3{x, y, z} - d, {x + .06f, y + s, z + .03f}, V3{x, y, z} + d, color, 7);
            }

            if (i % 17 == 0)
            {
                Cone(g, {x, y + s * .8f, z}, .07f, .11f, {.70f, .58f, .33f}, 5, 0);
            }
        }

        for (int i = 0; i < 11; ++i)
        {
            float x = ox + Rand(rng) * 16, z = oz + Rand(rng) * 16, size = .8f + Rand(rng) * .9f;

            if (Path(x, z) || NearHouse(x, z, 2) || std::abs(z - 8) < 3 ||
                (std::abs(x) < 5 && std::abs(z) < 14))
            {
                continue;
            }

            MeshSection tree(result, "Tree", {x, Ground(x, z), z});
            Tree(g, x, z, size, rng);
            result.obstacles.push_back({x, z, .20f * size});
        }

        for (int i = 0; i < 12; ++i)
        {
            float x = ox + Rand(rng) * 16, z = oz + Rand(rng) * 16;

            if (Path(x, z) || NearHouse(x, z, .5f) || std::abs(z - 8) < 2.6f)
            {
                continue;
            }

            MeshSection rock(result, "Rock", {x, Ground(x, z), z});
            // Name each draw so its random sequence is independent of argument evaluation order.
            float radius = .15f + Rand(rng) * .4f, height = .2f + Rand(rng) * .3f;
            Cone(g, {x, Ground(x, z), z}, radius, height, {.37f, .40f, .32f}, 6, 2);
            result.obstacles.push_back({x, z, radius * .8f});
        }

        for (const auto& h : Houses)
        {
            if (int(std::floor(h.x / 16)) == cx && int(std::floor(h.z / 16)) == cz)
            {
                MeshSection house(result, "House", {h.x, Ground(h.x, h.z), h.z});
                Building(g, h);
            }
        }

        if (cx == 0 && cz == 0)
        {
            {
                MeshSection bridge(result, "Bridge", {0, 0, 8});
                Bridge(g);
            }
            {
                MeshSection lamp(result, "Lantern", {2.5f, 0, 3.1f});
                Lantern(g, 2.5f, 3.1f);
            }
            {
                MeshSection lamp(result, "Lantern", {3, 0, -4});
                Lantern(g, 3, -4);
            }
            {
                MeshSection lamp(result, "Lantern", {10, 0, -2});
                Lantern(g, 10, -2);
            }
            MeshSection board(result, "Noticeboard", {5, 0, 1});
            // Village noticeboard.
            Box(g, {4, 0, 1}, {.15f, 2.1f, .15f}, {.23f, .17f, .10f}, 4);
            Box(g, {6, 0, 1}, {.15f, 2.1f, .15f}, {.23f, .17f, .10f}, 4);
            Box(g, {3.85f, .9f, .98f}, {2.45f, 1.2f, .18f}, {.23f, .17f, .10f}, 4);
            Box(g, {4.10f, 1.15f, 1.17f}, {.62f, .70f, .02f}, {.77f, .70f, .48f});
            Box(g, {4.95f, 1.27f, 1.17f}, {.85f, .52f, .02f}, {.68f, .61f, .40f});
        }

        if (cx == -1 && cz == -1)
        {
            {
                MeshSection lamp(result, "Lantern", {-4, 0, -1});
                Lantern(g, -4, -1);
            }

            MeshSection furniture(result, "Bench and stones", {-5, 0, -3});
            for (int i = 0; i < 5; ++i)
            {
                Box(g, {-5.8f + i * .5f, 0, -1.9f}, {.36f, .40f, .42f}, {.38f, .37f, .30f}, 2);
            }

            Box(g, {-6.1f, .48f, -3.2f}, {2.2f, .15f, .6f}, {.30f, .22f, .13f}, 4);
            Box(g, {-5.9f, 0, -3.1f}, {.18f, .6f, .4f}, {.22f, .17f, .10f}, 4);
            Box(g, {-4.3f, 0, -3.1f}, {.18f, .6f, .4f}, {.22f, .17f, .10f}, 4);
        }

        return result;
    }
} // namespace proto
