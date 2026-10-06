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
            e.flash = std::max(0.f, e.flash - dt);
            e.cooldown = std::max(0.f, e.cooldown - dt);
            float distance = Distance(e.WorldPosition(), Player().WorldPosition());
            bool authored = e.species >= 0;
            // Distant ecology stays resident but does not run movement/pathfinding each frame.
            if (authored && !e.boss && distance > 90.f)
            {
                continue;
            }
            float range = authored ? e.attackRange : (e.boss ? 8.f : 1.3f);
            BtContext context;
            context.winding = e.windup > 0;
            context.leashed = authored && !e.boss && Distance(e.WorldPosition(), e.home) > 12;
            context.threat = distance <= (e.boss ? 23.f : 19.f);
            if (authored && !e.boss &&
                (Distance(Player().WorldPosition(), e.home) > 15 ||
                 Distance(Player().WorldPosition(), TownPosition(e.species / 4)) < TownSafeRadius))
            {
                context.threat = false;
                context.leashed = Distance(e.WorldPosition(), e.home) > 1;
            }
            context.inRange = distance < range;
            context.canAttack = e.cooldown <= 0;
            auto behavior = e.behavior.Tick(context);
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
                    V3 target = e.home;
                    if (behavior == BtAction::Patrol)
                    {
                        target = target + V3{std::sin(elapsed * .4f + e.spawnIndex) * 1.5f,
                                             0,
                                             std::cos(elapsed * .3f + e.spawnIndex) * 1.5f};
                    }
                    V3 direction = Unit(target - e.WorldPosition());
                    V3 next = e.WorldPosition() + direction * (dt * e.moveSpeed * .65f);
                    if (map->CanStand(next, .36f))
                    {
                        e.SetWorldPosition(next);
                    }
                    e.facing = Direction(direction.x, direction.z);
                }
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
            V3 direction = Unit(destination - e.WorldPosition());
            float speed =
                authored ? e.moveSpeed : (e.boss ? (e.hp < e.maxHp * .5f ? 1.85f : 1.45f) : 1.65f);
            V3 next = e.WorldPosition() + direction * (speed * dt);
            if (map->CanStand(next, .36f) && (!e.boss || Distance(next, map->bossRoom) < 8.f))
            {
                e.SetWorldPosition(next);
            }
            e.facing = Direction(direction.x, direction.z);
        }
    }
} // namespace proto
