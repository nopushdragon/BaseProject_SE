#pragma once
#include "LevelOne.h"
#include "CampaignData.h"
#include "BehaviorTree.h"
#include <functional>
#include <filesystem>
#include <deque>
#include "Adventurer.h"
#include "Settlement.h"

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
        AdventurerDeath,
        Migration,
        Waystone,
        Invasion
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
        int identity = 0, household = 0, family = 0, originRegion = 0, building = -1;
        bool child = false, moving = false;
        float hp = 65, hurtTime = 0, defenseCooldown = 0, downTime = 0;
        ActorId aggressor = 0;
        WeaponAction defense;
        Inventory defenseGear;

        bool Alive() const
        {
            return hp > 0;
        }

        bool Defender() const;
        bool Healer() const;
        mutable int modelOutfit = 0, modelRegion = -1;
        std::wstring housingStory, relation;
        V3 home, workplace;
        BehaviorTree behavior{true};
        std::wstring DisplayName() const;
        std::wstring Purpose() const;
        void Tick(float dt, float time, V3 player, const FarmingMap& map, V3 danger, bool threat);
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
                      bool loadSaved = true,
                      std::filesystem::path saveFile = {});
        ~CampaignWorld();
        void Update(float dt, float dx, float dz, const std::function<bool(V3)>& loaded) override;
        void Interact(ActorId target = 0);
        void Choose(int option);
        void Respawn();
        void EnterDungeon(int region);
        void LeaveDungeon();
        bool Save() const;
        bool Load();
        static std::filesystem::path SaveSlotPath();
        bool EnableSaving();

        bool LoadedSave() const
        {
            return loadedSave;
        }

        int Region() const;
        int CompletedTowns() const;

        bool InvasionActive() const
        {
            return invasion && !finalDefeated;
        }

        bool FinalUnlocked() const
        {
            return invasion;
        }

        bool FinalDefeated() const
        {
            return finalDefeated;
        }

        bool InFinalDungeon() const
        {
            return instance == FinalInstance;
        }

        bool InvasionLighting() const
        {
            return InvasionActive() && invasionReveal <= 2.8f;
        }

        float InvasionReveal() const
        {
            return invasionReveal;
        }

        int QuestMarker(const TownNpc& npc) const;
        int TrackedQuest() const;
        void CycleTrackedQuest();
        const wchar_t* ObjectiveTitle() const;
        ActorId StoryNpc(int region, int role) const;
        void UpdateResidents(float dt);
        bool CanHit(ActorId source, const Actor& target) const override;
        bool HitResident(ActorId id, float damage, ActorId source);
        V3 ObjectivePosition() const;
        std::wstring Objective() const;

        struct QuestEntry
        {
            int id, region;
            bool side, completed, tracked;
            std::wstring title, objective;
            V3 position;
        };

        std::vector<QuestEntry> QuestJournal() const;
        void TrackQuest(int id, bool enabled);
        V3 MainQuestPosition(int region) const;
        std::wstring MainQuestObjective(int region) const;
        std::array<bool, RegionCount * 2 + 1> questTracking{};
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
        std::array<bool, RegionCount> visited{}; // Activated waystones.
        std::array<int, RegionCount> storyEvidence{};
        std::array<float, RegionCount> settlementRumors{}, settlementDanger{};
        std::vector<Household> households;
        std::vector<ResidentIdentity> residents;
        double settlementTime = 0;
        double settlementMilliseconds = 0;
        uint64_t settlementEvaluations = 0;
        bool TeleportTo(int destination);
        void DiscoverTown();
        void UpdateSettlements(float dt);
        bool RelocateHousehold(int id, int destination, int reason);
        const Household* FindHousehold(int id) const;
        int TownPopulation(int region) const;
        static bool SettlementTest();
        int instance = -1, mapRevision = 0, hope = 0;
        int checkpoint = 0;
        int finaleRequirements = RegionCount;
        bool dialogOpen = false, inventoryOpen = false;
        bool questOpen = false, helpOpen = false;
        int questPage = 0, waystonePage = 0;
        bool sideQuestTab = false;
        int selectedItem = -1;
        std::wstring inventoryNotice;
        std::array<int, 16> rewardMailbox{};
        void GrantEquipment(int item);
        void DeliverRewards();
        static bool RpgTest();
        static bool LowPolyTest();
        bool EquipItem(int index);
        bool DropItem(int index);
        bool UnequipItem(int slot);
        bool HitAdventurer(ActorId id, float damage, ActorId source) override;
        void HitPlayer(float damage, ActorId source) override;
        void UpdateAdventurers(float dt);
        void PopulateAdventurers();
        bool autonomousEnabled = true;
        bool playerWanted = false;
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
        static bool ExpansionTest();

    protected:

        void UpdateScenario(float dt) override;
        void Defeat(EnemyActor& enemy) override;
        void DefeatBy(EnemyActor& enemy, ActorId source) override;

    private:

        std::shared_ptr<const FarmingMap> overworldMap;
        ActorId overworld = 0;
        std::array<ActorId, RegionCount + 1> dungeonRoots{};
        std::function<void(int)> choiceAction;
        bool persistence = false;
        bool loadedSave = false;
        std::filesystem::path savePath;
        std::deque<WorldEvent> events;
        uint64_t nextEvent = 1;
        std::array<std::array<uint64_t, 13>, RegionCount> eventCounts{};
        float aiTimer = 0, npcTimer = 0;
        float settlementTimer = 0;
        size_t householdCursor = 0;
        void InitializeSettlements();
        void BindResidents(bool recreate = false);
        V3 ResidentHome(const Household& household, int member) const;
        bool AddSuccessor();
        void OpenWaystone(int region);
        void Populate();
        void Show(const std::wstring& name,
                  const std::wstring& text,
                  std::vector<std::wstring> options = {L"계속"},
                  std::function<void(int)> action = {});
        void Talk(TownNpc& npc);
        bool TalkMain(TownNpc& npc);
        void SpawnStoryPoints();
        bool InteractMain(V3 position);
        std::wstring MainInteraction(V3 position) const;
        int StorySiteNear(V3 position) const;
        void SpawnInvasionEnemies();
        void UpdateStories(float dt);
        void RefreshStoryPoints();
        void CompleteTown(int region, ActorId speaker);
        void RefreshThreatScale();
        void BeginInvasion();
        bool invasion = false, finalDefeated = false;
        float invasionReveal = 0;
        int trackedQuest = -1;
        ActorId invasionApparition = 0;
        std::array<float, RegionCount> encounterTime{};
        std::array<std::vector<ActorId>, RegionCount> encounterEnemies;
        void StartEncounter(int region);
        bool TargetAlive(ActorId id) const;
        V3 ResolveStand(V3 position) const;
        void Configure(EnemyActor& enemy, int species, V3 home, int region);
    };
} // namespace proto
