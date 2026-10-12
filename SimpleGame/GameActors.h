#pragma once
#include "Actor.h"
#include <functional>
#include "BehaviorTree.h"

namespace proto
{
    class NpcActor : public SpriteActor
    {
    public:

        NpcActor(int index, V3 home) : SpriteActor("Villager"), index(index), home(home)
        {
        }

        BehaviorTree behavior{true};
        void Animate(float clock, const std::function<bool(V3)>& canMove);

    private:

        int index;
        V3 home;
    };

    class PlayerActor : public SpriteActor
    {
    public:

        PlayerActor() : SpriteActor("Player")
        {
            facing = 4;
        }

        int level = 1, xp = 0, weapon = 0, shotsFired = 0;
        float hp = 100, invulnerable = 0, shotVisual = 0, walkTime = 0, deathTime = 0;
        bool moving = false, autoFire = true, dead = false;
        static constexpr float Range = 10;
        float Damage() const;
        float ShotInterval() const;
        float MaxHp() const;
        float MagnetRange() const;
        float MoveSpeed() const;
        int NextXp() const;
        void Gather(RenderInstances& output, const FrameContext& context) const override;
    };

    class EnemyActor : public GeometryActor
    {
    public:

        EnemyActor(int index = 0,
                   V3 p = {},
                   float hp = 24,
                   float maximum = 24,
                   float cooldown = 0,
                   float windup = 0,
                   float flash = 0,
                   V3 strike = {},
                   int facing = 0,
                   bool boss = false)
            : GeometryActor(boss ? "Hollow Warden" : "Shade"), spawnIndex(index), hp(hp),
              maxHp(maximum), cooldown(cooldown), windup(windup), flash(flash),
              strikePosition(strike), facing(facing), boss(boss)
        {
            position = p;
        }

        BehaviorTree behavior;
        int species = -1;
        V3 home;
        float moveSpeed = 1.65f, attackRange = 1.3f, attackDamage = 9, attackRadius = 1.5f;
        V3 patrolTarget;
        float restTime = 1.f, facingHold = 0, walkTime = 0;
        uint32_t patrolVisit = 0;
        bool patrolActive = false, returningHome = false, alerted = false;
        bool moving = false, dormant = false;
        std::vector<V3> returnRoute;
        size_t returnWaypoint = 0;
        float routeRetry = 0;
        int spawnIndex;
        float hp, maxHp, cooldown, windup, flash;
        V3 strikePosition;
        int facing;
        bool boss;
        void Gather(RenderInstances& output, const FrameContext& context) const override;
    };

    class ProjectileActor : public GeometryActor
    {
    public:

        ProjectileActor(V3 p, V3 direction, float remaining, float damage, ActorId target)
            : GeometryActor("Lantern bolt"), direction(direction), remaining(remaining),
              damage(damage), target(target)
        {
            position = p;
        }

        V3 direction;
        float remaining, damage;
        ActorId target;
        void Gather(RenderInstances& output, const FrameContext& context) const override;
    };
    enum class LootKind
    {
        Soul,
        Health,
        Weapon
    };

    class LootActor : public GeometryActor
    {
    public:

        LootActor(V3 p, LootKind kind, int value) : GeometryActor("Loot"), kind(kind), value(value)
        {
            position = p;
        }

        LootKind kind;
        int value;
        void Gather(RenderInstances& output, const FrameContext& context) const override;
    };
} // namespace proto
