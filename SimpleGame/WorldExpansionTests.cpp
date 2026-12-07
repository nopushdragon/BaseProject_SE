#include "stdafx.h"
#include "Renderer.h"
#include <Windows.h>
#include <iostream>
#include <fstream>

using namespace proto;

bool CampaignWorld::ExpansionTest()
{
    bool ok = true;
    auto check = [&](bool value, const char* message)
    {
        std::cout << "EXPANSION " << (value ? "PASS " : "FAIL ") << message << '\n';
        ok = value && ok;
    };
    CampaignWorld world(911);
    auto& hero = world.Player();
    hero.inventory = {};
    hero.hp = hero.MaxHp();
    check(hero.hp == 38 && hero.MoveSpeed() == 8 && hero.ShotInterval() < .55f &&
              hero.NextXp() == 14,
          "fragile starter, faster movement/attack, earlier first level");
    world.mainStage[0] = 2;
    world.storyEvidence[0] = 1;
    world.sideStage[1] = 1;
    world.questTracking[0] = world.questTracking[RegionCount + 1] = true;
    auto main = world.mainStage, side = world.sideStage, evidence = world.storyEvidence;
    auto tracking = world.questTracking;
    for (int n = 0; n < 4; ++n)
    {
        hero.invulnerable = 0;
        world.HitPlayer(10, 0);
    }
    check(hero.dead, "an unarmored level-one hero dies to four ordinary hits");
    world.Respawn();
    check(!hero.dead && world.mainStage == main && world.sideStage == side &&
              world.storyEvidence == evidence && world.questTracking == tracking,
          "death and succession preserve accepted quests, evidence and checkbox choices");
    hero.level = 6;
    check(hero.MaxHp() == 88 && hero.Damage() > 30 && hero.NextXp() > 14 &&
              hero.ShotInterval() < .4f,
          "levels meaningfully improve survival, damage and attack cadence");

    auto path = std::filesystem::temp_directory_path() /
                ("lantern-expansion-" + std::to_string(GetCurrentProcessId()) + ".save");
    world.savePath = path;
    auto legacy = [&](bool finale)
    {
        std::ofstream out(path);
        out << "LAST_LANTERN_CAMPAIGN 5 911\n6 3 0 2 " << (finale ? 7 : 0) << '\n';
        for (int r = 0; r < 7; ++r)
        {
            out << (finale   ? 5
                    : r == 0 ? 2
                             : 0)
                << ' ' << (r == 1 ? 1 : 0) << " 0 0 0 " << (r == 0 && !finale ? 1 : 0) << '\n';
        }
        for (int n = 0; n < 52; ++n)
        {
            out << "0 ";
        }
        out << "\nSETTLEMENTS 7 141 351 0\n";
        for (int r = 0; r < 7; ++r)
        {
            out << (r == 2) << ' ';
        }
        out << '\n';
        for (int n = 0; n < 14; ++n)
        {
            out << "0 ";
        }
        out << '\n';
        for (int n = 0; n < 140; ++n)
        {
            const auto& h = world.households[n];
            out << h.id << ' ' << h.region << ' ' << h.building << ' ' << h.family << ' '
                << int(h.kind) << ' ' << int(h.temperament) << " -300 0 0 " << h.members.size();
            for (int id : h.members)
            {
                out << ' ' << id;
            }
            out << '\n';
        }
        out << "141 0 20 141 " << int(HouseholdKind::Successor) << " 0 0 0 5 1 351\n";
        for (int n = 0; n < 350; ++n)
        {
            const auto& i = world.residents[n];
            out << i.id << ' ' << i.origin << ' ' << i.ordinal << ' ' << i.household << ' '
                << i.family << ' ' << i.member << '\n';
        }
        out << "351 0 50 141 141 0\nFINALE " << finale << " 0 0\nEND\n";
    };
    legacy(false);
    check(world.Load() && world.mainStage[0] == 2 && world.storyEvidence[0] == 1 &&
              world.sideStage[1] == 1 && world.visited[2] && world.residents.size() == 951 &&
              world.households.size() == 381 && world.residents.back().id == 951 &&
              world.residents.back().household == 381 &&
              world.households.back().members[0] == 951 && world.questTracking[0],
          "v5 migration adds twelve towns and remaps the old successor family without losing "
          "progress");
    check(world.EnableSaving(), "expanded progress saved atomically as v6");
    world.persistence = false;
    check(world.Load() && world.questTracking[0] && world.questTracking[RegionCount + 1],
          "v6 restores independent main and side tracking");
    legacy(true);
    check(world.Load() && world.InvasionActive() && world.finaleRequirements == 7 &&
              world.mainStage[18] == 0,
          "a legacy final invasion remains playable alongside the new town stories");
    check(world.EnableSaving(), "legacy final invasion can be saved in the expanded format");
    world.persistence = false;
    check(world.Load() && world.InvasionActive(),
          "imported final invasion survives a v6 round trip");
    world.mainStage[7] = 1;
    auto* giver = dynamic_cast<TownNpc*>(world.scene->Find(world.StoryNpc(7, 0)));
    if (giver)
    {
        world.Talk(*giver);
    }
    check(giver && world.dialogue == world.MainQuestObjective(7),
          "new town dialogue describes its own quest during an imported final invasion");
    std::filesystem::remove(path);
    return ok;
}

bool Renderer::ExpansionTest(const std::string& captures)
{
    bool ok = CampaignWorld::ExpansionTest();
    auto* world = Campaign();
    if (!world)
    {
        return false;
    }
    auto check = [&](bool condition, const char* name)
    {
        std::cout << "JOURNAL " << (condition ? "PASS " : "FAIL ") << name << '\n';
        ok = condition && ok;
    };
    for (int r = 0; r < 9; ++r)
    {
        world->mainStage[r] = 1;
    }
    world->sideStage[0] = 1;
    world->questTracking[0] = world->questTracking[RegionCount] = true;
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
            check(Capture(captures + name + ".bmp"), "capture");
        }
    };
    click(145, 825);
    check(world->questOpen && !world->Player().attacking,
          "quest image button opens the journal without attacking");
    capture("-main-journal");
    click(351, 320);
    check(!world->questTracking[0], "clicking a main checkbox hides that target");
    click(351, 320);
    click(1195, 735);
    check(world->questPage == 1, "accepted quests have a second page");
    capture("-journal-page2");
    click(700, 250);
    capture("-side-journal");
    click(351, 320);
    check(world->sideQuestTab && !world->questTracking[RegionCount] && world->questTracking[0],
          "side tracking toggles independently of main tracking");
    click(351, 320);
    check(CancelTitleDialog() && !world->questOpen, "Escape closes the journal");
    capture("-tracked-goals");
    click(1548, 50);
    float elapsed = world->elapsed;
    Update(.05f, 1, 0);
    capture("-help");
    check(world->helpOpen && world->elapsed == elapsed && !world->Player().attacking,
          "information image button opens translucent help and pauses gameplay input");
    CancelTitleDialog();
    std::cout << "EXPANDED WORLD TEST " << (ok ? "PASS" : "FAIL") << '\n';
    return ok;
}
