#include "stdafx.h"
#include "GameplayWorld.h"
#include "Adventurer.h"
#include "CampaignWorld.h"
#include "LowPoly.h"

namespace proto
{
    const ItemSpec& EquippedWeapon(const Inventory& inventory)
    {
        if (const auto* item = ItemDatabase::Get().Find(inventory.equipped[0]))
        {
            return *item;
        }
        static const ItemSpec unarmed;
        return unarmed;
    }

    void GameplayWorld::BeginWeaponAttack(
        WeaponAction& action, const Inventory& inventory, V3 direction, float damage, float tempo)
    {
        action = {};
        action.profile = &EquippedWeapon(inventory);
        const auto* clip = LowPolyLibrary::Get().Clip(action.profile->clip);
        if (!clip)
        {
            return;
        }
        action.direction = Unit({direction.x, 0, direction.z});
        action.duration = std::clamp(action.profile->duration * tempo, .25f, 5.f);
        float event = clip->Event(action.profile->projectileSpeed > 0 ? "release" : "hit", -1);
        if (event < 0)
        {
            throw std::runtime_error("Weapon animation has no combat event");
        }
        action.eventTime = event / clip->duration * action.duration;
        action.damage = damage;
        action.active = true;
    }

    void GameplayWorld::AdvanceWeaponAttack(Actor& owner, WeaponAction& action, float dt)
    {
        if (!action.active)
        {
            return;
        }
        action.time += dt;
        if (!action.emitted && action.time >= action.eventTime)
        {
            action.emitted = true;
            const auto& profile = *action.profile;
            auto origin = owner.WorldPosition();
            if (profile.projectileSpeed > 0)
            {
                auto& bolt = scene->Spawn<ProjectileActor>(
                    root, origin, action.direction, profile.reach, action.damage, 0);
                bolt.owner = owner.Id();
                bolt.speed = profile.projectileSpeed;
                bolt.visualKind = profile.family == "STAFF"      ? 3
                                  : profile.family == "CROSSBOW" ? 2
                                                                 : 1;
            }
            else
            {
                auto hits = [&](const Actor& target, float radius)
                {
                    V3 delta = target.WorldPosition() - origin;
                    float distance = std::sqrt(Dot(delta, delta));
                    return CanHit(owner.Id(), target) && distance <= profile.reach + radius &&
                           (distance < .1f ||
                            Dot(Unit(delta), action.direction) >= profile.arcCos) &&
                           map->LineOfSight(origin, target.WorldPosition(), .05f);
                };
                for (auto& enemy : scene->Query<EnemyActor>(root))
                {
                    if (enemy.hp > 0 && hits(enemy, enemy.boss ? .8f : .4f))
                    {
                        ApplyCombatHit(enemy, action.damage, owner.Id());
                    }
                }
                for (auto& other : scene->Query<Adventurer>(root))
                {
                    if (!other.Dead() && hits(other, .35f))
                    {
                        ApplyCombatHit(other, action.damage, owner.Id());
                    }
                }
                for (auto& npc : scene->Query<TownNpc>(root))
                {
                    if (npc.Alive() && hits(npc, .35f))
                    {
                        ApplyCombatHit(npc, action.damage, owner.Id());
                    }
                }
                if (!Player().dead && hits(Player(), .35f))
                {
                    ApplyCombatHit(Player(), action.damage, owner.Id());
                }
            }
        }
        if (action.time >= action.duration)
        {
            action.active = false;
        }
    }
} // namespace proto
