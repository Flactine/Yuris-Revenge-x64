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


def mission(count, scene="zep", map_side=200, building_load=False):
    if map_side != 200 and (scene != "combat" or not 64 <= map_side <= 240):
        raise ValueError("Custom map sides require combat and 64..240 cells.")
    if scene == "skirmish":
        raise ValueError("S3 uses XMP27T8.MAP from the installed MIX archives.")
    if scene == "base":
        if count != 16:
            raise ValueError("S1 requires 16 preplaced vehicles")
        buildings = (("NACNST", 193, 196), ("NAPOWR", 190, 196), ("NAPOWR", 190, 200),
                     ("NAHAND", 197, 196), ("NAREFN", 201, 191), ("NAWEAP", 202, 197))
        if building_load:
            # Keep the factory exits, production sites and original cohort clear.
            # Repeating one power plant would measure cache hits on the same pose.
            rows = ((185, ("NANRCT", "NATECH", "NAIRON", "NARADR", "NAFLAK", "NAMISL")),
                    (190, ("GACNST", "GAPOWR", "GATECH", "GAAIRC", "GAWEAP", "GAREFN")),
                    (211, ("YACNST", "YAPOWR", "YATECH", "YAGRND", "YAWEAP", "YABRCK")),
                    (216, ("GASPYSAT", "GAPILE", "GAWEAT", "GACSPH", "ATESLA", "GTGCAN")))
            buildings += tuple((kind, 185 + i * 5, y) for y, row in rows for i, kind in enumerate(row))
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
    if getattr(args, "building_load", False):
        depth = args.game / "YRDepth.bin"
        with depth.open("rb") as f:
            if f.read(4) != b"YRD1" or not 8 <= depth.stat().st_size <= 64 * 1024 * 1024:
                raise ValueError("Expected a YRD1 building depth atlas")
        shutil.copyfile(depth, root / depth.name)
    write_scene(args, root)


def write_scene(args, root):
    buildings = getattr(args, "building_load", False)
    if args.scene != "skirmish":
        data = mission(args.count, args.scene, getattr(args, "map_side", 200), buildings)
        if getattr(args, "fog", False):
            # Campaign spawns use map rules. The multiplayer lobby option is ignored here.
            data += "\n[General]\nFogOfWar=yes\n"
        (root / "ZEPBENCH.MAP").write_text(data, encoding="ascii")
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
        clock = "Daylight.Auto=yes\nDaylight.Speed=13.25\n" if buildings else "Daylight.Auto=no\n"
        (root / "ra2md.ini").write_text(
            f"[Video]\n{color}Renderer=GPU\nScreenWidth={args.width}\nScreenHeight={args.height}\nVideo.Windowed=yes\n"
            f"Daylight.Hour=10\n{clock}{video}[Options]\nDisableEdgeScrolling=yes\n"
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


def present_comparison(order, frames, counters, cadence):
    """Compare synchronous and queued submission inside one running match."""
    warmup, block, settling = 32, 12, 4
    window = block * 4
    if (order not in ("ABBA", "BAAB") or len(frames) < warmup + window or
            (len(frames) - warmup) % window or len(frames) != len(counters)):
        raise ValueError("incomplete presentation comparison")
    by_frame = {}
    session = None
    for row in cadence:
        key = row["pid"], row["match"]
        if session is None:
            session = key
        if key != session or row["frame"] in by_frame:
            raise ValueError("ambiguous presentation comparison")
        by_frame[row["frame"]] = row
    start = frames[0].get("game_frame")
    if start is None:
        raise ValueError("benchmark build did not record presentation arms")
    arms = {"A": [], "B": []}
    cycles = []
    for tick, (frame, counter) in enumerate(zip(frames, counters)):
        pos = tick - warmup
        arm = order[(pos // block) % 4] if pos >= 0 else "A"
        if (frame["tick"] != tick + 1 or counter["tick"] != tick + 1 or
                frame.get("game_frame") != start + tick or frame.get("allow_queue") != int(arm == "B")):
            raise ValueError(f"incorrect comparison arm or frame at tick {tick + 1}")
        if pos < 0:
            continue
        row = by_frame.get(start + tick)
        if (not row or row["presents"] != 1 or not row["present_interval_us"] or row["auto_save_us"]
                or row.get("present_fallback", 1) or not row.get("input_to_present_us")):
            raise ValueError(f"invalid presentation sample at tick {tick + 1}")
        if arm == "A" and (row["present_deferred"] or row["present_probe_us"]):
            raise ValueError("synchronous control unexpectedly probed the queue")
        if pos % window == 0:
            cycles.append({"A": 0, "B": 0})
        # Drop the same prefix even at the join between two identical arms.
        # Use the recorded gap, never subtract timestamps across exclusions.
        if pos % block >= settling:
            arms[arm].append((row, counter))
            cycles[-1][arm] += row["present_interval_us"]
    if not any(r["present_deferred"] or r["present_probe_us"] for r, _ in arms["B"]):
        raise ValueError("queue probe missing in the deferred arm")

    def summarize(samples):
        gaps = [r["present_interval_us"] for r, _ in samples]
        avg = {key: round(statistics.mean(r[key] for r, _ in samples), 2) for key in (
            "present_interval_us", "present_us", "present_probe_us", "present_retry_us",
            "present_overlap_us", "input_to_present_us", "work_us")}
        # GPU timestamps are sparse. Unmeasured rows do not contribute, and
        # a partial collection cannot support a stage-by-stage comparison.
        measured = [c for _, c in samples if c.get("gpu_samples")]
        fields = ("gpu_scene_us", "gpu_raster_us", "gpu_terrain_us", "gpu_composite_us", "gpu_smaa_us")
        if (any(c.get("gpu_incomplete") for _, c in samples)
                or any(key not in c for c in measured for key in fields)):
            raise ValueError("incomplete GPU timestamps in presentation comparison")
        gpu_n = sum(c["gpu_samples"] for c in measured)
        gpu = {key: round(sum(c[key] for c in measured) / gpu_n, 2) for key in fields} if gpu_n else {}
        return dict(interval=stats(gaps, "intervals"), mean_us=avg, gpu_samples=gpu_n, gpu_mean_us=gpu,
                    busy=sum(r["present_deferred"] for r, _ in samples))

    deltas = [round((c["B"] - c["A"]) / (2 * (block - settling)), 2) for c in cycles]
    return dict(order=order, warmup=warmup, block=block, settling=settling,
                sync=summarize(arms["A"]), deferred=summarize(arms["B"]),
                cycle_delta_us=deltas, median_delta_us=statistics.median(deltas),
                deferred_faster=sum(d < 0 for d in deltas))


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
    result = dict(ticks=len(rows), headings=headings, mean_per_tick=means, hit_percent=rates, gpu=gpu,
                  model_upload_bytes=total["model_upload_bytes"])
    if "world_sealed" in total:
        result["frame_events"] = {key: total[key] for key in FRAME_EVENT_FIELDS
                                  if key in total}
    return result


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


PIPELINE_FIELDS = ("world_sealed", "world_copy_bytes", "overlay_unlocked", "overlay_copy_bytes",
                   "overlay_fallback", "overlay_retry",
                   "world_revoked", "world_abandoned", "bins_staged", "bins_ready", "bins_late",
                   "bins_changed", "sidebar_refresh", "sidebar_materialized")
HANDOFF_FIELDS = ("overlay_staged", "cursor_latched", "uncapped_wait", "uncapped_present")
OVERLAP_FIELDS = ("overlap_started", "overlap_completed", "overlap_discarded", "overlap_busy",
                  "overlap_join_us", "overlap_work_us")
# Diagnostics were added after the required overlap protocol. Older binaries
# and summaries remain usable when these columns are absent.
OVERLAP_TIMING_FIELDS = ("overlap_schedule_us", "overlap_before_join_us")
COLOR_COPY_FIELDS = ("color_full_untracked", "color_full_unretained", "color_full_exposed",
                     "color_full_base_changed", "world_color_delta", "world_color_seed",
                     "world_color_no_previous", "world_color_owner_changed", "world_color_revision_miss",
                     "world_color_target_changed", "world_color_scroll", "world_color_full_damage")
FRAME_EVENT_FIELDS = PIPELINE_FIELDS + HANDOFF_FIELDS + OVERLAP_FIELDS + OVERLAP_TIMING_FIELDS + COLOR_COPY_FIELDS


def pipeline_environment(mode):
    # A child never inherits YR_* switches. Opt in explicitly and keep the
    # baseline unchanged, including the independent ABBA present experiment.
    if mode in (None, "sync"):
        return {}
    if mode not in ("sealed", "staged", "overlap"):
        raise ValueError("Unknown frame pipeline")
    settings = {"YR_X64_SEALED_FRAME": "1"}
    if mode == "staged":
        settings.update(YR_X64_GPU_PREPARE="2", YR_X64_DEFER_PRESENT="1")
    elif mode == "overlap":
        settings.update(YR_X64_DEFER_PRESENT="1", YR_X64_FRAME_OVERLAP="1")
    return settings


def check_pipeline_counts(values):
    for fields, label in ((OVERLAP_FIELDS + OVERLAP_TIMING_FIELDS, "frame overlap"),
                          (COLOR_COPY_FIELDS, "frame color"),
                          (PIPELINE_FIELDS + HANDOFF_FIELDS, "frame pipeline")):
        if any(type(values[key]) is not int or values[key] < 0 for key in fields if key in values):
            raise ValueError(f"Invalid {label} counters")
    if "overlap_before_join_us" in values and (
            "overlap_work_us" not in values or values["overlap_before_join_us"] > values["overlap_work_us"]):
        raise ValueError("Invalid frame overlap timing counters")


def pipeline_stats(mode, totals):
    # Reuse the tick totals. A launch option is not evidence that a
    # production path ran. Layout changes and late jobs are separate events.
    if not totals or any(key not in totals for key in PIPELINE_FIELDS):
        raise ValueError("Missing frame pipeline counters. Rebuild the benchmark executable.")
    if mode == "overlap" and any(key not in totals for key in OVERLAP_FIELDS):
        raise ValueError("Missing frame overlap counters. Rebuild the benchmark executable.")
    check_pipeline_counts(totals)
    events = {key: totals[key] for key in FRAME_EVENT_FIELDS if key in totals}
    return dict(requested=mode, observed=("overlap" if events.get("overlap_completed", 0) > 0 else
                                        "staged" if events["bins_staged"] else
                                        "sealed" if events["world_sealed"] else "sync"),
                events=events)


def checked_pipeline_capture(pipeline, rows, ticks):
    """Verify saved claims, then expose any newer diagnostics in the raw CSV."""
    if len(rows) != ticks or any(row["tick"] != i for i, row in enumerate(rows, 1)):
        raise ValueError("missing or reordered overlap counters")
    overlap = "overlap" in (pipeline.get("requested"), pipeline.get("observed"))
    reported = pipeline.get("events")
    required = PIPELINE_FIELDS + (OVERLAP_FIELDS if overlap else ())
    if not isinstance(reported, dict) or any(key not in reported for key in required):
        raise ValueError("inconsistent overlap measurements")
    fields = set(FRAME_EVENT_FIELDS) | reported.keys()
    totals = {key: sum(row[key] for row in rows) for key in fields if all(key in row for row in rows)}
    measured = pipeline_stats(pipeline["requested"], totals)
    for row in rows:
        check_pipeline_counts(row)
        if any(type(row.get(key)) is not int or row[key] < 0 for key in reported):
            raise ValueError("inconsistent overlap measurements")
    if pipeline.get("observed") != measured["observed"] or any(
            type(value) is not int or value < 0 or totals.get(key) != value for key, value in reported.items()):
        raise ValueError("inconsistent overlap measurements")
    # Missing optional keys in an older saved summary are not zero claims.
    # Keep any extra saved metadata and verify, rather than drop, unknown events.
    measured["events"] = {**reported, **measured["events"]}
    return {**pipeline, **measured}


def pipeline_resolution(log, size):
    """Check both startup options and the actual battle render surface."""
    if len(size) != 2:
        raise ValueError("Missing render dimensions")
    expected = f"{size[0]}x{size[1]}"
    startup = set(re.findall(r"startup: [^\r\n]*?\bresolution=(\d+x\d+)\b", log))
    battle = set(re.findall(r"Battle renderer (GPU|CPU) \([^)]+\) (\d+x\d+)\b", log))
    if startup != {expected} or battle != {("GPU", expected)}:
        raise ValueError(f"Expected GPU at {expected}, startup={sorted(startup)}, battle={sorted(battle)}")
    return list(size)


def check_pacing(uncapped, counters, log):
    # An accepted Present1 is already a submission. A busy probe followed by
    # a retry must still count only once. Reject partial overrides or focus gaps.
    marker = "bench-pacing: no local wait, sync interval 0" in log
    if marker != uncapped or (uncapped and not counters):
        raise ValueError("Unexpected benchmark pacing mode")
    for row in counters:
        waits = row.get("uncapped_wait", 0)
        presents = row.get("uncapped_present", 0)
        if waits != int(uncapped) or presents != int(uncapped):
            raise ValueError(f"Wrong local wait or swap interval at tick {row['tick']}")


def pipeline_cadence(rows, ticks, warmup, scene=None):
    # The frame CSV and cadence table have different clocks. Match one
    # uninterrupted sequence only, never guess an offset after a restart.
    # Only the stock eight-player driver runs 7200 AI ticks before it
    # starts collecting counters. The cadence log includes those ticks.
    # FrameCost writes HUD rows only on rendered ticks. A visible but
    # unfocused window can skip HUD ticks *before* the timed run. Require
    # every measured frame, including the 32 discarded start-up ticks.
    preroll = 7200 if scene == "skirmish" else 0
    offset = len(rows) - ticks
    if ticks <= warmup or not 0 <= offset <= preroll:
        return None
    first = rows[0]
    if offset and (first["frame"] != 0 or rows[offset-1]["frame"] >= preroll or
                   any(rows[i]["frame"] <= rows[i-1]["frame"] for i in range(1, offset))):
        return None
    start = preroll or first["frame"]
    if any(row["pid"] != first["pid"] for row in rows) or any(
            rows[offset+i]["frame"] != start + i for i in range(ticks)):
        return None
    # FrameCost names its output batch "match". The first automatic flush
    # follows frame 599 and subsequent flushes are 1800 frames apart. Do not
    # join arbitrary runs, restarts or partial batches at any other boundary.
    if any(row["match"] != first["match"] for row in rows) and (
            first["frame"] != 0 or any(row["match"] != first["match"] + (row["frame"] + 1200) // 1800
                                      for row in rows)):
        return None
    sample = rows[offset + warmup:]
    if any(row["presents"] != 1 or not row.get("input_to_present_us") for row in sample):
        return None
    def duration(*keys):
        # Elapsed owner time, including zero-work ticks. Batch timing already
        # contains inline fallback, so adding worker CPU time would double count.
        if any(key not in row for row in sample for key in keys):
            return None
        values = sorted(sum(row[k] for k in keys) for row in sample)
        n = len(values)
        return dict(mean_ms=round(sum(values) / n / 1000, 4), p50_ms=values[(n-1)//2] / 1000,
                    p95_ms=values[(95*n-1)//100] / 1000, p99_ms=values[(99*n-1)//100] / 1000,
                    worst_ms=values[-1] / 1000)

    counts = ("shadow_jobs", "shadow_workers", "shadow_ready", "shadow_late")
    return dict(samples=len(sample), preroll=preroll, preroll_draws=offset, first_frame=sample[0]["frame"],
                deferred=sum(row.get("present_deferred", 0) for row in sample),
                fallback=sum(row.get("present_fallback", 0) for row in sample),
                pacing_budget=duration("pacing_budget_us"), input_to_present=duration("input_to_present_us"),
                work=duration("work_us"), submit=duration("submit_us"),
                sync=duration("sync_us"), logic=duration("logic_us"), render=duration("render_us"),
                present=duration("present_us"),
                shadows={k: sum(row[k] for row in sample) for k in counts if all(k in row for row in sample)},
                building_preparation=duration("shadow_project_us", "shadow_warm_us", "shadow_batch_us"))


def slow_present_gaps(gaps, sample, counters):
    """Match the slowest 5% of start-to-start gaps to both adjacent ticks.

    Call only after pipeline_cadence has established a continuous, one-present
    sequence. The previous call consumes time inside this gap. The next
    tick's wait for the worker is already part of its input-to-present time.
    """
    if not gaps or len(sample) != len(gaps) + 1:
        return None
    count = (len(gaps) + 19) // 20
    selected = sorted(range(len(gaps)), key=gaps.__getitem__, reverse=True)[:count]
    previous = {}
    for i in selected:
        row = sample[i]
        # Only the accepted call belongs to the following interval. For a
        # busy flip the earlier failed probe is in the preceding interval.
        elapsed = row.get("present_us", -1)
        if row.get("present_deferred"):
            if (row["present_deferred"] != 1 or row.get("present_fallback") or
                    not 0 <= row.get("present_retry_us", -1) <= elapsed):
                return None
            elapsed = row["present_retry_us"]
        elif row.get("present_fallback") or row.get("present_retry_us"):
            return None
        if elapsed < 0:
            return None
        previous[i] = elapsed
    def mean_ms(values):
        return round(sum(values) / (1000 * count), 4)
    joins = None
    if len(counters) == len(sample) and all("overlap_join_us" in row for row in counters):
        joins = mean_ms(counters[i + 1]["overlap_join_us"] for i in selected)
    return dict(samples=count, gap_mean_ms=mean_ms(gaps[i] for i in selected),
                previous_present_mean_ms=mean_ms(previous.values()),
                previous_present_majority=sum(2 * previous[i] > gaps[i] for i in selected),
                input_to_present_mean_ms=mean_ms(sample[i + 1]["input_to_present_us"] for i in selected),
                join_mean_ms=joins)


def compare_pipelines(paths, *, inspect=False):
    """Read existing captures only. Never launch another game to compare runs."""
    warmup = 32
    if inspect and len(paths) != 1:
        raise ValueError("Supply one run directory for inspection")
    if not inspect and (len(paths) < 2 or len(set(p.resolve() for p in paths)) != len(paths)):
        raise ValueError("Supply at least two distinct run directories")
    import runpy
    records = runpy.run_path(str(Path(__file__).with_name("render-cadence.py")))["records"]
    reference = None
    runs = []
    for path in paths:
        result = json.loads((path / "summary.json").read_text(encoding="utf8"))
        ticks = result["requested_ticks"]
        if result["status"] != "finished" or result["saved_ticks"] != ticks or ticks < warmup + 2:
            raise ValueError(f"{path}: incomplete capture or too short for {warmup} warmup ticks")
        if not result.get("frame_pipeline"):
            raise ValueError(f"{path}: rerun with --frame-pipeline")
        raw = []
        if "events" in result["frame_pipeline"] or "overlap" in (
                result["frame_pipeline"].get("requested"), result["frame_pipeline"].get("observed")):
            # Check every reported event, including older summaries which did
            # not yet export all of the diagnostic columns in their raw CSV.
            raw = read_csv(path / "vxl-counters.csv")
            try:
                result["frame_pipeline"] = checked_pipeline_capture(result["frame_pipeline"], raw, ticks)
            except ValueError as error:
                raise ValueError(f"{path}: {error}") from error
        log = (path / "debug.log").read_text(encoding="utf8", errors="replace")
        pipeline_resolution(log, result["size"])
        settings = {key: result[key] for key in (
            "exe_sha256", "scene", "count", "requested_ticks", "size", "quality", "shadows",
            "atlas", "share_models", "engine_defaults", "uncompressed_effects")}
        settings.update(cpu=result["process"]["cpu"], gpu=result["process"]["gpu"],
                        building_load=result.get("building_load"), local_fog=result.get("local_fog", False),
                        reveal=result.get("reveal", False),
                        uncapped=result.get("uncapped", False))
        if "bench-buildings:" in log:
            settings["building_audit"] = check_buildings(log, path)
        if result.get("building_audit") and result["building_audit"] != settings.get("building_audit"):
            raise ValueError(f"{path}: inconsistent construction audit")
        audit = shroud_stats(log)
        if result.get("shroud") != audit or settings["reveal"] != ("bench-visibility: full-reveal tick=64" in log):
            raise ValueError(f"{path}: inconsistent shroud capture")
        if audit:
            # Older runs recorded every visit. The sparse path may skip
            # unchanged cells. Match actual ordered changes and final map.
            if "changes" in audit:
                settings.update(shroud_changes=audit["changes"], shroud_digest=audit["digest"])
            else:
                settings.update(shroud_cells=audit["cells"], shroud_digest=audit["digest"])
            if "final_cells" in audit:
                settings.update(final_cells=audit["final_cells"], final_digest=audit["final_digest"])
        if settings["uncapped"] != ("bench-pacing: no local wait, sync interval 0" in log):
            raise ValueError(f"{path}: inconsistent pacing mode")
        if settings["uncapped"] or "uncapped_wait" in result["frame_pipeline"].get("events", {}):
            if not raw:
                raw = read_csv(path / "vxl-counters.csv")
            if len(raw) != ticks or any(row["tick"] != i for i, row in enumerate(raw, 1)):
                raise ValueError(f"{path}: missing or reordered pacing counters")
            check_pacing(settings["uncapped"], raw, log)
        # Verify the exact seed, game options and generated map. S3 reads
        # its map from the installed archives, which are not copied here.
        files = ["spawn.ini", "ra2md.ini"]
        if result["scene"] != "skirmish":
            files.append("ZEPBENCH.MAP")
        for file in files:
            settings[file] = hashlib.sha256((path / file).read_bytes()).hexdigest()
        checkpoints = read_csv(path / "zep-checkpoints.csv")
        if (not checkpoints or checkpoints[0]["tick"] != 0 or checkpoints[-1]["tick"] != ticks
                or checkpoints != result["checkpoints"]
                or any(b["tick"] <= a["tick"] for a, b in zip(checkpoints, checkpoints[1:]))
                or any("rng_state" not in row or "sample_state" not in row for row in checkpoints)):
            raise ValueError(f"{path}: missing or inconsistent simulation checkpoints")
        if reference is None:
            reference, baseline = settings, checkpoints
        else:
            changed = sorted(key for key in reference.keys() | settings.keys()
                             if settings.get(key) != reference.get(key))
            if changed:
                raise ValueError(f"{path}: different inputs: {', '.join(changed)}")
            if len(checkpoints) != len(baseline):
                raise ValueError(f"{path}: different checkpoint count")
            for old, new in zip(baseline, checkpoints):
                if old != new:
                    diff = sorted(k for k in old.keys() | new.keys() if old.get(k) != new.get(k))
                    raise ValueError(f"{path}: checkpoint {old['tick']} differs: {', '.join(diff)}")
        frames = read_csv(path / "zep-frames.csv")
        if len(frames) != ticks or any(row["tick"] != i for i, row in enumerate(frames, 1)):
            raise ValueError(f"{path}: incomplete or reordered ticks")
        stamps = [row["present_start_us"] for row in frames[warmup:]]
        gaps = [b - a for a, b in zip(stamps, stamps[1:])]
        if stamps[0] < 0 or min(gaps) <= 0:
            raise ValueError(f"{path}: missing or nonmonotonic presentation timestamps")
        timing = list(records(log.splitlines()))
        cadence = pipeline_cadence(timing, ticks, warmup, result["scene"])
        if cadence:
            cadence["slowest_5pct"] = slow_present_gaps(gaps, timing[-(ticks - warmup):], raw[warmup:])
        runs.append(dict(path=str(path), pipeline=result["frame_pipeline"], ecs=result.get("ecs_work"), shroud=audit,
                         render_workers=result.get("render_workers"), ecs_workers=result.get("ecs_workers"),
                         cadence=cadence,
                         display=stats(gaps, "intervals"), over_50ms=sum(gap > 50000 for gap in gaps)))
    return dict(inputs=reference, warmup=warmup, verified_ticks=[row["tick"] for row in baseline], runs=runs)


def check_buildings(log, path):
    """Check actual placement, visibility, body draws and final game captures during S3 warmup."""
    import struct
    start = re.search(r"bench-buildings: local=(\d+) fog=(\d+) visionary=1\b", log)
    if not start:
        raise ValueError("Missing full-map building audit")
    local, fog = map(int, start.groups())
    entries, opened, stages, bodies, shots = {}, set(), {}, set(), {}
    drawn = {}
    for kind, line in re.findall(r"bench-building-(in|open|draw|shot): ([^\r\n]+)", log):
        row = dict(re.findall(r"(\w+)=(\S+)", line))
        ident = int(row["id"])
        if kind == "in":
            if (row["mapped"], row["visible"], row["shroud"], row["fogged"]) != ("1", "1", "0", "0"):
                raise ValueError(f"Hidden building after full reveal: {row['type']} id={ident}")
            if row["placed"] != "0" or row["ready"] != "0" or ident in entries:
                raise ValueError(f"Invalid construction entry: {ident}")
            entries[ident] = row
        elif kind == "open":
            site = entries.get(ident)
            if (not site or ident in opened or int(row["frame"]) <= int(site["frame"]) or
                    int(row["stage"]) != int(site["count"]) - 1):
                raise ValueError(f"Premature or duplicate building activation: {ident}")
            opened.add(ident)
        elif kind == "draw":
            drawn.pop(ident, None)
            if row["visual"] != "0":
                continue
            if row["image"] == "1" and row["placed"] == "0" and ident not in opened:
                stages.setdefault(ident, set()).add(int(row["stage"]))
                drawn[ident] = (int(row["frame"]), True)
            elif row["image"] == "0" and row["placed"] == "1" and ident in opened:
                bodies.add(ident)
                drawn[ident] = (int(row["frame"]), False)
        elif kind == "shot":
            phase, age = int(row["phase"]), int(row["age"])
            due = int(row.get("due", age))
            if due not in (4, 24, 54):
                continue
            draw, building = drawn.pop(ident, (-1, None))
            site = entries.get(ident)
            if (not site or age < due or draw != int(row.get("draw", draw)) or
                    not 0 < draw - int(site["frame"]) < age or building != (due != 54) or
                    (phase, due) in shots):
                raise ValueError(f"Stale or mismatched building capture in view {phase} at {due}")
            shot = path / f"building-{phase}-{due:03}.bmp"
            if row["ok"] != "1" or not shot.is_file():
                raise ValueError(f"Missing building capture: {shot.name}")
            with shot.open("rb") as f:
                header = f.read(26)
            if (len(header) != 26 or header[:2] != b"BM" or
                    struct.unpack_from("<I", header, 2)[0] != shot.stat().st_size or
                    not all(struct.unpack_from("<ii", header, 18))):
                raise ValueError(f"Invalid building capture: {shot.name}")
            shots[phase, due] = ident
    owners = {int(s["owner"]) for s in entries.values()}
    if len(owners) != 8 or local not in owners:
        raise ValueError("Expected building placement from all eight AI houses")
    views = []
    for phase in range(1, 5):
        ids = {shots.get((phase, age)) for age in (4, 24, 54)}
        if None in ids or len(ids) != 1:
            raise ValueError(f"Missing or inconsistent building captures in view {phase}")
        ident = ids.pop()
        site = entries.get(ident)
        if (not site or (int(site["owner"]) == local) != bool(phase % 2) or
                len(stages.get(ident, ())) < 2 or ident not in bodies):
            raise ValueError(f"Missing construction animation or completed body in view {phase}")
        views.append(dict(type=site["type"], owner=int(site["owner"]), stages=len(stages[ident])))
    return dict(fog=bool(fog), entered=len(entries), enemy=sum(int(s["owner"]) != local for s in entries.values()),
                activated=len(opened), views=views)


def shroud_stats(log):
    match = re.search(r"bench-shroud: cells=(\d+) reused=(\d+) digest=(\d+)(?: changes=(\d+))?", log)
    if not match:
        return None
    cells, reused, digest = map(int, match.groups()[:3])
    if reused > cells:
        raise ValueError("More prepared cells than shroud commits")
    audit = dict(cells=cells, reused=reused, digest=digest)
    if match[4] is not None:
        audit["changes"] = int(match[4])
        if audit["changes"] > cells:
            raise ValueError("More changed cells than shroud visits")
    end = re.search(r"bench-shroud-final: cells=(\d+) digest=(\d+) reveal_us=(\d+) refresh_us=(\d+) refresh_cells=(\d+)", log)
    if end:
        audit.update(zip(("final_cells", "final_digest", "reveal_us", "refresh_us", "refresh_cells"),
                         map(int, end.groups())))
        if audit["refresh_cells"] > cells or not audit["final_cells"]:
            raise ValueError("Invalid full map audit")
    return audit


def ecs_stats(log):
    # Load, scenario setup and AI warmup are intentionally excluded.
    return {name: {k: int(v) for k, v in re.findall(r"(\w+)=(\d+)", data)}
            for name, data in re.findall(r"bench-ecs: group=(\w+) ([^\r\n]+)", log)}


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
                  uncapped=getattr(args, "uncapped", False),
                  engine_defaults=args.engine_defaults, uncompressed_effects=args.uncompressed_effects,
                  status=stopped or "finished", requested_ticks=args.frames,
                  saved_ticks=len(frames), count=args.count, size=[args.width, args.height], shadows=not args.no_shadows,
                  exe_sha256=hashlib.sha256(args.exe.read_bytes()).hexdigest(),
                  checkpoints=checkpoints, first_tick_ms=frames[0]["frame_us"] / 1000,
                  order_ms=frames[0]["order_us"] / 1000, process=process_stats(log),
                  vxl=vxl_stats(counters) if counters else None, stages=costs,
                  presentation=present_progress(frames, counters))
    if getattr(args, "render_workers", None) is not None:
        result["render_workers"] = args.render_workers
    if getattr(args, "ecs_workers", None) is not None:
        result["ecs_workers"] = args.ecs_workers
        result["ecs_work"] = ecs_stats(log)
    if getattr(args, "fog", False):
        result["local_fog"] = "bench-visibility: local-fog" in log
    result["reveal"] = "bench-visibility: full-reveal tick=64" in log
    result["shroud"] = shroud_stats(log)
    if getattr(args, "frame_pipeline", None) and counters:
        result["frame_pipeline"] = pipeline_stats(args.frame_pipeline, result["vxl"].pop("frame_events", None))
    if getattr(args, "building_load", False):
        result["building_load"] = dict(speed=13.25, depth_sha256=args.depth_sha256)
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
            if getattr(args, "audit_buildings", False):
                result["building_audit"] = check_buildings(log, out)
            if getattr(args, "compare_present", None):
                import runpy
                records = runpy.run_path(str(Path(__file__).with_name("render-cadence.py")))["records"]
                result["present_comparison"] = present_comparison(
                    args.compare_present, frames, counters, records(log.splitlines()))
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
    check_pacing(getattr(args, "uncapped", False), counters, log)
    if getattr(args, "frame_pipeline", None):
        if not result.get("frame_pipeline"):
            raise ValueError("Missing frame pipeline measurements")
        result["frame_pipeline"]["render_size"] = pipeline_resolution(log, result["size"])
    if getattr(args, "fog", False) and not result.get("local_fog"):
        raise ValueError("Local fog was not active at the start of this measurement")
    if getattr(args, "reveal", False):
        audit = result.get("shroud") or {}
        if (not result.get("reveal") or not audit.get("cells") or not audit.get("final_cells")
                or "changes" not in audit or not audit.get("refresh_us")):
            raise ValueError("Missing full map reveal or subsequent shroud commits")
    if getattr(args, "ecs_workers", None) is not None:
        for group in ("navigation", "fog", "shroud"):
            work = result.get("ecs_work", {}).get(group, {})
            if not {"limit", "batches", "submissions", "assisted", "items", "offloaded"} <= work.keys():
                raise ValueError(f"Missing {group} ECS counters")
            if (work["limit"] > args.ecs_workers or work["offloaded"] > work["items"] or
                    work["assisted"] > work["batches"] or work.get("join_us", 0) > work.get("elapsed_us", 0) or
                    (not work["limit"] and (work["offloaded"] or work["assisted"] or work["submissions"]))):
                raise ValueError(f"Unexpected {group} ECS counters")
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
        if getattr(args, "building_load", False):
            if args.scene == "base" and checkpoints[0]["buildings"] < 30:
                raise ValueError("Building load requires 30 starting structures")
            if len(set(re.findall(r"\btime_min=(\d+)", log))) < 2:
                raise ValueError("No observed change in daylight time")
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
    saved = parser.add_mutually_exclusive_group()
    saved.add_argument("--compare-pipelines", type=Path, nargs="+", metavar="RUN",
                       help="compare saved --frame-pipeline run directories offline, excluding 32 warmup ticks")
    saved.add_argument("--inspect-pipeline", type=Path, metavar="RUN",
                       help="validate one saved --frame-pipeline capture without launching the game")
    parser.add_argument("--game", type=Path, help="stock YR data directory")
    parser.add_argument("--exe", type=Path, help="YR_ZEP_BENCHMARK=ON executable")
    parser.add_argument("--gpu", choices=("high-performance", "power-saving"), default="high-performance",
                        help="DXGI preference, applied only to the benchmark subprocess")
    parser.add_argument("--atlas", action="store_true", help="explicitly enable the VXL atlas and shared models")
    parser.add_argument("--engine-defaults", action="store_true",
                        help="leave VXL switches unset and verify that shared models and the atlas are active")
    parser.add_argument("--share-models", action="store_true", help="enable shared immutable VXL models")
    parser.add_argument("--expect-gpu", help="reject results unless the logged GPU contains this text")
    parser.add_argument("--scene", choices=SCENES, default="zep", help="takeoff, patrol, combat, base production, AI skirmish, naval battle or pose load")
    parser.add_argument("--audit-buildings", action="store_true",
                        help="observe local and enemy construction during offline skirmish warmup and save game frames")
    parser.add_argument("--map-side", type=int, default=200,
                        help="square combat map side (64..240, default 200), keeping combat centered")
    parser.add_argument("--count", type=int, default=100, help="1..1000 (default 100)")
    parser.add_argument("--frames", type=int, help="30..1200 (default 512 for patrol/combat, 30 otherwise)")
    parser.add_argument("--min-fps", type=int, default=0, help="stop below this FPS over 4s (0 disables)")
    parser.add_argument("--uncapped", action="store_true",
                        help="measure offline throughput with local delay disabled and DXGI sync interval zero")
    parser.add_argument("--width", type=int, default=1920)
    parser.add_argument("--height", type=int, default=1080)
    parser.add_argument("--quality", choices=("legacy", "off", "full"), default="legacy")
    parser.add_argument("--building-load", action="store_true",
                        help="full-quality base/skirmish with YRDepth.bin, moving sun and a denser S1 base")
    parser.add_argument("--render-workers", type=int, choices=range(5),
                        help="set the render preparation worker cap in the benchmark process only (0 for serial)")
    parser.add_argument("--ecs-workers", type=int, choices=range(5),
                        help="test the ECS simulation path (0 for serial, unset for the original path)")
    parser.add_argument("--fog", action="store_true",
                        help="combat/patrol only: enable mission fog and retain normal local vision")
    parser.add_argument("--reveal", action="store_true",
                        help="with --fog, reveal the map once at tick 64 and record the ordered shadow frames")
    parser.add_argument("--frame-pipeline", "--pipeline", choices=("sync", "sealed", "staged", "overlap"),
                        help="report observed handoffs for synchronous, sealed, staged or logic-overlapped battle rendering")
    parser.add_argument("--color", choices=("rgb565", "rgb888"),
                        help="set [Video] UseRGB888 in the temporary ra2md.ini and verify actual composite coverage")
    parser.add_argument("--no-shadows", action="store_true")
    parser.add_argument("--uncompressed-effects", action="store_true",
                        help="disable battlefield effect compression only in the temporary game directory")
    parser.add_argument("--output", type=Path, default=Path("build/zep-results"))
    parser.add_argument("--compare-present", choices=("ABBA", "BAAB"),
                        help="combat only: alternate synchronous A / single-slot B in 12-frame blocks")
    parser.add_argument("--timeout", type=int, default=420)
    args = parser.parse_args()
    if args.compare_pipelines or args.inspect_pipeline:
        if args.game or args.exe:
            parser.error("offline pipeline analysis uses existing captures only, omit --game and --exe")
        try:
            runs = args.compare_pipelines or [args.inspect_pipeline]
            print(json.dumps(compare_pipelines(runs, inspect=bool(args.inspect_pipeline)), indent=2))
        except (OSError, ValueError, KeyError, TypeError) as error:
            parser.error(f"Cannot compare pipeline captures: {error}")
        return
    if not args.game or not args.exe:
        parser.error("--game and --exe are required to run a benchmark")
    if args.fog and args.scene not in ("combat", "patrol"):
        parser.error("--fog requires combat or patrol")
    if args.reveal and not args.fog:
        parser.error("--reveal requires --fog")
    if args.audit_buildings and args.scene != "skirmish":
        parser.error("--audit-buildings requires --scene skirmish")
    if args.building_load and (args.quality != "full" or args.scene not in ("base", "skirmish")):
        parser.error("--building-load requires --quality full and --scene base or skirmish")
    if args.building_load and not (args.game / "YRDepth.bin").is_file():
        parser.error("--building-load requires YRDepth.bin in the selected game directory")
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
    if args.compare_present and (args.scene != "combat" or (args.frames - 32) % 48):
        parser.error("--compare-present requires combat with 32 warmup frames and complete 48-frame cycles")
    if args.compare_present and args.frame_pipeline:
        parser.error("--frame-pipeline and --compare-present select different presentation policies")
    if args.uncapped and args.compare_present:
        parser.error("--compare-present requires normal local pacing")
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
    if args.uncapped and b"YR_ZEP_BENCH_UNCAPPED" not in binary:
        parser.error("rebuild the offline benchmark with --uncapped support")
    if args.fog and b"YR_ZEP_BENCH_FOG" not in binary:
        parser.error("rebuild with local vision support for --fog")
    if args.reveal and b"YR_ZEP_BENCH_REVEAL" not in binary:
        parser.error("rebuild with the full map reveal benchmark")
    if args.audit_buildings and b"YR_ZEP_BENCH_BUILDINGS" not in binary:
        parser.error("rebuild with the building audit")
    if args.ecs_workers is not None and b"bench-ecs:" not in binary:
        parser.error("rebuild with measured ECS worker counters for --ecs-workers")
    if args.frame_pipeline and b"world_sealed" not in binary:
        parser.error("rebuild with frame pipeline counters for --frame-pipeline")
    if args.frame_pipeline == "overlap" and any(key.encode("ascii") not in binary for key in OVERLAP_FIELDS):
        parser.error("rebuild with frame overlap counters for --pipeline overlap")
    if args.render_workers is not None and "YR_X64_RENDER_WORKERS".encode("utf-16le") not in binary:
        parser.error("rebuild with the render preparation worker option")
    if args.compare_present and b"YR_ZEP_BENCH_PRESENT_ORDER" not in binary:
        parser.error("rebuild yr_game_x64 with YR_ZEP_BENCHMARK=ON for presentation comparisons")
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
        if args.building_load:
            args.depth_sha256 = hashlib.sha256((root / "YRDepth.bin").read_bytes()).hexdigest()
        env = {k: v for k, v in os.environ.items() if not k.upper().startswith("YR_")}
        env.update(pipeline_environment(args.frame_pipeline))
        env["LOCALAPPDATA"] = str(root)
        env["YR_X64_GPU_PREFERENCE"] = args.gpu
        if args.render_workers is not None:
            env["YR_X64_RENDER_WORKERS"] = str(args.render_workers)
        if args.ecs_workers is not None:
            env["YR_X64_ECS_WORKERS"] = str(args.ecs_workers)
        if not args.engine_defaults:
            env["YR_X64_VXL_ATLAS"] = "1" if args.atlas else "0"
            env["YR_X64_VXL_SHARED_MODELS"] = "1" if args.share_models else "0"
        env["YR_ZEP_BENCH_SCENE"] = str(SCENES.index(args.scene))
        env["YR_ZEP_BENCH_FRAMES"] = str(args.frames)
        env["YR_ZEP_BENCH_MIN_FPS"] = str(args.min_fps)
        if args.uncapped:
            env["YR_ZEP_BENCH_UNCAPPED"] = "1"
        if args.fog:
            env["YR_ZEP_BENCH_FOG"] = "1"
        if args.reveal:
            env["YR_ZEP_BENCH_REVEAL"] = "1"
        if args.audit_buildings:
            env["YR_ZEP_BENCH_BUILDINGS"] = "1"
        if args.compare_present:
            env["YR_ZEP_BENCH_PRESENT_ORDER"] = args.compare_present
            env["YR_X64_DEFER_PRESENT"] = "1"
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
            for name in ("spawn.ini", "ra2md.ini", "ZEPBENCH.MAP", "Debug/debug.log", "zep-checkpoints.csv", "zep-frames.csv", "vxl-counters.csv", "except.txt", "Debug/except.txt"):
                if (root / name).is_file():
                    shutil.copyfile(root / name, out / Path(name).name)
            if args.audit_buildings:
                for shot in root.glob("building-?-???.bmp"):
                    shutil.copyfile(shot, out / shot.name)
    report(args, out, stopped)


if __name__ == "__main__":
    main()
