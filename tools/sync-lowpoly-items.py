"""Synchronize authored model identities; keep all existing save-game item IDs."""
import csv
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
ASSETS = ROOT / "SimpleGame/Assets"


def main():
    catalog = json.loads((ROOT / "Art/LowPoly/Equipment/equipment_catalog.json").read_text(encoding="utf-8"))
    registry = json.loads((ROOT / "Art/LowPoly/Animation/clip_registry.json").read_text(encoding="utf-8"))
    table = ASSETS / "items.csv"
    with table.open(encoding="utf-8-sig", newline="") as stream:
        items = list(csv.DictReader(stream))
    bindings_path = ASSETS / "equipment-models.csv"
    bindings = {}
    if bindings_path.exists():
        with bindings_path.open(encoding="utf-8", newline="") as stream:
            bindings = {int(x["model"]): int(x["item"]) for x in csv.DictReader(stream)}
    model_index = {m["id"]: m for m in json.loads((ASSETS / "LowPoly/world.json").read_text(encoding="utf-8"))["models_index"]}
    rows = []
    for part in sorted(catalog["parts"], key=lambda x: x["part_index"]):
        if part["category"] not in ("combat", "weapon") or part["slot"] == 6:
            continue
        model = part["part_index"]
        slot = {2: 1, 3: 2, 4: 3, 5: 0}[part["slot"]]
        tier = part["tier"]
        item_id = part.get("existing_item_id", bindings.get(model, len(items) + 1))
        if item_id > len(items):
            assert item_id == len(items) + 1
            base = dict(items[tier * 4 + slot])
            base["id"] = str(item_id)
            items.append(base)
        item = items[item_id - 1]
        assert int(item["slot"]) == slot
        item["name"] = part["label_ko"]
        item["description"] = part["label_ko"] + " · " + ("손에 드는 무기" if slot == 0 else "공통 골격 장비")
        family = part.get("weapon_family", "NONE")
        clip = registry["weapon_actions"].get(family, "HUM_idle")
        reach, speed, arc, duration = {
            "BOW": (13, 18, 0, 1.1), "CROSSBOW": (15, 24, 0, 1.25),
            "SWORD": (1.8, 0, .35, .8), "AXE": (1.7, 0, .45, 1.15),
            "MACE": (1.5, 0, .55, 1.1), "SPEAR": (2.6, 0, .88, .9),
            "DAGGER": (1.25, 0, .8, .55), "STAFF": (11, 10, 0, 1.2),
            "NONE": (0, 0, 0, 0),
        }[family]
        if slot == 0 and speed == 0:
            bounds = model_index[model]["bounds"]
            length = max(bounds[j + 3] - bounds[j] for j in range(3))
            reach = round(min(3.5, max(1.0, .85 + length)), 3)
        rows.append([item_id, model, family, clip, reach, speed, arc, duration])
    # Existing IDs are never renumbered when new authored assets arrive.
    with table.open("w", encoding="utf-8", newline="") as stream:
        writer = csv.DictWriter(stream, fieldnames=list(items[0]))
        writer.writeheader()
        writer.writerows(items)
    with bindings_path.open("w", encoding="utf-8", newline="") as stream:
        writer = csv.writer(stream)
        writer.writerow(["item", "model", "family", "clip", "range", "projectile_speed", "arc_cos", "duration"])
        writer.writerows(sorted(rows))
    loot_path = ASSETS / "loot-tables.csv"
    with loot_path.open(encoding="utf-8", newline="") as stream:
        drops = list(csv.DictReader(stream))
    known = {(int(d["region"]), int(d["item"])) for d in drops}
    for region in range(7):
        tier = min(3, region // 2)
        for item in items:
            if int(item["tier"]) == tier and (region, int(item["id"])) not in known:
                drops.append(dict(region=region, item=item["id"], weight=3 if int(item["slot"]) == 0 else 2))
    with loot_path.open("w", encoding="utf-8", newline="") as stream:
        writer = csv.DictWriter(stream, fieldnames=["region", "item", "weight"])
        writer.writeheader()
        writer.writerows(drops)
    print(f"[LOWPOLY_ITEMS] items={len(items)} model_bindings={len(rows)} preserved_ids=1..16")


if __name__ == "__main__":
    main()
