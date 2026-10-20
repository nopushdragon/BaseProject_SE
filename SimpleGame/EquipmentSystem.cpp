#include "stdafx.h"
#include "CampaignWorld.h"

namespace proto
{
    void CampaignWorld::GrantEquipment(int item)
    {
        const auto* data = ItemDatabase::Get().Find(item);
        if (!data)
        {
            return;
        }
        if (Player().inventory.Add(item))
        {
            inventoryNotice = data->name + L" 획득";
        }
        else
        {
            for (auto& slot : rewardMailbox)
            {
                if (!slot)
                {
                    slot = item;
                    inventoryNotice =
                        L"가방이 가득 찼습니다. 보상은 보관되며 빈칸이 생기면 받습니다.";
                    return;
                }
            }
        }
    }

    void CampaignWorld::DeliverRewards()
    {
        for (auto& item : rewardMailbox)
        {
            if (item && Player().inventory.Add(item))
            {
                inventoryNotice = ItemDatabase::Get().Find(item)->name + L" 보관 보상 수령";
                item = 0;
            }
        }
    }

    bool CampaignWorld::DropItem(int index)
    {
        if (index < 0 || index >= Inventory::Capacity || !Player().inventory.bag[index])
        {
            return false;
        }
        V3 origin = Player().WorldPosition(), destination = origin;
        for (float distance = .5f; distance <= 4; distance += .5f)
        {
            V3 candidate = origin - Player().aim * distance;
            if (!map->CanStand(candidate) || !map->LineOfSight(origin, candidate))
            {
                break;
            }
            destination = candidate;
        }
        auto& loot = scene->Spawn<LootActor>(instance >= 0 ? dungeonRoots[instance] : overworld,
                                             destination,
                                             LootKind::Equipment,
                                             Player().inventory.bag[index]);
        loot.pickupDelay = 3;
        Player().inventory.bag[index] = 0;
        inventoryNotice = L"장비를 내려놓았습니다. 잠시 동안 자동 습득하지 않습니다.";
        DeliverRewards();
        if (persistence)
        {
            Save();
        }
        return true;
    }

    bool CampaignWorld::EquipItem(int index)
    {
        bool ok = Player().inventory.Equip(index);
        Player().hp = std::min(Player().hp, Player().MaxHp());
        Player().stamina = std::min(Player().stamina, Player().MaxStamina());
        if (ok)
        {
            Player().weaponAction.active = false;
            DeliverRewards();
        }
        if (ok && persistence)
        {
            Save();
        }
        return ok;
    }

    bool CampaignWorld::UnequipItem(int slot)
    {
        bool ok = Player().inventory.Unequip(slot);
        if (!ok)
        {
            inventoryNotice = L"장비가 없거나 가방에 빈칸이 없습니다.";
        }
        Player().hp = std::min(Player().hp, Player().MaxHp());
        Player().stamina = std::min(Player().stamina, Player().MaxStamina());
        if (ok)
        {
            Player().weaponAction.active = false;
            DeliverRewards();
        }
        if (ok && persistence)
        {
            Save();
        }
        return ok;
    }
} // namespace proto
