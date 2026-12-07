#include "stdafx.h"
#include "EnvironmentArt.h"
#include "Renderer.h"
#include <iostream>
#include <fstream>
#include "SpriteAtlas.h"

using namespace proto;

CampaignWorld* Renderer::Campaign() const
{
    return dynamic_cast<CampaignWorld*>(game.get());
}

void Renderer::SyncCampaignScene()
{
    auto* campaign = Campaign();
    if (!campaign || campaign->mapRevision == sceneRevision)
    {
        return;
    }
    for (auto& job : pendingChunks)
    {
        job.second.get();
    }
    pendingChunks.clear();
    for (auto& chunk : chunks)
    {
        Release(chunk.second);
    }
    chunks.clear();
    ClearMeshCache();
    player = campaign->Player().WorldPosition();
    cameraTarget = player + V3{0, 0, -1};
    streamX = streamZ = 999999;
    sceneRevision = campaign->mapRevision;
    DrainStreaming();
    profileLog << "campaign_transition instance=" << campaign->instance
               << " region=" << campaign->Region() << " revision=" << sceneRevision << std::endl;
}

void Renderer::Click(int x, int y)
{
    if (title)
    {
        StartTitleAction(title->Click(x, y, width, height));
        return;
    }
    auto* campaign = Campaign();
    if (!campaign)
    {
        return;
    }
    float X = float(x) * 1600 / std::max(width, 1), Y = float(y) * 900 / std::max(height, 1);
    if (JournalClick(X, Y))
    {
        return;
    }
    if (!campaign->dialogOpen && !campaign->Player().dead && X < 108 && Y > 784)
    {
        campaign->inventoryOpen = !campaign->inventoryOpen;
        CancelInput();
        return;
    }
    if (campaign->inventoryOpen)
    {
        if (X >= 1248 && X <= 1310 && Y >= 130 && Y <= 194)
        {
            campaign->inventoryOpen = false;
        }
        else if (X >= 690 && X < 1266 && Y >= 240 && Y < 528)
        {
            int cell = int((Y - 240) / 72) * 8 + int((X - 690) / 72);
            campaign->selectedItem = cell;
        }
        else if (X >= 1060 && X <= 1250 && Y >= 655 && Y <= 721)
        {
            campaign->EquipItem(campaign->selectedItem);
        }
        else if (X >= 842 && X <= 1037 && Y >= 655 && Y <= 721)
        {
            campaign->DropItem(campaign->selectedItem);
        }
        else if (X >= 327 && X <= 620 && Y >= 240 && Y < 552)
        {
            int slot = int((Y - 240) / 78);
            campaign->UnequipItem(slot);
        }
        return;
    }
    if (campaign->dialogOpen)
    {
        int n = int(campaign->choices.size());
        float buttonWidth = 1100.f / n;
        if (Y >= 776 && Y <= 840 && X >= 250 && X < 1350)
        {
            campaign->Choose(std::min(n - 1, int((X - 250) / buttonWidth)));
        }
    }
    else if (campaign->Player().dead)
    {
        if (X >= 580 && X <= 1020 && Y >= 490 && Y <= 555)
        {
            campaign->Respawn();
        }
    }
    else
    {
        ActorId selected = 0;
        bool hit = X >= 1260 && X < 1560 && Y >= 780 && Y <= 858;
        for (const auto& npc : scene->Query<TownNpc>())
        {
            auto p = npc.WorldPosition() + V3{0, 1.2f, 0};
            float sx = (currentVP.v[0] * p.x + currentVP.v[4] * p.y + currentVP.v[8] * p.z +
                        currentVP.v[12]) *
                           .5f +
                       .5f;
            float sy = (currentVP.v[1] * p.x + currentVP.v[5] * p.y + currentVP.v[9] * p.z +
                        currentVP.v[13]) *
                           .5f +
                       .5f;
            if (std::abs(X - sx * 1600) < 30 && std::abs(Y - (1 - sy) * 900) < 45)
            {
                hit = true;
                selected = npc.Id();
            }
        }
        for (const auto& stone : scene->Query<CampaignPoint>())
        {
            if (stone.kind != 4)
            {
                continue;
            }
            auto p = stone.WorldPosition() + V3{0, 1.4f, 0};
            float sx = (currentVP.v[0] * p.x + currentVP.v[4] * p.y + currentVP.v[8] * p.z +
                        currentVP.v[12]) *
                           .5f +
                       .5f;
            float sy = (currentVP.v[1] * p.x + currentVP.v[5] * p.y + currentVP.v[9] * p.z +
                        currentVP.v[13]) *
                           .5f +
                       .5f;
            if (std::abs(X - sx * 1600) < 28 && std::abs(Y - (1 - sy) * 900) < 42)
            {
                hit = true;
                selected = stone.Id();
            }
        }
        if (hit)
        {
            campaign->Interact(selected);
        }
    }
    SyncCampaignScene();
}

void Renderer::CampaignOverlay()
{
    auto& world = *Campaign();
    auto& hero = world.Player();
    auto& draw = *ui;
    draw.Begin();
    draw.Panel(28, 28, 310, 142);
    draw.Icon(0, 47, 48, 26, {.85f, .35f, .32f});
    draw.Fill(85, 52, 225, 13, {.19f, .19f, .18f});
    draw.Fill(85, 52, 225 * hero.hp / hero.MaxHp(), 13, {.71f, .30f, .29f});
    draw.Fill(85, 78, 225, 4, {.20f, .23f, .24f});
    draw.Fill(85, 78, 225 * float(hero.xp) / hero.NextXp(), 4, {.48f, .70f, .68f});
    draw.Widget(10, 48, 128, 18, 22);
    draw.Fill(85, 132, 225, 9, {.12f, .16f, .12f});
    draw.Fill(85, 132, 225 * hero.stamina / hero.MaxStamina(), 9, {.30f, .65f, .45f});
    draw.Widget(8, 30, 802, 62, 62);
    draw.Text(49, 99, 120, 27, L"등불지기  " + std::to_wstring(hero.level), 18);
    draw.Icon(1, 210, 97, 20, {.95f, .75f, .38f});
    draw.Text(239, 96, 85, 27, L"희망 " + std::to_wstring(world.hope), 18);
    draw.Text(650, 35, 350, 45, world.Location(), 28, {.94f, .86f, .67f});
    int region = world.Region();
    auto journal = world.QuestJournal();
    int shown = 0;
    for (const auto& quest : journal)
    {
        if (!quest.tracked || shown >= 3)
        {
            continue;
        }
        float y = 98.f + shown++ * 82.f;
        draw.Panel(1138, y, 434, 76);
        draw.Text(
            1151, y + 7, 24, 32, L"!", 25, quest.side ? V3{.31f, .7f, 1} : V3{1, .82f, .21f}, true);
        draw.Text(1185, y + 9, 370, 29, quest.title, 20);
        draw.Text(1154, y + 38, 398, 36, quest.objective, 17);
    }
    draw.MenuArt(2, {1518, 20, 60, 60});
    draw.MenuArt(1, {112, 792, 68, 68});
    auto project = [&](V3 p)
    {
        float X =
            currentVP.v[0] * p.x + currentVP.v[4] * p.y + currentVP.v[8] * p.z + currentVP.v[12];
        float Y =
            currentVP.v[1] * p.x + currentVP.v[5] * p.y + currentVP.v[9] * p.z + currentVP.v[13];
        return V3{(X * .5f + .5f) * 1600, (.5f - Y * .5f) * 900, 0};
    };
    ActorId focusedResident = 0;
    float focusDistance = 4.2f * 4.2f;
    for (const auto& npc : scene->Query<TownNpc>())
    {
        V3 delta = npc.WorldPosition() - player;
        float distance = Dot(delta, delta);
        if (distance >= 4.2f * 4.2f)
        {
            continue;
        }
        if (world.dialogOpen && npc.DisplayName() == world.speaker)
        {
            focusedResident = npc.Id();
            break;
        }
        if (distance < focusDistance)
        {
            focusedResident = npc.Id();
            focusDistance = distance;
        }
    }
    for (const auto& npc : scene->Query<TownNpc>())
    {
        V3 p = npc.WorldPosition();
        if (!npc.Alive() || Dot(p - player, p - player) > 22 * 22)
        {
            continue;
        }
        auto screen = project(TransformPoint(
            npc.WorldMatrix(),
            {0,
             (modelBatch ? (npc.child ? 1.45f : 2.f)
                         : SpriteHeadHeight(npc.frame, npc.facing) * npc.spriteScale),
             0}));
        int quest = world.QuestMarker(npc);
        bool showName = npc.Alive() && npc.Id() == focusedResident;
        float nameWidth = showName ? draw.Nameplate(screen.x, screen.y - 2, npc.DisplayName()) : 0;
        if (quest)
        {
            draw.Text(showName ? screen.x - nameWidth * .5f - 33 : screen.x - 8,
                      screen.y - 36,
                      27,
                      32,
                      L"!",
                      29,
                      quest == 2 ? V3{.31f, .70f, 1.f} : V3{1.f, .82f, .21f},
                      true);
        }
    }
    for (const auto& a : scene->Query<Adventurer>(world.Root()))
    {
        if (a.Dead() || Dot(a.WorldPosition() - player, a.WorldPosition() - player) > 14 * 14)
        {
            continue;
        }
        auto screen = project(a.WorldPosition() + V3{0, 2.16f, 0});
        draw.Nameplate(screen.x,
                       screen.y - 12,
                       a.displayName,
                       a.persona == 3 ? V3{1.f, .65f, .52f} : V3{.85f, .92f, 1.f});
        draw.Fill(screen.x - 25, screen.y - 9, 50, 4, {.08f, .10f, .12f});
        draw.Fill(screen.x - 25, screen.y - 9, 50 * a.hp / a.maxHp, 4, {.48f, .75f, .71f});
    }
    for (const auto& t : world.damageTexts)
    {
        if (Dot(t.position - player, t.position - player) > 30 * 30)
        {
            continue;
        }
        auto p = project(t.position + V3{0, 2.5f + (1 - t.time) * .8f, 0});
        draw.Text(p.x - 20, p.y, 80, 38, std::to_wstring(int(t.amount)), 24, {1, .8f, .46f});
    }
    if (const auto* boss = world.Boss())
    {
        draw.Panel(480, 103, 640, 66);
        draw.Text(650,
                  111,
                  430,
                  29,
                  world.InFinalDungeon() ? FinalBossName : Regions()[boss->region].boss,
                  20);
        draw.Fill(502, 148, 596, 6, {.23f, .15f, .18f});
        draw.Fill(502, 148, 596 * boss->hp / boss->maxHp, 6, {.72f, .29f, .30f});
    }
    if (!world.dialogOpen && !hero.dead)
    {
        auto action = world.Interaction();
        if (!action.empty())
        {
            draw.Panel(1260, 780, 300, 78);
            draw.Icon(2, 1280, 802, 27, {.92f, .77f, .49f});
            draw.Text(1320, 801, 222, 45, action, 20);
        }
        int marker = 0;
        for (const auto& quest : journal)
        {
            if (!quest.tracked)
            {
                continue;
            }
            if (world.instance >= 0 &&
                (quest.side || (quest.region != world.Region() && quest.id != RegionCount * 2)))
            {
                continue;
            }
            V3 target = quest.position;
            if (world.instance >= 0 && !quest.side && quest.region == world.Region())
            {
                target = world.Boss() ? world.map->bossRoom : world.map->start;
            }
            V3 goal = project(target + V3{0, 1.5f, 0});
            bool outside = goal.x < 45 || goal.x > 1550 || goal.y < 180 || goal.y > 760;
            goal.x = std::clamp(goal.x, 50.f, 1530.f);
            goal.y = std::clamp(goal.y, 185.f, 750.f);
            if (outside)
            {
                goal.y = std::clamp(goal.y + (marker++ % 3) * 34.f, 185.f, 750.f);
            }
            draw.Text(goal.x - 12,
                      goal.y - 22,
                      34,
                      42,
                      L"!",
                      32,
                      quest.side ? V3{.25f, .65f, 1} : V3{1, .82f, .15f},
                      true);
            draw.Text(goal.x - 65,
                      goal.y + 20,
                      150,
                      26,
                      Regions()[quest.region].name,
                      15,
                      quest.side ? V3{.5f, .8f, 1} : V3{1, .88f, .4f},
                      true);
        }
    }
    if (world.InvasionReveal() > 0)
    {
        float time = world.InvasionReveal();
        draw.Fill(0, 0, 1600, 900, {.06f, .01f, .07f}, std::min(.48f, time * .3f));
        draw.Panel(280, 610, 1040, 160);
        draw.Text(325,
                  640,
                  950,
                  45,
                  time > 2.8f ? L"모든 마을에 새벽이 오는 듯했다" : L"흑무의 왕 아르덴이 강림했다",
                  29,
                  {1.f, .71f, .39f});
        draw.Text(325,
                  699,
                  950,
                  46,
                  time > 2.8f
                      ? L"빵을 나누고 잃어버린 이름을 다시 불렀다."
                      : L"종이 울리기도 전에 지붕에 불이 붙었다. 문턱 남쪽의 틈에서 왕이 돌아왔다.",
                  22);
    }
    if (world.dialogOpen)
    {
        draw.Panel(220, 584, 1160, 274);
        draw.Icon(2, 247, 607, 25, {.89f, .71f, .41f});
        draw.Text(291, 603, 1000, 38, world.speaker, 25, {.94f, .81f, .53f});
        draw.Text(250, 652, 1100, 113, world.dialogue, 23);
        float w = 1100.f / world.choices.size();
        for (size_t i = 0; i < world.choices.size(); ++i)
        {
            draw.Panel(250 + i * w, 778, w - 12, 60);
            draw.Text(270 + i * w, 793, int(w - 42), 35, world.choices[i], 21);
        }
    }
    if (hero.dead)
    {
        draw.Fill(0, 0, 1600, 900, {.03f, .04f, .04f}, .65f);
        draw.Panel(510, 320, 580, 260);
        draw.Text(560, 353, 510, 50, L"하나의 삶이 남긴 등불", 30);
        draw.Text(560, 416, 480, 60, L"남겨진 기록과 함께, 다음 여정을 잇는다.", 21);
        draw.Panel(580, 490, 440, 65);
        draw.Text(675, 505, 310, 40, L"등불을 잇는다", 23);
    }
    if (world.questOpen || world.helpOpen)
    {
        JournalOverlay();
    }
    if (world.inventoryOpen)
    {
        InventoryOverlay();
    }
    uiCalls = draw.End();
    drawCalls += uiCalls;
}

namespace
{
    bool SpriteContactSheet(const std::string& path, int kind)
    {
        auto atlas = BuildSpriteAtlas();
        const int W = 8 * 96, H = (kind == 0 ? 13 : kind == 1 ? 30 : 20) * 144;
        std::vector<unsigned char> bitmap(W * H * 3);
        for (int y = 0; y < H; ++y)
        {
            for (int x = 0; x < W; ++x)
            {
                int entry = y / 144, dir = x / 96;
                int pose = entry < 16 ? entry : 0;
                int row = kind == 0   ? SpriteResidentFirst + entry * 6
                          : kind == 1 ? SpriteEnemyFirst + entry * 6
                          : kind == 2 ? SpriteClothedBodyFirst + pose
                          : entry < 4 ? 28 + entry
                                      : SpriteDropFirst + entry - 4;
                size_t source = SpritePixel(row, dir, (x % 96) / 2, (y % 144) / 2);
                size_t dest = ((H - 1 - y) * W + x) * 3;
                bool opaque = atlas[source + 3] > 0;
                bitmap[dest] = opaque ? atlas[source + 2] : 31;
                bitmap[dest + 1] = opaque ? atlas[source + 1] : 28;
                bitmap[dest + 2] = opaque ? atlas[source] : 24;
                if (kind == 2)
                {
                    int tier = entry < 16 ? 0 : entry - 16;
                    for (int slot : {2, 1, 3, 0})
                    {
                        source = SpritePixel(SpriteGearFirst + (tier * 4 + slot) * 16 + pose,
                                             dir,
                                             (x % 96) / 2,
                                             (y % 144) / 2);
                        if (atlas[source + 3] >= 128)
                        {
                            bitmap[dest] = atlas[source + 2];
                            bitmap[dest + 1] = atlas[source + 1];
                            bitmap[dest + 2] = atlas[source];
                        }
                    }
                }
            }
        }
        unsigned char header[54] = {};
        header[0] = 'B';
        header[1] = 'M';
        auto put = [&](int offset, uint32_t value)
        {
            for (int i = 0; i < 4; ++i)
            {
                header[offset + i] = static_cast<unsigned char>(value >> (i * 8));
            }
        };
        put(2, uint32_t(54 + bitmap.size()));
        put(10, 54);
        put(14, 40);
        put(18, W);
        put(22, H);
        header[26] = 1;
        header[28] = 24;
        std::ofstream file(path, std::ios::binary);
        file.write(reinterpret_cast<char*>(header), 54);
        file.write(reinterpret_cast<char*>(bitmap.data()), bitmap.size());
        return bool(file);
    }
} // namespace

bool Renderer::CampaignTest(const std::string& captures)
{
    auto* campaign = Campaign();
    if (!campaign)
    {
        return false;
    }
    bool ok = EnvironmentArtTest();
    ok = CampaignWorld::RpgTest() && ok;
    ok = CampaignWorld::LowPolyTest() && ok;
    ok = CampaignWorld::SelfTest() && ok;
    if (!captures.empty())
    {
        ok = SpriteContactSheet(captures + "-npcs.bmp", 0) &&
             SpriteContactSheet(captures + "-monsters.bmp", 1) &&
             SpriteContactSheet(captures + "-player-poses.bmp", 2) &&
             SpriteContactSheet(captures + "-items.bmp", 3) && ok;
    }
    for (int r = 0; r < RegionCount; ++r)
    {
        campaign->Player().SetWorldPosition(TownPosition(r) + V3{0, 0, 5});
        ++campaign->mapRevision;
        SyncCampaignScene();
        Draw();
        ok = ok && glGetError() == GL_NO_ERROR && uiCalls >= 1;
        if (!captures.empty())
        {
            ok = Capture(captures + "-town-" + std::to_string(r) + ".bmp") && ok;
        }
        if (r == 0)
        {
            bool batchStable = true;
            for (int frame = 0; frame < 120; ++frame)
            {
                Draw();
                batchStable = batchStable && staticUploadBytes == 0 && drawCalls <= 34 &&
                              glGetError() == GL_NO_ERROR;
            }
            std::cout << "ENVIRONMENT BATCH " << (batchStable ? "PASS" : "FAIL")
                      << ": 120 warm frames, <=34 draws/frame (two shared identification-ring "
                         "passes), zero static uploads\n";
            ok = batchStable && ok;
            // Exercise the actual input hit regions, equip/unequip flow and scaled mouse
            // projection.
            const float priorSpan = viewSpan;
            Zoom(4);
            bool zoomEnabled = viewSpan < priorSpan;
            Zoom(-4);
            ok &= zoomEnabled && std::abs(viewSpan - priorSpan) < .001f;
            const V3 saved = campaign->Player().WorldPosition();
            campaign->Player().SetWorldPosition(TownPosition(0) + V3{8, 0, -17});
            ++campaign->mapRevision;
            SyncCampaignScene();
            Draw();
            if (!captures.empty())
            {
                ok = Capture(captures + "-occlusion.bmp") && ok;
            }
            campaign->Player().SetWorldPosition(saved);
            ++campaign->mapRevision;
            SyncCampaignScene();
            auto before = campaign->Player().inventory;
            Command('i');
            Click(width * 705 / 1600, height * 255 / 900);
            Click(width * 1120 / 1600, height * 680 / 900);
            bool gearUi = campaign->inventoryOpen && campaign->Player().inventory.equipped[0] == 1;
            Draw();
            if (!captures.empty())
            {
                ok = Capture(captures + "-inventory.bmp") && ok;
            }
            Click(width * 350 / 1600, height * 268 / 900);
            gearUi = gearUi && campaign->Player().inventory.equipped[0] == 0;
            Command('i');
            for (int i = 0; i < 4; ++i)
            {
                campaign->EquipItem(i);
            }
            Draw();
            if (!captures.empty())
            {
                ok = Capture(captures + "-equipped.bmp") && ok;
            }
            campaign->Player().inventory = before;
            std::cout << "INVENTORY INPUT " << (gearUi ? "PASS" : "FAIL")
                      << ": bag selection, equip, unequip, close and rendering\n";
            ok = gearUi && ok;
            campaign->Player().SetWorldPosition(TownPosition(0) + V3{-3, 0, 5});
            Click(width * 1300 / 1600, height * 810 / 900);
            Draw();
            if (!captures.empty())
            {
                ok = Capture(captures + "-dialogue.bmp") && ok;
            }
            campaign->Choose(0);
        }
        if (r == 0)
        {
            for (auto sample :
                 {std::pair<const char*, V3>{"wilderness", TownPosition(0) + V3{0, 0, 100}},
                  {"pass", (TownPosition(0) + TownPosition(3)) * .5f}})
            {
                campaign->Player().SetWorldPosition(sample.second);
                ++campaign->mapRevision;
                SyncCampaignScene();
                Draw();
                ok = ok && glGetError() == GL_NO_ERROR && chunks.size() <= 49;
                if (!captures.empty())
                {
                    ok = Capture(captures + "-" + sample.first + ".bmp") && ok;
                }
            }
        }
        campaign->EnterDungeon(r);
        SyncCampaignScene();
        Draw();
        ok = ok && glGetError() == GL_NO_ERROR;
        if (!captures.empty())
        {
            ok = Capture(captures + "-boss-" + std::to_string(r) + ".bmp") && ok;
        }
        campaign->LeaveDungeon();
        SyncCampaignScene();
    }
    campaign->visited.fill(true);
    campaign->Player().SetWorldPosition(WaystonePosition(0) + V3{0, 0, 3});
    ++campaign->mapRevision;
    SyncCampaignScene();
    campaign->Interact();
    Draw();
    bool stoneUi = campaign->dialogOpen && campaign->choices.size() <= 9;
    if (!captures.empty())
    {
        ok = Capture(captures + "-waystone-menu.bmp") && ok;
    }
    for (int page = 0; page < 2; ++page)
    {
        auto next = std::find(campaign->choices.begin(), campaign->choices.end(), L"다음");
        if (next == campaign->choices.end())
        {
            stoneUi = false;
            break;
        }
        int n = int(campaign->choices.size()), index = int(next - campaign->choices.begin());
        Click(int((250 + (index + .5f) * 1100 / n) * width / 1600), height * 807 / 900);
    }
    int index = 5;
    Click(int((250 + (index + .5f) * 1100 / campaign->choices.size()) * width / 1600),
          height * 807 / 900);
    Draw();
    stoneUi = stoneUi && !campaign->dialogOpen && campaign->Region() == RegionCount - 1 &&
              game->map->CanStand(campaign->Player().WorldPosition()) &&
              glGetError() == GL_NO_ERROR;
    if (!captures.empty())
    {
        ok = Capture(captures + "-waystone-arrival.bmp") && ok;
    }
    for (const auto& npc : scene->Query<TownNpc>())
    {
        if (npc.region == RegionCount - 1 && npc.role == 2 && !npc.child)
        {
            campaign->Player().SetWorldPosition(npc.WorldPosition() + V3{0, 0, 1.8f});
            ++campaign->mapRevision;
            SyncCampaignScene();
            campaign->Interact(npc.Id());
            Draw();
            if (!captures.empty())
            {
                ok = Capture(captures + "-family-dialogue.bmp") && ok;
            }
            campaign->Choose(0);
            break;
        }
    }
    std::cout << "WAYSTONE INPUT " << (stoneUi ? "PASS" : "FAIL")
              << ": paginated destinations, actual clicks, safe arrival and scene streaming\n";
    ok = stoneUi && ok;
    campaign->mainStage.fill(5);
    campaign->Player().SetWorldPosition(TownPosition(0) + V3{0, 0, 5});
    ++campaign->mapRevision;
    campaign->Update(.05f,
                     0,
                     0,
                     [](V3)
                     {
                         return true;
                     });
    SyncCampaignScene();
    Draw();
    ok = ok && campaign->InvasionReveal() > 0 && glGetError() == GL_NO_ERROR;
    if (!captures.empty())
    {
        ok = Capture(captures + "-calm.bmp") && ok;
    }
    for (int tick = 0; tick < 53; ++tick)
    {
        campaign->Update(.05f,
                         0,
                         0,
                         [](V3)
                         {
                             return true;
                         });
    }
    Draw();
    ok = ok && campaign->InvasionLighting() && glGetError() == GL_NO_ERROR;
    if (!captures.empty())
    {
        ok = Capture(captures + "-invasion.bmp") && ok;
    }
    for (int tick = 0; tick < 52; ++tick)
    {
        campaign->Update(.05f,
                         0,
                         0,
                         [](V3)
                         {
                             return true;
                         });
    }
    campaign->Player().SetWorldPosition(FinalPortalPosition());
    campaign->Interact();
    SyncCampaignScene();
    Draw();
    ok = ok && campaign->InFinalDungeon() && glGetError() == GL_NO_ERROR;
    if (!captures.empty())
    {
        ok = Capture(captures + "-final-boss.bmp") && ok;
    }
    campaign->LeaveDungeon();
    SyncCampaignScene();
    std::cout << "CAMPAIGN RENDER " << (ok ? "PASS" : "FAIL")
              << ": nineteen villages, Korean sprite UI, dialogue, optional boss instances, final "
                 "portal, invasion lighting and GL state\n";
    return ok;
}
