#include "stdafx.h"
#include "MonitorServer.h"
#include "CampaignWorld.h"
#include "Renderer.h"
#include <Windows.h>
#include <shellapi.h>
#include <chrono>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <charconv>
#include <type_traits>

namespace proto
{
    namespace
    {
        // Locale-free append-only formatting avoids thousands of iostream facets/sentries
        // on the simulation thread. Keep the wire format (fixed two decimals) unchanged.
        class JsonWriter
        {
        public:

            std::string text;

            JsonWriter()
            {
                text.reserve(640 * 1024);
            }

            JsonWriter& operator<<(const char* value)
            {
                text += value;
                return *this;
            }

            JsonWriter& operator<<(const std::string& value)
            {
                text += value;
                return *this;
            }

            JsonWriter& operator<<(char value)
            {
                text += value;
                return *this;
            }

            JsonWriter& operator<<(bool value)
            {
                text += value ? "true" : "false";
                return *this;
            }

            template <class T, std::enable_if_t<std::is_arithmetic_v<T>, int> = 0>
            JsonWriter& operator<<(T value)
            {
                char buffer[128];
                std::to_chars_result converted;
                if constexpr (std::is_floating_point_v<T>)
                {
                    if (!std::isfinite(value))
                    {
                        text += "null";
                        return *this;
                    }
                    converted = std::to_chars(
                        buffer, buffer + sizeof(buffer), value, std::chars_format::fixed, 2);
                }
                else
                {
                    converted = std::to_chars(buffer, buffer + sizeof(buffer), value);
                }
                if (converted.ec != std::errc{})
                {
                    throw std::runtime_error("JSON number overflow");
                }
                text.append(buffer, converted.ptr);
                return *this;
            }
        };

        std::string Json(const std::wstring& value)
        {
            int size = WideCharToMultiByte(
                CP_UTF8, 0, value.data(), int(value.size()), nullptr, 0, nullptr, nullptr);
            std::string utf8(size, '\0');
            WideCharToMultiByte(
                CP_UTF8, 0, value.data(), int(value.size()), utf8.data(), size, nullptr, nullptr);
            std::string result;
            result.reserve(utf8.size() + 2);
            result += '"';
            const char* hex = "0123456789abcdef";
            const char* begin = utf8.data();
            const char* end = begin + utf8.size();
            const char* run = begin;
            for (const char* p = begin; p != end; ++p)
            {
                unsigned char c = static_cast<unsigned char>(*p);
                if (c != '\\' && c != '"' && c >= 32)
                {
                    continue;
                }
                result.append(run, p);
                if (c == '\\' || c == '"')
                {
                    result += '\\';
                    result += char(c);
                }
                else
                {
                    result += "\\u00";
                    result += hex[c >> 4];
                    result += hex[c & 15];
                }
                run = p + 1;
            }
            result.append(run, end);
            return result + '"';
        }

        const char* Action(BtAction action)
        {
            static const char* names[] = {"idle",
                                          "resolve_attack",
                                          "attack",
                                          "chase",
                                          "return_home",
                                          "flee",
                                          "talk",
                                          "patrol",
                                          "work"};
            return names[int(action)];
        }

        void Position(JsonWriter& out, V3 p)
        {
            out << "{\"x\":" << p.x << ",\"y\":" << p.y << ",\"z\":" << p.z << '}';
        }
    } // namespace

    std::string CampaignSnapshot(const CampaignWorld& world,
                                 uint64_t sequence,
                                 const MonitorMetrics& metrics)
    {
        JsonWriter out;
        auto npcs = world.scene->Query<TownNpc>(world.Root(), true);
        auto enemies = world.scene->Query<EnemyActor>(world.Root(), true);
        auto adventurers = world.scene->Query<Adventurer>(world.Root(), true);
        int livingAdventurers = 0;
        for (const auto& a : adventurers)
        {
            livingAdventurers += !a.Dead();
        }
        std::array<int, RegionCount> population{}, monsters{}, bosses{}, activeNpcs{}, activeMobs{};
        int npcActive = 0, mobActive = 0, mobTotal = 0, bossTotal = 0, simulating = 0;
        for (const auto& npc : npcs)
        {
            ++population[npc.region];
            if (world.scene->Active(npc.Id()))
            {
                ++npcActive;
                ++activeNpcs[npc.region];
            }
        }
        for (const auto& enemy : enemies)
        {
            if (enemy.hp <= 0)
            {
                continue;
            }
            int r = enemy.region;
            if (r < 0 || r >= RegionCount)
            {
                continue;
            }
            if (enemy.boss)
            {
                ++bosses[r];
                ++bossTotal;
            }
            else
            {
                ++monsters[r];
                ++mobTotal;
            }
            if (world.scene->Active(enemy.Id()))
            {
                ++mobActive;
                ++activeMobs[r];
                V3 delta = enemy.WorldPosition() - world.Player().WorldPosition();
                if (!world.dialogOpen && !world.inventoryOpen && !world.Player().dead &&
                    !enemy.dormant)
                {
                    ++simulating;
                }
            }
        }
        auto now = std::chrono::duration_cast<std::chrono::milliseconds>(
                       std::chrono::system_clock::now().time_since_epoch())
                       .count();
        static const auto session =
            std::to_string(GetCurrentProcessId()) + "-" + std::to_string(now);
        out << "{\"schemaVersion\":2,\"ready\":true,\"sessionId\":\"" << session
            << "\",\"sequence\":" << sequence << ",\"sampledAtUnixMs\":" << now
            << ",\"processId\":" << GetCurrentProcessId() << ",\"seed\":" << world.map->seed
            << ",\"simulationSeconds\":" << world.elapsed
            << ",\"paused\":" << (world.dialogOpen || world.inventoryOpen)
            << ",\"instance\":" << world.instance << ",\"hope\":" << world.hope
            << ",\"completedTowns\":" << world.CompletedTowns()
            << ",\"invasion\":" << world.InvasionActive()
            << ",\"finalDefeated\":" << world.FinalDefeated() << ",\"player\":{\"position\":";
        Position(out, world.Player().WorldPosition());
        out << ",\"region\":" << world.Region() << ",\"location\":" << Json(world.Location())
            << ",\"level\":" << world.Player().level << ",\"hp\":" << world.Player().hp
            << ",\"stamina\":" << world.Player().stamina
            << ",\"maxStamina\":" << world.Player().MaxStamina()
            << ",\"inventoryItems\":" << world.Player().inventory.Count()
            << ",\"wanted\":" << world.playerWanted << ",\"maxHp\":" << world.MaxHp()
            << ",\"dead\":" << world.Player().dead << "}"
            << ",\"counts\":{\"npcs\":" << npcs.size() << ",\"npcsActive\":" << npcActive
            << ",\"adventurers\":" << adventurers.size()
            << ",\"adventurersAlive\":" << livingAdventurers << ",\"monsters\":" << mobTotal
            << ",\"spawnedBosses\":" << bossTotal << ",\"enemiesActive\":" << mobActive
            << ",\"enemiesSimulating\":" << simulating << "}"
            << ",\"performance\":{\"fps\":" << metrics.fps << ",\"drawCalls\":" << metrics.drawCalls
            << ",\"prepareMs\":" << metrics.prepareMs
            << ",\"loadedChunks\":" << metrics.loadedChunks
            << ",\"aiTickMs\":" << world.aiMilliseconds
            << ",\"aiCandidates\":" << world.aiCandidates
            << ",\"settlementTickMs\":" << world.settlementMilliseconds
            << ",\"settlementEvaluations\":" << world.settlementEvaluations
            << ",\"cachedChunks\":" << metrics.cachedChunks << "}"
            << ",\"world\":{\"width\":" << WorldHalfWidth * 2 << ",\"depth\":" << WorldHalfDepth * 2
            << ",\"townRadius\":" << TownSafeRadius << ",\"roads\":[";
        bool firstRoad = true;
        for (const auto& road : VillageRoads())
        {
            if (!firstRoad)
            {
                out << ',';
            }
            firstRoad = false;
            out << '[' << road.first << ',' << road.second << ']';
        }
        out << "]},\"regions\":[";
        for (int r = 0; r < RegionCount; ++r)
        {
            if (r)
            {
                out << ',';
            }
            const auto& spec = Regions()[r];
            out << "{\"id\":" << r << ",\"name\":" << Json(spec.name)
                << ",\"mood\":" << Json(spec.mood) << ",\"field\":" << Json(spec.field)
                << ",\"settlementType\":" << Json(world.SettlementType(r))
                << ",\"ethos\":" << Json(world.SettlementEthos(r))
                << ",\"situation\":" << Json(world.SettlementSituation(r))
                << ",\"rumorsHeard\":" << world.EventCount(r, WorldEventKind::Rumor)
                << ",\"murdersRecorded\":" << world.EventCount(r, WorldEventKind::Murder)
                << ",\"position\":";
            Position(out, TownPosition(r));
            out << ",\"gate\":null,\"unlocked\":true"
                << ",\"visited\":" << world.visited[r]
                << ",\"homes\":" << VillageBuildings(r).size() << ",\"occupiedHomes\":"
                << std::count_if(world.households.begin(),
                                 world.households.end(),
                                 [r](const Household& h)
                                 {
                                     return h.region == r;
                                 })
                << ",\"migrationAppeal\":" << world.settlementRumors[r]
                << ",\"localDanger\":" << world.settlementDanger[r]
                << ",\"invasion\":" << world.InvasionActive()
                << ",\"mainStage\":" << world.mainStage[r] << ",\"mainQuest\":" << Json(spec.quest)
                << ",\"sideStage\":" << world.sideStage[r]
                << ",\"sideQuest\":" << Json(spec.sideName)
                << ",\"bossDefeated\":" << world.bossDefeated[r]
                << ",\"bossName\":" << Json(spec.boss) << ",\"npcs\":" << population[r]
                << ",\"npcsActive\":" << activeNpcs[r] << ",\"monsters\":" << monsters[r]
                << ",\"spawnedBosses\":" << bosses[r] << ",\"enemiesActive\":" << activeMobs[r]
                << '}';
        }
        out << "],\"npcs\":[";
        bool first = true;
        for (const auto& npc : npcs)
        {
            if (!first)
            {
                out << ',';
            }
            first = false;
            bool active = world.scene->Active(npc.Id());
            out << "{\"id\":\"" << npc.Id() << "\",\"name\":" << Json(npc.DisplayName())
                << ",\"region\":" << npc.region << ",\"hp\":" << npc.hp
                << ",\"alive\":" << npc.Alive() << ",\"defending\":" << npc.defense.active
                << ",\"aggressor\":\"" << npc.aggressor << "\",\"role\":\""
                << (npc.role == 0   ? "main"
                    : npc.role == 1 ? "side"
                                    : "resident")
                << "\",\"active\":" << active
                << ",\"simulating\":" << (active && !world.dialogOpen && !world.inventoryOpen)
                << ",\"behavior\":\"" << Action(npc.behavior.Current())
                << "\",\"purpose\":" << Json(npc.Purpose()) << ",\"facing\":" << npc.facing
                << ",\"residentId\":" << npc.identity << ",\"householdId\":" << npc.household
                << ",\"familyId\":" << npc.family << ",\"originRegion\":" << npc.originRegion
                << ",\"houseNumber\":" << npc.building + 1
                << ",\"familyRole\":" << Json(npc.relation)
                << ",\"housingStory\":" << Json(npc.housingStory) << ",\"health\":" << npc.hp
                << ",\"position\":";
            Position(out, npc.WorldPosition());
            out << ",\"home\":";
            Position(out, npc.home);
            out << '}';
        }
        out << "],\"households\":[";
        first = true;
        for (const auto& h : world.households)
        {
            if (!first)
            {
                out << ',';
            }
            first = false;
            out << "{\"id\":" << h.id << ",\"region\":" << h.region
                << ",\"houseNumber\":" << h.building + 1 << ",\"familyId\":" << h.family
                << ",\"kind\":" << Json(HouseholdKindName(h.kind))
                << ",\"temperament\":" << Json(TemperamentName(h.temperament))
                << ",\"moves\":" << h.moves << ",\"lastMove\":" << h.lastMove
                << ",\"reason\":" << Json(MigrationReason(h.reason)) << ",\"members\":[";
            for (size_t i = 0; i < h.members.size(); ++i)
            {
                if (i)
                {
                    out << ',';
                }
                out << h.members[i];
            }
            out << "]}";
        }
        out << "],\"enemies\":[";
        first = true;
        for (const auto& enemy : enemies)
        {
            if (enemy.hp <= 0)
            {
                continue;
            }
            if (!first)
            {
                out << ',';
            }
            first = false;
            bool active = world.scene->Active(enemy.Id());
            V3 delta = enemy.WorldPosition() - world.Player().WorldPosition();
            out << "{\"id\":\"" << enemy.Id() << "\",\"region\":" << (enemy.region)
                << ",\"boss\":" << enemy.boss << ",\"active\":" << active << ",\"simulating\":"
                << (active && !world.dialogOpen && !world.inventoryOpen && !world.Player().dead &&
                    !enemy.dormant)
                << ",\"name\":"
                << Json(enemy.boss
                            ? (enemy.species == 29 ? FinalBossName : Regions()[enemy.region].boss)
                            : MonsterName(enemy.species))
                << ",\"hp\":" << enemy.hp << ",\"maxHp\":" << enemy.maxHp << ",\"behavior\":\""
                << Action(enemy.behavior.Current()) << "\",\"facing\":" << enemy.facing
                << ",\"moving\":" << enemy.moving << ",\"returningHome\":" << enemy.returningHome
                << ",\"restSeconds\":" << enemy.restTime << ",\"position\":";
            Position(out, enemy.WorldPosition());
            out << ",\"home\":";
            Position(out, enemy.home);
            out << ",\"patrolTarget\":";
            if (enemy.patrolActive)
            {
                Position(out, enemy.patrolTarget);
            }
            else
            {
                out << "null";
            }
            out << '}';
        }
        out << "],\"adventurers\":[";
        first = true;
        const char* aiActions[] = {"rest", "wander", "hunt", "fight", "flee", "dead"};
        for (const auto& a : adventurers)
        {
            if (!first)
            {
                out << ',';
            }
            first = false;
            out << "{\"id\":\"" << a.Id() << "\",\"name\":" << Json(a.displayName)
                << ",\"region\":" << a.region
                << ",\"concept\":" << Json(AdventurerConcept(a.persona)) << ",\"behavior\":\""
                << aiActions[int(a.action)] << "\",\"targetId\":\"" << a.target
                << "\",\"hp\":" << a.hp << ",\"maxHp\":" << a.maxHp << ",\"stamina\":" << a.stamina
                << ",\"active\":" << world.scene->Active(a.Id()) << ",\"dead\":" << a.Dead()
                << ",\"position\":";
            Position(out, a.WorldPosition());
            out << ",\"equipment\":[";
            for (int slot = 0; slot < 4; ++slot)
            {
                if (slot)
                {
                    out << ',';
                }
                out << a.inventory.equipped[slot];
            }
            out << "]}";
        }
        out << "],\"eventMonitoring\":{\"scope\":\"session\",\"capacity\":200,\"total\":"
            << world.EventCount() << ",\"dropped\":" << world.EventCount() - world.Events().size()
            << ",\"npcMurderGameplay\":false,\"adventurerCombat\":true,\"rumorSource\":\"story_"
               "dialogue\"},\"events\":[";
        first = true;
        const char* kinds[] = {"session",
                               "quest",
                               "rumor",
                               "monster_defeated",
                               "boss_defeated",
                               "player_death",
                               "birth",
                               "murder",
                               "damage",
                               "adventurer_death",
                               "migration",
                               "waystone",
                               "invasion"};
        for (const auto& event : world.Events())
        {
            if (!first)
            {
                out << ',';
            }
            first = false;
            out << "{\"id\":\"" << event.id << "\",\"time\":" << event.time << ",\"kind\":\""
                << kinds[int(event.kind)] << "\",\"region\":" << event.region << ",\"actorId\":\""
                << event.actor << "\",\"subjectId\":\"" << event.subject
                << "\",\"title\":" << Json(event.title) << ",\"detail\":" << Json(event.detail)
                << '}';
        }
        out << "]}";
        return std::move(out.text);
    }
} // namespace proto

void Renderer::StartMonitoring(unsigned short port, bool openBrowser)
{
    if (title)
    {
        deferredMonitorPort = port;
        deferredOpenMonitor = openBrowser;
        return;
    }
    if (!Campaign() || !port)
    {
        std::cout << "[MONITOR] OFF: "
                  << (!Campaign() ? "campaign mode required" : "--monitor-port 0") << std::endl;
        return;
    }
    monitor = std::make_unique<MonitorServer>(port);
    monitorSampleTime = std::chrono::steady_clock::now();
    if (monitor->Running())
    {
        monitor->Publish(proto::CampaignSnapshot(*Campaign(), ++monitorSequence));
        std::ostringstream message;
        message << "[WORLD] bounds=" << proto::WorldHalfWidth * 2 << 'x'
                << proto::WorldHalfDepth * 2 << "m roads=" << proto::VillageRoads().size()
                << "m nav=" << game->map->dimension << 'x' << game->map->rows
                << " cells=" << game->map->blocked.size()
                << " residents=" << scene->Query<proto::TownNpc>(game->Root(), true).size()
                << " enemies=" << scene->Query<proto::EnemyActor>(game->Root(), true).size();
        std::cout << message.str() << std::endl;
        profileLog << message.str() << std::endl;
        if (openBrowser)
        {
            const std::wstring url = L"http://127.0.0.1:" + std::to_wstring(port) + L"/";
            const auto result = reinterpret_cast<INT_PTR>(
                ShellExecuteW(nullptr, L"open", url.c_str(), nullptr, nullptr, SW_SHOWNORMAL));
            if (result <= 32)
            {
                std::cerr << "[MONITOR] Could not open browser (ShellExecute " << result
                          << "). Open http://127.0.0.1:" << port << "/ manually.\n";
            }
            else
            {
                std::cout << "[MONITOR] OPENED http://127.0.0.1:" << port << "/" << std::endl;
            }
        }
    }
    else
    {
        std::cerr << "[MONITOR] FAILED: dashboard unavailable. See startup error above; try "
                     "--monitor-port 8766."
                  << std::endl;
    }
}

void Renderer::UpdateMonitoring()
{
    monitorMs = 0;
    if (!monitor || !monitor->Running())
    {
        return;
    }
    auto now = std::chrono::steady_clock::now();
    double elapsed = std::chrono::duration<double>(now - monitorSampleTime).count();
    if (elapsed < .5)
    {
        return;
    }
    proto::CpuSample sample(monitorMs);
    proto::MonitorMetrics metrics;
    metrics.fps = monitorFrames / elapsed;
    metrics.drawCalls = drawCalls;
    metrics.prepareMs = prepareMs;
    metrics.loadedChunks = chunks.size();
    metrics.cachedChunks = meshCache.size();
    auto json = proto::CampaignSnapshot(*Campaign(), ++monitorSequence, metrics);
    size_t bytes = json.size();
    monitor->Publish(std::move(json));
    double snapshotMs =
        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - now).count();
    if (monitorSequence == 2 || monitorSequence % 60 == 0)
    {
        std::ostringstream message;
        message << "[MONITOR] sequence=" << monitorSequence << " bytes=" << bytes
                << " snapshot_cpu_ms=" << snapshotMs << " sample_interval_s=" << elapsed;
        std::cout << message.str() << std::endl;
        profileLog << message.str() << std::endl;
    }
    monitorSampleTime = now;
    monitorFrames = 0;
}
