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
    auto* campaign = Campaign();
    if (!campaign)
    {
        return;
    }
    float X = float(x) * 1600 / std::max(width, 1), Y = float(y) * 900 / std::max(height, 1);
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
    draw.Panel(28, 28, 310, 114);
    draw.Icon(0, 47, 48, 26, {.85f, .35f, .32f});
    draw.Fill(85, 52, 225, 13, {.19f, .19f, .18f});
    draw.Fill(85, 52, 225 * hero.hp / hero.MaxHp(), 13, {.71f, .30f, .29f});
    draw.Fill(85, 78, 225, 4, {.20f, .23f, .24f});
    draw.Fill(85, 78, 225 * float(hero.xp) / hero.NextXp(), 4, {.48f, .70f, .68f});
    draw.Text(49, 99, 120, 27, L"등불지기  " + std::to_wstring(hero.level), 18);
    draw.Icon(1, 210, 97, 20, {.95f, .75f, .38f});
    draw.Text(239, 96, 85, 27, L"희망 " + std::to_wstring(world.hope), 18);
    draw.Text(650, 35, 350, 45, world.Location(), 28, {.94f, .86f, .67f});
    int region = world.Region();
    draw.Panel(1140, 28, 432, 126);
    draw.Icon(3, 1157, 45, 22, {.92f, .76f, .39f});
    draw.Text(1193, 46, 355, 32, Regions()[region].quest, 21, {.94f, .81f, .52f});
    draw.Text(1165, 87, 380, 52, world.Objective(), 19);
    if (world.sideStage[region] > 0 && world.sideStage[region] < 3)
    {
        draw.Panel(1180, 167, 392, 83);
        draw.Text(1200, 181, 350, 25, Regions()[region].sideName, 18, {.51f, .75f, .82f});
        draw.Text(1200,
                  210,
                  350,
                  30,
                  world.sideStage[region] == 1 ? Regions()[region].sideItem
                                               : Regions()[region].sideNpc,
                  17);
    }
    auto project = [&](V3 p)
    {
        float X =
            currentVP.v[0] * p.x + currentVP.v[4] * p.y + currentVP.v[8] * p.z + currentVP.v[12];
        float Y =
            currentVP.v[1] * p.x + currentVP.v[5] * p.y + currentVP.v[9] * p.z + currentVP.v[13];
        return V3{(X * .5f + .5f) * 1600, (.5f - Y * .5f) * 900, 0};
    };
    for (const auto& npc : scene->Query<TownNpc>())
    {
        V3 p = npc.WorldPosition();
        if (Dot(p - player, p - player) > 22 * 22)
        {
            continue;
        }
        auto screen = project(p + V3{0, 3.1f, 0});
        bool quest = npc.role == 0 ? world.mainStage[npc.region] < 5
                                   : npc.role == 1 && world.sideStage[npc.region] < 3;
        if (quest)
        {
            draw.Icon(3,
                      screen.x - 9,
                      screen.y - 12,
                      18,
                      npc.role == 1 ? V3{.4f, .75f, .85f} : V3{.95f, .77f, .39f});
        }
        if (Dot(p - player, p - player) < 4.2f * 4.2f)
        {
            draw.Text(screen.x - 75, screen.y - 38, 170, 26, npc.DisplayName(), 17);
        }
    }
    for (const auto& t : world.damageTexts)
    {
        auto p = project(t.position + V3{0, 2.5f + (1 - t.time) * .8f, 0});
        draw.Text(p.x - 20, p.y, 80, 38, std::to_wstring(int(t.amount)), 24, {1, .8f, .46f});
    }
    if (const auto* boss = world.Boss())
    {
        draw.Panel(480, 103, 640, 66);
        draw.Text(650, 111, 430, 29, MonsterName(boss->species), 20);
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
        V3 goal = project(world.ObjectivePosition());
        if (goal.x < 45 || goal.x > 1550 || goal.y < 180 || goal.y > 760)
        {
            goal.x = std::clamp(goal.x, 50.f, 1530.f);
            goal.y = std::clamp(goal.y, 185.f, 750.f);
            draw.Icon(1, goal.x - 12, goal.y - 12, 24, {.9f, .74f, .36f});
        }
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
    uiCalls = draw.End();
    drawCalls += uiCalls;
}

namespace
{
    bool SpriteContactSheet(const std::string& path, bool npcs)
    {
        auto atlas = BuildSpriteAtlas();
        const int columns = npcs ? 3 : 5, W = columns * 96, H = 6 * 144;
        std::vector<unsigned char> bitmap(W * H * 3);
        for (int y = 0; y < H; ++y)
        {
            for (int x = 0; x < W; ++x)
            {
                int region = y / 144, slot = x / 96;
                int row = npcs ? 32 + (region * 3 + slot) * 6
                               : 140 + (slot == 4 ? 24 + region : region * 4 + slot) * 6;
                size_t source =
                    (((row % SpriteRows) * 48 + (y % 144) / 3) * (SpriteWidth * SpriteColumns) +
                     (row / SpriteRows) * 256 + (x % 96) / 3) *
                    4;
                size_t dest = ((H - 1 - y) * W + x) * 3;
                bool opaque = atlas[source + 3] > 0;
                bitmap[dest] = opaque ? atlas[source + 2] : 31;
                bitmap[dest + 1] = opaque ? atlas[source + 1] : 28;
                bitmap[dest + 2] = opaque ? atlas[source] : 24;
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
    ok = CampaignWorld::SelfTest() && ok;
    if (!captures.empty())
    {
        ok = SpriteContactSheet(captures + "-npcs.bmp", true) &&
             SpriteContactSheet(captures + "-monsters.bmp", false) && ok;
    }
    for (int r = 0; r < 6; ++r)
    {
        for (int prior = 0; prior < r; ++prior)
        {
            campaign->mainStage[prior] = 5;
            campaign->bossDefeated[prior] = true;
        }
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
                batchStable = batchStable && staticUploadBytes == 0 && drawCalls == 14 &&
                              glGetError() == GL_NO_ERROR;
            }
            std::cout << "ENVIRONMENT BATCH " << (batchStable ? "PASS" : "FAIL")
                      << ": 120 warm frames, 14 draws/frame, zero static uploads\n";
            ok = batchStable && ok;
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
                  {"pass", GatePosition(0) + V3{-8, 0, 0}}})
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
        campaign->mainStage[r] = 3;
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
    std::cout << "CAMPAIGN RENDER " << (ok ? "PASS" : "FAIL")
              << ": six villages, Korean sprite UI, dialogue, six boss instances, GL state\n";
    return ok;
}
