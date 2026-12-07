#include "stdafx.h"
#include "CampaignWorld.h"
#include <iostream>

namespace proto
{
    void CampaignWorld::RecordEvent(WorldEventKind kind,
                                    int region,
                                    const std::wstring& title,
                                    const std::wstring& detail,
                                    ActorId actor,
                                    ActorId subject)
    {
        if (region < 0 || region >= RegionCount || size_t(kind) >= eventCounts[region].size())
        {
            return;
        }
        if (kind == WorldEventKind::Rumor ||
            (kind == WorldEventKind::Quest && mainStage[region] == 5))
        {
            settlementRumors[region] = std::min(8.f, settlementRumors[region] + 2.f);
        }
        if (kind == WorldEventKind::Murder || kind == WorldEventKind::Damage)
        {
            settlementDanger[region] = std::min(
                8.f, settlementDanger[region] + (kind == WorldEventKind::Murder ? 3.f : .15f));
        }
        events.push_back({nextEvent++, elapsed, kind, region, actor, subject, title, detail});
        ++eventCounts[region][size_t(kind)];
        if (events.size() > 200)
        {
            events.pop_front();
        }
        const auto& e = events.back();
        std::cout << "[EVENT] id=" << e.id << " type=" << int(e.kind) << " region=" << e.region
                  << " actor=" << e.actor << " subject=" << e.subject << " time=" << e.time << '\n';
    }

    uint64_t CampaignWorld::EventCount(int region, WorldEventKind kind) const
    {
        return eventCounts.at(region).at(size_t(kind));
    }

    std::wstring CampaignWorld::SettlementType(int r) const
    {
        const wchar_t* types[] = {L"숲속 피난 마을",
                                  L"곡창 마을",
                                  L"광산·공방 마을",
                                  L"호숫가 마을",
                                  L"기록원 마을",
                                  L"원정·피난 거점",
                                  L"재건·정착 마을"};
        return types[r % 7];
    }

    std::wstring CampaignWorld::SettlementEthos(int r) const
    {
        const wchar_t* before[] = {L"상호부조",
                                   L"배급 갈등",
                                   L"강제 동원",
                                   L"추모와 고립",
                                   L"기록 통제",
                                   L"피난민 연대",
                                   L"거처를 되찾는 사람들"};
        const wchar_t* after[] = {L"환대와 나눔",
                                  L"공동 배급",
                                  L"직업 선택의 자유",
                                  L"애도와 재개방",
                                  L"증언 보존",
                                  L"자유로운 왕래",
                                  L"독립과 돌봄의 공존"};
        return mainStage[r] == 5 ? after[r % 7] : before[r % 7];
    }

    std::wstring CampaignWorld::SettlementSituation(int r) const
    {
        if (InvasionActive())
        {
            return L"흑무 침공 · 화재와 주민 대피";
        }
        if (mainStage[r] == 5)
        {
            return L"회복 중 · 마을의 의뢰 완료";
        }
        return L"불안 · 마을의 문제가 아직 풀리지 않음";
    }
} // namespace proto
