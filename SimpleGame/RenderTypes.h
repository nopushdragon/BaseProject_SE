#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace proto
{
    constexpr float Pi = 3.14159265359f;

    struct V3
    {
        float x = 0, y = 0, z = 0;
        V3() = default;

        V3(float a, float b, float c) : x(a), y(b), z(c)
        {
        }

        V3 operator+(V3 b) const
        {
            return {x + b.x, y + b.y, z + b.z};
        }

        V3 operator-(V3 b) const
        {
            return {x - b.x, y - b.y, z - b.z};
        }

        V3 operator*(float s) const
        {
            return {x * s, y * s, z * s};
        }
    };

    inline float Dot(V3 a, V3 b)
    {
        return a.x * b.x + a.y * b.y + a.z * b.z;
    }

    inline V3 Cross(V3 a, V3 b)
    {
        return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
    }

    inline V3 Unit(V3 a)
    {
        const float n = std::sqrt(Dot(a, a));

        return n > 0.00001f ? a * (1 / n) : V3{};
    }

    struct M4
    {
        float v[16] = {};
    };

    inline M4 Multiply(const M4& a, const M4& b)
    {
        M4 r;

        for (int c = 0; c < 4; ++c)
        {
            for (int row = 0; row < 4; ++row)
            {
                for (int k = 0; k < 4; ++k)
                {
                    r.v[c * 4 + row] += a.v[k * 4 + row] * b.v[c * 4 + k];
                }
            }
        }

        return r;
    }

    inline M4 Ortho(float l, float r, float b, float t, float n, float f)
    {
        M4 m;
        m.v[0] = 2 / (r - l);
        m.v[5] = 2 / (t - b);
        m.v[10] = -2 / (f - n);
        m.v[15] = 1;
        m.v[12] = -(r + l) / (r - l);
        m.v[13] = -(t + b) / (t - b);
        m.v[14] = -(f + n) / (f - n);

        return m;
    }

    inline M4 LookAt(V3 eye, V3 at)
    {
        const V3 f = Unit(at - eye), s = Unit(Cross(f, {0, 1, 0})), u = Cross(s, f);
        M4 m;
        m.v[0] = s.x;
        m.v[4] = s.y;
        m.v[8] = s.z;
        m.v[1] = u.x;
        m.v[5] = u.y;
        m.v[9] = u.z;
        m.v[2] = -f.x;
        m.v[6] = -f.y;
        m.v[10] = -f.z;
        m.v[15] = 1;
        m.v[12] = -Dot(s, eye);
        m.v[13] = -Dot(u, eye);
        m.v[14] = Dot(f, eye);

        return m;
    }

    struct Vertex
    {
        V3 p, n, color;
        float u = 0, v = 0, material = 0;
    };

    using Geometry = std::vector<Vertex>;

    inline void Triangle(Geometry& g, V3 a, V3 b, V3 c, V3 color, float material)
    {
        const V3 n = Unit(Cross(b - a, c - a));
        g.push_back({a, n, color, 0, 0, material});
        g.push_back({b, n, color, 1, 0, material});
        g.push_back({c, n, color, 1, 1, material});
    }

    inline void Quad(Geometry& g, V3 a, V3 b, V3 c, V3 d, V3 color, float material)
    {
        Triangle(g, a, b, c, color, material);
        Triangle(g, a, c, d, color, material);
    }

    inline void Box(Geometry& g, V3 p, V3 s, V3 color, float mat = 0)
    {
        float x = p.x, y = p.y, z = p.z, X = x + s.x, Y = y + s.y, Z = z + s.z;
        Quad(g, {x, y, Z}, {X, y, Z}, {X, Y, Z}, {x, Y, Z}, color, mat);
        Quad(g, {X, y, z}, {x, y, z}, {x, Y, z}, {X, Y, z}, color, mat);
        Quad(g, {x, y, z}, {x, y, Z}, {x, Y, Z}, {x, Y, z}, color, mat);
        Quad(g, {X, y, Z}, {X, y, z}, {X, Y, z}, {X, Y, Z}, color, mat);
        Quad(g, {x, Y, Z}, {X, Y, Z}, {X, Y, z}, {x, Y, z}, color, mat);
        Quad(g, {x, y, z}, {X, y, z}, {X, y, Z}, {x, y, Z}, color, mat);
    }

    inline uint32_t Hash(int x, int z, uint32_t salt = 0)
    {
        uint32_t h = uint32_t(x) * 374761393u + uint32_t(z) * 668265263u + salt * 2246822519u;
        h = (h ^ (h >> 13)) * 1274126177u;

        return h ^ (h >> 16);
    }

    inline float Rand(uint32_t& s)
    {
        s = s * 1664525u + 1013904223u;

        return float((s >> 8) & 0xffffff) / 16777216.f;
    }
} // namespace proto
