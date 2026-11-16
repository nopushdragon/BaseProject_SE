#pragma once
#include "FarmingMap.h"
#include "SceneGraph.h"
#include "GameActors.h"
#include "PerformanceMetrics.h"

namespace proto
{
    class GameplayWorld
    {
    public:

        GameplayWorld(uint32_t seed, std::shared_ptr<SceneGraph> graph);
        virtual ~GameplayWorld();
        GameplayWorld(const GameplayWorld&) = delete;
        GameplayWorld& operator=(const GameplayWorld&) = delete;
        virtual void Update(float dt, float dx, float dz, const std::function<bool(V3)>& loaded);
        void MovePlayer(float dt, float dx, float dz, const std::function<bool(V3)>& loaded);

        virtual bool HitAdventurer(ActorId id, float damage, ActorId source)
        {
            return false;
        }

        virtual void HitPlayer(float damage, ActorId source)
        {
            Hurt(damage);
        }

        virtual bool CanHit(ActorId source, const Actor& target) const;
        void ApplyCombatHit(Actor& target, float damage, ActorId source);
        void ToggleAutoFire();
        PlayerActor& Player();
        const PlayerActor& Player() const;

        ActorId Root() const
        {
            return root;
        }

        float Damage() const;
        float ShotInterval() const;
        float MaxHp() const;
        float MagnetRange() const;
        float MoveSpeed() const;
        int NextXp() const;
        const EnemyActor* Boss() const;

        ActorView<EnemyActor> Enemies() const
        {
            return scene->Query<EnemyActor>(root);
        }

        ActorView<LootActor> Loot() const
        {
            return scene->Query<LootActor>(root);
        }

        ActorView<ProjectileActor> Projectiles() const
        {
            return scene->Query<ProjectileActor>(root);
        }

        std::shared_ptr<SceneGraph> scene;
        std::shared_ptr<const FarmingMap> map;
        SimulationMetrics performance;
        int kills = 0, souls = 0, heals = 0;
        float elapsed = 0;
        bool cleared = false;
        std::string notice = "Stay near a shade. Your lantern fires automatically.";
        float noticeTime = 7;
        static constexpr float Range = PlayerActor::Range;
        static constexpr int BossRequirement = 12;

    protected:

        void ResetWorld(uint32_t seed);
        virtual void UpdateScenario(float dt) = 0;
        void GainXp(int amount);
        void Hurt(float amount);
        virtual void Defeat(EnemyActor& enemy);

        virtual void DefeatBy(EnemyActor& enemy, ActorId source)
        {
            Defeat(enemy);
        }

        void Spawn(bool boss = false);
        void Collect(float dt);
        EnemyActor* Target();
        void UpdateProjectiles(float dt);
        void BeginWeaponAttack(WeaponAction& action,
                               const Inventory& inventory,
                               V3 direction,
                               float damage,
                               float tempo = 1);
        void AdvanceWeaponAttack(Actor& owner, WeaponAction& action, float dt);
        void UpdateEnemies(float dt);
        ActorId root = 0, playerId = 0;
        uint32_t random = 1;
        int nextId = 1;
        float shotTimer = 0, flowTimer = 0;
        std::vector<int> flow, flowVisited;
        std::shared_ptr<const FarmingMap> flowMap;
    };
} // namespace proto
