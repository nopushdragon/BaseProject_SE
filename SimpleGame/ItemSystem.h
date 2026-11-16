#pragma once
#include <array>
#include "CampaignData.h"
#include <string>
#include <vector>
#include <cstdint>

namespace proto
{
    enum class EquipmentSlot
    {
        Weapon,
        Body,
        Legs,
        Head
    };

    struct ItemSpec
    {
        int id = 0, model = 0;
        std::string family = "UNARMED", clip = "HUM_attack_unarmed";
        float reach = 1.15f, projectileSpeed = 0, arcCos = .7f, duration = .6f;
        EquipmentSlot slot = EquipmentSlot::Weapon;
        int tier = 0, icon = 0;
        float damage = 0, armor = 0, health = 0, stamina = 0, speed = 0;
        std::wstring name, description;
    };

    struct DropSpec
    {
        int region, item, weight;
    };

    class ItemDatabase
    {
    public:

        static const ItemDatabase& Get();
        const ItemSpec* Find(int id) const;
        int Drop(int region, uint32_t roll, bool boss, int tier = -1) const;
        int Reward(int region, bool side) const;

        const std::vector<ItemSpec>& All() const
        {
            return items;
        }

    private:

        ItemDatabase();
        std::vector<ItemSpec> items;
        std::vector<DropSpec> drops;
        std::array<std::array<int, 2>, RegionCount> rewards{};
    };

    struct Inventory
    {
        static constexpr int Capacity = 32;
        std::array<int, Capacity> bag{};
        std::array<int, 4> equipped{};
        bool Add(int item);
        bool Equip(int index);
        bool Unequip(int slot);
        int Count() const;
        bool Valid() const;
    };

    struct EquipmentStats
    {
        float damage = 0, armor = 0, health = 0, stamina = 0, speed = 0;
    };

    EquipmentStats Stats(const Inventory& inventory);
    const wchar_t* SlotName(EquipmentSlot slot);
} // namespace proto
