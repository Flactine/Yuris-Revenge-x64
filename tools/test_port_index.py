import sqlite3
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

import port_index as idx
import port_catalog as cat


class ParseTest(unittest.TestCase):
    def rows(self, source):
        return {(k,n) for _,k,n,_ in idx.parse_cpp(source)[0]}

    def test_field_operations(self):
        facts = self.rows("void Touch(T *p,T &q) { int a=p->hp; q.hp=1; p->ammo+=1; ++p->level; q.fire(); }")
        self.assertTrue({("read","hp"),("write","hp"),("update","ammo"),("update","level"),("call","fire")} <= facts)
        self.assertNotIn(("read","fire"),facts)
        self.assertNotIn(("write","a"),facts)

    def test_keys_are_only_candidates(self):
        source = r'''void Demo() {
            unit->Read(cfg, "Health");
            unit.Read(x,"Ammo");
            // unit.Read(x,"Fake1");
            /* unit.Read(x,"Fake2"); */
            unit.Write(x,"Literal");
            unit.Read(x,"Prefix." + suffix);
        }'''
        facts = idx.parse_cpp(source)[0]
        self.assertEqual({(n,o) for _,k,n,o in facts if k=="key"}, {("Health","Demo"),("Ammo","Demo")})
        self.assertNotIn("Fake1",{r[2] for r in facts})
        self.assertIn(("string","Literal"),self.rows(source))

    def test_hook_macro_and_comments(self):
        facts = idx.parse_cpp("/*\nDEFINE_HOOK(0x9,Fake,0)\n*/\nDEFINE_HOOK(0xABCD, OnUpdate, 5)\n{ Hit(); }")[0]
        self.assertEqual([(4,"hook","OnUpdate","0xABCD")],[r for r in facts if r[1]=="hook"])
        self.assertIn((5,"call","Hit","OnUpdate"), facts)

    def test_includes_and_qualified_call(self):
        src = '#include <vector>\n#include "local/header.h"\n// #include "fake.h"\nvoid C::f(){ T::g(); }'
        facts = idx.parse_cpp(src)[0]
        self.assertEqual({r[2] for r in facts if r[1]=="include"},{"vector","local/header.h"})
        self.assertIn((4,"call","T::g","C::f"), facts)

    def test_checklists_and_cross_refs(self):
        k = "- [ ] [10.5 Cargo](doc)　**部分接入**　detail"
        p = "### P07 待接入（1）\n- [ ] [N005](doc) **shield**"
        self.assertEqual(next(cat.checklist("K",k))[:3],("K10.5","Cargo","部分接入"))
        self.assertEqual(next(cat.checklist("P",p))[:3],("N005","shield","待接入"))
        cross = '| <a id="a01"></a>**A01 check** | 10.5 | N005、U003 |'
        self.assertEqual([x[2] for x in cat.dependencies(cross)],["K10.5","N005","U003"])


class IndexTest(unittest.TestCase):
    def setUp(self):
        self.db = sqlite3.connect(":memory:")
        self.addCleanup(self.db.close)
        idx.setup(self.db)
        self.db.executescript(cat.SCHEMA)

    def test_incremental_update_delete_and_rollback(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        folder = Path(tmp.name)
        a,b = folder/"a.cpp",folder/"b.cpp"
        a.write_text("void f(){Old();}",encoding="utf8")
        b.write_text("void g(){Other();}",encoding="utf8")

        def inputs(root,code):
            return [(p.name,"native",p) for p in sorted(root.glob("*.cpp"))]

        def scan():
            with self.db:
                return idx.scan(self.db,{"K":folder})[0]["K"]
        with patch.object(idx,"git",return_value="abc"), patch.object(idx,"files",inputs):
            self.assertEqual(scan(),(2,2))
            self.assertEqual(scan(),(2,0))
            self.db.execute("insert into review(feature,signature,note) values('K1.1','a','decision')")
            self.db.commit()
            a.write_text("void f(){New();}",encoding="utf8")
            self.assertEqual(scan(),(2,1))
            b.unlink()
            self.assertEqual(scan(),(1,0))
            a.write_text("void f(){Bad();}",encoding="utf8")
            with patch.object(idx,"parse_cpp",side_effect=ValueError):
                with self.assertRaises(ValueError):
                    scan()
            self.assertEqual(idx.rows(self.db,"select name from evidence where kind='call'"),[("New",)])
            self.assertEqual(idx.rows(self.db,"select note from review"),[("decision",)])

    def test_separate_items_keep_history_without_reopening_tasks(self):
        for key, status in zip(("5.5", "3.5", "14.1"), cat.SEPARATE):
            line = f"- [ ] [{key} 保留记录](manual.md)　**{status}**　说明"
            fid, _, actual, *_ = next(cat.checklist("K", line))
            self.assertEqual(actual, status)
            self.db.execute("insert into feature(id,status,repo) values(?,?,'K')", (fid, actual))
        self.assertEqual(idx.rows(self.db,"select count(*) from feature"), [(3,)])
        self.assertEqual(idx.rows(self.db,"select id from todo"), [])

    def test_old_markers_do_not_reopen_completed_rows(self):
        db = self.db
        for fid,status in [("K1.1","主流程已接入"),("N005","部分接入")]:
            db.execute("insert into feature(id,status,repo) values(?,?,?)",(fid,status,"K" if fid.startswith("K") else "P"))
            db.execute("insert into cross_ref values('A01','demo',?,1)",(fid,))
        self.assertEqual(idx.rows(db,"select * from open_cross"),[])
        db.execute("update feature set status='部分接入' where id='K1.1'")
        self.assertEqual(idx.rows(db,"select k,p from open_cross"),[("K1.1","N005")])
        cat.rules(db,"G01\tcandidate\tcase\tK1.1 N005\tmissing.service\t-\tverify")
        self.assertEqual(idx.rows(db,"select service from reuse"),[("missing.service",)])


if __name__ == "__main__":
    unittest.main()
