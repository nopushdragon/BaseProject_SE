#include "stdafx.h"
#include "CampaignWorld.h"
#include <Windows.h>
#include <fstream>
#include <iostream>

namespace proto
{
    bool CampaignWorld::Save() const
    {
        if (!persistence)
        {
            return true;
        }
        std::error_code error;
        std::filesystem::create_directories(savePath.parent_path(), error);
        auto temporary = savePath;
        temporary += "." + std::to_string(GetCurrentProcessId()) + ".tmp";
        std::ofstream out(temporary);
        out << "LAST_LANTERN_CAMPAIGN 3 " << overworldMap->seed << '\n';
        // Resume in the last safe village, never inside a missing or already-cleared instance.
        out << Player().level << ' ' << Player().xp << ' ' << Player().weapon << ' ' << checkpoint
            << ' ' << hope << '\n';
        for (int r = 0; r < 6; ++r)
        {
            out << mainStage[r] << ' ' << sideStage[r] << ' ' << sideChoice[r] << ' '
                << bossDefeated[r] << ' ' << mainChoice[r] << '\n';
        }
        for (int id : Player().inventory.bag)
        {
            out << id << ' ';
        }
        out << '\n';
        for (int id : Player().inventory.equipped)
        {
            out << id << ' ';
        }
        out << '\n';
        for (int id : rewardMailbox)
        {
            out << id << ' ';
        }
        out << '\n';
        out.close();
        bool saved = bool(out) &&
                     MoveFileExW(temporary.c_str(), savePath.c_str(), MOVEFILE_REPLACE_EXISTING);
        if (!saved)
        {
            std::cerr << "[CAMPAIGN] Save failed: " << savePath.string() << '\n';
        }
        return saved;
    }

    bool CampaignWorld::Load()
    {
        std::ifstream in(savePath);
        if (!in)
        {
            return false;
        }
        std::string magic;
        int version, level, xp, weapon, town, savedHope;
        uint32_t seed;
        std::array<int, 6> main{}, side{}, choice{}, boss{}, mainDecision{};
        if (!(in >> magic >> version >> seed >> level >> xp >> weapon >> town >> savedHope) ||
            magic != "LAST_LANTERN_CAMPAIGN" || (version < 1 || version > 3) ||
            seed != overworldMap->seed)
        {
            return false;
        }
        if (level < 1 || level > 20 || xp < 0 || xp > 300 || weapon < 0 || weapon > 20 ||
            town < 0 || town > 5 || savedHope < 0 || savedHope > 12)
        {
            return false;
        }
        for (int r = 0; r < 6; ++r)
        {
            if (!(in >> main[r] >> side[r] >> choice[r] >> boss[r] >> mainDecision[r]))
            {
                return false;
            }
            if (main[r] < 0 || main[r] > 5 || side[r] < 0 || side[r] > 3 || choice[r] < 0 ||
                choice[r] > 2 || boss[r] != (main[r] >= 4) || (side[r] == 3) != (choice[r] > 0))
            {
                return false;
            }
            if (mainDecision[r] < 0 || mainDecision[r] > 2)
            {
                return false;
            }
            if (r > 0 && main[r] > 0 && main[r - 1] != 5)
            {
                return false;
            }
        }
        int unlocked = 0;
        while (unlocked < 5 && main[unlocked] == 5)
        {
            ++unlocked;
        }
        if (town > unlocked)
        {
            return false;
        }
        int expectedHope = 0;
        for (int r = 0; r < 6; ++r)
        {
            expectedHope += (main[r] == 5) + (side[r] == 3);
        }
        if (savedHope != expectedHope)
        {
            return false;
        }
        Inventory savedInventory;
        if (version >= 2)
        {
            for (auto& id : savedInventory.bag)
            {
                if (!(in >> id))
                {
                    return false;
                }
            }
            for (auto& id : savedInventory.equipped)
            {
                if (!(in >> id))
                {
                    return false;
                }
            }
            if (!savedInventory.Valid())
            {
                return false;
            }
        }
        else
        {
            for (int id = 1; id <= 4; ++id)
            {
                savedInventory.Add(id);
            }
        }
        std::array<int, 16> savedMailbox{};
        if (version >= 3)
        {
            for (auto& id : savedMailbox)
            {
                if (!(in >> id) || (id && !ItemDatabase::Get().Find(id)))
                {
                    return false;
                }
            }
        }
        rewardMailbox = savedMailbox;
        Player().inventory = savedInventory;
        mainStage = main;
        mainChoice = mainDecision;
        sideStage = side;
        sideChoice = choice;
        for (int r = 0; r < 6; ++r)
        {
            bossDefeated[r] = boss[r] != 0;
        }
        checkpoint = town;
        hope = savedHope;
        Player().level = level;
        Player().xp = xp;
        Player().weapon = weapon;
        Player().hp = MaxHp();
        Player().stamina = Player().MaxStamina();
        Player().SetWorldPosition(TownPosition(town) + V3{0, 0, 5});
        return true;
    }
} // namespace proto
