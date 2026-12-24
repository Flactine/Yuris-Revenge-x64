from collections import defaultdict
from contextlib import closing
from pathlib import Path
import sqlite3
import tempfile
import unittest

import port_batch as batch
import port_catalog
import port_convert as convert
import port_index


HEADER = "typedef struct PH_TestV1 { uint32_t present; double height; int32_t list[4]; } PH_TestV1;"
SOURCE = """void Read(PH_TestV1 *out) {
    if (ReadField(cfg, section, "Speed", out->height)) out->present |= 1u << 2;
}"""


class Routes(unittest.TestCase):
    def test_specific_routes_override_plan_and_preserve_shared_ids(self):
        with tempfile.TemporaryDirectory() as td:
            p = Path(td)/"modules.tsv"
            p.write_text("A\ta.cpp\tZ01\t-\nB\tb.cpp\t-\tF1\nC\tc.cpp\t-\tF1\n", encoding="utf8")
            with self.assertRaisesRegex(ValueError, "unindexed"):
                batch.load_routes(p, {"a.cpp"}, {"Z01"})
            _, default, direct = batch.load_routes(p, {"a.cpp","b.cpp","c.cpp"}, {"Z01"})
            self.assertEqual(batch.routes_for("F1", ["Z01"], default, direct), ["B","C"])
            self.assertEqual(batch.routes_for("F2", ["Z01","Z01"], default, direct), ["A"])
            self.assertEqual(batch.routes_for("F3", [], default, direct), [])

    def test_inactive_does_not_inflate_module_total(self):
        rows = [dict(id=str(i), repo="P", modules=["A"], scope=batch.bucket(status),
                     mirror=[], check={"reason":"未定位"})
                for i,status in enumerate(["待接入","部分接入","主流程已接入","待核实","暂无法实现","宿主替代"])]
        module, = batch.groups(rows, {"A":["a.cpp"]})
        self.assertEqual(module["P"], ["0","1"])
        self.assertEqual(module["review"], ["3"])
        self.assertEqual(module["total"], 2)

    def test_hook_token_boundaries(self):
        index = batch.method_index([("UnitClass::AI", "unit.cpp",1),
                                    ("void UnitClass::AI_Update", "unit.cpp",2)])
        self.assertEqual(batch.host_methods(["Mix/a.cpp:12 UnitClass_AI_Update_X"], index),
                         ["H/unit.cpp:2 UnitClass::AI_Update"])
        self.assertFalse(batch.host_methods(["UnitClass_Airport", "TechnoClass_AI"], index))

    def test_spreadsheet_formulas(self):
        self.assertEqual(batch.safe_text(" =cmd\t\n"), "' =cmd  ")


class Conversion(unittest.TestCase):
    def views(self, source=SOURCE, sdk=HEADER, valid=True):
        return convert.bindings(source, HEADER, sdk, "src/rule_views.cpp",
                                {(2,"speed")} if valid else set())

    def test_mismatch_or_unverified_field_rejected(self):
        self.assertFalse(self.views(sdk=HEADER.replace("double","int32_t")))
        self.assertFalse(self.views(source=SOURCE.replace("height","list")))
        self.assertFalse(self.views(source=SOURCE.replace("<< 2","<< 32")))
        self.assertFalse(self.views(valid=False))

    def test_named_mask_consistency(self):
        source = SOURCE.replace("1u << 2","YR_BIT")
        header = HEADER + "\nenum { YR_BIT = 1u << 3 };"
        args = ("src/phase3_rules.cpp", {(2,"speed")})
        self.assertTrue(convert.bindings(source, header, header, *args))
        self.assertFalse(convert.bindings(source, header, header.replace("<< 3","<< 4"), *args))

    def test_do_not_guess_between_sources(self):
        line = 'this->Speed.Read(ini, section, "Speed");'
        reads = {"speed": {("Mix/a.cpp:2",line)}}
        rows = convert.conversions("F1", reads, self.views())
        self.assertIn("view.present & (1u << 2)", convert.header(rows, True))
        self.assertIn("view.height : fallback", rows[0][6])
        reads["speed"].add(("Mix/b.cpp:2",line))
        self.assertEqual(convert.conversions("F1", reads, self.views()), [])

    def test_typed_read_preserves_case_and_default(self):
        reads = {"demo.key": {("K/a.cpp:3",'ini->ReadBool(type->ID, "Demo.Key", old.value)')}}
        row, = convert.conversions("K1.2", reads, {})
        self.assertIn('"Demo.Key", fallback) : fallback', row[6])
        self.assertIn('nullptr', row[7])


class EvidenceTest(unittest.TestCase):
    def test_declaration_only_macro_and_direct_read_are_distinct(self):
        with tempfile.TemporaryDirectory() as td, closing(sqlite3.connect(":memory:")) as db:
            port_index.setup(db)
            db.executescript(port_catalog.SCHEMA)
            roots = {repo: Path(td)/repo for repo in ("P","H")}

            def add(repo, layer, path, data):
                file = roots[repo]/path
                file.parent.mkdir(parents=True, exist_ok=True)
                file.write_bytes(data.encode())
                cur = db.execute("insert into file values(null,?,?,?,?,?,0)",
                                 (repo,path,layer,port_index.digest(data.encode()),"utf8"))
                db.executemany("insert into fact values(?,?,?,?,?)",
                               [(cur.lastrowid,*row) for row in port_index.parse_cpp(data)[0]])

            def check():
                ev = batch.Evidence(db, roots, {"speed"})
                trace, _ = ev.trace("P","speed")
                return batch.verify(dict(trace=[trace], stale=False, modules=["Movement"],
                                         refs=defaultdict(list), services={}))

            add("H","host","modern/game/extensions/phobos_rule_views.h",HEADER)
            add("P","sdk","sdk/phobos_rule_views.h",HEADER)
            add("P","native","src/rule_views.cpp",SOURCE)
            add("H","test","tests/a.cpp",'void test() { assert(v.height); read("Speed"); }')
            self.assertEqual(check()["declaration"], ["speed"])
            add("H","host","src/macro.cpp","#define APPLY(a) use(a, height)")
            self.assertEqual(check()["declaration"], [])
            self.assertEqual(check()["gaps"], ["speed"])
            add("H","host","src/run.cpp","int get(T v) { return v.height; }")
            self.assertTrue(check()["host"])
            self.assertEqual(check()["gaps"], [])
            (roots["P"]/"src/rule_views.cpp").write_bytes(b"changed")
            with self.assertRaisesRegex(ValueError, "Stale index"):
                check()


if __name__ == "__main__":
    unittest.main()
