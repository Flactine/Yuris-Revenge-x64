# SPDX-License-Identifier: GPL-3.0-or-later
"""Compare x64 shields, attach effects, targeting or paths on private S0 matches."""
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


def scenario(source, infantry, combat, effects=False, hunt=False, sustained=False, engagement=False,
             interleave=False, railgun=False):
    data = source.read_bytes()
    if s0.digest(source) != "ed03104cb8ac77edecd0c59b5bd08e6bef1b952111932e332aa9c53a36b35b00":
        raise ValueError("expected the S0 aitest.yrm")
    # Keep recovery active past warmup. Concentrate timers at map creation.
    rules = s0.RULES.replace("Strength=100\n", "Strength=1000\n")
    if effects:
        rules += "".join(f"\n[{name}]\nAttachEffect.AttachTypes=S0Effect\n"
                         for name in ("E2", "HTNK", "FV", "GGI", "HTK", "SMCV", "NACNST", "NAPOWR"))
        # Give the AI's actual production multiple concurrent conditions.
        # Stagger expiry so one frame cannot account for the entire saving.
        count = 1 if combat else 32
        names = [f"E3_{i}" for i in range(count)]
        start = rules.index("[AttachEffectTypes]")
        end = rules.index("\n[AMCV]", start)
        catalog = "[AttachEffectTypes]\n" + "".join(f"{i}={name}\n" for i, name in enumerate(names))
        for i, name in enumerate(names):
            catalog += f"""[{name}]
Duration={1800 + i*10}
Powered=yes
DiscardOn=Health,Ammo,ReceivedDamage
DiscardOn.Health.BelowPercent=0.10
DiscardOn.Ammo.MinimumAmount=500
DiscardOn.ReceivedDamage.Count=4
ArmorMultiplier=1.001
"""
        rules = rules[:start] + catalog + rules[end:]
        rules = rules.replace("AttachEffect.AttachTypes=S0Effect", "AttachEffect.AttachTypes=" + ",".join(names))
    if sustained:
        # The first squad keeps searching for targets that its small arms
        # cannot acquire. The other squad still uses ordinary weapons.
        rules += "\n[M60]\nWarhead=SAFlame\n[SAFlame]\nVerses=" + ",".join(["1%"] * 11) + "\n"
        if engagement:
            rules = rules.replace("[E1]\n", "[E1]\nCivilianEnemy=yes\n")
    if railgun:
        rules += """
[M1Carbine]
Damage=1
IsRailgun=yes
AttachedParticleSystem=SmallRailgunSys
[SmallRailgunSys]
ParticlesPerCoord=.025
Laser=no
[SmallRailgunPart]
MaxEC=22
"""
    if infantry:
        rules += "\n[Infantry]\n"
        mission = "Hunt" if hunt else "Guard"
        for slot in range(infantry):
            # Vary creation order without moving either squad or changing its orders.
            i = slot // 2 + (slot % 2) * 150 if interleave else slot
            # Infantry lookup uses HouseClass::IniName. Both AI slots are
            # named Computer. Deploy a squad near each start to provoke fire.
            owner = "Computer" if combat else "Neutral"
            # A passive house has no team recruitment to supersede Hunt.
            if sustained and i < 150:
                owner = "Neutral"
            x, y = (32, 78) if i < 150 else (92, 102)
            if engagement and i >= 150:
                # Start the second squad next to the first without overlapping.
                x, y = 32, 80
            if not combat:
                x, y = 61, 70
            unit = "E2" if sustained and i >= 150 else "E1"
            rules += f"{slot}={owner},{unit},256,{x + i % 20},{y + i // 20},0,{mission},0,None,0,-1,0,0,0\n"
    for line in rules.splitlines():
        if line.startswith("[") and line.lower().encode() in data.lower():
            raise ValueError(f"unexpected existing section {line}")
    return data + rules.replace("\n", "\r\n").encode("ascii")


def match(args, folder, mode, label, trace, plugins="P"):
    os.environ["YR_ECS_TEST"] = ("trace-" if trace else "") + mode
    probe = folder / "ecs.csv"
    if probe.exists():
        raise RuntimeError("stale probe output")
    if mode in ("release", "candidate"):
        args = copy.copy(args)
        args.exe = getattr(args, mode)
    try:
        row = s0.run(args, folder, plugins, label, trace)
    except s0.InvalidCadence as exc:
        # Reject the entire interrupted run. Never join pieces of matches.
        if trace:
            raise
        print(exc, flush=True)
        (args.out / (label + ".log")).rename(args.out / (label + ".rejected.log"))
        (args.out / (label + ".rejected.txt")).write_text(str(exc))
        row = s0.run(args, folder, plugins, label, False)
    if (args.paths or args.threat or args.railgun) and not trace:
        # Match by process, not timestamp. The second flush is the same
        # 1800-frame window as the cadence distribution in yrpp_s0.run.
        with (args.out / (label + ".csv")).open(newline="") as stream:
            pid = int(next(csv.DictReader(stream))["pid"])
        report, = (folder / "YR-Performance").glob(f"frame-cost-*-{pid}.csv")
        with report.open(newline="") as stream:
            window = [r for r in csv.DictReader(stream) if r["match"] == "2"]
        if sum(int(r["n"]) for r in window if r["stage"] == "logic") != 1800:
            raise RuntimeError(f"{label}: incomplete post-warmup stage report")
        stage, metric = stage_metric(args)
        if args.railgun and sum(int(r["n"]) for r in window if r["stage"] == stage) != 1800:
            raise RuntimeError(f"{label}: incomplete particle timing window")
        row[metric] = sum(int(r["mean_us"]) * int(r["n"]) for r in window
                          if r["stage"] == stage) / 1800
        report.rename(args.out / (label + ".stages.csv"))
    if mode in ("release", "candidate"):
        return (row, None) if trace else row
    if trace:
        target = args.out / (label + (".effects.csv" if args.candidate else ".shields.csv"))
        probe.rename(target)
        with target.open(newline="") as stream:
            samples = list(csv.DictReader(stream))[:2400]
        if len(samples) != 2400 or any(int(r["frame"]) != i for i, r in enumerate(samples)):
            raise RuntimeError("incomplete ECS observation")
        fields = (("calls", "events", "rebuilds", "layers") if args.candidate else
                  ("calls", "fast", "changes", "damage", "misses", "candidates"))
        for key in fields:
            row[key] = sum(int(r[key]) for r in samples[600:])
        row["peak"] = max(int(r["active"]) for r in samples)
        print(label, row, flush=True)
        return row, samples
    return row


def stage_metric(args):
    if args.railgun:
        return "ai_particles", "particle_us_per_frame"
    if args.paths:
        return "path_search", "path_us_per_frame"
    return "threat_scan", "threat_us_per_frame"


def compare_kernels(args, folder):
    args.candidate = args.exe
    results = {}
    reference = None
    for mode in ("release", "candidate"):
        label = "trace-" + mode
        results[label], _ = match(args, folder, mode, label, True)
        traced = copy.copy(args)
        setattr(traced, mode, target_probe(getattr(args, mode)))
        kind = "railgun" if args.railgun else "paths" if args.paths else "targets"
        name = label + "-" + kind
        results[name], _ = match(traced, folder, mode, name, True)
        if any(row["sha256"] != results["trace-release"]["sha256"] for row in results.values()):
            raise RuntimeError(f"{mode}: world trace mismatch")
        path = args.out / (name + ".csv")
        (folder / (kind + ".csv")).rename(path)
        with path.open(newline="") as stream:
            rows = list(csv.DictReader(stream))[:2400]
        if len(rows) != 2400 or any(int(r["frame"]) != i for i, r in enumerate(rows)):
            raise RuntimeError(f"incomplete {kind} probe")
        if args.railgun:
            batched = [int(r.pop("batched")) for r in rows]
            counts = {key: sum(int(r[key]) for r in rows[600:])
                      for key in ("systems", "particles", "expired")}
            counts["batched"] = sum(batched[600:])
            if not counts["expired"] or bool(counts["batched"]) != (mode == "candidate"):
                raise RuntimeError(f"invalid railgun workload: {counts}")
            results[name].update(counts)
            print(name, "post-warmup", counts, flush=True)
        if "batches" in rows[0]:
            for key in ("batches", "skipped"):
                counts = [int(r.pop(key)) for r in rows]
                total = sum(counts[600:] if args.sustained else counts)
                results[name][key] = total
                print(name, key, total, flush=True)
                if args.sustained and not args.interleave and not total:
                    raise RuntimeError(f"inactive batch probe: {key}")
        if reference is None:
            reference = rows
        for i, (a, b) in enumerate(zip(reference, rows)):
            if a != b:
                raise RuntimeError(f"{kind} divergence frame {i}: {a} vs {b}")
        if args.railgun:
            continue
        if args.paths:
            counts = {key: sum(int(r[key]) for r in rows[600:])
                      for key in ("calls", "routes", "nodes", "checks", "avoidance", "blocks")}
            if not counts["routes"] or not counts["nodes"] or not counts["checks"]:
                raise RuntimeError(f"inactive path workload after warmup: {counts}")
            print(name, "post-warmup", counts, flush=True)
            results[name].update(counts)
            continue
        counts = {key: sum(int(r[key]) for r in rows)
                  for key in ("local", "global", "cells", "candidates", "hits")}
        print(name, counts, flush=True)
        if args.sustained:
            blocks = [rows[i:i+600] for i in range(600, 2400, 600)]
            windows = [sum(int(r["global"]) > 0 for r in block) for block in blocks]
            if min(windows) < 300:
                raise RuntimeError(f"insufficient global targeting after warmup: {windows}")
            if args.engagement and not all(any(int(r["hits"]) for r in block) for block in blocks):
                raise RuntimeError("no scored targets in a post-warmup block")
            counts["active_windows"] = windows
            counts["post_warmup"] = {k: sum(int(r[k]) for r in rows[600:])
                                     for k in ("global", "candidates", "hits")}
            print("post-warmup", windows, counts["post_warmup"], flush=True)
        if (not counts["cells"] or (args.combat and not counts["candidates"]) or
                (args.hunt and not counts["global"])):
            raise RuntimeError("inactive threat workload")
        results[name].update(counts)
    measure(args, folder, ("release", "candidate"), results)
    if args.threat and args.hunt and not args.trace_only:
        summarize_hunt(args.out, reference, results, 600 if args.sustained else 0)


def summarize_hunt(out, reference, results, start=0):
    # Hunt orders can all resolve before the standard 600-frame warmup ends.
    # Keep the normal distributions and separately report the same set of
    # frame numbers in each run. These totals include all work in Logic.
    frames = [i for i, row in enumerate(reference) if i >= start and int(row["global"])]
    totals = {}
    for mode in ("release", "candidate"):
        totals[mode] = []
        for i in range(5):
            with (out / f"cost{i}-{mode}.csv").open(newline="") as stream:
                rows = list(csv.DictReader(stream))
            totals[mode].append(sum(int(rows[f]["logic_us"]) for f in frames))
    results["global_search_frames"] = {"frames": frames, "total_logic_us": totals}
    print("frames with global searches", len(frames), totals)
    (out / "measurements.json").write_text(json.dumps(results, indent=2))


def target_probe(path):
    return path.with_name(path.stem + "-trace.exe")


def compare(args, folder):
    results = {}
    reference = None
    keys = ("calls", "damage", "fast", "changes", "hash")
    modes = ("native", "index", "repeat", "release")
    if args.candidate:
        keys = ("calls", "events", "active", "hash")
        modes = ("native", "cached", "release", "candidate")
    for mode in modes:
        label = "trace-" + mode
        row, samples = match(args, folder, mode, label, True)
        results[label] = row
        if row["sha256"] != results["trace-native"]["sha256"]:
            raise RuntimeError(f"{label}: world trace mismatch")
        if samples is None:
            continue
        if reference is None:
            reference = samples
        for i, (a, b) in enumerate(zip(reference, samples)):
            if int(b.get("misses", 0)) or any(a[k] != b[k] for k in keys):
                raise RuntimeError(f"{label}: ECS divergence frame {i}: {a} vs {b}")
        if args.candidate:
            if not row["peak"] or not row["layers"] or (args.combat and not any(int(r["events"]) for r in samples)):
                raise RuntimeError(f"{label}: inactive effect workload")
            if mode == "cached" and row["layers"] >= results["trace-native"]["layers"]:
                raise RuntimeError("effect layer visits did not decrease")
            continue
        if not row["fast"] or not row["changes"] or (mode == "index" and not row["candidates"]):
            raise RuntimeError(f"{label}: inactive workload")
        if args.combat and not any(int(r["damage"]) for r in samples):
            raise RuntimeError(f"{label}: no shield damage calls in combat scenario")
    if args.kaleidoscope:
        for plugins in ("none", "K", "PK", "KP"):
            paired = "P" in plugins
            for mode in (("native", "cached") if paired else ("release", "candidate")):
                label = f"trace-{plugins}-{mode}"
                row, samples = match(args, folder, mode, label, True, plugins)
                results[label] = row
                if paired:
                    if mode == "native" and plugins == "PK":
                        reference = samples
                    for i, (a, b) in enumerate(zip(reference, samples)):
                        if any(a[k] != b[k] for k in keys):
                            raise RuntimeError(f"{label}: paired effect divergence frame {i}")
                base = "trace-PK-native" if paired else f"trace-{plugins}-release"
                if row["sha256"] != results[base]["sha256"]:
                    raise RuntimeError(f"{label}: world trace mismatch")
    if args.candidate:
        modes = ("release", "candidate")  # Time only uninstrumented binaries.
    measure(args, folder, modes, results)


def measure(args, folder, modes, results):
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
            if args.paths or args.threat or args.railgun:
                _, metric = stage_metric(args)
                print(mode, metric, statistics.median(r[metric] for r in rows))


def main():
    parser = argparse.ArgumentParser()
    for name in ("exe", "release", "phobos", "assets", "map", "out"):
        parser.add_argument("--" + name, type=lambda s: Path(s).resolve(), required=True)
    parser.add_argument("--trace-only", action="store_true")
    parser.add_argument("--railgun", action="store_true", help="compare native and batched railgun particle updates")
    parser.add_argument("--combat", action="store_true")
    parser.add_argument("--hunt", action="store_true", help="exercise global targeting with Hunt orders")
    parser.add_argument("--sustained", action="store_true", help="keep Hunt searches active after warmup")
    parser.add_argument("--engagement", action="store_true", help="sustained searches under nearby enemy fire")
    parser.add_argument("--interleave", action="store_true", help="alternate the two sustained squads in the roster")
    parser.add_argument("--threat", action="store_true",
                        help="compare targeting and the corresponding -trace.exe builds")
    parser.add_argument("--paths", action="store_true",
                        help="compare A* calls, collision checks and ordered commands with -trace.exe builds")
    parser.add_argument("--candidate", type=lambda s: Path(s).resolve(),
                        help="run E3 with --exe effects_probe.exe and an uninstrumented candidate")
    parser.add_argument("--kaleidoscope", type=lambda s: Path(s).resolve(),
                        help="also check E3 without DLLs, with K only and in both paired orders")
    parser.add_argument("--infantry", type=int, choices=(0, 300), default=300)
    args = parser.parse_args()
    if args.railgun:
        if args.paths or args.threat or args.candidate:
            parser.error("--railgun requires its own --exe and --release pair")
        args.engagement = True
    if args.engagement:
        args.sustained = True
    if args.interleave and not args.sustained:
        parser.error("--interleave requires --sustained or --engagement")
    if args.sustained:
        args.hunt = True
    if args.paths and (args.threat or args.candidate or args.sustained or not (args.hunt or args.combat)):
        parser.error("--paths requires its own --exe and --release pair with --hunt or --combat")
    if args.hunt:
        if not (args.threat or args.paths or args.railgun):
            parser.error("--hunt requires --threat or --paths")
        args.combat = True
    if args.combat and not args.infantry:
        parser.error("--combat requires the infantry load")
    if args.threat and args.candidate:
        parser.error("--threat uses --exe as the candidate")
    if args.kaleidoscope and not args.candidate:
        parser.error("--kaleidoscope requires --candidate")
    args.out.mkdir(parents=True, exist_ok=False)
    with tempfile.TemporaryDirectory(dir=args.out) as tmp:
        folder = Path(tmp)
        (folder / "YR-Performance").mkdir()
        for name in s0.MIX:
            shutil.copyfile(args.assets / (name + ".mix"), folder / (name + ".mix"))
        (folder / "spawnmap.ini").write_bytes(scenario(
            args.map, args.infantry, args.combat, effects=bool(args.candidate),
            hunt=args.hunt, sustained=args.sustained, engagement=args.engagement,
            interleave=args.interleave, railgun=args.railgun))
        hashes = {path.name: s0.digest(path) for path in
                  (args.exe, args.release, args.phobos, args.map, folder / "spawnmap.ini", *folder.glob("*.mix"))}
        if args.candidate:
            hashes[args.candidate.name] = s0.digest(args.candidate)
        if args.kaleidoscope:
            hashes[args.kaleidoscope.name] = s0.digest(args.kaleidoscope)
        if args.threat or args.paths or args.railgun:
            for path in (target_probe(args.release), target_probe(args.exe)):
                hashes[path.name] = s0.digest(path)
        (args.out / "inputs.json").write_text(json.dumps(hashes, indent=2))
        if args.threat or args.paths or args.railgun:
            compare_kernels(args, folder)
        else:
            compare(args, folder)


if __name__ == "__main__":
    main()
