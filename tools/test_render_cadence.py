# SPDX-License-Identifier: GPL-3.0-or-later
import importlib.util
import csv
from pathlib import Path
import tempfile
import unittest

spec = importlib.util.spec_from_file_location("cadence", Path(__file__).with_name("render-cadence.py"))
cadence = importlib.util.module_from_spec(spec)
spec.loader.exec_module(cadence)

HEADER = "pid,match,frame,hud_interval_us,work_us,presents,present_interval_us,auto_save_us"
PACED = HEADER + ",pacing_mode,pacing_budget_us,pacing_restart,pacing_waits,pacing_early_us,pacing_late_us," \
                 "pacing_overrun_us,wake_to_input_us,input_to_present_us"


class CadenceTests(unittest.TestCase):
    def analyze(self, text, **kwargs):
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "cadence.csv"
            path.write_text(text, encoding="utf-8-sig")
            return cadence.analyze(path, 60, **kwargs)

    def test_building_preparation_combines_whole_ticks(self):
        [result] = self.analyze(f"""{HEADER},shadow_project_us,shadow_warm_us,shadow_batch_us,shadow_jobs,shadow_workers,shadow_ready,shadow_late
41,1,10,0,5000,1,0,0,2000,500,1200,7,2,3,1
41,1,11,50,900,1,12000,0,0,0,0,0,0,0,0
41,1,12,50,8000,1,11000,6000,4000,0,0,1,0,0,0
""")
        stats = result["excluding_saves_us"]["building_preparation_us"]
        self.assertEqual((stats["n"], stats["max"]), (2, 3700))
        self.assertEqual(result["counts"]["shadow_jobs"], 8)
        self.assertEqual(result["counts"]["shadow_ready"], 3)
        self.assertEqual(result["counts"]["shadow_late"], 1)

    def test_sections_and_appended_runs(self):
        results = self.analyze(f"""[debug]
other text
[cadence]
{HEADER}
41,1,10,0,1400,1,0,0
[long-frames]
{HEADER}
41,1,11,0,80000,1,4000,0
[cadence]
{HEADER}
41,1,11,50,900,2,12000,0
41,2,11,50,700,1,10000,0
42,1,11,50,600,1,10000,0
41,1,0,0,500,0,0,0
""")
        self.assertEqual([(r["pid"], r["match"], r["run"]) for r in results],
                         [(41, 1, 1), (41, 2, 1), (42, 1, 1), (41, 1, 2)])
        first = results[0]
        self.assertEqual(first["all_us"]["work_us"]["max"], 1400)
        self.assertEqual(first["counts"]["presents"], 3)
        self.assertEqual(first["counts"]["multi_present_rows"], 1)
        self.assertEqual(first["all_us"]["present_interval_us"]["n"], 1)
        self.assertNotIn("present_deferred", first["counts"])
        self.assertNotIn("pacing", first)

    def test_align_wait_with_following_draw(self):
        [result] = self.analyze(f"""{PACED}
41,1,10,16000,1200,1,16000,0,2,16000,1,1,0,500,0,40,2000
41,1,11,16500,7000,1,21500,0,2,16000,0,1,0,5,0,50,7000
41,1,12,15500,1800,1,10500,0,2,16000,0,0,0,0,300,70,2000
""", start=11)
        [pace] = result["pacing"]
        self.assertEqual(pace["counts"]["pairs"], 2)
        self.assertEqual(pace["counts"]["present_late_2ms"], 1)
        self.assertEqual(pace["counts"]["input_late_2ms"], 0)
        self.assertEqual(pace["counts"]["overruns"], 1)
        self.assertEqual(pace["mean_waits"], 0.5)
        self.assertEqual(pace["timing"]["input_error_us"]["max"], 500)
        self.assertEqual(pace["timing"]["draw_change_us"]["mean"], 5000)
        self.assertEqual(pace["worst_gap"]["previous_late_us"], 500)
        self.assertEqual(pace["worst_gap"]["input_interval_us"], 16500)

    def test_pacing_breaks_on_changes_saves_and_skips(self):
        [result] = self.analyze(f"""{PACED}
41,1,1,0,500,1,0,0,1,16000,0,10,1,0,0,0,1000
41,1,2,100,500,1,100,0,2,16000,1,1,0,50,0,20,1000
41,1,3,100,500,1,100,0,2,32000,1,1,0,50,0,20,1000
41,1,4,100,500,1,100,1000,2,32000,0,1,0,50,0,20,1000
41,1,5,100,500,1,100,0,2,32000,0,1,0,50,0,20,1000
41,1,6,100,500,2,100,0,2,32000,0,1,0,50,0,20,1000
41,1,7,100,500,1,100,0,2,32000,0,1,0,50,0,20,1000
41,1,9,100,500,1,100,0,2,32000,0,1,0,50,0,20,1000
41,1,10,100,500,1,100,0,0,0,0,0,0,0,0,20,1000
41,1,11,100,500,1,100,0,3,32000,0,14,0,5,0,20,1000
""")
        self.assertEqual([(p["mode"], p["budget_us"], p["counts"]["ticks"]) for p in result["pacing"]],
                         [("original", 16000, 1), ("deadline", 16000, 1), ("deadline", 32000, 5),
                          ("fallback", 32000, 1)])
        self.assertTrue(all(p["worst_gap"] is None for p in result["pacing"]))

    def test_reject_bad_pacing(self):
        for text in (f"{HEADER},pacing_mode", f"{PACED}\n41,1,1,0,500,1,0,0,2,0,1,1,0,0,0,0,1000",
                     f"{PACED}\n41,1,1,0,500,1,0,0,4,16000,1,1,0,0,0,0,1000"):
            with self.assertRaises(ValueError):
                self.analyze(text)

    def test_save_and_first_valid_gap(self):
        source = f"""{HEADER},present_probe_us,present_deferred,present_overlap_us,present_retry_us,present_fallback
2,1,4,0,100000,1,17000,99000,1,0,0,0,1
2,1,5,0,1000,0,0,0,0,0,0,0,0
2,1,6,0,1400,1,102000,0,1,1,400,100,0
2,1,7,0,1100,1,16667,0,2,0,0,0,0
2,1,8,0,8000,1,16666,0,2,0,0,0,0
"""
        full, = self.analyze(source)
        self.assertEqual(full["counts"]["save_rows"], 1)
        self.assertEqual(full["counts"]["present_fallback"], 1)
        self.assertEqual(full["all_us"]["work_us"]["n"], 5)
        filtered = full["excluding_saves_us"]
        self.assertEqual(filtered["work_us"]["n"], 4)
        self.assertEqual(filtered["present_interval_us"]["over_percent"], 50)
        self.assertEqual(filtered["present_retry_us"]["n"], 1)
        self.assertEqual(filtered["present_overlap_us"]["p50"], 400)
        window, = self.analyze(source, start=6, end=7)
        self.assertEqual(window["all_us"]["present_interval_us"]["max"], 102000)
        self.assertEqual(window["excluding_saves_us"]["present_interval_us"]["max"], 16667)

    def test_nearest_rank_and_missing_samples(self):
        stats = cadence.distribution(range(100, 0, -1), 60)
        self.assertEqual((stats["p50"], stats["p95"], stats["p99"]), (50, 95, 99))
        self.assertIsNone(cadence.distribution([1] * 19, 60)["p95"])
        self.assertIsNone(cadence.distribution([1] * 99, 60)["p99"])
        self.assertEqual(cadence.distribution([], 60), {"n": 0})

    def test_terrain_requires_adjacent_sample(self):
        result, = self.analyze(f"""{HEADER},terrain_budget_drops,terrain_pressure,full_redraws,render_us
1,1,7,0,1200,1,10,0,1,2,0,60
1,1,9,0,1200,1,10,0,0,0,1,90
1,1,10,0,1200,1,10,0,1,4,0,60
1,1,11,0,1200,1,10,0,0,0,1,70
1,1,12,0,1200,1,10,0,1,2,0,60
1,1,13,0,1200,1,10,0,0,0,0,60
""")
        self.assertEqual(result["counts"]["drop_rows"], 3)
        self.assertEqual(result["counts"]["observed_after_drop"], 2)
        self.assertEqual(result["counts"]["redraw_after_drop"], 1)
        self.assertEqual(result["worst_redraw"]["frame"], 10)
        self.assertEqual(result["worst_redraw"]["render_us"], 70)

    def test_compaction_counts_and_durations_are_distinct(self):
        result, = self.analyze(f"""{HEADER},terrain_pressure,terrain_compactions,terrain_compact_us,terrain_budget_drops
1,1,1,0,1200,1,10,0,0,0,0,0
1,1,2,0,1200,1,10,0,2,1,50,0
1,1,3,0,1200,1,10,0,4,1,0,0
1,1,4,0,1200,1,10,0,6,0,16,1
""")
        self.assertEqual(result["counts"]["pressure_rows"], 3)
        self.assertEqual(result["counts"]["growth_pressure_rows"], 2)
        self.assertEqual(result["counts"]["terrain_compactions"], 2)
        self.assertEqual(result["counts"]["terrain_budget_drops"], 1)
        measured = result["excluding_saves_us"]["terrain_compact_us"]
        self.assertEqual((measured["n"], measured["max"]), (2, 50))

    def test_reject_non_cadence_and_truncated_rows(self):
        for text in ("[frame-cost]\n1,2,3", f"{HEADER}\n1,2,3", f"{HEADER}\n1,1,0,5,0,-1,0,0"):
            with self.subTest(text=text), self.assertRaises(ValueError):
                self.analyze(text)

    def trace(self, rows, dispatch=False):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        path = Path(folder.name) / "sprites.csv"
        row = dict(pid=1, match=2, frame=40, mode="gpu", upload_previous="ready", upload_action="observe",
                   upload_slot=0, upload_spare_bytes=0, upload_probe_us=0.5)
        for part in cadence.UPLOADS:
            for suffix in ("bytes", "us", "cycles"):
                row[f"{part}_upload_{suffix}"] = 0
        if dispatch:
            row.update(dict.fromkeys(cadence.DISPATCH, 0))
        with path.open("w", encoding="utf-8", newline="") as stream:
            writer = csv.DictWriter(stream, fieldnames=row.keys())
            writer.writeheader()
            for change in rows:
                writer.writerow({**row, **change})
        return path

    def test_sprite_trace_join_and_repaint(self):
        source = f"{HEADER}\n1,2,39,0,800,1,30,0\n1,2,40,0,7000,2,19000,0\n1,2,42,0,400,1,16000,2"
        trace = self.trace([dict(pid=2), dict(match=3), dict(frame=39), dict(frame=41),
                            dict(mode="gpu_reuse"),
                            dict(row_upload_bytes=44, row_upload_us=9.1, row_upload_cycles=61),
                            dict(upload_previous="pending", upload_action="switch", upload_slot=1,
                                 upload_spare_bytes=4096, row_upload_bytes=12, row_upload_us=4012.3,
                                 row_upload_cycles=430),
                            dict(frame=42, image_upload_bytes=32, image_upload_us=1.7, image_upload_cycles=-1)])
        result, = self.analyze(source, start=40, sprite_trace=trace)
        report = result.pop("sprite_uploads")
        original, = self.analyze(source, start=40)
        self.assertEqual(result, dict(original, file=result["file"]))
        self.assertEqual(report["frames"], 2)
        self.assertEqual(report["modes"], {"gpu": 3, "gpu_reuse": 1})
        self.assertEqual(report["previous"], {"ready": 2, "pending": 1})
        self.assertEqual(report["bytes"]["row"], 56)
        self.assertEqual(report["elapsed_us"]["row"]["n"], 2)
        self.assertEqual(report["spare_peak_bytes"], 4096)
        self.assertEqual(report["slowest"]["row"], dict(frame=40, bytes=12, us=4012.3, cycles=430,
            previous="pending", action="switch", work_us=7000, present_interval_us=19000, save=False))
        self.assertIsNone(report["slowest"]["image"]["cycles"])
        self.assertTrue(report["slowest"]["image"]["save"])

    def test_dispatch_wait_masks_and_missing_profiler(self):
        source = f"{HEADER}\n1,2,40,0,100,1,123,0"
        trace = self.trace([
            dict(raster_switches=1, raster_wait_mask=2**32, image_upload_switches=1,
                 image_upload_wait_mask=2**32, image_upload_bytes=200, image_upload_us=1200),
            dict(raster_switches=2, raster_wait_mask=1, bin_upload_bytes=7, bin_upload_us=1000),
            dict(raster_switches=-1, table_upload_bytes=9, table_upload_us=5000)
        ], dispatch=True)
        report = self.analyze(source, sprite_trace=trace)[0]["sprite_uploads"]
        profile = report["dispatch"]
        self.assertEqual((profile["observed"], profile["switched"], profile["unavailable"]), (2, 2, 1))
        self.assertEqual(profile["slow_masks"], {"0x100000000": 1})
        self.assertEqual(profile["slow_wait_reasons"], {"WrPreempted": 1})
        self.assertEqual(list(cadence.wait_reasons("0x8000002008000000")),
                         ["WrResource", "WrAlertByThreadId", "bit_63"])
        self.assertEqual(profile["uploads_ge_1ms"], {"switched": 1, "uninterrupted": 1, "unavailable": 1})
        self.assertIsNone(report["slowest"]["table"]["switches"])
        self.assertEqual(report["slowest"]["image"]["wait_mask"], "0x100000000")
        self.assertEqual(report["slowest"]["bin"]["switches"], 0)
        for change in (dict(raster_switches=-2), dict(bin_upload_switches=-1), dict(row_upload_wait_mask=2**64)):
            with self.subTest(change=change), self.assertRaises(ValueError):
                self.analyze(source, sprite_trace=self.trace([change], dispatch=True))

    def test_reject_unmatched_or_invalid_sprite_data(self):
        source = f"{HEADER}\n1,2,40,0,100,1,123,0"
        for change in (dict(pid=3), dict(match=0), dict(frame=42), dict(image_upload_us="NaN"),
                       dict(command_upload_cycles=-2), dict(upload_slot=7), dict(table_upload_bytes=-4)):
            with self.subTest(change=change), self.assertRaises(ValueError):
                self.analyze(source, sprite_trace=self.trace([change]))
        trace = self.trace([{}])
        with self.assertRaises(ValueError):
            self.analyze(source + "\n1,2,1,0,100,1,123,0", sprite_trace=trace)
        trace.write_text("mode,cpu_us\ngpu,500\n", encoding="utf-8")
        with self.assertRaisesRegex(ValueError, "legacy"):
            self.analyze(source, sprite_trace=trace)


if __name__ == "__main__":
    unittest.main()
