"""Summarize renderer CSV captures using Python's standard library only."""
import argparse
import csv
import json
import math
from pathlib import Path
from statistics import mean, median


def percentile(values, fraction):
    ordered = sorted(values)
    return ordered[max(0, math.ceil(len(ordered) * fraction) - 1)]


def analyze(path):
    with path.open(encoding="utf-8", newline="") as stream:
        rows = []
        skipped = 0
        for row in csv.DictReader(stream):
            try:
                parsed = {key: float(value) for key, value in row.items()}
                if not all(math.isfinite(value) for value in parsed.values()):
                    raise ValueError("Non-finite sample")
                rows.append(parsed)
            except (ValueError, TypeError):
                # A running process may leave its final row incomplete until the next flush.
                skipped += 1
    if not rows:
        raise ValueError(f"No complete samples: {path}")
    metrics = {}
    for key in ("draw_calls", "ui_calls", "prepare_cpu_ms", "render_cpu_ms", "instance_upload_bytes",
                "static_upload_bytes", "source_mesh_bytes", "static_batch_bytes", "ai_tick_cpu_ms", "ai_candidate_tests", "update_cpu_ms", "stream_cpu_ms",
                "navigation_cpu_ms", "projectile_cpu_ms", "enemy_cpu_ms", "resident_cpu_ms",
                "static_prepare_cpu_ms", "instance_prepare_cpu_ms", "ui_cpu_ms", "monitor_cpu_ms",
                "previous_present_ms", "previous_swap_ms", "static_gpu_copy_bytes",
                "static_reserved_bytes", "static_subdraws"):
        if key in rows[0]:
            values = [row[key] for row in rows]
            metrics[key] = dict(mean=mean(values), median=median(values),
                                p95=percentile(values, .95), maximum=max(values))
    rebuilt = [row for row in rows if row["static_upload_bytes"] > 0]
    warm = [row for row in rows if row["static_upload_bytes"] == 0]
    return dict(source=str(path.resolve()), samples=len(rows), skipped_rows=skipped,
                rebuild_frames=len(rebuilt), metrics=metrics,
                warm_prepare_median_ms=median([row["prepare_cpu_ms"] for row in warm]) if warm else None,
                rebuild_prepare_median_ms=median([row["prepare_cpu_ms"] for row in rebuilt]) if rebuilt else None,
                note="CPU submission times are not GPU times or presentation FPS. Compare identical modes, seeds and routes.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("captures", type=Path, nargs="+")
    parser.add_argument("--output", type=Path, help="Append one JSON object per capture (JSONL).")
    args = parser.parse_args()
    for capture in args.captures:
        result = analyze(capture)
        print(json.dumps(result, indent=2, ensure_ascii=False))
        if args.output:
            args.output.parent.mkdir(parents=True, exist_ok=True)
            with args.output.open("a", encoding="utf-8") as output:
                output.write(json.dumps(result, ensure_ascii=False) + "\n")


if __name__ == "__main__":
    main()
