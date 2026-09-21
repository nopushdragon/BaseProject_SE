#pragma once

#include "World.h"
#include <array>
#include <functional>
#include <memory>
#include <string>

namespace proto
{
    struct FarmingMap
    {
        static constexpr int Size = 41;
        static constexpr float CellSize = 2.f;
        uint32_t seed = 1;
        std::array<unsigned char, Size * Size> blocked{};
        V3 start{0, 0, 28};
        V3 bossRoom{0, 0, -28};

        explicit FarmingMap(uint32_t seedValue);
        int Cell(float x, float z) const;
        V3 Center(int cell) const;
        bool Open(int x, int z) const;
        bool CanStand(V3 position, float radius = .32f) const;
        bool LineOfSight(V3 from, V3 to, float radius = .08f) const;
        std::array<int, Size * Size> Distances(V3 from) const;
        bool Connected() const;
        ChunkData Build(int cx, int cz) const;
    };

    struct FarmEnemy
    {
        int id = 0;
        V3 position;
        float hp = 24, maxHp = 24;
        float cooldown = 0, windup = 0, flash = 0;
        V3 strikePosition;
        int facing = 0;
        bool boss = false;
    };

    struct FarmProjectile
    {
        V3 position, direction;
        float remaining = 10, damage = 12;
        int target = 0;
    };

    enum class LootKind
    {
        Soul,
        Health,
        Weapon
    };

    struct FarmLoot
    {
        V3 position;
        LootKind kind = LootKind::Soul;
        int value = 6;
    };

    class LevelOne
    {
    public:

        explicit LevelOne(uint32_t seed);
        void Update(float dt, float dx, float dz, const std::function<bool(V3)>& loaded);
        void ToggleAutoFire();
        float Damage() const;
        float ShotInterval() const;
        float MaxHp() const;
        float MagnetRange() const;
        float MoveSpeed() const;
        int NextXp() const;
        const FarmEnemy* Boss() const;
        static bool SelfTest();
        proto::V3 VerificationInput() const;

        std::shared_ptr<const FarmingMap> map;
        V3 position;
        std::vector<FarmEnemy> enemies;
        std::vector<FarmProjectile> projectiles;
        std::vector<FarmLoot> loot;
        int level = 1, xp = 0, weapon = 0, kills = 0, souls = 0, heals = 0;
        int facing = 4, shotsFired = 0;
        float hp = 100, elapsed = 0, invulnerable = 0, shotVisual = 0;
        bool moving = false, autoFire = true, dead = false, cleared = false;
        std::string notice = "Stay near a shade. Your lantern fires automatically.";
        float noticeTime = 7;
        static constexpr float Range = 10.f;
        static constexpr int BossRequirement = 12;

    private:

        uint32_t random = 1;
        int nextId = 1;
        float shotTimer = 0, spawnTimer = 5, flowTimer = 0;
        bool bossSummoned = false;
        std::array<int, FarmingMap::Size * FarmingMap::Size> flow{};
        void GainXp(int amount);
        void Hurt(float amount);
        void Defeat(FarmEnemy& enemy);
        void Spawn(bool boss = false);
        void Collect(float dt);
        FarmEnemy* Target();
    };
} // namespace proto
