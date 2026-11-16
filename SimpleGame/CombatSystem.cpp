#include "stdafx.h"
#include "GameplayWorld.h"
#include "CampaignData.h"
#include "Adventurer.h"
#include "LowPoly.h"
#include "CampaignWorld.h"
#include "LocalCombatGrid.h"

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
                auto distance = map.Distances(e.home, e.aggressive ? 42 : 16);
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

    bool GameplayWorld::CanHit(ActorId source, const Actor& target) const
    {
        return source != target.Id();
    }

    void GameplayWorld::ApplyCombatHit(Actor& target, float damage, ActorId source)
    {
        if (!CanHit(source, target) || !scene->Active(target.Id()))
        {
            return;
        }
        if (auto* enemy = dynamic_cast<EnemyActor*>(&target))
        {
            if (enemy->hp <= 0)
            {
                return;
            }
            enemy->hp = std::max(0.f, enemy->hp - damage);
            enemy->flash = .12f;
            if (enemy->hp <= 0)
            {
                DefeatBy(*enemy, source);
            }
        }
        else if (target.Id() == Player().Id())
        {
            HitPlayer(damage, source);
        }
        else if (auto* campaign = dynamic_cast<CampaignWorld*>(this);
                 campaign && dynamic_cast<TownNpc*>(&target))
        {
            campaign->HitResident(target.Id(), damage, source);
        }
        else
        {
            HitAdventurer(target.Id(), damage, source);
        }
    }

    void GameplayWorld::UpdateProjectiles(float dt)
    {
        CpuSample sample(performance.projectilesMs);
        auto enemies = scene->Query<EnemyActor>(root);
        shotTimer = std::max(0.f, shotTimer - dt);
        if (Player().paperDoll && !Player().autoFire)
        {
            auto& p = Player();
            if (p.dashTime > 0 || p.dead)
            {
                p.weaponAction.active = false;
            }
            AdvanceWeaponAttack(p, p.weaponAction, dt);
            if (p.attacking && !p.weaponAction.active && p.dashTime <= 0)
            {
                BeginWeaponAttack(
                    p.weaponAction, p.inventory, p.aim, Damage(), ShotInterval() / .78f);
                p.facing = Direction(p.aim.x, p.aim.z);
                ++p.shotsFired;
            }
        }
        if ((!Player().paperDoll || Player().autoFire) &&
            (Player().autoFire || Player().attacking) && shotTimer <= 0 && Player().dashTime <= 0)
        {
            EnemyActor* target = Player().autoFire ? Target() : nullptr;
            if (target || Player().attacking)
            {
                V3 direction = target ? Unit(target->WorldPosition() - Player().WorldPosition())
                                      : Player().aim;
                auto& bolt = scene->Spawn<ProjectileActor>(root,
                                                           Player().WorldPosition(),
                                                           direction,
                                                           Range,
                                                           Damage(),
                                                           target ? target->Id() : 0);
                bolt.owner = Player().Id();
                shotTimer = ShotInterval();
                Player().shotVisual = .24f;
                Player().facing = Direction(direction.x, direction.z);
                ++Player().shotsFired;
            }
        }
        auto bolts = scene->Query<ProjectileActor>(root);
        if (bolts.empty())
        {
            return;
        }

        struct Collider
        {
            Actor* actor;
            V3 position;
            float radius;
            int kind, x, z, next;
        };

        static thread_local std::vector<Collider> colliders;
        static thread_local std::array<int, 1024> heads;
        colliders.clear();
        colliders.reserve(512);
        heads.fill(-1);
        auto bucket = [](int x, int z)
        {
            return (uint32_t(x) * 73856093u ^ uint32_t(z) * 19349663u) & 1023u;
        };
        auto insert = [&](Actor& actor, float radius, int kind)
        {
            V3 p = actor.WorldPosition();
            int x = int(std::floor(p.x / 4)), z = int(std::floor(p.z / 4));
            auto key = bucket(x, z);
            colliders.push_back({&actor, p, radius, kind, x, z, heads[key]});
            heads[key] = int(colliders.size()) - 1;
        };
        for (auto& e : enemies)
        {
            if (e.hp > 0)
            {
                insert(e, e.boss ? 1.05f : .55f, 0);
            }
        }
        for (auto& a : scene->Query<Adventurer>(root))
        {
            if (!a.Dead())
            {
                insert(a, .5f, 1);
            }
        }
        for (auto& npc : scene->Query<TownNpc>(root))
        {
            if (npc.Alive())
            {
                insert(npc, .40f, 3);
            }
        }
        if (!Player().dead)
        {
            insert(Player(), .45f, 2);
        }
        for (auto& bolt : bolts)
        {
            if (bolt.target)
            {
                if (auto* e = dynamic_cast<EnemyActor*>(scene->Find(bolt.target)); e && e->hp > 0)
                {
                    bolt.direction = Unit(e->WorldPosition() - bolt.WorldPosition());
                }
            }
            float step = std::min(bolt.speed * dt, bolt.remaining);
            V3 old = bolt.WorldPosition(), next = old + bolt.direction * step, segment = next - old;
            bolt.remaining -= step;
            float first = 2;
            ActorId hitId = 0;
            int hitOrder = INT_MAX;
            auto candidate = [&](int index)
            {
                const auto& collider = colliders[index];
                ActorId id = collider.actor->Id();
                V3 p = collider.position;
                float radius = collider.radius;
                // Earlier bolts can kill a target; never use stale health from the broad phase.
                if ((collider.kind == 0 && static_cast<EnemyActor*>(collider.actor)->hp <= 0) ||
                    (collider.kind == 1 && static_cast<Adventurer*>(collider.actor)->Dead()) ||
                    (collider.kind == 2 && (!bolt.owner || Player().dead)) ||
                    (collider.kind == 3 && !static_cast<TownNpc*>(collider.actor)->Alive()))
                {
                    return;
                }
                if (!CanHit(bolt.owner, *collider.actor) ||
                    std::abs(p.x - old.x) > std::abs(segment.x) + radius ||
                    std::abs(p.z - old.z) > std::abs(segment.z) + radius)
                {
                    return;
                }
                float denom = Dot(segment, segment);
                float t = denom > 0 ? std::clamp(Dot(p - old, segment) / denom, 0.f, 1.f) : 0;
                if (Distance(p, old + segment * t) < radius &&
                    (t < first || (t == first && index < hitOrder)) &&
                    map->LineOfSight(old, old + segment * t))
                {
                    first = t;
                    hitId = id;
                    hitOrder = index;
                }
            };
            constexpr float padding = 1.05f;
            int minX = int(std::floor((std::min(old.x, next.x) - padding) / 4)),
                maxX = int(std::floor((std::max(old.x, next.x) + padding) / 4)),
                minZ = int(std::floor((std::min(old.z, next.z) - padding) / 4)),
                maxZ = int(std::floor((std::max(old.z, next.z) + padding) / 4));
            for (int z = minZ; z <= maxZ; ++z)
            {
                for (int x = minX; x <= maxX; ++x)
                {
                    for (int index = heads[bucket(x, z)]; index >= 0; index = colliders[index].next)
                    {
                        if (colliders[index].x == x && colliders[index].z == z)
                        {
                            candidate(index);
                        }
                    }
                }
            }
            if (hitId)
            {
                ApplyCombatHit(*colliders[hitOrder].actor, bolt.damage, bolt.owner);
            }
            bolt.SetWorldPosition(next);
            if (hitId || bolt.remaining <= 0 || !map->LineOfSight(old, next))
            {
                scene->Destroy(bolt.Id());
            }
        }
    }

    void GameplayWorld::UpdateEnemies(float dt)
    {
        CpuSample sample(performance.enemiesMs);
        auto enemies = scene->Query<EnemyActor>(root);

        static thread_local LocalCombatGrid opponents;
        opponents.Clear();
        for (auto& a : scene->Query<Adventurer>(root))
        {
            if (!a.Dead())
            {
                opponents.Insert(a);
            }
        }
        for (auto& npc : scene->Query<TownNpc>(root))
        {
            if (npc.Alive())
            {
                opponents.Insert(npc);
            }
        }
        const V3 playerPosition = Player().WorldPosition();
        for (auto& e : enemies)
        {
            if (e.hp <= 0)
            {
                continue;
            }
            if (e.attackAnimationTime >= 0)
            {
                e.attackAnimationTime += dt * e.attackAnimationRate;
            }
            const V3 enemyPosition = e.WorldPosition();
            e.moving = false;
            e.dormant = false;
            e.facingHold = std::max(0.f, e.facingHold - dt);
            e.routeRetry = std::max(0.f, e.routeRetry - dt);
            e.flash = std::max(0.f, e.flash - dt);
            e.cooldown = std::max(0.f, e.cooldown - dt);
            V3 foePosition = playerPosition;
            ActorId foeId = Player().Id();
            float distance = Distance(enemyPosition, foePosition);
            const bool authored = e.species >= 0;
            const float leash = e.aggressive ? 60.f : 18.f;
            const float notice = e.aggressive ? 25.f : 16.f;
            if (authored && !e.boss)
            {
                foeId = 0;
                e.targetRefresh -= dt;
                if (e.targetRefresh <= 0)
                {
                    e.targetRefresh = .12f + float(e.spawnIndex % 5) * .011f;
                    float best = notice * notice;
                    auto consider = [&](Actor& actor, V3 position)
                    {
                        V3 delta = position - enemyPosition, fromHome = position - e.home;
                        float d = Dot(delta, delta);
                        if (d < best && Dot(fromHome, fromHome) < leash * leash &&
                            map->LineOfSight(enemyPosition, position, .26f))
                        {
                            best = d;
                            e.chaseTarget = actor.Id();
                        }
                    };
                    e.chaseTarget = 0;
                    if (!Player().dead)
                    {
                        consider(Player(), playerPosition);
                    }
                    opponents.Near(enemyPosition, notice, consider);
                }
                if (e.chaseTarget)
                {
                    auto* target = scene->Find(e.chaseTarget);
                    auto* resident = dynamic_cast<const TownNpc*>(target);
                    auto* adventurer = dynamic_cast<const Adventurer*>(target);
                    if (target && scene->Active(e.chaseTarget) &&
                        (resident     ? resident->Alive()
                         : adventurer ? !adventurer->Dead()
                                      : !Player().dead))
                    {
                        foePosition = target->WorldPosition();
                        float nextDistance = Distance(enemyPosition, foePosition);
                        if (nextDistance <= notice + 2.f && Distance(e.home, foePosition) <= leash)
                        {
                            foeId = e.chaseTarget;
                            distance = nextDistance;
                        }
                    }
                }
                if (!foeId && distance > 90 && !e.returningHome && e.windup <= 0 &&
                    Distance(enemyPosition, e.home) < 4 &&
                    (!e.aggressive || Distance(enemyPosition, TownPosition(e.region)) > 70))
                {
                    e.dormant = true;
                    e.behavior.Tick({});
                    continue;
                }
            }
            float range = authored ? e.attackRange : (e.boss ? 8.f : 1.3f);
            BtContext context;
            context.winding = e.windup > 0;
            context.threat = distance <= (e.boss ? 23.f : 19.f);
            if (authored && !e.boss)
            {
                float homeDistance = Distance(enemyPosition, e.home);
                bool detected = foeId != 0;
                if (homeDistance > leash || (e.alerted && !detected && homeDistance > 4))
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
                            if (e.aggressive && e.patrolVisit % 3 == 0)
                            {
                                V3 towardTown = TownPosition(e.region) - e.home;
                                if (Dot(towardTown, towardTown) < 85.f * 85.f)
                                {
                                    angle = std::atan2(towardTown.x, towardTown.z);
                                    radius = 9.f + float(sample % 10);
                                }
                            }
                            V3 target =
                                e.home + V3{std::sin(angle) * radius, 0, std::cos(angle) * radius};
                            if (map->CanStand(target, .36f) &&
                                map->LineOfSight(enemyPosition, target, .36f) &&
                                Distance(enemyPosition, target) > .8f)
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
                    if (auto* victim = scene->Find(e.strikeTarget);
                        victim && Distance(victim->WorldPosition(), e.strikePosition) < radius &&
                        map->LineOfSight(enemyPosition, victim->WorldPosition()))
                    {
                        ApplyCombatHit(
                            *victim, authored ? e.attackDamage : (e.boss ? 24.f : 9.f), e.Id());
                    }
                    e.strikeTarget = 0;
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
                if (e.species >= 0)
                {
                    char name[64];
                    std::snprintf(name, sizeof(name), "MON_%02d_attack", e.species);
                    if (const auto* clip = LowPolyLibrary::Get().Clip(name))
                    {
                        e.attackAnimationTime = 0;
                        e.attackAnimationRate = clip->Event("hit", .56f) / e.windup;
                    }
                }
                e.strikeTarget = foeId;
                e.strikePosition = e.boss && distance < 4.f ? e.WorldPosition() : foePosition;
                continue;
            }
            if (distance < .9f)
            {
                continue;
            }
            V3 destination = foePosition;
            if (foeId == Player().Id() && !map->LineOfSight(enemyPosition, foePosition, .36f))
            {
                int cell = map->Cell(enemyPosition.x, enemyPosition.z);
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
                if (!map->LineOfSight(enemyPosition, destination, .36f))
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
