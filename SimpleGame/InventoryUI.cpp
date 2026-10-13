#include "stdafx.h"
#include "Renderer.h"

using namespace proto;

void Renderer::InventoryOverlay()
{
    auto& world = *Campaign();
    const auto& p = world.Player();
    auto& draw = *ui;
    draw.Fill(0, 0, 1600, 900, {.02f, .03f, .03f}, .65f);
    draw.Panel(280, 124, 1040, 650);
    draw.Text(324, 157, 460, 52, L"여행자의 소지품", 29);
    draw.Widget(9, 1260, 145, 35, 35);
    draw.Text(1030, 166, 205, 35, std::to_wstring(p.inventory.Count()) + L" / 32", 19);
    draw.Text(329, 206, 280, 30, L"장비 · 선택하면 해제", 18);
    for (int slot = 0; slot < 4; ++slot)
    {
        float y = 240.f + slot * 78;
        draw.Widget(1, 329, y, 65, 65);
        int id = p.inventory.equipped[slot];
        if (id)
        {
            draw.ItemIcon(id, 335, y + 6, 53);
        }
        else
        {
            draw.Widget(12 + slot, 341, y + 12, 41, 41);
        }
        draw.Text(410, y + 4, 220, 26, SlotName(EquipmentSlot(slot)), 17, {.65f, .62f, .5f});
        draw.Text(410, y + 30, 232, 32, id ? ItemDatabase::Get().Find(id)->name : L"미착용", 19);
    }
    for (int i = 0; i < Inventory::Capacity; ++i)
    {
        float x = 690.f + (i % 8) * 72, y = 240.f + (i / 8) * 72;
        draw.Widget(i == world.selectedItem ? 2 : 1, x, y, 64, 64);
        draw.ItemIcon(p.inventory.bag[i], x + 7, y + 7, 50);
    }
    draw.Text(330,
              574,
              290,
              38,
              L"공격 " + std::to_wstring(int(p.Damage())) + L"  방어 " +
                  std::to_wstring(int(p.Armor())),
              20);
    draw.Text(330,
              613,
              315,
              38,
              L"체력 " + std::to_wstring(int(p.MaxHp())) + L"  기력 " +
                  std::to_wstring(int(p.MaxStamina())),
              20);
    int selected = world.selectedItem >= 0 && world.selectedItem < Inventory::Capacity
                       ? p.inventory.bag[world.selectedItem]
                       : 0;
    if (const auto* item = ItemDatabase::Get().Find(selected))
    {
        draw.Text(
            696, 550, 540, 35, item->name + L" · " + SlotName(item->slot), 23, {.94f, .79f, .45f});
        draw.Text(696, 587, 540, 35, item->description, 18);
        draw.Text(696,
                  621,
                  540,
                  30,
                  L"공격 +" + std::to_wstring(int(item->damage)) + L"  방어 +" +
                      std::to_wstring(int(item->armor)) + L"  체력 +" +
                      std::to_wstring(int(item->health)) + L"  기력 +" +
                      std::to_wstring(int(item->stamina)),
                  16);
        draw.Widget(3, 1060, 655, 190, 66);
        draw.Text(1117, 674, 110, 35, L"장착", 22);
        draw.Widget(3, 842, 655, 195, 66);
        draw.Text(883, 674, 150, 35, L"내려놓기", 20);
    }
    draw.Text(330, 730, 905, 30, world.inventoryNotice, 17, {.76f, .72f, .55f});
}
