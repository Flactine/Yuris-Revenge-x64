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
        with self.assertRaisesRegex(ValueError, "sharing counters"):
            bench.validate(args, result, [None]*65, "")
        result["vxl"]["mean_per_tick"]["shared_model_bytes"] = 4096
        args.atlas = True
        with self.assertRaisesRegex(ValueError, "atlas activity"):
            bench.validate(args, result, [None]*65, "")
        result["vxl"]["mean_per_tick"]["baked_parts"] = 2
        result["checkpoints"][-1]["in_view"] = 0
        with self.assertRaisesRegex(ValueError, "Camera drift"):
            bench.validate(args, result, [None]*65, "")
        result["checkpoints"][-1]["in_view"] = 1
        with self.assertRaisesRegex(ValueError, "body rotation"):
            bench.validate(args, result, [None]*65, "")
        result["vxl"]["headings"]["turret"]["observed"] = 1
        with self.assertRaisesRegex(ValueError, "turret rotation"):
            bench.validate(args, result, [None]*65, "")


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
