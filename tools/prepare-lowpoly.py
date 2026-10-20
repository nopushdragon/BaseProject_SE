"""Incrementally compile README/registry/Blender sources into the executable asset pack."""
import argparse
import hashlib
import json
import subprocess
import sys
import os
import shutil
from pathlib import Path


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--blender", type=Path, default=Path(os.environ.get("BLENDER_EXE") or shutil.which("blender") or "D:/blender/blender.exe"))
    parser.add_argument("--force", action="store_true")
    args = parser.parse_args()
    repo = Path(__file__).resolve().parents[1]
    root = repo / "Art/LowPoly"
    output = repo / "SimpleGame/Assets/LowPoly/world.llmodel"
    stamp = output.with_suffix(".sources.json")
    manifests = list(root.glob("asset_manifest*.json"))
    latest = max(manifests, key=lambda p: tuple(map(int, json.loads(p.read_text(encoding="utf-8-sig"))["schema_version"].split("."))))
    manifest = json.loads(latest.read_text(encoding="utf-8-sig"))
    primary = (root / manifest["primary_file"]).resolve()
    if not primary.is_relative_to(root.resolve()):
        raise ValueError("Primary blend must remain inside Art/LowPoly")
    files = sorted(set([primary, repo / "tools/export-lowpoly.py", repo / "tools/sync-lowpoly-items.py", repo / "tools/render-lowpoly-icons.py"] +
                       list(root.rglob("*.json")) + list(root.rglob("README.md"))))
    signatures = {}
    for path in files:
        source = path.read_bytes()
        if path.suffix.lower() in {".py", ".json", ".md"}:
            source = source.replace(b"\r\n", b"\n")
        signatures[path.relative_to(repo).as_posix()] = hashlib.sha256(source).hexdigest()
    if not args.force and output.exists() and stamp.exists():
        prior = json.loads(stamp.read_text(encoding="utf-8"))
        if prior.get("sources") == signatures and prior.get("pack") == hashlib.sha256(output.read_bytes()).hexdigest():
            if not (repo / "SimpleGame/Assets/lowpoly-equipment-icons.png").exists():
                subprocess.run([sys.executable, "-X", "utf8", str(repo / "tools/render-lowpoly-icons.py")], check=True)
            print("LOWPOLY CACHE HIT: README, registries, source blend and exporter unchanged")
            return
    subprocess.run([str(args.blender), "--background", "--factory-startup", "--python-exit-code", "1",
                    "--python", str(repo / "tools/export-lowpoly.py"), "--", "--root", str(root),
                    "--output", str(output)], check=True)
    subprocess.run([sys.executable, "-X", "utf8", str(repo / "tools/sync-lowpoly-items.py")], check=True)
    subprocess.run([sys.executable, "-X", "utf8", str(repo / "tools/render-lowpoly-icons.py")], check=True)
    stamp.write_text(json.dumps({"sources": signatures, "pack": hashlib.sha256(output.read_bytes()).hexdigest()},
                               indent=2) + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()
