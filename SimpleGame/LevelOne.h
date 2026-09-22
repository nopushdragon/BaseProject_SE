#pragma once
#include "GameplayWorld.h"

namespace proto
{
    // Scenario configuration and progression only; actors and systems are reusable.
    class LevelOne : public GameplayWorld
    {
    public:

        explicit LevelOne(uint32_t seed, std::shared_ptr<SceneGraph> scene = {});
        void Reset(uint32_t seed);
        static bool SelfTest();
        V3 VerificationInput() const;

    private:

        void UpdateScenario(float dt) override;
        float spawnTimer = 5;
        bool bossSummoned = false;
    };
} // namespace proto
