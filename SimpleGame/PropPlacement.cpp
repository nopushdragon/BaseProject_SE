#include "stdafx.h"
#include "FarmingMap.h"
#include "CampaignData.h"
#include <iostream>

namespace proto
{
    void FarmingMap::PlaceProps()
    {
        if (dungeon)
        {
            return;
        }
        propAnchors.assign(blocked.size(), -1);
        propClearance.assign(blocked.size(), 0);
        auto place = [&](V3 wanted, PropKind kind, int region, int rotation)
        {
            int anchor = Cell(wanted.x, wanted.z);
            if (anchor < 0 || blocked[anchor] || propAnchors[anchor] >= 0)
            {
                return false;
            }
            V3 p = Center(anchor), half = PropExtent(kind);
            if (rotation % 2)
            {
                std::swap(half.x, half.z);
            }
            std::vector<int> footprint, clearance;
            // The reserved envelope includes geometry, one navigation cell and a walking margin.
            for (float z = p.z - half.z - 3; z <= p.z + half.z + 3; z += 1)
            {
                for (float x = p.x - half.x - 3; x <= p.x + half.x + 3; x += 1)
                {
                    int cell = Cell(x, z);
                    if (cell < 0)
                    {
                        return false;
                    }
                    V3 q = Center(cell), d = q - p;
                    if (blocked[cell] || propClearance[cell] || BuildingClearance(q, region) ||
                        TownWater(q))
                    {
                        return false;
                    }
                    if (TrailDistance(q) < 2.5f ||
                        Dot(q - TownPosition(region), q - TownPosition(region)) < 6 * 6)
                    {
                        return false;
                    }
                    for (V3 landmark : {CluePosition(region),
                                        SidePosition(region),
                                        WaystonePosition(region),
                                        FinalPortalPosition(),
                                        EntrancePosition(region),
                                        TownPosition(region) + V3{0, 0, -5},
                                        TownPosition(region) + V3{0, 0, -10}})
                    {
                        if (Dot(q - landmark, q - landmark) < 4 * 4)
                        {
                            return false;
                        }
                    }
                    clearance.push_back(cell);
                    if (std::abs(d.x) < half.x + 1 && std::abs(d.z) < half.z + 1)
                    {
                        footprint.push_back(cell);
                    }
                }
            }
            propAnchors[anchor] = int(props.size());
            props.push_back({p, kind, region, rotation});
            for (int cell : clearance)
            {
                propClearance[cell] = 1;
            }
            if (PropSolid(kind))
            {
                for (int cell : footprint)
                {
                    blocked[cell] = 1;
                }
            }
            return true;
        };
        // Roles are regional, density is deliberately much higher around inhabited streets.
        static const PropKind townKinds[6][10] = {{PropKind::Well,
                                                   PropKind::Market,
                                                   PropKind::Forge,
                                                   PropKind::Stable,
                                                   PropKind::Garden,
                                                   PropKind::Woodpile,
                                                   PropKind::Beehive,
                                                   PropKind::Laundry,
                                                   PropKind::Lamp,
                                                   PropKind::Bench},
                                                  {PropKind::Market,
                                                   PropKind::Grain,
                                                   PropKind::Cart,
                                                   PropKind::Stable,
                                                   PropKind::Garden,
                                                   PropKind::Barrels,
                                                   PropKind::Crates,
                                                   PropKind::Beehive,
                                                   PropKind::Lamp,
                                                   PropKind::Notice},
                                                  {PropKind::Forge,
                                                   PropKind::Cart,
                                                   PropKind::Crates,
                                                   PropKind::Woodpile,
                                                   PropKind::Well,
                                                   PropKind::Market,
                                                   PropKind::Stable,
                                                   PropKind::Lamp,
                                                   PropKind::Bench,
                                                   PropKind::Notice},
                                                  {PropKind::FishingRack,
                                                   PropKind::Barrels,
                                                   PropKind::Market,
                                                   PropKind::Laundry,
                                                   PropKind::Garden,
                                                   PropKind::Shrine,
                                                   PropKind::Cart,
                                                   PropKind::Bench,
                                                   PropKind::Lamp,
                                                   PropKind::Well},
                                                  {PropKind::Shrine,
                                                   PropKind::Notice,
                                                   PropKind::Bench,
                                                   PropKind::Garden,
                                                   PropKind::Ruin,
                                                   PropKind::Market,
                                                   PropKind::Well,
                                                   PropKind::Laundry,
                                                   PropKind::Lamp,
                                                   PropKind::Stable},
                                                  {PropKind::Tent,
                                                   PropKind::Forge,
                                                   PropKind::Crates,
                                                   PropKind::Cart,
                                                   PropKind::Stable,
                                                   PropKind::Market,
                                                   PropKind::Grain,
                                                   PropKind::Notice,
                                                   PropKind::Lamp,
                                                   PropKind::Bench}};
        for (int r = 0; r < RegionCount; ++r)
        {
            int townCount = 0, fieldCount = 0;
            for (int attempt = 0; attempt < 8000 && townCount < 45; ++attempt)
            {
                auto h = Hash(attempt, r, seed + 817);
                V3 p = TownPosition(r) +
                       V3{float(int(h % 101) - 50), 0, float(int((h >> 10) % 111) - 55)};
                if (place(p, townKinds[RegionArt(r)][townCount % 10], r, int(h >> 25) % 4))
                {
                    ++townCount;
                }
            }
            const PropKind fieldKinds[] = {PropKind::Camp,
                                           PropKind::Tent,
                                           PropKind::Ruin,
                                           PropKind::Shrine,
                                           PropKind::Woodpile,
                                           PropKind::Cart,
                                           PropKind::Garden,
                                           PropKind::Notice};
            for (int attempt = 0; attempt < 12000 && fieldCount < 65; ++attempt)
            {
                auto h = Hash(attempt, r, seed + 1591);
                V3 p = TownPosition(r) +
                       V3{float(int(h % 285) - 142), 0, float(int((h >> 10) % 239) - 119)};
                if (Dot(p - TownPosition(r), p - TownPosition(r)) < 60 * 60)
                {
                    continue;
                }
                if (place(p, fieldKinds[fieldCount % 8], r, int(h >> 25) % 4))
                {
                    ++fieldCount;
                }
            }
            std::cout << "[WORLD_PROPS] region=" << r << " town=" << townCount
                      << " field=" << fieldCount << " collision=nav_grid reserve_margin=3m\n";
        }
    }
} // namespace proto
