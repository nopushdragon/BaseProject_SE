#include "stdafx.h"
#include "GameplayWorld.h"

namespace proto
{
    namespace
    {
        float Distance(V3 a, V3 b)
        {
            return std::sqrt(Dot(a - b, a - b));
        }
    } // namespace

    void GameplayWorld::Update(float dt, float dx, float dz, const std::function<bool(V3)>& loaded)
    {
        if (!scene->Active(playerId))
        {
            return;
        }
        dt = std::clamp(dt, 0.f, .05f);
        elapsed += dt;
        noticeTime = std::max(0.f, noticeTime - dt);
        Player().shotVisual = std::max(0.f, Player().shotVisual - dt);
        Player().invulnerable = std::max(0.f, Player().invulnerable - dt);
        Player().moving = false;
        if (Player().dead)
        {
            Player().weaponAction.active = false;
            Player().deathTime += dt;
            return;
        }
        MovePlayer(dt, dx, dz, loaded);
        Collect(dt);
        scene->FlushDestroyed();
        if (cleared)
        {
            return;
        }
        UpdateScenario(dt);
        flowTimer -= dt;
        if (flowTimer <= 0)
        {
            CpuSample sample(performance.flowMs);
            map->UpdateDistances(Player().WorldPosition(),
                                 map->campaign && !map->dungeon ? 48 : -1,
                                 flow,
                                 flowVisited,
                                 flowMap != map);
            flowMap = map;
            flowTimer = .20f;
        }
        UpdateProjectiles(dt);
        for (auto& enemy : scene->Query<EnemyActor>(root))
        {
            if (enemy.hp <= 0)
            {
                enemy.deathTime += dt;
                if (!Player().paperDoll || enemy.deathTime >= 2.5f)
                {
                    scene->Destroy(enemy.Id());
                }
            }
        }
        if (!cleared)
        {
            UpdateEnemies(dt);
        }
        scene->FlushDestroyed();
    }
} // namespace proto
