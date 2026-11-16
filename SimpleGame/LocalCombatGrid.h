#pragma once
#include "Actor.h"
#include <array>
#include <cmath>

namespace proto
{
    // Stores only active actors. Exact cell checks make hash collisions harmless.
    class LocalCombatGrid
    {
    public:

        void Clear()
        {
            entries.clear();
            heads.fill(-1);
        }

        void Insert(Actor& actor)
        {
            V3 p = actor.WorldPosition();
            int x = Cell(p.x), z = Cell(p.z);
            auto bucket = Bucket(x, z);
            entries.push_back({&actor, p, x, z, heads[bucket]});
            heads[bucket] = int(entries.size()) - 1;
        }

        template <class Visit> void Near(V3 p, float radius, Visit visit) const
        {
            for (int z = Cell(p.z - radius); z <= Cell(p.z + radius); ++z)
            {
                for (int x = Cell(p.x - radius); x <= Cell(p.x + radius); ++x)
                {
                    for (int i = heads[Bucket(x, z)]; i >= 0; i = entries[i].next)
                    {
                        const auto& e = entries[i];
                        if (e.x == x && e.z == z)
                        {
                            visit(*e.actor, e.position);
                        }
                    }
                }
            }
        }

    private:

        struct Entry
        {
            Actor* actor;
            V3 position;
            int x, z, next;
        };

        static int Cell(float coordinate)
        {
            return int(std::floor(coordinate / 16));
        }

        static size_t Bucket(int x, int z)
        {
            return (uint32_t(x) * 73856093u ^ uint32_t(z) * 19349663u) & 1023u;
        }

        std::array<int, 1024> heads{};
        std::vector<Entry> entries;
    };
} // namespace proto
