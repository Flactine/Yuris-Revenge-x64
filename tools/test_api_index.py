# SPDX-License-Identifier: GPL-3.0-or-later
import json
from pathlib import Path
import tempfile
import unittest

import api_index as api


class CatalogueTest(unittest.TestCase):
    def parse(self, text, path=api.EXT + "demo.h"):
        parser = api.Parser(api.Language(api.tree_sitter_cpp.language()))
        return api.header_entries(path, text, parser)

    def test_public_surface_and_overloads(self):
        rows = self.parse("""namespace YR::Common {
            namespace Detail { void Ignore(); }
            namespace Combat::Engine { int Internal(); }
            int Read(int); double Read(double);
            class Example {
                int Secret();
            public:
                Example() {}
                Example& operator=(const Example&) = delete;
                template<class T> T* Get() const { return nullptr; }
            };
        }""", api.GAME + "common_demo.h")
        self.assertEqual([e.name for e in rows], [
            "YR::Common::Read", "YR::Common::Read", "YR::Common::Example",
            "YR::Common::Example::Example", "YR::Common::Example::Get"])
        self.assertNotEqual(rows[0].signature, rows[1].signature)
        self.assertIn("template<class T>", rows[-1].signature)
        self.assertNotIn("nullptr", rows[-1].signature)

    def test_pointer_alias_optional_tail_and_erased_table(self):
        source = """#define YR_PLACING_SERVICE "Phobos.ExtendedBuildingPlacing"
        typedef int (__cdecl *Action)(int arg);
        struct Demo {
          Action exec;
          // Optional tail.
          void (__cdecl *refresh)(int id,
                                  int frame);
          int (__cdecl *report)(int);
        };
        struct Larger { Demo base; Action extra; };
        """
        rows = self.parse(source)
        code = """// Lookup<Missing>(YR_PLACING_SERVICE,1);
        auto a = Lookup<Demo>(YR_PLACING_SERVICE, 1);
        auto b = module.FindService(YR_PLACING_SERVICE, 1, sizeof(Larger));
        """
        services = api.connect_services(rows, {"demo.h": source}, [("host.cpp", code)])
        self.assertEqual(next(iter(services.values()))["tables"], ["Demo", "Larger"])
        self.assertEqual([r.name for r in rows if r.optional], ["Demo.refresh", "Demo.report"])
        self.assertEqual(len([r for r in rows if r.kind == "表成员" and r.services]), 4)

    def test_inline_union_callbacks_keep_full_member_path(self):
        rows = self.parse("""typedef struct Event {
            union {
                struct { int count; int (__cdecl *at)(int); } pick;
                struct { int (__cdecl *at)(int, int); } group;
            } data;
        } Event;""")
        self.assertEqual([r.name for r in rows if r.kind == "表成员"],
                         ["Event.data.pick.at", "Event.data.group.at"])

    def test_nested_callback_is_a_parameter_not_a_second_service_member(self):
        rows = self.parse("""struct Policy {
            int (__cdecl *configure)(const char* name,
                int (__cdecl *find_sound)(const char*), int* result);
        };""")
        methods = [r for r in rows if r.kind == "表成员"]
        self.assertEqual([r.name for r in methods], ["Policy.configure"])
        self.assertIn("(__cdecl *find_sound)(const char*)", methods[0].signature)

    def test_publication_and_literal_lookup(self):
        rows = self.parse("struct Data { int field; };")
        services = api.connect_services(rows, {}, [
            ("host.cpp", 'registry->publish(context, "game.demo", 2, &data, sizeof(Data));'),
            ("ui.cpp", 'Lookup<Data>("other.name", 1);')])
        self.assertEqual(services["game.demo ABI 2"]["role"], "宿主发布")
        self.assertEqual(services["other.name ABI 1"]["role"], "宿主查询")

    def test_counter_queue_prefix_and_full_lookup(self):
        header = api.EXT + "counter_queue.h"
        text = (api.ROOT / header).read_text("utf-8-sig")
        entries = self.parse(text, header)
        code = ("GameModule().FindService(YR_COUNTER_QUEUE_SERVICE,1,prefix);\n"
                "Lookup<YR_CounterQueueV1>(YR_COUNTER_QUEUE_SERVICE,1);")
        rows = api.connect_services(entries, {header: text}, [("queue.cpp", code)])
        label = "yr.counter.queue ABI 1"
        self.assertEqual(list(rows), [label])
        row = rows[label]
        self.assertEqual((row["role"], row["version"], row["tables"]),
                         ("宿主查询", 1, ["YR_CounterQueueV1"]))
        self.assertEqual(row["sites"], ["queue.cpp#L1", "queue.cpp#L2"])
        self.assertEqual([(e.name, e.optional, e.services) for e in entries if e.kind == "表成员"],
                         [("YR_CounterQueueV1.save_slot", False, [label]),
                          ("YR_CounterQueueV1.load_slot", False, [label]),
                          ("YR_CounterQueueV1.meter_id", True, [label])])

    def test_unresolved_service_fails(self):
        with self.assertRaisesRegex(ValueError, "without confirmed ABI"):
            api.connect_services([], {"test.h": '#define TEST_SERVICE "service"'}, [])
        with self.assertRaisesRegex(ValueError, "verify service table"):
            api.connect_services([], {}, [("code", 'Lookup<Unknown>("service", 1);')])

    def test_chapter_links_do_not_imply_calls(self):
        rows = self.parse("struct Demo { int (__cdecl *do_it)(int); };")
        services = api.connect_services(rows, {}, [("code", 'Lookup<Demo>("test.demo",1);')])
        docs = [("topic.md", "# 服务\ntest.demo test.demo\n## 详情\nDemo.do_it\n"
                 "```cpp\n# this is not a heading\nDemo.do_it\n```\n## 相似名\nDemo.do_it_later\n")]
        chapters = api.chapter_refs(rows, services, docs)
        self.assertEqual(list(chapters), ["topic.md#L1", "topic.md#L3"])
        self.assertEqual(services["test.demo ABI 1"]["refs"], ["topic.md#L1"])
        self.assertEqual(rows[-1].refs, ["topic.md#L3"])

    def test_embedded_data_does_not_break_html(self):
        rows = self.parse("struct Demo { int id; };")
        rows[0].note = "</script><script>alert(1)</script>"
        with tempfile.TemporaryDirectory() as tmp:
            folder = Path(tmp)
            api.write_bundle(folder, (rows, {}, {}), "../", "test")
            markup = (folder / "index.html").read_text("utf-8")
            self.assertNotIn(rows[0].note, markup)
            model = json.loads((folder / "api-index.json").read_text("utf-8"))
            self.assertEqual(model["entries"][0]["note"], rows[0].note)

    def test_header_reference_does_not_claim_member_use(self):
        rows = self.parse("struct Demo { void (__cdecl *go)(void); };")
        docs = [("modern/guide.md", "# Example\n[Example](game/extensions/demo.h#L1)")]
        chapters = api.chapter_refs(rows, {}, docs)
        self.assertEqual(chapters["modern/guide.md#L1"]["headers"], [api.EXT + "demo.h"])
        self.assertFalse(rows[-1].refs)
        self.assertEqual(rows[-1].header_refs, ["modern/guide.md#L1"])


class RepositoryTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.rows, cls.services, cls.chapters = api.collect()

    def test_approved_port_members_resolve_to_one_service(self):
        by_name = {r.name: r.services for r in self.rows if r.kind == "表成员"}
        seen = set()
        for line in (api.ROOT / "tools/port_api_plan.tsv").read_text(encoding="utf-8").splitlines():
            if not line or line.startswith("#"):
                continue
            code, kind, owner, service, op, _, _, _, table = line.split("\t")
            if table == "-":
                continue
            with self.subTest(code=code):
                label = service + " ABI 1"
                self.assertIn(kind, {"N", "E"})
                self.assertNotIn((service, op), seen)
                seen.add((service, op))
                self.assertEqual(by_name[table + "." + op], [label])
                self.assertEqual(self.services[label]["role"], "宿主发布" if owner == "H" else "宿主查询")
        self.assertTrue(seen)

    def test_observation_lookup_borrows_only_the_shared_prefix(self):
        catalog = self.services["yr.ae.observation ABI 1"]
        self.assertEqual(catalog["role"], "宿主查询")
        self.assertEqual(set(catalog["tables"]), {"YR_ObservationLayersV1", "YR_ObservationLayerSyncV1"})
        self.assertEqual({s.split("#")[0].rsplit("/", 1)[-1] for s in catalog["sites"]},
                         {"attach_runtime.inc", "rules_session.cpp"})
        primary = self.services["phobos.attach_effect ABI 1"]["tables"]
        self.assertIn("YR_AttachPlansV1", primary)
        self.assertIn("YR_AttachSyncV1", primary)
        self.assertNotIn("YR_ObservationLayersV1", primary)

    def test_host_services_and_named_callback_types(self):
        self.assertEqual(self.services["yr.techno.reader ABI 1"]["role"], "宿主发布")
        self.assertEqual(self.services["yr.simulation.v1 ABI 1"]["role"], "宿主发布")
        names = {r.name: r for r in self.rows}
        self.assertEqual(names["PhobosBannerV1.tick"].services, ["Phobos.Banner ABI 1"])
        for method in ("read_foot", "read_relation", "read_cell"):
            callback = names["YR_TechnoReaderV1." + method]
            self.assertTrue(callback.optional)
            self.assertEqual(callback.services, ["yr.techno.reader ABI 1"])
        self.assertTrue(names["PhobosPlacingAutoV1.decide"].optional)
        self.assertEqual(len([r for r in self.rows if r.name == "YR::Common::Space::Lookup"]), 2)
        self.assertIn("YR::Common::ScenarioState::Accepts", names)
        self.assertIn("YR_Extension_Services", names)
        self.assertNotIn("YR::Common::Detail::OnThread", names)

    def test_references_resolve_both_ways(self):
        refs = {r.name: r.refs for r in self.rows}
        refs.update({s["id"]: s["refs"] for s in self.services.values()})
        self.assertTrue(refs["PhobosPlacingV1.schedule"])
        self.assertTrue(refs["YR::Common::Active"])
        for key, chapter in self.chapters.items():
            self.assertFalse(key.startswith(api.INDEX))
            for symbol in chapter["symbols"]:
                self.assertIn(key, refs[symbol])
        for name, targets in refs.items():
            for key in targets:
                self.assertIn(name, self.chapters[key]["symbols"])

    def test_test_module_is_not_a_host_publication(self):
        self.assertNotIn("test.modules ABI 1", self.services)
        for service in self.services.values():
            for site in service["sites"]:
                self.assertNotRegex(site, r"^modern/game/yrpp_\w+_(?:peer|test)\.(?:cpp|inc)#")

    def test_declaration_and_service_links_resolve(self):
        locations = [f"{r.path}#L{r.line}" for r in self.rows]
        for s in self.services.values():
            locations.extend(s["sites"])
        lengths = {}
        for loc in locations + list(self.chapters):
            path, line = loc.rsplit("#L", 1)
            if path not in lengths:
                lengths[path] = len(api.read(path).splitlines())
            self.assertTrue(1 <= int(line) <= lengths[path], loc)


if __name__ == "__main__":
    unittest.main()
