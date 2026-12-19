import io
import sqlite3
import unittest
from pathlib import Path
from unittest.mock import patch

import port_api_plan as plan


class PlanTest(unittest.TestCase):
    def setUp(self):
        self.db = sqlite3.connect(":memory:")
        self.addCleanup(self.db.close)
        self.db.row_factory = sqlite3.Row
        self.db.executescript("""
            create table feature(id,repo,signature,status);
            insert into feature values('A001','P','a','待接入'),('K1.1','K','b','部分接入');
            create view todo as select * from feature where status in ('待接入','部分接入');
            create table route(feature,domain);
            insert into route values('A001','TEAM');
            create table capability(id,title);
            insert into capability values('G01','old');
            create table member(cap,feature);
            insert into member values('G01','K1.1');
            create table service(id,role);
            insert into service values('s','宿主发布');
            create table api(name,services_json,kind);
            insert into api values('Table.read','["s ABI 1"]','表成员');
        """)

    def parse(self, text):
        with patch.object(Path, "open", return_value=io.StringIO(text.replace("|", "\t"))):
            return plan.load(self.db, Path("test.tsv"))

    def test_shared_member_and_extra_dependency(self):
        line = "a|E|H|s|info|info|A001 K1.1|test\nb|N|K|new|notify|event|K1.1|test"
        features, _, _, _, actions, mapping = self.parse(line)
        self.assertEqual(mapping["K1.1"], ["a", "b"])
        with self.db:
            plan.save(self.db, actions, mapping, features, {}, {}, [], {})
        self.assertEqual(self.db.execute("select count(*) from phase2_feature").fetchone()[0], 3)
        self.assertEqual(self.db.execute("select count(*) from phase2_action").fetchone()[0], 2)

    def test_separate_features_keep_contract_but_leave_todo(self):
        line = "a|E|H|s|info|info|A001 K1.1|test"
        for state in ("暂无法实现", "加密包暂缓", "地形专项"):
            with self.subTest(state=state):
                self.db.execute("update feature set status=? where id='K1.1'", (state,))
                self.assertEqual(self.db.execute("select count(*) from todo").fetchone()[0], 1)
                features, _, _, _, _, mapping = self.parse(line)
                self.assertEqual(features["K1.1"]["status"], state)
                self.assertEqual(mapping["K1.1"], ["a"])

    def test_reject_drift(self):
        for row in ["a|E|H|s|read|x|A001 K1.1|x", "a|E|P|s|new|x|A001 K1.1|x",
                    "a|N|H|s|new|x|A001 K1.1|x", "a|E|H|s|new|x|A001|x",
                    "a|E|H|s|new|x|A001 A001 K1.1|x",
                    "a|N|P|test|new|x|A001|x\nb|N|K|test|read|x|K1.1|x",
                    "a|E|H|s|new|x|A001|x\nb|E|H|s|new|x|K1.1|x"]:
            with self.subTest(row=row), self.assertRaises(ValueError):
                self.parse(row)

    def test_approved_member_requires_exact_abi(self):
        row = "a|E|H|s|read|x|A001 K1.1|x|TableV1"
        with self.assertRaises(ValueError):
            self.parse(row)
        self.db.execute("update api set name='TableV1.read'")
        self.assertIn("a", self.parse(row)[4])
        self.db.execute("update api set services_json='[\"s ABI 2\"]'")
        with self.assertRaises(ValueError):
            self.parse(row)

    def test_real_ui_mapping(self):
        rows = (plan.HERE / "port_api_links.tsv").read_text(encoding="utf-8").splitlines()
        names = [name for row in rows if row.startswith("W") for name in row.split("\t")[1].split()]
        self.assertEqual(len(names), 51)
        self.assertEqual(len(set(names)), len(names))


if __name__ == "__main__":
    unittest.main()
