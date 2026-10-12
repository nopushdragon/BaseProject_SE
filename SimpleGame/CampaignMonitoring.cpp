#include "stdafx.h"
#include "MonitorServer.h"
#include "CampaignWorld.h"
#include "Renderer.h"
#include <Windows.h>
#include <chrono>
#include <iomanip>
#include <iostream>
#include <sstream>

namespace proto
{
    namespace
    {
        std::string Json(const std::wstring& value)
        {
            int size = WideCharToMultiByte(
                CP_UTF8, 0, value.data(), int(value.size()), nullptr, 0, nullptr, nullptr);
            std::string utf8(size, '\0');
            WideCharToMultiByte(
                CP_UTF8, 0, value.data(), int(value.size()), utf8.data(), size, nullptr, nullptr);
            std::string result = "\"";
            const char* hex = "0123456789abcdef";
            for (unsigned char c : utf8)
            {
                if (c == '\\' || c == '"')
                {
                    result += '\\';
                    result += char(c);
                }
                else if (c < 32)
                {
                    result += "\\u00";
                    result += hex[c >> 4];
                    result += hex[c & 15];
                }
                else
                {
                    result += char(c);
                }
            }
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

        void Position(std::ostream& out, V3 p)
        {
            out << "{\"x\":" << p.x << ",\"y\":" << p.y << ",\"z\":" << p.z << '}';
        }
    } // namespace

    std::string CampaignSnapshot(const CampaignWorld& world,
                                 uint64_t sequence,
                                 const MonitorMetrics& metrics)
    {
        std::ostringstream out;
        out.imbue(std::locale::classic());
        out << std::fixed << std::setprecision(2) << std::boolalpha;
        auto npcs = world.scene->Query<TownNpc>(world.Root(), true);
        auto enemies = world.scene->Query<EnemyActor>(world.Root(), true);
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
            int r = enemy.boss ? enemy.species - 24 : enemy.species / 4;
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
                if (!world.dialogOpen && !world.Player().dead &&
                    (enemy.boss || Dot(delta, delta) <= 90 * 90))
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
            << ",\"simulationSeconds\":" << world.elapsed << ",\"paused\":" << world.dialogOpen
            << ",\"instance\":" << world.instance << ",\"hope\":" << world.hope
            << ",\"player\":{\"position\":";
        Position(out, world.Player().WorldPosition());
        out << ",\"region\":" << world.Region() << ",\"location\":" << Json(world.Location())
            << ",\"level\":" << world.Player().level << ",\"hp\":" << world.Player().hp
            << ",\"maxHp\":" << world.MaxHp() << ",\"dead\":" << world.Player().dead << "}"
            << ",\"counts\":{\"npcs\":" << npcs.size() << ",\"npcsActive\":" << npcActive
            << ",\"monsters\":" << mobTotal << ",\"spawnedBosses\":" << bossTotal
            << ",\"enemiesActive\":" << mobActive << ",\"enemiesSimulating\":" << simulating << "}"
            << ",\"performance\":{\"fps\":" << metrics.fps << ",\"drawCalls\":" << metrics.drawCalls
            << ",\"prepareMs\":" << metrics.prepareMs
            << ",\"loadedChunks\":" << metrics.loadedChunks
            << ",\"cachedChunks\":" << metrics.cachedChunks << "}"
            << ",\"world\":{\"width\":" << WorldHalfWidth * 2 << ",\"depth\":" << WorldHalfDepth * 2
            << ",\"regionSpacing\":" << RegionSpacing << ",\"townRadius\":" << TownSafeRadius
            << "},\"regions\":[";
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
            out << ",\"gate\":";
            if (r < RegionCount - 1)
            {
                Position(out, GatePosition(r));
            }
            else
            {
                out << "null";
            }
            out << ",\"unlocked\":" << (r <= world.UnlockedRegion())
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
                << ",\"region\":" << npc.region << ",\"role\":\""
                << (npc.role == 0   ? "main"
                    : npc.role == 1 ? "side"
                                    : "resident")
                << "\",\"active\":" << active << ",\"simulating\":" << (active && !world.dialogOpen)
                << ",\"behavior\":\"" << Action(npc.behavior.Current())
                << "\",\"facing\":" << npc.facing << ",\"health\":null,\"position\":";
            Position(out, npc.WorldPosition());
            out << ",\"home\":";
            Position(out, npc.home);
            out << '}';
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
            out << "{\"id\":\"" << enemy.Id()
                << "\",\"region\":" << (enemy.boss ? enemy.species - 24 : enemy.species / 4)
                << ",\"boss\":" << enemy.boss << ",\"active\":" << active << ",\"simulating\":"
                << (active && !world.dialogOpen && !world.Player().dead &&
                    (enemy.boss || Dot(delta, delta) <= 90 * 90))
                << ",\"name\":" << Json(MonsterName(enemy.species)) << ",\"hp\":" << enemy.hp
                << ",\"maxHp\":" << enemy.maxHp << ",\"behavior\":\""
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
        out << "],\"eventMonitoring\":{\"scope\":\"session\",\"capacity\":200,\"total\":"
            << world.EventCount() << ",\"dropped\":" << world.EventCount() - world.Events().size()
            << ",\"npcMurderGameplay\":false,\"rumorSource\":\"story_dialogue\"},\"events\":[";
        first = true;
        const char* kinds[] = {"session",
                               "quest",
                               "rumor",
                               "monster_defeated",
                               "boss_defeated",
                               "player_death",
                               "birth",
                               "murder"};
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
        return out.str() + "]}";
    }
} // namespace proto

void Renderer::StartMonitoring(unsigned short port)
{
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
                << proto::WorldHalfDepth * 2 << "m town_spacing=" << proto::RegionSpacing
                << "m nav=" << game->map->dimension << 'x' << game->map->rows
                << " cells=" << game->map->blocked.size()
                << " residents=" << scene->Query<proto::TownNpc>(game->Root(), true).size()
                << " enemies=" << scene->Query<proto::EnemyActor>(game->Root(), true).size();
        std::cout << message.str() << std::endl;
        profileLog << message.str() << std::endl;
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
