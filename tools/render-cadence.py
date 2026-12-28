# SPDX-License-Identifier: GPL-3.0-or-later
"""Summarize x64 HUD cadence without running the game or mixing capture batches."""

import argparse
import csv
import json
import math
from array import array
from collections import Counter, defaultdict
from pathlib import Path


REQUIRED = {"pid", "match", "frame", "hud_interval_us", "work_us", "presents", "present_interval_us", "auto_save_us"}
COUNTERS = ("presents", "present_deferred", "present_fallback", "borrow_timeout", "draw_skipped",
            "source_failed", "full_redraws", "terrain_budget_drops", "terrain_compactions",
            "shadow_jobs", "shadow_workers", "shadow_ready", "shadow_late")
BUILDING = ("shadow_project_us", "shadow_warm_us", "shadow_batch_us")
TIMINGS = ("work_us", "present_interval_us", "present_us", "submit_us", "logic_us", "render_us",
           "scene_raster_us", "sync_us", "mouse_wait_us", "raster_upload_bins_us",
           "terrain_compact_us", "present_probe_us", "present_overlap_us", "present_retry_us",
           "building_preparation_us")
EVENT_TIMINGS = {"terrain_compact_us", "present_probe_us", "present_overlap_us", "present_retry_us"}
PACING = ("pacing_mode", "pacing_budget_us", "pacing_restart", "pacing_waits", "pacing_early_us",
          "pacing_late_us", "pacing_overrun_us", "wake_to_input_us", "input_to_present_us")
MODES = ("inactive", "original", "deadline", "fallback")


def records(lines):
    """Only consume the numeric cadence table, including repeated log sections."""
    columns = None
    section = None
    for number, raw in enumerate(lines, 1):
        line = raw.strip()
        if not line:
            continue
        if line.startswith("["):
            section, columns = line, None
            continue
        if section not in (None, "[cadence]"):
            continue
        if line.startswith("pid,match,frame,hud_interval_us,"):
            columns = line.split(",")
            if not REQUIRED.issubset(columns) or len(set(columns)) != len(columns):
                raise ValueError(f"line {number} has an invalid cadence header")
            if any(k in columns for k in PACING) and not all(k in columns for k in PACING):
                raise ValueError(f"line {number} has an incomplete pacing header")
            continue
        if columns is None:
            continue
        fields = line.split(",")
        if len(fields) != len(columns) or not all(f.isascii() and f.isdigit() and len(f) <= 10 for f in fields):
            raise ValueError(f"line {number} has incomplete or invalid cadence data")
        row = dict(zip(columns, map(int, fields)))
        if "pacing_mode" in row:
            mode, budget = row["pacing_mode"], row["pacing_budget_us"]
            if mode >= len(MODES) or budget not in range(0, 96001, 16000) or bool(mode) != bool(budget):
                raise ValueError(f"line {number} has an invalid pacing mode or budget")
        yield row


def quantiles(values):
    n = len(values)
    if not n:
        return {"n": 0}
    values = sorted(values)
    # Nearest rank. Do not present one outlier as a measured tail quantile.
    return dict(n=n, p50=values[(n - 1) // 2], p95=values[(95 * n - 1) // 100] if n >= 20 else None,
                p99=values[(99 * n - 1) // 100] if n >= 100 else None, max=values[-1])


def distribution(values, fps):
    stats = quantiles(values)
    if values:
        over = sum(v * fps > 1_000_000 for v in values)
        stats.update(over_budget=over, over_percent=round(100 * over / len(values), 2))
    return stats


class Pacing:
    """Separate the end of tick N from the draw at the start of N+1."""
    def __init__(self):
        self.counts = Counter()
        self.times = defaultdict(lambda: array("Q"))
        self.worst = None

    def add(self, row, prev, after_save):
        self.counts["ticks"] += 1
        self.counts["waits"] += row["pacing_waits"]
        self.counts["restarts"] += row["pacing_restart"]
        self.counts["overruns"] += bool(row["pacing_overrun_us"])
        for k in ("pacing_early_us", "pacing_late_us", "pacing_overrun_us"):
            self.times[k].append(row[k])
        if row["presents"] == 1 and row["input_to_present_us"]:
            self.times["input_to_present_us"].append(row["input_to_present_us"])
        budget = row["pacing_budget_us"]
        gap = row["present_interval_us"]
        # Never bridge disjoint captures, speed changes, multiple draws or missing calls.
        if (not prev or after_save or prev["auto_save_us"] or prev["frame"] + 1 != row["frame"]
                or prev.get("pacing_mode") != row["pacing_mode"] or prev["pacing_budget_us"] != budget
                or not gap or prev["presents"] != 1 or row["presents"] != 1
                or not prev["input_to_present_us"] or not row["input_to_present_us"]):
            return
        # Gap = distance between input starts + change in time to first accepted Present.
        change = row["input_to_present_us"] - prev["input_to_present_us"]
        start_gap = gap - change
        if start_gap <= 0:
            return
        self.counts["pairs"] += 1
        self.counts["present_late_2ms"] += gap > budget + 2000
        self.counts["input_late_2ms"] += start_gap > budget + 2000
        self.times["wake_to_input_us"].append(row["wake_to_input_us"])
        self.times["input_error_us"].append(abs(start_gap - budget))
        self.times["draw_change_us"].append(abs(change))
        self.times["present_error_us"].append(abs(gap - budget))
        if row["hud_interval_us"]:
            self.times["hud_error_us"].append(abs(row["hud_interval_us"] - budget))
        if self.worst is None or gap > self.worst["present_interval_us"]:
            self.worst = {k: row[k] for k in ("frame", "present_interval_us", "hud_interval_us",
                          "wake_to_input_us", "input_to_present_us", "render_us", "submit_us", "scene_raster_us")
                          if k in row}
            self.worst.update(input_interval_us=start_gap, draw_delta_us=change,
                              previous_late_us=prev["pacing_late_us"], previous_overrun_us=prev["pacing_overrun_us"])

    def result(self, mode, budget):
        timing = {}
        for k, values in self.times.items():
            timing[k] = quantiles(values)
            timing[k]["mean"] = round(sum(values) / len(values), 2)
        return dict(mode=MODES[mode], budget_us=budget, counts=dict(self.counts),
                    mean_waits=round(self.counts["waits"] / self.counts["ticks"], 3),
                    timing=timing, worst_gap=self.worst)


class Batch:
    def __init__(self):
        self.counts = Counter()
        self.all = defaultdict(lambda: array("Q"))
        self.normal = defaultdict(lambda: array("Q"))
        self.after_save = False
        self.first = self.last = None
        self.drop = self.worst_redraw = None
        self.pacing = defaultdict(Pacing)
        self.previous = None

    def correlate_terrain(self, row):
        if "terrain_pressure" in row:
            pressure = row["terrain_pressure"]
            self.counts["pressure_rows"] += bool(pressure)
            self.counts["growth_pressure_rows"] += bool(pressure & 2)  # TerrainHistory::Growth
        # Expiry takes effect on a *subsequent* background draw. Report only
        # adjacent observed frames, without attributing every redraw to it.
        if self.drop and row["frame"] == self.drop["frame"] + 1 and "full_redraws" in row:
            self.counts["observed_after_drop"] += 1
            if row["full_redraws"]:
                self.counts["redraw_after_drop"] += 1
                previous = self.worst_redraw
                if not previous or row.get("render_us", 0) > previous.get("render_us", 0):
                    self.worst_redraw = dict(self.drop, next_frame=row["frame"])
                    for key in ("redraw_reasons", "render_us", "work_us", "present_interval_us"):
                        if key in row:
                            self.worst_redraw[key] = row[key]
        self.drop = None
        if row.get("terrain_budget_drops"):
            self.counts["drop_rows"] += 1
            self.drop = {k: row[k] for k in ("frame", "terrain_pressure", "terrain_commands",
                                             "terrain_growth", "terrain_compactions") if k in row}

    def add(self, row, start):
        save = row["auto_save_us"] > 0
        accepted = row["presents"] > 0
        after_save = self.after_save
        self.after_save = save or (after_save and not accepted)
        prev, self.previous = self.previous, row
        if row["frame"] < start:
            return
        if not save and row.get("pacing_mode"):
            self.pacing[row["pacing_mode"], row["pacing_budget_us"]].add(row, prev, after_save)
        if self.first is None:
            self.first = row["frame"]
        self.last = row["frame"]
        self.correlate_terrain(row)
        self.counts["rows"] += 1
        for key in COUNTERS:
            if key in row:
                self.counts[key] += row[key]
        interval = row["present_interval_us"]
        self.counts["save_rows"] += save
        self.counts["no_present_rows"] += not accepted
        self.counts["multi_present_rows"] += row["presents"] > 1
        self.all["work_us"].append(row["work_us"])
        # The engine keeps the longest accepted gap per HUD row. A skipped
        # presentation has no interval. A save can also span the next gap.
        if accepted and interval:
            self.all["present_interval_us"].append(interval)
            if not save and not after_save:
                self.normal["present_interval_us"].append(interval)
        if save:
            self.all["auto_save_us"].append(row["auto_save_us"])
        else:
            # Time the complete preparation on the owner. A batch includes
            # inline work and late fallback; never add per-worker CPU times.
            if all(k in row for k in BUILDING):
                self.normal["building_preparation_us"].append(sum(row[k] for k in BUILDING))
            for key in TIMINGS:
                if key == "present_interval_us" or key not in row:
                    continue
                # Only sample measurable event durations. Zero also
                # covers sub-microsecond calls and ticks without an event.
                if key in EVENT_TIMINGS and not row[key]:
                    continue
                self.normal[key].append(row[key])

    def result(self, fps):
        def summarize(series, keys):
            return {k: distribution(series.get(k, ()), fps) for k in keys}
        result = dict(first=self.first, last=self.last, counts=dict(self.counts), worst_redraw=self.worst_redraw,
                      all_us=summarize(self.all, ("work_us", "present_interval_us", "auto_save_us")),
                      excluding_saves_us=summarize(self.normal, TIMINGS))
        if self.pacing:
            result["pacing"] = [p.result(*key) for key, p in sorted(self.pacing.items())]
        return result


UPLOADS = ("command", "row", "image", "table", "bin", "high_table")
DISPATCH = {f"{prefix}_{suffix}" for prefix in ("raster", *(f"{part}_upload" for part in UPLOADS))
            for suffix in ("switches", "wait_mask")}
# KWAIT_REASON bit positions. Keep the original mask for newer or unknown reasons.
WAIT_BITS = {0: "Executive", 4: "DelayExecution", 6: "UserRequest", 27: "WrResource", 28: "WrPushLock",
             29: "WrMutex", 30: "WrQuantumEnd", 31: "WrDispatchInt", 32: "WrPreempted", 33: "WrYieldExecution",
             34: "WrFastMutex", 35: "WrGuardedMutex", 37: "WrAlertByThreadId", 38: "WrDeferredPreempt"}


def wait_reasons(mask):
    bits = int(mask, 16)
    while bits:
        bit = (bits & -bits).bit_length() - 1
        yield WAIT_BITS.get(bit, f"bit_{bit}")
        bits &= bits - 1


def dispatch_sample(row, prefix, line):
    count, mask = int(row[prefix + "_switches"]), int(row[prefix + "_wait_mask"])
    if count < (-1 if prefix == "raster" else 0) or not 0 <= mask < 2 ** 64:
        raise ValueError(f"invalid {prefix} dispatch data at line {line}")
    return count, hex(mask)


def attach_uploads(path, results, frames, fps):
    """Join the optional submission trace on exact cadence rows. Never align by line number."""
    columns = {"pid", "match", "frame", "mode", "upload_previous", "upload_action", "upload_slot",
               "upload_spare_bytes", "upload_probe_us"}
    columns.update(f"{part}_upload_{suffix}" for part in UPLOADS for suffix in ("bytes", "us", "cycles"))
    batches = {}
    for result in results:
        key = result["pid"], result["match"]
        if key in batches or result["run"] != 1:
            raise ValueError("ambiguous pid/match in cadence log, select a single capture")
        batches[key] = result
    timings = defaultdict(lambda: defaultdict(lambda: array("d")))
    found = set()
    with path.open(encoding="utf-8-sig", newline="") as stream:
        rows = csv.DictReader(stream)
        if not columns.issubset(rows.fieldnames or ()) or len(set(rows.fieldnames)) != len(rows.fieldnames):
            raise ValueError(f"{path} has an invalid or legacy sprite trace header")
        dispatch = bool(DISPATCH.intersection(rows.fieldnames))
        if dispatch and not DISPATCH.issubset(rows.fieldnames):
            raise ValueError(f"{path} has an incomplete dispatch header")
        for row in rows:
            if None in row or None in row.values():
                raise ValueError(f"{path} has an incomplete sprite row at line {rows.line_num}")
            key = int(row["pid"]), int(row["match"])
            index = (*key, int(row["frame"]))
            if index not in frames:
                continue
            report = batches[key].get("sprite_uploads")
            if report is None:
                report = batches[key]["sprite_uploads"] = dict(
                    file=str(path), frames=0, modes=Counter(), previous=Counter(), actions=Counter(),
                    spare_peak_bytes=0, bytes=Counter(), slowest={})
            report["modes"][row["mode"]] += 1
            if index not in found:
                found.add(index)
                report["frames"] += 1
            # One HUD interval can contain multiple submissions or a cached repaint.
            if row["mode"] != "gpu":
                continue
            probe, spare = float(row["upload_probe_us"]), int(row["upload_spare_bytes"])
            if not math.isfinite(probe) or probe < 0 or spare < 0 or row["upload_slot"] not in ("0", "1"):
                raise ValueError(f"invalid upload probe at line {rows.line_num}")
            prior, action = row["upload_previous"], row["upload_action"]
            report["previous"][prior] += 1
            report["actions"][action] += 1
            report["spare_peak_bytes"] = max(report["spare_peak_bytes"], spare)
            timings[key]["probe"].append(probe)
            if dispatch:
                switches, mask = dispatch_sample(row, "raster", rows.line_num)
                if "dispatch" not in report:
                    report["dispatch"] = dict(observed=0, unavailable=0, switched=0,
                                              masks=Counter(), uploads_ge_1ms=Counter(), slow_masks=Counter(),
                                              slow_wait_reasons=Counter())
                profile = report["dispatch"]
                if switches < 0:
                    profile["unavailable"] += 1
                else:
                    profile["observed"] += 1
                    profile["switched"] += bool(switches)
                    if switches:
                        profile["masks"][mask] += 1
            for part in UPLOADS:
                prefix = f"{part}_upload_"
                size, us, cycles = int(row[prefix + "bytes"]), float(row[prefix + "us"]), int(row[prefix + "cycles"])
                if size < 0 or not math.isfinite(us) or us < 0 or cycles < -1:
                    raise ValueError(f"invalid {part} upload at line {rows.line_num}")
                if dispatch:
                    count, reasons = dispatch_sample(row, part + "_upload", rows.line_num)
                report["bytes"][part] += size
                if not size:
                    continue
                if dispatch and us >= 1000:
                    outcome = "unavailable" if switches < 0 else "switched" if count else "uninterrupted"
                    profile["uploads_ge_1ms"][outcome] += 1
                    if switches >= 0 and count:
                        profile["slow_masks"][reasons] += 1
                        profile["slow_wait_reasons"].update(wait_reasons(reasons))
                timings[key][part].append(us)
                worst = report["slowest"].get(part)
                if not worst or us > worst["us"]:
                    work, gap, save = frames[index]
                    report["slowest"][part] = dict(frame=index[2], bytes=size, us=us,
                        cycles=cycles if cycles >= 0 else None, previous=prior, action=action,
                        work_us=work, present_interval_us=gap, save=save)
                    if dispatch:
                        report["slowest"][part].update(switches=count if switches >= 0 else None,
                                                       wait_mask=reasons if switches >= 0 else None)
    if not found:
        raise ValueError(f"{path} has no matching pid, match and frame in the selected cadence data")
    for key, times in timings.items():
        batches[key]["sprite_uploads"]["elapsed_us"] = {k: distribution(v, fps) for k, v in times.items()}


def analyze(path, fps, start=0, end=None, sprite_trace=None):
    batches = {}
    frames = {}
    runs = Counter()
    last = {}
    with path.open("r", encoding="utf-8-sig", errors="replace") as stream:
        for row in records(stream):
            key = row["pid"], row["match"]
            # A single user-supplied CSV can be appended by later sessions.
            if key not in last or row["frame"] < last[key]:
                runs[key] += 1
            last[key] = row["frame"]
            if end is None or row["frame"] <= end:
                group = (*key, runs[key])
                if group not in batches:
                    batches[group] = Batch()
                batches[group].add(row, start)
                if sprite_trace and row["frame"] >= start:
                    index = (*key, row["frame"])
                    if index in frames:
                        raise ValueError("duplicate cadence frame, cannot align sprite trace")
                    frames[index] = row["work_us"], row["present_interval_us"], bool(row["auto_save_us"])
    results = [dict(file=str(path), pid=pid, match=match, run=run, fps=fps, **batch.result(fps))
               for (pid, match, run), batch in batches.items() if batch.first is not None]
    if not results:
        raise ValueError("no cadence rows in the selected range")
    if sprite_trace:
        attach_uploads(sprite_trace, results, frames, fps)
    return results


def show(result):
    print(f"{result['file']}  pid={result['pid']}  match={result['match']}  run={result['run']}  "
          f"frames={result['first']}..{result['last']}  fps={result['fps']}")
    print(" ".join(f"{k}={v}" for k, v in result["counts"].items()))
    for pace in result.get("pacing", ()):
        print(f"Pacing  {pace['mode']}  target_us={pace['budget_us']}  mean_waits={pace['mean_waits']}  " +
              " ".join(f"{k}={v}" for k, v in pace["counts"].items()))
        print("  P95  " + " ".join(f"{k}={v['p95']}" for k, v in pace["timing"].items() if v["p95"] is not None))
        if pace["worst_gap"]:
            print("  Longest adjacent interval  " + " ".join(f"{k}={v}" for k, v in pace["worst_gap"].items()))
    if capture := result.get("sprite_uploads"):
        print(f"Sprite trace   frames={capture['frames']}  modes={dict(capture['modes'])}  "
              f"previous={dict(capture['previous'])}  actions={dict(capture['actions'])}  "
              f"spare_peak_bytes={capture['spare_peak_bytes']}")
        if profile := capture.get("dispatch"):
            print(f"Dispatch  observed={profile['observed']}  unavailable={profile['unavailable']}  "
                  f"switched={profile['switched']}  uploads_ge_1ms={dict(profile['uploads_ge_1ms'])}  "
                  f"slow_wait_reasons={dict(profile['slow_wait_reasons'])}")
        for part, worst in capture["slowest"].items():
            print(f"  {part:<10} total_bytes={capture['bytes'][part]}  slowest " +
                  " ".join(f"{k}={v}" for k, v in worst.items()))
    if result["worst_redraw"]:
        print("Highest render time after a terrain drop  " +
              " ".join(f"{k}={v}" for k, v in result["worst_redraw"].items()))
    print(f"{'metric (us)':<31}{'n':>9}{'P50':>10}{'P95':>10}{'P99':>10}{'max':>11}{'over %':>10}")
    for group, prefix in (("all_us", "all "), ("excluding_saves_us", "")):
        if group == "all_us" and not result["counts"]["save_rows"] and all(
                result[group][k] == result["excluding_saves_us"][k] for k in ("work_us", "present_interval_us")):
            continue
        if group == "excluding_saves_us":
            print("Excluding saves and the first subsequent presentation gap")
        for key, stat in result[group].items():
            if not stat["n"] and key not in ("present_interval_us", "work_us"):
                continue
            fields = ("n", "p50", "p95", "p99", "max", "over_percent")
            labels = ["-" if stat.get(f) is None else str(stat[f]) for f in fields]
            print(f"{prefix + key:<31}" + "".join(v.rjust(w) for v, w in zip(labels, (9, 10, 10, 10, 11, 10))))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("files", type=Path, nargs="+", help="debug.log or cadence CSV")
    parser.add_argument("--fps", type=int, default=60, help="target frame rate for the budget (default 60)")
    parser.add_argument("--start", type=int, default=0, help="first included simulation frame")
    parser.add_argument("--end", type=int, help="last included simulation frame")
    parser.add_argument("--json", action="store_true", help="emit machine-readable summaries")
    parser.add_argument("--sprite-trace", type=Path, help="match YR_X64_GPU_SPRITE_TRACE to one cadence file")
    args = parser.parse_args()
    if args.fps <= 0 or args.start < 0 or (args.end is not None and args.end < args.start):
        parser.error("expected a positive fps and an ordered nonnegative frame range")
    if args.sprite_trace and len(args.files) != 1:
        parser.error("--sprite-trace requires exactly one cadence file")
    results = []
    for path in args.files:
        try:
            results.extend(analyze(path, args.fps, args.start, args.end, args.sprite_trace))
        except (OSError, ValueError, csv.Error) as error:
            parser.error(f"{path}  {error}")
    if args.json:
        print(json.dumps(results, ensure_ascii=False, indent=2))
    else:
        for result in results:
            show(result)


if __name__ == "__main__":
    main()
