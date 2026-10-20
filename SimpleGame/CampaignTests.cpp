#include "stdafx.h"
#include "CampaignWorld.h"
#include "SpriteAtlas.h"
#include "MonitorServer.h"
#include <Windows.h>
#include <iostream>
#include <fstream>

namespace proto
{
    bool CampaignWorld::SelfTest()
    {
        bool ok = SettlementTest();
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
                for (int y = 0; y < SpriteHeight; ++y)
                {
                    for (int x = 0; x < SpriteWidth; ++x)
                    {
                        size_t pixel = (((row % SpriteRows) * SpriteHeight + y) *
                                            (SpriteWidth * SpriteColumns) +
                                        ((row / SpriteRows) * 8 + dir) * SpriteWidth + x) *
                                       4;
                        opaque += spritePixels[pixel + 3] != 0;
                    }
                }
                spritesValid = spritesValid && opaque > 20;
            }
        }
        check(spritesValid,
              "all new eight-direction animation and prop cells are populated across atlas pages");
        // Reproduce the old no-player patrol/return oscillation on a controlled flat field.
        CampaignWorld ecology(911);
        ecology.autonomousEnabled = false;
        ecology.scene->DestroyAll<Adventurer>(ecology.Root());
        ecology.scene->FlushDestroyed();
        ecology.scene->DestroyAll<EnemyActor>(ecology.Root());
        ecology.scene->FlushDestroyed();
        auto flat = std::make_shared<FarmingMap>(911);
        std::fill(flat->blocked.begin(), flat->blocked.end(), 0);
        ecology.map = flat;
        ecology.Player().SetWorldPosition({0, 0, 30});
        ecology.Player().autoFire = false;
        auto& ambient = ecology.scene->Spawn<EnemyActor>(ecology.Root(), 8, V3{});
        ambient.species = 0;
        ambient.home = {};
        int turns = 0, rests = 0, moves = 0, returns = 0;
        bool stationaryFacing = true, bounded = true;
        for (int frame = 0; frame < 2400; ++frame)
        {
            int facing = ambient.facing;
            ecology.UpdateEnemies(1.f / 60);
            turns += facing != ambient.facing;
            rests += !ambient.moving;
            moves += ambient.moving;
            returns += ambient.behavior.Current() == BtAction::ReturnHome;
            stationaryFacing = stationaryFacing && (ambient.moving || ambient.facing == facing);
            bounded = bounded && Dot(ambient.WorldPosition(), ambient.WorldPosition()) <= 16.01f;
        }
        std::cout << "Ambient sample: seconds=40 turns=" << turns << " idle_frames=" << rests
                  << " moving_frames=" << moves << " return_frames=" << returns << '\n';
        check(turns < 40 && rests > 120 && moves > 120 && returns == 0 && stationaryFacing &&
                  bounded,
              "unthreatened monsters rest and patrol without home-threshold facing oscillation");
        ambient.SetWorldPosition({0, 0, 0});
        ambient.restTime = 5;
        ambient.patrolActive = false;
        int stillFacing = ambient.facing;
        ecology.UpdateEnemies(.05f);
        check(!ambient.moving && ambient.facing == stillFacing,
              "zero-distance idle preserves facing");
        ecology.Player().SetWorldPosition({0, 0, 100});
        ecology.UpdateEnemies(.05f);
        check(ambient.dormant && !ambient.moving && ambient.behavior.Current() == BtAction::Idle,
              "distant AI is explicitly dormant");
        ecology.Player().SetWorldPosition({0, 0, 10});
        ecology.flow = flat->Distances(ecology.Player().WorldPosition());
        ecology.UpdateEnemies(.05f);
        check(ambient.alerted && ambient.behavior.Current() == BtAction::Chase,
              "nearby visible player interrupts rest");
        ambient.SetWorldPosition({0, 0, 5});
        ecology.Player().SetWorldPosition({0, 0, 30});
        for (int frame = 0; frame < 330; ++frame)
        {
            ecology.UpdateEnemies(.016f);
        }
        check(!ambient.returningHome &&
                  Dot(ambient.WorldPosition(), ambient.WorldPosition()) < .36f &&
                  ambient.behavior.Current() == BtAction::Idle,
              "losing the player latches return until arrival then rests");
        for (float z : {-2.f, 0.f, 2.f})
        {
            flat->blocked[flat->Cell(2, z)] = 1;
        }
        ambient.SetWorldPosition({6, 0, 0});
        ambient.returningHome = true;
        ambient.patrolActive = false;
        bool collisionFree = true;
        for (int frame = 0; frame < 1200 && ambient.returningHome; ++frame)
        {
            ecology.UpdateEnemies(.016f);
            collisionFree = collisionFree && flat->CanStand(ambient.WorldPosition(), .36f);
        }
        check(!ambient.returningHome && collisionFree &&
                  Dot(ambient.WorldPosition(), ambient.WorldPosition()) < .13f,
              "return path goes around blocked cells without crossing obstacles");
        CampaignWorld world(911);
        bool placementValid = true, populationValid = true;
        for (const auto& npc : world.scene->Query<TownNpc>())
        {
            populationValid = populationValid && world.map->CanStand(npc.WorldPosition());
        }
        for (int r = 0; r < RegionCount; ++r)
        {
            const auto& houses = VillageBuildings(r);
            placementValid = placementValid && houses.size() == HomesPerTown;
            for (size_t i = 0; i < houses.size(); ++i)
            {
                for (size_t j = i + 1; j < houses.size(); ++j)
                {
                    auto d = houses[i].position - houses[j].position;
                    placementValid =
                        placementValid &&
                        (std::abs(d.x) >= (houses[i].width + houses[j].width) * .5f + 1 ||
                         std::abs(d.z) >= (houses[i].depth + houses[j].depth) * .5f + 1);
                }
            }
            int townX = int(std::floor(TownPosition(r).x / ChunkSize));
            for (int z = -4; z <= 3; ++z)
            {
                for (int x = townX - 4; x <= townX + 3; ++x)
                {
                    auto chunk = world.map->BuildCampaign(x, z);
                    for (const auto& object : chunk.objects)
                    {
                        if (object.name != "Regional vegetation" &&
                            object.name != "Reeds and grass")
                        {
                            continue;
                        }
                        V3 low{1e9f, 1e9f, 1e9f}, high{-1e9f, -1e9f, -1e9f};
                        for (size_t i = object.first; i < object.first + object.count; ++i)
                        {
                            auto p = chunk.vertices[i].p;
                            low.x = std::min(low.x, p.x);
                            low.z = std::min(low.z, p.z);
                            high.x = std::max(high.x, p.x);
                            high.z = std::max(high.z, p.z);
                        }
                        for (const auto& house : houses)
                        {
                            auto center = TownPosition(r) + house.position;
                            placementValid =
                                placementValid && (high.x < center.x - house.width * .5f - .5f ||
                                                   low.x > center.x + house.width * .5f + .5f ||
                                                   high.z < center.z - house.depth * .5f - .5f ||
                                                   low.z > center.z + house.depth * .5f + .5f);
                        }
                    }
                }
            }
        }
        check(placementValid, "all town house counts, spacing and vegetation geometry clearance");
        check(populationValid,
              "all 350 residents spawn on walkable terrain after house layout changes");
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
        for (int r = 0; r < RegionCount; ++r)
        {
            for (auto p : {TownPosition(r), CluePosition(r), EntrancePosition(r), SidePosition(r)})
            {
                int c = world.map->Cell(p.x, p.z);
                connected = connected && c >= 0 && reach[c] >= 0 && world.map->CanStand(p);
            }
        }
        check(connected, "all villages, fields and quest locations have traversable routes");
        bool openFields = true, singlePasses = true;
        for (int r = 0; r < RegionCount; ++r)
        {
            auto town = TownPosition(r);
            for (V3 p : {town + V3{0, 0, -100},
                         town + V3{0, 0, 100},
                         V3{town.x - 100, 0, RoadZ(town.x - 100)},
                         V3{town.x + 120, 0, RoadZ(town.x + 120)}})
            {
                int c = world.map->Cell(p.x, p.z);
                openFields = openFields && c >= 0 && reach[c] >= 0 && world.map->CanStand(p);
            }
            if (r == RegionCount - 1)
            {
                continue;
            }
            FarmingMap sealed = *world.map;
            auto gate = GatePosition(r);
            for (int i = 0; i < int(sealed.blocked.size()); ++i)
            {
                auto p = sealed.Center(i);
                if (std::abs(p.x - RidgeX(r, p.z)) < 4 && std::abs(p.z - gate.z) <= 5)
                {
                    sealed.blocked[i] = 1;
                }
            }
            auto distances = sealed.Distances(town);
            auto next = TownPosition(r + 1);
            singlePasses = singlePasses && distances[sealed.Cell(next.x, next.z)] < 0;
        }
        check(openFields, "fields extend over 100m in all four directions around each town");
        check(singlePasses,
              "sealing each mountain pass disconnects the next region; no edge bypass");
        auto limited = world.map->Distances(world.map->start, 48);
        auto nextTown = TownPosition(1);
        check(limited[world.map->Cell(nextTown.x, nextTown.z)] < 0 &&
                  limited[world.map->Cell(world.map->start.x, world.map->start.z)] == 0,
              "combat flow has bounded search radius on the rectangular grid");
        bool seededRoutes = true;
        for (uint32_t seed : {1u, 8237u})
        {
            FarmingMap variant(seed, true);
            auto reachable = variant.Distances(variant.start);
            for (int r = 0; r < RegionCount; ++r)
            {
                for (auto p :
                     {TownPosition(r), CluePosition(r), EntrancePosition(r), SidePosition(r)})
                {
                    seededRoutes = seededRoutes && variant.CanStand(p) &&
                                   reachable[variant.Cell(p.x, p.z)] >= 0;
                }
            }
        }
        check(seededRoutes, "quest routes remain accessible across terrain seeds");
        std::filesystem::create_directories("artifacts");
        std::ofstream("artifacts/monitor-overworld.json") << CampaignSnapshot(world, 1);

        check(world.scene->Query<TownNpc>().size() == RegionCount * ResidentsPerTown &&
                  world.Enemies().size() == RegionCount * MonstersPerRegion,
              "distinct regional population");
        world.Player().SetWorldPosition(TownPosition(1));
        world.Update(.016f,
                     0,
                     0,
                     [](V3)
                     {
                         return true;
                     });
        check(world.Player().WorldPosition().x <= GatePosition(0).x - 4,
              "unfinished story gate blocks next village");
        for (int r = 0; r < RegionCount; ++r)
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
            check(world.scene->Query<TownNpc>(world.Root(), true).size() ==
                      RegionCount * ResidentsPerTown,
                  "inactive overworld population remains observable in boss instances");
            if (r == 0)
            {
                std::ofstream("artifacts/monitor-dungeon.json") << CampaignSnapshot(world, 2);
            }
            auto* boss = const_cast<EnemyActor*>(world.Boss());
            check(boss && boss->species == (r == 6 ? 26 : 24 + RegionArt(r)) && boss->region == r,
                  "region-specific boss configured");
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
            check(world.mainStage[r] == 5 &&
                      world.UnlockedRegion() == std::min(RegionCount - 1, r + 1),
                  "report opens next village without optional quest requirement");
        }
        check(world.hope == RegionCount + (RegionCount + 1) / 2 && !world.cleared,
              "ending preserves explorable world and optional quests");
        check(world.EventCount(1, WorldEventKind::Rumor) == 1 &&
                  world.EventCount(3, WorldEventKind::Rumor) == 1 &&
                  world.EventCount(1, WorldEventKind::BossDefeated) == 1,
              "actual story rumors and boss victories enter the event journal once");
        std::ofstream("artifacts/monitor-completed.json") << CampaignSnapshot(world, 3);
        for (int i = 0; i < 210; ++i)
        {
            ecology.RecordEvent(WorldEventKind::Murder,
                                0,
                                L"검증용 사건",
                                L"테스트 입력; 실제 플레이 사건 아님",
                                1,
                                2);
        }
        check(ecology.Events().size() == 200 &&
                  ecology.EventCount(0, WorldEventKind::Murder) == 210 &&
                  ecology.Events().back().id == ecology.EventCount(),
              "event journal bounds memory while preserving counts and ordered IDs");
        std::ofstream("artifacts/monitor-event-fixture.json") << CampaignSnapshot(ecology, 1);
        CampaignWorld combat(911);
        combat.autonomousEnabled = false;
        combat.scene->DestroyAll<Adventurer>(combat.Root());
        combat.scene->FlushDestroyed();
        combat.Player().autoFire = true;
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
        journey.autonomousEnabled = false;
        journey.scene->DestroyAll<Adventurer>(journey.Root());
        journey.scene->FlushDestroyed();
        journey.Player().autoFire = true;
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
            for (int tick = 0; tick < 7000 && !journey.Player().dead; ++tick)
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
            auto p = journey.Player().WorldPosition();
            std::cout << "Walk failed from " << p.x << "," << p.z << " to " << target.x << ","
                      << target.z << '\n';
            return false;
        };
        bool journeyOk = true;
        for (int r = 0; r < RegionCount && journeyOk; ++r)
        {
            auto talkToGiver = [&]()
            {
                for (auto& npc : journey.scene->Query<TownNpc>())
                {
                    if (npc.region == r && npc.role == 0)
                    {
                        // The longer trip allows the resident to walk away from its earlier
                        // position.
                        for (int attempt = 0; attempt < 4; ++attempt)
                        {
                            if (!walkTo(npc.WorldPosition()))
                            {
                                return false;
                            }
                            auto delta = npc.WorldPosition() - journey.Player().WorldPosition();
                            if (Dot(delta, delta) < 3.5f * 3.5f)
                            {
                                break;
                            }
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
        check(journeyOk && journey.mainStage[RegionCount - 1] == 5,
              "seven-region journey through real movement, quests and combat without stat or kill "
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
