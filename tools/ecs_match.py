# SPDX-License-Identifier: GPL-3.0-or-later
"""Compare real x64 shield ticks on private, deterministic S0 matches."""
import argparse
import copy
import csv
import json
import os
from pathlib import Path
import shutil
import statistics
import tempfile

import yrpp_s0 as s0


def scenario(source, infantry, combat):
    data = source.read_bytes()
    if s0.digest(source) != "ed03104cb8ac77edecd0c59b5bd08e6bef1b952111932e332aa9c53a36b35b00":
        raise ValueError("expected the S0 aitest.yrm")
    # Keep recovery active past warmup. Concentrate timers at map creation.
    rules = s0.RULES.replace("Strength=100\n", "Strength=1000\n")
    if infantry:
        rules += "\n[Infantry]\n"
        for i in range(infantry):
            # Infantry lookup uses HouseClass::IniName. Both AI slots are
            # named Computer. Deploy a squad near each start to provoke fire.
            owner = "Computer" if combat else "Neutral"
            x, y = (32, 78) if i < 150 else (92, 102)
            if not combat:
                x, y = 61, 70
            rules += f"{i}={owner},E1,256,{x + i % 20},{y + i // 20},0,Guard,0,None,0,-1,0,0,0\n"
    for line in rules.splitlines():
        if line.startswith("[") and line.lower().encode() in data.lower():
            raise ValueError(f"unexpected existing section {line}")
    return data + rules.replace("\n", "\r\n").encode("ascii")


def match(args, folder, mode, label, trace):
    os.environ["YR_ECS_TEST"] = ("trace-" if trace else "") + mode
    probe = folder / "ecs.csv"
    if probe.exists():
        raise RuntimeError("stale probe output")
    if mode == "release":
        args = copy.copy(args)
        args.exe = args.release
    try:
        row = s0.run(args, folder, "P", label, trace)
    except s0.InvalidCadence as exc:
        # Reject the entire interrupted run. Never join pieces of matches.
        if trace:
            raise
        print(exc, flush=True)
        (args.out / (label + ".log")).rename(args.out / (label + ".rejected.log"))
        (args.out / (label + ".rejected.txt")).write_text(str(exc))
        row = s0.run(args, folder, "P", label, False)
    if mode == "release":
        return (row, None) if trace else row
    if trace:
        target = args.out / (label + ".shields.csv")
        probe.rename(target)
        with target.open(newline="") as stream:
            samples = list(csv.DictReader(stream))[:2400]
        if len(samples) != 2400 or any(int(r["frame"]) != i for i, r in enumerate(samples)):
            raise RuntimeError("incomplete shield observation")
        for key in ("calls", "fast", "changes", "damage", "misses", "candidates"):
            row[key] = sum(int(r[key]) for r in samples[600:])
        row["peak"] = max(int(r["active"]) for r in samples)
        print(label, row, flush=True)
        return row, samples
    return row


def compare(args, folder):
    results = {}
    reference = None
    keys = ("calls", "damage", "fast", "changes", "hash")
    modes = ("native", "index", "repeat", "release")
    for mode in modes:
        label = "trace-" + mode
        row, samples = match(args, folder, mode, label, True)
        results[label] = row
        if row["sha256"] != results["trace-native"]["sha256"]:
            raise RuntimeError(f"{label}: world trace mismatch")
        if mode == "release":
            continue
        if reference is None:
            reference = samples
        for i, (a, b) in enumerate(zip(reference, samples)):
            if int(b["misses"]) or any(a[k] != b[k] for k in keys):
                raise RuntimeError(f"{label}: shield divergence frame {i}: {a} vs {b}")
        if not row["fast"] or not row["changes"] or (mode == "index" and not row["candidates"]):
            raise RuntimeError(f"{label}: inactive workload")
        if args.combat and not any(int(r["damage"]) for r in samples):
            raise RuntimeError(f"{label}: no shield damage calls in combat scenario")
    (args.out / "measurements.json").write_text(json.dumps(results, indent=2))
    for i in range(0 if args.trace_only else 5):
        order = modes[i % len(modes):] + modes[:i % len(modes)]
        for mode in order:
            label = f"cost{i}-{mode}"
            results[label] = match(args, folder, mode, label, False)
        (args.out / "measurements.json").write_text(json.dumps(results, indent=2))
    if not args.trace_only:
        for mode in modes:
            rows = [results[f"cost{i}-{mode}"] for i in range(5)]
            for field in ("logic_us", "frame_us"):
                print(mode, field, [statistics.median(r[field][j] for r in rows) for j in range(3)])


def main():
    parser = argparse.ArgumentParser()
    for name in ("exe", "release", "phobos", "assets", "map", "out"):
        parser.add_argument("--" + name, type=lambda s: Path(s).resolve(), required=True)
    parser.add_argument("--trace-only", action="store_true")
    parser.add_argument("--combat", action="store_true")
    parser.add_argument("--infantry", type=int, choices=(0, 300), default=300)
    args = parser.parse_args()
    if args.combat and not args.infantry:
        parser.error("--combat requires the infantry load")
    args.kaleidoscope = None
    args.out.mkdir(parents=True, exist_ok=False)
    with tempfile.TemporaryDirectory(dir=args.out) as tmp:
        folder = Path(tmp)
        (folder / "YR-Performance").mkdir()
        for name in s0.MIX:
            shutil.copyfile(args.assets / (name + ".mix"), folder / (name + ".mix"))
        (folder / "spawnmap.ini").write_bytes(scenario(args.map, args.infantry, args.combat))
        hashes = {path.name: s0.digest(path) for path in
                  (args.exe, args.release, args.phobos, args.map, folder / "spawnmap.ini", *folder.glob("*.mix"))}
        (args.out / "inputs.json").write_text(json.dumps(hashes, indent=2))
        compare(args, folder)


if __name__ == "__main__":
    main()
