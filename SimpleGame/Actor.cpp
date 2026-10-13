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
        return pendingDestroy ? IdentityMatrix()
               : scene        ? scene->ResolveWorld(this)
                              : LocalMatrix(*this);
    }

    V3 Actor::WorldPosition() const
    {
        if (pendingDestroy)
        {
            return {};
        }
        if (!scene)
        {
            return position;
        }
        const auto& world = scene->ResolveWorld(this);
        return {world.v[12], world.v[13], world.v[14]};
    }

    uint64_t Actor::WorldVersion() const
    {
        if (!scene || pendingDestroy)
        {
            return 0;
        }
        scene->ResolveWorld(this);
        return transformVersion;
    }

    bool Actor::IsVisible() const
    {
        for (const Actor* node = this; node; node = node->parentActor)
        {
            if (node->pendingDestroy || !node->active || !node->visible)
            {
                return false;
            }
        }
        return true;
    }

    void Actor::SetWorldPosition(V3 value)
    {
        position = scene && parent
                       ? TransformPoint(InverseAffine(scene->ResolveWorld(parentActor)), value)
                       : value;
    }

    void EmitSpriteInstance(
        RenderInstances& output, V3 p, int dir, int row, V3 tint, float scale, float material)
    {
        int column = (row / SpriteRows) * 8 + dir;
        row %= SpriteRows;
        float u0 = (column * SpriteWidth + .5f) / float(SpriteWidth * SpriteColumns),
              u1 = ((column + 1) * SpriteWidth - .5f) / float(SpriteWidth * SpriteColumns);
        float v0 = (row * SpriteHeight + .5f) / float(SpriteHeight * SpriteRows),
              v1 = ((row + 1) * SpriteHeight - .5f) / float(SpriteHeight * SpriteRows);
        RenderInstance instance;
        instance.model = IdentityMatrix();
        instance.model.v[0] = instance.model.v[5] = instance.model.v[10] = scale;
        instance.model.v[12] = p.x;
        instance.model.v[13] = p.y;
        instance.model.v[14] = p.z;
        instance.color = tint;
        instance.uv[0] = u0;
        instance.uv[1] = v0;
        instance.uv[2] = u1;
        instance.uv[3] = v1;
        instance.parameters[0] = material;
        output.push_back(instance);
    }

    void EmitRingInstance(RenderInstances& output, V3 p, float radius, V3 color, float thickness)
    {
        RenderInstance instance;
        instance.model = IdentityMatrix();
        instance.model.v[12] = p.x;
        instance.model.v[13] = p.y + .045f;
        instance.model.v[14] = p.z;
        instance.color = color;
        instance.parameters[0] = 6;
        instance.parameters[1] = radius;
        instance.parameters[2] = thickness;
        instance.parameters[3] = 1;
        output.push_back(instance);
    }

    void SpriteActor::Gather(RenderInstances& output, const FrameContext&) const
    {
        EmitSpriteInstance(output, {}, facing, frame, tint, spriteScale, material);
    }
} // namespace proto
