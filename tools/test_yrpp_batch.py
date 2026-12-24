import unittest

from yrpp_batch import preview


class BatchTest(unittest.TestCase):
    def test_only_complete_calls(self):
        sample = b'''// ini->ReadBool("S","A",true)
#define T ini->ReadBool("S","A",true)
void f() { auto value=ini->ReadBool("S","A",true);
    auto other=ini->ReadBool(sec,key,Default()); unit->Ammo--; unit->QueueMission(k); }
'''
        report, output = preview(sample,ini_object="ini")
        self.assertEqual(report["counts"],dict(replace=1,review=1,manual=2))
        self.assertEqual(output.count(b"YRpp::Ini::FirstBool"),1)
        self.assertIn(b"unit->Ammo--",output)
        self.assertEqual(preview(output,ini_object="ini")[1],output)

    def test_profile_and_qualified_receivers(self):
        pair=b'flag(*cfg, YR_INI_MAP, type, key, flag(*cfg, YR_INI_RULES, type, key, false))'
        sample=b'bool f(){return '+pair+b';}'
        self.assertEqual(preview(sample)[1],sample)
        self.assertIn(b'YRpp::Ini::RulesFlag',preview(sample,"controls")[1])
        changed=sample.replace(b'type',b'other',1)
        self.assertEqual(preview(changed,"controls")[1],changed)
        changed=sample.replace(b'flag(*cfg',b'other.flag(*cfg',1)
        self.assertEqual(preview(changed,"controls")[1],changed)

    def test_recovered_function_is_not_edited(self):
        bad=b'bool f(){bad && ; return m.capacity <= 0 || m.ammo >= m.capacity;}'
        report, output=preview(bad,"team")
        self.assertFalse(report["parse_ok"])
        self.assertEqual(output,bad)

    def test_offsets_and_legacy_hooks(self):
        source='// 注释\nvoid f(){a->Health=1; return m.capacity <= 0 || m.ammo >= m.capacity;}\n'
        report, out=preview(source.encode(),"team")
        self.assertEqual(report["counts"],dict(manual=1, replace=1))
        self.assertIn("注释\nvoid f(){a->Health=1; return !YRpp::AmmoView",out.decode())

    def test_cell_units_need_confirmation_and_never_double_qualify(self):
        source=b'int f(int x){return x*Unsorted::LeptonsPerCell + YRpp::Unsorted::LeptonsPerCell;}'
        self.assertEqual(preview(source)[1],source)
        report,out=preview(source,cell_units=256)
        self.assertEqual(report["counts"],{"replace":1})
        self.assertEqual(out.count(b"YRpp::Unsorted::"),2)
        self.assertEqual(preview(out,cell_units=256)[1],out)


if __name__=="__main__":
    unittest.main()
