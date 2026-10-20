#include "stdafx.h"
#include "Adventurer.h"

namespace proto
{
    Adventurer::Adventurer(int r, int p, V3 origin)
        : SpriteActor("AI adventurer"), region(r), persona(p), home(origin), destination(origin)
    {
        position = origin;
        static const wchar_t* names[] = {L"방랑 사냥꾼",
                                         L"약초 길잡이",
                                         L"행상 호위",
                                         L"잿빛 약탈자",
                                         L"유적 탐사자",
                                         L"떠돌이 수호자"};
        displayName = std::wstring(names[p % 6]) + L" " + std::to_wstring(r + 1);
        int tier = std::min(3, r / 2);
        for (int slot = 0; slot < 4; ++slot)
        {
            inventory.equipped[slot] = tier * 4 + slot + 1;
        }
        const char* families[] = {"BOW", "DAGGER", "SPEAR", "AXE", "CROSSBOW", "STAFF"};
        for (const auto& item : ItemDatabase::Get().All())
        {
            if (item.slot == EquipmentSlot::Weapon && item.tier == tier &&
                item.family == families[p % 6])
            {
                inventory.equipped[0] = item.id;
                break;
            }
        }
        maxHp = hp = 90 + r * 30 + Stats(inventory).health;
        rest = 1.f + p * .4f;
    }

    const char* AdventurerActionName(AdventurerAction a)
    {
        static const char* names[] = {"rest", "wander", "hunt", "fight", "flee", "dead"};
        return names[int(a)];
    }

    const wchar_t* AdventurerConcept(int p)
    {
        static const wchar_t* concepts[] = {L"필드의 짐승을 사냥하는 방랑자",
                                            L"위험을 피하며 약초길을 살피는 탐험가",
                                            L"마을과 들판을 오가며 길을 지키는 호위",
                                            L"다른 모험가를 공격하는 약탈자",
                                            L"유적 주변을 조사하며 싸움에 대응하는 탐사자",
                                            L"짐승과 약탈자에 맞서는 수호자"};
        return concepts[p % 6];
    }

    void Adventurer::Gather(RenderInstances& output, const FrameContext&) const
    {
        int pose = moving ? 2 + int(walkTime * 9) % 4 : 0;
        if (shotVisual > 0)
        {
            pose = 6 + std::min(3, int((.24f - shotVisual) / .06f));
        }
        if (hurtVisual > 0)
        {
            pose = 10;
        }
        if (Dead())
        {
            pose = 12 + std::min(3, int(deathTime / .22f));
        }
        EmitPaperDoll(output,
                      inventory,
                      facing,
                      pose,
                      persona == 3 ? V3{1.05f, .74f, .7f} : V3{.87f, .94f, 1.02f});
        if (!Dead())
        {
            EmitRingInstance(
                output, {}, .46f, persona == 3 ? V3{.66f, .22f, .16f} : V3{.68f, .55f, .31f}, .05f);
        }
    }
} // namespace proto
