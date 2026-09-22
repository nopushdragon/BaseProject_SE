#include "stdafx.h"
#include "LevelOne.h"

namespace proto
{
    LevelOne::LevelOne(uint32_t seed, std::shared_ptr<SceneGraph> scene)
        : GameplayWorld(seed, std::move(scene))
    {
        for (int i = 0; i < 10; i++)
        {
            Spawn();
        }
    }

    void LevelOne::UpdateScenario(float dt)
    {
        if (kills >= BossRequirement && !bossSummoned)
        {
            Spawn(true);
            bossSummoned = true;
        }
        spawnTimer -= dt;
        if (spawnTimer <= 0 && kills < BossRequirement)
        {
            Spawn();
            Spawn();
            spawnTimer = 5;
        }
    }
} // namespace proto

void proto::LevelOne::Reset(uint32_t seed)
{
    ResetWorld(seed);
    spawnTimer = 5;
    bossSummoned = false;
    for (int i = 0; i < 10; i++)
    {
        Spawn();
    }
}
