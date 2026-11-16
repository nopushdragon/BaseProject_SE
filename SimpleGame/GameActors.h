#pragma once
#include "Actor.h"
#include <functional>
#include "BehaviorTree.h"
#include "ItemSystem.h"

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

    void EmitPaperDoll(
        RenderInstances& output, const Inventory& inventory, int facing, int pose, V3 tint);

    struct WeaponAction
    {
        const ItemSpec* profile = nullptr;
        V3 direction;
        float time = 0, duration = 0, eventTime = 0, damage = 0;
        bool active = false, emitted = false;
    };

    const ItemSpec& EquippedWeapon(const Inventory& inventory);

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
        Inventory inventory;
        WeaponAction weaponAction;
        bool paperDoll = false, sprintHeld = false, attacking = false, dashRequested = false;
        bool sprinting = false, exhausted = false;
        V3 aim{0, 0, -1}, moveDirection{0, 0, -1}, dashDirection;
        float stamina = 100, staminaDelay = 0, dashTime = 0, dashCooldown = 0;

        float MaxStamina() const
        {
            return 100 + Stats(inventory).stamina;
        }

        float Armor() const
        {
            return Stats(inventory).armor;
        }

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
        int region = 0;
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
        float deathTime = 0, attackAnimationTime = -1, attackAnimationRate = 1;
        V3 strikePosition;
        ActorId strikeTarget = 0, chaseTarget = 0;
        float targetRefresh = 0;
        bool aggressive = false;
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
        float speed = 14;
        int visualKind = 0;
        ActorId target;
        ActorId owner = 0;
        void Gather(RenderInstances& output, const FrameContext& context) const override;
    };
    enum class LootKind
    {
        Soul,
        Health,
        Weapon,
        Equipment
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
        float pickupDelay = 0;
        void Gather(RenderInstances& output, const FrameContext& context) const override;
    };
} // namespace proto
