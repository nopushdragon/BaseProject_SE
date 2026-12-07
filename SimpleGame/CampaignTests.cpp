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
        ecology.scene->DestroyAll<TownNpc>(ecology.Root());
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
        ambient.targetRefresh = 0;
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
              "all residents spawn on walkable terrain after house layout changes");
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
                    world.Interact(npc.Id());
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
        bool roadNetwork = VillageRoads().size() == 36;
        for (const auto& route : VillageRoads())
        {
            V3 center = (TownPosition(route.first) + TownPosition(route.second)) * .5f;
            int cell = world.map->Cell(center.x, center.z);
            roadNetwork &= cell >= 0 && reach[cell] >= 0 && TrailDistance(center) < .1f;
        }
        check(roadNetwork, "all 36 radial and perimeter roads traverse the expanded map");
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
        const auto loaded = [](V3)
        {
            return true;
        };
        world.autonomousEnabled = false;
        world.Player().invulnerable = 500;
        world.Player().SetWorldPosition(TownPosition(4) + V3{0, 0, 5});
        world.Update(.05f, 0, 1, loaded);
        check(world.Region() == 4 && world.CompletedTowns() == 0,
              "any town can be visited at the start");
        world.EnterDungeon(4);
        check(world.instance == 4 && world.Boss() && world.scene->Query<TownNpc>().empty(),
              "optional boss rooms work independently of story");
        std::ofstream("artifacts/monitor-dungeon.json") << CampaignSnapshot(world, 2);
        world.LeaveDungeon();
        world.EnterDungeon(FinalInstance);
        check(world.instance == -1, "final arena is sealed before the stories finish");
        float baseHp = (*world.Enemies().begin()).maxHp;
        std::vector<int> order = {6, 3, 0, 5, 1, 4, 2};
        for (int r = RegionCount - 1; r >= 7; --r)
        {
            order.push_back(r);
        }
        const int witnessTowns[] = {1, 1, 4, 3, 6, 5, 2};
        const int witnessRoles[] = {0, 1, 0, 1, 0, 1, 0};
        const int fieldActions[] = {2, 1, 3, 1, 2, 1, 1};
        bool journeys = true;
        for (int r : order)
        {
            talk(r, 0);
            close();
            journeys &= world.mainStage[r] == 1;
            talk(r < 7 ? witnessTowns[r] : 7 + ((r - 7) ^ 1), r < 7 ? witnessRoles[r] : 0);
            close();
            journeys &= world.mainStage[r] == 2;
            for (int i = 0; i < (r < 7 ? fieldActions[r] : (r - 7) % 4 == 0 ? 2 : 1); ++i)
            {
                world.Player().SetWorldPosition(
                    world.ResolveStand(CluePosition(r) + V3{5.f * i, 0, -5.f * i}));
                world.Interact();
                close();
            }
            if (r == 1 || r == 5 || (r >= 7 && ((r - 7) % 4 == 1 || (r - 7) % 4 == 2)))
            {
                journeys &= !world.encounterEnemies[r].empty();
                if (r == 5 || (r >= 7 && (r - 7) % 4 == 1))
                {
                    for (ActorId id : world.encounterEnemies[r])
                    {
                        if (auto* enemy = world.scene->Find(id))
                        {
                            world.ApplyCombatHit(*enemy, 10000, world.Player().Id());
                        }
                    }
                }
                for (int t = 0; t < 246; ++t)
                {
                    world.UpdateStories(.05f);
                }
            }
            journeys &= world.mainStage[r] == 3;
            talk(r, 0);
            close();
            journeys &= world.mainStage[r] == 5 && !world.bossDefeated[r];
        }
        check(
            journeys && world.CompletedTowns() == RegionCount && world.hope == RegionCount,
            "nineteen main stories resolve out of order with cross-town witnesses and no optional "
            "boss kills");
        world.Update(.05f, 0, 0, loaded);
        check(world.InvasionActive() && world.InvasionReveal() > 0 &&
                  (*world.Enemies().begin()).maxHp > baseHp * 2 &&
                  world.EventCount(FinalRegion, WorldEventKind::Invasion) == 1,
              "the last completed story triggers the reveal and raises enemy strength");
        for (int t = 0; t < 102; ++t)
        {
            world.Update(.05f, 0, 0, loaded);
        }
        world.Player().SetWorldPosition(world.ResolveStand(FinalPortalPosition()));
        world.Interact();
        auto* finalBoss = const_cast<EnemyActor*>(world.Boss());
        check(world.InFinalDungeon() && finalBoss && finalBoss->species == 29 &&
                  finalBoss->maxHp == 950,
              "the physical portal opens a distinct final boss arena");
        const auto& items = ItemDatabase::Get().All();
        auto bow = std::find_if(items.begin(),
                                items.end(),
                                [](const ItemSpec& item)
                                {
                                    return item.family == "BOW" && item.tier == 2;
                                });
        if (finalBoss && bow != items.end())
        {
            world.Player().inventory.equipped[0] = bow->id;
            for (int tick = 0; tick < 4200 && world.Boss() && !world.Player().dead; ++tick)
            {
                const auto* boss = world.Boss();
                auto& hero = world.Player();
                V3 target = boss->WorldPosition() - hero.WorldPosition();
                float distance = std::sqrt(Dot(target, target));
                V3 move{};
                hero.aim = Unit(target);
                hero.attacking = distance < 12.5f && boss->windup <= 0;
                if (boss->windup > 0 && distance < 10 && hero.dashCooldown <= 0)
                {
                    move = hero.aim * -1.f;
                    hero.dashRequested = true;
                }
                else if (distance >= 12.5f)
                {
                    move = hero.aim;
                }
                world.Update(.05f, move.x, move.z, loaded);
            }
        }
        close();
        check(world.FinalDefeated() && !world.InvasionActive(),
              "real bow attacks and dodges defeat the final boss and end the invasion");
        world.LeaveDungeon();
        check(world.instance == -1 && world.map->CanStand(world.Player().WorldPosition()),
              "the final arena has a safe return point");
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
        ecology.Player().SetWorldPosition({0, 0, 13});
        ambient.hp = 0;
        std::fill(flat->blocked.begin(), flat->blocked.end(), 0);
        auto& guard = ecology.scene->Spawn<TownNpc>(ecology.overworld, 0, 2, 8);
        auto& civilian = ecology.scene->Spawn<TownNpc>(ecology.overworld, 0, 2, 3);
        guard.SetWorldPosition({5, 0, 5});
        civilian.SetWorldPosition({5, 0, 6});
        auto& invader = ecology.scene->Spawn<EnemyActor>(ecology.overworld, 404, V3{5, 0, 7});
        ecology.Configure(invader, 0, invader.WorldPosition(), 0);
        invader.aggressive = true;
        ecology.UpdateEnemies(.05f);
        auto victim = invader.strikeTarget;
        for (int t = 0; t < 15; ++t)
        {
            ecology.UpdateEnemies(.05f);
        }
        check(victim == civilian.Id() && civilian.hp < 65,
              "aggressive monster hits a town resident");
        float oldHealth = invader.hp;
        for (int t = 0; t < 22; ++t)
        {
            ecology.UpdateResidents(.05f);
            ecology.UpdateProjectiles(.05f);
        }
        check(invader.hp < oldHealth, "the gatekeeper returns fire at an invader");
        auto& raider = ecology.scene->Spawn<Adventurer>(
            ecology.overworld, 0, 3, guard.WorldPosition() + V3{0, 0, 2});
        auto& traveler =
            ecology.scene->Spawn<Adventurer>(ecology.overworld, 0, 1, guard.WorldPosition());
        check(ecology.CanHit(guard.Id(), raider) && !ecology.CanHit(guard.Id(), traveler) &&
                  ecology.CanHit(invader.Id(), traveler) &&
                  !ecology.CanHit(ecology.Player().Id(), civilian),
              "defenders distinguish raiders, travelers and civilians");
        auto openField = std::make_shared<FarmingMap>(*world.map);
        std::fill(openField->blocked.begin(), openField->blocked.end(), 0);
        ecology.map = openField;
        ecology.Player().SetWorldPosition({0, 0, -26});
        guard.hp = civilian.hp = 0;
        raider.hp = 0;
        traveler.SetWorldPosition({0, 0, 36});
        invader.SetWorldPosition({0, 0, 49});
        invader.home = invader.WorldPosition();
        invader.strikeTarget = 0;
        invader.windup = invader.cooldown = 0;
        invader.returningHome = false;
        invader.targetRefresh = 0;
        float startHealth = traveler.hp;
        for (int tick = 0; tick < 220 && traveler.hp == startHealth; ++tick)
        {
            ecology.UpdateEnemies(.05f);
        }
        check(traveler.hp < startHealth && invader.WorldPosition().z < TownSafeRadius,
              "aggressive monster chases into a village and damages an AI adventurer");
        ecology.map = flat;
        ecology.Player().SetWorldPosition({0, 0, 13});
        const V3 start = ecology.Player().WorldPosition();
        ecology.Player().attacking = true;
        ecology.MovePlayer(.05f, 1, 0, loaded);
        const V3 attackMovement = ecology.Player().WorldPosition() - start;
        ecology.Player().attacking = false;
        ecology.MovePlayer(.05f, 1, 0, loaded);
        const V3 walking = ecology.Player().WorldPosition() - start;
        check(Dot(attackMovement, attackMovement) == 0 && Dot(walking, walking) > .001f,
              "held manual attack stops translation and releasing it restores movement");
        bool tiers = true;
        for (int t = 0; t < 4; ++t)
        {
            const auto& db = ItemDatabase::Get();
            const auto* drop = db.Find(db.Drop(0, 1234, true, t));
            tiers &= drop && drop->tier == t &&
                     drop->name.find(L"[T" + std::to_wstring(t + 1) + L"]") == 0;
        }
        check(tiers, "progression tier is enforced in loot and visible in names");
        ecology.HitAdventurer(traveler.Id(), 1000, ecology.Player().Id());
        check(ecology.playerWanted && ecology.CanHit(guard.Id(), ecology.Player()),
              "guard responds to a player who kills a peaceful traveler");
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
                  restored.FinalDefeated() && restored.sideChoice == world.sideChoice &&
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
