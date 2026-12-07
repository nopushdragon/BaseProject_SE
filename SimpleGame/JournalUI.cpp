#include "stdafx.h"
#include "Renderer.h"

using namespace proto;

namespace
{
    std::vector<CampaignWorld::QuestEntry> PageEntries(const CampaignWorld& world)
    {
        auto entries = world.QuestJournal();
        entries.erase(std::remove_if(entries.begin(),
                                     entries.end(),
                                     [&](const auto& q)
                                     {
                                         return q.side != world.sideQuestTab;
                                     }),
                      entries.end());
        std::stable_sort(entries.begin(),
                         entries.end(),
                         [](const auto& a, const auto& b)
                         {
                             return a.completed < b.completed;
                         });
        return entries;
    }
} // namespace

void Renderer::JournalOverlay()
{
    auto& world = *Campaign();
    auto& draw = *ui;
    draw.Fill(0, 0, 1600, 900, {.015f, .025f, .025f}, .55f);
    draw.MenuArt(0, {280, 135, 1040, 660}, .94f);
    draw.MenuArt(5, {1230, 160, 52, 52});
    draw.Text(330, 165, 830, 45, world.helpOpen ? L"여정 안내" : L"퀘스트 기록", 28);
    if (world.helpOpen)
    {
        static const wchar_t* lines[] = {
            L"이동    WASD / 방향키",
            L"달리기    Shift · 기력을 사용하며 빠르게 이동",
            L"회피    Space · 이동 방향으로 대쉬, 정지 중에는 마지막 이동 방향",
            L"공격    마우스 왼쪽 · 커서 방향으로 공격하며 제자리에 멈춤",
            L"상호작용    E / Enter / 마우스 오른쪽",
            L"소지품    왼쪽 아래 가방 버튼 / I · 장비 장착과 해제",
            L"퀘스트    가방 옆 기록 버튼 / Q · 메인과 서브 의뢰 목록",
            L"목표 추적    목록의 체크박스 · 노란 ! 메인, 파란 ! 서브",
            L"시점    마우스 휠 확대·축소 · 전송석은 직접 등록 후 이용",
            L"죽음과 전승    수락한 퀘스트와 추적 기록을 이어받아 계속 진행"};
        for (int i = 0; i < 10; ++i)
        {
            draw.Text(335, 235 + i * 47.f, 900, 43, lines[i], 21);
        }
        return;
    }
    draw.Widget(3, 328, 226, 245, 52);
    draw.Widget(3, 588, 226, 245, 52);
    draw.Text(362,
              239,
              200,
              32,
              L"메인 퀘스트",
              22,
              world.sideQuestTab ? V3{.6f, .6f, .55f} : V3{1, .82f, .3f});
    draw.Text(622,
              239,
              200,
              32,
              L"서브 퀘스트",
              22,
              world.sideQuestTab ? V3{.35f, .75f, 1} : V3{.6f, .6f, .55f});
    auto entries = PageEntries(world);
    int pages = std::max(1, int((entries.size() + 5) / 6));
    world.questPage = std::clamp(world.questPage, 0, pages - 1);
    if (entries.empty())
    {
        draw.Text(
            350, 340, 850, 60, L"수락한 퀘스트가 없습니다. 마을 주민에게 말을 걸어 보세요.", 23);
    }
    for (int row = 0; row < 6 && world.questPage * 6 + row < int(entries.size()); ++row)
    {
        const auto& q = entries[world.questPage * 6 + row];
        float y = 296 + row * 65.f;
        draw.MenuArt(q.tracked ? 4 : 3, {330, y + 3, 42, 42}, q.completed ? .4f : 1.f);
        draw.Text(391,
                  y,
                  815,
                  28,
                  std::wstring(q.completed ? L"완료 · " : L"") + Regions()[q.region].name + L" · " +
                      q.title,
                  21,
                  q.side ? V3{.45f, .78f, 1} : V3{1, .83f, .35f});
        draw.Text(391, y + 29, 815, 34, q.objective, 17);
    }
    draw.Text(338, 718, 660, 40, L"체크한 의뢰의 목표가 화면에 표시됩니다.", 18);
    draw.Text(984,
              728,
              110,
              30,
              std::to_wstring(world.questPage + 1) + L" / " + std::to_wstring(pages),
              18);
    draw.MenuArt(6, {1100, 714, 52, 48});
    draw.MenuArt(7, {1170, 714, 52, 48});
}

bool Renderer::JournalClick(float x, float y)
{
    auto& world = *Campaign();
    if (world.helpOpen || world.questOpen)
    {
        if (x >= 1230 && x <= 1282 && y >= 160 && y <= 212)
        {
            world.helpOpen = world.questOpen = false;
        }
        else if (world.questOpen)
        {
            if (y >= 226 && y <= 278 && x >= 328 && x <= 833)
            {
                world.sideQuestTab = x >= 588;
                world.questPage = 0;
            }
            else
            {
                auto entries = PageEntries(world);
                int pages = std::max(1, int((entries.size() + 5) / 6));
                if (y >= 714 && y <= 762 && x >= 1100 && x <= 1222)
                {
                    world.questPage =
                        std::clamp(world.questPage + (x >= 1170 ? 1 : -1), 0, pages - 1);
                }
                else if (x >= 330 && x <= 372 && y >= 299 && y < 686)
                {
                    int row = int((y - 299) / 65), index = world.questPage * 6 + row;
                    if (index < int(entries.size()) && std::fmod(y - 299, 65.f) <= 42)
                    {
                        world.TrackQuest(entries[index].id, !entries[index].tracked);
                    }
                }
            }
        }
        return true;
    }
    if (world.Player().dead || world.dialogOpen)
    {
        return false;
    }
    if (x >= 1518 && x <= 1578 && y >= 20 && y <= 80)
    {
        world.helpOpen = true;
        world.inventoryOpen = false;
        CancelInput();
        return true;
    }
    if (x >= 112 && x <= 180 && y >= 792 && y <= 860)
    {
        world.questOpen = true;
        world.inventoryOpen = false;
        CancelInput();
        return true;
    }
    return false;
}
