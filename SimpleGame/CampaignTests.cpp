#include "stdafx.h"
#include "CampaignWorld.h"
#include "SpriteAtlas.h"
#include <Windows.h>
#include <iostream>
#include <fstream>

namespace proto
{
    bool CampaignWorld::SelfTest()
    {
        bool ok = true;
        auto check = [&](bool condition, const char* name)
        {
            std::cout << "Campaign test: " << name << ' ' << (condition ? "PASS" : "FAIL") << '\n';
            ok = condition && ok;
        };
        auto spritePixels = BuildSpriteAtlas();
        bool spritesValid = true;
        for (int row = 32; row < 338; ++row)
        {
            for (int dir = 0; dir < 8; ++dir)
            {
                int opaque = 0;
                for (int y = 0; y < 48; ++y)
                {
                    for (int x = 0; x < 32; ++x)
                    {
                        size_t pixel =
                            (((row % SpriteRows) * 48 + y) * (SpriteWidth * SpriteColumns) +
                             (row / SpriteRows) * 256 + dir * 32 + x) *
                            4;
                        opaque += spritePixels[pixel + 3] != 0;
                    }
                }
                spritesValid = spritesValid && opaque > 20;
            }
        }
        check(spritesValid,
              "all new eight-direction animation and prop cells are populated across atlas pages");
        CampaignWorld world(911);
        auto close = [&]()
        {
            while (world.dialogOpen)
            {
                world.Choose(0);
            }
        };
        auto talk = [&](int r, int role)
        {
            for (auto& npc : world.scene->Query<TownNpc>())
            {
                if (npc.region == r && npc.role == role)
                {
                    world.Player().SetWorldPosition(npc.WorldPosition() + V3{0, 0, 1.8f});
                    world.Interact();
                    break;
                }
            }
        };
        auto reach = world.map->Distances(world.map->start);
        bool connected = true;
        for (int r = 0; r < 6; ++r)
        {
            for (auto p : {TownPosition(r), CluePosition(r), EntrancePosition(r), SidePosition(r)})
            {
                int c = world.map->Cell(p.x, p.z);
                connected = connected && c >= 0 && reach[c] >= 0 && world.map->CanStand(p);
            }
        }
        check(connected, "all villages, fields and quest locations have traversable routes");
        check(world.scene->Query<TownNpc>().size() == 18 && world.Enemies().size() == 72,
              "distinct regional population");
        world.Player().SetWorldPosition(TownPosition(1));
        world.Update(.016f,
                     0,
                     0,
                     [](V3)
                     {
                         return true;
                     });
        check(world.Player().WorldPosition().x <= TownPosition(0).x + 46,
              "unfinished story gate blocks next village");
        for (int r = 0; r < 6; ++r)
        {
            talk(r, 0);
            check(world.mainStage[r] == 1, "main quest accepted at its village");
            close();
            world.EnterDungeon(r);
            check(world.instance == -1, "boss entry requires investigation and report");
            world.Player().SetWorldPosition(CluePosition(r));
            world.Interact();
            close();
            check(world.mainStage[r] == 2, "field discovery recorded");
            talk(r, 0);
            close();
            check(world.mainStage[r] == 3, "story conversation unlocks dungeon");
            if (r % 2 == 0)
            {
                talk(r, 1);
                close();
                world.Player().SetWorldPosition(SidePosition(r));
                world.Interact();
                close();
                talk(r, 1);
                world.Choose(r == 2 ? 1 : 0);
                close();
                check(world.sideStage[r] == 3 && world.sideChoice[r] > 0,
                      "optional quest choice and reward persisted");
                auto hope = world.hope;
                talk(r, 1);
                close();
                check(world.hope == hope, "optional reward cannot be claimed twice");
            }
            world.EnterDungeon(r);
            check(world.instance == r && world.Enemies().size() == 1 &&
                      world.scene->Query<TownNpc>().empty(),
                  "boss instance isolates overworld actors");
            auto* boss = const_cast<EnemyActor*>(world.Boss());
            check(boss && boss->species == 24 + r, "region-specific boss configured");
            if (boss)
            {
                auto id = boss->Id();
                world.Defeat(*boss);
                world.scene->Destroy(id);
                world.scene->FlushDestroyed();
            }
            check(world.mainStage[r] == 4 && world.bossDefeated[r],
                  "boss victory advances mandatory quest");
            world.LeaveDungeon();
            world.EnterDungeon(r);
            check(!world.Boss(), "defeated boss stays defeated on revisit");
            world.LeaveDungeon();
            talk(r, 0);
            close();
            check(world.mainStage[r] == 5 && world.UnlockedRegion() == std::min(5, r + 1),
                  "report opens next village without optional quest requirement");
        }
        check(world.hope == 9 && !world.cleared,
              "ending preserves explorable world and optional quests");
        CampaignWorld combat(911);
        combat.mainStage[0] = 3;
        combat.EnterDungeon(0);
        for (int step = 0; step < 4000 && !combat.bossDefeated[0] && !combat.Player().dead; ++step)
        {
            auto input = combat.VerificationInput();
            combat.Update(.05f,
                          input.x,
                          input.z,
                          [](V3)
                          {
                              return true;
                          });
        }
        check(combat.bossDefeated[0] && !combat.Player().dead,
              "first boss beatable with starting stats, movement and real projectiles");
        CampaignWorld journey(911);
        auto advanceDialogue = [&]()
        {
            while (journey.dialogOpen)
            {
                journey.Choose(0);
            }
        };
        auto walkTo = [&](V3 target)
        {
            auto distances = journey.map->Distances(target);
            for (int tick = 0; tick < 2400 && !journey.Player().dead; ++tick)
            {
                V3 p = journey.Player().WorldPosition();
                if (Dot(p - target, p - target) < 2.1f * 2.1f)
                {
                    return true;
                }
                V3 destination = target;
                if (!journey.map->LineOfSight(p, target, .34f))
                {
                    int cell = journey.map->Cell(p.x, p.z), best = cell;
                    if (cell < 0)
                    {
                        return false;
                    }
                    for (auto step : {std::pair<int, int>{1, 0}, {-1, 0}, {0, 1}, {0, -1}})
                    {
                        int X = cell % journey.map->dimension + step.first,
                            Z = cell / journey.map->dimension + step.second;
                        if (!journey.map->Open(X, Z))
                        {
                            continue;
                        }
                        int candidate = Z * journey.map->dimension + X;
                        if (distances[candidate] >= 0 &&
                            (distances[best] < 0 || distances[candidate] < distances[best]))
                        {
                            best = candidate;
                        }
                    }
                    destination = journey.map->Center(best);
                    if (!journey.map->LineOfSight(p, destination, .34f))
                    {
                        destination = journey.map->Center(cell);
                    }
                }
                for (const auto& enemy : journey.Enemies())
                {
                    if (enemy.windup > 0 &&
                        Dot(p - enemy.strikePosition, p - enemy.strikePosition) < 4)
                    {
                        auto away = Unit(p - enemy.strikePosition);
                        if (Dot(away, away) < .1f)
                        {
                            away = {0, 0, 1};
                        }
                        auto evade = p + away * 3;
                        if (journey.map->CanStand(evade))
                        {
                            destination = evade;
                        }
                        break;
                    }
                }
                auto direction = Unit(destination - p);
                journey.Update(.05f,
                               direction.x,
                               direction.z,
                               [](V3)
                               {
                                   return true;
                               });
            }
            return false;
        };
        bool journeyOk = true;
        for (int r = 0; r < 6 && journeyOk; ++r)
        {
            auto talkToGiver = [&]()
            {
                for (auto& npc : journey.scene->Query<TownNpc>())
                {
                    if (npc.region == r && npc.role == 0)
                    {
                        if (!walkTo(npc.WorldPosition()))
                        {
                            return false;
                        }
                        journey.Interact(npc.Id());
                        advanceDialogue();
                        return true;
                    }
                }
                return false;
            };
            journeyOk = talkToGiver() && walkTo(CluePosition(r));
            if (!journeyOk)
            {
                break;
            }
            journey.Interact();
            advanceDialogue();
            journeyOk = talkToGiver() && walkTo(EntrancePosition(r));
            if (!journeyOk)
            {
                break;
            }
            journey.Interact();
            if (journey.instance != r)
            {
                journeyOk = false;
                break;
            }
            for (int tick = 0; tick < 4000 && !journey.bossDefeated[r] && !journey.Player().dead;
                 ++tick)
            {
                auto input = journey.VerificationInput();
                journey.Update(.05f,
                               input.x,
                               input.z,
                               [](V3)
                               {
                                   return true;
                               });
            }
            journeyOk =
                journey.bossDefeated[r] && !journey.Player().dead && walkTo(journey.map->start);
            if (!journeyOk)
            {
                break;
            }
            journey.Interact();
            journeyOk = journey.instance == -1 && talkToGiver() && journey.mainStage[r] == 5;
            std::cout << "Journey region=" << r << " level=" << journey.Player().level
                      << " health=" << journey.Player().hp << " stage=" << journey.mainStage[r]
                      << " instance=" << journey.instance << " complete=" << journeyOk << '\n';
        }
        check(journeyOk && journey.mainStage[5] == 5,
              "six-region journey through real movement, quests and combat without stat or kill "
              "overrides");
        BehaviorTree enemy, npc(true);
        BtContext c;
        c.winding = true;
        c.leashed = true;
        check(enemy.Tick(c) == BtAction::ResolveAttack, "attack telegraph has priority");
        c.winding = false;
        check(enemy.Tick(c) == BtAction::ReturnHome, "enemy leashes to its field");
        c = {};
        c.playerNear = true;
        check(npc.Tick(c) == BtAction::Talk, "NPC conversation interrupts patrol");
        c.threat = c.timid = true;
        check(npc.Tick(c) == BtAction::Flee, "timid NPC flees danger");
        auto temporary =
            std::filesystem::temp_directory_path() /
            ("lantern-campaign-test-" + std::to_string(GetCurrentProcessId()) + ".save");
        world.savePath = temporary;
        world.persistence = true;
        check(world.Save(), "campaign saved atomically");
        world.persistence = false;
        CampaignWorld restored(911);
        restored.savePath = temporary;
        check(restored.Load() && restored.mainStage == world.mainStage &&
                  restored.sideChoice == world.sideChoice &&
                  restored.Player().level == world.Player().level,
              "quest, choices and growth survive reload");
        {
            std::ofstream bad(temporary);
            bad << "invalid";
        }
        check(!restored.Load() && restored.mainStage == world.mainStage,
              "corrupt save rejected without partial mutation");
        std::error_code error;
        std::filesystem::remove(temporary, error);
        return ok;
    }
} // namespace proto
