"""Offline orthographic thumbnails of the actual cached meshes (stdlib, no GPU/readback)."""
import csv
import json
import math
import struct
import zlib
from array import array
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
ASSETS = ROOT / "SimpleGame/Assets"
SIZE, COLUMNS = 64, 16


def main():
    report = json.loads((ASSETS / "LowPoly/world.json").read_text(encoding="utf-8"))
    blob = (ASSETS / "LowPoly/world.llmodel").read_bytes()
    start = len(blob) - report["vertex_bytes"] - report["bone_bytes"]
    vertices = array("f")
    vertices.frombytes(blob[start:start + report["vertex_bytes"]])
    with (ASSETS / "equipment-models.csv").open(encoding="utf-8") as source:
        items = list(csv.DictReader(source))
    width = SIZE * COLUMNS
    height = SIZE * math.ceil(max(int(i["item"]) for i in items) / COLUMNS)
    image = bytearray(width * height * 4)
    models = {m["id"]: m for m in report["models_index"]}
    for item in items:
        model = models[int(item["model"])]
        points = []
        for i in range(model["start"], model["start"] + model["count"]):
            v = vertices[i * 28:(i + 1) * 28]
            # Three-quarter, nearly eye-level product view.
            x, z = .94 * v[0] - .342 * v[2], .342 * v[0] + .94 * v[2]
            points.append((x, .98 * v[1] - .199 * z, .199 * v[1] + .98 * z, v))
        xmin, xmax = min(p[0] for p in points), max(p[0] for p in points)
        ymin, ymax = min(p[1] for p in points), max(p[1] for p in points)
        scale = 54 / max(xmax - xmin, ymax - ymin, .01)
        transformed = [((p[0] - (xmin + xmax) / 2) * scale + 32,
                        32 - (p[1] - (ymin + ymax) / 2) * scale, p[2], p[3]) for p in points]
        depth = [-math.inf] * (SIZE * SIZE)
        ox = (int(item["item"]) - 1) % COLUMNS * SIZE
        oy = (int(item["item"]) - 1) // COLUMNS * SIZE
        for i in range(0, len(points), 3):
            a, b, c = transformed[i:i + 3]
            denominator = (b[1] - c[1]) * (a[0] - c[0]) + (c[0] - b[0]) * (a[1] - c[1])
            if abs(denominator) < 1e-5:
                continue
            v = a[3]
            shade = .72 + .28 * max(0, -.4 * v[4] + .7 * v[5] + .5 * v[6])
            color = bytes([min(255, round(max(0, v[j]) * shade * 255)) for j in (8, 9, 10)] + [255])
            for y in range(max(0, int(min(a[1], b[1], c[1]))), min(SIZE, math.ceil(max(a[1], b[1], c[1])))):
                for x in range(max(0, int(min(a[0], b[0], c[0]))), min(SIZE, math.ceil(max(a[0], b[0], c[0])))):
                    u = ((b[1] - c[1]) * (x + .5 - c[0]) + (c[0] - b[0]) * (y + .5 - c[1])) / denominator
                    w = ((c[1] - a[1]) * (x + .5 - c[0]) + (a[0] - c[0]) * (y + .5 - c[1])) / denominator
                    if min(u, w, 1 - u - w) < 0:
                        continue
                    z = u * a[2] + w * b[2] + (1 - u - w) * c[2]
                    if z > depth[y * SIZE + x]:
                        depth[y * SIZE + x] = z
                        target = ((oy + y) * width + ox + x) * 4
                        image[target:target + 4] = color
    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))
    raw = b"".join(b"\0" + image[y * width * 4:(y + 1) * width * 4] for y in range(height))
    png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0))
    png += chunk(b"IDAT", zlib.compress(raw)) + chunk(b"IEND", b"")
    (ASSETS / "lowpoly-equipment-icons.png").write_bytes(png)
    print(f"[LOWPOLY_ICONS] models={len(items)} atlas={width}x{height}")


if __name__ == "__main__":
    main()
