#include "stdafx.h"
#include "Renderer.h"
#include <iostream>
#include <iomanip>

using namespace proto;

bool Renderer::PerformanceTest(const std::string& output)
{
    auto* world = Campaign();
    if (!world)
    {
        std::cerr << "Performance test requires campaign mode\n";
        return false;
    }
    std::ofstream samples(output);
    if (!samples)
    {
        std::cerr << "Cannot write performance capture: " << output << '\n';
        return false;
    }
    samples << "phase,frame,update_ms,stream_ms,flow_ms,projectiles_ms,enemies_ms,npc_ms,"
               "static_prepare_ms,instances_ms,ui_ms,draw_cpu_ms,gpu_ms,monitor_ms,total_ms,"
               "draw_calls,static_upload_bytes,instances,scene_nodes,model_instances,model_calls,"
               "model_instance_bytes\n";
    samples << std::fixed << std::setprecision(5);
    GLuint query = 0;
    glGenQueries(1, &query);
    // Explicit verification only: GPU completion is outside the CPU submission measurement.
    // Never use glFinish or blocking query readback in the normal presentation loop.
    for (int frame = -60; frame < 960; ++frame)
    {
        const auto start = PerfClock::now();
        if (frame >= 360)
        {
            float x = TownPosition(0).x + float(frame - 360) * .2f;
            V3 p{x, 0, x * 145.f / 228.f};
            int cell = world->map->Cell(p.x, p.z);
            if (cell >= 0 && world->map->CanStand(world->map->Center(cell)))
            {
                world->Player().SetWorldPosition(world->map->Center(cell));
            }
            world->Player().attacking = true;
            world->Player().aim = {1, 0, 0};
        }
        world->Player().invulnerable = 1;
        Update(1.f / 60, 0, 0);
        double snapshotMs = 0;
        if (frame >= 0 && frame % 30 == 0)
        {
            CpuSample sample(snapshotMs);
            auto snapshot = CampaignSnapshot(*world, uint64_t(frame + 1));
            if (snapshot.empty())
            {
                return false;
            }
        }
        glBeginQuery(GL_TIME_ELAPSED, query);
        auto drawStart = PerfClock::now();
        Draw();
        double drawMs = Milliseconds(drawStart);
        glEndQuery(GL_TIME_ELAPSED);
        glFinish();
        GLuint64 nanoseconds = 0;
        glGetQueryObjectui64v(query, GL_QUERY_RESULT, &nanoseconds);
        if (frame >= 0)
        {
            const auto& m = world->performance;
            samples << (frame < 360 ? "town" : "travel") << ',' << frame << ',' << updateMs << ','
                    << streamMs << ',' << m.flowMs << ',' << m.projectilesMs << ',' << m.enemiesMs
                    << ',' << m.residentsMs << ',' << staticPrepareMs << ',' << instancesMs << ','
                    << uiMs << ',' << drawMs << ',' << double(nanoseconds) / 1e6 << ','
                    << snapshotMs << ',' << Milliseconds(start) << ',' << drawCalls << ','
                    << staticUploadBytes << ',' << frameInstances.size() << ',' << scene->Size()
                    << ',' << (modelBatch ? modelBatch->InstanceCount() : 0) << ',' << modelCalls
                    << ',' << modelUploadBytes << '\n';
        }
    }
    glDeleteQueries(1, &query);
    bool ok = initialized && !game->Player().dead && glGetError() == GL_NO_ERROR;
    std::cout << "PERFORMANCE TEST " << (ok ? "PASS" : "FAIL")
              << ": 960 frames, town + 120m travel, full AI, manual projectiles, 2Hz snapshot; "
              << output << '\n';
    return ok;
}
