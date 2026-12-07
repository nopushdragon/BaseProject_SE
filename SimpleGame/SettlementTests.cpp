#include "stdafx.h"
#include "CampaignWorld.h"
#include "MonitorServer.h"
#include <Windows.h>
#include <fstream>
#include <iostream>
#include <set>

namespace proto
{
    bool CampaignWorld::SettlementTest()
    {
        bool ok = true;
        auto check = [&](bool pass, const char* label)
        {
            std::cout << "SETTLEMENT " << (pass ? "PASS: " : "FAIL: ") << label << '\n';
            ok = pass && ok;
        };
        CampaignWorld world(911);
        bool housing = world.residents.size() == RegionCount * ResidentsPerTown;
        std::set<int> ids;
        std::set<std::wstring> names;
        for (const auto& npc : world.scene->Query<TownNpc>())
        {
            const auto* h = world.FindHousehold(npc.household);
            ids.insert(npc.identity);
            names.insert(npc.DisplayName());
            housing = housing && h && npc.region == h->region && npc.building == h->building &&
                      h->members.size() <= 4 && world.map->CanStand(npc.home, .45f) &&
                      !npc.relation.empty() && !npc.housingStory.empty();
        }
        for (int r = 0; r < RegionCount; ++r)
        {
            housing = housing && world.TownPopulation(r) == ResidentsPerTown;
            for (int b = 0; b < HomesPerTown; ++b)
            {
                Household house;
                house.region = r;
                house.building = b;
                for (int member = 0; member < 4; ++member)
                {
                    housing =
                        housing && world.map->CanStand(world.ResidentHome(house, member), .45f);
                }
            }
        }
        check(
            housing && ids.size() == RegionCount * ResidentsPerTown &&
                names.size() == RegionCount * ResidentsPerTown,
            "nineteen villages have fifty unique residents, reachable family homes and vacant homes");
        check(world.households[2].members.size() == 4 && world.households[16].members.size() == 1 &&
                  world.households[2].family == world.households[16].family &&
                  world.households[2].building != world.households[16].building,
              "four-person household and independently living adult child share kinship, not a "
              "house");
        check(world.households[InitialHouseholdsPerTown + 1].kind == HouseholdKind::Core &&
                  world.households[InitialHouseholdsPerTown + 1].members.size() == 3,
              "the authored child quest NPC lives with two guardians in a protected household");
        world.Player().SetWorldPosition(WaystonePosition(0) + V3{0, 0, 3});
        check(!world.TeleportTo(1) && !world.TeleportTo(-1) && !world.TeleportTo(RegionCount),
              "unvisited and invalid destinations cannot be teleported to");
        world.mainStage[0] = 5;
        world.bossDefeated[0] = true;
        world.hope = 1;
        check(!world.TeleportTo(1), "opening a road does not discover its destination");
        world.Player().SetWorldPosition(CluePosition(1));
        world.DiscoverTown();
        check(!world.visited[1], "passing through a field does not discover a village");
        world.Player().SetWorldPosition(TownPosition(1));
        world.DiscoverTown();
        world.Player().SetWorldPosition(WaystonePosition(1) + V3{0, 0, 3});
        check(!world.visited[1] && !world.TeleportTo(0), "arriving does not activate the stone");
        world.Interact();
        world.Choose(int(world.choices.size()) - 1);
        world.Player().SetWorldPosition(WaystonePosition(0) + V3{0, 0, 3});
        world.Interact();
        world.Choose(int(world.choices.size()) - 1);
        auto stamina = world.Player().stamina;
        auto level = world.Player().level;
        int revision = world.mapRevision;
        bool traveled = world.TeleportTo(1) && world.TeleportTo(0) && world.TeleportTo(1);
        check(traveled && world.visited[1] && world.mapRevision == revision + 3 &&
                  world.checkpoint == 1 && world.Player().stamina == stamina &&
                  world.Player().level == level &&
                  world.map->CanStand(world.Player().WorldPosition()),
              "visited waystones travel both ways, stream the scene and preserve character growth");
        world.Interact();
        V3 before = world.Player().WorldPosition();
        world.Choose(int(world.choices.size()) - 1);
        check(!world.dialogOpen && Dot(before - world.Player().WorldPosition(),
                                       before - world.Player().WorldPosition()) < .001f,
              "waystone cancel leaves the player in place");
        world.Player().SetWorldPosition(TownPosition(0));
        check(!world.TeleportTo(1), "teleport requires proximity to a physical waystone");
        world.mainStage[1] = 5;
        world.bossDefeated[1] = true;
        world.hope = 2;
        world.Player().SetWorldPosition(TownPosition(3));
        world.settlementTime = 400;
        int familyId = InitialHouseholdsPerTown + 3;
        auto originalMembers = world.FindHousehold(familyId)->members;
        std::vector<std::wstring> oldNames;
        for (const auto& npc : world.scene->Query<TownNpc>())
        {
            if (npc.household == familyId)
            {
                oldNames.push_back(npc.DisplayName());
            }
        }
        bool moved = world.RelocateHousehold(familyId, 2, 2);
        std::vector<std::wstring> newNames;
        for (const auto& npc : world.scene->Query<TownNpc>())
        {
            if (npc.household == familyId)
            {
                newNames.push_back(npc.DisplayName());
                moved = moved && npc.region == 2 && world.map->CanStand(npc.home, .45f);
            }
        }
        check(moved && oldNames == newNames &&
                  world.FindHousehold(familyId)->members == originalMembers &&
                  world.TownPopulation(1) == 46 && world.TownPopulation(2) == 54,
              "family moves together to a vacant home without losing identity or kinship");
        check(!world.RelocateHousehold(1, 1, 1) && !world.RelocateHousehold(familyId, 1, 1) &&
                  !world.RelocateHousehold(4, RegionCount, 1),
              "core residents, cooldown and invalid region IDs prevent invalid moves");
        world.settlementTime += 400;
        world.Player().SetWorldPosition(world.ResidentHome(*world.FindHousehold(familyId), 0));
        check(!world.RelocateHousehold(familyId, 1, 1),
              "visible families never disappear for an offscreen move");

        CampaignWorld planner(912);
        planner.mainStage[0] = planner.mainStage[1] = 5;
        planner.bossDefeated[0] = planner.bossDefeated[1] = true;
        planner.hope = 2;
        planner.Player().SetWorldPosition(TownPosition(2));
        planner.RecordEvent(
            WorldEventKind::Rumor, 1, L"배급 회복", L"새 이웃을 맞이할 빈집이 있다.");
        planner.RecordEvent(WorldEventKind::Rumor, 1, L"일자리", L"이웃이 함께 제분소를 돌린다.");
        planner.RecordEvent(WorldEventKind::Rumor, 1, L"왕래", L"길손들이 회복 소식을 전한다.");
        planner.UpdateSettlements(30);
        size_t migrated = std::count_if(planner.households.begin(),
                                        planner.households.end(),
                                        [](const Household& h)
                                        {
                                            return h.moves != 0;
                                        });
        planner.UpdateSettlements(1);
        check(migrated == 1 && planner.EventCount(1, WorldEventKind::Migration) == 1 &&
                  planner.settlementEvaluations > 0,
              "story rumors feed temperament scoring and the bounded migration scheduler");

        CampaignWorld capacity(913);
        capacity.mainStage[0] = capacity.mainStage[1] = 5;
        capacity.bossDefeated[0] = capacity.bossDefeated[1] = true;
        capacity.hope = 2;
        capacity.Player().SetWorldPosition(TownPosition(6));
        capacity.settlementTime = 400;
        check(
            capacity.RelocateHousehold(3, 1, 1) && !capacity.RelocateHousehold(4, 2, 1) &&
                !capacity.RelocateHousehold(43, 1, 1) && capacity.TownPopulation(0) == 46 &&
                capacity.TownPopulation(1) == 54,
            "source population floor and destination ceiling reject moves without partial change");
        // Return the first family, then free a four-person home in town 1.
        capacity.settlementTime += 400;
        bool full = capacity.RelocateHousehold(3, 0, 1) && capacity.RelocateHousehold(23, 2, 1);
        capacity.checkpoint = 1;
        capacity.visited[1] = true;
        for (int i = 0; i < 7; ++i)
        {
            full = capacity.AddSuccessor() && full;
        }
        check(full && capacity.TownPopulation(1) == 53 && !capacity.RelocateHousehold(13, 1, 1),
              "a village without a vacant house refuses a move even below its population ceiling");
        size_t homeCount = capacity.households.size();
        bool fostered = capacity.AddSuccessor();
        for (const auto& npc : capacity.scene->Query<TownNpc>())
        {
            if (npc.identity == int(capacity.residents.size()))
            {
                fostered = fostered && !npc.child && capacity.map->CanStand(npc.home, .45f) &&
                           npc.household > 0;
            }
        }
        check(fostered && capacity.households.size() == homeCount &&
                  capacity.TownPopulation(1) == 54,
              "full housing admits a successor to an existing home without inventing a child");
        uint64_t previousMoves = 0;
        bool bounded = true;
        for (int tick = 0; tick < 120; ++tick)
        {
            planner.UpdateSettlements(30);
            std::set<std::pair<int, int>> addresses;
            uint64_t moves = 0;
            for (const auto& h : planner.households)
            {
                bounded = addresses.insert({h.region, h.building}).second && bounded;
                moves += h.moves;
                if (h.kind == HouseholdKind::Core)
                {
                    bounded = bounded && h.region == (h.id - 1) / InitialHouseholdsPerTown;
                }
            }
            if (tick > 0)
            {
                bounded = bounded && moves >= previousMoves && moves <= previousMoves + 1;
            }
            previousMoves = moves;
            for (int r = 0; r < RegionCount; ++r)
            {
                bounded =
                    bounded && planner.TownPopulation(r) >= 44 && planner.TownPopulation(r) <= 56;
            }
        }
        check(bounded, "one simulated hour preserves housing, population and per-tick move bounds");

        auto temporary = std::filesystem::temp_directory_path() /
                         ("lantern-settlement-" + std::to_string(GetCurrentProcessId()) + ".save");
        world.savePath = temporary;
        world.persistence = true;
        check(world.Save(), "version six residence state saves atomically");
        world.persistence = false;
        CampaignWorld restored(911);
        restored.savePath = temporary;
        check(restored.Load() && restored.visited == world.visited &&
                  restored.FindHousehold(familyId)->region == 2 &&
                  restored.FindHousehold(familyId)->members == originalMembers &&
                  restored.settlementTime == world.settlementTime,
              "visited stones, moved homes, family members and migration cooldown survive reload");
        std::ifstream saved(temporary);
        std::string data((std::istreambuf_iterator<char>(saved)), {});
        saved.close();
        auto ending = data.rfind("END");
        data.replace(ending, 3, "BROKEN");
        {
            std::ofstream bad(temporary);
            bad << data;
        }
        check(!restored.Load() && restored.FindHousehold(familyId)->region == 2 &&
                  restored.visited == world.visited,
              "late save corruption is rejected without changing live residence state");
        {
            std::ofstream legacy(temporary);
            legacy << "LAST_LANTERN_CAMPAIGN 3 911\n1 0 0 5 6\n";
            for (int r = 0; r < 6; ++r)
            {
                legacy << "5 0 0 1 1\n";
            }
            for (int i = 0; i < 52; ++i)
            {
                legacy << "0 ";
            }
        }
        check(restored.Load() && restored.CompletedTowns() == 6 && !restored.visited[6] &&
                  !restored.visited[5] && restored.TownPopulation(1) == 50 &&
                  restored.mainStage[6] == 0,
              "legacy save keeps completed stories and requires physical stone activation");
        check(restored.AddSuccessor() &&
                  restored.residents.size() == RegionCount * ResidentsPerTown + 1,
              "a successor receives persistent identity, family membership and a real home");
        restored.Player().SetWorldPosition(WaystonePosition(5) + V3{0, 0, 3});
        restored.Interact();
        restored.Choose(0);
        std::string json = CampaignSnapshot(restored, 1);
        check(json.find("\"households\":[") != std::string::npos &&
                  json.find("\"houseNumber\":") != std::string::npos &&
                  json.find("\"visited\":true") != std::string::npos,
              "monitor snapshot exposes housing, kinship and waystone discovery");
        std::error_code error;
        std::filesystem::remove(temporary, error);
        return ok;
    }
} // namespace proto
