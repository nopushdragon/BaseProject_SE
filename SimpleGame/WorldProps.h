#pragma once
#include "World.h"
#include <array>

namespace proto
{
    enum class PropKind
    {
        Well,
        Market,
        Forge,
        Stable,
        Cart,
        Crates,
        Barrels,
        Bench,
        Garden,
        Camp,
        Shrine,
        Tent,
        Woodpile,
        Lamp,
        FishingRack,
        Ruin,
        Notice,
        Laundry,
        Beehive,
        Grain,
        Count
    };

    struct WorldProp
    {
        V3 position;
        PropKind kind;
        int region, rotation;
    };

    const char* PropName(PropKind kind);
    V3 PropExtent(PropKind kind);
    bool PropSolid(PropKind kind);
    void EmitProp(ChunkData& chunk, const WorldProp& prop);
} // namespace proto
