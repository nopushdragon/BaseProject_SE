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
        if (Dot(d, d) < TownSafeRadius * TownSafeRadius)
        {
            checkpoint = r;
        }
    }

    bool CampaignWorld::TeleportTo(int destination)
    {
        if (instance >= 0 || Player().dead || inventoryOpen || destination < 0 ||
            destination >= RegionCount || !visited[destination])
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
        if (!visited[region])
        {
            visited[region] = true;
            checkpoint = region;
            RecordEvent(WorldEventKind::Waystone,
                        region,
                        L"전송석 활성화",
                        std::wstring(Regions()[region].name) + L"의 주소를 새겼다.",
                        Player().Id());
            if (persistence)
            {
                Save();
            }
        }
        std::vector<int> destinations;
        for (int r = 0; r < RegionCount; ++r)
        {
            if (r != region && visited[r])
            {
                destinations.push_back(r);
            }
        }
        constexpr int perPage = 6;
        int pages = std::max(1, int((destinations.size() + perPage - 1) / perPage));
        waystonePage = std::clamp(waystonePage, 0, pages - 1);
        std::vector<int> options;
        std::vector<std::wstring> labels;
        for (int n = waystonePage * perPage;
             n < std::min(int(destinations.size()), (waystonePage + 1) * perPage);
             ++n)
        {
            options.push_back(destinations[n]);
            labels.push_back(Regions()[destinations[n]].name);
        }
        if (waystonePage > 0)
        {
            options.push_back(-1);
            labels.push_back(L"이전");
        }
        if (waystonePage + 1 < pages)
        {
            options.push_back(-2);
            labels.push_back(L"다음");
        }
        options.push_back(-3);
        labels.push_back(L"닫기");
        Show(L"전송석 · " + std::wstring(Regions()[region].name) + L" · " +
                 std::to_wstring(waystonePage + 1) + L"/" + std::to_wstring(pages),
             destinations.empty() ? L"다른 마을의 전송석에 직접 손을 대면 이곳과 연결된다."
                                  : L"기억한 마을의 불빛을 골라 이동한다.",
             labels,
             [this, options, region](int choice)
             {
                 int destination = options[choice];
                 if (destination == -1 || destination == -2)
                 {
                     waystonePage += destination == -1 ? -1 : 1;
                     OpenWaystone(region);
                 }
                 else if (destination >= 0 && !TeleportTo(destination))
                 {
                     Show(L"전송석", L"가까운 싸움이 잦아들고 전송석 곁에서 다시 시도하자.");
                 }
             });
    }
} // namespace proto
