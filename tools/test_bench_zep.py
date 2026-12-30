# SPDX-License-Identifier: GPL-3.0-or-later
import configparser
import csv
import hashlib
import json
import importlib.util
import runpy
from pathlib import Path
from types import SimpleNamespace
import tempfile
import unittest
from unittest import mock

spec = importlib.util.spec_from_file_location("bench_zep", Path(__file__).with_name("bench-zep.py"))
bench = importlib.util.module_from_spec(spec)
spec.loader.exec_module(bench)


class VxlBenchmarkTests(unittest.TestCase):
    def test_offline_pacing_must_cover_each_tick(self):
        marker = "bench-pacing: no local wait, sync interval 0"
        tick = dict(tick=1, uncapped_wait=1, uncapped_present=1)
        bench.check_pacing(False, [dict(tick=1)], "")
        bench.check_pacing(True, [tick], marker)
        for flags in (dict(uncapped_wait=0), dict(uncapped_present=0), dict(uncapped_present=2)):
            with self.assertRaisesRegex(ValueError, "tick 2"):
                bench.check_pacing(True, [tick, {**tick, **flags, "tick": 2}], marker)
        for mode, rows, log in ((False, [tick], ""), (True, [tick], ""), (True, [], marker)):
            with self.assertRaises(ValueError):
                bench.check_pacing(mode, rows, log)

    def test_skirmish_viewer_construction(self):
        import struct
        # Four actual views alternate local/foreign. Unwatched houses still
        # report their foundations so a hidden off-camera base is detected.
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp)
            lines = ["bench-buildings: local=0 fog=1 visionary=1"]
            owners = [0, 1, 0, 2, 3, 4, 5, 6, 7]
            for ident, owner in enumerate(owners, 1):
                key = f"id={ident} type=POWER owner={owner}"
                lines.append(f"bench-building-in: {key} frame=2 count=3 ready=0 placed=0 "
                             "mapped=1 visible=1 shroud=0 fogged=0")
                for due, age, draw, stage in ((4, 5, 6, 0), (24, 24, 21, 1), (54, 54, 51, 0)):
                    body = int(due == 54)
                    if body:
                        lines.append(f"bench-building-open: {key} frame=50 stage=2")
                    if ident <= 4:
                        lines.append(f"bench-building-draw: {key} frame={draw} stage={stage} "
                                     f"image={1-body} placed={body} visual=0")
                        lines.append(f"bench-building-shot: id={ident} phase={ident} due={due} "
                                     f"age={age} draw={draw} ok=1")
                        (path / f"building-{ident}-{due:03}.bmp").write_bytes(
                            struct.pack("<2sI4xIIiiHHII16xI", b"BM", 58, 54, 40, 1, 1, 1, 24, 0, 4, 0))
            log = "\n".join(lines)
            result = bench.check_buildings(log, path)
            self.assertEqual((result["entered"], result["activated"], result["enemy"]), (9, 9, 7))
            self.assertEqual([v["stages"] for v in result["views"]], [2] * 4)
            for before, after in (("fogged=0", "fogged=1"), ("frame=50", "frame=2"), ("stage=2", "stage=0"),
                                  ("stage=1", "stage=0"), ("image=0", "image=-1"), ("ok=1", "ok=0"),
                                  ("age=5 draw=6", "age=4 draw=6"), ("draw=21", "draw=6"),
                                  ("frame=6 stage=0 image=1", "frame=6 stage=0 image=-1"),
                                  ("phase=1", "phase=2"), ("owner=7", "owner=6")):
                with self.subTest(after=after), self.assertRaises(ValueError):
                    bench.check_buildings(log.replace(before, after), path)
            (path / "building-2-054.bmp").write_bytes(b"BM")
            with self.assertRaisesRegex(ValueError, "Invalid building capture"):
                bench.check_buildings(log, path)

    def test_fog_changes_only_the_generated_mission(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            args = SimpleNamespace(scene="combat", count=100, width=1920, height=1080,
                                   no_shadows=False, uncompressed_effects=False)
            bench.write_scene(args, root)
            path = root / "ZEPBENCH.MAP"
            baseline = path.read_text(encoding="ascii")
            args.fog = True
            bench.write_scene(args, root)
            updated = path.read_text(encoding="ascii")
            self.assertEqual(updated, baseline + "\n[General]\nFogOfWar=yes\n")
            self.assertEqual(updated.count("[General]"), 1)
            with self.assertRaisesRegex(ValueError, "Local fog"):
                bench.validate(args, {}, [], "")

    def test_reveal_audit_needs_actual_commits(self):
        log = "bench-shroud: cells=421 reused=377 digest=10012345678\n"
        self.assertEqual(bench.shroud_stats(log), dict(cells=421, reused=377, digest=10012345678))
        self.assertIsNone(bench.shroud_stats(""))
        full = log.rstrip() + " changes=15\nbench-shroud-final: cells=200 digest=18446744073709551612 reveal_us=910 refresh_us=23 refresh_cells=21"
        checked = bench.shroud_stats(full)
        self.assertEqual(checked["changes"], 15)
        self.assertEqual(checked["final_digest"], 18446744073709551612)
        self.assertEqual(checked["refresh_cells"], 21)
        with self.assertRaisesRegex(ValueError, "Invalid full map audit"):
            bench.shroud_stats(full.replace("refresh_cells=21", "refresh_cells=501"))
        with self.assertRaisesRegex(ValueError, "More prepared cells"):
            bench.shroud_stats(log.replace("reused=377", "reused=422"))
        with self.assertRaisesRegex(ValueError, "Missing full map"):
            bench.validate(SimpleNamespace(reveal=True), dict(reveal=True, shroud=dict(cells=0)), [], "")

    def test_ecs_scope_excludes_startup(self):
        log = ("ecs-work: group=fog limit=3 items=9999\n"
               "1 bench-ecs: group=fog limit=3 batches=7 submissions=2 assisted=1 items=32 offloaded=8\r\n"
               "2 bench-ecs: group=navigation limit=3 batches=0 submissions=0 assisted=0 items=0 offloaded=0\n"
               "3 bench-ecs: group=shroud limit=3 batches=1 submissions=3 assisted=1 items=200 offloaded=78 elapsed_us=123 join_us=14\n")
        work = bench.ecs_stats(log)
        self.assertEqual(work["fog"]["items"], 32)
        self.assertEqual(work["navigation"]["batches"], 0)
        self.assertEqual(work["shroud"]["join_us"], 14)
        with self.assertRaisesRegex(ValueError, "Unexpected shroud"):
            bench.validate(SimpleNamespace(ecs_workers=3), dict(ecs_work={
                **work, "shroud": {**work["shroud"], "join_us": 124}}), [], log)
        with self.assertRaisesRegex(ValueError, "Unexpected fog"):
            bench.validate(SimpleNamespace(ecs_workers=0), dict(ecs_work={
                **work, "navigation": {**work["navigation"], "limit": 0}}), [], log)
        with self.assertRaisesRegex(ValueError, "Missing navigation"):
            bench.validate(SimpleNamespace(ecs_workers=2), {}, [], "")

    def test_slow_intervals_match_prior_present_and_next_join(self):
        gaps = [1000] * 21
        gaps[2], gaps[-1] = 7000, 9000
        timing = [dict(present_us=0, input_to_present_us=100) for _ in range(22)]
        timing[2]["present_us"], timing[20]["present_us"] = 4000, 1000
        timing[3]["input_to_present_us"], timing[21]["input_to_present_us"] = 2100, 6000
        counts = [dict(overlap_join_us=0) for _ in timing]
        counts[3]["overlap_join_us"], counts[21]["overlap_join_us"] = 300, 600
        self.assertEqual(bench.slow_present_gaps(gaps, timing, counts), dict(samples=2, gap_mean_ms=8.0,
            previous_present_mean_ms=2.5, previous_present_majority=1, input_to_present_mean_ms=4.05,
            join_mean_ms=0.45))
        self.assertIsNone(bench.slow_present_gaps(gaps, timing, [])["join_mean_ms"])
        self.assertIsNone(bench.slow_present_gaps(gaps, timing[1:], counts))
        for field in ("present_deferred", "present_fallback", "present_retry_us"):
            with self.subTest(field=field):
                partial = timing.copy()
                partial[2] = dict(timing[2], **{field: 1})
                self.assertIsNone(bench.slow_present_gaps(gaps, partial, counts))
        timing[2].update(present_deferred=1, present_retry_us=3000, present_probe_us=1000)
        tail = bench.slow_present_gaps(gaps, timing, counts)
        self.assertEqual(tail["previous_present_mean_ms"], 2.0)
        self.assertEqual(tail["previous_present_majority"], 0)

    def test_frame_pipeline_selection_and_observation(self):
        self.assertEqual(bench.pipeline_environment(None), {})
        self.assertEqual(bench.pipeline_environment("sync"), {})
        self.assertEqual(bench.pipeline_environment("sealed"), {"YR_X64_SEALED_FRAME": "1"})
        self.assertEqual(bench.pipeline_environment("staged"), {
            "YR_X64_SEALED_FRAME": "1", "YR_X64_GPU_PREPARE": "2", "YR_X64_DEFER_PRESENT": "1"})
        self.assertEqual(bench.pipeline_environment("overlap"), {
            "YR_X64_SEALED_FRAME": "1", "YR_X64_DEFER_PRESENT": "1", "YR_X64_FRAME_OVERLAP": "1"})
        with self.assertRaises(ValueError):
            bench.pipeline_environment("unknown")
        with self.assertRaises(ValueError):
            bench.pipeline_stats("sealed", {"world_sealed": 1})
        counts = dict.fromkeys(bench.PIPELINE_FIELDS, 0)
        self.assertEqual(bench.pipeline_stats("staged", counts)["observed"], "sync")
        counts.update(world_sealed=6, overlay_unlocked=8, sidebar_refresh=2)
        self.assertEqual(bench.pipeline_stats("staged", counts)["observed"], "sealed")
        counts.update(bins_staged=4, bins_ready=2, bins_late=1, bins_changed=1)
        summary = bench.pipeline_stats("staged", counts)
        self.assertEqual(summary["observed"], "staged")
        self.assertEqual(summary["events"], counts)

    def test_overlap_requires_completed_work_and_current_counters(self):
        counts = dict.fromkeys(bench.PIPELINE_FIELDS, 0)
        with self.assertRaisesRegex(ValueError, "Missing frame overlap counters"):
            bench.pipeline_stats("overlap", counts)
        counts.update(dict.fromkeys(bench.OVERLAP_FIELDS, 0))
        self.assertEqual(bench.pipeline_stats("overlap", counts)["observed"], "sync")
        counts.update(world_sealed=4, overlap_started=3, overlap_discarded=3, overlap_busy=1)
        self.assertEqual(bench.pipeline_stats("overlap", counts)["observed"], "sealed")
        counts.update(overlap_completed=1, overlap_discarded=2, overlap_join_us=47, overlap_work_us=1820)
        result = bench.pipeline_stats("overlap", counts)
        self.assertEqual(result["observed"], "overlap")
        self.assertEqual(result["events"], counts)
        for missing in bench.OVERLAP_FIELDS:
            with self.subTest(missing=missing), self.assertRaisesRegex(ValueError, "Missing frame overlap counters"):
                bench.pipeline_stats("overlap", {key: value for key, value in counts.items() if key != missing})
        with self.assertRaisesRegex(ValueError, "Invalid frame overlap counters"):
            bench.pipeline_stats("overlap", dict(counts, overlap_completed=-1))

    def test_optional_pipeline_diagnostics_and_timing_bounds(self):
        counts = dict.fromkeys(bench.PIPELINE_FIELDS + bench.OVERLAP_FIELDS, 0)
        counts.update(world_sealed=1, overlap_started=1, overlap_completed=1, overlap_work_us=1200)
        counts.update(dict.fromkeys(bench.COLOR_COPY_FIELDS, 1))
        counts.update(overlap_schedule_us=80, overlap_before_join_us=700)
        self.assertEqual(bench.pipeline_stats("overlap", counts)["events"], counts)
        for missing in bench.OVERLAP_TIMING_FIELDS + bench.COLOR_COPY_FIELDS:
            with self.subTest(missing=missing):
                older = {key: value for key, value in counts.items() if key != missing}
                self.assertEqual(bench.pipeline_stats("overlap", older)["events"], older)
        for field in bench.OVERLAP_TIMING_FIELDS + bench.COLOR_COPY_FIELDS:
            for value in (-1, 0.5, True):
                with self.subTest(field=field, value=value), self.assertRaises(ValueError):
                    bench.pipeline_stats("overlap", dict(counts, **{field: value}))
        for value in (0, counts["overlap_work_us"]):
            bench.pipeline_stats("overlap", dict(counts, overlap_before_join_us=value))
        with self.assertRaisesRegex(ValueError, "overlap timing"):
            bench.pipeline_stats("overlap", dict(counts, overlap_before_join_us=1201))

    def test_saved_pipeline_checks_reported_events_and_enriches_older_summaries(self):
        counts = dict.fromkeys(bench.PIPELINE_FIELDS + bench.OVERLAP_FIELDS, 0)
        counts.update(world_sealed=1, overlap_started=1, overlap_completed=1, overlap_work_us=100)
        rows = [dict(tick=tick, **counts, overlap_schedule_us=10, overlap_before_join_us=50,
                     **dict.fromkeys(bench.COLOR_COPY_FIELDS, 1)) for tick in (1, 2)]
        old = bench.pipeline_stats("overlap", {key: value * 2 for key, value in counts.items()})
        checked = bench.checked_pipeline_capture(dict(old, render_size=[1920, 1080]), rows, 2)
        self.assertEqual(checked["render_size"], [1920, 1080])
        self.assertEqual(checked["events"]["overlap_schedule_us"], 20)
        self.assertEqual(checked["events"]["overlap_before_join_us"], 100)
        self.assertTrue(all(checked["events"][key] == 2 for key in bench.COLOR_COPY_FIELDS))
        self.assertNotIn("color_full_untracked", old["events"])
        self.assertEqual(bench.checked_pipeline_capture(checked, rows, 2), checked)
        for field, value in (("color_full_untracked", 1), ("overlap_schedule_us", 0),
                             ("world_copy_bytes", 1), ("world_color_seed", True),
                             ("unrecorded", 0)):
            with self.subTest(field=field), self.assertRaisesRegex(ValueError, "inconsistent"):
                bench.checked_pipeline_capture({**old, "events": {**old["events"], field: value}}, rows, 2)
        # Verify individual ticks, so positive totals cannot mask bad timing
        # or negative counts. Reported future fields must also match the CSV.
        future = {**old, "events": {**old["events"], "future_event": 3}}
        with_future = [{**row, "future_event": i} for i, row in enumerate(rows, 1)]
        self.assertEqual(bench.checked_pipeline_capture(future, with_future, 2)["events"]["future_event"], 3)
        for bad in ([dict(rows[0], overlap_before_join_us=101), dict(rows[1], overlap_before_join_us=0)],
                    [dict(rows[0], color_full_untracked=-1), dict(rows[1], color_full_untracked=3)],
                    [rows[1], rows[0]]):
            with self.subTest(bad=bad), self.assertRaises(ValueError):
                bench.checked_pipeline_capture(old, bad, 2)
        # The same compatibility applies to earlier sealed/staged captures.
        staged = bench.pipeline_stats("staged", {key: counts[key] * 2 for key in bench.PIPELINE_FIELDS})
        staged_rows = [{key: value for key, value in row.items() if key not in bench.OVERLAP_FIELDS
                        + bench.OVERLAP_TIMING_FIELDS} for row in rows]
        self.assertEqual(bench.checked_pipeline_capture(staged, staged_rows, 2)["events"]["world_color_seed"], 2)

    def test_pipeline_alias_and_child_environment_are_isolated(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / "ra2md.mix").touch()
            exe = root / "bench.exe"
            exe.write_bytes(b"YR_ZEP_BENCH_SCENE world_sealed " + " ".join(bench.OVERLAP_FIELDS).encode("ascii"))
            inherited = dict(YR_X64_GPU_PREPARE="2", YR_X64_FRAME_OVERLAP="0", yr_stale="1", KEEP_ME="yes")
            for option, mode in (("--pipeline", "overlap"), ("--frame-pipeline", "overlap"),
                                 ("--frame-pipeline", "staged"), ("--pipeline", "sync")):
                argv = ["bench-zep.py", "--game", str(root), "--exe", str(exe),
                        "--output", str(root / f"results-{option}-{mode}"), option, mode]
                with self.subTest(option=option, mode=mode), mock.patch.dict("os.environ", inherited), \
                        mock.patch("sys.argv", argv), mock.patch("subprocess.run") as launch, \
                        mock.patch.object(bench, "report") as report:
                    bench.main()
                    launch.assert_called_once()
                    env = launch.call_args.kwargs["env"]
                    self.assertEqual(env["KEEP_ME"], "yes")
                    self.assertNotIn("yr_stale", env)
                    for key in ("YR_X64_SEALED_FRAME", "YR_X64_GPU_PREPARE", "YR_X64_DEFER_PRESENT",
                                "YR_X64_FRAME_OVERLAP"):
                        self.assertEqual(env.get(key), bench.pipeline_environment(mode).get(key))
                    self.assertEqual(report.call_args.args[0].frame_pipeline, mode)
            exe.write_bytes(b"YR_ZEP_BENCH_SCENE world_sealed")
            with mock.patch("sys.argv", argv[:-1] + ["overlap"]), mock.patch("subprocess.run") as launch, \
                    mock.patch("sys.stderr"):
                with self.assertRaises(SystemExit):
                    bench.main()
                launch.assert_not_called()

    def test_pipeline_checks_actual_battle_resolution(self):
        log = ("[12:00:00] startup: build=t spawn=1 resolution=1920x1080 frame_cost=on\n"
               "[12:00:01] engine: Battle renderer GPU (manual) 1920x1080 CPU 1.00 ms GPU 0.50 ms\n")
        size = [1920, 1080]
        self.assertEqual(bench.pipeline_resolution(log, size), size)
        for bad in (log.replace("resolution=1920x1080", "resolution=2304x1296"),
                    log.replace("manual) 1920x1080", "manual) 2304x1296"),
                    log.replace("renderer GPU", "renderer CPU"), log.splitlines()[0],
                    log + "Battle renderer GPU (Auto) 800x600 CPU 1.00 ms"):
            with self.assertRaisesRegex(ValueError, "Expected GPU"):
                bench.pipeline_resolution(bad, size)

    def test_pipeline_cadence_requires_one_contiguous_session(self):
        rows = [dict(pid=1, match=3, frame=i+8, presents=1, input_to_present_us=1000+i,
                     present_deferred=i%2) for i in range(36)]
        cadence = bench.pipeline_cadence(rows, 36, 32)
        self.assertEqual(cadence["input_to_present"]["p50_ms"], 1.033)
        self.assertEqual(cadence["deferred"], 2)
        self.assertIsNone(cadence["building_preparation"])
        for row in rows:
            row.update(shadow_jobs=1, shadow_workers=1, shadow_ready=1, shadow_late=0, pacing_budget_us=16000,
                       shadow_project_us=0, shadow_warm_us=0, shadow_batch_us=0)
        rows[-1].update(shadow_project_us=1000, shadow_warm_us=500, shadow_batch_us=500)
        measured = bench.pipeline_cadence(rows, 36, 32)
        self.assertEqual(measured["pacing_budget"]["mean_ms"], 16)
        self.assertEqual(measured["shadows"]["shadow_ready"], 4)
        self.assertEqual(measured["building_preparation"]["mean_ms"], 0.5)
        self.assertEqual(measured["building_preparation"]["p50_ms"], 0)
        self.assertEqual(measured["building_preparation"]["p95_ms"], 2)
        self.assertIsNone(bench.pipeline_cadence(rows[:-1], 36, 32))
        match = [dict(pid=1, match=3, frame=i, presents=1, input_to_present_us=500) for i in range(7200+36)]
        match[32]["present_deferred"] = 1
        skirmish = bench.pipeline_cadence(match, 36, 32, "skirmish")
        self.assertEqual(skirmish["first_frame"], 7232)
        self.assertEqual(skirmish["samples"], 4)
        self.assertEqual(skirmish["deferred"], 0)
        self.assertIsNone(bench.pipeline_cadence(match, 36, 32, "combat"))
        for i, row in enumerate(match):
            row["match"] = 3 + (i + 1200) // 1800
        self.assertEqual(bench.pipeline_cadence(match, 36, 32, "skirmish")["first_frame"], 7232)
        background = match[:7200:5] + match[7200:]
        measured = bench.pipeline_cadence(background, 36, 32, "skirmish")
        self.assertEqual((measured["preroll"], measured["preroll_draws"], measured["first_frame"]),
                         (7200, 1440, 7232))
        for broken in (background[:-1], background[:-36] + background[-35:],
                       background[:2] + background[1:], background[:1] + background[2:5] + background[1:]):
            self.assertIsNone(bench.pipeline_cadence(broken, 36, 32, "skirmish"))
        match[600]["match"] = 3
        self.assertIsNone(bench.pipeline_cadence(match, 36, 32, "skirmish"))
        match[600]["match"] = 4
        match[2]["match"] = 9
        self.assertIsNone(bench.pipeline_cadence(match, 36, 32, "skirmish"))
        for key in ("pid", "match", "frame", "presents", "input_to_present_us"):
            self.assertIsNone(bench.pipeline_cadence(rows[:-1] + [{**rows[-1], key: 0}], 36, 32))

    def test_pipeline_offline_comparison(self):
        def capture(path, mode, last=2**63 + 1):
            path.mkdir(exist_ok=True)
            # Two adjacent 64-bit state values must stay distinct.
            cp = [dict(tick=0, rng_state=5, sample_state=7),
                  dict(tick=35, rng_state=last, sample_state=8)]
            summary = dict(status="finished", requested_ticks=35, saved_ticks=35, size=[1920, 1080],
                           exe_sha256="same", scene="combat", count=100, quality="full", shadows=True,
                           atlas=True, share_models=True, engine_defaults=True, uncompressed_effects=False,
                           process=dict(cpu="cpu", gpu="gpu"), checkpoints=cp,
                           frame_pipeline=dict(requested=mode, observed="sealed" if mode == "staged" else mode))
            if mode == "overlap":
                counts = dict.fromkeys(bench.PIPELINE_FIELDS + bench.OVERLAP_FIELDS, 0)
                counts.update(world_sealed=1, overlap_started=1, overlap_discarded=1)
                totals = {key: value * 35 for key, value in counts.items()}
                summary["frame_pipeline"] = bench.pipeline_stats(mode, totals)
                with (path / "vxl-counters.csv").open("w", encoding="ascii", newline="") as stream:
                    writer = csv.DictWriter(stream, fieldnames=["tick", *counts])
                    writer.writeheader()
                    writer.writerows(dict(tick=i, **counts) for i in range(1, 36))
            (path / "summary.json").write_text(json.dumps(summary), encoding="ascii")
            (path / "debug.log").write_text("startup: resolution=1920x1080\n"
                                             "Battle renderer GPU (manual) 1920x1080\n", encoding="ascii")
            (path / "zep-checkpoints.csv").write_text(
                f"tick,rng_state,sample_state\n0,5,7\n35,{last},8\n", encoding="ascii")
            (path / "zep-frames.csv").write_text(
                "tick,present_start_us\n" + "".join(f"{i},{i*60000}\n" for i in range(1, 36)), encoding="ascii")
            for name in ("spawn.ini", "ra2md.ini", "ZEPBENCH.MAP"):
                (path / name).write_bytes(b"fixture")

        with tempfile.TemporaryDirectory() as tmp:
            a, b = Path(tmp) / "a", Path(tmp) / "b"
            capture(a, "sync")
            capture(b, "staged")
            report = bench.compare_pipelines([a, b])
            single = bench.compare_pipelines([b], inspect=True)
            self.assertEqual(single["runs"][0], report["runs"][1])
            with self.assertRaisesRegex(ValueError, "one run"):
                bench.compare_pipelines([a, b], inspect=True)
            self.assertEqual(report["verified_ticks"], [0, 35])
            self.assertEqual(report["runs"][1]["pipeline"]["observed"], "sealed")
            self.assertEqual(report["runs"][1]["display"]["intervals"], 2)
            self.assertEqual(report["runs"][1]["over_50ms"], 2)
            with self.assertRaisesRegex(ValueError, "distinct"):
                bench.compare_pipelines([a, a])
            def set_reveal(path, visits, final_digest):
                log = (path / "debug.log").read_text(encoding="ascii")
                log += (f"bench-shroud: cells={visits} reused=0 digest=17 changes=12\n"
                        "bench-visibility: full-reveal tick=64\n"
                        f"bench-shroud-final: cells=120 digest={final_digest} reveal_us=4 refresh_us=1 refresh_cells=12\n")
                (path / "debug.log").write_text(log, encoding="ascii")
                summary = json.loads((path / "summary.json").read_text(encoding="ascii"))
                summary.update(shroud=bench.shroud_stats(log), reveal=True, local_fog=True)
                (path / "summary.json").write_text(json.dumps(summary), encoding="ascii")
            set_reveal(a, 120, 21)
            set_reveal(b, 25, 21)
            self.assertEqual(bench.compare_pipelines([a,b])["inputs"]["shroud_changes"], 12)
            capture(b, "staged")
            set_reveal(b, 25, 20)
            with self.assertRaisesRegex(ValueError, "final_digest"):
                bench.compare_pipelines([a,b])
            capture(a, "sync")
            capture(b, "staged")
            for path in (a,b):
                summary = json.loads((path / "summary.json").read_text(encoding="ascii"))
                summary["uncapped"] = True
                (path / "summary.json").write_text(json.dumps(summary), encoding="ascii")
                with (path / "debug.log").open("a", encoding="ascii") as stream:
                    stream.write("bench-pacing: no local wait, sync interval 0\n")
                (path / "vxl-counters.csv").write_text("tick,uncapped_wait,uncapped_present\n" +
                    "".join(f"{i},1,1\n" for i in range(1,36)), encoding="ascii")
            self.assertTrue(bench.compare_pipelines([a,b])["inputs"]["uncapped"])
            raw = b / "vxl-counters.csv"
            raw.write_text(raw.read_text(encoding="ascii").replace("35,1,1", "35,1,0"), encoding="ascii")
            with self.assertRaisesRegex(ValueError, "swap interval at tick 35"):
                bench.compare_pipelines([a,b])
            capture(a, "sync")
            capture(b, "staged")
            (b / "spawn.ini").write_bytes(b"other seed")
            with self.assertRaisesRegex(ValueError, "spawn.ini"):
                bench.compare_pipelines([a, b])
            capture(b, "staged", last=2**63)
            with self.assertRaisesRegex(ValueError, "checkpoint 35 differs: rng_state"):
                bench.compare_pipelines([a, b])
            capture(b, "staged")
            csv_file = b / "zep-frames.csv"
            csv_file.write_text(csv_file.read_text().replace("35,2100000", "35,-1"), encoding="ascii")
            with self.assertRaisesRegex(ValueError, "timestamps"):
                bench.compare_pipelines([a, b])
            capture(a, "sync")
            capture(b, "overlap")
            self.assertEqual(bench.compare_pipelines([a, b])["runs"][1]["pipeline"]["observed"], "sealed")
            raw = b / "vxl-counters.csv"
            rows = bench.read_csv(raw)
            rows[-1].update(overlap_completed=1, overlap_discarded=0, overlap_work_us=1234, overlap_join_us=17)
            with raw.open("w", encoding="ascii", newline="") as stream:
                writer = csv.DictWriter(stream, fieldnames=list(rows[0]))
                writer.writeheader()
                writer.writerows(rows)
            with self.assertRaisesRegex(ValueError, "inconsistent overlap measurements"):
                bench.compare_pipelines([a, b])
            summary = json.loads((b / "summary.json").read_text(encoding="ascii"))
            summary["frame_pipeline"] = bench.pipeline_stats("overlap", {
                key: sum(row[key] for row in rows) for key in rows[0] if key != "tick"})
            (b / "summary.json").write_text(json.dumps(summary), encoding="ascii")
            self.assertEqual(bench.compare_pipelines([a, b])["runs"][1]["pipeline"]["observed"], "overlap")
            # A recent binary already recorded color columns before the old
            # summarizer exported them. Compare and inspect must recover them.
            for row in rows:
                row.update(dict.fromkeys(bench.COLOR_COPY_FIELDS, 1))
                row.update(overlap_schedule_us=10, overlap_before_join_us=0)
            rows[-1]["overlap_before_join_us"] = 700
            with raw.open("w", encoding="ascii", newline="") as stream:
                writer = csv.DictWriter(stream, fieldnames=list(rows[0]))
                writer.writeheader()
                writer.writerows(rows)
            compared = bench.compare_pipelines([a, b])["runs"][1]["pipeline"]
            inspected = bench.compare_pipelines([b], inspect=True)["runs"][0]["pipeline"]
            self.assertEqual(compared, inspected)
            self.assertEqual(inspected["events"]["world_color_seed"], 35)
            self.assertEqual(inspected["events"]["overlap_before_join_us"], 700)
            summary["frame_pipeline"]["events"]["world_color_seed"] = 34
            (b / "summary.json").write_text(json.dumps(summary), encoding="ascii")
            with self.assertRaisesRegex(ValueError, "inconsistent overlap measurements"):
                bench.compare_pipelines([b], inspect=True)
            summary["frame_pipeline"]["events"]["world_color_seed"] = 35
            (b / "summary.json").write_text(json.dumps(summary), encoding="ascii")
            raw.write_text(raw.read_text(encoding="ascii").replace(
                ",overlap_work_us", ",obsolete_work_us"), encoding="ascii")
            with self.assertRaisesRegex(ValueError, "Missing frame overlap counters"):
                bench.compare_pipelines([a, b])

    @staticmethod
    def comparison_data(order):
        frames, counters, rows = [], [], []
        for tick in range(32 + 48):
            slot = (tick - 32) // 12
            queued = tick >= 32 and order[slot] == "B"
            # Make out-of-window observations large enough to spoil a result
            # if warmup, settling, or a timestamp across two blocks leaks in.
            exclude = tick < 32 or (tick - 32) % 12 < 4
            gap = 200000 if exclude else 28000 if queued else 30000
            frames.append(dict(tick=tick + 1, game_frame=900 + tick, allow_queue=int(queued)))
            counters.append(dict(tick=tick + 1, gpu_samples=0))
            rows.append(dict(pid=3, match=1, frame=900 + tick, presents=1, auto_save_us=0,
                             present_deferred=int(queued), present_fallback=0, present_interval_us=gap,
                             input_to_present_us=3000, work_us=gap, present_probe_us=10 if queued else 0,
                             present_retry_us=24000 if queued else 0, present_us=26000,
                             present_overlap_us=300 if queued else 0))
        return frames, counters, rows

    def test_alternating_present_comparison(self):
        for order in ("ABBA", "BAAB"):
            frames, counters, rows = self.comparison_data(order)
            counters[-1].update(gpu_samples=1, gpu_scene_us=1200, gpu_raster_us=700, gpu_terrain_us=160,
                                gpu_composite_us=300, gpu_smaa_us=40)
            result = bench.present_comparison(order, frames, counters, reversed(rows))
            self.assertEqual(result["sync"]["interval"]["intervals"], 16)
            self.assertEqual(result["deferred"]["busy"], 16)
            self.assertEqual(result["cycle_delta_us"], [-2000])
            self.assertEqual(result["deferred_faster"], 1)
            measured = result["sync" if order == "ABBA" else "deferred"]
            self.assertEqual(measured["gpu_mean_us"]["gpu_scene_us"], 1200)

    def test_present_comparison_rejects_mismatched_arms(self):
        frames, counters, rows = self.comparison_data("ABBA")
        invalid = (("ABBA", frames, counters, rows[:-1]), ("BAAB", frames, counters, rows),
                   ("ABBA", frames, counters, rows + [rows[0]]),
                   ("ABBA", frames, [dict(c, gpu_incomplete=1) for c in counters], rows),
                   ("ABBA", frames, [dict(c, gpu_samples=1) for c in counters], rows),
                   ("ABBA", frames, counters, [dict(r, present_fallback=1) for r in rows]),
                   ("ABBA", frames, counters, [dict(r, present_probe_us=0, present_deferred=0) for r in rows]))
        for case in invalid:
            with self.assertRaises(ValueError):
                bench.present_comparison(*case)

    def test_effect_mix_is_local_to_benchmark(self):
        with tempfile.TemporaryDirectory() as folder:
            game = Path(folder)
            exe = game / "dummy.exe"
            exe.touch()
            original = game / "ra2md.ini"
            original.write_text("[Audio]\nSoundVolume=0.4\n", encoding="ascii")
            args = SimpleNamespace(game=game, exe=exe, count=100, scene="combat",
                                   no_shadows=False, width=1920, height=1080)
            for option in (False, True):
                out = game / str(option)
                out.mkdir()
                args.uncompressed_effects = option
                bench.setup(args, out)
                ini = (out / "ra2md.ini").read_text(encoding="ascii")
                self.assertEqual("[Audio]\nBattlefieldCompression=no\n" in ini, option)
                self.assertEqual(original.read_text(encoding="ascii"), "[Audio]\nSoundVolume=0.4\n")

    def test_building_load_keeps_default_base_and_stock_skirmish_separate(self):
        with tempfile.TemporaryDirectory() as folder:
            game = Path(folder)
            exe = game / "dummy.exe"
            exe.touch()
            depth = game / "YRDepth.bin"
            depth.write_bytes(b"YRD1" + bytes(4))
            for scene, enabled in (("base", False), ("base", True), ("skirmish", True)):
                root = game / (scene + str(enabled))
                root.mkdir()
                args = SimpleNamespace(game=game, exe=exe, count=16 if scene == "base" else 8, scene=scene,
                                       building_load=enabled, quality="full", width=1920, height=1080)
                bench.setup(args, root)
                self.assertEqual((root / depth.name).exists(), enabled)
                settings = (root / "ra2md.ini").read_text(encoding="ascii")
                self.assertEqual("Daylight.Speed=13.25" in settings, enabled)
                self.assertEqual("Daylight.Auto=no" in settings, not enabled)
                level = root / "ZEPBENCH.MAP"
                if scene == "skirmish":
                    self.assertFalse(level.exists())
                    self.assertIn("XMP27T8.MAP", (root / "spawn.ini").read_text(encoding="ascii"))
                    continue
                ini = configparser.ConfigParser()
                ini.read(level, encoding="ascii")
                self.assertEqual(len(ini["Structures"]), 30 if enabled else 6)
                self.assertEqual(len(ini["Units"]), 16)
                self.assertEqual("GASPYSAT" in level.read_text(encoding="ascii"), enabled)

    def test_combat_map_side(self):
        def relative_roster(side):
            ini = configparser.ConfigParser()
            ini.read_string(bench.mission(100, "combat", side))
            self.assertEqual(ini["Map"]["Size"], f"0,0,{side},{side}")
            self.assertEqual(ini["Map"]["LocalSize"], f"2,4,{side-4},{side-10}")
            for key in ("0", "98"):
                self.assertEqual(divmod(int(ini["Waypoints"][key]), 1000), (side, side))
            units = []
            for row in ini["Units"].values():
                fields = row.split(",")
                fields[3:5] = [int(v)-side for v in fields[3:5]]
                units.append(fields)
            return units

        stock = relative_roster(200)
        for side in (64, 128, 240):
            self.assertEqual(stock, relative_roster(side))
        for side in (63, 241):
            with self.assertRaises(ValueError):
                bench.mission(100, "combat", side)
        with self.assertRaises(ValueError):
            bench.mission(100, "patrol", 128)

    def test_roster(self):
        for scene in bench.SCENES:
            if scene in ("patrol", "combat", "base", "skirmish", "naval"):
                continue
            mission = bench.mission(1000, scene)
            rows = [line.split(",") for line in mission.split("[Units]")[1].splitlines() if line]
            self.assertEqual(len(rows), 1000)
            self.assertEqual(len({tuple(row[3:5]) for row in rows}), 1000)
            types = [row[1] for row in rows]
            if scene == "mixed":
                self.assertEqual(types.count("HTNK"), 500)
                self.assertEqual(types.count("MTNK"), 500)
            else:
                self.assertEqual(set(types), {"ZEP" if scene == "zep" else "HTNK"})

    def test_patrol(self):
        with self.assertRaises(ValueError):
            bench.mission(99, "patrol")
        rows = [line.split(",") for line in bench.mission(100, "patrol").split("[Units]")[1].splitlines() if line]
        self.assertEqual(len(rows), 100)
        self.assertEqual(len(set(bench.PATROL_TYPES)), 10)
        for unit in bench.PATROL_TYPES:
            self.assertEqual(sum(row[1] == unit for row in rows), 10)
        cells = {(int(row[3])+d, int(row[4])+d) for row in rows for d in range(5)}
        self.assertEqual(len(cells), 500)
        checks = [dict(tick=i*128, orders=i*100, live=100, in_view=100, airborne=0,
                       advanced=100, returned=100) for i in range(5)]
        bench.validate_patrol(checks, 512)
        for key in ("returned", "orders", "in_view", "live"):
            with self.assertRaises(ValueError):
                bench.validate_patrol([*checks[:-1], dict(checks[-1], **{key: 99})], 512)
        with self.assertRaises(ValueError):
            bench.validate_patrol(checks[:2]+checks[3:], 512)

    def test_combat_roster(self):
        self.assertEqual(bench.SCENES.index("combat"), 7)
        with self.assertRaises(ValueError):
            bench.mission(99, "combat")
        mission = bench.mission(100, "combat")
        self.assertIn("3=Americans", mission)
        rows = [line.split("=")[1].split(",") for line in mission.split("[Units]")[1].splitlines() if line]
        self.assertEqual(len({tuple(row[3:5]) for row in rows}), 100)
        red, blue = rows[:50], rows[50:]
        for team, owner in ((red, "Russians"), (blue, "Americans")):
            self.assertEqual({r[0] for r in team}, {owner})
            for unit in bench.PATROL_TYPES:
                self.assertEqual(sum(row[1] == unit for row in team), 5)
        for r, b in zip(red, blue, strict=True):
            self.assertEqual(r[1], b[1])
            self.assertEqual((int(r[3]), int(r[4])), (400 - int(b[4]), 400 - int(b[3])))

    def test_combat_requires_both_sides(self):
        start = dict(tick=0, live=100, in_view=100, orders=0, red_live=50, blue_live=50,
                     red_hp=16050, blue_hp=16050, red_advanced=0, blue_advanced=0)
        end = dict(start, tick=512, live=41, in_view=41, orders=100, red_live=20, blue_live=21,
                   red_hp=5503, blue_hp=6976, red_shots=203, blue_shots=207, red_first=46, blue_first=46,
                   red_last=512, blue_last=510)
        advance = dict(start, tick=64, orders=100, red_advanced=50, blue_advanced=50)
        bench.validate_combat([start, advance, end], 512)
        for key, value in (("red_shots", 0), ("blue_shots", 0), ("blue_hp", 16050), ("red_first", 0),
                           ("blue_last", 513), ("in_view", 40), ("red_live", 50), ("orders", 99)):
            with self.subTest(key=key), self.assertRaises(ValueError):
                bench.validate_combat([start, advance, dict(end, **{key: value})], 512)
        with self.assertRaises(ValueError):
            bench.validate_combat([start, dict(advance, red_advanced=0), end], 512)
        with self.assertRaises(ValueError):
            bench.validate_combat([dict(start, red_live=51, blue_live=49), advance, end], 512)

    def test_cold_uploads_and_sparse_gpu_timestamps(self):
        row = dict(tick=1, body_mask=1, turret_mask=2, queue_hits=1, queue_misses=3,
                   model_hits=1, model_misses=1, pose_hits=0, pose_misses=0, pose_bypass=2,
                   model_upload_bytes=100, raster_dispatch=1, column_dispatch=6, gpu_samples=1,
                   gpu_incomplete=0, gpu_new_queries=2, gpu_scene_us=6000, gpu_projection_us=4000)
        second = dict(row, tick=2, queue_hits=2, queue_misses=0, body_mask=3, turret_mask=1,
                      model_upload_bytes=0, gpu_new_queries=0, gpu_projection_us=2000)
        third = dict(second, tick=3, queue_hits=0, gpu_samples=0, gpu_scene_us=0,
                     gpu_projection_us=0, gpu_incomplete=1)
        self.assertEqual(bench.vxl_stats([second, third], first_tick=2)["gpu"]["samples"], 1)
        result = bench.vxl_stats([row, second, third])
        self.assertEqual(result["gpu"], dict(samples=2, incomplete=1, scene_ms=6,
                                             projection_ms=3, warm_samples=1, warm_projection_ms=2))
        timed = bench.vxl_stats([dict(row, gpu_raster_us=1500, gpu_terrain_us=500, gpu_vehicle_us=450, gpu_sprite_us=10, gpu_hud_us=40, gpu_bloom_us=250, gpu_composite_us=1800, gpu_smaa_us=4000, gpu_capture_us=300, gpu_resolve_us=500),
                                 dict(second, gpu_raster_us=2500, gpu_terrain_us=250, gpu_vehicle_us=350, gpu_sprite_us=50, gpu_hud_us=80, gpu_bloom_us=0, gpu_composite_us=400, gpu_smaa_us=0, gpu_capture_us=100, gpu_resolve_us=200),
                                 dict(third, gpu_raster_us=0, gpu_terrain_us=0, gpu_vehicle_us=0, gpu_sprite_us=0, gpu_hud_us=0, gpu_bloom_us=0, gpu_composite_us=0, gpu_smaa_us=0, gpu_capture_us=0, gpu_resolve_us=0)])
        self.assertEqual(timed["gpu"]["raster_ms"], 2)
        self.assertEqual(timed["gpu"]["terrain_ms"], 0.375)
        self.assertEqual(timed["gpu"]["vehicle_ms"], 0.4)
        self.assertEqual(timed["gpu"]["sprite_ms"], 0.03)
        self.assertEqual(timed["gpu"]["hud_ms"], 0.06)
        self.assertEqual(timed["gpu"]["bloom_ms"], 0.125)
        self.assertEqual(timed["gpu"]["composite_ms"], 1.1)
        self.assertEqual(timed["gpu"]["smaa_ms"], 2)
        self.assertEqual(timed["gpu"]["capture_ms"], 0.2)
        self.assertEqual(timed["gpu"]["resolve_ms"], 0.35)
        self.assertEqual(timed["gpu"]["scene_ms"], 6)
        self.assertEqual(result["mean_per_tick"]["dispatches"], 7)
        self.assertEqual(result["model_upload_bytes"], 100)
        self.assertEqual(result["hit_percent"]["queue"], 50)
        self.assertIsNone(result["hit_percent"]["pose"])
        self.assertEqual(result["headings"]["turret"], dict(observed=2, max_per_tick=1))
        with self.assertRaises(ValueError):
            bench.vxl_stats([row, third])

    def test_overlap_csv_fields_reach_totals_and_per_tick_statistics(self):
        base = dict(body_mask=1, turret_mask=2, queue_hits=1, queue_misses=0,
                    model_hits=1, model_misses=0, pose_hits=1, pose_misses=0,
                    model_upload_bytes=0, gpu_samples=0, gpu_incomplete=0, gpu_new_queries=0)
        base.update(dict.fromkeys(bench.FRAME_EVENT_FIELDS, 0))
        rows = [dict(tick=1, **base), dict(tick=2, **base)]
        rows[0].update(world_sealed=1, overlap_started=1, overlap_completed=1, overlap_join_us=11,
                       overlap_work_us=1234, overlap_schedule_us=37, overlap_before_join_us=900,
                       color_full_untracked=1, world_color_seed=1)
        rows[1].update(world_sealed=1, overlap_started=1, overlap_discarded=1, overlap_busy=1,
                       overlap_join_us=22, overlap_work_us=2468, overlap_schedule_us=63,
                       overlap_before_join_us=1200, world_color_delta=1)
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "vxl-counters.csv"
            with path.open("w", encoding="ascii", newline="") as stream:
                writer = csv.DictWriter(stream, fieldnames=list(rows[0]))
                writer.writeheader()
                writer.writerows(rows)
            parsed = bench.read_csv(path)
        self.assertEqual(parsed, rows)
        result = bench.vxl_stats(parsed)
        observed = bench.pipeline_stats("overlap", result["frame_events"])
        self.assertEqual(observed["observed"], "overlap")
        self.assertEqual([observed["events"][key] for key in bench.OVERLAP_FIELDS], [2, 1, 1, 1, 33, 3702])
        self.assertEqual([result["mean_per_tick"][key] for key in bench.OVERLAP_FIELDS],
                         [1, .5, .5, .5, 16.5, 1851])
        self.assertEqual([observed["events"][key] for key in bench.OVERLAP_TIMING_FIELDS], [100, 2100])
        self.assertEqual([result["mean_per_tick"][key] for key in bench.OVERLAP_TIMING_FIELDS], [50, 1050])
        self.assertEqual(observed["events"]["color_full_untracked"], 1)
        self.assertEqual(observed["events"]["world_color_delta"], 1)
        self.assertEqual(observed["events"]["world_color_seed"], 1)
        header = (Path(__file__).parents[1] / "modern/display/vxl_benchmark.h").read_text(encoding="utf8")
        for field in bench.OVERLAP_FIELDS:
            self.assertEqual(header.count(f"X({field})"), 1)

    def test_background_skip_rejected(self):
        for capture in (None, dict(intervals=214), dict(intervals=509)):
            with self.assertRaisesRegex(ValueError, "Incomplete battlefield"):
                bench.check_present_coverage(dict(saved_ticks=512, presentation=capture))
        bench.check_present_coverage(dict(saved_ticks=512, presentation=dict(intervals=510)))

    def test_present_progress_uses_start_of_gap(self):
        frames = [dict(tick=i, present_start_us=t) for i, t in enumerate((0, 80000, 92000, 143000, 150000), 1)]
        self.assertIsNone(bench.present_progress(frames, [{}] * 5))
        row = dict(present_battle=1, present_extra=0, prev_pending=0, prev_ready=1, older_pending=0, older_ready=0)
        counters = [row, row, dict(row, prev_pending=1, prev_ready=0, present_extra=2, bake_us=451), row, row]
        data = bench.present_progress(frames, counters)
        self.assertEqual(data["intervals"], 3)
        self.assertEqual(data["extra"], 2)
        self.assertEqual(data["slowest"], [dict(tick=4, gap_ms=51, previous="pending",
                         two_back="unknown", extra=2, bake_us=451, next_bake_us=None)])
        timed = [dict(r, present_call_us=i * 1500, warp_splits=i) for i, r in enumerate(counters)]
        tail = bench.present_progress(frames, timed)["slowest"][0]
        self.assertEqual(tail["present_call_ms"], 3)
        self.assertEqual(tail["next_warp_splits"], 3)
        frames[2]["present_start_us"] = -1
        self.assertEqual(bench.present_progress(frames, counters)["intervals"], 1)

    def test_first_gap_retains_cold_present_without_changing_total_or_tail(self):
        frames = [dict(tick=i, frame_us=16000, present_start_us=t)
                  for i, t in enumerate((0, 305000, 321000, 337000), 1)]
        ready = dict(present_battle=1, present_extra=0, prev_pending=0, prev_ready=1,
                     older_pending=0, older_ready=1, present_call_us=3000)
        rows = [dict(ready, present_call_us=285000), ready, ready, ready]
        progress = bench.present_progress(frames, rows)
        self.assertEqual(progress["first"]["gap_ms"], 305)
        self.assertEqual(progress["first"]["present_call_ms"], 285)
        self.assertEqual(progress["slowest"][0]["gap_ms"], 16)
        self.assertEqual(bench.phase(frames)["display"]["worst_ms"], 305)
        rows[0]["present_battle"] = 0
        self.assertIsNone(bench.present_progress(frames, rows)["first"])
        rows[0]["present_battle"] = 1
        frames[0]["present_start_us"] = -1
        self.assertIsNone(bench.present_progress(frames, rows)["first"])

    def test_reject_interrupted_capture(self):
        log = "engine: DX11 window focus lost (0x00000000)\nengine: DX11 window focus regained"
        with self.assertRaisesRegex(ValueError, "lost focus"):
            bench.validate(SimpleNamespace(expect_gpu=None), {}, [], log)

    def test_reject_adapter_fallback(self):
        args = SimpleNamespace(expect_gpu="610m")
        for log in ('', ' gpu="RTX 5060"', ' gpu="Radeon 610M" gpu="RTX 5060"'):
            with self.assertRaisesRegex(ValueError, "Expected GPU"):
                bench.validate(args, {}, [], log)

    def test_reject_missing_draws_and_fake_turns(self):
        args = SimpleNamespace(count=1, frames=65, scene="counter", expect_gpu=None, share_models=False, atlas=False)
        result = dict(saved_ticks=65, checkpoints=[dict(live=1, in_view=1), dict(in_view=1, tick=65, live=1, orders=0,
                       moved_xy=0, airborne=0)], vxl=dict(gpu=dict(samples=2),
                       mean_per_tick=dict(projection_slots=2),
                       headings=dict(turret=dict(observed=32), body=dict(observed=1))))
        with self.assertRaisesRegex(ValueError, "telemetry"):
            bench.validate(args, result, [], "")
        args.share_models = True
        counters = [dict(tick=i + 1) for i in range(args.frames)]
        with self.assertRaisesRegex(ValueError, "sharing counters"):
            bench.validate(args, result, counters, "")
        result["vxl"]["mean_per_tick"]["shared_model_bytes"] = 4096
        args.atlas = True
        with self.assertRaisesRegex(ValueError, "atlas activity"):
            bench.validate(args, result, counters, "")
        result["vxl"]["mean_per_tick"]["baked_parts"] = 2
        result["checkpoints"][-1]["in_view"] = 0
        with self.assertRaisesRegex(ValueError, "Camera drift"):
            bench.validate(args, result, counters, "")
        result["checkpoints"][-1]["in_view"] = 1
        with self.assertRaisesRegex(ValueError, "body rotation"):
            bench.validate(args, result, counters, "")
        result["vxl"]["headings"]["turret"]["observed"] = 1
        with self.assertRaisesRegex(ValueError, "turret rotation"):
            bench.validate(args, result, counters, "")


class StandardBenchmarkTests(unittest.TestCase):
    suite = runpy.run_path(str(Path(__file__).with_name("bench-suite.py")))

    def test_prepare_never_launches(self):
        with tempfile.TemporaryDirectory() as tmp, mock.patch("subprocess.run") as launch, \
                mock.patch("sys.argv", ["bench-suite.py", "--output", tmp]):
            self.suite["main"]()
            launch.assert_not_called()
            folder, = Path(tmp).iterdir()
            cases = list(self.suite["matrix"](None, 1))
            self.assertEqual(len(cases), 10)
            self.assertEqual([row["quality"] for row in self.suite["matrix"](["S4"], 2)],
                             ["off", "full", "full", "off"])
            for case in cases:
                directory = folder / f"{case['case']}-{case['quality']}"
                cfg = configparser.ConfigParser()
                cfg.read([directory / "ra2md.ini", directory / "spawn.ini"])
                self.assertEqual(cfg["Settings"]["GameSpeed"], "1")
                self.assertEqual(cfg["Video"]["ScreenWidth"], "1920")
                self.assertEqual(cfg["Video"]["ScreenHeight"], "1080")
                full = case["quality"] == "full"
                for option in ("Bloom", "Daylight", "DynamicWater", "Water.Reflections",
                               "DynamicLighting", "DynamicBuildingShadows", "SMAA"):
                    self.assertEqual(cfg.getboolean("Video", option), full)
                for option in ("Terrain.AO", "Terrain.Relief", "Voxel.Gloss", "CloudShadow"):
                    self.assertEqual(cfg.getfloat("Video", option) > 0, full)
                mission = directory / "ZEPBENCH.MAP"
                if case["case"] == "S3":
                    self.assertFalse(mission.exists())
                    self.assertEqual(cfg["Settings"]["Scenario"], "XMP27T8.MAP")
                    self.assertEqual(cfg["Settings"]["AIPlayers"], "7")
                    self.assertEqual(list(cfg["SpawnLocations"].values()), list("01234567"))
                    continue
                cfg.read(mission)
                units = [value.split(",") for value in cfg["Units"].values()]
                self.assertEqual(len(units), 24 if case["case"] == "S4" else case["count"])
                self.assertEqual(len({tuple(row[3:5]) for row in units}), len(units))
                if case["case"] == "S1":
                    self.assertEqual(len(cfg["Structures"]), 6)
                if case["case"] == "S4":
                    for i, owner in enumerate(("Russians", "Americans")):
                        self.assertEqual([r[4] for r in units if r[0] == owner and r[1] == "ZEP"
                                          and int(r[3]) == 186 + i*28], list(map(str, range(189, 212, 2))))

    def test_color_plan_and_launch_arguments(self):
        with tempfile.TemporaryDirectory() as tmp, mock.patch("subprocess.run") as launch, \
                mock.patch("sys.argv", ["bench-suite.py", "--output", tmp, "--compare-colors",
                                        "--quality", "full", "--cases", "S2", "S4"]):
            self.suite["main"]()
            launch.assert_not_called()
            folder, = Path(tmp).iterdir()
            self.assertEqual({p.name for p in folder.iterdir()}, {
                "plan.json", "S2-full-rgb565", "S2-full-rgb888", "S4-full-rgb565", "S4-full-rgb888"})
            cases = json.loads((folder / "plan.json").read_text())
            self.assertEqual(len(cases), 8)
            self.assertEqual([row["color"] for row in cases], ["rgb565", "rgb888", "rgb888", "rgb565"] * 2)
            self.assertEqual([row["sample"] for row in cases], [1, 2, 3, 4] * 2)
            cmd = bench.game_command(folder)
            self.assertEqual(cmd[1:], ["-SPAWN", "-LOG", "-WIN", "-NOLOGO"])
            for case in cases:
                path = folder / f"{case['case']}-full-{case['color']}" / "ra2md.ini"
                cfg = configparser.ConfigParser()
                cfg.read(path, encoding="ascii")
                self.assertEqual(cfg.getboolean("Video", "UseRGB888"), case["color"] == "rgb888")

    def test_color_override_is_optional_per_preset(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            for quality in ("legacy", "off", "full"):
                for mode in ("rgb888", "rgb565", None):
                    args = SimpleNamespace(scene="combat", count=100, width=1920, height=1080,
                                           quality=quality, color=mode, no_shadows=False)
                    bench.write_scene(args, root)
                    cfg = configparser.ConfigParser()
                    cfg.read(root / "ra2md.ini", encoding="ascii")
                    self.assertEqual(cfg.getboolean("Video", "UseRGB888", fallback=None),
                                     None if mode is None else mode == "rgb888")
                    self.assertEqual(cfg["Video"]["Renderer"], "GPU")
                    self.assertEqual(bench.game_command(root)[1:], ["-SPAWN", "-LOG", "-WIN", "-NOLOGO"])

    def test_color_fallback_logs_keep_device_diagnostics(self):
        counters = dict(color_scene=1, color_high=0, color_software=0, color_table_upload_bytes=0,
                        color_planes_peak_bytes=0)
        startup = ("scene-color: requested=RGB888 fallback=RGB565 rules=no video=yes active=RGB565 "
                   "reason=desktop_depth\n")
        result = bench.color_stats("rgb888", [counters], startup)
        self.assertEqual(result["status"], "fallback-only")
        self.assertEqual(result["fallback_diagnostics"], ["desktop_depth"])
        recovery = ("scene-color: requested=RGB888 fallback=RGB565 rules=yes video=inherit active=RGB888 reason=none\n"
                    "scene-color: device active=RGB565 reason=software_device\n"
                    "scene-color: device active=RGB888 reason=none\n")
        result = bench.color_stats("rgb888", [counters, dict(counters, color_high=1)], recovery)
        self.assertEqual(result["status"], "mixed")
        self.assertEqual(result["fallback_diagnostics"], ["software_device"])

    def test_color_coverage_and_comparisons(self):
        def counters(high, software=0):
            return dict(color_scene=1, color_high=high, color_software=software,
                        color_table_upload_bytes=1024, color_planes_peak_bytes=4096)
        def report(rows, request="rgb888"):
            log = (f"scene-color: requested={request.upper()} fallback=RGB565\n"
                   "scene-color: output=RGB565 reason=missing_table mode=7 high=0/1\n")
            return bench.color_stats(request, rows, log)
        high = report([counters(1)] * 4)
        self.assertEqual(high["status"], "complete")
        self.assertIsNone(high["video_local_peak_bytes"])
        mem = report([dict(counters(1), video_local_samples=1, video_local_bytes=n) for n in (8, 7, 16, 5)])
        self.assertEqual(mem["video_local_peak_bytes"], 16)
        self.assertEqual(mem["video_local_samples"], 4)
        self.assertIsNone(mem["video_shared_peak_bytes"])
        self.assertEqual((high["table_upload_bytes"], high["planes_peak_bytes"]), (4096, 4096))
        self.assertEqual(high["fallback_diagnostics"], ["missing_table mode=7"])
        self.assertEqual(report([counters(0)])["status"], "fallback-only")
        self.assertEqual(report([counters(1), counters(0)])["status"], "mixed")
        self.assertEqual(report([counters(1, 1)])["high_pct"], 50)
        self.assertEqual(report([counters(1)], "rgb565")["status"], "wrong-mode")
        self.assertEqual(bench.color_stats("rgb888", [counters(1)], "")["status"], "wrong-mode")
        for rows in ([], [{}], [counters(2)], [dict(counters(0), color_scene=0), counters(1)]):
            self.assertEqual(report(rows)["status"], "missing-coverage")
        cases = list(self.suite["matrix"](["S2"], 1, True, "full"))
        summaries, results = [], []
        for case, cost in zip(cases, [1, 4, 6, 3]):
            summary = dict(status="finished", process=dict(gpu="test"),
                           overall=dict(display=bench.stats([16667] * 120, "intervals")),
                           vxl=dict(gpu=dict(scene_ms=cost, terrain_ms=cost/2, hud_ms=cost/4),
                                    mean_per_tick=dict(terrain_draws=15, terrain_replays=.7, hud_dispatch=1)),
                           color=high if case["color"] == "rgb888" else report([counters(0)], "rgb565"))
            summaries.append(summary)
            results.append(self.suite["result_row"](case, summary))
        def compare():
            return list(self.suite["comparisons"](results))
        self.assertEqual(compare()[0]["gpu_terrain_ms"]["delta"], 1.5)
        self.assertEqual(compare()[0]["gpu_hud_ms"]["delta"], 0.75)
        self.assertEqual(compare()[0]["terrain_replays"]["rgb888"], .7)
        self.assertEqual(compare()[0]["gpu_scene_ms"], dict(rgb565=2, rgb888=5, delta=3,
                                                           baseline_spread=2, rgb888_spread=2))
        results[1] = self.suite["result_row"](cases[1], summaries[0])
        self.assertEqual(results[1]["status"], "incomplete")
        self.assertEqual(compare(), [])
        self.assertEqual(list(self.suite["comparisons"](results[:1])), [])

    def test_color_repeats_mark_noise_and_keep_exchange_separate(self):
        rows = []
        for case, fps in zip(self.suite["matrix"](["S2"], 1, True, "full"), (33, 43, 26, 53)):
            high = case["color"] == "rgb888"
            data = dict(status="finished", process=dict(gpu="test"), first_tick_ms=320 if high else 35,
                        presentation=dict(first=dict(gap_ms=305, present_call_ms=285)),
                        overall=dict(display=dict(fps=fps, slowest_1pct_rate=12, p99_ms=40, over_50ms_pct=.2)),
                        exchange=dict(display=dict(fps=fps-1, slowest_1pct_rate=24), gpu=dict(scene_ms=20)),
                        vxl=dict(gpu=dict(scene_ms=19)),
                        color=dict(status="complete", requested=case["color"], high=int(high), scene=1, software=0))
            rows.append(self.suite["result_row"](case, data))
        report, = self.suite["comparisons"](rows)
        self.assertEqual(report["first_tick_ms"]["rgb888"], 320)
        self.assertEqual(report["first_present_ms"]["rgb888"], 285)
        self.assertEqual(report["first_gap_ms"]["rgb888"], 305)
        self.assertEqual(report["fps"]["rgb888"], 34.5)
        self.assertEqual(report["exchange_fps"]["rgb888"], 33.5)
        self.assertEqual(report["exchange_low"]["rgb565"], 24)
        self.assertEqual(report["exchange_gpu_scene_ms"]["rgb565"], 20)
        self.assertEqual(report["within_spread"], ["fps", "exchange_fps"])
        rows[1]["first_gap_ms"] = None
        self.assertNotIn("first_gap_ms", next(self.suite["comparisons"](rows)))

    def test_inactive_scenes_rejected(self):
        base = [dict(tick=0, live=16, buildings=6, mobiles=16),
                dict(tick=1200, placed=1, buildings=7, mobiles=19)]
        ai = [dict(tick=0, ai=8, buildings=64, mobiles=48), dict(tick=1200)]
        sea = [dict(tick=0, ships=48, live=72, red_live=36, blue_live=36, flying_zeps=0,
                    red_hp=6000, blue_hp=6000),
               dict(tick=900, orders=72, flying_zeps=8, red_shots=2, blue_shots=2, red_hp=4500, blue_hp=4000)]
        for scene, rows, index, field in (("base", base, 1, "placed"), ("skirmish", ai, 0, "ai"),
                                          ("naval", sea, 1, "blue_shots")):
            bench.validate_standard(scene, rows, rows[-1]["tick"])
            rows[index][field] = 0
            with self.assertRaises(ValueError):
                bench.validate_standard(scene, rows, rows[-1]["tick"])

    def test_effects_require_telemetry(self):
        line = ("process: fps=60 target=60 bloom=1 water=1 reflections=0.55 local_lights=1 daylight=1 "
                "shadows=1 relief=0.50 terrain_ao=0.50 clouds=0.35 voxel_gloss=0.50 smaa=1")
        bench.validate_quality("full", line)
        for invalid in ("", line.replace("target=60", "target=30"), line.replace("smaa=1", "smaa=0")):
            with self.assertRaises(ValueError):
                bench.validate_quality("full", invalid)

    def test_status_and_safety_limits(self):
        row = self.suite["result_row"]
        cases = list(self.suite["matrix"](None, 1))
        display = bench.stats([16667] * 1000, "intervals")
        report = dict(status="finished", overall=dict(display=display), process=dict(gpu="test"))
        self.assertEqual(row(cases[0], report)["status"], "within-target")
        self.assertEqual(row(cases[-1], report)["status"], "stress-only")
        display.update(bench.stats([16667] * 998 + [50001, 50001], "intervals"))
        self.assertEqual(display["over_50ms_pct"], .2)
        self.assertEqual(row(cases[0], report)["status"], "below-target")
        report["overall"] = {}
        self.assertEqual(row(cases[0], report)["status"], "incomplete")
        report["status"] = "FPS limit"
        self.assertEqual(row(cases[-1], report)["status"], "FPS limit")

    def test_color_driver_aborts_on_unreported_fallback(self):
        with tempfile.TemporaryDirectory() as tmp:
            folder = Path(tmp)
            (folder / "ra2md.mix").touch()
            driver = folder / "test.exe"
            driver.write_bytes(b"flying_zeps")
            digest = hashlib.sha256(driver.read_bytes()).hexdigest()
            Path(str(driver) + ".verified.sha256").write_text(digest)
            args = SimpleNamespace(exe=driver, game=folder, gpu="power-saving", expect_gpu="test")
            sequence = []

            def fake_driver(cmd, **kwargs):
                color = cmd[cmd.index("--color")+1]
                sequence.append(color)
                out = Path(cmd[cmd.index("--output")+1]) / "simulated"
                out.mkdir()
                # Simulate a stale driver labelling a 565-only run as RGB888.
                report = dict(status="finished", exe_sha256=digest, checkpoints=[dict(live=100)],
                              overall=dict(display=bench.stats([16667]*100, "intervals")),
                              process=dict(gpu="test"), vxl=dict(gpu=dict(scene_ms=1)),
                              color=dict(requested=color, status="complete", scene=100, high=0, software=0))
                (out / "summary.json").write_text(json.dumps(report))
                return SimpleNamespace(returncode=0)

            with mock.patch("subprocess.run", side_effect=fake_driver), self.assertRaisesRegex(SystemExit, "invalid"):
                self.suite["run"](args, folder, self.suite["matrix"](["S2"], 1, True, "full"))
            self.assertEqual(sequence, ["rgb565", "rgb888"])
            self.assertEqual(json.loads((folder / "comparisons.json").read_text()), [])
            with (folder / "results.csv").open(encoding="utf-8-sig") as stream:
                self.assertEqual([r["status"] for r in csv.DictReader(stream)], ["within-target", "incomplete"])

    def test_changed_checkpoints_invalidate_all_rounds(self):
        with tempfile.TemporaryDirectory() as tmp:
            folder = Path(tmp)
            (folder / "ra2md.mix").touch()
            driver = folder / "test.exe"
            driver.write_bytes(b"flying_zeps")
            digest = hashlib.sha256(driver.read_bytes()).hexdigest()
            (folder / "test.exe.verified.sha256").write_text(digest)
            args = SimpleNamespace(exe=driver, game=folder, gpu="power-saving", expect_gpu="test")
            samples = iter([16, 17, 16, 16])

            def fake_driver(cmd, **kwargs):
                out = Path(cmd[cmd.index("--output")+1]) / "synthetic"
                out.mkdir()
                report = dict(status="finished", exe_sha256=digest, checkpoints=[dict(live=next(samples))],
                              overall=dict(display=bench.stats([16667]*100, "intervals")), process=dict(gpu="test"))
                (out / "summary.json").write_text(json.dumps(report))
                return SimpleNamespace(returncode=0)

            with mock.patch("subprocess.run", side_effect=fake_driver):
                self.suite["run"](args, folder, self.suite["matrix"](["S1"], 2))
            with (folder / "results.csv").open(encoding="utf-8-sig") as stream:
                self.assertEqual([r["status"] for r in csv.DictReader(stream)], ["not-comparable"] * 4)
