#include "stdafx.h"
#include "GameActors.h"
#include "World.h"

namespace proto
{
    void NpcActor::Animate(float clock, const std::function<bool(V3)>& canMove)
    {
        V3 p = home;
        BtContext context;
        context.walking = index == 1 || index == 4;
        bool walk = behavior.Tick(context) == BtAction::Patrol;
        facing = (index * 3) % 8;
        if (walk)
        {
            float t = clock * .4f + index;
            V3 candidate = p;
            if (index == 4)
            {
                candidate.z += std::sin(t) * 1.4f;
                facing = std::cos(t) > 0 ? 0 : 4;
            }
            else
            {
                candidate.x += std::sin(t) * 1.4f;
                facing = std::cos(t) > 0 ? 2 : 6;
            }
            if (canMove(candidate))
            {
                p = candidate;
            }
            else
            {
                walk = false;
            }
        }
        p.y = Ground(p.x, p.z);
        SetWorldPosition(p);
        tint = index % 2 ? V3{.84f, .99f, 1.06f} : V3{1.1f, .86f, .83f};
        spriteScale = .92f;
        frame = walk ? 2 + int(clock * 6 + index) % 4 : int(clock + index) % 2;
    }

    float PlayerActor::Damage() const
    {
        return 12.f + (level - 1) * 3.f + weapon * 5.f;
    }

    float PlayerActor::ShotInterval() const
    {
        return std::max(.22f, .78f * std::pow(.91f, float(level - 1)));
    }

    float PlayerActor::MaxHp() const
    {
        return 100.f + (level - 1) * 16.f;
    }

    float PlayerActor::MagnetRange() const
    {
        return std::min(7.f, 3.5f + (level - 1) * .18f);
    }

    float PlayerActor::MoveSpeed() const
    {
        return std::min(5.6f, 4.6f + (level - 1) * .05f);
    }

    int PlayerActor::NextXp() const
    {
        return 20 + (level - 1) * 12;
    }

    void PlayerActor::Gather(RenderInstances& output, const FrameContext& context) const
    {
        int row = moving ? 2 + int(walkTime * 9) % 4 : int(context.clock * 1.5f) % 2;
        if (shotVisual > 0)
        {
            row = 6 + std::min(3, int((.24f - shotVisual) / .06f));
        }
        if (invulnerable > .45f)
        {
            row = 10 + int(context.clock * 10) % 2;
        }
        if (dead)
        {
            row = 12 + std::min(3, int(deathTime / .22f));
        }
        EmitSpriteInstance(output,
                           {},
                           facing,
                           row,
                           invulnerable > 0 ? V3{1.35f, .85f, .8f} : V3{1.1f, 1.03f, .93f});
        if (context.showRange && !dead && !context.cleared)
        {
            EmitRingInstance(output, {}, Range, {.30f, .39f, .34f}, .035f);
            EmitRingInstance(output, {}, MagnetRange(), {.20f, .37f, .42f}, .025f);
        }
    }

    void EnemyActor::Gather(RenderInstances& output, const FrameContext& context) const
    {
        EmitSpriteInstance(output,
                           {},
                           facing,
                           (species >= 0
                                ? 140 + species * 6 +
                                      (windup > 0 ? 4 + int(context.clock * 8) % 2
                                       : moving   ? int(walkTime * 6 + spawnIndex) % 4
                                                  : 0)
                                : (boss ? 24 : 16) + int(context.clock * 6 + spawnIndex) % 4),
                           flash > 0 ? V3{1.8f, 1.5f, 1.3f} : V3{1.1f, 1.05f, 1.f},
                           boss ? 2.25f : 1.05f);
        if (windup > 0)
        {
            V3 local = TransformPoint(InverseAffine(WorldMatrix()), strikePosition);
            EmitRingInstance(output,
                             local,
                             species >= 0 ? attackRadius : (boss ? 3.6f : 1.5f),
                             {.9f, .17f, .10f},
                             .11f);
            EmitRingInstance(output,
                             local,
                             (species >= 0 ? attackRadius : (boss ? 3.6f : 1.5f)) *
                                 (1 - windup / (boss ? 1.1f : .48f)),
                             {.8f, .32f, .10f},
                             .08f);
        }
    }

    void ProjectileActor::Gather(RenderInstances& output, const FrameContext&) const
    {
        EmitSpriteInstance(output, {0, .8f, 0}, 0, 31, {1, 1, 1}, .27f, 9);
    }

    void LootActor::Gather(RenderInstances& output, const FrameContext& context) const
    {
        int row = kind == LootKind::Health ? 28 : kind == LootKind::Weapon ? 29 : 30;
        EmitSpriteInstance(output,
                           {0, .12f + std::sin(context.clock * 3 + WorldPosition().x) * .06f, 0},
                           0,
                           row,
                           {1, 1, 1},
                           .6f,
                           9);
    }
} // namespace proto
