# SPDX-License-Identifier: GPL-3.0-or-later
import unittest
from collections import Counter
from yrpp_inventory import clean, rows, uses, vocabulary


class InventoryTest(unittest.TestCase):
    symbols = vocabulary([("mock.h", """
class NOVTABLE TechnoClass : public ObjectClass {
    virtual bool IsAlliedWith(HouseClass* other) R0;
    int Health;
    void Stop();
};
using CoordStruct = Vector3D<int>;
namespace Unsorted { }
""")])

    def test_literals_and_lines(self):
        sample = r'''#include <TechnoClass.h>
// x->Stop()
"TechnoClass::Array\" and p->Health"
R"doc(sample ->Stop() " // foo)doc"
/* a->Health
   b->Stop() */
p->Health;'''
        text = clean(sample)
        self.assertEqual(text.count("\n"), sample.count("\n"))
        self.assertEqual(list(uses(text, self.symbols)), [("field", "Health", text.index("->"))])

    def test_names(self):
        text = "TechnoClass::Array; CoordStruct x; p -> IsAlliedWith (h); f.Stop(); y.Health; f.Ignore();"
        self.assertEqual([(group, name) for group, name, _ in uses(text, self.symbols)],
                         [("type", "TechnoClass"), ("static", "TechnoClass::Array"), ("type", "CoordStruct"),
                          ("method", "IsAlliedWith"), ("method", "Stop"), ("field", "Health")])

    def test_filters(self):
        text = "EnumFunctions::CanTargetHouseDetailed(f, a, b); MyOther::CanTargetHouse(f, a, b);"
        self.assertEqual(list(uses(text, self.symbols)), [("filter", "CanTargetHouseDetailed", 0)])

    def test_rank_by_reach_before_frequency(self):
        a, b = ("method", "A"), ("method", "B")
        p = Counter({a: 500, b: 1}), Counter({a: 1, b: 1}), {a: "a", b: "b"}
        k = Counter({b: 1}), Counter({b: 1}), {b: "b2"}
        self.assertEqual(list(rows(p, k)), [["method", "B", 1, 1, 1, 1, "b", "b2"],
                                            ["method", "A", 500, 1, 0, 0, "a", ""]])
