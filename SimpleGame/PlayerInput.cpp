#include "stdafx.h"
#include "Renderer.h"

using namespace proto;

void Renderer::Pointer(int x, int y)
{
    pointerX = x;
    pointerY = y;
    if (title)
    {
        title->Pointer(x, y, width, height);
        return;
    }
    if (!game)
    {
        return;
    }
    // Invert the orthographic camera's ground-plane projection, including camera easing/zoom.
    float sx = 2.f * x / std::max(1, width) - 1;
    float sy = 1 - 2.f * y / std::max(1, height);
    float a = currentVP.v[0], b = currentVP.v[8], c = currentVP.v[1], d = currentVP.v[9];
    float determinant = a * d - b * c;
    if (std::abs(determinant) < .000001f)
    {
        return;
    }
    sx -= currentVP.v[12];
    sy -= currentVP.v[13];
    V3 point{(sx * d - b * sy) / determinant, 0, (a * sy - sx * c) / determinant};
    V3 aim = point - game->Player().WorldPosition();
    aim.y = 0;
    if (Dot(aim, aim) > .02f)
    {
        game->Player().aim = Unit(aim);
    }
}

void Renderer::AttackButton(bool down)
{
    if (title)
    {
        if (down)
        {
            Click(pointerX, pointerY);
        }
        return;
    }
    auto* c = Campaign();
    if (!c)
    {
        return;
    }
    if (!down)
    {
        c->Player().attacking = false;
        return;
    }
    float x = float(pointerX) * 1600 / std::max(1, width);
    float y = float(pointerY) * 900 / std::max(1, height);
    if (c->questOpen || c->helpOpen || (x >= 1518 && x <= 1578 && y >= 20 && y <= 80) ||
        (x >= 112 && x <= 180 && y >= 792 && y <= 860) || c->inventoryOpen || c->dialogOpen ||
        c->Player().dead || (x < 108 && y > 784) ||
        (x >= 1260 && x <= 1560 && y >= 780 && y <= 858 && !c->Interaction().empty()))
    {
        Click(pointerX, pointerY);
        c->Player().attacking = false;
        return;
    }
    c->Player().attacking = true;
}

void Renderer::SprintButton(bool down)
{
    if (game)
    {
        game->Player().sprintHeld = down;
    }
}

void Renderer::CancelInput()
{
    if (!game)
    {
        return;
    }
    auto& p = game->Player();
    p.attacking = p.sprintHeld = p.dashRequested = false;
}
