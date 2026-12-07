#include "stdafx.h"
#include "CampaignWorld.h"

namespace proto
{
    std::vector<CampaignWorld::QuestEntry> CampaignWorld::QuestJournal() const
    {
        std::vector<QuestEntry> result;
        for (int r = 0; r < RegionCount; ++r)
        {
            if (mainStage[r] > 0)
            {
                result.push_back({r,
                                  r,
                                  false,
                                  mainStage[r] == 5,
                                  questTracking[r] && mainStage[r] < 5,
                                  Regions()[r].quest,
                                  mainStage[r] == 5 ? L"마을 이야기 완료" : MainQuestObjective(r),
                                  MainQuestPosition(r)});
            }
            if (sideStage[r] > 0)
            {
                V3 target = SidePosition(r);
                if (sideStage[r] >= 2)
                {
                    auto* npc = scene->Find(StoryNpc(r, 1));
                    target = npc ? npc->WorldPosition() : TownPosition(r);
                }
                result.push_back({RegionCount + r,
                                  r,
                                  true,
                                  sideStage[r] == 3,
                                  questTracking[RegionCount + r] && sideStage[r] < 3,
                                  Regions()[r].sideName,
                                  sideStage[r] == 3 ? L"이웃의 이야기 완료"
                                  : sideStage[r] == 1
                                      ? std::wstring(Regions()[r].sideItem) + L" 찾기"
                                      : std::wstring(Regions()[r].sideNpc) + L"에게 돌아가기",
                                  target});
            }
        }
        if (invasion)
        {
            result.push_back(
                {RegionCount * 2,
                 FinalRegion,
                 false,
                 finalDefeated,
                 questTracking[RegionCount * 2] && !finalDefeated,
                 L"마지막 등불 · 흑무의 왕",
                 finalDefeated ? L"흑무 침공 종결" : L"문턱 남쪽 포털에서 아르덴을 토벌한다",
                 InFinalDungeon() ? map->bossRoom : FinalPortalPosition()});
        }
        return result;
    }

    void CampaignWorld::TrackQuest(int id, bool enabled)
    {
        for (const auto& quest : QuestJournal())
        {
            if (quest.id == id && !quest.completed)
            {
                questTracking[id] = enabled;
                if (!quest.side && id < RegionCount && enabled)
                {
                    trackedQuest = id;
                }
                Save();
                return;
            }
        }
    }
} // namespace proto
