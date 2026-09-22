#include "stdafx.h"
#include "Actor.h"
#include "SceneGraph.h"
#include "SpriteAtlas.h"
#include <stdexcept>

namespace proto
{
    Actor::Actor(std::string value) : name(std::move(value))
    {
    }

    M4 IdentityMatrix()
    {
        M4 m;
        m.v[0] = m.v[5] = m.v[10] = m.v[15] = 1;
        return m;
    }

    M4 LocalMatrix(const Actor& actor)
    {
        M4 m = IdentityMatrix();
        float c = std::cos(actor.rotationY), s = std::sin(actor.rotationY);
        m.v[0] = c * actor.scale.x;
        m.v[2] = -s * actor.scale.x;
        m.v[5] = actor.scale.y;
        m.v[8] = s * actor.scale.z;
        m.v[10] = c * actor.scale.z;
        m.v[12] = actor.position.x;
        m.v[13] = actor.position.y;
        m.v[14] = actor.position.z;
        return m;
    }

    V3 TransformPoint(const M4& m, V3 p)
    {
        return {m.v[0] * p.x + m.v[4] * p.y + m.v[8] * p.z + m.v[12],
                m.v[1] * p.x + m.v[5] * p.y + m.v[9] * p.z + m.v[13],
                m.v[2] * p.x + m.v[6] * p.y + m.v[10] * p.z + m.v[14]};
    }

    M4 InverseAffine(const M4& m)
    {
        V3 a{m.v[0], m.v[1], m.v[2]}, b{m.v[4], m.v[5], m.v[6]}, c{m.v[8], m.v[9], m.v[10]};
        float det = Dot(a, Cross(b, c));
        if (std::abs(det) < .000001f)
        {
            throw std::runtime_error("Actor transform is singular");
        }
        V3 x = Cross(b, c) * (1 / det), y = Cross(c, a) * (1 / det), z = Cross(a, b) * (1 / det);
        M4 r = IdentityMatrix();
        r.v[0] = x.x;
        r.v[4] = x.y;
        r.v[8] = x.z;
        r.v[1] = y.x;
        r.v[5] = y.y;
        r.v[9] = y.z;
        r.v[2] = z.x;
        r.v[6] = z.y;
        r.v[10] = z.z;
        V3 p{m.v[12], m.v[13], m.v[14]};
        r.v[12] = -Dot(x, p);
        r.v[13] = -Dot(y, p);
        r.v[14] = -Dot(z, p);
        return r;
    }

    M4 Actor::WorldMatrix() const
    {
        return scene ? scene->WorldMatrix(id) : LocalMatrix(*this);
    }

    V3 Actor::WorldPosition() const
    {
        return TransformPoint(WorldMatrix(), {});
    }

    void Actor::SetWorldPosition(V3 value)
    {
        position = scene && parent
                       ? TransformPoint(InverseAffine(scene->WorldMatrix(parent)), value)
                       : value;
    }

    void SpriteGeometry(
        Geometry& output, V3 p, int dir, int row, V3 tint, float scale, float material)
    {
        float u0 = (dir * 32 + .5f) / 256, u1 = (dir * 32 + 31.5f) / 256;
        float v0 = (row * 48 + .5f) / float(SpriteHeight * SpriteRows),
              v1 = (row * 48 + 47.5f) / float(SpriteHeight * SpriteRows);
        float w = .86f * scale, h = 2.65f * scale, base = p.y - .28f * scale;
        Vertex a{{p.x - w, base, p.z}, {0, 0, 1}, tint, u0, v1, material};
        Vertex b{{p.x + w, base, p.z}, {0, 0, 1}, tint, u1, v1, material};
        Vertex c{{p.x + w, base + h, p.z}, {0, 0, 1}, tint, u1, v0, material};
        Vertex d{{p.x - w, base + h, p.z}, {0, 0, 1}, tint, u0, v0, material};
        output.insert(output.end(), {a, b, c, a, c, d});
    }

    void RingGeometry(Geometry& output, V3 p, float radius, V3 color, float thickness)
    {
        p.y += .045f;
        for (int i = 0; i < 96; i++)
        {
            float a = i * 2 * Pi / 96, b = (i + 1) * 2 * Pi / 96;
            V3 A{std::cos(a), 0, std::sin(a)}, B{std::cos(b), 0, std::sin(b)};
            float inner = std::max(0.f, radius - thickness);
            Quad(output, p + A * radius, p + B * radius, p + B * inner, p + A * inner, color, 6);
        }
    }

    void SpriteActor::Gather(Geometry& output, const FrameContext&) const
    {
        SpriteGeometry(output, {}, facing, frame, tint, spriteScale, material);
    }
} // namespace proto
