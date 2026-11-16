#include "stdafx.h"
#include "CampaignWorld.h"
#include "LocalCombatGrid.h"
#include <chrono>
#include <iostream>

namespace proto
{
    namespace
    {
        float Length(V3 v)
        {
            return std::sqrt(Dot(v, v));
        }

        // A fixed uniform grid bounds neighbour queries independently of total world population.
        constexpr int Columns = int(WorldHalfWidth * 2 / 16) + 2,
                      Rows = int(WorldHalfDepth * 2 / 16) + 2;

        int Bucket(V3 p)
        {
            int x = int(std::floor((p.x + WorldHalfWidth) / 16)),
                z = int(std::floor((p.z + WorldHalfDepth) / 16));
            return std::clamp(z, 0, Rows - 1) * Columns + std::clamp(x, 0, Columns - 1);
        }

        struct Entry
        {
            ActorId id;
            V3 position;
            int next;
            bool adventurer;
        };
    } // namespace

    void CampaignWorld::PopulateAdventurers()
    {
        for (int r = 0; r < RegionCount; ++r)
        {
            for (int n = 0; n < 6; ++n)
            {
                V3 desired = TownPosition(r) +
                             V3{n < 2 ? -20.f + n * 8 : 52.f + (n - 2) * 6, 0, n < 2 ? 16.f : 15.f};
                for (int attempt = 0; attempt < 225; ++attempt)
                {
                    V3 p =
                        desired + V3{float(attempt % 15 - 7) * 2, 0, float(attempt / 15 - 7) * 2};
                    if (map->CanStand(p, .5f))
                    {
                        scene->Spawn<Adventurer>(overworld, r, n, p);
                        break;
                    }
                }
            }
        }
        std::cout << "[AI_PLAYERS] population=" << RegionCount * 6
                  << " decision_hz=10 grid_cell=16 query_radius=16 "
                     "no_global_pair_scan\n";
    }

    bool CampaignWorld::HitAdventurer(ActorId id, float amount, ActorId source)
    {
        auto* a = dynamic_cast<Adventurer*>(scene->Find(id));
        if (!a || a->Dead() || !scene->Active(id) || source == id)
        {
            return false;
        }
        float damage = std::min(a->hp, std::max(1.f, amount - Stats(a->inventory).armor * .35f));
        a->hp -= damage;
        a->hurtVisual = .18f;
        a->aggressor = source;
        damageTexts.push_back({a->WorldPosition(), damage, .7f});
        RecordEvent(WorldEventKind::Damage,
                    a->region,
                    L"모험가 피해",
                    a->displayName + L" · 피해 " + std::to_wstring(int(damage)),
                    source,
                    id);
        if (a->Dead())
        {
            a->hp = 0;
            a->moving = false;
            a->action = AdventurerAction::Dead;
            a->target = 0;
            if (source == Player().Id() && a->persona != 3 && !a->wanted)
            {
                playerWanted = true;
            }
            bool killedByPerson =
                source == Player().Id() || dynamic_cast<Adventurer*>(scene->Find(source));
            if (auto* killer = dynamic_cast<Adventurer*>(scene->Find(source));
                killer && killer->persona != 5)
            {
                killer->wanted = true;
            }
            RecordEvent(killedByPerson ? WorldEventKind::Murder : WorldEventKind::AdventurerDeath,
                        a->region,
                        killedByPerson ? L"모험가 살해" : L"모험가 전사",
                        a->displayName,
                        source,
                        id);
            int item = a->inventory.equipped[0];
            if (item)
            {
                scene->Spawn<LootActor>(overworld, a->WorldPosition(), LootKind::Equipment, item);
            }
            if (source == Player().Id())
            {
                GainXp(10 + a->region * 4);
            }
        }
        return true;
    }

    void CampaignWorld::DefeatBy(EnemyActor& enemy, ActorId source)
    {
        if (source == Player().Id() || !source)
        {
            Defeat(enemy);
            return;
        }
        enemy.hp = 0;
        RecordEvent(WorldEventKind::MonsterDefeated,
                    enemy.region,
                    L"세계의 몬스터 토벌",
                    MonsterName(enemy.species),
                    source,
                    enemy.Id());
        if (auto* a = dynamic_cast<Adventurer*>(scene->Find(source)))
        {
            a->hp = std::min(a->maxHp, a->hp + 8);
        }
    }

    void CampaignWorld::HitPlayer(float amount, ActorId source)
    {
        float old = Player().hp;
        Hurt(amount);
        if (Player().hp < old)
        {
            RecordEvent(WorldEventKind::Damage,
                        Region(),
                        L"등불지기 피해",
                        L"피해 " + std::to_wstring(int(old - Player().hp)),
                        source,
                        Player().Id());
            if (Player().dead && dynamic_cast<Adventurer*>(scene->Find(source)))
            {
                RecordEvent(WorldEventKind::Murder,
                            Region(),
                            L"등불지기 살해",
                            L"다른 모험가의 공격으로 사망",
                            source,
                            Player().Id());
            }
        }
    }

    void CampaignWorld::UpdateAdventurers(float dt)
    {
        if (!autonomousEnabled || instance >= 0 || Player().dead)
        {
            return;
        }
        aiTimer += dt;
        if (aiTimer < .1f)
        {
            return;
        }
        const float step = std::min(aiTimer, .15f);
        aiTimer = 0;
        auto started = std::chrono::steady_clock::now();
        ++aiTicks;
        auto adventurers = scene->Query<Adventurer>(overworld);
        // Capacity is retained across ticks. Index data contains values, never dangling pointers.
        static thread_local std::vector<Entry> entries;
        static thread_local std::array<int, Columns * Rows> heads;
        entries.clear();
        heads.fill(-1);
        entries.reserve(512);
        auto insert = [&](ActorId id, V3 p, bool ai)
        {
            int bucket = Bucket(p);
            entries.push_back({id, p, heads[bucket], ai});
            heads[bucket] = int(entries.size()) - 1;
        };
        for (const auto& e : Enemies())
        {
            if (!e.boss && e.hp > 0)
            {
                insert(e.Id(), e.WorldPosition(), false);
            }
        }
        for (const auto& a : adventurers)
        {
            if (!a.Dead())
            {
                insert(a.Id(), a.WorldPosition(), true);
            }
        }
        static thread_local LocalCombatGrid residentsGrid;
        residentsGrid.Clear();
        for (auto& npc : scene->Query<TownNpc>(overworld))
        {
            if (npc.Alive())
            {
                residentsGrid.Insert(npc);
            }
        }
        uint64_t candidates = 0;
        for (auto& a : adventurers)
        {
            a.moving = false;
            a.cooldown = std::max(0.f, a.cooldown - step);
            a.shotVisual = std::max(0.f, a.shotVisual - step);
            a.hurtVisual = std::max(0.f, a.hurtVisual - step);
            a.stamina = std::min(100.f, a.stamina + step * 15);
            if (a.Dead())
            {
                a.weaponAction.active = false;
                a.deathTime += step;
                continue;
            }
            V3 old = a.WorldPosition();
            ActorId target = 0;
            AdvanceWeaponAttack(a, a.weaponAction, step);
            float best = 16 * 16;
            V3 targetPosition;
            auto consider = [&](ActorId id, V3 p, bool ai)
            {
                ++candidates;
                if (id == a.Id())
                {
                    return;
                }
                auto* other = scene->Find(id);
                auto* person = dynamic_cast<Adventurer*>(other);
                bool retaliate = id == a.aggressor;
                bool hostile =
                    ai ? (a.persona == 3 || retaliate ||
                          (a.persona == 5 && person && (person->persona == 3 || person->wanted)))
                       : (a.persona != 1 || retaliate);
                float distance = Dot(p - old, p - old);
                if (hostile && distance < best && map->LineOfSight(old, p, .36f))
                {
                    best = distance;
                    target = id;
                    targetPosition = p;
                }
            };
            int bucket = Bucket(old), bx = bucket % Columns, bz = bucket / Columns;
            for (int z = std::max(0, bz - 1); z <= std::min(Rows - 1, bz + 1); ++z)
            {
                for (int x = std::max(0, bx - 1); x <= std::min(Columns - 1, bx + 1); ++x)
                {
                    for (int i = heads[z * Columns + x]; i >= 0; i = entries[i].next)
                    {
                        consider(entries[i].id, entries[i].position, entries[i].adventurer);
                    }
                }
            }
            if (!Player().dead && (a.persona == 3 || a.aggressor == Player().Id()))
            {
                consider(Player().Id(), Player().WorldPosition(), true);
            }
            if (a.persona == 3)
            {
                residentsGrid.Near(old,
                                   14.f,
                                   [&](Actor& actor, V3 p)
                                   {
                                       auto delta = p - old;
                                       float distance = Dot(delta, delta);
                                       if (distance < best && map->LineOfSight(old, p, .36f))
                                       {
                                           best = distance;
                                           target = actor.Id();
                                           targetPosition = p;
                                       }
                                   });
            }
            a.target = target;
            if (target)
            {
                bool fleeing = a.hp < a.maxHp * .25f;
                a.action = fleeing ? AdventurerAction::Flee
                           : dynamic_cast<EnemyActor*>(scene->Find(target))
                               ? AdventurerAction::Hunt
                               : AdventurerAction::Fight;
                a.destination = fleeing ? old + Unit(old - targetPosition) * 3.f : targetPosition;
                a.facing = Direction(targetPosition.x - old.x, targetPosition.z - old.z);
                const auto& weapon = EquippedWeapon(a.inventory);
                if (!fleeing && best < weapon.reach * weapon.reach && !a.weaponAction.active)
                {
                    BeginWeaponAttack(a.weaponAction,
                                      a.inventory,
                                      Unit(targetPosition - old),
                                      9.f + a.region * 3 + Stats(a.inventory).damage);
                    a.shotVisual = .24f;
                }
            }
            else
            {
                a.rest = std::max(0.f, a.rest - step);
                if (a.rest > 0)
                {
                    a.action = AdventurerAction::Rest;
                    a.hp = std::min(a.maxHp, a.hp + step * 2);
                    continue;
                }
                if (a.action == AdventurerAction::Wander && Length(a.destination - old) < .3f)
                {
                    a.action = AdventurerAction::Rest;
                    a.rest =
                        1.5f + float(Hash(int(a.Id()), int(a.decisions), map->seed) % 30) * .1f;
                    continue;
                }
                if (a.action != AdventurerAction::Wander)
                {
                    a.action = AdventurerAction::Rest;
                    a.rest = 1;
                    for (int attempt = 0; attempt < 8; ++attempt)
                    {
                        auto h = Hash(int(a.Id()), int(++a.decisions), map->seed);
                        float angle = (h % 1024) * Pi / 512, radius = 4.f + (h >> 12) % 23;
                        V3 p = a.home + V3{std::cos(angle) * radius, 0, std::sin(angle) * radius};
                        if (map->CanStand(p, .4f) && map->LineOfSight(old, p, .36f))
                        {
                            a.destination = p;
                            a.action = AdventurerAction::Wander;
                            a.rest = 0;
                            break;
                        }
                    }
                }
            }
            bool move = a.action == AdventurerAction::Wander ||
                        a.action == AdventurerAction::Flee ||
                        (target && best > std::pow(EquippedWeapon(a.inventory).reach * .8f, 2.f));
            if (move && !a.weaponAction.active)
            {
                V3 delta = a.destination - old;
                float speed = a.action == AdventurerAction::Flee && a.stamina > 5 ? 5.5f : 2.7f;
                if (speed > 3)
                {
                    a.stamina = std::max(0.f, a.stamina - step * 30);
                }
                int steps = std::max(1, int(std::ceil(speed * step / .18f)));
                V3 movement = Unit(delta) * (std::min(Length(delta), speed * step) / steps);
                for (int i = 0; i < steps; ++i)
                {
                    V3 next = a.WorldPosition() + movement;
                    if (!map->CanStand(next, .36f))
                    {
                        break;
                    }
                    a.SetWorldPosition(next);
                }
                a.moving = Length(a.WorldPosition() - old) > .001f;
                if (a.moving)
                {
                    a.walkTime += step;
                    if (!target)
                    {
                        a.facing = Direction(delta.x, delta.z);
                    }
                }
                else
                {
                    a.rest = 1;
                    a.action = AdventurerAction::Rest;
                }
            }
        }
        aiCandidates = candidates;
        aiMilliseconds =
            std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started)
                .count();
        if (aiTicks == 1 || aiTicks % 300 == 0)
        {
            std::cout << "[AI_PLAYERS] tick=" << aiTicks << " actors=" << adventurers.size()
                      << " neighbor_tests=" << candidates << " cpu_ms=" << aiMilliseconds
                      << " grid_entries=" << entries.size() << '\n';
        }
    }
} // namespace proto
