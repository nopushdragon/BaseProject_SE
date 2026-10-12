#include "stdafx.h"
#include "GameplayWorld.h"
#include "CampaignData.h"

namespace proto
{
    namespace
    {
        float Distance(V3 a, V3 b)
        {
            return std::sqrt(Dot(a - b, a - b));
        }

        V3 HomeWaypoint(EnemyActor& e, const FarmingMap& map)
        {
            if (map.LineOfSight(e.WorldPosition(), e.home, .36f))
            {
                e.returnRoute.clear();
                e.returnWaypoint = 0;
                return e.home;
            }
            if (e.returnRoute.empty() && e.routeRetry <= 0)
            {
                e.routeRetry = 1.f;
                auto distance = map.Distances(e.home, 16);
                int cell = map.Cell(e.WorldPosition().x, e.WorldPosition().z);
                if (cell >= 0 && distance[cell] >= 0)
                {
                    e.returnRoute.push_back(map.Center(cell));
                    for (int step = 0; step < 64 && distance[cell] > 0; ++step)
                    {
                        int best = cell;
                        for (auto delta : {std::pair<int, int>{1, 0}, {-1, 0}, {0, 1}, {0, -1}})
                        {
                            int x = cell % map.dimension + delta.first,
                                z = cell / map.dimension + delta.second;
                            if (!map.Open(x, z))
                            {
                                continue;
                            }
                            int next = z * map.dimension + x;
                            if (distance[next] >= 0 && distance[next] < distance[best])
                            {
                                best = next;
                            }
                        }
                        if (best == cell)
                        {
                            break;
                        }
                        cell = best;
                        e.returnRoute.push_back(map.Center(cell));
                    }
                    e.returnRoute.push_back(e.home);
                    e.returnWaypoint = 0;
                }
            }
            while (e.returnWaypoint < e.returnRoute.size() &&
                   Distance(e.WorldPosition(), e.returnRoute[e.returnWaypoint]) < .03f)
            {
                ++e.returnWaypoint;
            }
            return e.returnWaypoint < e.returnRoute.size() ? e.returnRoute[e.returnWaypoint]
                                                           : e.WorldPosition();
        }
    } // namespace

    void GameplayWorld::UpdateProjectiles(float dt)
    {
        auto enemies = scene->Query<EnemyActor>(root);
        shotTimer = std::max(0.f, shotTimer - dt);
        if (Player().autoFire && shotTimer <= 0)
        {
            if (auto* target = Target())
            {
                V3 direction = Unit(target->WorldPosition() - Player().WorldPosition());
                scene->Spawn<ProjectileActor>(
                    root, Player().WorldPosition(), direction, Range, Damage(), target->Id());
                shotTimer = ShotInterval();
                Player().shotVisual = .24f;
                Player().facing = Direction(direction.x, direction.z);
                ++Player().shotsFired;
            }
        }
        auto projectiles = scene->Query<ProjectileActor>(root);
        for (auto it = projectiles.begin(); it != projectiles.end();)
        {
            EnemyActor* target = nullptr;
            for (auto& e : enemies)
            {
                if (e.Id() == it->target && e.hp > 0)
                {
                    target = &e;
                    break;
                }
            }
            if (target)
            {
                it->direction = Unit(target->WorldPosition() - it->WorldPosition());
            }
            float step = std::min(14.f * dt, it->remaining);
            V3 old = it->WorldPosition(), next = old + it->direction * step;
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
                    float t =
                        denom > 0
                            ? std::clamp(Dot(e.WorldPosition() - old, segment) / denom, 0.f, 1.f)
                            : 0;
                    if (Distance(e.WorldPosition(), old + segment * t) < (e.boss ? 1.05f : .55f))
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
            it->SetWorldPosition(next);
            if (hit || it->remaining <= 0)
            {
                scene->Destroy(it->Id());
                ++it;
            }
            else
            {
                ++it;
            }
        }
    }

    void GameplayWorld::UpdateEnemies(float dt)
    {
        auto enemies = scene->Query<EnemyActor>(root);
        for (auto& e : enemies)
        {
            e.moving = false;
            e.dormant = false;
            e.facingHold = std::max(0.f, e.facingHold - dt);
            e.routeRetry = std::max(0.f, e.routeRetry - dt);
            e.flash = std::max(0.f, e.flash - dt);
            e.cooldown = std::max(0.f, e.cooldown - dt);
            float distance = Distance(e.WorldPosition(), Player().WorldPosition());
            bool authored = e.species >= 0;
            // Distant ecology stays resident but does not run movement/pathfinding each frame.
            if (authored && !e.boss && distance > 90.f)
            {
                e.dormant = true;
                e.windup = 0;
                e.behavior.Tick({});
                continue;
            }
            float range = authored ? e.attackRange : (e.boss ? 8.f : 1.3f);
            BtContext context;
            context.winding = e.windup > 0;
            context.threat = distance <= (e.boss ? 23.f : 19.f);
            if (authored && !e.boss)
            {
                float homeDistance = Distance(e.WorldPosition(), e.home);
                bool safeTown = Distance(Player().WorldPosition(), TownPosition(e.species / 4)) <
                                TownSafeRadius;
                bool detected =
                    !safeTown && distance < (e.alerted ? 22.f : 18.f) &&
                    Distance(Player().WorldPosition(), e.home) < (e.alerted ? 17.f : 15.f);
                if (detected && !e.alerted)
                {
                    detected = map->LineOfSight(e.WorldPosition(), Player().WorldPosition(), .36f);
                }
                if (homeDistance > 12 || (e.alerted && !detected))
                {
                    e.returningHome = true;
                    e.patrolActive = false;
                }
                if (e.returningHome && homeDistance <= .35f)
                {
                    e.returningHome = false;
                    e.returnRoute.clear();
                    e.returnWaypoint = 0;
                    e.restTime = 2.f;
                }
                context.leashed = e.returningHome;
                context.threat = detected && !e.returningHome;
                e.alerted = context.threat;
                if (context.threat)
                {
                    e.patrolActive = false;
                    e.restTime = 1.5f;
                }
                else if (!e.returningHome && !context.winding)
                {
                    e.restTime = std::max(0.f, e.restTime - dt);
                    if (!e.patrolActive && e.restTime <= 0)
                    {
                        // One persistent destination per excursion; no moving sine target.
                        for (int attempt = 0; attempt < 8; ++attempt)
                        {
                            uint32_t sample = Hash(e.spawnIndex, int(++e.patrolVisit), map->seed);
                            float angle = float(sample % 1024) * (2 * Pi / 1024);
                            float radius = 2.f + float((sample >> 10) % 20) * .1f;
                            V3 target =
                                e.home + V3{std::sin(angle) * radius, 0, std::cos(angle) * radius};
                            if (map->CanStand(target, .36f) &&
                                map->LineOfSight(e.WorldPosition(), target, .36f) &&
                                Distance(e.WorldPosition(), target) > .8f)
                            {
                                e.patrolTarget = target;
                                e.patrolActive = true;
                                break;
                            }
                        }
                        if (!e.patrolActive)
                        {
                            e.restTime = 2.f;
                        }
                    }
                    context.walking = e.patrolActive;
                }
            }
            context.inRange = distance < range;
            context.canAttack = e.cooldown <= 0;
            auto behavior = e.behavior.Tick(context);
            auto moveToward = [&](V3 target, float speed)
            {
                V3 old = e.WorldPosition(), delta = target - old;
                float remaining = Distance(target, old);
                if (remaining < .02f)
                {
                    return false;
                }
                V3 direction = delta * (1.f / remaining);
                V3 next = old + direction * std::min(remaining, speed * dt);
                if (!map->CanStand(next, .36f) || (e.boss && Distance(next, map->bossRoom) >= 8.f))
                {
                    return false;
                }
                e.SetWorldPosition(next);
                e.moving = true;
                e.walkTime += dt;
                // Keep facing while stopped/blocked; hysteresis stabilizes adjacent 8-way sectors.
                float angle = e.facing * Pi / 4;
                V3 facingVector{std::sin(angle), 0, std::cos(angle)};
                if (e.facingHold <= 0 && Dot(facingVector, direction) < std::cos(Pi * 32.f / 180.f))
                {
                    e.facing = Direction(direction.x, direction.z);
                    e.facingHold = .18f;
                }
                return true;
            };
            if (behavior == BtAction::ResolveAttack)
            {
                e.windup = std::max(0.f, e.windup - dt);
                if (e.windup == 0)
                {
                    float radius = authored ? e.attackRadius : (e.boss ? 3.6f : 1.5f);
                    if (Distance(Player().WorldPosition(), e.strikePosition) < radius &&
                        map->LineOfSight(e.WorldPosition(), Player().WorldPosition()))
                    {
                        Hurt(authored ? e.attackDamage : (e.boss ? 24.f : 9.f));
                    }
                    e.cooldown = e.boss ? (e.hp < e.maxHp * .5f ? 1.55f : 2.35f) : 1.25f;
                }
                continue;
            }
            if (behavior == BtAction::ReturnHome || behavior == BtAction::Patrol)
            {
                if (authored)
                {
                    V3 target =
                        behavior == BtAction::Patrol ? e.patrolTarget : HomeWaypoint(e, *map);
                    bool moved = moveToward(target, e.moveSpeed * .65f);
                    if (behavior == BtAction::Patrol &&
                        (!moved || Distance(target, e.WorldPosition()) < .12f))
                    {
                        e.patrolActive = false;
                        e.restTime =
                            1.2f +
                            float(Hash(e.spawnIndex, int(e.patrolVisit), map->seed) % 24) * .1f;
                    }
                }
                continue;
            }
            if (behavior == BtAction::Idle)
            {
                continue;
            }
            if (behavior == BtAction::Attack)
            {
                e.windup = e.boss ? 1.10f : .48f;
                e.strikePosition =
                    e.boss && distance < 4.f ? e.WorldPosition() : Player().WorldPosition();
                continue;
            }
            if (distance < .9f)
            {
                continue;
            }
            V3 destination = Player().WorldPosition();
            if (!map->LineOfSight(e.WorldPosition(), Player().WorldPosition(), .36f))
            {
                int cell = map->Cell(e.WorldPosition().x, e.WorldPosition().z);
                if (cell < 0)
                {
                    continue;
                }
                int best = cell, x = cell % map->dimension, z = cell / map->dimension;
                for (auto offset : {std::pair<int, int>{1, 0}, {-1, 0}, {0, 1}, {0, -1}})
                {
                    int X = x + offset.first, Z = z + offset.second;
                    if (!map->Open(X, Z))
                    {
                        continue;
                    }
                    int candidate = Z * map->dimension + X;
                    if (flow[candidate] >= 0 && (flow[best] < 0 || flow[candidate] < flow[best]))
                    {
                        best = candidate;
                    }
                }
                destination = map->Center(best);
                if (!map->LineOfSight(e.WorldPosition(), destination, .36f))
                {
                    destination = map->Center(cell);
                }
            }
            float speed =
                authored ? e.moveSpeed : (e.boss ? (e.hp < e.maxHp * .5f ? 1.85f : 1.45f) : 1.65f);
            moveToward(destination, speed);
        }
    }
} // namespace proto
