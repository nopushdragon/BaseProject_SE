#include "stdafx.h"
#include "ItemSystem.h"
#include "LowPoly.h"
#include <Windows.h>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <iostream>
#include <stdexcept>
#include <cmath>

namespace proto
{
    namespace
    {
        std::wstring Wide(const std::string& value)
        {
            int count = MultiByteToWideChar(
                CP_UTF8, MB_ERR_INVALID_CHARS, value.data(), int(value.size()), nullptr, 0);
            if (!count && !value.empty())
            {
                throw std::runtime_error("Invalid item UTF-8");
            }
            std::wstring out(count, L' ');
            MultiByteToWideChar(
                CP_UTF8, MB_ERR_INVALID_CHARS, value.data(), int(value.size()), out.data(), count);
            return out;
        }

        std::vector<std::vector<std::string>> ReadTable(const wchar_t* name)
        {
            wchar_t executable[MAX_PATH]{};
            GetModuleFileNameW(nullptr, executable, MAX_PATH);
            std::ifstream file(std::filesystem::path(executable).parent_path() / "Assets" / name);
            if (!file)
            {
                throw std::runtime_error("Required RPG data table is missing");
            }
            std::vector<std::vector<std::string>> rows;
            std::string line;
            std::getline(file, line);
            while (std::getline(file, line))
            {
                if (!line.empty() && line.back() == '\r')
                {
                    line.pop_back();
                }
                if (line.empty())
                {
                    continue;
                }
                std::istringstream stream(line);
                std::vector<std::string> row;
                while (std::getline(stream, line, ','))
                {
                    row.push_back(line);
                }
                rows.push_back(std::move(row));
            }
            return rows;
        }
    } // namespace

    ItemDatabase::ItemDatabase()
    {
        for (const auto& row : ReadTable(L"items.csv"))
        {
            if (row.size() != 12)
            {
                throw std::runtime_error("Invalid item table row");
            }
            ItemSpec item;
            item.id = std::stoi(row[0]);
            int slot = std::stoi(row[1]);
            item.slot = EquipmentSlot(slot);
            item.tier = std::stoi(row[2]);
            item.icon = std::stoi(row[3]);
            item.damage = std::stof(row[4]);
            item.armor = std::stof(row[5]);
            item.health = std::stof(row[6]);
            item.stamina = std::stof(row[7]);
            item.speed = std::stof(row[8]);
            item.name = L"[T" + std::to_wstring(item.tier + 1) + L"] " + Wide(row[9]);
            item.description = Wide(row[10]);
            if (item.id != int(items.size()) + 1 || slot < 0 || slot > 3 || item.tier < 0 ||
                item.tier > 3 || item.icon < 0 || item.icon >= 16 || item.damage < 0 ||
                item.armor < 0 || item.health < 0 || item.stamina < 0 || item.speed < 0 ||
                !std::isfinite(item.damage + item.armor + item.health + item.stamina +
                               item.speed) ||
                row[11] != "1")
            {
                throw std::runtime_error("Invalid item values");
            }
            items.push_back(std::move(item));
        }
        for (const auto& row : ReadTable(L"equipment-models.csv"))
        {
            if (row.size() != 8)
            {
                throw std::runtime_error("Invalid model binding");
            }
            int id = std::stoi(row[0]);
            if (!Find(id) || items[id - 1].model)
            {
                throw std::runtime_error("Invalid/duplicate item binding");
            }
            auto& item = items[id - 1];
            item.model = std::stoi(row[1]);
            item.family = row[2];
            item.clip = row[3];
            item.reach = std::stof(row[4]);
            item.projectileSpeed = std::stof(row[5]);
            item.arcCos = std::stof(row[6]);
            item.duration = std::stof(row[7]);
            const auto& assets = LowPolyLibrary::Get();
            if (!assets.Model(item.model) || !assets.Clip(item.clip) ||
                !std::isfinite(item.reach + item.projectileSpeed + item.arcCos + item.duration) ||
                item.reach < 0 || item.reach > 30 || item.projectileSpeed < 0 ||
                item.projectileSpeed > 100 || item.arcCos < -1 || item.arcCos > 1 ||
                (item.slot == EquipmentSlot::Weapon && (item.duration <= 0 || item.duration > 5)))
            {
                throw std::runtime_error("Invalid item model/attack profile");
            }
        }
        for (const auto& item : items)
        {
            if (!item.model)
            {
                throw std::runtime_error("Unbound equipment model");
            }
        }
        for (const auto& row : ReadTable(L"loot-tables.csv"))
        {
            if (row.size() != 3)
            {
                throw std::runtime_error("Invalid drop table row");
            }
            DropSpec d{std::stoi(row[0]), std::stoi(row[1]), std::stoi(row[2])};
            if (d.region < 0 || d.region >= RegionCount || !Find(d.item) || d.weight <= 0)
            {
                throw std::runtime_error("Invalid drop table reference");
            }
            drops.push_back(d);
        }
        for (const auto& row : ReadTable(L"quest-rewards.csv"))
        {
            if (row.size() != 3)
            {
                throw std::runtime_error("Invalid reward table row");
            }
            int r = std::stoi(row[0]), main = std::stoi(row[1]), side = std::stoi(row[2]);
            if (r < 0 || r >= RegionCount || !Find(main) || !Find(side))
            {
                throw std::runtime_error("Invalid quest reward reference");
            }
            rewards[r] = {main, side};
        }
        for (int r = 0; r < RegionCount; ++r)
        {
            if (!rewards[r][0] || !rewards[r][1] ||
                std::none_of(drops.begin(),
                             drops.end(),
                             [r](auto d)
                             {
                                 return d.region == r;
                             }))
            {
                throw std::runtime_error("Missing regional RPG table");
            }
        }
        std::cout << "[ITEMS] items=" << items.size()
                  << " slots=4 capacity=32 tables=validated load=once\n";
    }

    const ItemDatabase& ItemDatabase::Get()
    {
        static ItemDatabase data;
        return data;
    }

    const ItemSpec* ItemDatabase::Find(int id) const
    {
        return id > 0 && id <= int(items.size()) ? &items[id - 1] : nullptr;
    }

    int ItemDatabase::Drop(int region, uint32_t roll, bool boss, int tier) const
    {
        // Normal kills: 35%. Bosses always choose from the regional weighted table.
        if (!boss && roll % 100 >= 35)
        {
            return 0;
        }
        int total = 0;
        for (auto d : drops)
        {
            if (d.region == region && (tier < 0 || Find(d.item)->tier == tier))
            {
                total += d.weight;
            }
        }
        if (!total)
        {
            // Some authored regional tables omit a tier. Choose from its complete catalog pool.
            if (tier >= 0)
            {
                auto matches = std::count_if(items.begin(),
                                             items.end(),
                                             [tier](const auto& item)
                                             {
                                                 return item.tier == tier;
                                             });
                if (matches > 0)
                {
                    auto index = (roll / 100) % matches;
                    for (const auto& item : items)
                    {
                        if (item.tier == tier && index-- == 0)
                        {
                            return item.id;
                        }
                    }
                }
            }
            return 0;
        }
        int choice = int((roll / 100) % total);
        for (auto d : drops)
        {
            if (d.region == region && (tier < 0 || Find(d.item)->tier == tier))
            {
                if (choice < d.weight)
                {
                    return d.item;
                }
                choice -= d.weight;
            }
        }
        return 0;
    }

    int ItemDatabase::Reward(int region, bool side) const
    {
        return rewards.at(region)[side ? 1 : 0];
    }

    bool Inventory::Add(int item)
    {
        if (!ItemDatabase::Get().Find(item))
        {
            return false;
        }
        for (auto& cell : bag)
        {
            if (!cell)
            {
                cell = item;
                return true;
            }
        }
        return false;
    }

    bool Inventory::Equip(int index)
    {
        if (index < 0 || index >= Capacity)
        {
            return false;
        }
        const auto* item = ItemDatabase::Get().Find(bag[index]);
        if (!item)
        {
            return false;
        }
        std::swap(equipped[size_t(item->slot)], bag[index]);
        return true;
    }

    bool Inventory::Unequip(int slot)
    {
        if (slot < 0 || slot >= 4 || !equipped[slot])
        {
            return false;
        }
        if (!Add(equipped[slot]))
        {
            return false;
        }
        equipped[slot] = 0;
        return true;
    }

    int Inventory::Count() const
    {
        return int(std::count_if(bag.begin(),
                                 bag.end(),
                                 [](int id)
                                 {
                                     return id != 0;
                                 }));
    }

    bool Inventory::Valid() const
    {
        for (int id : bag)
        {
            if (id && !ItemDatabase::Get().Find(id))
            {
                return false;
            }
        }
        for (int s = 0; s < 4; ++s)
        {
            const auto* item = ItemDatabase::Get().Find(equipped[s]);
            if (equipped[s] && (!item || int(item->slot) != s))
            {
                return false;
            }
        }
        return true;
    }

    EquipmentStats Stats(const Inventory& inventory)
    {
        EquipmentStats result;
        for (int id : inventory.equipped)
        {
            if (const auto* item = ItemDatabase::Get().Find(id))
            {
                result.damage += item->damage;
                result.armor += item->armor;
                result.health += item->health;
                result.stamina += item->stamina;
                result.speed += item->speed;
            }
        }
        return result;
    }

    const wchar_t* SlotName(EquipmentSlot slot)
    {
        static const wchar_t* names[] = {L"무기", L"상의", L"하의", L"모자"};
        return names[int(slot)];
    }
} // namespace proto
