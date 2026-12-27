"""Run a local, offline ZEP, tank combat, patrol or pose stress mission with a benchmark build."""
import argparse
import csv
import functools
import hashlib
import json
import math
import operator
import os
import re
import statistics
from pathlib import Path
import shutil
import subprocess
import tempfile
import time


# Numeric order matches ZepBenchmark::Scenario in zep_benchmark.inc.
SCENES = ("zep", "static", "turret", "turn", "counter", "mixed", "patrol", "combat", "base", "skirmish", "naval")
PATROL_TYPES = ("MTNK", "HTNK", "APOC", "TTNK", "TNKD", "SREF", "MGTK", "LTNK", "YTNK", "TELE")
PATROL_LEG = 128


def mission(count, scene="zep", map_side=200):
    if map_side != 200 and (scene != "combat" or not 64 <= map_side <= 240):
        raise ValueError("Custom map sides require combat and 64..240 cells.")
    if scene == "skirmish":
        raise ValueError("S3 uses XMP27T8.MAP from the installed MIX archives.")
    if scene == "base":
        if count != 16:
            raise ValueError("S1 requires 16 preplaced vehicles")
        buildings = (("NACNST", 193, 196), ("NAPOWR", 190, 196), ("NAPOWR", 190, 200),
                     ("NAHAND", 197, 196), ("NAREFN", 201, 191), ("NAWEAP", 202, 197))
        structures = "".join(f"{i}=Russians,{kind},256,{x},{y},0,None,1,0,1,0,0,None,None,None,0,0\n"
                             for i, (kind, x, y) in enumerate(buildings))
        tanks = "".join(f"{i}=Russians,HTNK,256,{195+2*(i%8)},{206+2*(i//8)},128,Guard,None,0,-1,0,-1,0,0\n"
                        for i in range(count))
        head = mission(0).split("[Units]")[0].replace("IQ=0", "IQ=0\nCredits=500\nTechLevel=10")
        return head + "[Structures]\n" + structures + "[Units]\n" + tanks
    if scene == "naval":
        if count != 72:
            raise ValueError("S4 requires 24 ZEP and 48 ships")
        # Ships are created on actual water by the driver once the theater is loaded.
        head = mission(100, "combat").split("[Units]")[0]
        air = "".join(f"{12*side+i}={owner},ZEP,256,{186+28*side},{189+i*2},128,Guard,None,0,-1,0,-1,0,0\n"
                      for side, owner in enumerate(("Russians", "Americans")) for i in range(12))
        return head + "[Units]\n" + air
    if scene in ("patrol", "combat") and count != 100:
        raise ValueError("Patrol and combat require exactly ten tanks of each type.")
    opponent = "3=Americans\n" if scene == "combat" else ""
    house = "[Americans]\nCountry=Americans\nPlayerControl=no\nColor=DarkBlue\nIQ=0\n\n" if opponent else ""
    rows = []
    # Stagger adjacent rows in isometric space. 25 x 40 centers fit in a
    # 1500 x 600 pixel footprint, leaving room for the climb at 1080p.
    for i in range(count):
        row, col = divmod(i, 25)
        offset = row - (count - 1) // 50
        x = 200 + col - 12 + offset // 2
        y = 200 - col + 12 + (offset + 1) // 2
        unit = "ZEP" if scene == "zep" else "MTNK" if scene == "mixed" and i % 2 else "HTNK"
        if scene == "patrol":
            # Five ranks, twenty parallel tracks. Leave one cell between
            # the four-cell route and the next rank in the same track.
            rank, lane = divmod(i, 20)
            x = 200 + lane - 10 + rank * 5 - 12
            y = 200 - lane + 10 + rank * 5 - 12
            unit = PATROL_TYPES[(lane + rank * 3) % len(PATROL_TYPES)]
        owner, facing = "Russians", 128
        if scene == "combat":
            # Reflect across the centre line X+Y=2*map_side. Identical lineups
            # face each other, each rank containing all ten tank types.
            team, slot = divmod(i, 50)
            rank, lane = divmod(slot, 10)
            side = 1 if team else -1
            offset = side * (6 + 2 * rank)
            x = map_side + 2 * lane - 9 + offset
            y = map_side - 2 * lane + 9 + offset
            unit = PATROL_TYPES[(lane + rank * 3) % len(PATROL_TYPES)]
            if team:
                owner, facing = "Americans", 0
        rows.append(f"{i}={owner},{unit},256,{x},{y},{facing},Guard,None,0,-1,0,-1,0,0")
    return f"""[Basic]
Name=ZEP benchmark
NewINIFormat=4
Player=Russians
MultiplayerOnly=no
Official=no
SkipScore=yes

[Map]
Size=0,0,{map_side},{map_side}
LocalSize=2,4,{map_side-4},{map_side-10}
Theater=TEMPERATE

[Houses]
0=Russians
1=Neutral
2=Special
{opponent}
[Russians]
Country=Russians
PlayerControl=yes
Color=DarkRed
IQ=0

[Neutral]
Country=Neutral
Color=Grey

[Special]
Country=Special
Color=Grey

{house}[Waypoints]
0={map_side*1001}
98={map_side*1001}

[Units]
""" + "\n".join(rows) + "\n"


def setup(args, root):
    for src in args.game.iterdir():
        if not src.is_file():
            continue
        dst = root / src.name
        name = src.name.lower()
        if name.endswith(".mix"):
            # Only immutable game archives are shared. Never link settings,
            # executables, saves, logs or generated map files.
            if os.access(src, os.W_OK):
                try:
                    os.link(src, dst)
                    continue
                except OSError:
                    pass
            shutil.copyfile(src, dst)
        elif name in ("rulesmd.ini", "thememd.ini", "avcodec-62.dll", "avformat-62.dll",
                      "avutil-60.dll", "swresample-6.dll", "swscale-9.dll") or name.endswith(".csf"):
            shutil.copyfile(src, dst)
    shutil.copyfile(args.exe, root / "gamemd_x64.exe")
    write_scene(args, root)


def write_scene(args, root):
    if args.scene != "skirmish":
        (root / "ZEPBENCH.MAP").write_text(mission(args.count, args.scene, getattr(args, "map_side", 200)), encoding="ascii")
        (root / "spawn.ini").write_text(
            "[Settings]\nScenario=ZEPBENCH.MAP\nIsSinglePlayer=Yes\nCampaignID=-1\nSeed=382\nDisableSaveLoad=yes\nGameSpeed=1\n",
            encoding="ascii")
    else:
        (root / "spawn.ini").write_text(
            "[Settings]\nScenario=XMP27T8.MAP\nName=Benchmark\nPlayerCount=1\nSide=0\nColor=7\n"
            "AIPlayers=7\nGameSpeed=1\nSeed=382\nContinueWithoutHumans=yes\nShortGame=yes\nUnitCount=8\nCredits=30000\n"
            "TechLevel=10\nCrates=no\nDisableSaveLoad=yes\nSkipScoreScreen=yes\n[SpawnLocations]\n" +
            "".join(f"Multi{i+1}={i}\n" for i in range(8)), encoding="ascii")
    # Override the mod only inside the isolated benchmark copy.
    mode = getattr(args, "color", None)
    color = f"UseRGB888={'yes' if mode == 'rgb888' else 'no'}\n" if mode else ""
    quality = getattr(args, "quality", "legacy")
    if quality != "legacy":
        full = quality == "full"
        toggle = "yes" if full else "no"
        effects = ("Bloom", "Daylight", "DynamicLighting", "DynamicBuildingShadows", "DynamicWater",
                   "Water.Reflections", "SMAA")
        strengths = {"Terrain.Relief": .5, "Terrain.AO": .5, "CloudShadow": .35, "Voxel.Gloss": .5}
        video = "".join(f"{key}={toggle}\n" for key in effects)
        video += "".join(f"{key}={value if full else 0}\n" for key, value in strengths.items())
        (root / "ra2md.ini").write_text(
            f"[Video]\n{color}Renderer=GPU\nScreenWidth={args.width}\nScreenHeight={args.height}\nVideo.Windowed=yes\n"
            f"Daylight.Hour=10\nDaylight.Auto=no\n{video}[Options]\nDisableEdgeScrolling=yes\n"
            f"GameSpeed=1\nDetailLevel={2 if full else 0}\n", encoding="ascii")
        return
    shadows = "no" if args.no_shadows else "yes"
    (root / "ra2md.ini").write_text(f"""[Video]
{color}Renderer=GPU
ScreenWidth={args.width}
ScreenHeight={args.height}
Video.Windowed=yes
Bloom=yes
Daylight=yes
Daylight.Hour=10
DynamicLighting=yes
DynamicBuildingShadows={shadows}
SMAA=yes
[Options]
DisableEdgeScrolling=yes
GameSpeed=1
DetailLevel=2
""" + ("[Audio]\nBattlefieldCompression=no\n" if getattr(args, "uncompressed_effects", False) else ""), encoding="ascii")


def read_csv(path):
    with path.open(encoding="ascii", newline="") as stream:
        return [{key: int(value) for key, value in row.items()} for row in csv.DictReader(stream)]


def stats(values, unit="ticks"):
    values = sorted(values)
    n = len(values)
    slow = values[-math.ceil(n / 100):]
    return {unit: n, ("fps" if unit == "intervals" else "ticks_per_second"): round(n * 1e6 / sum(values), 2),
            "slowest_1pct_rate": round(len(slow) * 1e6 / sum(slow), 2),
            "over_50ms_pct": round(100 * sum(t > 50000 for t in values) / n, 4),
            "p50_ms": values[math.ceil(n * .50) - 1] / 1000,
            "p95_ms": values[math.ceil(n * .95) - 1] / 1000,
            "p99_ms": values[math.ceil(n * .99) - 1] / 1000, "worst_ms": values[-1] / 1000}


def phase(frames):
    if not frames:
        return None
    stamps = [row["present_start_us"] for row in frames if row["present_start_us"] >= 0]
    intervals = [b - a for a, b in zip(stamps, stamps[1:])]
    return dict(simulation=stats([row["frame_us"] for row in frames]),
                display=stats(intervals, "intervals") if intervals else None)


def present_progress(frames, counters):
    # Each interval starts at the previous battlefield Present. Associate the
    # queue probe at that entry with the gap, not with its ending timestamp.
    if not counters or "present_battle" not in counters[0] or len(frames) != len(counters):
        return None
    intervals = []
    extra = 0
    for i, row in enumerate(counters):
        extra += row["present_extra"]
        if i < 1 or i + 1 == len(frames) or row["present_battle"] != 1:
            continue
        a, b = frames[i], frames[i + 1]
        if a["present_start_us"] < 0 or b["present_start_us"] <= a["present_start_us"]:
            continue
        intervals.append((b["present_start_us"] - a["present_start_us"], i))
    if not intervals:
        return None
    intervals.sort(reverse=True)
    def sample(us, i):
        row = counters[i]
        def status(key):
            if row[key + "_pending"]:
                return "pending"
            return "ready" if row[key + "_ready"] else "unknown"
        result = dict(tick=frames[i+1]["tick"], gap_ms=us / 1000, previous=status("prev"),
                    two_back=status("older"), extra=row["present_extra"],
                    bake_us=row.get("bake_us"), next_bake_us=counters[i+1].get("bake_us"))
        # Time in the call belongs to the start of this gap. Work submitted
        # between it and the next Present is recorded on the following tick.
        if "present_call_us" in row:
            result["present_call_ms"] = row["present_call_us"] / 1000
            result["next_warp_splits"] = counters[i+1].get("warp_splits")
        return result
    # Keep the first interval separate from the steady queue probe. It can
    # include one-time driver work, but still counts in overall.display.
    first = None
    if (counters[0]["present_battle"] == 1 and
            0 <= frames[0]["present_start_us"] < frames[1]["present_start_us"]):
        first = sample(frames[1]["present_start_us"] - frames[0]["present_start_us"], 0)
    return dict(extra=extra, intervals=len(intervals), first=first,
                slowest=[sample(us, i) for us, i in intervals[:math.ceil(len(intervals) / 100)]])


def process_stats(log):
    result = {}
    for name in ("cpu", "gpu"):
        match = re.search(fr' {name}="([^"]+)"', log)
        if match:
            result[name] = match[1]
    for metric in ("gpu_pct", "cpu_pct", "working_set_mib"):
        samples = [float(v) for v in re.findall(fr" {metric}=([0-9.]+)", log)]
        if samples:
            result[metric] = dict(samples=len(samples), median=round(statistics.median(samples), 2),
                                  peak=max(samples))
    return result


def stages(log):
    totals = {}
    for line in log.splitlines():
        fields = line.split(",")
        if len(fields) != 9 or not fields[0].isdigit():
            continue
        stage = fields[3]
        if stage in ("logic", "render", "draw_units", "frame", "work_thread_cpu",
                     "objects", "present", "gpu_scene_sample", "ai_units", "scene_raster",
                     "raster_projection", "raster_dispatch", "raster_upload", "publish_commands"):
            count, mean = map(int, fields[4:6])
            row = totals.setdefault(stage, [0, 0])
            row[0] += count
            row[1] += count * mean
    return {k: dict(samples=n, mean_ms=round(total / n / 1000, 3)) for k, (n, total) in totals.items() if n}


def vxl_stats(rows, first_tick=1):
    # Exclude nothing from the cost totals.  Cold uploads are easy to miss
    # if the first command tick is dropped like it is for FPS.
    if not rows or any(row["tick"] != i for i, row in enumerate(rows, first_tick)):
        raise ValueError("Non-contiguous VXL ticks")
    total = {key: sum(row[key] for row in rows) for key in rows[0] if key != "tick"}
    dispatches = sum(n for key, n in total.items() if key.endswith("_dispatch"))
    means = {key: round(n / len(rows), 3) for key, n in total.items()
             if not key.startswith(("gpu_", "video_")) and not key.endswith(("_mask", "_peak_bytes"))}
    means["dispatches"] = round(dispatches / len(rows), 3)
    rates = {}
    for cache in ("queue", "model", "pose"):
        hits = total[cache + "_hits"]
        attempts = hits + total[cache + "_misses"]
        rates[cache] = round(100 * hits / attempts, 2) if attempts else None
    samples = total["gpu_samples"]
    gpu = dict(samples=samples, incomplete=total["gpu_incomplete"])
    if samples:
        for name in ("scene", "projection", "raster", "terrain", "vehicle", "sprite", "hud", "capture", "resolve", "bloom", "composite", "smaa"):
            if "gpu_" + name + "_us" not in total:
                continue  # Older captures only recorded scene and projection.
            gpu[name + "_ms"] = round(total["gpu_" + name + "_us"] / (1000 * samples), 3)
    headings = {}
    for part in ("body", "turret"):
        masks = [row[part + "_mask"] for row in rows]
        headings[part] = dict(observed=functools.reduce(operator.or_, masks).bit_count(),
                              max_per_tick=max(m.bit_count() for m in masks))
    warm = [row for row in rows if row["gpu_samples"] and not row["gpu_new_queries"]]
    gpu["warm_samples"] = sum(row["gpu_samples"] for row in warm)
    if warm:
        gpu["warm_projection_ms"] = round(sum(row["gpu_projection_us"] for row in warm)
                                          / (1000 * gpu["warm_samples"]), 3)
    return dict(ticks=len(rows), headings=headings, mean_per_tick=means, hit_percent=rates, gpu=gpu,
                model_upload_bytes=total["model_upload_bytes"])


def color_stats(request, rows, log):
    # Per-present counters, not the option or the throttled diagnostic lines,
    # are the authority for whether the high-precision composite actually ran.
    fields = ("color_scene", "color_high", "color_software", "color_table_upload_bytes", "color_planes_peak_bytes")
    valid = bool(rows) and all(all(row.get(key, -1) >= 0 for key in fields) and
                               row["color_high"] <= row["color_scene"] for row in rows)
    sample = rows if valid else []
    scene = sum(row["color_scene"] for row in sample)
    software = sum(row["color_software"] for row in sample)
    high = sum(row["color_high"] for row in sample)
    total = scene + software
    active = sum(bool(row["color_scene"] or row["color_software"]) for row in sample)
    modes = set(re.findall(r"scene-color: requested=(RGB888|RGB565) fallback=RGB565\b", log))
    clues = set(re.findall(r"scene-color: output=RGB565 reason=(\w+ mode=-?\d+)", log))
    clues.update(reason for reason in re.findall(r"scene-color: [^\r\n]*active=RGB565 reason=(\w+)", log)
                 if reason != "none")
    if not valid or not total or active != len(rows):
        status = "missing-coverage"
    elif modes != {request.upper()} or (request == "rgb565" and high):
        status = "wrong-mode"
    elif request == "rgb888" and not high:
        status = "fallback-only"
    elif software or (request == "rgb888" and high < total):
        status = "mixed"
    else:
        status = "complete"
    memory = {}
    for segment in ("local", "shared"):
        prefix = "video_" + segment
        observed = [row[prefix + "_bytes"] for row in sample if row.get(prefix + "_samples")]
        memory[prefix + "_samples"] = len(observed)
        memory[prefix + "_peak_bytes"] = max(observed, default=None)
    return dict(requested=request, status=status, active_ticks=active, scene=scene, high=high,
                software=software, high_pct=round(100 * high / total, 3) if total else None,
                table_upload_bytes=sum(row["color_table_upload_bytes"] for row in sample),
                planes_peak_bytes=max((row["color_planes_peak_bytes"] for row in sample), default=0),
                fallback_diagnostics=sorted(clues), **memory)


def game_command(root):
    return [str(root / "gamemd_x64.exe"), "-SPAWN", "-LOG", "-WIN", "-NOLOGO"]


def report(args, out, stopped=None):
    for name in ("debug.log", "zep-checkpoints.csv", "zep-frames.csv"):
        if not (out / name).exists():
            raise SystemExit(f"{stopped or 'Stopped'} before {name} was saved. See {out}")
    checkpoints = read_csv(out / "zep-checkpoints.csv")
    frames = read_csv(out / "zep-frames.csv")
    log = (out / "debug.log").read_text(encoding="utf8", errors="replace")
    costs = stages(log)
    if not frames or not checkpoints:
        raise SystemExit(f"Incomplete checkpoint. See {out}")
    if not stopped and len(frames) != args.frames:
        stopped = "FPS limit" if "ZEP benchmark: below" in log else "Interrupted"
    counters = read_csv(out / "vxl-counters.csv") if (out / "vxl-counters.csv").exists() else []
    result = dict(scene=args.scene, gpu_preference=args.gpu, share_models=args.share_models, atlas=args.atlas,
                  engine_defaults=args.engine_defaults, uncompressed_effects=args.uncompressed_effects,
                  status=stopped or "finished", requested_ticks=args.frames,
                  saved_ticks=len(frames), count=args.count, size=[args.width, args.height], shadows=not args.no_shadows,
                  exe_sha256=hashlib.sha256(args.exe.read_bytes()).hexdigest(),
                  checkpoints=checkpoints, first_tick_ms=frames[0]["frame_us"] / 1000,
                  order_ms=frames[0]["order_us"] / 1000, process=process_stats(log),
                  vxl=vxl_stats(counters) if counters else None, stages=costs,
                  presentation=present_progress(frames, counters))
    if args.scene == "combat":
        result["map_side"] = getattr(args, "map_side", 200)
    if getattr(args, "color", None):
        result["color"] = color_stats(args.color, counters, log)
    result["quality"] = args.quality
    result["overall"] = phase(frames)
    if args.scene == "zep":
        result.update(climb=phase(frames[1:160]), flight=phase(frames[160:]))
    elif args.scene in ("combat", "naval"):
        result.update(combat=phase(frames[1:]), order_ms=sum(row["order_us"] for row in frames) / 1000)
        last = checkpoints[-1]
        first = min(last.get("red_first", 0), last.get("blue_first", 0))
        end = max(last.get("red_last", 0), last.get("blue_last", 0))
        if 0 < first <= end <= len(frames):
            exchange = phase(frames[first-1:end])
            if len(counters) == len(frames):
                active = counters[first-1:end]
                exchange["gpu"] = vxl_stats(active, first)["gpu"]
                exchange["bloom_ticks"] = sum(row["bloom_dispatch"] > 0 for row in active)
            result.update(approach=phase(frames[1:first-1]), exchange=exchange,
                          first_shot=first, last_shot=end)
    elif args.scene == "patrol":
        result.update(patrol=phase(frames[1:]), order_ms=sum(row["order_us"] for row in frames) / 1000)
    elif args.scene not in ("base", "skirmish"):
        result.update(poses=phase(frames[1:]))
    if not stopped:
        try:
            validate(args, result, counters, log)
        except ValueError as error:
            stopped = result["status"] = str(error)
    print(json.dumps(result, indent=2))
    (out / "summary.json").write_text(json.dumps(result, indent=2) + "\n", encoding="ascii")
    if stopped:
        raise SystemExit(f"{stopped}. Partial results saved to {out}")


def validate_patrol(checkpoints, frames):
    if frames < 2 * PATROL_LEG or not checkpoints or checkpoints[0]["tick"] or checkpoints[-1]["tick"] != frames:
        raise ValueError("Patrol requires a complete round trip.")
    if any(r["live"] != 100 or r["in_view"] != 100 or r["airborne"] or
           r["orders"] != 100 * math.ceil(r["tick"] / PATROL_LEG) for r in checkpoints):
        raise ValueError("Invalid patrol cohort, camera or order count.")
    by_tick = {r["tick"]: r for r in checkpoints}
    for tick in range(PATROL_LEG, frames + 1, PATROL_LEG):
        key = "advanced" if tick // PATROL_LEG % 2 else "returned"
        if by_tick.get(tick, {}).get(key) != 100:
            raise ValueError(f"Not all patrol tanks {key} at tick {tick}.")


def validate_combat(checkpoints, frames):
    if not checkpoints or checkpoints[0]["tick"] != 0 or checkpoints[-1]["tick"] != frames:
        raise ValueError("Missing combat checkpoints.")
    start, end = checkpoints[0], checkpoints[-1]
    if any(start.get(k + "_live") != 50 for k in ("red", "blue")):
        raise ValueError("Expected two hostile groups of 50 tanks.")
    if any(r["orders"] != (100 if r["tick"] else 0) or r["live"] != r["red_live"] + r["blue_live"]
           for r in checkpoints):
        raise ValueError("Unexpected combat roster or orders.")
    if any(r["in_view"] != r["live"] for r in checkpoints):
        raise ValueError("Not all tanks in view. Use a larger resolution or check camera drift.")
    for team in ("red", "blue"):
        if max(r[team + "_advanced"] for r in checkpoints) < 25:
            raise ValueError(f"{team} tanks did not approach.")
        if not end[team + "_shots"] or not 0 < end[team + "_first"] <= end[team + "_last"] <= frames:
            raise ValueError(f"No confirmed fire from {team}.")
        if not any(r[team + "_hp"] < start[team + "_hp"] for r in checkpoints):
            raise ValueError(f"No damage observed on {team}.")


def validate_standard(scene, checkpoints, frames):
    a, b = checkpoints[0], checkpoints[-1]
    if a["tick"] or b["tick"] != frames:
        raise ValueError("Missing start or final checkpoint")
    if scene == "base":
        if (a["live"] != 16 or a["buildings"] < 6 or not b["placed"] or
                b["buildings"] <= a["buildings"] or b["mobiles"] <= a["mobiles"]):
            raise ValueError("No confirmed base expansion and vehicle production")
    elif scene == "skirmish":
        if a["ai"] != 8 or a["buildings"] < 64 or a["mobiles"] < 48:
            raise ValueError("Expected eight active AI economies after the 7200-tick warmup")
    elif scene == "naval":
        if (a["ships"] != 48 or a["live"] != 72 or b["orders"] != 72 or
                not any(c["flying_zeps"] for c in checkpoints)):
            raise ValueError("Missing naval units, orders or airborne ZEP")
        for side in ("red", "blue"):
            if a[side+"_live"] != 36 or not b[side+"_shots"] or b[side+"_hp"] >= a[side+"_hp"]:
                raise ValueError(f"No confirmed {side} fleet exchange")


def validate_quality(quality, log):
    records = [line for line in log.splitlines() if "process: fps=" in line and " bloom=" in line]
    if not records:
        raise ValueError("Missing actual effect settings")
    fields = dict(re.findall(r"(\w+)=([\d.]+)", records[-1]))
    for key in ("bloom", "daylight", "local_lights", "shadows", "water", "reflections",
                "smaa", "relief", "terrain_ao", "clouds", "voxel_gloss"):
        if key not in fields or (float(fields[key]) > 0) != (quality == "full"):
            raise ValueError(f"Effective {key} does not match {quality} preset")
    if float(fields.get("target", 0)) != 60:
        raise ValueError("Expected 5-speed single-player pacing")


def validate(args, result, counters, log):
    if "DX11 window focus lost" in log:
        raise ValueError("Window lost focus. Repeat with the game in the foreground.")
    if args.expect_gpu:
        adapters = set(re.findall(r' gpu="([^"]+)"', log))
        if len(adapters) != 1 or args.expect_gpu.casefold() not in next(iter(adapters)).casefold():
            raise ValueError(f"Expected GPU {args.expect_gpu!r}, observed {sorted(adapters)}")
    if getattr(args, "color", None) and result["color"]["status"] != "complete":
        raise ValueError("Color path " + result["color"]["status"])
    if getattr(args, "quality", "legacy") != "legacy":
        validate_quality(args.quality, log)
    checkpoints = result["checkpoints"]
    last = checkpoints[-1]
    if len(counters) != result["saved_ticks"] or not result["vxl"]["gpu"]["samples"]:
        raise ValueError("Incomplete VXL telemetry. Check the benchmark build and GPU timing.")
    if not result["vxl"]["mean_per_tick"]["projection_slots"]:
        raise ValueError("No VXL projections. Check renderer and camera.")
    shared = result["vxl"]["mean_per_tick"].get("shared_model_bytes", 0)
    if bool(shared) != args.share_models:
        raise ValueError("VXL sharing counters do not match --share-models. Check the benchmark build.")
    baked = result["vxl"]["mean_per_tick"].get("baked_parts", 0)
    # A fleet or AI camera can show only poses that require live projection.
    optional_atlas = getattr(args, "engine_defaults", False) and args.scene in ("zep", "naval", "skirmish")
    if bool(baked) != args.atlas and (baked or not optional_atlas):
        raise ValueError("No atlas use or unexpected atlas activity. Check --atlas and the benchmark build.")
    if args.scene in ("base", "skirmish", "naval"):
        validate_standard(args.scene, checkpoints, args.frames)
    elif args.scene == "combat":
        validate_combat(checkpoints, args.frames)
        if not result["exchange"]["display"] or not result["exchange"]["gpu"]["samples"]:
            raise ValueError("Missing display or GPU samples during combat.")
    elif args.scene == "patrol":
        validate_patrol(checkpoints, args.frames)
    elif args.scene != "zep":
        if (checkpoints[0]["live"] != args.count or last["live"] != args.count or
                last["tick"] != args.frames or last["moved_xy"] or last["orders"] or last["airborne"]):
            raise ValueError("Invalid stationary tank cohort. Check zep-checkpoints.csv")
        visible = checkpoints[0]["in_view"]
        if not visible or any(row["in_view"] != visible for row in checkpoints):
            raise ValueError("Camera drift changed the visible benchmark cohort.")
        headings = result["vxl"]["headings"]
        if args.scene != "static" and headings["turret"]["observed"] < 2:
            raise ValueError("No turret rotation observed")
        if args.scene in ("turn", "counter", "mixed") and headings["body"]["observed"] < 2:
            raise ValueError("No body rotation observed")
    elif (checkpoints[0]["airborne"] or checkpoints[0]["live"] != args.count or
            len(checkpoints) < 2 or checkpoints[1]["orders"] != args.count or
            last["tick"] != args.frames or last["live"] != args.count or last["airborne"] != args.count or
            (args.frames >= 160 and (last["at_750"] != args.count or last["moved_xy"] != args.count))):
        raise ValueError("Invalid run: check ZEP placement, takeoff and movement in zep-checkpoints.csv")
    if f"resolution={args.width}x{args.height} " not in log:
        raise ValueError("Requested resolution not applied. Check debug.log.")
    check_present_coverage(result)
    costs = result["stages"]
    phase_name = {"zep": "climb", "patrol": "patrol", "combat": "combat", "naval": "combat",
                  "base": "overall", "skirmish": "overall"}.get(args.scene, "poses")
    if (not costs.get("gpu_scene_sample") or not costs.get("present") or
            not result[phase_name]["display"]):
        raise ValueError("Missing GPU timings or presents. Keep the game visible and focused.")


def check_present_coverage(result):
    # Tick 1 primes the presentation clock. The remaining consecutive
    # start-to-start samples must not silently exclude background frames.
    progress = result.get("presentation")
    if not progress or progress["intervals"] < result["saved_ticks"] - 2:
        raise ValueError("Incomplete battlefield presentation. Keep the game visible and focused.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--game", type=Path, required=True, help="stock YR data directory")
    parser.add_argument("--exe", type=Path, required=True, help="YR_ZEP_BENCHMARK=ON executable")
    parser.add_argument("--gpu", choices=("high-performance", "power-saving"), default="high-performance",
                        help="DXGI preference, applied only to the benchmark subprocess")
    parser.add_argument("--atlas", action="store_true", help="explicitly enable the VXL atlas and shared models")
    parser.add_argument("--engine-defaults", action="store_true",
                        help="leave VXL switches unset and verify that shared models and the atlas are active")
    parser.add_argument("--share-models", action="store_true", help="enable shared immutable VXL models")
    parser.add_argument("--expect-gpu", help="reject results unless the logged GPU contains this text")
    parser.add_argument("--scene", choices=SCENES, default="zep", help="takeoff, patrol, combat, base production, AI skirmish, naval battle or pose load")
    parser.add_argument("--map-side", type=int, default=200,
                        help="square combat map side (64..240, default 200), keeping combat centered")
    parser.add_argument("--count", type=int, default=100, help="1..1000 (default 100)")
    parser.add_argument("--frames", type=int, help="30..1200 (default 512 for patrol/combat, 30 otherwise)")
    parser.add_argument("--min-fps", type=int, default=0, help="stop below this FPS over 4s (0 disables)")
    parser.add_argument("--width", type=int, default=1920)
    parser.add_argument("--height", type=int, default=1080)
    parser.add_argument("--quality", choices=("legacy", "off", "full"), default="legacy")
    parser.add_argument("--color", choices=("rgb565", "rgb888"),
                        help="set [Video] UseRGB888 in the temporary ra2md.ini and verify actual composite coverage")
    parser.add_argument("--no-shadows", action="store_true")
    parser.add_argument("--uncompressed-effects", action="store_true",
                        help="disable battlefield effect compression only in the temporary game directory")
    parser.add_argument("--output", type=Path, default=Path("build/zep-results"))
    parser.add_argument("--timeout", type=int, default=420)
    args = parser.parse_args()
    if args.quality != "legacy" and args.no_shadows:
        parser.error("use --quality off or full without --no-shadows")
    if args.quality != "legacy":
        args.engine_defaults = True
        args.no_shadows = args.quality == "off"
    if args.engine_defaults and (args.share_models or args.atlas):
        parser.error("--engine-defaults cannot be combined with explicit VXL switches")
    args.atlas |= args.engine_defaults
    args.share_models |= args.atlas
    if args.frames is None:
        args.frames = 512 if args.scene in ("patrol", "combat") else 30
    size = {"base": 16, "naval": 72, "skirmish": 8}.get(args.scene)
    if size and args.count != size:
        parser.error(f"{args.scene} requires --count {size}")
    if args.map_side != 200 and (args.scene != "combat" or not 64 <= args.map_side <= 240):
        parser.error("--map-side requires --scene combat and 64..240 cells")
    if args.scene == "combat" and (args.count != 100 or args.frames < 256):
        parser.error("combat requires --count 100 and at least 256 frames")
    if args.scene == "patrol" and (args.count != 100 or args.frames < 2 * PATROL_LEG):
        parser.error("patrol requires --count 100 and at least 256 frames")
    if not 1 <= args.count <= 1000 or not 30 <= args.frames <= 1200:
        parser.error("expected 1..1000 units and 30..1200 frames")
    if not 0 <= args.min_fps <= 60:
        parser.error("expected --min-fps 0..60")
    if args.width < 800 or args.height < 600 or args.timeout <= 0:
        parser.error("minimum resolution is 800x600 and timeout must be positive")
    if not (args.game / "ra2md.mix").is_file() or not args.exe.is_file():
        parser.error("check --game and --exe")
    binary = args.exe.read_bytes()
    if args.scene in ("base", "skirmish", "naval") and b"flying_zeps" not in binary:
        parser.error("rebuild with the current five-scene benchmark driver")
    if args.color and (b"color_planes_peak_bytes" not in binary or b"UseRGB888" not in binary):
        parser.error("rebuild with the INI color setting and color benchmark counters")
    if b"YR_ZEP_BENCH_SCENE" not in binary:
        parser.error("rebuild with -DYR_ZEP_BENCHMARK=ON")
    out = args.output.resolve() / f"{time.strftime('%Y%m%d-%H%M%S')}-{args.scene}-{args.count}-{os.getpid()}"
    out.mkdir(parents=True)
    print(f"Results: {out}", flush=True)
    with tempfile.TemporaryDirectory(prefix="yr-zep-", dir=args.game.resolve().parent) as tmp:
        root = Path(tmp)
        setup(args, root)
        env = {k: v for k, v in os.environ.items() if not k.upper().startswith("YR_")}
        env["LOCALAPPDATA"] = str(root)
        env["YR_X64_GPU_PREFERENCE"] = args.gpu
        if not args.engine_defaults:
            env["YR_X64_VXL_ATLAS"] = "1" if args.atlas else "0"
            env["YR_X64_VXL_SHARED_MODELS"] = "1" if args.share_models else "0"
        env["YR_ZEP_BENCH_SCENE"] = str(SCENES.index(args.scene))
        env["YR_ZEP_BENCH_FRAMES"] = str(args.frames)
        env["YR_ZEP_BENCH_MIN_FPS"] = str(args.min_fps)
        stopped = None
        try:
            subprocess.run(game_command(root),
                           cwd=root, env=env, timeout=args.timeout, check=True)
        except subprocess.TimeoutExpired:
            stopped = "Timeout"
        except subprocess.CalledProcessError as exc:
            stopped = f"Exit code {exc.returncode}"
        except KeyboardInterrupt:
            stopped = "Cancelled"
        finally:
            for name in ("spawn.ini", "ra2md.ini", "ZEPBENCH.MAP", "Debug/debug.log", "zep-checkpoints.csv", "zep-frames.csv", "vxl-counters.csv", "except.txt"):
                if (root / name).is_file():
                    shutil.copyfile(root / name, out / Path(name).name)
    report(args, out, stopped)


if __name__ == "__main__":
    main()
