#pragma once
#include "LevelOne.h"
#include "CampaignData.h"
#include "BehaviorTree.h"
#include <functional>
#include <filesystem>
#include <deque>
#include "Adventurer.h"

namespace proto
{
    enum class WorldEventKind
    {
        Session,
        Quest,
        Rumor,
        MonsterDefeated,
        BossDefeated,
        PlayerDeath,
        Birth,
        Murder,
        Damage,
        AdventurerDeath
    };

    struct WorldEvent
    {
        uint64_t id;
        float time;
        WorldEventKind kind;
        int region;
        ActorId actor, subject;
        std::wstring title, detail;
    };

    class TownNpc : public SpriteActor
    {
    public:

        TownNpc(int region, int role, int resident = 0);
        int region, role;
        int resident = 0;
        V3 home;
        BehaviorTree behavior{true};
        std::wstring DisplayName() const;
        std::wstring Purpose() const;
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
        void RecordEvent(WorldEventKind kind,
                         int region,
                         const std::wstring& title,
                         const std::wstring& detail,
                         ActorId actor = 0,
                         ActorId subject = 0);

        const std::deque<WorldEvent>& Events() const
        {
            return events;
        }

        uint64_t EventCount() const
        {
            return nextEvent - 1;
        }

        uint64_t EventCount(int region, WorldEventKind kind) const;
        std::wstring SettlementType(int region) const;
        std::wstring SettlementEthos(int region) const;
        std::wstring SettlementSituation(int region) const;
        std::array<int, RegionCount> mainStage{}, sideStage{}, sideChoice{}, mainChoice{};
        std::array<bool, RegionCount> bossDefeated{};
        int instance = -1, mapRevision = 0, hope = 0;
        int checkpoint = 0;
        bool dialogOpen = false, inventoryOpen = false;
        int selectedItem = -1;
        std::wstring inventoryNotice;
        std::array<int, 16> rewardMailbox{};
        void GrantEquipment(int item);
        void DeliverRewards();
        static bool RpgTest();
        bool EquipItem(int index);
        bool DropItem(int index);
        bool UnequipItem(int slot);
        bool HitAdventurer(ActorId id, float damage, ActorId source) override;
        void HitPlayer(float damage, ActorId source) override;
        void UpdateAdventurers(float dt);
        void PopulateAdventurers();
        bool autonomousEnabled = true;
        uint64_t aiTicks = 0, aiCandidates = 0;
        double aiMilliseconds = 0;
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
        void DefeatBy(EnemyActor& enemy, ActorId source) override;

    private:

        std::shared_ptr<const FarmingMap> overworldMap;
        ActorId overworld = 0;
        std::array<ActorId, RegionCount> dungeonRoots{};
        std::function<void(int)> choiceAction;
        bool persistence = false;
        std::filesystem::path savePath;
        std::deque<WorldEvent> events;
        uint64_t nextEvent = 1;
        std::array<std::array<uint64_t, 10>, RegionCount> eventCounts{};
        float aiTimer = 0, npcTimer = 0;
        void Populate();
        void Show(const std::wstring& name,
                  const std::wstring& text,
                  std::vector<std::wstring> options = {L"계속"},
                  std::function<void(int)> action = {});
        void Talk(TownNpc& npc);
        void Configure(EnemyActor& enemy, int species, V3 home);
    };
} // namespace proto
