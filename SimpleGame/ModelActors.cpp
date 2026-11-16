#include "stdafx.h"
#include "Renderer.h"
#include "LowPolyRender.h"

using namespace proto;

bool Renderer::GatherModel(const GeometryActor& actor)
{
    const auto& library = LowPolyLibrary::Get();
    std::string clipName = "HUM_idle";
    float time = clock, scale = 1;
    int facing = 0, body = 1, hair = 1000, upper = 0, lower = 0, head = 0, weapon = 0, shield = 0;
    const Inventory* inventory = nullptr;
    const WeaponAction* attack = nullptr;
    V3 tint{1, 1, 1};
    if (const auto* object = dynamic_cast<const ModelActor*>(&actor))
    {
        const auto* clip = library.EnvironmentClip(object->model);
        auto transform = object->WorldMatrix();
        const auto* model = library.Model(object->model);
        float opacity =
            model && OccludesPlayer(transform, model->minimum, model->maximum) ? .38f : 1.f;
        modelBatch->Add(
            object->model, transform, tint, clip, clock + object->Id() * .73f, -2, opacity);
        return true;
    }
    else if (const auto* point = dynamic_cast<const CampaignPoint*>(&actor);
             point && point->kind == 10)
    {
        auto* campaign = Campaign();
        if (campaign && campaign->InvasionLighting() && campaign->InvasionReveal() > 0)
        {
            const auto* clip = library.Clip("MON_29_idle");
            M4 pose = point->WorldMatrix();
            pose.v[0] = pose.v[5] = pose.v[10] = 1.45f;
            modelBatch->Add(20029, pose, {1.6f, .55f, 1.9f}, clip, clock, -1, .64f);
        }
        return true;
    }
    else if (const auto* p = dynamic_cast<const PlayerActor*>(&actor))
    {
        inventory = &p->inventory;
        facing = p->facing;
        attack = &p->weaponAction;
        clipName = p->moving ? (p->sprinting ? "HUM_run" : "HUM_walk") : "HUM_idle";
        if (p->invulnerable > .7f)
        {
            clipName = "HUM_hit";
            time = .9f - p->invulnerable;
        }
        if (p->dashTime > 0)
        {
            clipName = "HUM_roll";
            time = (1 - p->dashTime / .18f) * 32.f / 30;
            attack = nullptr;
        }
        if (p->dead)
        {
            clipName = "HUM_death";
            time = p->deathTime;
            attack = nullptr;
        }
    }
    else if (const auto* npc = dynamic_cast<const TownNpc*>(&actor))
    {
        if (npc->modelRegion != npc->region || !npc->modelOutfit)
        {
            const auto* selected = library.CivilOutfit(
                npc->region, npc->DisplayName(), npc->identity % 5, npc->identity);
            npc->modelOutfit = selected ? selected->id : 0;
            npc->modelRegion = npc->region;
        }
        const auto* outfit = library.Outfit(npc->modelOutfit);
        if (!outfit)
        {
            return false;
        }
        body = outfit->body;
        hair = outfit->hair;
        upper = outfit->upper;
        lower = outfit->lower;
        head = outfit->head;
        weapon = outfit->weapon;
        shield = outfit->shield;
        facing = npc->facing;
        scale = npc->child ? .72f : 1.f;
        clipName = npc->moving ? "HUM_walk" : "HUM_idle";
        time = clock + npc->identity * .37f;
        if (npc->defenseGear.equipped[0])
        {
            weapon = EquippedWeapon(npc->defenseGear).model;
        }
        attack = &npc->defense;
        if (!npc->Alive())
        {
            clipName = "HUM_death";
            time = 14 - npc->downTime;
            attack = nullptr;
        }
        else if (npc->hurtTime > 0)
        {
            clipName = "HUM_hit";
            time = .22f - npc->hurtTime;
        }
    }
    else if (const auto* a = dynamic_cast<const Adventurer*>(&actor))
    {
        inventory = &a->inventory;
        facing = a->facing;
        hair = 1000 + a->persona;
        body = a->persona % 2 + 1;
        attack = &a->weaponAction;
        clipName =
            a->moving ? (a->action == AdventurerAction::Flee ? "HUM_run" : "HUM_walk") : "HUM_idle";
        if (a->hurtVisual > 0)
        {
            clipName = "HUM_hit";
            time = .2f - a->hurtVisual;
        }
        if (a->Dead())
        {
            clipName = "HUM_death";
            time = a->deathTime;
            attack = nullptr;
        }
        tint = a->persona == 3 ? V3{1, .8f, .8f} : V3{.9f, .96f, 1};
    }
    else if (const auto* e = dynamic_cast<const EnemyActor*>(&actor))
    {
        if (e->species < 0)
        {
            return false;
        }
        char name[64];
        const char* action = e->hp <= 0 ? "death" : e->moving ? "move" : "idle";
        time = e->hp <= 0 ? e->deathTime : clock + e->spawnIndex * .31f;
        char attackName[64];
        std::snprintf(attackName, sizeof(attackName), "MON_%02d_attack", e->species);
        const auto* clip = library.Clip(attackName);
        if (e->hp > 0 && clip && e->attackAnimationTime >= 0 &&
            e->attackAnimationTime < clip->duration)
        {
            action = "attack";
            time = e->attackAnimationTime;
        }
        std::snprintf(name, sizeof(name), "MON_%02d_%s", e->species, action);
        M4 transform = actor.WorldMatrix();
        Actor pose;
        pose.rotationY = e->facing * Pi / 4;
        modelBatch->Add(20000 + e->species,
                        Multiply(transform, pose.WorldMatrix()),
                        e->flash > 0 ? V3{1.4f, .65f, .65f} : tint,
                        library.Clip(name),
                        time);
        return true;
    }
    else if (const auto* loot = dynamic_cast<const LootActor*>(&actor))
    {
        if (loot->kind != LootKind::Equipment)
        {
            return false;
        }
        const auto* item = ItemDatabase::Get().Find(loot->value);
        const auto* model = item ? library.Model(item->model) : nullptr;
        if (!model)
        {
            return false;
        }
        V3 size = model->maximum - model->minimum;
        float s = .7f / std::max({size.x, size.y, size.z, .1f});
        Actor pose;
        pose.scale = {s, s, s};
        pose.rotationY = clock * .6f;
        M4 transform = Multiply(actor.WorldMatrix(), pose.WorldMatrix());
        Actor center;
        center.position = (model->minimum + model->maximum) * -.5f;
        transform = Multiply(transform, center.WorldMatrix());
        transform.v[13] += .5f;
        modelBatch->Add(model->id, transform, tint, nullptr, 0);
        return true;
    }
    else
    {
        return false;
    }
    if (inventory)
    {
        int* slots[] = {&weapon, &upper, &lower, &head};
        for (int i = 0; i < 4; i++)
        {
            if (const auto* item = ItemDatabase::Get().Find(inventory->equipped[i]))
            {
                *slots[i] = item->model;
            }
        }
    }
    if (attack && attack->active)
    {
        facing = Direction(attack->direction.x, attack->direction.z);
        clipName = attack->profile->clip;
        const auto* clip = library.Clip(clipName);
        time = attack->time / attack->duration * clip->duration;
    }
    Actor pose;
    pose.rotationY = facing * Pi / 4;
    pose.scale = {scale, scale, scale};
    M4 transform = Multiply(actor.WorldMatrix(), pose.WorldMatrix());
    const auto* clip = library.Clip(clipName);
    modelBatch->Add(body, transform, tint, clip, time, modelBatch->BodyMask(body, upper, lower));
    for (int id : {upper, lower, head, weapon, shield})
    {
        if (id)
        {
            modelBatch->Add(id, transform, tint, clip, time);
        }
    }
    const auto* hat = library.Model(head);
    if (hair && (!hat || hat->showHair))
    {
        modelBatch->Add(hair, transform, tint, clip, time);
    }
    return true;
}
