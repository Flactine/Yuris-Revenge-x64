# SPDX-License-Identifier: GPL-3.0-or-later
"""Prepare the offline stock YR matrix. Only --run launches games."""
import argparse
import csv
import hashlib
import json
from pathlib import Path
import runpy
import subprocess
import sys
import time
from types import SimpleNamespace

DRIVER = Path(__file__).resolve().with_name("bench-zep.py")
bench = runpy.run_path(str(DRIVER))
# ID, scenario, cohort or slot count, measured frames, four-second safety floor.
CASES = (("S1", "base", 16, 1200, 10),
         ("S2", "combat", 100, 512, 10),
         ("S3", "skirmish", 8, 1200, 10),
         ("S4", "naval", 72, 900, 10),
         ("S5", "zep", 1000, 180, 5))


COLOR_ORDER = ("rgb565", "rgb888", "rgb888", "rgb565")


def matrix(selected, rounds, compare_colors=False, only_quality=None):
    for iteration in range(rounds):
        presets = ("full", "off") if iteration % 2 else ("off", "full")
        for key, scene, count, frames, floor in CASES:
            if selected and key not in selected:
                continue
            for quality in presets:
                if only_quality and quality != only_quality:
                    continue
                case = dict(case=key, scene=scene, count=count, frames=frames, min_fps=floor,
                            quality=quality, round=iteration+1, width=1920, height=1080)
                if compare_colors:
                    for sample, color in enumerate(COLOR_ORDER, 1):
                        yield dict(case, sample=sample, color=color)
                else:
                    yield case


def prepare(folder, cases):
    prepared = set()
    for case in cases:
        suffix = f"-{case['color']}" if "color" in case else ""
        directory = folder / f"{case['case']}-{case['quality']}{suffix}"
        if directory in prepared:
            continue
        prepared.add(directory)
        directory.mkdir()
        bench["write_scene"](SimpleNamespace(**case), directory)
    (folder / "plan.json").write_text(json.dumps(cases, indent=2), encoding="ascii")


def result_row(case, summary):
    display = (summary.get("overall") or {}).get("display") or {}
    row = dict(case=case["case"], round=case["round"], quality=case["quality"],
               gpu=summary.get("process", {}).get("gpu", ""), status=summary["status"],
               fps=display.get("fps"), low=display.get("slowest_1pct_rate"),
               p99_ms=display.get("p99_ms"), over_50ms_pct=display.get("over_50ms_pct"))
    if row["status"] == "finished":
        if not row["gpu"] or None in row.values():
            row["status"] = "incomplete"
        elif case["case"] == "S5":
            row["status"] = "stress-only"
        else:
            ok = row["fps"] >= 58 and row["low"] >= 45 and row["p99_ms"] <= 25 and row["over_50ms_pct"] <= .1
            row["status"] = "within-target" if ok else "below-target"
    if "color" in case:
        actual = summary.get("color") or {}
        vxl = summary.get("vxl") or {}
        gpu = vxl.get("gpu") or {}
        means = vxl.get("mean_per_tick") or {}
        stages = summary.get("stages", {})
        first = (summary.get("presentation") or {}).get("first") or {}
        exchange = summary.get("exchange") or {}
        firing = exchange.get("display") or {}
        row.update(sample=case["sample"], color=case["color"], coverage=actual.get("status"),
                   scene=actual.get("scene"), high=actual.get("high"), software=actual.get("software"),
                   high_pct=actual.get("high_pct"), table_upload_bytes=actual.get("table_upload_bytes"),
                   planes_peak_bytes=actual.get("planes_peak_bytes"),
                   video_local_samples=actual.get("video_local_samples"),
                   video_local_peak_bytes=actual.get("video_local_peak_bytes"),
                   video_shared_samples=actual.get("video_shared_samples"),
                   video_shared_peak_bytes=actual.get("video_shared_peak_bytes"),
                   first_tick_ms=summary.get("first_tick_ms"), first_gap_ms=first.get("gap_ms"),
                   first_present_ms=first.get("present_call_ms"),
                   exchange_fps=firing.get("fps"), exchange_low=firing.get("slowest_1pct_rate"),
                   exchange_gpu_scene_ms=(exchange.get("gpu") or {}).get("scene_ms"),
                   p50_ms=display.get("p50_ms"), p95_ms=display.get("p95_ms"),
                   cpu_ms=stages.get("work_thread_cpu", {}).get("mean_ms"),
                   gpu_samples=gpu.get("samples"), gpu_scene_ms=gpu.get("scene_ms"),
                   gpu_projection_ms=gpu.get("projection_ms"), gpu_raster_ms=gpu.get("raster_ms"),
                   gpu_terrain_ms=gpu.get("terrain_ms"), gpu_hud_ms=gpu.get("hud_ms"),
                   gpu_composite_ms=gpu.get("composite_ms"), gpu_smaa_ms=gpu.get("smaa_ms"),
                   terrain_draws=means.get("terrain_draws"), terrain_replays=means.get("terrain_replays"),
                   hud_dispatch=means.get("hud_dispatch"))
        if summary["status"] == "finished" and (
                actual.get("requested") != case["color"] or actual.get("status") != "complete" or
                not actual.get("scene") or actual.get("software") != 0 or
                actual.get("high") != (actual["scene"] if case["color"] == "rgb888" else 0) or
                row["gpu_scene_ms"] is None):
            row["status"] = "incomplete"
    return row


def comparisons(rows):
    # Keep each ABBA block independent. Partial/invalid runs must never
    # contribute an apparent performance gain by falling back to RGB565.
    for start in range(0, len(rows), 4):
        group = rows[start:start+4]
        if (tuple(row["color"] for row in group) != COLOR_ORDER or
                any(row["status"] not in ("within-target", "below-target", "stress-only") for row in group) or
                len({(row["case"], row["quality"], row["round"], row["gpu"]) for row in group}) != 1):
            continue
        entry = {key: group[0][key] for key in ("case", "quality", "round", "gpu")}
        within_spread = []
        for key in ("fps", "low", "p50_ms", "p95_ms", "p99_ms", "first_tick_ms", "first_gap_ms",
                    "first_present_ms", "exchange_fps", "exchange_low", "exchange_gpu_scene_ms",
                    "cpu_ms", "gpu_scene_ms",
                    "gpu_projection_ms", "gpu_raster_ms", "gpu_terrain_ms", "gpu_hud_ms",
                    "gpu_composite_ms", "gpu_smaa_ms", "terrain_draws", "terrain_replays",
                    "hud_dispatch", "table_upload_bytes", "planes_peak_bytes",
                    "video_local_peak_bytes", "video_shared_peak_bytes"):
            if any(row.get(key) is None for row in group):
                continue
            a, b, c, d = [row[key] for row in group]
            old, new = (a + d) / 2, (b + c) / 2
            entry[key] = dict(rgb565=round(old, 4), rgb888=round(new, 4),
                              delta=round(new-old, 4), baseline_spread=round(abs(a-d), 4),
                              rgb888_spread=round(abs(b-c), 4))
            # Two runs per mode describe the observed range, not a confidence
            # interval. Flag differences that are no larger than repeat noise.
            spread = max(entry[key]["baseline_spread"], entry[key]["rgb888_spread"])
            if spread and abs(entry[key]["delta"]) <= spread:
                within_spread.append(key)
        entry["within_spread"] = within_spread
        yield entry


def run(args, folder, cases):
    binary = args.exe.read_bytes()
    digest = hashlib.sha256(binary).hexdigest()
    receipt = Path(str(args.exe) + ".verified.sha256")
    if b"flying_zeps" not in binary or digest != receipt.read_text().strip().lower():
        raise SystemExit("Missing current verified benchmark driver")
    if not (args.game / "ra2md.mix").is_file():
        raise SystemExit("Expected original YR data")
    rows, previous, mismatches = [], {}, set()
    for case in cases:
        key = case["case"]
        suffix = f"-{case['sample']}-{case['color']}" if "color" in case else ""
        directory = folder / f"run-{case['round']}-{key}-{case['quality']}{suffix}"
        directory.mkdir()
        cmd = [sys.executable, "-B", str(DRIVER), "--game", str(args.game), "--exe", str(args.exe),
               "--gpu", args.gpu, "--output", str(directory)]
        for param in ("scene", "count", "frames", "min_fps", "quality", "width", "height"):
            cmd.extend(["--"+param.replace("_", "-"), str(case[param])])
        if "color" in case:
            cmd.extend(["--color", case["color"]])
        if args.expect_gpu:
            cmd.extend(["--expect-gpu", args.expect_gpu])
        print(directory.name, flush=True)
        with (directory / "run.log").open("w") as log:
            result = subprocess.run(cmd, stdout=log, stderr=subprocess.STDOUT)
        path = next(directory.glob("*/summary.json"), None)
        summary = json.loads(path.read_text()) if path else {"status": "no summary"}
        if result.returncode and summary["status"] == "finished":
            summary["status"] = "driver error"
        row = result_row(case, summary)
        rows.append(row)
        if summary["status"] == "finished":
            fingerprint = (row["gpu"], summary["exe_sha256"], summary["checkpoints"])
            if summary["exe_sha256"] != digest or previous.setdefault(key, fingerprint) != fingerprint:
                mismatches.add(key)
            if key in mismatches:
                for other in rows:
                    if other["case"] == key and other["status"] in ("within-target", "below-target", "stress-only"):
                        other["status"] = "not-comparable"
        with (folder / "results.csv").open("w", newline="", encoding="utf-8-sig") as file:
            writer = csv.DictWriter(file, fieldnames=row.keys())
            writer.writeheader()
            writer.writerows(rows)
        if "color" in case:
            (folder / "comparisons.json").write_text(json.dumps(list(comparisons(rows)), indent=2), encoding="ascii")
        print(row["status"], flush=True)
        if summary["status"] not in ("finished", "FPS limit") or row["status"] == "incomplete":
            raise SystemExit(f"Stopped after invalid run. See {directory}")


def main():
    root = DRIVER.parents[1] / "build/standard-bench"
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--run", action="store_true")
    parser.add_argument("--exe", type=Path, default=root / "driver/gamemd_x64.exe")
    parser.add_argument("--game", type=Path)
    parser.add_argument("--output", type=Path, default=root / "suites")
    parser.add_argument("--rounds", type=int, choices=range(1, 6), default=1)
    parser.add_argument("--cases", nargs="+", choices=[c[0] for c in CASES])
    parser.add_argument("--quality", choices=("full", "off"), help="restrict the matrix to one preset")
    parser.add_argument("--compare-colors", action="store_true",
                        help="compare RGB565, RGB888, RGB888, RGB565 for each scene and preset")
    parser.add_argument("--gpu", choices=("high-performance", "power-saving"), default="high-performance")
    parser.add_argument("--expect-gpu")
    args = parser.parse_args()
    if args.run and not args.game:
        parser.error("--run requires --game")
    cases = list(matrix(args.cases, args.rounds, args.compare_colors, args.quality))
    folder = args.output.resolve() / (time.strftime("%Y%m%d-%H%M%S") + ("-run" if args.run else "-prepared"))
    folder.mkdir(parents=True)
    prepare(folder, cases)
    print(f"Prepared {len(cases)} cases in {folder}", flush=True)
    if args.run:
        run(args, folder, cases)


if __name__ == "__main__":
    main()
