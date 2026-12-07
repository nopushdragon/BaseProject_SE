#include "stdafx.h"
#include "CampaignWorld.h"
#include "SpriteAtlas.h"
#include <Windows.h>
#include <fstream>
#include <iostream>
#include <sstream>

namespace proto
{
    namespace
    {
        float Distance(V3 a, V3 b)
        {
            return std::sqrt(Dot(a - b, a - b));
        }
    } // namespace

    TownNpc::TownNpc(int r, int type, int number)
        : SpriteActor("Town resident"), region(r), role(type), resident(number)
    {
        home = TownPosition(r) + (role == 0   ? V3{-3, 0, 3}
                                  : role == 1 ? V3{3, 0, 4}
                                              : V3{0, 0, -3});
        originRegion = r;
        workplace = home;
        position = home;
        frame = role == 2 ? SpriteResidentFirst + (child ? 4 : resident % 22) * 6
                          : 32 + (RegionArt(originRegion) * 3 + role) * 6;
        tint = {1, 1, 1};
    }

    void TownNpc::Tick(
        float dt, float time, V3 player, const FarmingMap& map, V3 danger, bool threat)
    {
        V3 old = WorldPosition();
        BtContext c;
        c.threat = threat;
        c.timid = !Defender();
        c.playerNear = Distance(old, player) < 4;
        c.walking = role == 2 ? std::fmod(time + region * 3 + resident * 1.7f, 18.f) < 7.f
                              : std::fmod(time + region * 3 + role * 5, 12.f) > 8;
        auto action = behavior.Tick(c);
        V3 target = workplace;
        if (action == BtAction::Talk)
        {
            facing = Direction(player.x - old.x, player.z - old.z);
        }
        else
        {
            if (action == BtAction::Flee)
            {
                target = old + Unit(old - danger) * 4;
            }
            if (action == BtAction::Patrol)
            {
                target = workplace + V3{std::sin(time * .3f + region + resident) * 2,
                                        0,
                                        std::cos(time * .25f + resident) * 1.2f};
            }
            V3 delta = target - old;
            if (Dot(delta, delta) > .04f)
            {
                V3 next = old + Unit(delta) * (dt * (action == BtAction::Flee ? 3.3f : 1.2f));
                if (map.CanStand(next))
                {
                    SetWorldPosition(next);
                }
                facing = Direction(delta.x, delta.z);
            }
        }
        moving = Distance(old, WorldPosition()) > .001f;
        frame = (role == 2 ? SpriteResidentFirst + (child ? 4 : resident % 22) * 6
                           : 32 + (RegionArt(originRegion) * 3 + role) * 6) +
                (moving ? 2 + int(time * 7) % 4 : int(time * 1.3f) % 2);
    }

    CampaignPoint::CampaignPoint(int r, int type, V3 p)
        : SpriteActor("Story interaction"), region(r), kind(type)
    {
        position = p;
        visible = type == 2;
        frame = SpriteObjectFirst + RegionArt(region) + (type >= 2 ? 12 : type == 1 ? 6 : 0);
        spriteScale = type == 8 ? 2.7f : type == 9 ? 1.1f : type == 2 ? 1.2f : .75f;
        if (type == 8 || type == 9)
        {
            frame = 31;
            tint = type == 8 ? V3{.95f, .28f, 2.6f} : V3{2.6f, .66f, .13f};
            material = type == 8 ? 14.f : 15.f;
            return;
        }
        material = type >= 2 ? 9.f : 8.f;
        tint = type == 1 ? V3{.4f, .85f, 1} : V3{1, .8f, .42f};
    }

    CampaignWorld::CampaignWorld(uint32_t seed,
                                 std::shared_ptr<SceneGraph> graph,
                                 bool persist,
                                 bool loadSaved,
                                 std::filesystem::path saveFile)
        : LevelOne(seed, std::move(graph)), persistence(persist)
    {
        scene->DestroyAll<EnemyActor>(root);
        scene->FlushDestroyed();
        Player().autoFire = false;
        Player().paperDoll = true;
        Player().hp = Player().MaxHp();
        for (int id = 1; id <= 4; ++id)
        {
            Player().inventory.Add(id);
        }
        overworldMap = std::make_shared<FarmingMap>(seed, true);
        map = overworldMap;
        Player().SetWorldPosition(map->start);
        overworld = scene->Spawn<Actor>(root, "Connected story world").Id();
        InitializeSettlements();
        for (int r = 0; r < RegionCount; ++r)
        {
            scene->Spawn<CampaignPoint>(overworld, r, 4, WaystonePosition(r));
            scene->Spawn<CampaignPoint>(overworld, r, 1, SidePosition(r));
            scene->Spawn<CampaignPoint>(overworld, r, 2, EntrancePosition(r));
        }
        SpawnStoryPoints();
        savePath = saveFile.empty() ? SaveSlotPath() : saveFile;
        if (loadSaved && (persistence || !saveFile.empty()))
        {
            loadedSave = Load();
        }
        Populate();
        PopulateAdventurers();
        if (InvasionActive())
        {
            SpawnInvasionEnemies();
        }
        RefreshStoryPoints();
        flow = map->Distances(Player().WorldPosition());
        flowMap.reset();
        flowVisited.clear();
        RecordEvent(WorldEventKind::Session,
                    Region(),
                    L"월드 관측 시작",
                    L"현재 실행 세션의 실제 사건을 기록합니다.");
    }

    CampaignWorld::~CampaignWorld()
    {
        if (persistence)
        {
            Save();
        }
    }

    int CampaignWorld::Region() const
    {
        return InFinalDungeon() ? FinalRegion
               : instance >= 0  ? instance
                                : RegionAt(Player().WorldPosition());
    }

    std::wstring CampaignWorld::Location() const
    {
        int r = Region();
        if (instance >= 0)
        {
            return InFinalDungeon() ? L"흑무의 왕좌" : Regions()[r].dungeon;
        }
        return Distance(Player().WorldPosition(), TownPosition(r)) < TownSafeRadius
                   ? Regions()[r].name
                   : Regions()[r].field;
    }

    void CampaignWorld::Show(const std::wstring& name,
                             const std::wstring& text,
                             std::vector<std::wstring> options,
                             std::function<void(int)> action)
    {
        speaker = name;
        dialogue = text;
        choices = std::move(options);
        choiceAction = std::move(action);
        Player().attacking = false;
        dialogOpen = true;
    }

    void CampaignWorld::Choose(int option)
    {
        if (!dialogOpen || option < 0 || option >= int(choices.size()))
        {
            return;
        }
        auto action = std::move(choiceAction);
        dialogOpen = false;
        if (action)
        {
            action(option);
        }
        if (persistence)
        {
            Save();
        }
    }

    void CampaignWorld::Talk(TownNpc& npc)
    {
        int r = npc.region;
        const auto& d = Regions()[r];
        if (!npc.Alive() || TalkMain(npc))
        {
            return;
        }
        if (npc.role == 1)
        {
            if (sideStage[r] == 0)
            {
                sideStage[r] = 1;
                questTracking[RegionCount + r] = true;
                RecordEvent(WorldEventKind::Quest, r, L"서브 의뢰 수락", d.sideName, npc.Id());
                Show(d.sideNpc, d.sideRequest);
            }
            else if (sideStage[r] == 1)
            {
                Show(d.sideNpc, d.sideRequest);
            }
            else if (sideStage[r] == 2)
            {
                Show(d.sideNpc,
                     L"찾아 줘서 고마워요. 이제 어떤 마음으로 이 일을 마무리하면 좋을까요?",
                     {d.choiceA, d.choiceB},
                     [this, r](int option)
                     {
                         sideStage[r] = 3;
                         GrantEquipment(ItemDatabase::Get().Reward(r, true));
                         sideChoice[r] = option + 1;
                         RecordEvent(WorldEventKind::Quest,
                                     r,
                                     L"서브 의뢰 완료",
                                     option == 0 ? Regions()[r].responseA : Regions()[r].responseB);
                         ++hope;
                         GainXp(35 + r * 10);
                         Player().weapon = std::min(20, Player().weapon + 1);
                         Show(Regions()[r].sideNpc,
                              option == 0 ? Regions()[r].responseA : Regions()[r].responseB);
                     });
            }
            else
            {
                Show(d.sideNpc, sideChoice[r] == 1 ? d.responseA : d.responseB);
            }
        }
        else
        {
            if (!npc.child && (npc.resident % 22 == 9 || npc.resident % 22 == 10))
            {
                Player().hp = MaxHp();
            }
            Show(npc.DisplayName(),
                 npc.Purpose() + L"\n" + npc.housingStory +
                     (mainStage[r] == 5
                          ? L" 오늘은 돌아오는 사람이 더 많아졌어요."
                          : std::wstring(L" 이곳은 지금 ‘") + d.mood + L"’이라는 말을 자주 듣죠."));
        }
    }

    void CampaignWorld::Interact(ActorId target)
    {
        if (invasionReveal > 0)
        {
            return;
        }
        if (dialogOpen)
        {
            Choose(0);
            return;
        }
        if (Player().dead)
        {
            Respawn();
            return;
        }
        DiscoverTown();
        V3 p = Player().WorldPosition();
        if (instance >= 0)
        {
            if (Distance(p, map->start) < 4)
            {
                LeaveDungeon();
            }
            return;
        }
        int stoneRegion = Region();
        if ((!target || (dynamic_cast<CampaignPoint*>(scene->Find(target)) &&
                         dynamic_cast<CampaignPoint*>(scene->Find(target))->kind == 4)) &&
            Distance(p, WaystonePosition(stoneRegion)) < 4.2f)
        {
            OpenWaystone(stoneRegion);
            return;
        }
        if (target)
        {
            auto* selected = dynamic_cast<TownNpc*>(scene->Find(target));
            if (selected && selected->Alive() && scene->Active(target) &&
                Distance(p, selected->WorldPosition()) < 4.2f)
            {
                Talk(*selected);
            }
            return;
        }
        if (InteractMain(p))
        {
            return;
        }
        TownNpc* closest = nullptr;
        float distance = 4.2f;
        for (auto& npc : scene->Query<TownNpc>(overworld))
        {
            float d = Distance(p, npc.WorldPosition());
            if (npc.Alive() && d < distance)
            {
                distance = d;
                closest = &npc;
            }
        }
        if (closest)
        {
            Talk(*closest);
            return;
        }
        int r = Region();
        const auto& d = Regions()[r];
        if (Distance(p, SidePosition(r)) < 3.5f && sideStage[r] == 1)
        {
            sideStage[r] = 2;
            RecordEvent(WorldEventKind::Quest, r, L"서브 의뢰 물품 발견", d.sideItem);
            Show(d.sideItem, L"소중히 챙겼다. 부탁한 사람에게 돌아가자.");
        }
        else if (Distance(p, EntrancePosition(r)) < 4)
        {
            EnterDungeon(r);
        }
    }

    std::wstring CampaignWorld::Interaction() const
    {
        if (Player().dead)
        {
            return L"등불을 잇는다";
        }
        auto p = Player().WorldPosition();
        if (instance >= 0)
        {
            return Distance(p, map->start) < 4 ? L"필드로 돌아간다" : L"";
        }
        if (Distance(p, WaystonePosition(Region())) < 4.2f)
        {
            return L"전송석";
        }
        if (auto action = MainInteraction(p); !action.empty())
        {
            return action;
        }
        const TownNpc* closest = nullptr;
        float distance = 4.2f;
        for (const auto& npc : scene->Query<TownNpc>(overworld))
        {
            float current = Distance(p, npc.WorldPosition());
            if (npc.Alive() && current < distance)
            {
                closest = &npc;
                distance = current;
            }
        }
        if (closest)
        {
            return closest->DisplayName();
        }
        int r = Region();
        if (sideStage[r] == 1 && Distance(p, SidePosition(r)) < 3.5f)
        {
            return Regions()[r].sideItem;
        }
        if (Distance(p, EntrancePosition(r)) < 4)
        {
            return InFinalDungeon() ? L"흑무의 왕좌" : Regions()[r].dungeon;
        }
        return L"";
    }

    void CampaignWorld::Configure(EnemyActor& e, int species, V3 home, int r)
    {
        e.species = species;
        e.home = home;
        e.region = r;
        float scale = (1 + CompletedTowns() * .10f) * (InvasionActive() ? 1.65f : 1.f);
        e.hp = e.maxHp =
            e.boss ? 140.f + CompletedTowns() * 22.f : (24.f + (species % 4) * 5.f) * scale;
        e.aggressive = !e.boss && (species % 4 == 0 || InvasionActive());
        e.moveSpeed = e.boss ? 1.25f + r * .08f : 1.45f + (species % 4) * .22f;
        e.attackRange = e.boss ? 8.f : species % 4 == 3 ? 5.5f : 1.3f;
        e.attackDamage = e.boss ? 13.f + CompletedTowns() * 1.5f : 10.f * scale;
        e.attackRadius = e.boss ? 2.3f + (r % 3) * .4f : species % 4 == 3 ? 1.1f : 1.5f;
    }

    void CampaignWorld::Populate()
    {
        // Twelve encounters along the main route, with forty-eight in the surrounding wilderness.
        for (int r = 0; r < RegionCount; ++r)
        {
            std::vector<V3> occupied;
            for (int i = 0; i < MonstersPerRegion; ++i)
            {
                V3 desired;
                if (i < 12)
                {
                    const float angle = (i % 6) * Pi / 3;
                    const float radius = 48.f + 16 * (i / 6);
                    desired =
                        TownPosition(r) + V3{std::cos(angle) * radius, 0, std::sin(angle) * radius};
                }
                else
                {
                    int n = i - 12;
                    float a = n % 16 * Pi / 8 + .12f;
                    float radius = 62.f + (n / 16) * 26.f;
                    desired = TownPosition(r) + V3{std::cos(a) * radius, 0, std::sin(a) * radius};
                }
                for (int attempt = 0; attempt < 225; ++attempt)
                {
                    V3 p =
                        desired + V3{float(attempt % 15 - 7) * 2, 0, float(attempt / 15 - 7) * 2};
                    if (attempt == 0)
                    {
                        p = desired;
                    }
                    if (!map->CanStand(p, .5f) ||
                        Distance(p, TownPosition(r)) < TownSafeRadius + 2 || RegionAt(p) != r ||
                        std::any_of(occupied.begin(),
                                    occupied.end(),
                                    [&](V3 other)
                                    {
                                        return Distance(other, p) < 4;
                                    }))
                    {
                        continue;
                    }
                    auto& e = scene->Spawn<EnemyActor>(overworld, nextId++, p);
                    Configure(e, RegionArt(r) * 4 + i % 4, p, r);
                    occupied.push_back(p);
                    break;
                }
            }
        }
    }

    void CampaignWorld::EnterDungeon(int r)
    {
        if (instance >= 0 || r < 0 || r > FinalInstance ||
            (r == FinalInstance && !InvasionActive()))
        {
            return;
        }
        instance = r;
        scene->Find(overworld)->active = false;
        map = std::make_shared<FarmingMap>(
            overworldMap->seed, true, r == FinalInstance ? FinalRegion : r);
        if (!dungeonRoots[r])
        {
            dungeonRoots[r] = scene->Spawn<Actor>(root, "Boss instance").Id();
            if (r == FinalInstance ? !finalDefeated : !bossDefeated[r])
            {
                auto& boss = scene->Spawn<EnemyActor>(dungeonRoots[r],
                                                      nextId++,
                                                      map->bossRoom,
                                                      100.f,
                                                      100.f,
                                                      1.5f,
                                                      0.f,
                                                      0.f,
                                                      V3{},
                                                      0,
                                                      true);
                // The reconstruction area's abandoned sentinel shares the armored guard art.
                int region = r == FinalInstance ? FinalRegion : r;
                Configure(boss,
                          r == FinalInstance ? 29
                          : r == 6           ? 26
                          : r == FinalRegion ? 28
                                             : 24 + r,
                          map->bossRoom,
                          region);
                if (r == FinalInstance)
                {
                    boss.hp = boss.maxHp = 950;
                    boss.attackDamage = 48;
                    boss.attackRadius = 3.4f;
                    boss.moveSpeed = 2.2f;
                }
            }
        }
        scene->Find(dungeonRoots[r])->active = true;
        scene->DestroyAll<ProjectileActor>(root);
        scene->FlushDestroyed();
        Player().SetWorldPosition(map->start);
        Player().weaponAction.active = Player().attacking = false;
        Player().invulnerable = 1;
        flow = map->Distances(map->start);
        flowMap.reset();
        flowVisited.clear();
        ++mapRevision;
        if (persistence)
        {
            Save();
        }
    }

    void CampaignWorld::LeaveDungeon()
    {
        if (instance < 0)
        {
            return;
        }
        int r = instance;
        scene->Find(dungeonRoots[r])->active = false;
        scene->Find(overworld)->active = true;
        instance = -1;
        map = overworldMap;
        scene->DestroyAll<ProjectileActor>(root);
        scene->FlushDestroyed();
        Player().SetWorldPosition(ResolveStand(
            (r == FinalInstance ? FinalPortalPosition() : EntrancePosition(r)) + V3{0, 0, 3}));
        Player().weaponAction.active = Player().attacking = false;
        flow = map->Distances(Player().WorldPosition());
        flowMap.reset();
        flowVisited.clear();
        ++mapRevision;
        if (persistence)
        {
            Save();
        }
    }

    void CampaignWorld::Defeat(EnemyActor& enemy)
    {
        int item = ItemDatabase::Get().Drop(
            enemy.region,
            Hash(enemy.spawnIndex, kills, map->seed),
            enemy.boss,
            std::min(3, (CompletedTowns() + (InvasionActive() ? 1 : 0)) / 5));
        if (item)
        {
            scene->Spawn<LootActor>(instance >= 0 ? dungeonRoots[instance] : overworld,
                                    enemy.WorldPosition(),
                                    LootKind::Equipment,
                                    item);
        }
        if (!enemy.boss)
        {
            RecordEvent(WorldEventKind::MonsterDefeated,
                        enemy.region,
                        L"필드 몬스터 토벌",
                        MonsterName(enemy.species),
                        Player().Id(),
                        enemy.Id());
            GameplayWorld::Defeat(enemy);
            for (auto& item : scene->Query<LootActor>(root))
            {
                if (item.Parent() == root)
                {
                    scene->Reparent(item.Id(), overworld, true);
                }
            }
            return;
        }
        enemy.hp = 0;
        if (instance < 0 || (InFinalDungeon() ? finalDefeated : bossDefeated[instance]))
        {
            return;
        }
        if (InFinalDungeon())
        {
            finalDefeated = true;
            RefreshThreatScale();
            Show(
                L"새벽이 돌아왔다",
                L"아르덴의 왕좌에서 마지막 불씨가 사그라들었다. 마을마다 흩어진 사람들은 이제 자기 "
                L"이름을 부르며 서로를 찾는다. 네가 지켜 낸 것은 왕좌가 아니라 그 목소리들이다.");
        }
        else
        {
            bossDefeated[instance] = true;
        }
        RecordEvent(WorldEventKind::BossDefeated,
                    Region(),
                    L"보스 토벌",
                    InFinalDungeon() ? FinalBossName : Regions()[instance].boss,
                    Player().Id(),
                    enemy.Id());
        GainXp(75 + instance * 25);
        Player().weapon = std::min(20, Player().weapon + 1);
        Player().hp = MaxHp();
        scene->Spawn<LootActor>(dungeonRoots[instance], enemy.WorldPosition(), LootKind::Soul, 25);
        if (persistence)
        {
            Save();
        }
    }

    void CampaignWorld::UpdateScenario(float)
    {
        // Main stories advance through dialogue, field interactions and scripted encounters.
    }

    void CampaignWorld::Update(float dt, float dx, float dz, const std::function<bool(V3)>& loaded)
    {
        if (invasionReveal > 0)
        {
            invasionReveal = std::max(0.f, invasionReveal - std::clamp(dt, 0.f, .05f));
            if (invasionReveal <= 0 && invasionApparition)
            {
                scene->Destroy(invasionApparition);
                scene->FlushDestroyed();
                invasionApparition = 0;
            }
            return;
        }
        if (dialogOpen || inventoryOpen || questOpen || helpOpen)
        {
            Player().dashRequested = false;
            return;
        }

        struct HealthSample
        {
            ActorId id;
            float hp;
            V3 position;
        };

        static thread_local std::vector<HealthSample> health;
        health.clear();
        health.reserve(512);
        for (const auto& enemy : Enemies())
        {
            health.push_back({enemy.Id(), enemy.hp, enemy.WorldPosition()});
        }
        DeliverRewards();
        UpdateAdventurers(std::clamp(dt, 0.f, .05f));
        float oldHp = Player().hp;
        bool wasDead = Player().dead;
        GameplayWorld::Update(dt, dx, dz, loaded);
        if (!wasDead && Player().dead)
        {
            RecordEvent(WorldEventKind::PlayerDeath,
                        Region(),
                        L"등불지기 사망",
                        L"전승과 새 생명의 탄생을 기다립니다.",
                        Player().Id());
            Save();
        }
        for (auto& text : damageTexts)
        {
            text.time -= dt;
        }
        damageTexts.erase(std::remove_if(damageTexts.begin(),
                                         damageTexts.end(),
                                         [](const auto& t)
                                         {
                                             return t.time <= 0;
                                         }),
                          damageTexts.end());
        for (const auto& entry : health)
        {
            auto* e = dynamic_cast<EnemyActor*>(scene->Find(entry.id));
            if (!e || e->hp < entry.hp)
            {
                damageTexts.push_back({entry.position, entry.hp - (e ? e->hp : 0.f), .7f});
            }
        }
        if (Player().hp < oldHp)
        {
            damageTexts.push_back({Player().WorldPosition(), oldHp - Player().hp, .7f});
        }
        if (instance < 0)
        {
            auto p = Player().WorldPosition();
            int r = Region();
            if (Distance(p, TownPosition(r)) < TownSafeRadius)
            {
                DiscoverTown();
                if (!Player().dead && !InvasionActive() && Player().invulnerable <= 0)
                {
                    Player().hp = std::min(MaxHp(), Player().hp + dt * 10);
                }
            }
            UpdateSettlements(std::clamp(dt, 0.f, .05f));
            UpdateResidents(std::clamp(dt, 0.f, .05f));
        }
        UpdateStories(std::clamp(dt, 0.f, .05f));
    }

    void CampaignWorld::RefreshThreatScale()
    {
        for (auto& e : scene->Query<EnemyActor>(overworld, true))
        {
            if (e.hp <= 0)
            {
                continue;
            }
            float healthRatio = e.hp / e.maxHp;
            Configure(e, e.species, e.home, e.region);
            e.hp *= healthRatio;
        }
    }

    void CampaignWorld::Respawn()
    {
        if (!Player().dead)
        {
            return;
        }
        if (instance >= 0)
        {
            LeaveDungeon();
        }
        // A new resident is independent; the shared journal preserves the expedition's work.
        AddSuccessor();
        Player().stamina = Player().MaxStamina();
        Player().dashTime = Player().dashCooldown = 0;
        Player().exhausted = Player().attacking = Player().dashRequested = false;
        Player().dead = false;
        playerWanted = false;
        Player().deathTime = 0;
        questOpen = helpOpen = inventoryOpen = false;
        Player().hp = MaxHp();
        Player().invulnerable = 2;
        Player().SetWorldPosition(TownPosition(checkpoint) + V3{0, 0, 5});
        ++mapRevision;
        Show(L"이어지는 등불",
             L"한 등불지기의 삶이 끝나고 새로운 사람이 태어났다. 남겨진 기록을 받아 다음 "
             L"등불지기가 길을 잇는다.");
        Save();
    }
} // namespace proto
