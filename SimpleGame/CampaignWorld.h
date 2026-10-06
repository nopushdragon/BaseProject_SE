#pragma once
#include "LevelOne.h"
#include "CampaignData.h"
#include "BehaviorTree.h"
#include <functional>
#include <filesystem>

namespace proto
{
    class TownNpc : public SpriteActor
    {
    public:

        TownNpc(int region, int role, int resident = 0);
        int region, role;
        int resident = 0;
        V3 home;
        BehaviorTree behavior{true};
        std::wstring DisplayName() const;
        void Tick(float dt, float time, V3 player, const FarmingMap& map, bool threat);
    };

    class CampaignPoint : public SpriteActor
    {
    public:

        CampaignPoint(int region, int kind, V3 p);
        int region, kind;
    };

    class CampaignWorld : public LevelOne
    {
    public:

        CampaignWorld(uint32_t seed,
                      std::shared_ptr<SceneGraph> scene = {},
                      bool persistence = false,
                      bool loadSaved = true);
        ~CampaignWorld();
        void Update(float dt, float dx, float dz, const std::function<bool(V3)>& loaded) override;
        void Interact(ActorId target = 0);
        void Choose(int option);
        void Respawn();
        void EnterDungeon(int region);
        void LeaveDungeon();
        bool Save() const;
        bool Load();
        int Region() const;
        int UnlockedRegion() const;
        V3 ObjectivePosition() const;
        std::wstring Objective() const;
        std::wstring Location() const;
        std::wstring Interaction() const;
        std::array<int, RegionCount> mainStage{}, sideStage{}, sideChoice{}, mainChoice{};
        std::array<bool, RegionCount> bossDefeated{};
        int instance = -1, mapRevision = 0, hope = 0;
        int checkpoint = 0;
        bool dialogOpen = false;
        std::wstring speaker, dialogue;
        std::vector<std::wstring> choices;

        struct DamageText
        {
            V3 position;
            float amount, time;
        };

        std::vector<DamageText> damageTexts;
        static bool SelfTest();

    protected:

        void UpdateScenario(float dt) override;
        void Defeat(EnemyActor& enemy) override;

    private:

        std::shared_ptr<const FarmingMap> overworldMap;
        ActorId overworld = 0;
        std::array<ActorId, RegionCount> dungeonRoots{};
        std::function<void(int)> choiceAction;
        bool persistence = false;
        std::filesystem::path savePath;
        void Populate();
        void Show(const std::wstring& name,
                  const std::wstring& text,
                  std::vector<std::wstring> options = {L"계속"},
                  std::function<void(int)> action = {});
        void Talk(TownNpc& npc);
        void Configure(EnemyActor& enemy, int species, V3 home);
    };
} // namespace proto
