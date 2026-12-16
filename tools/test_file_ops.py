# SPDX-License-Identifier: MIT
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

from file_ops import atomic_output, table_lock


class FileOperationTests(unittest.TestCase):
    def test_concurrent_creator_keeps_its_file(self):
        with tempfile.TemporaryDirectory() as tmp:
            dest = Path(tmp) / "new bundle.json"
            with self.assertRaises(FileExistsError):
                with atomic_output(dest, mode="w") as stream:
                    stream.write("candidate")
                    dest.write_text("first writer")
            self.assertEqual(dest.read_text(), "first writer")
            self.assertEqual(list(dest.parent.iterdir()), [dest])

    def test_failed_replace_keeps_original_and_cleans_temporary(self):
        with tempfile.TemporaryDirectory() as tmp:
            dest = Path(tmp) / "attempts.csv"
            dest.write_text("previous")
            with self.assertRaisesRegex(ValueError, "interrupted"):
                with atomic_output(dest, mode="w", replace=True) as stream:
                    stream.write("partial")
                    raise ValueError("interrupted")
            self.assertEqual(dest.read_text(), "previous")
            self.assertEqual(list(dest.parent.iterdir()), [dest])

    def test_replacing_table_does_not_release_writer_lock(self):
        child = """
import sys
from pathlib import Path
from file_ops import table_lock
table = Path(sys.argv[1])
print('ready', flush=True)
with table_lock(table.parent):
    print(table.read_text(), flush=True)
"""
        with tempfile.TemporaryDirectory() as tmp:
            table = Path(tmp) / "attempts.csv"
            table.write_text("before")
            with table_lock(table.parent):
                with atomic_output(table, mode="w", replace=True) as stream:
                    stream.write("after")
                writer = subprocess.Popen([sys.executable, "-c", child, str(table)],
                                          cwd=Path(__file__).parent, stdout=subprocess.PIPE, text=True)
                self.addCleanup(writer.stdout.close)
                self.assertEqual(writer.stdout.readline().strip(), "ready")
                with self.assertRaises(subprocess.TimeoutExpired):
                    writer.wait(timeout=0.2)
            self.assertEqual(writer.wait(timeout=10), 0)
            self.assertEqual(writer.stdout.read().strip(), "after")
