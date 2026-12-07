#include "stdafx.h"
#include "Renderer.h"
#include <Windows.h>
#include <fstream>
#include <iostream>

using namespace proto;

bool Renderer::TitleTest(const std::string& captures)
{
    bool ok = true;
    auto check = [&](bool condition, const char* name)
    {
        std::cout << "TITLE " << (condition ? "PASS " : "FAIL ") << name << '\n';
        ok = condition && ok;
    };
    // All destructive cases use a new, isolated slot. Player progress is never opened for writing.
    auto directory = std::filesystem::temp_directory_path() /
                     ("last-lantern-title-test-" + std::to_string(GetCurrentProcessId()));
    std::filesystem::create_directories(directory);
    const auto slot = directory / "single.save";
    auto bytes = [&]()
    {
        std::ifstream input(slot, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>());
    };
    auto menu = [&]()
    {
        ClearCampaignScene();
        title = std::make_unique<TitleScreen>(slot);
    };
    auto click = [&](int x, int y)
    {
        Pointer(x, y);
        AttackButton(true);
        AttackButton(false);
    };
    auto capture = [&](const char* name)
    {
        Draw();
        glFinish();
        check(glGetError() == GL_NO_ERROR, name);
        if (!captures.empty())
        {
            check(Capture(captures + name + ".bmp"), "capture written");
        }
    };

    menu();
    float before = clock;
    Update(.05f, 1, 1);
    Command('i');
    Command(' ');
    Zoom(3);
    click(800, 690);
    capture("-empty");
    check(title && !game && clock == before && !std::filesystem::exists(slot),
          "menu pauses simulation, blocks gameplay and disables empty Continue");
    title.reset();
    check(!std::filesystem::exists(slot), "closing the title creates no save");
    menu();
    Resize(960, 720);
    click(480, 504);
    click(480, 20);
    capture("-letterbox");
    check(title && !game, "4:3 letterbox and disabled-button hit testing");
    campaignSeed = 1234;
    click(480, 423);
    check(!title && Campaign() && Campaign()->map->seed == 1234 && std::filesystem::exists(slot),
          "New Game starts directly in an empty slot and saves immediately");
    if (!Campaign())
    {
        return false;
    }
    Resize(1600, 900);
    auto* world = Campaign();
    world->Player().level = 7;
    world->Player().xp = 11;
    world->Player().weapon = 2;
    world->EquipItem(0);
    world->mainStage[2] = 2;
    world->storyEvidence[2] = 1;
    world->visited[2] = true;
    world->checkpoint = 2;
    world->rewardMailbox[0] = 16;
    auto bag = world->Player().inventory.bag;
    auto equipment = world->Player().inventory.equipped;
    check(world->Save(), "fixture saved through the campaign serializer");
    menu();
    const auto saved = bytes();
    capture("-existing");
    click(800, 555);
    capture("-confirm");
    check(title && !game && bytes() == saved, "New Game waits for overwrite confirmation");
    click(800, 690);
    check(title && !game && bytes() == saved, "modal blocks the underlying Continue button");
    click(600, 605);
    check(title && !game && bytes() == saved && !CancelTitleDialog(),
          "Cancel preserves the save byte for byte");
    click(800, 555);
    check(CancelTitleDialog() && bytes() == saved, "Escape cancels overwrite");
    click(800, 555);
    Command('\r');
    check(title && !game && bytes() == saved && !CancelTitleDialog(),
          "confirmation keyboard focus defaults to Cancel");
    campaignSeed = 2345;
    click(800, 690);
    world = Campaign();
    check(world && !title && world->map->seed == 1234 && world->LoadedSave() &&
              world->Player().level == 7 && world->Player().xp == 11 &&
              world->Player().weapon == 2 && world->Player().inventory.bag == bag &&
              world->Player().inventory.equipped == equipment && world->mainStage[2] == 2 &&
              world->storyEvidence[2] == 1 && world->checkpoint == 2 && world->visited[2] &&
              world->rewardMailbox[0] == 16 && !world->Player().attacking,
          "Continue restores saved seed, growth, equipment, quests, waystones and rewards");
    if (!world)
    {
        return false;
    }
    capture("-continued");
    menu();
    click(800, 555);
    click(1000, 605);
    world = Campaign();
    check(world && !title && world->map->seed == 2345 && world->Player().level == 1 &&
              world->Player().xp == 0 && world->mainStage[2] == 0 && !world->visited[2] &&
              bytes() != saved,
          "Confirm replaces the same slot with a fresh campaign");
    if (!world)
    {
        return false;
    }
    capture("-new-game");
    menu();
    const auto replacement = bytes();
    check(SetFileAttributesW(slot.c_str(), FILE_ATTRIBUTE_READONLY) != FALSE,
          "prepare a read-only save");
    click(800, 555);
    click(1000, 605);
    check(title && !game && bytes() == replacement,
          "failed overwrite reports an error and preserves the existing slot");
    capture("-write-error");
    SetFileAttributesW(slot.c_str(), FILE_ATTRIBUTE_NORMAL);
    {
        std::ofstream invalid(slot);
        invalid << "LAST_LANTERN_CAMPAIGN 5 2345\n7 11";
    }
    menu();
    const auto corrupt = bytes();
    click(800, 690);
    check(title && !game && bytes() == corrupt,
          "truncated Continue stays on the title and preserves the file");
    capture("-load-error");
    {
        std::ofstream invalid(slot);
        invalid << "invalid header";
    }
    menu();
    const auto invalid = bytes();
    click(800, 690);
    check(title && !game && bytes() == invalid, "invalid-header Continue preserves the file");
    click(800, 555);
    click(1000, 605);
    if (!Campaign())
    {
        return false;
    }
    world = Campaign();
    world->mainStage.fill(5);
    world->hope = RegionCount;
    Update(.01f, 0, 0);
    check(world->InvasionActive() && world->Save(), "save an active final invasion");
    menu();
    click(800, 690);
    world = Campaign();
    size_t fires = 0;
    for (auto& point : scene->Query<CampaignPoint>())
    {
        fires += point.kind == 9 && point.visible;
    }
    check(world && world->InvasionActive() &&
              world->Enemies().size() > RegionCount * MonstersPerRegion && fires > 0,
          "Continue rebuilds invasion enemies and visible story objects from the saved state");
    capture("-invasion-continued");
    ClearCampaignScene();
    size_t files = 0;
    for (const auto& entry : std::filesystem::directory_iterator(directory))
    {
        ++files;
    }
    check(files == 1, "all seeds share one save file and failed writes leave no temporary files");
    title = std::make_unique<TitleScreen>(slot);
    Resize(1920, 900);
    click(960, 555);
    check(title && !game && CancelTitleDialog(),
          "ultrawide letterbox buttons use matching hit boxes");
    Resize(1600, 900);
    title.reset();
    std::filesystem::remove(slot);
    std::filesystem::remove(directory);
    check(glGetError() == GL_NO_ERROR, "GL state and resources remain valid");
    std::cout << "TITLE TEST " << (ok ? "PASS" : "FAIL") << '\n';
    return ok;
}
