#include "stdafx.h"
#include "CampaignWorld.h"
#include <iostream>

namespace proto
{
    void CampaignWorld::DiscoverTown()
    {
        if (instance >= 0 || Player().dead)
        {
            return;
        }
        int r = Region();
        V3 d = Player().WorldPosition() - TownPosition(r);
        if (r <= UnlockedRegion() && Dot(d, d) < TownSafeRadius * TownSafeRadius)
        {
            checkpoint = r;
            if (!visited[r])
            {
                visited[r] = true;
                RecordEvent(WorldEventKind::Waystone,
                            r,
                            L"전송석에 주소를 새김",
                            std::wstring(Regions()[r].name) + L"에 다시 돌아올 수 있습니다.");
                if (persistence)
                {
                    Save();
                }
            }
        }
    }

    bool CampaignWorld::TeleportTo(int destination)
    {
        if (instance >= 0 || Player().dead || inventoryOpen || destination < 0 ||
            destination >= RegionCount || !visited[destination] || destination > UnlockedRegion())
        {
            return false;
        }
        int source = Region();
        V3 d = Player().WorldPosition() - WaystonePosition(source);
        if (destination == source || !visited[source] || Dot(d, d) > 4.2f * 4.2f)
        {
            return false;
        }
        for (const auto& a : scene->Query<Adventurer>(overworld))
        {
            V3 delta = a.WorldPosition() - Player().WorldPosition();
            if (!a.Dead() && a.action == AdventurerAction::Fight && Dot(delta, delta) < 12 * 12)
            {
                return false;
            }
        }
        V3 arrival = WaystonePosition(destination) + V3{0, 0, 3};
        if (!overworldMap->CanStand(arrival, .5f))
        {
            return false;
        }
        auto& p = Player();
        p.SetWorldPosition(arrival);
        p.dashRequested = p.attacking = p.sprintHeld = p.sprinting = false;
        p.dashTime = 0;
        p.weaponAction.active = false;
        p.invulnerable = std::max(p.invulnerable, 1.f);
        checkpoint = destination;
        scene->DestroyAll<ProjectileActor>(root);
        scene->FlushDestroyed();
        flow = map->Distances(arrival);
        flowMap.reset();
        flowVisited.clear();
        damageTexts.clear();
        ++mapRevision;
        RecordEvent(WorldEventKind::Waystone,
                    destination,
                    L"전송석 이동",
                    std::wstring(Regions()[source].name) + L" → " + Regions()[destination].name,
                    p.Id());
        std::cout << "[WAYSTONE] from=" << source << " to=" << destination
                  << " map_revision=" << mapRevision << '\n';
        if (persistence)
        {
            Save();
        }
        return true;
    }

    void CampaignWorld::OpenWaystone(int region)
    {
        DiscoverTown();
        std::vector<int> destinations;
        std::vector<std::wstring> labels;
        for (int r = 0; r < RegionCount; ++r)
        {
            if (r != region && visited[r] && r <= UnlockedRegion())
            {
                destinations.push_back(r);
                labels.push_back(Regions()[r].name);
            }
        }
        labels.push_back(L"머무른다");
        Show(L"전송석 · " + std::wstring(Regions()[region].name),
             destinations.empty()
                 ? L"아직 다른 마을의 주소가 새겨지지 않았다. 마을에 도착하면 "
                   L"그곳의 전송석과 연결된다."
                 : L"발걸음으로 기억한 마을의 불빛이 떠오른다. 돌아갈 곳을 고르자.",
             labels,
             [this, destinations](int choice)
             {
                 if (choice < int(destinations.size()) && !TeleportTo(destinations[choice]))
                 {
                     Show(L"전송석", L"가까운 싸움이 잦아들고, 전송석 곁에서 다시 시도하자.");
                 }
             });
    }
} // namespace proto
