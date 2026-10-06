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
            Player().deathTime += dt;
            return;
        }
        V3 input{dx, 0, dz};
        if (Dot(input, input) > .01f)
        {
            V3 delta = Unit(input) * (MoveSpeed() * dt), old = Player().WorldPosition();
            V3 p = Player().WorldPosition() + V3{delta.x, 0, 0};
            if (map->CanStand(p) && loaded(p))
            {
                Player().SetWorldPosition(p);
            }
            p = Player().WorldPosition() + V3{0, 0, delta.z};
            if (map->CanStand(p) && loaded(p))
            {
                Player().SetWorldPosition(p);
            }
            Player().moving = Distance(old, Player().WorldPosition()) > .00001f;
            if (Player().moving)
            {
                Player().facing = Direction(dx, dz);
            }
        }
        if (Player().moving)
        {
            Player().walkTime += dt;
        }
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
            flow =
                map->Distances(Player().WorldPosition(), map->campaign && !map->dungeon ? 48 : -1);
            flowTimer = .20f;
        }
        UpdateProjectiles(dt);
        for (auto& enemy : scene->Query<EnemyActor>(root))
        {
            if (enemy.hp <= 0)
            {
                scene->Destroy(enemy.Id());
            }
        }
        if (!cleared)
        {
            UpdateEnemies(dt);
        }
        scene->FlushDestroyed();
    }
} // namespace proto
