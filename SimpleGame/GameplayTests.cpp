#include "stdafx.h"
#include "LevelOne.h"
#include <iostream>
using namespace proto;

namespace
{
    float Distance(V3 a, V3 b)
    {
        return std::sqrt(Dot(a - b, a - b));
    }
} // namespace

bool proto::LevelOne::SelfTest()
{
    bool ok = SceneGraph::SelfTest();
    auto check = [&](bool condition, const char* name)
    {
        std::cout << "Level test: " << name << " " << (condition ? "PASS" : "FAIL") << "\n";
        ok = condition && ok;
    };
    bool connected = true, clearance = true;
    for (uint32_t seed = 0; seed < 256; seed++)
    {
        FarmingMap m(seed);
        connected = connected && m.Connected();
        // Validate physical clearance along every graph edge, not just cell reachability.
        for (int i = 0; i < FarmingMap::Size * FarmingMap::Size; i++)
        {
            if (m.blocked[i])
            {
                continue;
            }
            for (int delta : {1, FarmingMap::Size})
            {
                int j = i + delta;
                if (j >= FarmingMap::Size * FarmingMap::Size || m.blocked[j])
                {
                    continue;
                }
                for (int step = 0; step <= 8; step++)
                {
                    clearance = clearance && m.CanStand(m.Center(i) + (m.Center(j) - m.Center(i)) *
                                                                          (float(step) / 8),
                                                        .36f);
                }
            }
        }
    }
    check(connected && clearance,
          "256 seeds: connected start, boss and every traversable corridor");
    FarmingMap sameA(911), sameB(911), different(912);
    check(sameA.blocked == sameB.blocked && sameA.blocked != different.blocked,
          "reproducible seeds / different layouts");
    check(!sameA.CanStand({100, 0, 0}) && !sameA.CanStand({-100, 0, 0}), "map boundaries");
    bool sceneryMatches = true;
    for (int cz = -3; cz <= 2; cz++)
    {
        for (int cx = -3; cx <= 2; cx++)
        {
            for (const auto& vertex : sameA.Build(cx, cz).vertices)
            {
                if (vertex.material != 4 || vertex.p.y > 2.39f)
                {
                    continue;
                }
                if (std::abs(vertex.p.x - 2.8f) < .2f && std::abs(vertex.p.z - 29.1f) < .2f)
                {
                    continue;
                }
                int cell = sameA.Cell(vertex.p.x, vertex.p.z);
                if (cell >= 0 && !sameA.blocked[cell])
                {
                    if (sceneryMatches)
                    {
                        std::cout << "Scenery mismatch at " << vertex.p.x << ", " << vertex.p.y
                                  << ", " << vertex.p.z << " cell " << cell << "\n";
                    }
                    sceneryMatches = false;
                }
            }
        }
    }
    check(sceneryMatches, "tree trunks match blocked navigation cells");
    LevelOne g(911);
    check(Dot(g.Player().WorldPosition() - g.map->start,
              g.Player().WorldPosition() - g.map->start) < .0001f,
          "player starts at map spawn point");
    g.scene->DestroyAll<EnemyActor>();
    g.scene->DestroyAll<LootActor>();
    float damage = g.Damage(), interval = g.ShotInterval(), maxHp = g.MaxHp();
    g.GainXp(52);
    check(g.Player().level == 3 && g.Player().xp == 0 && g.Damage() > damage &&
              g.ShotInterval() < interval && g.MaxHp() > maxHp,
          "multiple level-ups improve damage, cooldown and HP");
    g.GainXp(100000);
    check(g.Player().level == 20 && g.ShotInterval() >= .22f && g.MagnetRange() <= 7,
          "progression caps");
    g.Reset(911);
    g.scene->DestroyAll<EnemyActor>();
    g.scene->DestroyAll<LootActor>();
    g.scene->Spawn<EnemyActor>(g.root, 1, g.Player().position + V3{0, 0, -11}, 100.f, 100.f);
    check(g.Target() == nullptr, "no acquisition beyond 10m");
    g.scene->Spawn<EnemyActor>(g.root, 2, g.Player().position + V3{0, 0, -6}, 100.f, 100.f);
    g.scene->Spawn<EnemyActor>(g.root, 3, g.Player().position + V3{0, 0, -3}, 100.f, 100.f);
    check(g.Target() && g.Target()->spawnIndex == 3, "nearest target in sight");
    bool wallFound = false;
    for (int i = 0; i < FarmingMap::Size * FarmingMap::Size && !wallFound; i++)
    {
        if (!g.map->blocked[i])
        {
            continue;
        }
        V3 p = g.map->Center(i);
        if (g.map->CanStand(p + V3{-2, 0, 0}) && g.map->CanStand(p + V3{2, 0, 0}))
        {
            g.Player().position = p + V3{-2, 0, 0};
            g.scene->DestroyAll<EnemyActor>();
            g.scene->Spawn<EnemyActor>(g.root, 1, p + V3{2, 0, 0}, 100.f, 100.f);

            wallFound = g.Target() == nullptr;
            g.scene->DestroyAll<LootActor>();
            g.scene->Spawn<LootActor>(g.root, p + V3{2, 0, 0}, LootKind::Soul, 6);

            g.Collect(1);
            wallFound = wallFound && g.scene->Query<LootActor>().size() == 1 &&
                        g.scene->Query<LootActor>()[0].position.x == p.x + 2;
        }
    }
    check(wallFound, "walls block aiming and loot attraction");
    g.Reset(911);
    g.scene->DestroyAll<EnemyActor>();
    g.scene->DestroyAll<LootActor>();
    g.Player().autoFire = false;
    g.scene->DestroyAll<EnemyActor>();
    g.scene->Spawn<EnemyActor>(g.root, 1, g.Player().position + V3{0, 0, -11}, 100.f, 100.f, 100.f);

    g.scene->Spawn<ProjectileActor>(
        g.root, g.Player().position, V3{0, 0, -1}, 10.f, 12.f, g.Enemies()[0].Id());
    for (int i = 0; i < 30; i++)
    {
        g.scene->Query<EnemyActor>()[0].position = g.Player().position + V3{0, 0, -11};
        g.Update(.05f,
                 0,
                 0,
                 [](V3)
                 {
                     return true;
                 });
    }
    check(g.scene->Query<ProjectileActor>().empty() && g.scene->Query<EnemyActor>()[0].hp == 100,
          "projectile travel expires at 10m");
    g.Reset(911);
    g.scene->DestroyAll<EnemyActor>();
    g.scene->Spawn<EnemyActor>(g.root, 1, g.Player().position + V3{0, 0, -3}, 1.f, 1.f, 100.f);

    for (int i = 0; i < 20; i++)
    {
        g.Update(.05f,
                 0,
                 0,
                 [](V3)
                 {
                     return true;
                 });
    }
    check(g.kills == 1 && g.scene->Query<EnemyActor>().empty() && g.Player().xp >= 4,
          "automatic bolt collision awards kill XP");
    g.Reset(911);
    g.scene->DestroyAll<EnemyActor>();
    g.scene->DestroyAll<LootActor>();
    g.Player().hp = 30;
    g.scene->DestroyAll<LootActor>();
    g.scene->Spawn<LootActor>(g.root, g.Player().position + V3{0, 0, 2}, LootKind::Health, 28);
    g.scene->Spawn<LootActor>(g.root, g.Player().position + V3{0, 0, -2}, LootKind::Weapon, 1);
    g.scene->Spawn<LootActor>(g.root, g.Player().position + V3{1, 0, 0}, LootKind::Soul, 6);

    for (int i = 0; i < 40; i++)
    {
        g.Collect(.05f);
    }
    check(g.scene->Query<LootActor>().empty() && g.Player().hp == 58 && g.Player().weapon == 1 &&
              g.Player().xp == 6,
          "magnet collects healing, weapon and soul drops");
    g.Player().hp = g.MaxHp();
    g.scene->DestroyAll<LootActor>();
    g.scene->Spawn<LootActor>(g.root, g.Player().position, LootKind::Health, 28);

    g.Collect(1);
    check(g.scene->Query<LootActor>().size() == 1, "full health preserves healing drops");
    g.scene->DestroyAll<LootActor>();
    g.kills = 0;
    EnemyActor victim;
    victim.position = g.Player().position;
    for (int i = 0; i < 12; i++)
    {
        g.Defeat(victim);
    }
    int stones = 0, potions = 0, weapons = 0;
    for (const auto& l : g.scene->Query<LootActor>())
    {
        stones += l.kind == LootKind::Soul;
        potions += l.kind == LootKind::Health;
        weapons += l.kind == LootKind::Weapon;
    }
    g.Update(.01f,
             0,
             0,
             [](V3)
             {
                 return true;
             });
    check(stones == 12 && potions == 4 && weapons == 3 && g.Boss(),
          "guaranteed drop cadence and boss unlock");
    g.Reset(911);
    g.scene->DestroyAll<EnemyActor>();
    g.Spawn(true);
    g.Player().autoFire = false;
    g.Player().position = g.map->bossRoom + V3{0, 0, 2};
    g.scene->Query<EnemyActor>()[0].cooldown = 0;
    g.Update(.05f,
             0,
             0,
             [](V3)
             {
                 return true;
             });
    check(g.scene->Query<EnemyActor>()[0].windup > 0 && g.Player().hp == 100,
          "boss telegraphs before damage");
    for (int i = 0; i < 24; i++)
    {
        g.Update(.05f,
                 0,
                 0,
                 [](V3)
                 {
                     return true;
                 });
    }
    check(g.Player().hp == 76, "boss telegraph resolves one hit");
    g.scene->Query<EnemyActor>()[0].hp = 1;
    g.Player().autoFire = true;
    g.Player().position = g.map->bossRoom + V3{0, 0, 6};
    for (int i = 0; i < 50 && !g.cleared; i++)
    {
        g.Update(.05f,
                 0,
                 0,
                 [](V3)
                 {
                     return true;
                 });
    }
    check(g.cleared && !g.Boss(), "boss projectile kill completes level");
    g.Reset(911);
    g.Hurt(10);
    g.Hurt(10);
    check(g.Player().hp == 90, "damage invulnerability window");
    g.Player().invulnerable = 0;
    g.Hurt(1000);
    auto old = g.Player().position;
    g.Update(.05f,
             1,
             0,
             [](V3)
             {
                 return true;
             });
    check(g.Player().dead && g.Player().hp == 0 &&
              Dot(g.Player().position - old, g.Player().position - old) == 0,
          "death stops combat and movement");
    g.Reset(911);
    g.scene->DestroyAll<EnemyActor>();
    auto& group = g.scene->Spawn<Actor>(g.root, "Combat group");
    group.position = {5, 0, 0};
    group.rotationY = .4f;
    group.scale = {2, 1, 2};
    auto& enemy = g.scene->Spawn<EnemyActor>(group.Id(), 1, V3{}, 100.f, 100.f);
    enemy.SetWorldPosition(g.Player().WorldPosition() + V3{0, 0, -3});
    check(g.Target() == &enemy, "combat uses world position under transformed parents");
    group.active = false;
    check(!g.Target(), "inactive subtree excluded from gameplay queries");
    group.active = true;
    ActorId targetId = enemy.Id();
    g.scene->Destroy(group.Id());
    g.scene->FlushDestroyed();
    check(!g.scene->Find(targetId) && !g.Target(),
          "destroying group removes targets without dangling references");
    auto& unrelated = g.scene->Spawn<EnemyActor>(0, 100, V3{}, 100.f, 100.f);
    check(g.Enemies().empty(), "gameplay queries stay within their own subtree");
    g.scene->Destroy(unrelated.Id());
    g.scene->FlushDestroyed();
    return ok;
}

proto::V3 proto::LevelOne::VerificationInput() const
{
    // Deterministic test driver uses movement only: no health, damage or spawn overrides.
    V3 destination = map->bossRoom;
    float nearestLoot = 10000;
    bool hasLoot = false;
    for (const auto& item : Loot())
    {
        if (item.kind == LootKind::Health && Player().hp >= MaxHp())
        {
            continue;
        }
        float d =
            std::sqrt(Dot(item.position - Player().position, item.position - Player().position));
        if (d < nearestLoot)
        {
            nearestLoot = d;
            destination = item.position;
            hasLoot = true;
        }
    }
    const EnemyActor* nearest = nullptr;
    float enemyDistance = 10000;
    for (const auto& e : Enemies())
    {
        float d = std::sqrt(Dot(e.position - Player().position, e.position - Player().position));
        if (d < enemyDistance)
        {
            enemyDistance = d;
            nearest = &e;
        }
    }
    if (const auto* boss = Boss();
        boss && boss->windup > 0 && Distance(Player().position, boss->strikePosition) < 4.5f)
    {
        V3 away = Unit(Player().position - boss->strikePosition);
        if (Dot(away, away) < .1f)
        {
            V3 radial = Unit(Player().position - boss->position);
            away = {-radial.z, 0, radial.x};
        }
        destination = Player().position + away * 5;
    }
    else if (nearest && enemyDistance < (nearest->boss ? 4.7f : 2.5f))
    {
        V3 away = Unit(Player().position - nearest->position);
        destination = Player().position + away * 3 + V3{-away.z, 0, away.x} * 2;
    }
    else if (!hasLoot && nearest && kills < BossRequirement)
    {
        if (enemyDistance < 7)
        {
            return {};
        }
        destination = nearest->position;
    }
    else if (!hasLoot && Boss() && enemyDistance < 8)
    {
        return {};
    }
    V3 direct = Unit(destination - Player().position);
    if (map->LineOfSight(Player().position, destination, .34f))
    {
        return direct;
    }
    int cell = map->Cell(Player().position.x, Player().position.z);
    auto distances = map->Distances(destination);
    int best = cell;
    for (auto offset : {std::pair<int, int>{1, 0}, {-1, 0}, {0, 1}, {0, -1}})
    {
        int x = cell % FarmingMap::Size + offset.first, z = cell / FarmingMap::Size + offset.second;
        if (!map->Open(x, z))
        {
            continue;
        }
        int next = z * FarmingMap::Size + x;
        if (distances[next] >= 0 && (distances[best] < 0 || distances[next] < distances[best]))
        {
            best = next;
        }
    }
    destination = map->Center(best);
    if (!map->LineOfSight(Player().position, destination, .34f))
    {
        destination = map->Center(cell);
    }
    return Unit(destination - Player().position);
}
