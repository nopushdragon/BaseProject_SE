#include "stdafx.h"
#include "GameActors.h"
#include "World.h"
#include "SpriteAtlas.h"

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
        return (paperDoll ? 14.f : 12.f) + (level - 1) * (paperDoll ? 4.f : 3.f) + weapon * 5.f +
               Stats(inventory).damage;
    }

    float PlayerActor::ShotInterval() const
    {
        return std::max(.22f, (paperDoll ? .52f : .78f) * std::pow(.91f, float(level - 1)));
    }

    float PlayerActor::MaxHp() const
    {
        return (paperDoll ? 38.f : 100.f) + (level - 1) * (paperDoll ? 10.f : 16.f) +
               Stats(inventory).health;
    }

    float PlayerActor::MagnetRange() const
    {
        return std::min(7.f, 3.5f + (level - 1) * .18f);
    }

    float PlayerActor::MoveSpeed() const
    {
        return paperDoll ? std::min(11.f, 8.f + (level - 1) * .1f + Stats(inventory).speed)
                         : std::min(6.2f, 4.6f + (level - 1) * .05f + Stats(inventory).speed);
    }

    int PlayerActor::NextXp() const
    {
        return paperDoll ? 14 + (level - 1) * 9 : 20 + (level - 1) * 12;
    }

    void EmitPaperDoll(
        RenderInstances& output, const Inventory& inventory, int facing, int pose, V3 tint)
    {
        EmitSpriteInstance(output,
                           {},
                           facing,
                           (inventory.equipped[2] ? SpriteClothedBodyFirst : SpriteBodyFirst) +
                               pose,
                           tint);
        // Tiny camera-facing depth offsets avoid coplanar fighting; all layers share the same
        // batch.
        float depth = .006f;
        for (int slot : {2, 1, 3, 0})
        {
            if (int id = inventory.equipped[slot])
            {
                EmitSpriteInstance(output,
                                   {0, depth, depth},
                                   facing,
                                   SpriteGearFirst + ItemDatabase::Get().Find(id)->icon * 16 + pose,
                                   tint);
                depth += .006f;
            }
        }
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
        if (paperDoll)
        {
            EmitPaperDoll(output,
                          inventory,
                          facing,
                          row,
                          invulnerable > 0 ? V3{1.35f, .85f, .8f} : V3{1.1f, 1.03f, .93f});
        }
        else
        {
            EmitSpriteInstance(output,
                               {},
                               facing,
                               row,
                               invulnerable > 0 ? V3{1.35f, .85f, .8f} : V3{1.1f, 1.03f, .93f});
        }
        if (paperDoll && !dead)
        {
            EmitRingInstance(output, {}, .5f, {.25f, .75f, .85f}, .06f);
        }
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
        V3 color = visualKind == 3   ? V3{.48f, .72f, 1.3f}
                   : visualKind == 2 ? V3{1.1f, .8f, .45f}
                                     : V3{1, 1, 1};
        EmitSpriteInstance(output,
                           {0, .8f, 0},
                           Direction(direction.x, direction.z),
                           31,
                           color,
                           visualKind == 3 ? .82f : .62f,
                           16);
    }

    void LootActor::Gather(RenderInstances& output, const FrameContext& context) const
    {
        int row = kind == LootKind::Equipment
                      ? SpriteDropFirst + ItemDatabase::Get().Find(value)->icon
                  : kind == LootKind::Health ? 28
                  : kind == LootKind::Weapon ? 29
                                             : 30;
        EmitSpriteInstance(output,
                           {0, .12f + std::sin(context.clock * 3 + WorldPosition().x) * .06f, 0},
                           int(Id() % 8),
                           row,
                           {1, 1, 1},
                           .6f,
                           9);
    }
} // namespace proto
