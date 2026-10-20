#include "stdafx.h"
#include "CampaignWorld.h"
#include "LowPoly.h"
#include <iostream>
#include <fstream>

namespace proto
{
    bool CampaignWorld::LowPolyTest()
    {
        bool ok = true;
        auto check = [&](bool pass, const char* name)
        {
            std::cout << "LOWPOLY test: " << name << ' ' << (pass ? "PASS" : "FAIL") << '\n';
            ok &= pass;
        };
        const auto& library = LowPolyLibrary::Get();
        check(library.Models().size() >= 286 && library.Clips().size() >= 150,
              "authored mesh and animation catalog");
        bool valid = true, animated = false;
        for (const auto& entry : library.Clips())
        {
            const auto& clip = entry.second;
            int a, b;
            float t;
            clip.Sample(clip.duration * 1000 + .01f, a, b, t);
            valid &= a >= 0 && b >= 0 && a < int(clip.frames) && b < int(clip.frames) && t >= 0 &&
                     t <= 1;
            if (!clip.loop)
            {
                valid &= a == int(clip.frames) - 1 && b == a && t == 0;
            }
            if (clip.bones)
            {
                auto begin = library.bones.begin() + clip.offset * 4;
                auto next = begin + clip.bones * 16;
                animated |= !std::equal(begin, next, next);
            }
        }
        check(valid && animated, "loop wrapping, final death pose and animated skin matrices");
        for (int species = 0; species < 30; species++)
        {
            for (const char* state : {"idle", "move", "attack", "death"})
            {
                char name[64];
                std::snprintf(name, sizeof(name), "MON_%02d_%s", species, state);
                const auto* clip = library.Clip(name);
                valid &= clip && clip->target == uint32_t(20000 + species);
            }
        }
        check(valid, "all thirty species have compatible state clips");
        CampaignWorld world(911);
        world.autonomousEnabled = false;
        world.scene->DestroyAll<EnemyActor>(world.Root());
        world.scene->DestroyAll<Adventurer>(world.Root());
        world.scene->FlushDestroyed();
        auto flat = std::make_shared<FarmingMap>(911);
        std::fill(flat->blocked.begin(), flat->blocked.end(), 0);
        world.map = flat;
        auto& player = world.Player();
        player.SetWorldPosition({});
        bool weapons = true;
        for (const auto& item : ItemDatabase::Get().All())
        {
            if (item.slot != EquipmentSlot::Weapon)
            {
                continue;
            }
            player.inventory.equipped[0] = item.id;
            world.BeginWeaponAttack(player.weaponAction, player.inventory, {0, 0, 1}, 10);
            weapons &= player.weaponAction.active && player.weaponAction.eventTime > 0 &&
                       player.weaponAction.eventTime < player.weaponAction.duration;
        }
        check(weapons, "all weapon tiers resolve an authored hit or release marker");
        const auto& items = ItemDatabase::Get().All();
        auto sword = std::find_if(items.begin(),
                                  items.end(),
                                  [](const ItemSpec& i)
                                  {
                                      return i.family == "SWORD";
                                  });
        player.inventory.equipped[0] = sword->id;
        auto& front = world.scene->Spawn<EnemyActor>(world.Root(), 90, V3{0, 0, 1});
        auto& behind = world.scene->Spawn<EnemyActor>(world.Root(), 91, V3{0, 0, -1});
        auto& far = world.scene->Spawn<EnemyActor>(world.Root(), 92, V3{0, 0, 4});
        front.hp = behind.hp = far.hp = 100;
        world.BeginWeaponAttack(player.weaponAction, player.inventory, {0, 0, 1}, 10);
        world.AdvanceWeaponAttack(
            player, player.weaponAction, player.weaponAction.eventTime - .001f);
        check(front.hp == 100, "melee windup deals no early damage");
        world.AdvanceWeaponAttack(player, player.weaponAction, .02f);
        world.AdvanceWeaponAttack(player, player.weaponAction, .02f);
        check(front.hp == 90 && behind.hp == 100 && far.hp == 100 && world.Projectiles().empty(),
              "melee cone respects direction and reach; event damages once without projectile");
        world.BeginWeaponAttack(player.weaponAction, player.inventory, {0, 0, 1}, 10);
        player.dashRequested = true;
        player.stamina = 100;
        world.MovePlayer(.01f,
                         1,
                         0,
                         [](V3)
                         {
                             return true;
                         });
        world.AdvanceWeaponAttack(player, player.weaponAction, 1);
        check(!player.weaponAction.active && front.hp == 90, "dodge cancels a pending attack");
        auto bad = std::filesystem::temp_directory_path() / "last-lantern-invalid-model-test.bin";
        {
            std::ofstream stream(bad, std::ios::binary);
            const char bytes[32]{};
            stream.write(bytes, sizeof(bytes));
        }
        bool rejected = false;
        try
        {
            LowPolyLibrary invalid(bad);
        }
        catch (const std::exception&)
        {
            rejected = true;
        }
        std::filesystem::remove(bad);
        check(rejected, "invalid asset header fails explicitly");
        return ok;
    }
} // namespace proto
