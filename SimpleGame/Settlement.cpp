#include "stdafx.h"
#include "CampaignWorld.h"
#include <unordered_map>
#include <iostream>

namespace proto
{
    const wchar_t* HouseholdKindName(HouseholdKind kind)
    {
        const wchar_t* names[] = {L"마을을 지키는 독립 가구",
                                  L"부모와 두 자녀",
                                  L"부모와 한 자녀",
                                  L"둘이 사는 부부",
                                  L"가족과 가까이, 살림은 따로",
                                  L"사별 후 혼자 사는 집",
                                  L"스스로 선택한 독립 생활",
                                  L"새 삶을 맞이한 집"};
        return names[int(kind)];
    }

    const wchar_t* TemperamentName(ResidentTemperament temperament)
    {
        const wchar_t* names[] = {L"안전을 중시함",
                                  L"이웃과 교류함",
                                  L"일과 기술을 중시함",
                                  L"새로운 이야기에 끌림",
                                  L"가족 곁을 선호함"};
        return names[int(temperament)];
    }

    const wchar_t* MigrationReason(int reason)
    {
        const wchar_t* reasons[] = {L"처음 정착한 집",
                                    L"안전해진 마을에서 다시 시작",
                                    L"회복과 일자리 소문을 듣고 이주",
                                    L"가족 곁으로 이주",
                                    L"위협을 피해 새 살림을 마련",
                                    L"새로운 삶의 보금자리"};
        return reasons[std::clamp(reason, 0, 5)];
    }

    const Household* CampaignWorld::FindHousehold(int id) const
    {
        return id > 0 && id <= int(households.size()) && households[id - 1].id == id
                   ? &households[id - 1]
                   : nullptr;
    }

    int CampaignWorld::TownPopulation(int region) const
    {
        int count = 0;
        for (const auto& h : households)
        {
            if (h.region == region)
            {
                count += int(h.members.size());
            }
        }
        return count;
    }

    V3 CampaignWorld::ResidentHome(const Household& h, int member) const
    {
        const auto& house = VillageBuildings(h.region).at(h.building);
        V3 door = TownPosition(h.region) + house.position + V3{0, 0, house.depth * .5f + 3};
        // Fixed slots keep siblings apart while preserving a shared, physical house address.
        V3 desired = door + V3{(member % 2 ? 1.f : -1.f) * 1.2f, 0, float(member / 2) * 2};
        for (int radius = 0; radius <= 6; ++radius)
        {
            for (int z = -radius; z <= radius; ++z)
            {
                for (int x = -radius; x <= radius; ++x)
                {
                    if (radius && std::abs(x) != radius && std::abs(z) != radius)
                    {
                        continue;
                    }
                    V3 p = desired + V3{float(x), 0, float(z)};
                    if (overworldMap->CanStand(p, .45f) && !BuildingFootprint(p, h.region))
                    {
                        return p;
                    }
                }
            }
        }
        throw std::runtime_error("House has no reachable doorstep");
    }

    void CampaignWorld::InitializeSettlements()
    {
        const int sizes[InitialHouseholdsPerTown] = {1, 1, 4, 4, 4, 4, 4, 4, 3, 3,
                                                     3, 3, 2, 2, 2, 2, 1, 1, 1, 1};
        for (int r = 0; r < RegionCount; ++r)
        {
            if (VillageBuildings(r).size() < HomesPerTown)
            {
                throw std::runtime_error("Village housing generation did not meet capacity");
            }
            int ordinal = 0;
            for (int n = 0; n < InitialHouseholdsPerTown; ++n)
            {
                Household h;
                h.id = int(households.size()) + 1;
                h.region = r;
                h.building = n;
                h.family = n == 16 ? r * InitialHouseholdsPerTown + 3 : h.id;
                h.kind = n < 2     ? HouseholdKind::Core
                         : n < 8   ? HouseholdKind::FamilyFour
                         : n < 12  ? HouseholdKind::FamilyThree
                         : n < 16  ? HouseholdKind::Couple
                         : n == 16 ? HouseholdKind::Separated
                         : n == 17 ? HouseholdKind::Bereaved
                                   : HouseholdKind::Independent;
                h.temperament = n == 16 ? ResidentTemperament::FamilyOriented
                                        : ResidentTemperament((n + r) % 5);
                // Sori's authored quest describes a child; two guardians share this protected home.
                int occupants = sizes[n];
                if (r == 1 && n == 1)
                {
                    occupants = 3;
                }
                else if (r == 1 && (n == 8 || n == 9))
                {
                    occupants = 2;
                    h.kind = HouseholdKind::Couple;
                }
                for (int member = 0; member < occupants; ++member)
                {
                    int id = int(residents.size()) + 1;
                    residents.push_back({id, r, ordinal++, h.id, h.family, member});
                    h.members.push_back(id);
                }
                households.push_back(std::move(h));
            }
        }
        BindResidents();
        visited[0] = true;
        std::cout << "[SETTLEMENT] villages=" << RegionCount << " residents=" << residents.size()
                  << " households=" << households.size() << " homes_per_village=" << HomesPerTown
                  << " migration_interval_s=30 household_cooldown_s=300\n";
    }

    void CampaignWorld::BindResidents(bool recreate)
    {
        if (recreate)
        {
            scene->DestroyAll<TownNpc>(overworld);
            scene->FlushDestroyed();
        }
        std::unordered_map<int, TownNpc*> byIdentity;
        for (auto& npc : scene->Query<TownNpc>(overworld, true))
        {
            byIdentity.emplace(npc.identity, &npc);
        }
        for (const auto& identity : residents)
        {
            const auto& h = *FindHousehold(identity.household);
            auto found = byIdentity.find(identity.id);
            TownNpc& npc = found == byIdentity.end()
                               ? scene->Spawn<TownNpc>(overworld,
                                                       h.region,
                                                       identity.ordinal < 2 ? identity.ordinal : 2,
                                                       std::max(0, identity.ordinal - 2))
                               : *found->second;
            bool moved = npc.identity == 0 || npc.region != h.region || npc.building != h.building;
            npc.identity = identity.id;
            npc.household = h.id;
            npc.family = identity.family;
            npc.originRegion = identity.origin;
            npc.region = h.region;
            npc.building = h.building;
            bool protectedChild = identity.origin == 1 && identity.ordinal == 1;
            bool successor = identity.ordinal >= ResidentsPerTown;
            npc.child =
                protectedChild ||
                (!successor &&
                 (h.kind == HouseholdKind::FamilyFour || h.kind == HouseholdKind::FamilyThree) &&
                 identity.member >= 2);
            npc.relation =
                successor   ? L"새 삶을 맞이한 이웃"
                : npc.child ? L"자녀"
                : h.kind == HouseholdKind::FamilyFour || h.kind == HouseholdKind::FamilyThree
                    ? (identity.member == 0 ? L"부모 · 첫 보호자" : L"부모 · 함께 돌보는 이")
                : h.kind == HouseholdKind::Couple    ? L"배우자"
                : h.kind == HouseholdKind::Separated ? L"독립한 성인 자녀"
                : h.kind == HouseholdKind::Bereaved  ? L"배우자를 기억하는 생존자"
                : h.kind == HouseholdKind::Successor ? L"새 삶의 주민"
                                                     : L"독립 생활자";
            const wchar_t* householdDescription =
                h.kind == HouseholdKind::Bereaved && h.members.size() > 1
                    ? L"추억의 집에 새 이웃을 맞이한 가구"
                    : HouseholdKindName(h.kind);
            npc.housingStory = std::wstring(householdDescription) + L". " +
                               Regions()[h.region].name + L" " + std::to_wstring(h.building + 1) +
                               L"번 집에서 " + std::to_wstring(h.members.size()) +
                               L"명이 살아요. " + TemperamentName(h.temperament) + L".";
            if (h.kind == HouseholdKind::Core && h.members.size() > 1)
            {
                npc.relation = protectedChild ? L"돌봄을 받는 아이" : L"함께 사는 보호자";
                npc.housingStory = std::wstring(Regions()[h.region].name) + L" " +
                                   std::to_wstring(h.building + 1) +
                                   L"번 집에서 아이와 두 보호자가 함께 살아요. 아이가 혼자 남지 "
                                   L"않도록 마을의 일을 나누어 맡아요.";
            }
            if (h.kind == HouseholdKind::Separated)
            {
                npc.housingStory += L" 부모와 동생을 사랑하지만 제 살림은 제 집에서 꾸려요.";
            }
            else if (h.kind == HouseholdKind::Bereaved)
            {
                npc.housingStory += h.members.size() == 1
                                        ? L" 배우자를 잃은 뒤에도 추억이 남은 집에서 홀로 지내요."
                                        : L" 배우자를 기억하며 지키던 집에 새 이웃을 맞이했어요.";
            }
            if (successor && h.kind != HouseholdKind::Successor)
            {
                npc.housingStory =
                    std::wstring(Regions()[h.region].name) + L" " +
                    std::to_wstring(h.building + 1) + L"번 집에서 " +
                    std::to_wstring(h.members.size()) +
                    L"명이 살아요. 새 삶을 시작하며 이 집의 돌봄을 받고 함께 지내요.";
            }
            if (h.moves)
            {
                npc.housingStory += std::wstring(L" ") + MigrationReason(h.reason) + L".";
            }
            npc.home = ResidentHome(h, identity.member);
            npc.workplace =
                npc.role < 2 ? TownPosition(h.region) + (npc.role == 0 ? V3{-3, 0, 3} : V3{3, 0, 4})
                             : npc.home;
            if (moved)
            {
                npc.SetWorldPosition(npc.workplace);
                npc.behavior = BehaviorTree{true};
            }
            npc.Tick(0, elapsed, Player().WorldPosition(), *overworldMap, false);
        }
    }

    bool CampaignWorld::RelocateHousehold(int id, int destination, int reason)
    {
        const auto* candidate = FindHousehold(id);
        if (!candidate || candidate->kind == HouseholdKind::Core || destination < 0 ||
            destination >= RegionCount || destination == candidate->region ||
            destination > UnlockedRegion() || candidate->region > UnlockedRegion() ||
            settlementTime - candidate->lastMove < 300)
        {
            return false;
        }
        int source = candidate->region, size = int(candidate->members.size());
        if (TownPopulation(source) - size < 44 || TownPopulation(destination) + size > 56)
        {
            return false;
        }
        int vacant = -1;
        for (int b = 0; b < int(VillageBuildings(destination).size()); ++b)
        {
            bool occupied = false;
            for (const auto& h : households)
            {
                occupied = occupied || (h.region == destination && h.building == b);
            }
            if (!occupied)
            {
                vacant = b;
                break;
            }
        }
        if (vacant < 0)
        {
            return false;
        }
        Household moved = *candidate;
        moved.region = destination;
        moved.building = vacant;
        if (instance < 0)
        {
            V3 player = Player().WorldPosition();
            if (Dot(player - ResidentHome(moved, 0), player - ResidentHome(moved, 0)) < 75 * 75)
            {
                return false;
            }
            for (const auto& npc : scene->Query<TownNpc>(overworld))
            {
                if (npc.household == id &&
                    Dot(player - npc.WorldPosition(), player - npc.WorldPosition()) < 75 * 75)
                {
                    return false;
                }
            }
        }
        moved.lastMove = settlementTime;
        ++moved.moves;
        moved.reason = std::clamp(reason, 1, 4);
        households[id - 1] = std::move(moved);
        BindResidents();
        RecordEvent(WorldEventKind::Migration,
                    destination,
                    L"새 주소로 이사",
                    std::wstring(Regions()[source].name) + L" → " + Regions()[destination].name +
                        L", " + std::to_wstring(size) + L"명. " + MigrationReason(reason));
        std::cout << "[MIGRATION] household=" << id << " from=" << source << " to=" << destination
                  << " residents=" << size << " home=" << vacant << " reason=" << reason << '\n';
        if (persistence)
        {
            Save();
        }
        return true;
    }

    void CampaignWorld::UpdateSettlements(float dt)
    {
        settlementTime += dt;
        settlementTimer += dt;
        if (settlementTimer < 30)
        {
            return;
        }
        settlementTimer = 0;
        const auto started = PerfClock::now();
        for (int r = 0; r < RegionCount; ++r)
        {
            settlementDanger[r] *= .9f;
            settlementRumors[r] *= .98f;
        }
        const size_t count = households.size();
        for (size_t step = 0; step < count; ++step)
        {
            size_t index = householdCursor++ % count;
            const auto& h = households[index];
            if (h.kind == HouseholdKind::Core || settlementTime - h.lastMove < 300)
            {
                continue;
            }
            ++settlementEvaluations;
            auto score = [&](int r)
            {
                float value = (mainStage[r] == 5 ? 5.f : 0.f) + (sideStage[r] == 3 ? 1.f : 0.f) +
                              settlementRumors[r] * .5f;
                value -= settlementDanger[r] *
                         (h.temperament == ResidentTemperament::Cautious ? 2.f : 1.f);
                if (h.temperament == ResidentTemperament::Artisan && (r == 2 || r == 6))
                {
                    value += 3;
                }
                if (h.temperament == ResidentTemperament::Sociable && (r == 0 || r == 1 || r == 6))
                {
                    value += 2;
                }
                if (h.temperament == ResidentTemperament::Curious)
                {
                    value += settlementRumors[r] * .75f;
                }
                if (h.temperament == ResidentTemperament::FamilyOriented)
                {
                    for (const auto& relative : households)
                    {
                        if (relative.id != h.id && relative.family == h.family &&
                            relative.region == r)
                        {
                            value += 5;
                        }
                    }
                }
                return value;
            };
            int best = h.region;
            float bestScore =
                score(best) + 2.5f; // Moving must outweigh staying in an established home.
            for (int r = 0; r <= UnlockedRegion(); ++r)
            {
                float value = score(r);
                if (r != h.region && value > bestScore)
                {
                    best = r;
                    bestScore = value;
                }
            }
            int reason = settlementDanger[h.region] >= 2                        ? 4
                         : h.temperament == ResidentTemperament::FamilyOriented ? 3
                         : settlementRumors[best] >= 2                          ? 2
                                                                                : 1;
            if (best != h.region && RelocateHousehold(h.id, best, reason))
            {
                break; // At most one family move per global planning interval.
            }
        }
        settlementMilliseconds = Milliseconds(started);
        std::cout << "[SETTLEMENT_TICK] time=" << settlementTime
                  << " evaluations_total=" << settlementEvaluations
                  << " cpu_ms=" << settlementMilliseconds << '\n';
    }

    bool CampaignWorld::AddSuccessor()
    {
        Household h;
        h.id = int(households.size()) + 1;
        h.region = checkpoint;
        h.family = h.id;
        h.kind = HouseholdKind::Successor;
        h.reason = 5;
        h.lastMove = settlementTime;
        h.building = -1;
        for (int b = 0; b < HomesPerTown; ++b)
        {
            bool occupied = false;
            for (const auto& existing : households)
            {
                occupied = occupied || (existing.region == checkpoint && existing.building == b);
            }
            if (!occupied)
            {
                h.building = b;
                break;
            }
        }
        // A full village offers a foster home instead of creating a resident without an address.
        int family = h.family, household = h.id, member = 0;
        if (h.building < 0)
        {
            auto host = std::min_element(households.begin(),
                                         households.end(),
                                         [&](const Household& a, const Household& b)
                                         {
                                             auto weight = [&](const Household& value)
                                             {
                                                 return value.region == checkpoint &&
                                                                value.kind != HouseholdKind::Core
                                                            ? value.members.size()
                                                            : size_t(1000000);
                                             };
                                             return weight(a) < weight(b);
                                         });
            if (host == households.end())
            {
                return false;
            }
            household = host->id;
            family = host->family;
            member = int(host->members.size());
        }
        else
        {
            households.push_back(std::move(h));
        }
        int id = int(residents.size()) + 1;
        residents.push_back({id, checkpoint, ResidentsPerTown + id, household, family, member});
        households[household - 1].members.push_back(id);
        BindResidents();
        RecordEvent(WorldEventKind::Birth,
                    checkpoint,
                    L"전승자 탄생",
                    L"새로운 주민에게 이름과 실제 거처를 배정했습니다.",
                    Player().Id());
        return true;
    }
} // namespace proto
