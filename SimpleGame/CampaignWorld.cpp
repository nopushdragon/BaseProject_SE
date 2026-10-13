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
        if (role == 2)
        {
            const auto& houses = VillageBuildings(r);
            const auto& house = houses[resident % houses.size()];
            home = TownPosition(r) + house.position +
                   V3{float(resident / int(houses.size())) * 2, 0, house.depth * .5f + 4};
        }
        position = home;
        frame = role == 2 ? SpriteResidentFirst + resident * 6 : 32 + (region * 3 + role) * 6;
        tint = {1, 1, 1};
    }

    void TownNpc::Tick(float dt, float time, V3 player, const FarmingMap& map, bool threat)
    {
        V3 old = WorldPosition();
        BtContext c;
        c.threat = threat;
        c.timid = role == 1;
        c.playerNear = Distance(old, player) < 4;
        c.walking = role == 2 ? std::fmod(time + region * 3 + resident * 1.7f, 18.f) < 7.f
                              : std::fmod(time + region * 3 + role * 5, 12.f) > 8;
        auto action = behavior.Tick(c);
        V3 target = home;
        if (action == BtAction::Talk)
        {
            facing = Direction(player.x - old.x, player.z - old.z);
        }
        else
        {
            if (action == BtAction::Flee)
            {
                target = home + V3{0, 0, 2};
            }
            if (action == BtAction::Patrol)
            {
                target = home + V3{std::sin(time * .3f + region + resident) * 2,
                                   0,
                                   std::cos(time * .25f + resident) * 1.2f};
            }
            V3 delta = target - old;
            if (Dot(delta, delta) > .04f)
            {
                V3 next = old + Unit(delta) * (dt * 1.2f);
                if (map.CanStand(next))
                {
                    SetWorldPosition(next);
                }
                facing = Direction(delta.x, delta.z);
            }
        }
        bool moving = Distance(old, WorldPosition()) > .001f;
        frame = (role == 2 ? SpriteResidentFirst + resident * 6 : 32 + (region * 3 + role) * 6) +
                (moving ? 2 + int(time * 7) % 4 : int(time * 1.3f) % 2);
    }

    CampaignPoint::CampaignPoint(int r, int type, V3 p)
        : SpriteActor("Story interaction"), region(r), kind(type)
    {
        position = p;
        visible = type >= 2;
        frame = SpriteObjectFirst + region + (type >= 2 ? 12 : type == 1 ? 6 : 0);
        spriteScale = type == 3 ? 1.6f : (type == 2 ? 1.2f : .75f);
        material = type >= 2 ? 9.f : 8.f;
        tint = type == 1 ? V3{.4f, .85f, 1} : V3{1, .8f, .42f};
    }

    CampaignWorld::CampaignWorld(uint32_t seed,
                                 std::shared_ptr<SceneGraph> graph,
                                 bool persist,
                                 bool loadSaved)
        : LevelOne(seed, std::move(graph)), persistence(persist)
    {
        scene->DestroyAll<EnemyActor>(root);
        scene->FlushDestroyed();
        Player().autoFire = false;
        Player().paperDoll = true;
        for (int id = 1; id <= 4; ++id)
        {
            Player().inventory.Add(id);
        }
        overworldMap = std::make_shared<FarmingMap>(seed, true);
        map = overworldMap;
        Player().SetWorldPosition(map->start);
        overworld = scene->Spawn<Actor>(root, "Connected story world").Id();
        for (int r = 0; r < RegionCount; ++r)
        {
            std::vector<V3> occupied;
            for (int n = 0; n < ResidentsPerTown; ++n)
            {
                auto& npc = scene->Spawn<TownNpc>(overworld, r, n < 2 ? n : 2, std::max(0, n - 2));
                V3 desired = npc.home;
                for (int offset = 0; offset < 625; ++offset)
                {
                    V3 p = offset == 0
                               ? desired
                               : desired + V3{float(offset % 25 - 12), 0, float(offset / 25 - 12)};
                    bool separated = true;
                    for (V3 other : occupied)
                    {
                        separated = separated && Dot(p - other, p - other) > 2.25f;
                    }
                    if (separated && map->CanStand(p, .45f))
                    {
                        npc.home = npc.position = p;
                        occupied.push_back(p);
                        break;
                    }
                }
            }
            scene->Spawn<CampaignPoint>(overworld, r, 0, CluePosition(r));
            scene->Spawn<CampaignPoint>(overworld, r, 1, SidePosition(r));
            scene->Spawn<CampaignPoint>(overworld, r, 2, EntrancePosition(r));
            if (r < 5)
            {
                scene->Spawn<CampaignPoint>(overworld, r, 3, GatePosition(r) + V3{-4, 0, 0});
            }
        }
        wchar_t exe[MAX_PATH] = {};
        GetModuleFileNameW(nullptr, exe, MAX_PATH);
        savePath = std::filesystem::path(exe).parent_path() / "Saves" /
                   ("campaign-" + std::to_string(seed) + "-v1.save");
        if (persistence && loadSaved)
        {
            Load();
        }
        Populate();
        PopulateAdventurers();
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

    int CampaignWorld::UnlockedRegion() const
    {
        int r = 0;
        while (r < 5 && mainStage[r] == 5)
        {
            ++r;
        }
        return r;
    }

    int CampaignWorld::Region() const
    {
        return instance >= 0 ? instance : RegionAt(Player().WorldPosition().x);
    }

    std::wstring CampaignWorld::Location() const
    {
        int r = Region();
        if (instance >= 0)
        {
            return Regions()[r].dungeon;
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
        if (npc.role == 0)
        {
            if (r > UnlockedRegion())
            {
                return;
            }
            if (mainStage[r] == 0)
            {
                mainStage[r] = 1;
                RecordEvent(WorldEventKind::Quest, r, L"메인 의뢰 수락", d.quest, npc.Id());
                if (r == 1 || r == 3)
                {
                    RecordEvent(
                        WorldEventKind::Rumor, r, L"주민에게 소문을 들음", d.request, npc.Id());
                }
                Show(d.giver, d.request);
            }
            else if (mainStage[r] == 1)
            {
                Show(d.giver, d.request);
            }
            else if (mainStage[r] == 2)
            {
                auto ready = [this, r](int option)
                {
                    mainChoice[r] = option + 1;
                    mainStage[r] = 3;
                    RecordEvent(WorldEventKind::Quest,
                                r,
                                L"조사 결과 보고 · 던전 개방",
                                Regions()[r].discovery);
                    Player().hp = MaxHp();
                    Show(Regions()[r].giver,
                         r == 1 ? (option == 0 ? L"병자들을 공개적으로 받아들이겠습니다. 이제 "
                                                 L"제분시설을 되찾아 모두의 몫을 마련해요."
                                               : L"수로 옆에 별도 거처와 공급로를 준비하겠습니다. "
                                                 L"제분시설을 되찾으면 배급을 회복할 수 있어요.")
                         : r == 4 ? (option == 0 ? L"기록을 증거로 보존하겠습니다. 위험한 장치의 "
                                                   L"접근은 막고 피해자의 이름을 남겨요."
                                                 : L"작동 방법은 분리해 봉인하겠습니다. 피해자의 "
                                                   L"이름과 범죄의 증거는 누구도 지울 수 없게요.")
                                  : std::wstring(Regions()[r].discovery) +
                                        L"\n이제 던전의 위협을 끝내 주세요.");
                };
                if (r == 1)
                {
                    Show(d.giver,
                         L"곡식은 격리된 병자들에게 보냈어요. 숨긴 일의 책임을 피하지 않겠습니다. "
                         L"앞으로의 배급은 어떻게 함께 바꾸면 좋을까요?",
                         {L"주민으로 공개적으로 받아들인다", L"별도 거처와 공급로를 마련한다"},
                         ready);
                }
                else if (r == 4)
                {
                    Show(d.giver,
                         L"위험한 지식을 없앤다는 명분으로 피해자의 이름까지 태울 수는 없어요. "
                         L"어떤 기록을 남길까요?",
                         {L"증거와 기록을 보존한다", L"위험한 작동법만 분리한다"},
                         ready);
                }
                else
                {
                    ready(0);
                }
            }
            else if (mainStage[r] == 3)
            {
                Show(d.giver,
                     std::wstring(d.dungeon) +
                         L"의 위협을 끝내 주세요. 돌아올 등불을 지키고 있을게요.");
            }
            else if (mainStage[r] == 4)
            {
                mainStage[r] = 5;
                GrantEquipment(ItemDatabase::Get().Reward(r, false));
                GrantEquipment(ItemDatabase::Get().Reward(r, false));
                RecordEvent(WorldEventKind::Quest, r, L"마을 문제 해결", d.conclusion, npc.Id());
                ++hope;
                GainXp(45 + r * 20);
                Player().hp = MaxHp();
                Show(d.giver, d.conclusion);
            }
            else
            {
                Show(d.giver, d.conclusion);
            }
        }
        else if (npc.role == 1)
        {
            if (sideStage[r] == 0)
            {
                sideStage[r] = 1;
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
            if (npc.resident == 9 || npc.resident == 10)
            {
                Player().hp = MaxHp();
            }
            Show(npc.DisplayName(),
                 npc.Purpose() + (mainStage[r] == 5 ? L" 오늘은 돌아오는 사람이 더 많아졌어요."
                                                    : std::wstring(L" 이곳은 지금 ‘") + d.mood +
                                                          L"’이라는 말을 자주 듣죠."));
        }
    }

    void CampaignWorld::Interact(ActorId target)
    {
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
        V3 p = Player().WorldPosition();
        if (instance >= 0)
        {
            if (Distance(p, map->start) < 4)
            {
                LeaveDungeon();
            }
            return;
        }
        if (target)
        {
            auto* selected = dynamic_cast<TownNpc*>(scene->Find(target));
            if (selected && scene->Active(target) && Distance(p, selected->WorldPosition()) < 4.2f)
            {
                Talk(*selected);
            }
            return;
        }
        TownNpc* closest = nullptr;
        float distance = 4.2f;
        for (auto& npc : scene->Query<TownNpc>(overworld))
        {
            float d = Distance(p, npc.WorldPosition());
            if (d < distance)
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
        if (Distance(p, CluePosition(r)) < 3.5f && mainStage[r] == 1)
        {
            mainStage[r] = 2;
            RecordEvent(WorldEventKind::Quest, r, L"현장 단서 발견", d.discovery);
            GainXp(15 + r * 5);
            Show(d.clue, d.discovery);
        }
        else if (Distance(p, SidePosition(r)) < 3.5f && sideStage[r] == 1)
        {
            sideStage[r] = 2;
            RecordEvent(WorldEventKind::Quest, r, L"서브 의뢰 물품 발견", d.sideItem);
            Show(d.sideItem, L"소중히 챙겼다. 부탁한 사람에게 돌아가자.");
        }
        else if (Distance(p, EntrancePosition(r)) < 4)
        {
            if (mainStage[r] < 3)
            {
                Show(d.dungeon, L"아직 이곳의 사정을 알지 못한다. 마을에서 이야기를 더 들어 보자.");
            }
            else
            {
                EnterDungeon(r);
            }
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
        for (const auto& npc : scene->Query<TownNpc>(overworld))
        {
            if (Distance(p, npc.WorldPosition()) < 4.2f)
            {
                return npc.DisplayName();
            }
        }
        int r = Region();
        if (mainStage[r] == 1 && Distance(p, CluePosition(r)) < 3.5f)
        {
            return Regions()[r].clue;
        }
        if (sideStage[r] == 1 && Distance(p, SidePosition(r)) < 3.5f)
        {
            return Regions()[r].sideItem;
        }
        if (Distance(p, EntrancePosition(r)) < 4)
        {
            return Regions()[r].dungeon;
        }
        return L"";
    }

    V3 CampaignWorld::ObjectivePosition() const
    {
        int r = std::min(Region(), UnlockedRegion());
        if (instance >= 0)
        {
            return bossDefeated[r] ? map->start : map->bossRoom;
        }
        if (mainStage[r] == 1)
        {
            return CluePosition(r);
        }
        if (mainStage[r] == 3)
        {
            return EntrancePosition(r);
        }
        if (mainStage[r] == 5 && r < 5)
        {
            return TownPosition(r + 1);
        }
        return TownPosition(r) + V3{-3, 0, 3};
    }

    std::wstring CampaignWorld::Objective() const
    {
        int r = Region();
        const auto& d = Regions()[r];
        if (instance >= 0)
        {
            return bossDefeated[r] ? L"등불로 돌아가 소식을 전하자"
                                   : std::wstring(d.boss) + L" 토벌";
        }
        switch (mainStage[r])
        {
            case 0:
                return std::wstring(d.giver) + L"와 대화";
            case 1:
                return std::wstring(d.clue) + L" 조사";
            case 2:
                return std::wstring(d.giver) + L"에게 발견한 사실 전달";
            case 3:
                return std::wstring(d.dungeon) + L"에서 위협 제거";
            case 4:
                return std::wstring(d.giver) + L"에게 승리 보고";
            default:
                return r == 5 ? L"열린 길, 계속되는 삶"
                              : std::wstring(Regions()[r + 1].name) + L"로 향하기";
        }
    }

    void CampaignWorld::Configure(EnemyActor& e, int species, V3 home)
    {
        e.species = species;
        e.home = home;
        int r = species >= 24 ? species - 24 : species / 4;
        e.hp = e.maxHp = e.boss ? 160.f + r * 80.f : 22.f + r * 15.f + (species % 4) * 5.f;
        e.moveSpeed = e.boss ? 1.25f + r * .08f : 1.45f + (species % 4) * .22f;
        e.attackRange = e.boss ? 8.f : species % 4 == 3 ? 5.5f : 1.3f;
        e.attackDamage = e.boss ? 14.f + r * 4 : 6.f + r * 3;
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
                    desired = TownPosition(r) + V3{54.f + (i % 4) * 23.f, 0, (i / 4 - 1) * 10.f};
                    desired.z += RoadZ(desired.x);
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
                        Distance(p, TownPosition(r)) < TownSafeRadius + 5 ||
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
                    Configure(e, r * 4 + i % 4, p);
                    occupied.push_back(p);
                    break;
                }
            }
        }
    }

    void CampaignWorld::EnterDungeon(int r)
    {
        if (instance >= 0 || r < 0 || r >= 6 || mainStage[r] < 3)
        {
            return;
        }
        instance = r;
        scene->Find(overworld)->active = false;
        map = std::make_shared<FarmingMap>(overworldMap->seed, true, r);
        if (!dungeonRoots[r])
        {
            dungeonRoots[r] = scene->Spawn<Actor>(root, "Boss instance").Id();
            if (!bossDefeated[r])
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
                Configure(boss, 24 + r, map->bossRoom);
            }
        }
        scene->Find(dungeonRoots[r])->active = true;
        scene->DestroyAll<ProjectileActor>(root);
        scene->FlushDestroyed();
        Player().SetWorldPosition(map->start);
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
        Player().SetWorldPosition(EntrancePosition(r) + V3{0, 0, 3});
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
        int item = ItemDatabase::Get().Drop(enemy.boss ? enemy.species - 24 : enemy.species / 4,
                                            Hash(enemy.spawnIndex, kills, map->seed),
                                            enemy.boss);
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
                        enemy.species / 4,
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
        if (instance < 0 || bossDefeated[instance])
        {
            return;
        }
        bossDefeated[instance] = true;
        RecordEvent(WorldEventKind::BossDefeated,
                    instance,
                    L"보스 토벌",
                    Regions()[instance].boss,
                    Player().Id(),
                    enemy.Id());
        mainStage[instance] = 4;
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
        // Campaign progression is driven by conversations, discoveries and boss victories.
    }

    void CampaignWorld::Update(float dt, float dx, float dz, const std::function<bool(V3)>& loaded)
    {
        if (dialogOpen || inventoryOpen)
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
        GameplayWorld::Update(dt,
                              dx,
                              dz,
                              [&](V3 p)
                              {
                                  int gate = UnlockedRegion();
                                  return loaded(p) && (instance >= 0 || gate == RegionCount - 1 ||
                                                       p.x <= RidgeX(gate, p.z) - 4.f);
                              });
        if (!wasDead && Player().dead)
        {
            RecordEvent(WorldEventKind::PlayerDeath,
                        Region(),
                        L"등불지기 사망",
                        L"전승과 새 생명의 탄생을 기다립니다.",
                        Player().Id());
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
            int unlocked = UnlockedRegion();
            auto p = Player().WorldPosition();
            if (unlocked < 5 && p.x > RidgeX(unlocked, p.z) - 4.f)
            {
                p = GatePosition(unlocked) + V3{-6, 0, 0};
                Player().SetWorldPosition(p);
            }
            int r = Region();
            if (Distance(p, TownPosition(r)) < TownSafeRadius)
            {
                checkpoint = r;
                if (!Player().dead)
                {
                    Player().hp = std::min(MaxHp(), Player().hp + dt * 10);
                }
            }
            npcTimer += std::clamp(dt, 0.f, .05f);
            if (npcTimer >= .1f)
            {
                CpuSample sample(performance.residentsMs);
                const float npcStep = npcTimer;
                npcTimer = 0;
                std::array<std::vector<V3>, RegionCount> threats;
                for (const auto& enemy : Enemies())
                {
                    if (enemy.hp > 0 && !enemy.boss)
                    {
                        threats[enemy.species / 4].push_back(enemy.WorldPosition());
                    }
                }
                for (const auto& a : scene->Query<Adventurer>(overworld))
                {
                    if (!a.Dead() && a.action == AdventurerAction::Fight)
                    {
                        threats[a.region].push_back(a.WorldPosition());
                    }
                }
                for (auto& npc : scene->Query<TownNpc>(overworld))
                {
                    const V3 npcPosition = npc.WorldPosition();
                    bool threat = false;
                    for (V3 enemy : threats[npc.region])
                    {
                        if (Dot(enemy - npcPosition, enemy - npcPosition) < 49)
                        {
                            threat = true;
                            break;
                        }
                    }
                    npc.Tick(npcStep, elapsed, p, *map, threat);
                }
            }
            for (auto& point : scene->Query<CampaignPoint>(overworld))
            {
                point.visible =
                    (point.kind == 3 ? mainStage[point.region] < 5 : point.kind == 2) ||
                    (point.kind == 0 ? mainStage[point.region] == 1 : sideStage[point.region] == 1);
            }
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
        auto& heir = scene->Spawn<TownNpc>(overworld, checkpoint, 2);
        heir.home = TownPosition(checkpoint) + V3{4, 0, -3};
        heir.position = heir.home;
        RecordEvent(WorldEventKind::Birth,
                    checkpoint,
                    L"전승자 탄생",
                    heir.DisplayName(),
                    Player().Id(),
                    heir.Id());
        Player().stamina = Player().MaxStamina();
        Player().dashTime = Player().dashCooldown = 0;
        Player().exhausted = Player().attacking = Player().dashRequested = false;
        Player().dead = false;
        Player().deathTime = 0;
        Player().hp = MaxHp();
        Player().invulnerable = 2;
        Player().SetWorldPosition(TownPosition(checkpoint) + V3{0, 0, 5});
        ++mapRevision;
        Show(L"이어지는 등불",
             L"한 등불지기의 삶이 끝나고 새로운 사람이 태어났다. 남겨진 기록을 받아 다음 "
             L"등불지기가 길을 잇는다.");
    }
} // namespace proto
