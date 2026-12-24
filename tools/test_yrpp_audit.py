import sqlite3
import unittest
from unittest.mock import patch

import yrpp_audit as audit


class AuditTest(unittest.TestCase):
    def setUp(self):
        self.db = sqlite3.connect(":memory:")
        self.addCleanup(self.db.close)
        self.db.executescript("""
            create table service(id, version, role, sites_json);
            create table api(name, path, services_json, kind);
            create table usage(service, repo, path, line);
            insert into service values('yr.ui.controls', 1, '宿主发布', '["host.cpp#L15"]');
            insert into api values('YR_ControlsV1.create', 'modern/game/extensions/controls_api.h',
                '["yr.ui.controls ABI 1"]', '表成员');
        """)
        self.row = ["W01", "N", "H", "yr.ui.controls", "create", "button", "X143", "", "YR_ControlsV1"]
        self.path = audit.EXT / "controls_api.h"
        self.copies = {s: {self.path.name: audit.tables(self.path.read_text("utf-8-sig"))} for s in "KP"}

    def run_plan(self, *rows):
        with patch.object(audit.port_batch, "read_table", return_value=rows):
            return audit.operations(self.db, self.copies)

    def test_direction_and_site(self):
        entry = self.run_plan(self.row)["W01"]
        self.assertEqual(entry[4], "已核对表声明")
        self.assertEqual(entry[-2], "H/host.cpp:15")
        self.row[2] = "K"
        with self.assertRaisesRegex(ValueError, "direction"):
            self.run_plan(self.row)
        self.db.execute("update service set role='宿主查询'")
        self.assertEqual(self.run_plan(self.row)["W01"][4], "有声明，未见发布方引用")

    def test_duplicate_or_changed_table(self):
        with self.assertRaisesRegex(ValueError, "duplicate"):
            self.run_plan(self.row, self.row)
        self.copies["P"][self.path.name]["YR_ControlsV1"].reverse()
        with self.assertRaisesRegex(ValueError, "incompatible P"):
            self.run_plan(self.row)

    def test_absent_abi_or_member(self):
        self.row[4] = "missing"
        self.assertEqual(self.run_plan(self.row)["W01"][4], "未定位成员 missing")
        self.db.execute("update service set version=2")
        self.assertEqual(self.run_plan(self.row)["W01"][4], "未发现服务")

    def test_native_locations(self):
        for code in audit.NATIVE:
            self.assertRegex(audit.native_anchor(code), r"^H/.*:\d+ \w+")

    def test_safe_cells_and_unmapped(self):
        self.assertEqual(audit.tsv("a b", [("=A1", "x\ty")]), "a\tb\n'=A1\tx y\n")
        with self.assertRaisesRegex(ValueError, "unmapped"):
            list(audit.rows([dict(id="Z1", scope="待补", actions=[],
                                 check=dict(old=False, native=False, test=False))], {}))

    def test_reject_repeated_ui_export(self):
        with self.assertRaisesRegex(ValueError, "missing or repeated"):
            audit.port_api_plan.verify_widgets({"W01": ["Create"] * 51}, None)
