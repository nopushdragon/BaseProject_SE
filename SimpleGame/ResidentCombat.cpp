#include "stdafx.h"
#include "CampaignWorld.h"
#include "LocalCombatGrid.h"

namespace proto
{
    bool TownNpc::Defender() const
    {
        int job = resident % 22;
        return !child && ((role == 0 && region == FinalRegion) ||
                          (role == 2 && (job == 2 || job == 8 || job == 14 || job == 20)));
    }

    bool TownNpc::Healer() const
    {
        return role == 2 && !child && (resident % 22 == 9 || resident % 22 == 19);
    }

    bool CampaignWorld::CanHit(ActorId source, const Actor& target) const
    {
        if (source == target.Id())
        {
            return false;
        }
        auto* attacker = source ? scene->Find(source) : nullptr;
        if (const auto* resident = dynamic_cast<const TownNpc*>(&target))
        {
            auto* raider = dynamic_cast<const Adventurer*>(attacker);
            return resident->Alive() &&
                   ((playerWanted && source == Player().Id() && resident->Defender()) ||
                    dynamic_cast<const EnemyActor*>(attacker) ||
                    (raider && (raider->persona == 3 || raider->wanted)));
        }
        if (dynamic_cast<const TownNpc*>(attacker))
        {
            auto* adventurer = dynamic_cast<const Adventurer*>(&target);
            return (playerWanted && target.Id() == Player().Id()) ||
                   dynamic_cast<const EnemyActor*>(&target) ||
                   (adventurer && (adventurer->persona == 3 || adventurer->wanted));
        }
        if (dynamic_cast<const EnemyActor*>(attacker))
        {
            return !dynamic_cast<const EnemyActor*>(&target);
        }
        return true;
    }

    bool CampaignWorld::HitResident(ActorId id, float amount, ActorId source)
    {
        auto* npc = dynamic_cast<TownNpc*>(scene->Find(id));
        if (!npc || !npc->Alive() || !scene->Active(id) || !CanHit(source, *npc))
        {
            return false;
        }
        float damage = std::min(npc->hp, amount * (npc->Defender() ? .70f : 1.f));
        npc->hp -= damage;
        npc->hurtTime = .22f;
        npc->aggressor = source;
        damageTexts.push_back({npc->WorldPosition(), damage, .7f});
        if (auto* attacker = dynamic_cast<Adventurer*>(scene->Find(source)))
        {
            attacker->wanted = true;
        }
        if (!npc->Alive())
        {
            npc->defense.active = false;
            npc->downTime = 14.f;
            npc->moving = false;
        }
        RecordEvent(WorldEventKind::Damage,
                    npc->region,
                    npc->Alive() ? L"주민 피해" : L"주민 전투불능",
                    npc->DisplayName(),
                    source,
                    id);
        return true;
    }

    void CampaignWorld::UpdateResidents(float dt)
    {
        npcTimer += dt;
        if (npcTimer < .1f)
        {
            return;
        }
        CpuSample sample(performance.residentsMs);
        float step = npcTimer;
        npcTimer = 0;
        static thread_local LocalCombatGrid threats, allies;
        threats.Clear();
        allies.Clear();
        for (auto& enemy : Enemies())
        {
            if (enemy.hp > 0 && !enemy.boss)
            {
                threats.Insert(enemy);
            }
        }
        for (auto& a : scene->Query<Adventurer>(overworld))
        {
            if (!a.Dead() && (a.persona == 3 || a.wanted))
            {
                threats.Insert(a);
            }
        }
        if (playerWanted && !Player().dead)
        {
            threats.Insert(Player());
        }
        auto people = scene->Query<TownNpc>(overworld);
        for (auto& npc : people)
        {
            if (npc.Alive() && npc.hp < 65)
            {
                allies.Insert(npc);
            }
        }
        for (auto& npc : people)
        {
            npc.hurtTime = std::max(0.f, npc.hurtTime - step);
            npc.defenseCooldown = std::max(0.f, npc.defenseCooldown - step);
            if (!npc.Alive())
            {
                npc.downTime -= step;
                if (npc.downTime <= 0)
                {
                    npc.hp = 65;
                    npc.aggressor = 0;
                    npc.SetWorldPosition(npc.home);
                }
                continue;
            }
            const V3 p = npc.WorldPosition();
            Actor* target = nullptr;
            V3 danger{};
            float best = npc.Defender() ? 14.f * 14 : 9.f * 9;
            threats.Near(p,
                         14.f,
                         [&](Actor& other, V3 next)
                         {
                             auto* enemy = dynamic_cast<EnemyActor*>(&other);
                             auto* a = dynamic_cast<Adventurer*>(&other);
                             V3 delta = p - next;
                             float distance = Dot(delta, delta);
                             if (distance < best &&
                                 ((enemy && enemy->hp > 0) || (a && !a->Dead()) ||
                                  (playerWanted && other.Id() == Player().Id())) &&
                                 map->LineOfSight(p, next, .25f))
                             {
                                 best = distance;
                                 target = &other;
                                 danger = next;
                             }
                         });
            AdvanceWeaponAttack(npc, npc.defense, step);
            if (npc.defense.active)
            {
                npc.moving = false;
                continue;
            }
            if (target && npc.Defender())
            {
                V3 delta = danger - p;
                npc.facing = Direction(delta.x, delta.z);
                if (!npc.defenseGear.equipped[0])
                {
                    int job = npc.resident % 22;
                    const char* family = job == 8 || job == 20 ? "BOW" : "SWORD";
                    for (const auto& item : ItemDatabase::Get().All())
                    {
                        if (item.family == family && item.tier == 0)
                        {
                            npc.defenseGear.equipped[0] = item.id;
                            break;
                        }
                    }
                }
                auto& weapon = EquippedWeapon(npc.defenseGear);
                V3 fromWork = p - npc.workplace;
                if (best <= weapon.reach * weapon.reach && npc.defenseCooldown <= 0)
                {
                    BeginWeaponAttack(
                        npc.defense, npc.defenseGear, Unit(delta), 11.f + CompletedTowns() * 1.3f);
                    npc.defenseCooldown = 1.5f;
                    npc.moving = false;
                }
                else if (best > weapon.reach * weapon.reach && Dot(fromWork, fromWork) < 16 * 16)
                {
                    V3 next = p + Unit(delta) * (step * 2.9f);
                    npc.moving = map->CanStand(next, .35f);
                    if (npc.moving)
                    {
                        npc.SetWorldPosition(next);
                    }
                }
                else
                {
                    npc.moving = false;
                }
                continue;
            }
            if (npc.Healer() && !target)
            {
                allies.Near(p,
                            5.f,
                            [&](Actor& other, V3 location)
                            {
                                auto& wounded = static_cast<TownNpc&>(other);
                                auto delta = p - location;
                                if (wounded.Alive() && Dot(delta, delta) < 25)
                                {
                                    wounded.hp = std::min(65.f, wounded.hp + step * 2.f);
                                }
                            });
            }
            if (!target)
            {
                npc.hp = std::min(65.f, npc.hp + step);
            }
            npc.Tick(step, elapsed, Player().WorldPosition(), *map, danger, target != nullptr);
        }
    }
} // namespace proto
