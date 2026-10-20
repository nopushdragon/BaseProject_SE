"""Blender background exporter. Source .blend files are never saved or modified.

Run through tools/prepare-lowpoly.py. Format is documented in docs/lowpoly-runtime.md.
"""
import bpy
import argparse
import hashlib
import json
import math
from pathlib import Path
import struct
import sys
from array import array
from mathutils import Matrix


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--root", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args(sys.argv[sys.argv.index("--") + 1:])
    root = args.root.resolve()
    manifest_path = max(root.glob("asset_manifest*.json"),
                        key=lambda p: tuple(int(x) for x in json.loads(p.read_text(encoding="utf-8-sig"))["schema_version"].split(".")))
    manifest = json.loads(manifest_path.read_text(encoding="utf-8-sig"))
    if manifest["schema_version"] != "3.0":
        raise ValueError("Unsupported manifest schema; review the current README before upgrading")
    bpy.ops.wm.open_mainfile(filepath=str(root / manifest["primary_file"]))
    base = json.loads((root / manifest["base_and_environment_manifest"]).read_text(encoding="utf-8-sig"))
    equipment = json.loads((root / manifest["equipment_catalog"]).read_text(encoding="utf-8-sig"))
    registry = json.loads((root / "Animation/clip_registry.json").read_text(encoding="utf-8-sig"))
    outfits = json.loads((root / manifest["outfit_presets"]).read_text(encoding="utf-8-sig"))["outfits"]
    assets = base["assets"] + equipment["parts"]
    # Rotation, not reflection: Blender +Z up / -Y forward -> engine +Y up / +Z forward.
    axes = Matrix(((1, 0, 0, 0), (0, 0, 1, 0), (0, -1, 0, 0), (0, 0, 0, 1)))
    inverse_axes = axes.inverted()
    scene = bpy.data.scenes.new("RUNTIME_EXPORT")
    bpy.context.window.scene = scene
    sources = {}
    rigs = {}
    for spec in assets:
        ident = spec.get("asset_index", spec.get("part_index"))
        collection = bpy.data.collections[spec.get("asset_collection", spec.get("collection"))]
        candidates = [o for o in collection.all_objects if o.type == "MESH" and
                      (o.name == spec["name"] or o.get("asset_index") == ident or o.get("part_index") == ident)]
        if len(candidates) != 1:
            raise ValueError(f"Ambiguous original mesh: {ident}: {[o.name for o in candidates]}")
        obj = candidates[0]
        sources[ident] = obj
        rig = next((m.object for m in obj.modifiers if m.type == "ARMATURE"), None)
        if rig:
            key = 1 if ident < 20000 else ident
            rigs.setdefault(key, rig)
        for item in (obj, rig):
            if item and item.name not in scene.objects:
                scene.collection.objects.link(item)
    for obj in scene.objects:
        obj.hide_viewport = False
        obj.hide_set(False)
        if obj.type == "ARMATURE":
            obj.animation_data_clear()
            for bone in obj.pose.bones:
                bone.matrix_basis.identity()
    bones = {key: list(rig.data.bones) for key, rig in rigs.items()}
    indices = {key: {bone.name: n for n, bone in enumerate(value)} for key, value in bones.items()}
    vertices = array("f")
    matrices = array("f", [1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1])
    models = []
    for spec in assets:
        ident = spec.get("asset_index", spec.get("part_index"))
        obj = sources[ident]
        mesh = obj.data
        mesh.calc_loop_triangles()
        rig = next((m.object for m in obj.modifiers if m.type == "ARMATURE"), None)
        key = (1 if ident < 20000 else ident) if rig else 0
        groups = {g.index: indices[key].get(g.name) for g in obj.vertex_groups} if rig else {}
        uv = mesh.uv_layers.active
        image = next((n.image for n in obj.active_material.node_tree.nodes
                      if n.type == "TEX_IMAGE" and n.image), None)
        if not image or not uv:
            raise ValueError(f"Missing palette/UV: {obj.name}")
        pixels = list(image.pixels)
        width, height = image.size
        shapes = mesh.shape_keys
        offset = len(vertices) // 28
        bounds = [math.inf] * 3 + [-math.inf] * 3
        for tri in mesh.loop_triangles:
            normal = axes.to_3x3() @ tri.normal
            for vi, li in zip(tri.vertices, tri.loops):
                vertex = mesh.vertices[vi]
                p = axes @ vertex.co
                for n in range(3):
                    bounds[n] = min(bounds[n], p[n])
                    bounds[n + 3] = max(bounds[n + 3], p[n])
                influences = [(groups[g.group], g.weight) for g in vertex.groups
                              if groups.get(g.group) is not None and g.weight > 0] if rig else [(0, 1)]
                influences.sort(key=lambda x: -x[1])
                if len(influences) > 4 or not influences:
                    raise ValueError(f"Invalid skin: {ident}/{vi}")
                total = sum(w for _, w in influences)
                joints = [float(b) for b, _ in influences] + [0.] * (4 - len(influences))
                weights = [w / total for _, w in influences] + [0.] * (4 - len(influences))
                u, v = uv.data[li].uv
                pixel = (min(height - 1, max(0, int(v * height))) * width +
                         min(width - 1, max(0, int(u * width)))) * 4
                color = pixels[pixel:pixel + 3]
                deltas = []
                for shape in ("ANIM_SWAY_A", "ANIM_SWAY_B"):
                    delta = axes.to_3x3() @ (shapes.key_blocks[shape].data[vi].co - vertex.co) if shapes and shape in shapes.key_blocks else (0, 0, 0)
                    deltas += [*delta, 0]
                vertices.extend([*p, float(tri.polygon_index), *normal, 0, *color, 0,
                                 *weights, *joints, *deltas])
        models.append(dict(id=ident, name=spec["label_ko"], rig=key, start=offset,
                           count=len(vertices) // 28 - offset, faces=len(mesh.polygons),
                           bounds=bounds, hidden=spec.get("hide_body_face_ids", []),
                           show_hair=spec.get("hat_type", "") == "circlet", spec=spec))
    clips = []
    for spec in registry["clips"]:
        category = spec["category"]
        target = 1 if category == "human" else spec["asset_index"]
        rig = rigs.get(target)
        owner = sources[target].data.shape_keys if category == "environment" else rig
        owner.animation_data_create()
        owner.animation_data.action = bpy.data.actions[spec["name"]]
        action = owner.animation_data.action
        if action.slots:
            owner.animation_data.action_slot = action.slots[0]
        frames = spec["duration_frames"] + (0 if spec["loop"] else 1)
        offset = len(matrices) // 4
        morphs = []
        for frame in range(1, frames + 1):
            scene.frame_set(frame)
            if category == "environment":
                morphs.extend([owner.key_blocks[n].value for n in spec["shape_keys"]])
            else:
                for bone in bones[target]:
                    skin = axes @ rig.pose.bones[bone.name].matrix @ bone.matrix_local.inverted() @ inverse_axes
                    matrices.extend(skin[row][col] for col in range(4) for row in range(4))
        owner.animation_data_clear()
        if rig:
            for bone in rig.pose.bones:
                bone.matrix_basis.identity()
        clips.append(dict(id=spec["clip_id"], name=spec["name"], target=target,
                          duration=spec["duration_frames"] / spec["fps"], fps=spec["fps"],
                          loop=spec["loop"], frames=frames, bones=len(bones[target]) if rig else 0,
                          offset=offset, events=spec.get("events", []), morphs=morphs))
    args.output.parent.mkdir(parents=True, exist_ok=True)
    temporary = args.output.with_suffix(".tmp")
    with temporary.open("wb") as out:
        def ints(*values):
            out.write(struct.pack("<" + "I" * len(values), *values))
        def floats(*values):
            out.write(struct.pack("<" + "f" * len(values), *values))
        def string(value):
            data = value.encode("utf-8"); ints(len(data)); out.write(data)
        out.write(b"LLPOLY01")
        ints(1, len(models), len(clips), len(vertices), len(matrices), len(outfits))
        for m in models:
            ints(m["id"], m["rig"], m["start"], m["count"], m["faces"], int(m["show_hair"]))
            string(m["name"]); floats(*m["bounds"])
            ints(len(m["hidden"]), *m["hidden"])
        for c in clips:
            ints(c["id"], c["target"], c["frames"], c["bones"], c["offset"], int(c["loop"]))
            string(c["name"]); floats(c["duration"], c["fps"])
            ints(len(c["events"]))
            for event in c["events"]:
                string(event["name"]); floats((event["frame"] - 1) / c["fps"])
            ints(len(c["morphs"])); floats(*c["morphs"])
        for o in outfits:
            ints(o["set_id"], o.get("region_index", 99), 1 if o["body_variant"] == "M" else 2,
                 o.get("upper", 0), o.get("lower", 0), o.get("headwear", 0), o.get("hair", 0),
                 o.get("weapon_R", 0), o.get("weapon_L", 0))
            string(o.get("job", "")); string(o.get("personality", "")); string(o["label_ko"])
        vertices.tofile(out); matrices.tofile(out)
    temporary.replace(args.output)
    report = {"models": len(models), "clips": len(clips), "vertices": len(vertices) // 28,
              "vertex_bytes": len(vertices) * 4, "bone_bytes": len(matrices) * 4,
              "sha256": hashlib.sha256(args.output.read_bytes()).hexdigest(),
              "models_index": [{k: v for k, v in m.items() if k != "spec"} for m in models]}
    args.output.with_suffix(".json").write_text(json.dumps(report, ensure_ascii=False, indent=2), encoding="utf-8")
    print("LOWPOLY EXPORT PASS", len(models), len(clips), args.output)


main()
