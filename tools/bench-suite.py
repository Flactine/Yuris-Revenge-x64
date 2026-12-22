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


def matrix(selected, rounds):
    for iteration in range(rounds):
        presets = ("full", "off") if iteration % 2 else ("off", "full")
        for key, scene, count, frames, floor in CASES:
            if selected and key not in selected:
                continue
            for quality in presets:
                yield dict(case=key, scene=scene, count=count, frames=frames, min_fps=floor,
                           quality=quality, round=iteration+1, width=1920, height=1080)


def prepare(folder, cases):
    for case in cases:
        directory = folder / f"{case['case']}-{case['quality']}"
        if case["round"] > 1:
            continue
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
    return row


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
        directory = folder / f"run-{case['round']}-{key}-{case['quality']}"
        directory.mkdir()
        cmd = [sys.executable, "-B", str(DRIVER), "--game", str(args.game), "--exe", str(args.exe),
               "--gpu", args.gpu, "--output", str(directory)]
        for param in ("scene", "count", "frames", "min_fps", "quality", "width", "height"):
            cmd.extend(["--"+param.replace("_", "-"), str(case[param])])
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
    parser.add_argument("--gpu", choices=("high-performance", "power-saving"), default="high-performance")
    parser.add_argument("--expect-gpu")
    args = parser.parse_args()
    if args.run and not args.game:
        parser.error("--run requires --game")
    cases = list(matrix(args.cases, args.rounds))
    folder = args.output.resolve() / (time.strftime("%Y%m%d-%H%M%S") + ("-run" if args.run else "-prepared"))
    folder.mkdir(parents=True)
    prepare(folder, cases)
    print(f"Prepared {len(cases)} cases in {folder}", flush=True)
    if args.run:
        run(args, folder, cases)


if __name__ == "__main__":
    main()
