"""Standalone SDK generation and packaging regression tests."""
import re
import shutil
import subprocess
import unittest
from zipfile import ZipFile
from pathlib import Path
from tempfile import TemporaryDirectory
from types import SimpleNamespace
from unittest.mock import patch

import yrpp_sdk as sdk
import yrpp_sdk_install as installer


class SDKTest(unittest.TestCase):
    def test_dynamic_publication_stops_before_next_sizeof(self):
        index = sdk.api_index
        tables = [SimpleNamespace(scope=index.ABI, kind="结构", name=n,
                  signature="", topic="", services=[])
                  for n in ("YR_BOperationsV1", "YR_SimulationV1")]
        source = ('publish(ctx, "yr.b.operations", 1, Ops(), Ops()->struct_size) || '
                  'publish(ctx, "yr.simulation.v1", 1, Sim(), sizeof(YR_SimulationV1));')
        bindings = index.connect_services(tables, {}, [("fixture.cpp", source)])
        self.assertEqual(bindings["yr.b.operations ABI 1"]["tables"], ["YR_BOperationsV1"])
        self.assertEqual(bindings["yr.simulation.v1 ABI 1"]["tables"], ["YR_SimulationV1"])
        with self.assertRaisesRegex(ValueError, "verify service table"):
            index.connect_services(tables, {}, [("fixture.cpp", source.replace("yr.b.operations", "yr.unknown"))])

    def test_native_handshake_fixture_matches_release(self):
        header = (sdk.ROOT / "modern/network/protocol.h").read_text("utf-8-sig")
        current = int(re.search(r"Version\s*=\s*(0x[0-9A-Fa-f]+);", header)[1], 16)
        fixture = (sdk.ROOT / "modern/game/common_house_check.inc").read_text("utf-8-sig")
        calls = re.findall(r"(!?)NetworkProtocol::Matches_Build\((0x[0-9A-Fa-f]+)u\)", fixture)
        self.assertEqual([int(code, 16) for neg, code in calls if not neg], [current])
        rejected = {int(code, 16) for neg, code in calls if neg}
        self.assertNotIn(current, rejected)
        self.assertTrue({current - 1, current - 2, 0xffffffff} <= rejected)

    def test_protocol_must_match_before_packaging(self):
        declaration = "inline constexpr std::int32_t Version = 0x6405008C;"
        text = "本次联机与原生回放使用 0x6405008C。"
        sdk.check_protocol(declaration, text)
        for header, readme in [(declaration, text.replace("8C", "8B")), ("", ""),
                               (declaration, text * 2), (declaration + "\n" + declaration, text)]:
            with self.assertRaisesRegex(ValueError, "protocol mismatch"):
                sdk.check_protocol(header, readme)

    def test_standalone_package(self):
        generated, data, guide = sdk.bundle()
        self.assertEqual(sdk.check(generated, sdk.EXT), [])
        self.assertIn('YRPP_TABLE(YR_ObservationLayersV1, "yr.ae.observation", Extension, YR_AttachEffectV1, true, false)',
                      data[sdk.CONTRACTS])
        with TemporaryDirectory() as temp:
            root = Path(temp)
            package = root / "sdk.zip"
            sdk.archive(package, data, guide)
            with ZipFile(package) as archive:
                self.assertIn("sdk/counter_slots.h", archive.namelist())
                self.assertCountEqual([n[4:] for n in archive.namelist() if n.startswith("sdk/")], data.keys())
                manifest = archive.read("SHA256SUMS").decode("utf8").splitlines()
                self.assertCountEqual(manifest, [
                    f"{sdk.hashlib.sha256(archive.read(n)).hexdigest()}  {n}"
                    for n in archive.namelist() if n != "SHA256SUMS"])
                archive.extractall(root)
            headers = root / "sdk"
            self.assertEqual((headers / "counter_queue.h").read_text("utf8"),
                             (sdk.EXT / "counter_queue.h").read_text("utf-8-sig"))
            for name in ("yrpp_c.h", sdk.CATALOG):
                self.assertEqual((headers / name).read_text("utf8").splitlines().count('#include "counter_queue.h"'), 1)
            contracts = (headers / sdk.CONTRACTS).read_text("utf8").splitlines()
            self.assertEqual([line for line in contracts if "YR_CounterQueueV1" in line], [
                'YRPP_TABLE(YR_CounterQueueV1, "yr.counter.queue", Extension, YR_CounterQueueV1, true, false)',
                "YRPP_MEMBER(YR_CounterQueueV1, save_slot)",
                "YRPP_MEMBER(YR_CounterQueueV1, load_slot)",
                "YRPP_MEMBER(YR_CounterQueueV1, meter_id)"])
            services = (root / "SERVICES.md").read_text("utf8")
            self.assertEqual(services, guide)
            self.assertIn("`yr.counter.queue` ABI 1", services)
            self.assertIn("[`YR_CounterQueueV1`](sdk/counter_queue.h)", services)
            sdk.check_protocol((sdk.ROOT / "modern/network/protocol.h").read_text("utf-8-sig"),
                               (root / "README.md").read_text("utf8"))
            staged = root / "provider"
            digest = sdk.hashlib.sha256(package.read_bytes()).hexdigest()
            with self.assertRaisesRegex(ValueError, "SHA256"):
                installer.stage(package, "0" * 64, staged)
            self.assertFalse(staged.exists())
            self.assertEqual(installer.stage(package, digest, staged, True), len(data) + 3)
            with self.assertRaises(FileExistsError):
                installer.stage(package, digest, staged)
            for short in sdk.SHORT:
                alias = staged / short.replace("_api.h", ".h")
                self.assertEqual(alias.read_text(), f'#pragma once\n#include "{short}"\n')
                self.assertEqual((staged / short).read_bytes(), (root / "sdk" / short).read_bytes())
            self.assertEqual(sdk.check(sdk.distribution(data, staged), staged), [])
            for name in sdk.SHORT:
                path = staged / name.replace("_api.h", ".h")
                old = path.read_text()
                path.write_text(sdk.LICENSE + old)
                self.assertFalse(sdk.check(sdk.distribution(data, staged), staged))
                path.write_text(old + "#define LOCAL_CHANGE 1\n")
                with self.assertRaisesRegex(ValueError, "preserve divergent"):
                    sdk.sync(data, [staged])
                self.assertTrue(path.read_text().endswith("#define LOCAL_CHANGE 1\n"))
                path.write_text(old)
                header = staged / name
                body = header.read_bytes()
                header.write_bytes(body + b"// local\n")
                with self.assertRaisesRegex(ValueError, "preserve divergent"):
                    sdk.sync(data, [staged])
                header.write_bytes(body)
                # Earlier distributions used the opposite direction.
                path.write_text(data[name], encoding="utf-8")
                header.write_text(sdk.LICENSE + f'#pragma once\n#include "{path.name}"\n')
                self.assertFalse(sdk.check(sdk.distribution(data, staged), staged))
            self.check_event_guide(root)
            self.assertFalse(sdk.check(data, root / "sdk"))
            if not shutil.which("cl"):
                self.skipTest("native consumer requires an x64 MSVC developer shell")
            # Copy the translation units out of the tree. Only the extracted
            # include directory and the standard toolchain are available.
            tests = Path(__file__).with_name("yrpp_sdk_tests")
            sources = ["slots_provider.cpp", "slots_consumer.cpp", "client_provider.cpp",
                       "client_check.cpp", "events.cpp", "compatibility.cpp",
                       "client_module.cpp", "client_loader.cpp", "presentation.cpp"]
            for name in sources:
                shutil.copyfile(tests / name, root / name)
            def compile_test(*files, exe=None):
                args = ["cl", "/nologo", "/std:c++20", "/EHsc", "/permissive-", "/utf-8",
                        "/Isdk", *files, "/Fe:" + exe if exe else "/c"]
                subprocess.run(args, cwd=root, check=True)
                if exe:
                    subprocess.run([root / exe], cwd=root, check=True)

            compile_test("slots_provider.cpp", "slots_consumer.cpp", exe="consume.exe")
            compile_test("yrpp_catalog_check.cpp", exe="catalog.exe")
            # The existing peer fragments are test callbacks. Compile them
            # outside the project without a host translation unit or library.
            for fragment in re.findall(r'^#include "(yrpp_b3_\w+_peer\.inc)"',
                                       (root / "events.cpp").read_text("utf8"), re.M):
                shutil.copyfile(sdk.EXT.parent / fragment, root / fragment)
            compile_test("events.cpp", exe="events.exe")
            for name, other in (("hud", "factory"), ("factory", "hud")):
                dll = f"probe_{name}.dll"
                subprocess.run(["cl", "/nologo", "/std:c++20", "/EHsc", "/permissive-", "/utf-8",
                                "/Isdk", "/LD", "/DTEST_" + name.upper(), "client_module.cpp",
                                "/Fe:" + dll], cwd=root, check=True)
                imports = subprocess.check_output(["dumpbin", "/dependents", dll], cwd=root)
                self.assertNotIn(f"probe_{other}.dll".encode(), imports.lower())
            compile_test("client_loader.cpp", exe="loader.exe")
            compile_test("client_provider.cpp")
            # Only copy private adapters. Their public dependencies must
            # resolve from the extracted SDK, never a second source-tree copy.
            for header in ("client_presentation.h", "client_site.h", "yrpp_a_choices.h", "yrpp_b2_followup.h",
                           "service_lookup.h", "extension_host.h", "yrpp_a_guard.h",
                           "yrpp_override_gate.h", "yrpp_world_override_access.h", "yrpp_unit_override_access.h",
                           "yrpp_b2_build.h", "yrpp_b2_gate.h", "yrpp_b2_map.h", "rules_session.h"):
                shutil.copyfile(sdk.EXT / header, root / header)
            shutil.copyfile(tests / "overrides.cpp", root / "overrides.cpp")
            compile_test("overrides.cpp", "/I" + str(sdk.EXT.parent.parent), exe="overrides.exe")
            # Compile just the guarded decision blocks against the stand-alone
            # fixture. Pin both boundaries so drift cannot silently drop a call.
            def fragment(name, source, scope, begin, end):
                text = (sdk.ROOT / source).read_text("utf-8-sig")
                self.assertEqual(text.count(scope), 1, scope)
                start = text.index(begin, text.index(scope))
                stop = text.index(end, start)
                (root / name).write_text(text[start:stop], encoding="utf8")
            fragment("fire_query.inc", "modern/game/extensions/yrpp_b_native.cpp",
                     "int FireOwner(", "int FireOwner(", "bool SkipBurstCharge(")
            fragment("fire_commit.inc", "src/techno.cpp", "if (anim) GameExtensions::Battle::BindInvoker(*anim,this);",
                     "if (anim) GameExtensions::Battle::BindInvoker", "if (anim && count && unsigned(which)")
            fragment("intel_commit.inc", "src/building.cpp", "void BuildingClass::DrawInfoTipAndSpiedSelection(",
                     "if (!IsSelected || !House || !Class)", "wchar_t text[128]")
            fragment("walk_commit.inc", "src/walk.cpp", "WalkLocomotionClass::Process(void)",
                     "if (GameExtensions::Battle::Enabled(YR_B_WAKE)", "#endif")
            shutil.copyfile(tests / "presentation_paths.inc", root / "presentation_paths.inc")
            compile_test("presentation.cpp", exe="presentation.exe")
            # Exercise the same private validators and roster predicate as
            # the client, separately from the SDK-only provider.
            compile_test("client_check.cpp", "client_provider.obj", "/I" + str(sdk.EXT), exe="client.exe")
            compile_test("compatibility.cpp", "/I" + str(sdk.EXT.parent), exe="compat.exe")

    def check_event_guide(self, root):
        guide = (root / "YRPP-X64-EVENTS.md").read_text("utf8")
        self.assertIn("YRPP-X64-EVENTS.md", (root / "README.md").read_text("utf8"))
        api = (root / "sdk/yrpp_b_api.h").read_text("utf8")
        local = (sdk.EXT / "yrpp_b.cpp").read_text("utf-8-sig").split("constexpr bool Local(")[1].split("}")[0]
        sections = re.split(r"^## (YR_B_\w+) · (本地|同步) · ([A-Z0-9 ]+)\n", guide, flags=re.M)
        self.assertEqual(len(sections), 1 + 4 * 17)
        self.assertIn("共 17 个事件、40 个相关编号", guide)
        badge_ids = {"M006", "F104", "X114"}
        identifiers, events = set(), set()
        kinds = {
            "EXPIRY_FX": "0..5", "DEATH_ART": "1..5", "MUZZLE": "0..3", "DELIVERY": "1..2 10..19",
            "SPECIAL_RULE": "1..7 21", "ROTATION": "1..3 10..15 17..24", "AIR_DRAW": "1..7",
            "DISTANCE": "1..3", "MOUNT_DRAW": "1..3 10 12..16", "ATTACHED_ART": "1..2",
            "AREA_POINT": "1..4", "PRE_FIRE": "1..12", "ART_LOCAL": "1..7", "POD_RULE": "1..11",
            "SMUDGE_STAMP": "7", "DEPLOY_ART": "1..2",
        }

        def expand(tokens):
            for token in tokens:
                bounds = token.split("..")
                yield from range(int(bounds[0]), int(bounds[-1]) + 1)

        for i in range(1, len(sections), 4):
            stage, scope, ids, body = sections[i:i + 4]
            self.assertNotIn(stage, events)
            events.add(stage)
            identifiers.update(ids.split())
            self.assertRegex(api, rf"\b{stage}\b")
            self.assertEqual(scope == "本地", bool(re.search(rf"\b{stage}\b", local)), stage)
            rows = re.findall(r"^\| (\d+(?:\.\.\d+)?) \|", body, re.M)
            if stage == "YR_B_BADGE":
                # kind is the byte length of a versioned input, not an operation number.
                self.assertEqual(scope, "本地")
                self.assertEqual(set(ids.split()), badge_ids)
                self.assertEqual(rows, [])
                self.assertIn("`kind` 为 `YR_BBadgeInputV1` 的字节数", body)
                for field in ("occupied", "view_flags", "display_kind", "YR_B_BADGE_VIEW_FILTERED",
                              "YR_B_BADGE_MASKED", "YR_B_BADGE_USE_PIPS", "YR_B_BADGE_HIDE"):
                    self.assertIn(field, api)
                    self.assertIn(field, body)
                continue
            self.assertEqual(list(expand(rows)), list(expand(kinds[stage[5:]].split())), stage)
        self.assertEqual(events - {"YR_B_BADGE"}, {"YR_B_" + name for name in kinds})
        original = set(("D251 F004 F015 F027 F029 F047 F093 F094 F100 F101 F109 F110 F116 F118 F124 F153 F159 F165 "
                        "N027 N056 N092 N099 N100 N118 N130 N131 N140 N169 N173 N174 N175 N181 N184 X005 X016 X125 X140").split())
        self.assertEqual(len(original), 37)
        self.assertEqual(identifiers, original | badge_ids)
        self.assertEqual(len(identifiers), 40)

    def setUp(self):
        self.row = dict(id="sample", version=1, role="宿主发布", tables=["Core", "Extra"])
        self.core = SimpleNamespace(name="Core", scope=sdk.api_index.ABI, kind="结构",
                                    path="sample.h", signature="uint32_t struct_size, semantics")
        self.extra = SimpleNamespace(name="Extra", scope=sdk.api_index.ABI, kind="结构",
                                     path="sample.h", signature="Core base")
        self.slot = SimpleNamespace(name="Extra.read", kind="表成员", services=["sample"])

    def render(self):
        return sdk.schema([self.core, self.extra, self.slot], {"sample": self.row})

    def test_sync_preflight_idempotence_and_local_adapters(self):
        with TemporaryDirectory() as root:
            first, second = Path(root) / "A", Path(root) / "B"
            first.mkdir()
            second.mkdir()
            local = second / "yrpp_sdk.hpp"
            local.write_text("local modification", encoding="utf8")
            incoming = {"yrpp_sdk.hpp": "new", "yrpp_a_api.h": "public"}
            with self.assertRaisesRegex(ValueError, "preserve divergent"):
                sdk.sync(incoming, [first, second])
            self.assertFalse((first / "yrpp_a_api.h").exists())
            self.assertEqual(local.read_text(), "local modification")
            sdk.sync(incoming, [first])
            sdk.sync(incoming, [first])
            self.assertEqual(sdk.check(incoming, first), [])

    def test_known_sdk_overwrite_requires_same_filename_and_exact_contents(self):
        legacy = "old header\n"
        digest = sdk.hashlib.sha256(legacy.encode()).hexdigest()
        incoming = {"one.h": "current\n", "two.h": "other\n"}
        with TemporaryDirectory() as root, patch.dict(sdk.KIT_HISTORY, {"one.h": [digest]}):
            first, second = Path(root) / "A", Path(root) / "B"
            first.mkdir()
            second.mkdir()
            original = b"\xef\xbb\xbfold header\r\n"
            (first / "one.h").write_bytes(original)
            (second / "two.h").write_text(legacy, encoding="utf8")
            with self.assertRaisesRegex(ValueError, "preserve divergent local file: two.h"):
                sdk.sync(incoming, [first, second])
            self.assertEqual((first / "one.h").read_bytes(), original)
            self.assertFalse((first / "two.h").exists())
            self.assertFalse((second / "one.h").exists())
            self.assertEqual((second / "two.h").read_text("utf8"), legacy)
            sdk.sync(incoming, [first])
            self.assertEqual(sdk.check(incoming, first), [])
            changed = legacy + "// local edit\n"
            (first / "one.h").write_text(changed, encoding="utf8")
            with self.assertRaisesRegex(ValueError, "preserve divergent local file: one.h"):
                sdk.sync(incoming, [first])
            self.assertEqual((first / "one.h").read_text("utf8"), changed)

    def test_inherited_size_and_semantics(self):
        files, lines = self.render()
        self.assertEqual(files, {"sample.h"})
        self.assertIn('YRPP_TABLE(Extra, "sample", Host, Core, true, true)', lines)
        self.assertIn("YRPP_MEMBER(Extra, read)", lines)

    def test_reference_uses_kit_paths(self):
        self.row.update(topic="示例")
        self.core.path = "private/tree/sample.h"
        text = sdk.reference([self.core, self.extra, self.slot], {"sample": self.row})
        self.assertIn("(sdk/sample.h)", text)
        self.assertIn("`read`", text)
        self.assertNotIn("private/tree", text)

    def test_compact_semantics(self):
        self.core.signature = "uint32_t struct_size,semantics"
        self.assertIn('YRPP_TABLE(Core, "sample", Host, Core, true, true)', self.render()[1])

    def test_portable_boundary(self):
        for text in (' # include "../private.h"', '#include <game/internal.h>', 'class HouseClass;'):
            with self.subTest(text=text), self.assertRaisesRegex(ValueError, "dependency"):
                sdk.archive(None, {"public.h": text}, "")
        self.assertIn("typedef struct PhobosAirportExitV1 PhobosAirportExitV1;",
                      sdk.public_header("airport_exit.h"))

    def test_unknown_schema(self):
        for change in (dict(version=2), dict(role=""), dict(tables=[]), dict(tables=["Core", "Core"])):
            with self.subTest(change=change), patch.dict(self.row, change), self.assertRaises(ValueError):
                self.render()

    def test_missing_or_circular_base(self):
        for name in ("Extra", "Other"):
            self.core.signature = name + " base"
            with self.assertRaisesRegex(ValueError, "invalid prefix"):
                self.render()

    def test_size_and_semantics_drift(self):
        for signature in ("uint32_t struct_size2", "int flags", "uint32_t struct_size; int f; uint32_t semantics"):
            self.core.signature = signature
            with self.assertRaisesRegex(ValueError, "prefix"):
                self.render()

    def test_unmapped_callback(self):
        self.slot.name = "Other.func"
        with self.assertRaisesRegex(ValueError, "unmapped"):
            self.render()

    def test_legacy_unsized_root(self):
        self.row.update(tables=["PhobosSWBarV1", "Extra"], role="宿主查询")
        self.core.name = self.core.signature = "PhobosSWBarV1"
        self.extra.signature = self.core.name + " base"
        self.assertIn('YRPP_TABLE(Extra, "sample", Extension, PhobosSWBarV1, false, false)', self.render()[1])

    def test_private_includes_cannot_escape(self):
        with self.assertRaisesRegex(ValueError, "missing dependency"):
            sdk.archive(None, {"public.h": '#include "../internal.h"\n'}, "")

    def test_check_accepts_exact_portable_rendering_only(self):
        with TemporaryDirectory() as root:
            target = Path(root) / "cinema.h"
            full = "public\n#ifdef __cplusplus\n#if defined(YR_MODERN_BUILD)\nvoid host();\n#endif\n#endif\n"
            public = sdk.portable(target.name, full)
            target.write_text(public, encoding="utf8")
            self.assertTrue(sdk.matches(target, full))
            target.write_text(public.replace("public", "edited"), encoding="utf8")
            self.assertFalse(sdk.matches(target, full))
            with self.assertRaisesRegex(ValueError, "preserve divergent"):
                sdk.sync({target.name: full}, [target.parent])

    def test_native_adapter_is_stripped_exactly_once(self):
        text = "#ifdef __cplusplus\n#if defined(YR_MODERN_BUILD)\nvoid private_fn();\n#endif\n#endif\n"
        self.assertEqual(sdk.portable("cinema.h", text), "#ifdef __cplusplus\n#endif\n")
        with self.assertRaisesRegex(ValueError, "review host"):
            sdk.portable("cinema.h", "unexpected header")


if __name__ == "__main__":
    unittest.main()
