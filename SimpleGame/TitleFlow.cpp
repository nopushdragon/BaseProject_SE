#include "stdafx.h"
#include "Renderer.h"
#include <iostream>
#include <fstream>

using namespace proto;

bool Renderer::CancelTitleDialog()
{
    if (title)
    {
        return title->Cancel();
    }
    if (auto* campaign = Campaign())
    {
        bool open = campaign->questOpen || campaign->helpOpen || campaign->inventoryOpen;
        campaign->questOpen = campaign->helpOpen = campaign->inventoryOpen = false;
        if (open)
        {
            CancelInput();
        }
        return open;
    }
    return false;
}

void Renderer::ClearCampaignScene()
{
    for (auto& job : pendingChunks)
    {
        try
        {
            if (job.second.valid())
            {
                job.second.get();
            }
        }
        catch (const std::exception& error)
        {
            std::cerr << "[TITLE] Chunk cleanup: " << error.what() << '\n';
        }
    }
    pendingChunks.clear();
    for (auto& chunk : chunks)
    {
        Release(chunk.second);
    }
    chunks.clear();
    ClearMeshCache();
    game.reset();
    scene = std::make_shared<SceneGraph>();
    staticDependencies.clear();
    staticGroups.clear();
    staticFreeRanges.clear();
    staticStarts.clear();
    staticCounts.clear();
    staticTail = 0;
    staticSceneRevision = UINT64_MAX;
    sceneRevision = 0;
    streamX = streamZ = 999999;
}

void Renderer::StartTitleAction(TitleScreen::Action action)
{
    if (action == TitleScreen::Action::None)
    {
        return;
    }
    const bool resume = action == TitleScreen::Action::Continue;
    uint32_t seed = campaignSeed;
    if (resume)
    {
        std::ifstream saved(title->SaveFile());
        std::string magic;
        int version = 0;
        if (!(saved >> magic >> version >> seed) || magic != "LAST_LANTERN_CAMPAIGN" ||
            version < 1 || version > 6)
        {
            title->Error(L"세이브 파일을 읽을 수 없습니다. 파일을 확인해 주세요.");
            return;
        }
    }
    try
    {
        auto nextScene = std::make_shared<SceneGraph>();
        auto next =
            std::make_unique<CampaignWorld>(seed, nextScene, false, resume, title->SaveFile());
        if (resume && !next->LoadedSave())
        {
            title->Error(L"세이브 데이터가 손상되었거나 지원하지 않는 형식입니다.");
            return;
        }
        scene = std::move(nextScene);
        game = std::move(next);
        player = game->Player().WorldPosition();
        cameraTarget = player + V3{0, 0, -1};
        sceneRevision = Campaign()->mapRevision;
        DrainStreaming();
        if (!Campaign()->EnableSaving())
        {
            ClearCampaignScene();
            title->Error(L"세이브 파일을 저장할 수 없습니다. 폴더의 쓰기 권한을 확인해 주세요.");
            return;
        }
        CancelInput();
        clock = actionTime = walkTime = 0;
        facing = game->Player().facing;
        title.reset();
        profileLog << "campaign_start mode=" << (resume ? "continue" : "new") << " seed=" << seed
                   << " save_slot=single" << std::endl;
    }
    catch (const std::exception& error)
    {
        std::cerr << "[TITLE] Campaign start failed: " << error.what() << '\n';
        ClearCampaignScene();
        title->Error(L"게임을 시작할 수 없습니다. 게임 파일과 저장 폴더를 확인해 주세요.");
        return;
    }
    StartMonitoring(deferredMonitorPort, deferredOpenMonitor);
}
