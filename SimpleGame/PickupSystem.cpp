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

    void GameplayWorld::Collect(float dt)
    {
        auto loot = scene->Query<LootActor>(root);
        for (auto it = loot.begin(); it != loot.end();)
        {
            it->pickupDelay = std::max(0.f, it->pickupDelay - dt);
            if (it->pickupDelay > 0)
            {
                ++it;
                continue;
            }
            float d = Distance(it->WorldPosition(), Player().WorldPosition());
            bool useful = it->kind != LootKind::Health || Player().hp < MaxHp();
            if (it->kind == LootKind::Equipment &&
                Player().inventory.Count() >= Inventory::Capacity)
            {
                useful = false;
            }
            if (useful && d < MagnetRange() &&
                map->LineOfSight(it->WorldPosition(), Player().WorldPosition()))
            {
                float step = std::min(d, dt * (5.f + (MagnetRange() - d) * 3));
                it->SetWorldPosition(it->WorldPosition() +
                                     Unit(Player().WorldPosition() - it->WorldPosition()) * step);
            }
            if (useful && Distance(it->WorldPosition(), Player().WorldPosition()) < .55f)
            {
                if (it->kind == LootKind::Soul)
                {
                    GainXp(it->value);
                    ++souls;
                }
                if (it->kind == LootKind::Health)
                {
                    Player().hp = std::min(MaxHp(), Player().hp + it->value);
                    ++heals;
                    notice = "Health restored.";
                    noticeTime = 2;
                }
                if (it->kind == LootKind::Weapon)
                {
                    Player().weapon += it->value;
                    notice = "WEAPON ENHANCED: +5 bolt damage per rank.";
                    noticeTime = 3;
                }
                if (it->kind == LootKind::Equipment)
                {
                    Player().inventory.Add(it->value);
                }
                scene->Destroy(it->Id());
                ++it;
            }
            else
            {
                ++it;
            }
        }
    }
} // namespace proto
