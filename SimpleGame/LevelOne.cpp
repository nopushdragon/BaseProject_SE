#include "stdafx.h"
#include "LevelOne.h"
#include <queue>
#include <iostream>
#include <stdexcept>

namespace proto
{
    namespace
    {
        float Distance(V3 a, V3 b)
        {
            return std::sqrt(Dot(a - b, a - b));
        }

        void ConeMesh(Geometry& g, V3 p, float r, float h, V3 color, float material)
        {
            for (int i = 0; i < 8; i++)
            {
                float a = i * Pi / 4, b = (i + 1) * Pi / 4;
                Triangle(g,
                         p + V3{std::cos(a) * r, 0, std::sin(a) * r},
                         p + V3{0, h, 0},
                         p + V3{std::cos(b) * r, 0, std::sin(b) * r},
                         color,
                         material);
            }
        }
    } // namespace

    FarmingMap::FarmingMap(uint32_t seedValue) : seed(seedValue)
    {
        uint32_t rng = seed;
        for (int z = 0; z < Size; z++)
        {
            for (int x = 0; x < Size; x++)
            {
                int index = z * Size + x;
                V3 p = Center(index);
                bool border = x == 0 || z == 0 || x == Size - 1 || z == Size - 1;
                bool corridor =
                    std::abs(p.x) < 4 || std::abs(p.z - 12) < 3 || std::abs(p.z + 8) < 3;
                bool room = Distance(p, start) < 7 || Distance(p, bossRoom) < 9;
                blocked[index] = border || (!corridor && !room && Rand(rng) < .23f);
            }
        }
        // Only retain floor connected to the start. Never spawn in a discarded pocket.
        auto connected = Distances(start);
        for (int i = 0; i < Size * Size; i++)
        {
            if (connected[i] < 0)
            {
                blocked[i] = 1;
            }
        }
    }

    int FarmingMap::Cell(float x, float z) const
    {
        int ix = int(std::floor(x / CellSize + .5f)) + Size / 2;
        int iz = int(std::floor(z / CellSize + .5f)) + Size / 2;
        if (ix < 0 || iz < 0 || ix >= Size || iz >= Size)
        {
            return -1;
        }
        return iz * Size + ix;
    }

    V3 FarmingMap::Center(int cell) const
    {
        return {
            float(cell % Size - Size / 2) * CellSize, 0, float(cell / Size - Size / 2) * CellSize};
    }

    bool FarmingMap::Open(int x, int z) const
    {
        return x >= 0 && z >= 0 && x < Size && z < Size && !blocked[z * Size + x];
    }

    bool FarmingMap::CanStand(V3 p, float r) const
    {
        for (float dx : {-r, r})
        {
            for (float dz : {-r, r})
            {
                int c = Cell(p.x + dx, p.z + dz);
                if (c < 0 || blocked[c])
                {
                    return false;
                }
            }
        }
        return true;
    }

    bool FarmingMap::LineOfSight(V3 from, V3 to, float radius) const
    {
        int steps = std::max(1, int(std::ceil(Distance(from, to) / .18f)));
        for (int i = 0; i <= steps; i++)
        {
            if (!CanStand(from + (to - from) * (float(i) / steps), radius))
            {
                return false;
            }
        }
        return true;
    }

    std::array<int, FarmingMap::Size * FarmingMap::Size> FarmingMap::Distances(V3 from) const
    {
        std::array<int, Size * Size> distances;
        distances.fill(-1);
        int first = Cell(from.x, from.z);
        if (first < 0 || blocked[first])
        {
            return distances;
        }
        std::queue<int> queue;
        queue.push(first);
        distances[first] = 0;
        while (!queue.empty())
        {
            int current = queue.front();
            queue.pop();
            int x = current % Size, z = current / Size;
            const int dx[] = {1, -1, 0, 0}, dz[] = {0, 0, 1, -1};
            for (int d = 0; d < 4; d++)
            {
                int X = x + dx[d], Z = z + dz[d];
                if (!Open(X, Z))
                {
                    continue;
                }
                int next = Z * Size + X;
                if (distances[next] >= 0)
                {
                    continue;
                }
                distances[next] = distances[current] + 1;
                queue.push(next);
            }
        }
        return distances;
    }

    bool FarmingMap::Connected() const
    {
        auto distances = Distances(start);
        for (int i = 0; i < Size * Size; i++)
        {
            if (!blocked[i] && (distances[i] < 0 || !CanStand(Center(i))))
            {
                return false;
            }
        }
        return CanStand(start) && CanStand(bossRoom) &&
               distances[Cell(bossRoom.x, bossRoom.z)] >= 0;
    }

    ChunkData FarmingMap::Build(int cx, int cz) const
    {
        ChunkData data;
        auto& g = data.vertices;
        for (int z = -12; z < Size + 12; z++)
        {
            for (int x = -12; x < Size + 12; x++)
            {
                V3 p{float(x - Size / 2) * CellSize, 0, float(z - Size / 2) * CellSize};
                if (int(std::floor(p.x / ChunkSize)) != cx ||
                    int(std::floor(p.z / ChunkSize)) != cz)
                {
                    continue;
                }
                uint32_t rng = Hash(x, z, seed);
                const int mapCell = Cell(p.x, p.z);
                const bool outside = mapCell < 0;
                bool path = !outside &&
                            (std::abs(p.x) < 3 || std::abs(p.z - 12) < 2 || std::abs(p.z + 8) < 2);
                bool arena = Distance(p, bossRoom) < 8;
                V3 floor = arena ? V3{.31f, .32f, .28f}
                                 : (path ? V3{.40f, .38f, .28f} : V3{.23f, .31f, .16f});
                Quad(g,
                     p + V3{-1, 0, -1},
                     p + V3{-1, 0, 1},
                     p + V3{1, 0, 1},
                     p + V3{1, 0, -1},
                     floor * (.93f + Rand(rng) * .12f),
                     path || arena ? 2.f : 1.f);
                if (outside || blocked[mapCell])
                {
                    Box(g, p + V3{-.88f, 0, -.88f}, {1.76f, .48f, 1.76f}, {.25f, .29f, .19f}, 2);
                    bool tree = Rand(rng) > .25f;
                    if (tree)
                    {
                        Box(g, p + V3{-.13f, 0, -.13f}, {.26f, 2.4f, .26f}, {.23f, .17f, .10f}, 4);
                        for (int t = 0; t < 3; t++)
                        {
                            ConeMesh(g,
                                     p + V3{0, 1.0f + t * .85f, 0},
                                     1.14f - t * .22f,
                                     2.1f,
                                     {.12f, .24f, .17f},
                                     7);
                        }
                    }
                    else
                    {
                        ConeMesh(g, p, 1.1f, 1.1f + Rand(rng) * .8f, {.36f, .39f, .33f}, 2);
                    }
                    continue;
                }
                if (!path && !arena)
                {
                    for (int i = 0; i < 8; i++)
                    {
                        V3 grass = p + V3{Rand(rng) * 1.8f - .9f, 0, Rand(rng) * 1.8f - .9f};
                        float h = .16f + Rand(rng) * .25f;
                        Triangle(g,
                                 grass + V3{-.06f, 0, 0},
                                 grass + V3{.02f, h, .03f},
                                 grass + V3{.06f, 0, 0},
                                 {.32f, .40f, .19f},
                                 7);
                    }
                }
            }
        }
        if (cx == 0 && cz == 1)
        {
            Box(g, {2.7f, 0, 29}, {.2f, 2.4f, .2f}, {.21f, .17f, .11f}, 4);
            Box(g, {2.48f, 2.4f, 28.78f}, {.64f, .6f, .64f}, {1, .57f, .16f}, 6);
        }
        if (cx == 0 && cz == -2)
        {
            for (int i = 0; i < 12; i++)
            {
                float a = i * 2 * Pi / 12;
                V3 p = bossRoom + V3{std::cos(a) * 6.7f, 0, std::sin(a) * 6.7f};
                // Low ritual stones are decorative and do not obstruct the arena.
                Box(g, p + V3{-.22f, 0, -.22f}, {.44f, .22f, .44f}, {.40f, .34f, .33f}, 2);
            }
        }
        return data;
    }

    LevelOne::LevelOne(uint32_t seed)
        : map(std::make_shared<FarmingMap>(seed)), random(seed ^ 8291u)
    {
        position = map->start;
        flow = map->Distances(position);
        for (int i = 0; i < 10; i++)
        {
            Spawn();
        }
    }

    float LevelOne::Damage() const
    {
        return 12.f + (level - 1) * 3.f + weapon * 5.f;
    }

    float LevelOne::ShotInterval() const
    {
        return std::max(.22f, .78f * std::pow(.91f, float(level - 1)));
    }

    float LevelOne::MaxHp() const
    {
        return 100.f + (level - 1) * 16.f;
    }

    float LevelOne::MagnetRange() const
    {
        return std::min(7.f, 3.5f + (level - 1) * .18f);
    }

    float LevelOne::MoveSpeed() const
    {
        return std::min(5.6f, 4.6f + (level - 1) * .05f);
    }

    int LevelOne::NextXp() const
    {
        return 20 + (level - 1) * 12;
    }

    void LevelOne::GainXp(int amount)
    {
        xp += amount;
        while (level < 20 && xp >= NextXp())
        {
            xp -= NextXp();
            ++level;
            hp = std::min(MaxHp(), hp + 24);
            notice = "LEVEL UP: stronger bolts, faster firing, more health.";
            noticeTime = 4;
        }
        if (level == 20)
        {
            xp = std::min(xp, NextXp());
        }
    }

    void LevelOne::Hurt(float amount)
    {
        if (invulnerable > 0 || dead || cleared)
        {
            return;
        }
        hp = std::max(0.f, hp - amount);
        invulnerable = .70f;
        if (hp <= 0)
        {
            dead = true;
            notice = "Your lantern fades. R: retry this map / N: new map.";
            noticeTime = 1000;
            projectiles.clear();
        }
    }

    void LevelOne::ToggleAutoFire()
    {
        autoFire = !autoFire;
    }

    const FarmEnemy* LevelOne::Boss() const
    {
        for (const auto& e : enemies)
        {
            if (e.boss && e.hp > 0)
            {
                return &e;
            }
        }
        return nullptr;
    }

    void LevelOne::Spawn(bool boss)
    {
        if (boss)
        {
            enemies.push_back({nextId++, map->bossRoom, 420, 420, 1.5f, 0, 0, {}, 0, true});
            return;
        }
        if (enemies.size() >= 20)
        {
            return;
        }
        for (int attempt = 0; attempt < 250; attempt++)
        {
            float a = Rand(random) * Pi * 2, d = 8 + Rand(random) * 7;
            int cell = map->Cell(position.x + std::cos(a) * d, position.z + std::sin(a) * d);
            if (cell < 0 || map->blocked[cell])
            {
                continue;
            }
            V3 p = map->Center(cell);
            if (Distance(p, map->bossRoom) < 11 || Distance(p, position) < 7)
            {
                continue;
            }
            bool occupied = false;
            for (const auto& e : enemies)
            {
                if (Distance(e.position, p) < 1.7f)
                {
                    occupied = true;
                }
            }
            if (occupied)
            {
                continue;
            }
            float life = 24.f + std::min(kills, 12) * .8f;
            enemies.push_back({nextId++, p, life, life, .6f});
            return;
        }
    }

    FarmEnemy* LevelOne::Target()
    {
        FarmEnemy* nearest = nullptr;
        float distance = Range;
        for (auto& e : enemies)
        {
            float d = Distance(position, e.position);
            if (e.hp > 0 && d <= distance && map->LineOfSight(position, e.position))
            {
                nearest = &e;
                distance = d;
            }
        }
        return nearest;
    }

    void LevelOne::Defeat(FarmEnemy& enemy)
    {
        enemy.hp = 0;
        auto dropPosition = [&](float offset)
        {
            V3 p = enemy.position + V3{offset, 0, 0};
            return map->CanStand(p, .10f) ? p : enemy.position;
        };
        if (enemy.boss)
        {
            cleared = true;
            GainXp(100);
            notice = "WARDEN DEFEATED - Level 1 complete. R: replay / N: new map.";
            noticeTime = 1000;
            loot.push_back({enemy.position, LootKind::Weapon, 2});
            loot.push_back({dropPosition(.5f), LootKind::Soul, 30});
            return;
        }
        ++kills;
        GainXp(4);
        loot.push_back({enemy.position, LootKind::Soul, 6});
        if (kills % 3 == 0)
        {
            loot.push_back({dropPosition(.3f), LootKind::Health, 28});
        }
        if (kills % 4 == 0)
        {
            loot.push_back({dropPosition(-.3f), LootKind::Weapon, 1});
        }
        if (kills == BossRequirement)
        {
            notice = "The Hollow Warden awakens. Follow the central trail NORTH.";
            noticeTime = 7;
        }
    }

    void LevelOne::Collect(float dt)
    {
        for (auto it = loot.begin(); it != loot.end();)
        {
            float d = Distance(it->position, position);
            bool useful = it->kind != LootKind::Health || hp < MaxHp();
            if (useful && d < MagnetRange() && map->LineOfSight(it->position, position))
            {
                float step = std::min(d, dt * (5.f + (MagnetRange() - d) * 3));
                it->position = it->position + Unit(position - it->position) * step;
            }
            if (useful && Distance(it->position, position) < .55f)
            {
                if (it->kind == LootKind::Soul)
                {
                    GainXp(it->value);
                    ++souls;
                }
                if (it->kind == LootKind::Health)
                {
                    hp = std::min(MaxHp(), hp + it->value);
                    ++heals;
                    notice = "Health restored.";
                    noticeTime = 2;
                }
                if (it->kind == LootKind::Weapon)
                {
                    weapon += it->value;
                    notice = "WEAPON ENHANCED: +5 bolt damage per rank.";
                    noticeTime = 3;
                }
                it = loot.erase(it);
            }
            else
            {
                ++it;
            }
        }
    }

    void LevelOne::Update(float dt, float dx, float dz, const std::function<bool(V3)>& loaded)
    {
        dt = std::clamp(dt, 0.f, .05f);
        elapsed += dt;
        noticeTime = std::max(0.f, noticeTime - dt);
        shotVisual = std::max(0.f, shotVisual - dt);
        invulnerable = std::max(0.f, invulnerable - dt);
        moving = false;
        if (dead)
        {
            return;
        }
        V3 input{dx, 0, dz};
        if (Dot(input, input) > .01f)
        {
            V3 delta = Unit(input) * (MoveSpeed() * dt), old = position;
            V3 p = position + V3{delta.x, 0, 0};
            if (map->CanStand(p) && loaded(p))
            {
                position = p;
            }
            p = position + V3{0, 0, delta.z};
            if (map->CanStand(p) && loaded(p))
            {
                position = p;
            }
            moving = Distance(old, position) > .00001f;
            if (moving)
            {
                facing = Direction(dx, dz);
            }
        }
        Collect(dt);
        if (cleared)
        {
            return;
        }
        if (kills >= BossRequirement && !bossSummoned)
        {
            Spawn(true);
            bossSummoned = true;
        }
        spawnTimer -= dt;
        if (spawnTimer <= 0 && kills < BossRequirement)
        {
            Spawn();
            Spawn();
            spawnTimer = 5;
        }
        flowTimer -= dt;
        if (flowTimer <= 0)
        {
            flow = map->Distances(position);
            flowTimer = .20f;
        }
        shotTimer = std::max(0.f, shotTimer - dt);
        if (autoFire && shotTimer <= 0)
        {
            if (auto* target = Target())
            {
                V3 direction = Unit(target->position - position);
                projectiles.push_back({position, direction, Range, Damage(), target->id});
                shotTimer = ShotInterval();
                shotVisual = .24f;
                facing = Direction(direction.x, direction.z);
                ++shotsFired;
            }
        }
        for (auto it = projectiles.begin(); it != projectiles.end();)
        {
            FarmEnemy* target = nullptr;
            for (auto& e : enemies)
            {
                if (e.id == it->target && e.hp > 0)
                {
                    target = &e;
                    break;
                }
            }
            if (target)
            {
                it->direction = Unit(target->position - it->position);
            }
            float step = std::min(14.f * dt, it->remaining);
            V3 old = it->position, next = old + it->direction * step;
            it->remaining -= step;
            bool hit = false;
            if (map->LineOfSight(old, next))
            {
                // Swept segment prevents fast bolts passing through an enemy between frames.
                for (auto& e : enemies)
                {
                    if (e.hp <= 0)
                    {
                        continue;
                    }
                    V3 segment = next - old;
                    float denom = Dot(segment, segment);
                    float t = denom > 0
                                  ? std::clamp(Dot(e.position - old, segment) / denom, 0.f, 1.f)
                                  : 0;
                    if (Distance(e.position, old + segment * t) < (e.boss ? 1.05f : .55f))
                    {
                        e.hp -= it->damage;
                        e.flash = .12f;
                        if (e.hp <= 0)
                        {
                            Defeat(e);
                        }
                        hit = true;
                        break;
                    }
                }
            }
            else
            {
                hit = true;
            }
            it->position = next;
            if (hit || it->remaining <= 0)
            {
                it = projectiles.erase(it);
            }
            else
            {
                ++it;
            }
        }
        enemies.erase(std::remove_if(enemies.begin(),
                                     enemies.end(),
                                     [](const auto& e)
                                     {
                                         return e.hp <= 0;
                                     }),
                      enemies.end());
        if (cleared)
        {
            return;
        }
        for (auto& e : enemies)
        {
            e.flash = std::max(0.f, e.flash - dt);
            e.cooldown = std::max(0.f, e.cooldown - dt);
            float distance = Distance(e.position, position);
            if (e.windup > 0)
            {
                e.windup = std::max(0.f, e.windup - dt);
                if (e.windup == 0)
                {
                    float radius = e.boss ? 3.6f : 1.5f;
                    if (Distance(position, e.strikePosition) < radius &&
                        map->LineOfSight(e.position, position))
                    {
                        Hurt(e.boss ? 24.f : 9.f);
                    }
                    e.cooldown = e.boss ? (e.hp < e.maxHp * .5f ? 1.55f : 2.35f) : 1.25f;
                }
                continue;
            }
            if (distance > (e.boss ? 23.f : 19.f))
            {
                continue;
            }
            if (distance < (e.boss ? 8.f : 1.3f) && e.cooldown <= 0)
            {
                e.windup = e.boss ? 1.10f : .48f;
                e.strikePosition = e.boss && distance < 4.f ? e.position : position;
                continue;
            }
            if (distance < .9f)
            {
                continue;
            }
            V3 destination = position;
            if (!map->LineOfSight(e.position, position, .36f))
            {
                int cell = map->Cell(e.position.x, e.position.z);
                if (cell < 0)
                {
                    continue;
                }
                int best = cell, x = cell % FarmingMap::Size, z = cell / FarmingMap::Size;
                for (auto offset : {std::pair<int, int>{1, 0}, {-1, 0}, {0, 1}, {0, -1}})
                {
                    int X = x + offset.first, Z = z + offset.second;
                    if (!map->Open(X, Z))
                    {
                        continue;
                    }
                    int candidate = Z * FarmingMap::Size + X;
                    if (flow[candidate] >= 0 && (flow[best] < 0 || flow[candidate] < flow[best]))
                    {
                        best = candidate;
                    }
                }
                destination = map->Center(best);
                if (!map->LineOfSight(e.position, destination, .36f))
                {
                    destination = map->Center(cell);
                }
            }
            V3 direction = Unit(destination - e.position);
            float speed = e.boss ? (e.hp < e.maxHp * .5f ? 1.85f : 1.45f) : 1.65f;
            V3 next = e.position + direction * (speed * dt);
            if (map->CanStand(next, .36f) && (!e.boss || Distance(next, map->bossRoom) < 8.f))
            {
                e.position = next;
            }
            e.facing = Direction(direction.x, direction.z);
        }
    }
} // namespace proto

bool proto::LevelOne::SelfTest()
{
    bool ok = true;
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
    g.enemies.clear();
    g.loot.clear();
    float damage = g.Damage(), interval = g.ShotInterval(), maxHp = g.MaxHp();
    g.GainXp(52);
    check(g.level == 3 && g.xp == 0 && g.Damage() > damage && g.ShotInterval() < interval &&
              g.MaxHp() > maxHp,
          "multiple level-ups improve damage, cooldown and HP");
    g.GainXp(100000);
    check(g.level == 20 && g.ShotInterval() >= .22f && g.MagnetRange() <= 7, "progression caps");
    g = LevelOne(911);
    g.enemies.clear();
    g.loot.clear();
    g.enemies.push_back({1, g.position + V3{0, 0, -11}, 100, 100});
    check(g.Target() == nullptr, "no acquisition beyond 10m");
    g.enemies.push_back({2, g.position + V3{0, 0, -6}, 100, 100});
    g.enemies.push_back({3, g.position + V3{0, 0, -3}, 100, 100});
    check(g.Target() && g.Target()->id == 3, "nearest target in sight");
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
            g.position = p + V3{-2, 0, 0};
            g.enemies = {{1, p + V3{2, 0, 0}, 100, 100}};
            wallFound = g.Target() == nullptr;
            g.loot = {{p + V3{2, 0, 0}, LootKind::Soul, 6}};
            g.Collect(1);
            wallFound = wallFound && g.loot.size() == 1 && g.loot[0].position.x == p.x + 2;
        }
    }
    check(wallFound, "walls block aiming and loot attraction");
    g = LevelOne(911);
    g.enemies.clear();
    g.loot.clear();
    g.autoFire = false;
    g.enemies = {{1, g.position + V3{0, 0, -11}, 100, 100, 100}};
    g.projectiles.push_back({g.position, {0, 0, -1}, 10, 12, 1});
    for (int i = 0; i < 30; i++)
    {
        g.enemies[0].position = g.position + V3{0, 0, -11};
        g.Update(.05f,
                 0,
                 0,
                 [](V3)
                 {
                     return true;
                 });
    }
    check(g.projectiles.empty() && g.enemies[0].hp == 100, "projectile travel expires at 10m");
    g = LevelOne(911);
    g.enemies = {{1, g.position + V3{0, 0, -3}, 1, 1, 100}};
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
    check(g.kills == 1 && g.enemies.empty() && g.xp >= 4,
          "automatic bolt collision awards kill XP");
    g = LevelOne(911);
    g.enemies.clear();
    g.loot.clear();
    g.hp = 30;
    g.loot = {{g.position + V3{0, 0, 2}, LootKind::Health, 28},
              {g.position + V3{0, 0, -2}, LootKind::Weapon, 1},
              {g.position + V3{1, 0, 0}, LootKind::Soul, 6}};
    for (int i = 0; i < 40; i++)
    {
        g.Collect(.05f);
    }
    check(g.loot.empty() && g.hp == 58 && g.weapon == 1 && g.xp == 6,
          "magnet collects healing, weapon and soul drops");
    g.hp = g.MaxHp();
    g.loot = {{g.position, LootKind::Health, 28}};
    g.Collect(1);
    check(g.loot.size() == 1, "full health preserves healing drops");
    g.loot.clear();
    g.kills = 0;
    FarmEnemy victim;
    victim.position = g.position;
    for (int i = 0; i < 12; i++)
    {
        g.Defeat(victim);
    }
    int stones = 0, potions = 0, weapons = 0;
    for (const auto& l : g.loot)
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
    g = LevelOne(911);
    g.enemies.clear();
    g.Spawn(true);
    g.autoFire = false;
    g.position = g.map->bossRoom + V3{0, 0, 2};
    g.enemies[0].cooldown = 0;
    g.Update(.05f,
             0,
             0,
             [](V3)
             {
                 return true;
             });
    check(g.enemies[0].windup > 0 && g.hp == 100, "boss telegraphs before damage");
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
    check(g.hp == 76, "boss telegraph resolves one hit");
    g.enemies[0].hp = 1;
    g.autoFire = true;
    g.position = g.map->bossRoom + V3{0, 0, 6};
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
    g = LevelOne(911);
    g.Hurt(10);
    g.Hurt(10);
    check(g.hp == 90, "damage invulnerability window");
    g.invulnerable = 0;
    g.Hurt(1000);
    auto old = g.position;
    g.Update(.05f,
             1,
             0,
             [](V3)
             {
                 return true;
             });
    check(g.dead && g.hp == 0 && Dot(g.position - old, g.position - old) == 0,
          "death stops combat and movement");
    return ok;
}

proto::V3 proto::LevelOne::VerificationInput() const
{
    // Deterministic test driver uses movement only: no health, damage or spawn overrides.
    V3 destination = map->bossRoom;
    float nearestLoot = 10000;
    bool hasLoot = false;
    for (const auto& item : loot)
    {
        if (item.kind == LootKind::Health && hp >= MaxHp())
        {
            continue;
        }
        float d = std::sqrt(Dot(item.position - position, item.position - position));
        if (d < nearestLoot)
        {
            nearestLoot = d;
            destination = item.position;
            hasLoot = true;
        }
    }
    const FarmEnemy* nearest = nullptr;
    float enemyDistance = 10000;
    for (const auto& e : enemies)
    {
        float d = std::sqrt(Dot(e.position - position, e.position - position));
        if (d < enemyDistance)
        {
            enemyDistance = d;
            nearest = &e;
        }
    }
    if (const auto* boss = Boss();
        boss && boss->windup > 0 && Distance(position, boss->strikePosition) < 4.5f)
    {
        V3 away = Unit(position - boss->strikePosition);
        if (Dot(away, away) < .1f)
        {
            V3 radial = Unit(position - boss->position);
            away = {-radial.z, 0, radial.x};
        }
        destination = position + away * 5;
    }
    else if (nearest && enemyDistance < (nearest->boss ? 4.7f : 2.5f))
    {
        V3 away = Unit(position - nearest->position);
        destination = position + away * 3 + V3{-away.z, 0, away.x} * 2;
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
    V3 direct = Unit(destination - position);
    if (map->LineOfSight(position, destination, .34f))
    {
        return direct;
    }
    int cell = map->Cell(position.x, position.z);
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
    if (!map->LineOfSight(position, destination, .34f))
    {
        destination = map->Center(cell);
    }
    return Unit(destination - position);
}
