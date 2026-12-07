#include "stdafx.h"
#include "CampaignWorld.h"
#include <Windows.h>
#include <fstream>
#include <iostream>
#include <set>
#include <iomanip>

namespace proto
{
    std::filesystem::path CampaignWorld::SaveSlotPath()
    {
        wchar_t exe[MAX_PATH] = {};
        GetModuleFileNameW(nullptr, exe, MAX_PATH);
        // Keep the existing default filename as the single slot, including nondefault seeds.
        return std::filesystem::path(exe).parent_path() / "Saves" / "campaign-911-v1.save";
    }

    bool CampaignWorld::EnableSaving()
    {
        persistence = true;
        if (!Save())
        {
            persistence = false;
            return false;
        }
        return true;
    }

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
        out << std::setprecision(17);
        out << "LAST_LANTERN_CAMPAIGN 6 " << overworldMap->seed << ' ' << RegionCount << '\n';
        // Resume in the last safe village, never inside a missing or already-cleared instance.
        out << Player().level << ' ' << Player().xp << ' ' << Player().weapon << ' ' << checkpoint
            << ' ' << hope << '\n';
        for (int r = 0; r < RegionCount; ++r)
        {
            out << mainStage[r] << ' ' << sideStage[r] << ' ' << sideChoice[r] << ' '
                << bossDefeated[r] << ' ' << mainChoice[r] << ' ' << storyEvidence[r] << '\n';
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
        out << "SETTLEMENTS " << RegionCount << ' ' << households.size() << ' ' << residents.size()
            << ' ' << settlementTime << '\n';
        for (bool value : visited)
        {
            out << value << ' ';
        }
        out << '\n';
        for (float value : settlementRumors)
        {
            out << value << ' ';
        }
        out << '\n';
        for (float value : settlementDanger)
        {
            out << value << ' ';
        }
        out << '\n';
        for (const auto& h : households)
        {
            out << h.id << ' ' << h.region << ' ' << h.building << ' ' << h.family << ' '
                << int(h.kind) << ' ' << int(h.temperament) << ' ' << h.lastMove << ' ' << h.moves
                << ' ' << h.reason << ' ' << h.members.size();
            for (int member : h.members)
            {
                out << ' ' << member;
            }
            out << '\n';
        }
        for (const auto& identity : residents)
        {
            out << identity.id << ' ' << identity.origin << ' ' << identity.ordinal << ' '
                << identity.household << ' ' << identity.family << ' ' << identity.member << '\n';
        }
        out << "TRACKING " << questTracking.size() << '\n';
        for (bool value : questTracking)
        {
            out << value << ' ';
        }
        out << '\n';
        out << "FINALE " << invasion << ' ' << finalDefeated << ' ' << playerWanted << ' '
            << finaleRequirements << "\nEND\n";
        out.close();
        bool saved = bool(out) &&
                     MoveFileExW(temporary.c_str(), savePath.c_str(), MOVEFILE_REPLACE_EXISTING);
        if (!saved)
        {
            std::cerr << "[CAMPAIGN] Save failed: " << savePath.string() << '\n';
            std::filesystem::remove(temporary, error);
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
        std::array<int, RegionCount> main{}, side{}, choice{}, boss{}, mainDecision{}, evidence{};
        if (!(in >> magic >> version >> seed) || magic != "LAST_LANTERN_CAMPAIGN" || version < 1 ||
            version > 6 || seed != overworldMap->seed)
        {
            return false;
        }
        int storedRegions = version < 4 ? 6 : 7;
        if (version >= 6 &&
            (!(in >> storedRegions) || storedRegions < 7 || storedRegions > RegionCount))
        {
            return false;
        }
        if (!(in >> level >> xp >> weapon >> town >> savedHope))
        {
            return false;
        }
        if (level < 1 || level > 20 || xp < 0 || xp > 300 || weapon < 0 || weapon > 20 ||
            town < 0 || town >= storedRegions || savedHope < 0 || savedHope > RegionCount * 2)
        {
            return false;
        }
        for (int r = 0; r < storedRegions; ++r)
        {
            if (!(in >> main[r] >> side[r] >> choice[r] >> boss[r] >> mainDecision[r]))
            {
                return false;
            }
            if (version >= 5 && (!(in >> evidence[r]) || evidence[r] < 0 || evidence[r] > 3))
            {
                return false;
            }
            if (main[r] < 0 || main[r] > 5 || side[r] < 0 || side[r] > 3 || choice[r] < 0 ||
                choice[r] > 2 || boss[r] < 0 || boss[r] > 1 ||
                (version < 5 && boss[r] != (main[r] >= 4)) || (version >= 5 && main[r] == 4) ||
                (side[r] == 3) != (choice[r] > 0))
            {
                return false;
            }
            if (mainDecision[r] < 0 || mainDecision[r] > 2)
            {
                return false;
            }
            if (version < 5 && r > 0 && main[r] > 0 && main[r - 1] != 5)
            {
                return false;
            }
        }
        int unlocked = 0;
        while (unlocked < RegionCount - 1 && main[unlocked] == 5)
        {
            ++unlocked;
        }
        if (version < 5 && town > unlocked)
        {
            return false;
        }
        int expectedHope = 0;
        for (int r = 0; r < RegionCount; ++r)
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
        std::array<bool, RegionCount> savedVisited{};
        std::array<float, RegionCount> rumors{}, danger{};
        double clock = 0;
        std::vector<Household> savedHouseholds;
        std::vector<ResidentIdentity> savedResidents;
        int savedInvasion = 0, savedVictory = 0, wanted = 0, requirements = RegionCount;
        std::array<bool, RegionCount * 2 + 1> tracking{};
        if (version >= 4)
        {
            int regions, homes, people;
            std::string tag;
            if (!(in >> tag >> regions >> homes >> people >> clock) || tag != "SETTLEMENTS" ||
                regions != storedRegions || homes < storedRegions * InitialHouseholdsPerTown ||
                homes > storedRegions * HomesPerTown || people < storedRegions * ResidentsPerTown ||
                people > 4096 || !std::isfinite(clock) || clock < 0 || clock > 1e12)
            {
                return false;
            }
            for (int r = 0; r < storedRegions; ++r)
            {
                int value;
                if (!(in >> value) || value < 0 || value > 1 ||
                    (version < 5 && value && r > unlocked))
                {
                    return false;
                }
                savedVisited[r] = value != 0;
            }
            if (version < 5 && (!savedVisited[0] || !savedVisited[town]))
            {
                return false;
            }
            for (auto* signals : {&rumors, &danger})
            {
                for (int i = 0; i < storedRegions; ++i)
                {
                    if (!(in >> (*signals)[i]) || !std::isfinite((*signals)[i]) ||
                        (*signals)[i] < 0 || (*signals)[i] > 8)
                    {
                        return false;
                    }
                }
            }
            std::set<std::pair<int, int>> addresses;
            std::vector<int> membership(people + 1);
            for (int n = 0; n < homes; ++n)
            {
                Household h;
                int kind, temperament, count;
                if (!(in >> h.id >> h.region >> h.building >> h.family >> kind >> temperament >>
                      h.lastMove >> h.moves >> h.reason >> count) ||
                    h.id != n + 1 || h.region < 0 || h.region >= storedRegions || h.building < 0 ||
                    h.building >= HomesPerTown || h.family < 1 || h.family > homes || kind < 0 ||
                    kind > int(HouseholdKind::Successor) || temperament < 0 ||
                    temperament > int(ResidentTemperament::FamilyOriented) ||
                    !std::isfinite(h.lastMove) || h.lastMove < -300 || h.lastMove > clock ||
                    h.moves < 0 || h.reason < 0 || h.reason > 5 || count < 1 || count > 128 ||
                    !addresses.insert({h.region, h.building}).second)
                {
                    return false;
                }
                h.kind = HouseholdKind(kind);
                h.temperament = ResidentTemperament(temperament);
                if (n < storedRegions * InitialHouseholdsPerTown)
                {
                    const auto& original = households[n];
                    if (h.kind != original.kind || h.family != original.family ||
                        h.temperament != original.temperament ||
                        (h.kind == HouseholdKind::Core &&
                         (h.region != n / InitialHouseholdsPerTown ||
                          h.building != n % InitialHouseholdsPerTown ||
                          count != int(original.members.size()))) ||
                        (version < 5 && h.moves && h.region > unlocked))
                    {
                        return false;
                    }
                }
                else if (h.kind != HouseholdKind::Successor)
                {
                    return false;
                }
                for (int i = 0; i < count; ++i)
                {
                    int member;
                    if (!(in >> member) || member < 1 || member > people || membership[member])
                    {
                        return false;
                    }
                    membership[member] = h.id;
                    h.members.push_back(member);
                }
                savedHouseholds.push_back(std::move(h));
            }
            for (int n = 0; n < people; ++n)
            {
                ResidentIdentity identity;
                if (!(in >> identity.id >> identity.origin >> identity.ordinal >>
                      identity.household >> identity.family >> identity.member) ||
                    identity.id != n + 1 || identity.origin < 0 ||
                    identity.origin >= storedRegions || identity.ordinal < 0 ||
                    identity.ordinal > 10000 || identity.household < 1 ||
                    identity.household > homes || membership[identity.id] != identity.household)
                {
                    return false;
                }
                const auto& h = savedHouseholds[identity.household - 1];
                if (identity.family != h.family || identity.member < 0 ||
                    identity.member >= int(h.members.size()) ||
                    h.members[identity.member] != identity.id)
                {
                    return false;
                }
                if (n < storedRegions * ResidentsPerTown)
                {
                    const auto& original = residents[n];
                    if (identity.origin != original.origin ||
                        identity.ordinal != original.ordinal ||
                        identity.household != original.household ||
                        identity.family != original.family || identity.member != original.member)
                    {
                        return false;
                    }
                }
                else if (identity.ordinal < ResidentsPerTown)
                {
                    return false;
                }
                savedResidents.push_back(identity);
            }
            if (version >= 6)
            {
                int count;
                if (!(in >> tag >> count) || tag != "TRACKING" || count != storedRegions * 2 + 1)
                {
                    return false;
                }
                for (int i = 0; i < count; ++i)
                {
                    int flag;
                    if (!(in >> flag) || flag < 0 || flag > 1)
                    {
                        return false;
                    }
                    int id = i < storedRegions        ? i
                             : i == storedRegions * 2 ? RegionCount * 2
                                                      : RegionCount + i - storedRegions;
                    tracking[id] = flag != 0;
                }
            }
            if (version >= 5 &&
                (!(in >> tag >> savedInvasion >> savedVictory >> wanted) || tag != "FINALE" ||
                 savedInvasion < 0 || savedInvasion > 1 || savedVictory < 0 ||
                 savedVictory > savedInvasion || wanted < 0 || wanted > 1 ||
                 (version < 6 && savedInvasion &&
                  std::count(main.begin(), main.end(), 5) < storedRegions)))
            {
                return false;
            }
            if (version >= 6)
            {
                if (!(in >> requirements) || requirements < 7 || requirements > storedRegions ||
                    (savedInvasion && std::count(main.begin(), main.end(), 5) < requirements))
                {
                    return false;
                }
            }
            else if (savedInvasion)
            {
                requirements = storedRegions;
            }
            if (!(in >> tag) || tag != "END")
            {
                return false;
            }
        }
        else
        {
            // Old saves used six towns and had no residence/visit records. Keep their story IDs.
            savedHouseholds.assign(households.begin(),
                                   households.begin() + storedRegions * InitialHouseholdsPerTown);
            savedResidents.assign(residents.begin(),
                                  residents.begin() + storedRegions * ResidentsPerTown);
            for (auto& h : savedHouseholds)
            {
                h.region = (h.id - 1) / InitialHouseholdsPerTown;
                h.building = (h.id - 1) % InitialHouseholdsPerTown;
                h.lastMove = -300;
                h.moves = h.reason = 0;
                h.members.clear();
            }
            for (const auto& identity : savedResidents)
            {
                savedHouseholds[identity.household - 1].members.push_back(identity.id);
            }
            for (int r = 0; r < 6; ++r)
            {
                savedVisited[r] = r <= town || main[r] > 0 || side[r] > 0;
            }
        }
        if (storedRegions < RegionCount)
        {
            int oldHomes = storedRegions * InitialHouseholdsPerTown;
            int oldPeople = storedRegions * ResidentsPerTown;
            int extraHomes = (RegionCount - storedRegions) * InitialHouseholdsPerTown;
            int extraPeople = (RegionCount - storedRegions) * ResidentsPerTown;
            for (auto& h : savedHouseholds)
            {
                if (h.id > oldHomes)
                {
                    h.id += extraHomes;
                }
                if (h.family > oldHomes)
                {
                    h.family += extraHomes;
                }
                for (int& id : h.members)
                {
                    if (id > oldPeople)
                    {
                        id += extraPeople;
                    }
                }
            }
            for (auto& identity : savedResidents)
            {
                if (identity.id > oldPeople)
                {
                    identity.id += extraPeople;
                }
                if (identity.household > oldHomes)
                {
                    identity.household += extraHomes;
                }
                if (identity.family > oldHomes)
                {
                    identity.family += extraHomes;
                }
            }
            savedHouseholds.insert(savedHouseholds.begin() + oldHomes,
                                   households.begin() + oldHomes,
                                   households.begin() + RegionCount * InitialHouseholdsPerTown);
            savedResidents.insert(savedResidents.begin() + oldPeople,
                                  residents.begin() + oldPeople,
                                  residents.begin() + RegionCount * ResidentsPerTown);
        }
        if (version < 6)
        {
            for (int r = 0; r < RegionCount; ++r)
            {
                tracking[r] = main[r] > 0 && main[r] < 5;
                tracking[RegionCount + r] = side[r] > 0 && side[r] < 3;
            }
            tracking[RegionCount * 2] = savedInvasion && !savedVictory;
        }
        try
        {
            for (const auto& identity : savedResidents)
            {
                ResidentHome(savedHouseholds[identity.household - 1], identity.member);
            }
        }
        catch (const std::runtime_error&)
        {
            return false;
        }
        if (version < 5)
        {
            // Older versions registered stones on arrival, before a physical interaction.
            savedVisited.fill(false);
            // Retain completed stories, equipment and households. Unfinished chapters resume
            // at its new witness rather than inheriting an obsolete dungeon requirement.
            for (int& stage : main)
            {
                if (stage > 0 && stage < 5)
                {
                    stage = 1;
                }
            }
        }
        // No live state is changed until the complete story, inventory and residence graph
        // validates.
        households = std::move(savedHouseholds);
        residents = std::move(savedResidents);
        visited = savedVisited;
        settlementRumors = rumors;
        settlementDanger = danger;
        settlementTime = clock;
        settlementTimer = 0;
        householdCursor = 0;
        BindResidents(true);
        rewardMailbox = savedMailbox;
        Player().inventory = savedInventory;
        mainStage = main;
        trackedQuest = -1;
        questTracking = tracking;
        finaleRequirements = requirements;
        storyEvidence = evidence;
        invasion = savedInvasion != 0;
        finalDefeated = savedVictory != 0;
        invasionReveal = 0;
        playerWanted = wanted != 0;
        mainChoice = mainDecision;
        sideStage = side;
        sideChoice = choice;
        for (int r = 0; r < RegionCount; ++r)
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
