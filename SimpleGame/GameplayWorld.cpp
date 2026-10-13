#include "stdafx.h"
#include "GameplayWorld.h"

namespace proto
{
    namespace
    {
        float Distance(V3 a, V3 b)
        {
            return std::sqrt(Dot(a - b, a - b));
        }
    } // namespace

    float GameplayWorld::Damage() const
    {
        return Player().Damage();
    }

    float GameplayWorld::ShotInterval() const
    {
        return Player().ShotInterval();
    }

    float GameplayWorld::MaxHp() const
    {
        return Player().MaxHp();
    }

    float GameplayWorld::MagnetRange() const
    {
        return Player().MagnetRange();
    }

    float GameplayWorld::MoveSpeed() const
    {
        return Player().MoveSpeed();
    }

    int GameplayWorld::NextXp() const
    {
        return Player().NextXp();
    }

    void GameplayWorld::GainXp(int amount)
    {
        Player().xp += amount;
        while (Player().level < 20 && Player().xp >= NextXp())
        {
            Player().xp -= NextXp();
            ++Player().level;
            Player().hp = std::min(MaxHp(), Player().hp + 24);
            notice = "LEVEL UP: stronger bolts, faster firing, more health.";
            noticeTime = 4;
        }
        if (Player().level == 20)
        {
            Player().xp = std::min(Player().xp, NextXp());
        }
    }

    void GameplayWorld::Hurt(float amount)
    {
        if (Player().dashTime > 0 || Player().invulnerable > 0 || Player().dead || cleared)
        {
            return;
        }
        Player().hp = std::max(0.f, Player().hp - std::max(1.f, amount - Player().Armor() * .35f));
        Player().invulnerable = .70f;
        if (Player().hp <= 0)
        {
            Player().dead = true;
            notice = "Your lantern fades. R: retry this map / N: new map.";
            noticeTime = 1000;
            scene->DestroyAll<ProjectileActor>(root);
        }
    }

    void GameplayWorld::ToggleAutoFire()
    {
        Player().autoFire = !Player().autoFire;
    }

    const EnemyActor* GameplayWorld::Boss() const
    {
        auto enemies = scene->Query<EnemyActor>(root);
        for (const auto& e : enemies)
        {
            if (e.boss && e.hp > 0)
            {
                return &e;
            }
        }
        return nullptr;
    }

    void GameplayWorld::Spawn(bool boss)
    {
        auto enemies = scene->Query<EnemyActor>(root);
        if (boss)
        {
            scene->Spawn<EnemyActor>(
                root, nextId++, map->bossRoom, 420.f, 420.f, 1.5f, 0.f, 0.f, V3{}, 0, true);
            return;
        }
        if (enemies.size() >= 20)
        {
            return;
        }
        for (int attempt = 0; attempt < 250; attempt++)
        {
            float a = Rand(random) * Pi * 2, d = 8 + Rand(random) * 7;
            int cell = map->Cell(Player().WorldPosition().x + std::cos(a) * d,
                                 Player().WorldPosition().z + std::sin(a) * d);
            if (cell < 0 || map->blocked[cell])
            {
                continue;
            }
            V3 p = map->Center(cell);
            if (Distance(p, map->bossRoom) < 11 || Distance(p, Player().WorldPosition()) < 7)
            {
                continue;
            }
            bool occupied = false;
            for (const auto& e : enemies)
            {
                if (Distance(e.WorldPosition(), p) < 1.7f)
                {
                    occupied = true;
                }
            }
            if (occupied)
            {
                continue;
            }
            float life = 24.f + std::min(kills, 12) * .8f;
            scene->Spawn<EnemyActor>(root, nextId++, p, life, life, .6f);
            return;
        }
    }

    EnemyActor* GameplayWorld::Target()
    {
        auto enemies = scene->Query<EnemyActor>(root);
        EnemyActor* nearest = nullptr;
        float distance = Range;
        for (auto& e : enemies)
        {
            float d = Distance(Player().WorldPosition(), e.WorldPosition());
            if (e.hp > 0 && d <= distance &&
                map->LineOfSight(Player().WorldPosition(), e.WorldPosition()))
            {
                nearest = &e;
                distance = d;
            }
        }
        return nearest;
    }

    void GameplayWorld::Defeat(EnemyActor& enemy)
    {
        enemy.hp = 0;
        auto dropPosition = [&](float offset)
        {
            V3 p = enemy.WorldPosition() + V3{offset, 0, 0};
            return map->CanStand(p, .10f) ? p : enemy.WorldPosition();
        };
        if (enemy.boss)
        {
            cleared = true;
            GainXp(100);
            notice = "WARDEN DEFEATED - Level 1 complete. R: replay / N: new map.";
            noticeTime = 1000;
            scene->Spawn<LootActor>(root, enemy.WorldPosition(), LootKind::Weapon, 2);
            scene->Spawn<LootActor>(root, dropPosition(.5f), LootKind::Soul, 30);
            return;
        }
        ++kills;
        GainXp(4);
        scene->Spawn<LootActor>(root, enemy.WorldPosition(), LootKind::Soul, 6);
        if (kills % 3 == 0)
        {
            scene->Spawn<LootActor>(root, dropPosition(.3f), LootKind::Health, 28);
        }
        if (kills % 4 == 0)
        {
            scene->Spawn<LootActor>(root, dropPosition(-.3f), LootKind::Weapon, 1);
        }
        if (kills == BossRequirement)
        {
            notice = "The Hollow Warden awakens. Follow the central trail NORTH.";
            noticeTime = 7;
        }
    }
} // namespace proto

namespace proto
{
    GameplayWorld::GameplayWorld(uint32_t seed, std::shared_ptr<SceneGraph> graph)
        : scene(graph ? std::move(graph) : std::make_shared<SceneGraph>())
    {
        ResetWorld(seed);
    }

    GameplayWorld::~GameplayWorld()
    {
        scene->Destroy(root);
        scene->FlushDestroyed();
    }

    PlayerActor& GameplayWorld::Player()
    {
        auto* actor = dynamic_cast<PlayerActor*>(scene->Find(playerId));
        if (!actor)
        {
            throw std::runtime_error("Player actor has been removed");
        }
        return *actor;
    }

    const PlayerActor& GameplayWorld::Player() const
    {
        auto* actor = dynamic_cast<const PlayerActor*>(scene->Find(playerId));
        if (!actor)
        {
            throw std::runtime_error("Player actor has been removed");
        }
        return *actor;
    }

    void GameplayWorld::ResetWorld(uint32_t seed)
    {
        scene->Destroy(root);
        scene->FlushDestroyed();
        root = scene->Spawn<Actor>(0, "Gameplay").Id();
        playerId = scene->Spawn<PlayerActor>(root).Id();
        map = std::make_shared<FarmingMap>(seed);
        Player().SetWorldPosition(map->start);
        random = seed ^ 8291u;
        nextId = 1;
        shotTimer = flowTimer = elapsed = 0;
        kills = souls = heals = 0;
        cleared = false;
        notice = "Stay near a shade. Your lantern fires automatically.";
        noticeTime = 7;
        flow = map->Distances(Player().WorldPosition());
        flowMap.reset();
        flowVisited.clear();
    }
} // namespace proto
