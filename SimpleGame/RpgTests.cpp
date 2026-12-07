#include "stdafx.h"
#include "CampaignWorld.h"
#include "MonitorServer.h"
#include "SpriteAtlas.h"
#include <Windows.h>
#include <fstream>
#include <iostream>
#include <set>

namespace proto
{
    bool CampaignWorld::RpgTest()
    {
        bool ok = true;
        auto check = [&](bool pass, const char* label)
        {
            std::cout << "RPG test: " << label << ' ' << (pass ? "PASS" : "FAIL") << '\n';
            ok = pass && ok;
        };
        CampaignWorld world(911);
        auto& p = world.Player();
        check(!p.autoFire && p.paperDoll && p.inventory.Count() == 4 &&
                  Stats(p.inventory).armor == 0,
              "manual combat and underwear body are defaults");
        bool propsValid = world.map->props.size() > 400;
        std::set<int> kinds;
        for (const auto& prop : world.map->props)
        {
            kinds.insert(int(prop.kind));
            if (PropSolid(prop.kind))
            {
                propsValid = propsValid && !world.map->CanStand(prop.position);
            }
            propsValid = propsValid && !BuildingFootprint(prop.position, prop.region) &&
                         TrailDistance(prop.position) > 3;
        }
        std::vector<int> reusable, visited;
        bool navigationMatches = true;
        for (auto source : {world.map->start, TownPosition(1), V3{99999, 0, 0}})
        {
            world.map->UpdateDistances(source, 12, reusable, visited);
            navigationMatches = navigationMatches && reusable == world.map->Distances(source, 12);
        }
        check(navigationMatches, "reused navigation clears old visits and matches fresh BFS");
        auto reachable = world.map->Distances(world.map->start);
        for (int r = 0; r < RegionCount; ++r)
        {
            for (auto point :
                 {TownPosition(r), CluePosition(r), SidePosition(r), EntrancePosition(r)})
            {
                propsValid = propsValid && reachable[world.map->Cell(point.x, point.z)] >= 0;
            }
        }
        check(propsValid && kinds.size() == 20 && world.map->Connected(),
              "20 cached prop types preserve collision, building clearance and all story routes");
        std::set<std::wstring> names;
        bool residents = true;
        for (auto& npc : world.scene->Query<TownNpc>())
        {
            names.insert(npc.DisplayName());
            residents = residents && world.map->CanStand(npc.home, .32f) && !npc.Purpose().empty();
        }
        check(residents && names.size() == RegionCount * ResidentsPerTown,
              "350 named residents have reachable homes and a purpose");

        // Controlled movement/combat sandbox removes autonomous influences, keeping real collision
        // code.
        world.scene->DestroyAll<EnemyActor>(world.Root());
        world.scene->DestroyAll<Adventurer>(world.Root());
        world.scene->FlushDestroyed();
        auto flat = std::make_shared<FarmingMap>(9);
        std::fill(flat->blocked.begin(), flat->blocked.end(), 0);
        world.map = flat;
        world.autonomousEnabled = false;
        auto loaded = [](V3)
        {
            return true;
        };
        p.SetWorldPosition({});
        p.stamina = p.MaxStamina();
        for (int i = 0; i < 10; ++i)
        {
            world.MovePlayer(.05f, 1, 0, loaded);
        }
        float walk = p.WorldPosition().x;
        p.SetWorldPosition({});
        p.sprintHeld = true;
        for (int i = 0; i < 10; ++i)
        {
            world.MovePlayer(.05f, 1, 0, loaded);
        }
        check(p.WorldPosition().x > walk * 1.6f && p.stamina < p.MaxStamina(),
              "sprint gains speed and consumes shared stamina");
        p.sprintHeld = false;
        for (int i = 0; i < 50; ++i)
        {
            world.MovePlayer(.05f, 0, 0, loaded);
        }
        check(p.stamina == p.MaxStamina(), "rest refills stamina without exceeding the cap");
        p.SetWorldPosition({});
        p.aim = {0, 0, -1};
        p.attacking = true;
        p.dashRequested = true;
        world.MovePlayer(.05f, 1, 1, loaded);
        check(p.WorldPosition().x > .7f && p.WorldPosition().z > .7f &&
                  std::abs(p.WorldPosition().x - p.WorldPosition().z) < .001f &&
                  p.facing == Direction(1, 1),
              "dash uses normalized movement direction even when shooting elsewhere");
        V3 dash = p.dashDirection;
        p.aim = {-1, 0, 0};
        world.MovePlayer(.05f, -1, 0, loaded);
        check(p.dashDirection.x == dash.x && p.dashDirection.z == dash.z,
              "dash direction stays locked until the dash finishes");
        p.dashTime = p.dashCooldown = 0;
        p.stamina = p.MaxStamina();
        p.attacking = false;
        world.MovePlayer(.016f, 1, 0, loaded);
        p.dashRequested = true;
        world.MovePlayer(.016f, 0, 0, loaded);
        check(p.dashDirection.x == 1 && p.dashDirection.z == 0,
              "standing dash remembers the last movement instead of mouse aim");
        p.dashTime = p.dashCooldown = 0;
        p.stamina = p.MaxStamina();
        p.SetWorldPosition({});
        p.inventory.equipped[0] = 1;
        p.aim = {1, 0, 0};
        p.dashRequested = true;
        for (int z = -3; z <= 3; ++z)
        {
            flat->blocked[flat->Cell(2, float(z) * 2)] = 1;
        }
        world.MovePlayer(.05f, 0, 0, loaded);
        float hp = p.hp;
        world.HitPlayer(50, 0);
        check(p.hp == hp && p.stamina == 72, "dash spends 28 stamina and evades incoming damage");
        for (int i = 0; i < 8; ++i)
        {
            world.MovePlayer(.05f, 0, 0, loaded);
        }
        check(p.WorldPosition().x < .7f && flat->CanStand(p.WorldPosition()),
              "dash cannot tunnel through a thin wall");
        p.stamina = 10;
        p.dashCooldown = 0;
        p.dashRequested = true;
        world.MovePlayer(.016f, 0, 0, loaded);
        check(p.dashTime == 0, "insufficient stamina rejects dash");
        std::fill(flat->blocked.begin(), flat->blocked.end(), 0);
        p.SetWorldPosition({});
        p.attacking = false;
        p.dashTime = 0;
        auto& target = world.scene->Spawn<EnemyActor>(world.Root(), 99, V3{0, 0, 5});
        target.hp = target.maxHp = 100;
        world.UpdateProjectiles(.05f);
        check(world.Projectiles().empty(), "nearby enemies do not trigger an automatic shot");
        p.aim = {1, 0, 0};
        p.attacking = true;
        world.UpdateProjectiles(.05f);
        p.attacking = false;
        check(world.Projectiles().empty(), "bow waits for authored release event");
        for (int i = 0; i < 18; ++i)
        {
            world.UpdateProjectiles(.05f);
            world.scene->FlushDestroyed();
        }
        auto bolts = world.Projectiles();
        check(bolts.size() == 1 && bolts.begin()->target == 0 && bolts.begin()->direction.x > .99f,
              "manual shot follows aim and never acquires homing target");
        for (int i = 0; i < 25; ++i)
        {
            world.UpdateProjectiles(.05f);
            world.scene->FlushDestroyed();
        }
        check(target.hp == 100 && world.Projectiles().empty(),
              "off-axis enemies remain unharmed and projectiles expire at range");
        p.aim = {0, 0, 1};
        p.attacking = true;
        world.shotTimer = 0;
        world.UpdateProjectiles(.05f);
        p.attacking = false;
        for (int i = 0; i < 26; ++i)
        {
            world.UpdateProjectiles(.05f);
            world.scene->FlushDestroyed();
        }
        check(target.hp < 100, "a manually aimed straight projectile hits its target");
        world.scene->DestroyAll<ProjectileActor>(world.Root());
        world.scene->FlushDestroyed();
        auto& edgeA = world.scene->Spawn<EnemyActor>(world.Root(), 100, V3{-3.9f, 0, 12});
        auto& edgeB = world.scene->Spawn<EnemyActor>(world.Root(), 101, V3{-3.9f, 0, 12});
        edgeA.species = edgeB.species = 0;
        edgeA.hp = 1;
        edgeB.hp = 100;
        for (int i = 0; i < 2; ++i)
        {
            auto& bolt = world.scene->Spawn<ProjectileActor>(
                world.Root(), V3{-4.3f, 0, 12}, V3{1, 0, 0}, 9.f, 2.f, 0);
            bolt.owner = p.Id();
        }
        world.UpdateProjectiles(.05f);
        check(edgeA.hp <= 0 && edgeB.hp == 98,
              "spatial projectile query crosses negative cells, preserves ties and skips killed "
              "targets");
        world.scene->DestroyAll<EnemyActor>(world.Root());
        world.scene->FlushDestroyed();
        auto& bandit = world.scene->Spawn<Adventurer>(world.overworld, 0, 3, V3{4, 0, 0});
        auto& guard = world.scene->Spawn<Adventurer>(world.overworld, 0, 5, V3{7, 0, 0});
        world.autonomousEnabled = true;
        p.SetWorldPosition({0, 0, -30});
        int healthBefore = int(guard.hp);
        for (int i = 0; i < 80; ++i)
        {
            world.UpdateAdventurers(.05f);
            world.UpdateProjectiles(.05f);
            world.scene->FlushDestroyed();
        }
        check(guard.hp < healthBefore && world.EventCount(0, WorldEventKind::Damage) > 0,
              "autonomous rivals acquire targets and exchange real damage");
        world.HitAdventurer(guard.Id(), 10000, bandit.Id());
        check(guard.Dead() && world.EventCount(0, WorldEventKind::Murder) == 1,
              "lethal adventurer damage records killer and victim once");
        world.HitAdventurer(guard.Id(), 10000, bandit.Id());
        check(world.EventCount(0, WorldEventKind::Murder) == 1,
              "dead adventurers cannot be killed repeatedly");
        world.RecordEvent(WorldEventKind::Rumor, 0, L"\"quote\"", L"line\nslash\\tab\t");
        auto escapedSnapshot = CampaignSnapshot(world, 1);
        check(escapedSnapshot.find("\\\"quote\\\"") != std::string::npos &&
                  escapedSnapshot.find("\\u000a") != std::string::npos &&
                  escapedSnapshot.find("\\u0009") != std::string::npos,
              "fast JSON writer escapes quotes and control characters");
        std::ofstream("artifacts/rpg-monitor.json") << escapedSnapshot;
        world.scene->DestroyAll<Adventurer>(world.Root());
        world.scene->DestroyAll<ProjectileActor>(world.Root());
        world.scene->FlushDestroyed();

        Inventory inventory;
        for (int i = 0; i < 32; ++i)
        {
            inventory.Add(i == 0 ? 5 : 1);
        }
        inventory.equipped[0] = 1;
        check(inventory.Equip(0) && inventory.bag[0] == 1 && inventory.equipped[0] == 5 &&
                  inventory.Count() == 32,
              "full bag supports atomic equipment swap");
        check(!inventory.Unequip(0) && inventory.equipped[0] == 5,
              "full bag rejects unequip without deleting gear");
        inventory.bag[4] = 0;
        check(inventory.Unequip(0) && inventory.bag[4] == 5 && inventory.equipped[0] == 0,
              "unequip transfers item into a free cell");
        p.inventory = inventory;
        world.GrantEquipment(16);
        check(world.rewardMailbox[0] == 16, "full bag keeps quest rewards in a persistent mailbox");
        auto save = std::filesystem::temp_directory_path() /
                    ("lantern-rpg-test-" + std::to_string(GetCurrentProcessId()) + ".save");
        world.savePath = save;
        world.persistence = true;
        check(world.Save(), "equipment and mailbox save atomically");
        world.persistence = false;
        p.inventory = {};
        world.rewardMailbox = {};
        check(world.Load() && p.inventory.Count() == 32 && world.rewardMailbox[0] == 16,
              "bag and queued quest reward survive reload");
        p.inventory.bag[3] = 0;
        world.DeliverRewards();
        check(p.inventory.bag[3] == 16 && world.rewardMailbox[0] == 0,
              "making space delivers the queued reward once");
        p.SetWorldPosition({});
        p.aim = {0, 0, 1};
        int droppedItem = p.inventory.bag[3];
        world.scene->DestroyAll<LootActor>(world.Root());
        world.scene->FlushDestroyed();
        bool dropped = world.DropItem(3);
        world.Collect(.1f);
        check(dropped && !p.inventory.bag[3] && world.Loot().size() == 1 &&
                  world.Loot().begin()->value == droppedItem,
              "dropping equipment frees a slot and suppresses immediate magnetic recollection");
        auto before = p.inventory;
        {
            std::ofstream out(save);
            out << "LAST_LANTERN_CAMPAIGN 3 911\n1 0 0 0 0\n";
            for (int i = 0; i < 6; ++i)
            {
                out << "0 0 0 0 0\n";
            }
            for (int i = 0; i < 52; ++i)
            {
                out << (i == 0 ? 999 : 0) << ' ';
            }
        }
        check(!world.Load() && p.inventory.bag == before.bag,
              "invalid item IDs reject a save without partial changes");
        {
            std::ofstream out(save);
            out << "LAST_LANTERN_CAMPAIGN 1 911\n1 0 0 0 0\n";
            for (int i = 0; i < 6; ++i)
            {
                out << "0 0 0 0 0\n";
            }
        }
        check(world.Load() && p.inventory.Count() == 4,
              "legacy saves migrate with basic equipment in the bag");
        std::error_code error;
        std::filesystem::remove(save, error);
        bool tables = true;
        for (int r = 0; r < RegionCount; ++r)
        {
            for (uint32_t roll = 0; roll < 1000; ++roll)
            {
                tables =
                    tables && ItemDatabase::Get().Find(ItemDatabase::Get().Drop(r, roll, true));
            }
            tables = tables && ItemDatabase::Get().Find(ItemDatabase::Get().Reward(r, false)) &&
                     ItemDatabase::Get().Find(ItemDatabase::Get().Reward(r, true));
        }
        check(tables, "every region has valid weighted loot and main/side quest rewards");
        auto pixels = BuildSpriteAtlas();
        bool frames = true;
        for (int row = SpriteBodyFirst; row < SpriteGearFirst + 16 * 16; ++row)
        {
            for (int dir = 0; dir < 8; ++dir)
            {
                int opaque = 0;
                for (int y = 0; y < SpriteHeight; ++y)
                {
                    for (int x = 0; x < SpriteWidth; ++x)
                    {
                        opaque += pixels[(((row % SpriteRows) * SpriteHeight + y) * SpriteWidth *
                                              SpriteColumns +
                                          ((row / SpriteRows) * 8 + dir) * SpriteWidth + x) *
                                             4 +
                                         3] != 0;
                    }
                }
                frames = frames && opaque > 4;
            }
        }
        check(frames,
              "body and all sixteen equipment items cover 16 poses in all eight directions");
        bool directions = true;
        for (int first : {SpriteBodyFirst,
                          SpriteNpcFirst,
                          SpriteResidentFirst,
                          SpriteEnemyFirst,
                          SpriteDropFirst})
        {
            int count = first == SpriteBodyFirst       ? 1
                        : first == SpriteNpcFirst      ? 18
                        : first == SpriteResidentFirst ? 22
                        : first == SpriteEnemyFirst    ? 30
                                                       : 16;
            for (int entry = 0; entry < count; ++entry)
            {
                int row = first + entry * (first == SpriteDropFirst ? 1 : 6);
                std::set<uint64_t> hashes;
                for (int dir = 0; dir < 8; ++dir)
                {
                    uint64_t hash = 14695981039346656037ull;
                    for (int y = 0; y < SpriteHeight; ++y)
                    {
                        for (int x = 0; x < SpriteWidth; ++x)
                        {
                            size_t pixel = SpritePixel(row, dir, x, y);
                            for (int channel = 0; channel < 4; ++channel)
                            {
                                hash = (hash ^ pixels[pixel + channel]) * 1099511628211ull;
                            }
                        }
                    }
                    hashes.insert(hash);
                }
                directions = directions && hashes.size() == 8;
            }
        }
        check(directions,
              "all revised characters, creatures and equipment drops have eight distinct views");
        return ok;
    }
} // namespace proto
