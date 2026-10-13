"""Summarize --perf-test captures; synchronized hidden runs are not displayed FPS."""

import argparse
import csv
import json
import math
import statistics
from pathlib import Path


def summary(values):
    ordered = sorted(values)
    return {
        "samples": len(values),
        "median": statistics.median(values),
        "p95": ordered[math.ceil(len(values) * .95) - 1],
        "maximum": ordered[-1],
    }


def analyze(path):
    with path.open(encoding="utf-8-sig", newline="") as source:
        rows = list(csv.DictReader(source))
    if len(rows) != 960:
        raise ValueError(f"Incomplete performance run: {path} ({len(rows)} frames)")
    phases = {}
    for phase in ("town", "travel"):
        selected = [row for row in rows if row["phase"] == phase]
        metrics = {}
        for key in selected[0]:
            if key in ("phase", "frame"):
                continue
            values = [float(row[key]) for row in selected]
            if not all(math.isfinite(value) for value in values):
                raise ValueError(f"Non-finite {key}: {path}")
            metrics[key] = summary(values)
            if key in ("flow_ms", "npc_ms", "monitor_ms", "static_upload_bytes"):
                active = [value for value in values if value > 0]
                metrics[key]["active_samples"] = summary(active) if active else None
        phases[phase] = metrics
    return {
        "source": str(path.resolve()),
        "samples": len(rows),
        "phases": phases,
        "note": (
            "Fixed 60Hz simulation, 60 warmup + 360 town + 600 scripted travel frames; "
            "120m route, full AI, manual projectiles, snapshot each 30 frames. "
            "Total includes explicit GPU completion, not swap, frame pacing or input latency. "
            "GL timer encloses Draw and can include CPU submission gaps; it is not isolated shader time. "
            "Compare the same build configuration, seed, resolution and effects. "
            "Asynchronous chunk completion timing may vary."
        ),
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("captures", type=Path, nargs="+")
    parser.add_argument("--output", type=Path)
    args = parser.parse_args()
    results = [analyze(path) for path in args.captures]
    payload = json.dumps(results, indent=2, ensure_ascii=False)
    if args.output:
        args.output.parent.mkdir(parents=True, exist_ok=True)
        args.output.write_text(payload + "\n", encoding="utf-8")
    for result in results:
        print(Path(result["source"]).name)
        for phase, metrics in result["phases"].items():
            print(f"  {phase}: total median={metrics['total_ms']['median']:.3f}ms "
                  f"p95={metrics['total_ms']['p95']:.3f}ms "
                  f"max={metrics['total_ms']['maximum']:.3f}ms")


if __name__ == "__main__":
    main()
