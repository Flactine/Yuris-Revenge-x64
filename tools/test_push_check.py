"""Push selection and evidence invariants. No remote or compiler needed."""
import io
import json
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

import push_check as pc


class PushTests(unittest.TestCase):
    def test_exact_push_inputs(self):
        head, old, zero = "a" * 40, "b" * 40, "0" * 40

        def update(oid, remote="modern/x64"):
            return f"refs/heads/work {oid} refs/heads/{remote} {zero}\n"

        def resolve(*args):
            return head if args[-1] == "HEAD" else args[-1].split("^")[0]

        with patch.object(pc, "git", side_effect=resolve):
            self.assertFalse(pc.refs([], pc.ENGINE))
            self.assertFalse(pc.refs([update(zero)], pc.ENGINE))
            self.assertTrue(pc.refs([update(head), update(head), update(zero)], pc.ENGINE))
            self.assertTrue(pc.refs([update(head, "port/x64")], pc.KA))
            self.assertTrue(pc.refs([update(head, "phobos-x64")], pc.PH))
            with self.assertRaises(RuntimeError):
                pc.refs([update(old)], pc.ENGINE)
            with self.assertRaises(RuntimeError):
                pc.refs([update(head), update(old)], pc.ENGINE)
            with self.assertRaises(RuntimeError):
                pc.refs([update("bad")], pc.ENGINE)

    def test_dirty_candidate(self):
        for status in (["modified"], ["", "untracked"]):
            with patch.object(pc, "git", side_effect=status), self.assertRaises(RuntimeError):
                pc.identity()

    def test_external_native_inputs_follow_content_and_membership(self):
        with tempfile.TemporaryDirectory() as tmp:
            base = Path(tmp)
            opts = {"TIBSUN_CODE_DIR": tmp}
            with self.assertRaises(RuntimeError):
                pc.external_inputs(opts)
            header = base / "always.h"
            header.write_bytes(b"old")
            first = pc.external_inputs(opts)
            header.write_bytes(b"new")
            second = pc.external_inputs(opts)
            self.assertNotEqual(first, second)
            extra = base / "extra.hpp"
            extra.write_bytes(b"x")
            self.assertNotEqual(second, pc.external_inputs(opts))
            extra.unlink()
            self.assertEqual(second, pc.external_inputs(opts))
            opts["FFmpeg_ROOT"] = str(base / "media")
            with self.assertRaises(RuntimeError):
                pc.external_inputs(opts)
            av = base / "media/include/libavformat/avformat.h"
            av.parent.mkdir(parents=True)
            av.write_bytes(b"header")
            lib = base / "media/lib/avformat.lib"
            lib.parent.mkdir()
            lib.write_bytes(b"old")
            third = pc.external_inputs(opts)
            lib.write_bytes(b"new")
            self.assertNotEqual(third, pc.external_inputs(opts))

    def test_engine_receipt_tracks_only_its_products(self):
        with tempfile.TemporaryDirectory() as tmp:
            build = Path(tmp)
            game = build / "modern/game/Release/gamemd_x64.exe"
            kit = build / "ffmpeg"
            kit.mkdir()
            unrelated = build / "modern/persistence/Release/yr_save_roundtrip_check.exe"
            unrelated.parent.mkdir(parents=True)
            unrelated.write_bytes(b"before")
            expected = {game, game.with_name(game.name + ".verified.sha256"),
                        build / "Release/yrpp_catalog_check.exe",
                        build / "modern/game/shader-tool/Release/yr_build_raster_shaders.exe"}
            for path in expected:
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_bytes(b"checked")
            self.assertEqual(set(pc.engine_outputs(build, "")), expected)
            before = pc.evidence(pc.engine_outputs(build, ""))
            unrelated.write_bytes(b"after")
            self.assertEqual(before, pc.evidence(pc.engine_outputs(build, "")))
            game.write_bytes(b"changed")
            self.assertNotEqual(before, pc.evidence(pc.engine_outputs(build, "")))
            expected.add(game.with_name("yr_ogg_stream_check.exe"))
            self.assertEqual(set(pc.engine_outputs(build, kit)), expected)
            (kit / "yr-static.txt").touch()
            expected.add(game.with_name(game.name + ".ffmpeg-static.sha256"))
            self.assertEqual(set(pc.engine_outputs(build, kit)), expected)
            with self.assertRaises(FileNotFoundError):
                pc.evidence(pc.engine_outputs(build, kit))

    def test_receipts_bind_success_to_inputs_and_all_outputs(self):
        calls = []

        def execute(folder, log):
            calls.append(1)
            log.write_text("tested", "utf-8")
            (folder / "report").write_text("ok", "utf-8")

        def outputs(folder):
            return [folder / "check.log", folder / "report"]

        with tempfile.TemporaryDirectory() as tmp, patch.object(pc, "identity", return_value="tree"), \
                patch("sys.stdout", new_callable=io.StringIO):
            root = Path(tmp)
            key = dict(tree="tree", compiler="x")
            work = root / "check"
            receipt = work / "passed.json"

            def run():
                pc.checked(root, "check", key, execute, outputs)

            run()
            run()
            self.assertEqual(len(calls), 1)
            (work / "report").unlink()
            run()
            (work / "report").write_text("other", "utf-8")
            run()
            (work / "check.log").unlink()
            run()
            receipt.write_text("{", "utf-8")
            run()
            receipt.write_text(json.dumps({"inputs": key, "outputs": {}}), "utf-8")
            run()
            self.assertEqual(len(calls), 6)
            key["compiler"] = "y"

            def fail(folder, log):
                raise RuntimeError("failed")

            with self.assertRaises(RuntimeError):
                pc.checked(root, "check", key, fail, outputs)
            self.assertFalse(receipt.exists())
            run()
            self.assertEqual(len(calls), 7)
            key["compiler"] = "z"
            with patch.object(pc, "identity", return_value="different"), self.assertRaises(RuntimeError):
                run()
            self.assertFalse(receipt.exists())


if __name__ == "__main__":
    unittest.main()
