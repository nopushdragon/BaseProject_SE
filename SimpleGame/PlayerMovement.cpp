#include "stdafx.h"
#include "GameplayWorld.h"
#include "World.h"

namespace proto
{
    void GameplayWorld::MovePlayer(float dt,
                                   float dx,
                                   float dz,
                                   const std::function<bool(V3)>& loaded)
    {
        auto& p = Player();
        const V3 inputDirection = Unit(V3{dx, 0, dz});
        if (p.dashTime <= 0 && Dot(inputDirection, inputDirection) > .01f)
        {
            p.moveDirection = inputDirection;
        }
        p.stamina = std::clamp(p.stamina, 0.f, p.MaxStamina());
        p.dashCooldown = std::max(0.f, p.dashCooldown - dt);
        p.staminaDelay = std::max(0.f, p.staminaDelay - dt);
        if (p.stamina >= p.MaxStamina() * .2f)
        {
            p.exhausted = false;
        }
        if (p.dashRequested && p.dashCooldown <= 0 && p.stamina >= 28 && p.dashTime <= 0)
        {
            p.stamina -= 28;
            p.dashTime = .18f;
            p.weaponAction.active = false;
            p.dashCooldown = p.paperDoll ? .45f : .65f;
            p.dashDirection = p.moveDirection;
            p.staminaDelay = .5f;
        }
        p.dashRequested = false;
        bool dashing = p.dashTime > 0;
        bool attacking = p.paperDoll && (p.weaponAction.active || p.attacking);
        V3 direction = dashing ? p.dashDirection : attacking ? V3{} : inputDirection;
        bool wantsMove = Dot(direction, direction) > .01f;
        p.sprinting = !dashing && wantsMove && p.sprintHeld && !p.exhausted && p.stamina > 0;
        float stepTime = dashing ? std::min(dt, p.dashTime) : dt;
        float speed = dashing ? (p.paperDoll ? 32.f : 23.f)
                              : MoveSpeed() * (p.sprinting ? (p.paperDoll ? 1.8f : 1.65f) : 1.f);
        V3 delta = direction * (speed * stepTime), old = p.WorldPosition();
        // Swept, axis-separated substeps prevent tunnelling through thin props and closed gates.
        int steps = std::max(1, int(std::ceil(speed * stepTime / .18f)));
        delta = delta * (1.f / steps);
        for (int i = 0; i < steps && wantsMove; ++i)
        {
            V3 next = p.WorldPosition() + V3{delta.x, 0, 0};
            if (map->CanStand(next) && loaded(next))
            {
                p.SetWorldPosition(next);
            }
            next = p.WorldPosition() + V3{0, 0, delta.z};
            if (map->CanStand(next) && loaded(next))
            {
                p.SetWorldPosition(next);
            }
        }
        p.moving = Dot(p.WorldPosition() - old, p.WorldPosition() - old) > .000001f;
        p.sprinting = p.sprinting && p.moving;
        if (p.sprinting)
        {
            p.stamina = std::max(0.f, p.stamina - dt * (p.paperDoll ? 16.f : 22.f));
            p.staminaDelay = .35f;
            if (p.stamina == 0)
            {
                p.exhausted = true;
            }
        }
        else if (!dashing && p.staminaDelay <= 0)
        {
            p.stamina = std::min(p.MaxStamina(), p.stamina + dt * (p.paperDoll ? 36.f : 26.f));
        }
        p.dashTime = std::max(0.f, p.dashTime - dt);
        if (dashing)
        {
            p.facing = Direction(p.dashDirection.x, p.dashDirection.z);
        }
        else if (p.attacking)
        {
            p.facing = Direction(p.aim.x, p.aim.z);
        }
        else if (p.moving)
        {
            p.facing = Direction(direction.x, direction.z);
        }
        if (p.moving)
        {
            p.walkTime += dt * (p.sprinting ? (p.paperDoll ? 1.8f : 1.65f) : 1.f);
        }
    }
} // namespace proto
