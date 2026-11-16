#pragma once
#include "GameActors.h"

namespace proto
{
    enum class AdventurerAction
    {
        Rest,
        Wander,
        Hunt,
        Fight,
        Flee,
        Dead
    };

    class Adventurer : public SpriteActor
    {
    public:

        Adventurer(int region, int persona, V3 home);
        int region = 0, persona = 0;
        std::wstring displayName;
        Inventory inventory;
        WeaponAction weaponAction;
        V3 home, destination;
        ActorId target = 0, aggressor = 0;
        bool wanted = false;
        float hp = 100, maxHp = 100, cooldown = 0, rest = 1, walkTime = 0;
        float shotVisual = 0, hurtVisual = 0, deathTime = 0, stamina = 100;
        uint32_t decisions = 0;
        bool moving = false;
        AdventurerAction action = AdventurerAction::Rest;
        void Gather(RenderInstances& output, const FrameContext& frame) const override;

        bool Dead() const
        {
            return hp <= 0;
        }
    };

    const char* AdventurerActionName(AdventurerAction action);
    const wchar_t* AdventurerConcept(int persona);
} // namespace proto
