"""Cross-check DLL migration inputs against the actual SDK and local sources."""
from __future__ import annotations

import argparse
import csv
import io
import json
import re
import sqlite3
from collections import Counter, defaultdict
from contextlib import closing
from pathlib import Path

import api_index
import port_api_plan
import port_batch
import port_index

ROOT = port_index.ROOT
EXT = ROOT / api_index.EXT
COMMON = ("extension.h", "techno_ref_api.h", "ini_keys.h", "simulation_api.h",
          "scenario_commands_api.h", "team_load_api.h", "controls_api.h", "yrpp_services.hpp",
          "local_events_api.h", "yrpp_bind.hpp", "yrpp_catalog.hpp",
          "yrpp_sdk.hpp", "yrpp_read.hpp", "yrpp_target.hpp", "yrpp_coord.hpp",
          "yrpp_state.hpp", "yrpp_space.hpp", "yrpp_cell.hpp", "yrpp_events.hpp",
          "yrpp_timer.hpp", "yrpp_ini.hpp", "yrpp_simulation.hpp")
PLAN = Path(__file__).with_name("port_api_plan.tsv")
# Some standalone headers have shorter names and omit host-only adapters.
LOCAL = {"sw_sidebar_api.h": "sw_sidebar.h", "selected_display_api.h": "selected_display.h",
         "cameo_order_api.h": "cameo_order.h"}
SYMBOLS = ("GetTechnoType", "GetCoords", "GetHealthPercentage", "GetHeight",
           "IsInAir", "IsMindControlled", "GetCell", "TryGetCellAt",
           "IsControlledByHuman", "IsAlliedWith", "GetOwningHouse", "WhatAmI")


# Entry points for human review, not acceptance checks. In particular an
# existing loading path does not imply that atomic seat exchange is supported.
NATIVE = {
    "K13": ("observer_sidebar.inc", "int Shade("),
    "K14": ("placing.cpp", "bool Preview("),
    "K15": ("team_load.cpp", "void __cdecl Enter(void* context)\n{"),
    "K16": ("src/cell.cpp", "void CellClass::Recalc_Passability("),
    "K17": ("deployment_selection.h", "bool UpgradeDeployMove("),
    "K25": ("effect_commands.inc", "int CommandTransfer("),
    "P02": ("shields.inc", "bool Receive("),
    "A04": ("team_orders.cpp", "void __cdecl Issue("),
    "A09": ("rules_session.cpp", "bool SameRecruit("),
    "A10": ("simulation_bridge.cpp", "int32_t __cdecl ReadVariable("),
    "A11": ("mission_actions.cpp", "bool MaySave("),
    "V13": ("selected_display.cpp", "void Text("),
    "V14": ("src/display.cpp", "bool DisplayClass::RevealFogShroud("),
}


def native_anchor(code):
    name, decl = NATIVE[code]
    path = (ROOT if "/" in name else EXT) / name
    text = api_index.uncomment(path.read_text("utf-8-sig"))
    if text.count(decl) != 1:
        raise ValueError(f"review native entry point {code} {name}")
    line = text.count("\n", 0, text.index(decl)) + 1
    return f"H/{path.relative_to(ROOT).as_posix()}:{line} {decl.split('(')[0].split()[-1]}"


def tables(text):
    """Ordered field declarations, not just member names or header filenames."""
    text = api_index.uncomment(text)
    matches = re.findall(r"\bstruct\s+(\w+)\s*\{([^{}]*)\}", text, re.S)
    return {name: re.findall(r"\w+|[^\s\w]", body) for name, body in matches}


def sdk_copies(roots):
    result = {}
    for side, folder in (("K", roots["K"] / "Telescope-x64/sdk"), ("P", roots["P"] / "sdk")):
        copies = {f.name: f.read_text("utf-8-sig") for f in folder.glob("*.h*") if f.is_file()}
        dedicated = "yrpp_counter.hpp" if side == "K" else "yrpp_building.h"
        for name in (*COMMON, dedicated):
            if copies.get(name) != (EXT / name).read_text("utf-8-sig"):
                raise ValueError(f"{side} missing or divergent shared header {name}")
        result[side] = {name: tables(text) for name, text in copies.items()}
    return result


def operations(db, copies):
    # A definition, a compatible distributed table and code mentioning a
    # service are separate levels of evidence. None proves gameplay coverage.
    refs = defaultdict(dict)
    for name, side, path, line in db.execute(
            "select service,repo,path,line from usage order by service,repo,path,line"):
        refs[name].setdefault(side, f"{side}/{path}:{line}")
    services = {}
    for name, v, role, sites in db.execute("select id,version,role,sites_json from service"):
        services[name, v] = role
        if role == "宿主发布":
            refs[name]["H"] = " ".join("H/" + site.replace("#L", ":") for site in json.loads(sites))
    members = defaultdict(list)
    for name, path, labels in db.execute("select name,path,services_json from api where kind='表成员'"):
        for label in json.loads(labels):
            table, op = name.rsplit(".", 1)
            members[label, op].append((path, table))
    canonical = {}
    result = {}
    for code, kind, side, service, operation, description, ids, _, approved in port_batch.read_table(PLAN, 9):
        if code in result:
            raise ValueError(f"duplicate {code}")
        paths = set()
        site = refs[service].get(side, "")
        if kind == "H":
            state = "宿主原生操作"
            site = native_anchor(code)
        elif (service, 1) not in services:
            state = "未发现服务"
        else:
            if (services[service, 1] == "宿主发布") != (side == "H"):
                raise ValueError(f"service direction mismatch {code}")
            missing = []
            for op in operation.split("/"):
                candidates = members[service + " ABI 1", op]
                if approved != "-":
                    candidates = [(f, t) for f, t in candidates if t == approved]
                if not candidates:
                    missing.append(op)
                for path, table in candidates:
                    if path not in canonical:
                        canonical[path] = tables((ROOT / path).read_text("utf-8-sig"))
                    header = Path(path).name
                    local = LOCAL.get(header, header)
                    for target in ("K", "P") if side == "H" else (side,):
                        if table not in canonical[path] or copies[target].get(local, {}).get(table) != canonical[path][table]:
                            raise ValueError(f"{code} incompatible {target}/sdk/{local} {table}")
                    paths.add(f"{header}#{table}")
            if missing:
                state = "未定位成员 " + " ".join(missing)
            elif side != "H" and side not in refs[service]:
                state = "有声明，未见发布方引用"
            else:
                state = "已核对表声明"
        result[code] = (side, description, service, operation, state, " ".join(sorted(paths)), site, ids)
    return result


def first(item, layer, *fields):
    values = {value for row in item["trace"] for field in fields for value in row[field]}
    values.update(item["refs"].get(layer, []))
    return min(values, default="")


def rows(items, ops):
    # Keep every original ID, including the 129 reviews, completed work
    # and paused items. Never infer acceptance from a keyword match.
    seen = set()
    for item in items:
        code = item["id"]
        if code in seen:
            raise ValueError(f"repeated checklist ID {code}")
        seen.add(code)
        actions = item["actions"]
        gaps = [label for key, label in (("old", "旧源码"), ("native", "DLL"), ("test", "测试"))
                if not item["check"][key]]
        if item["scope"] == "待补" and not actions:
            raise ValueError(f"unmapped active item {code}")
        states = sorted({ops[action][4] for action in actions})
        yield (code, item["title"], item["status"], " ".join(item["modules"]),
               " ".join(actions), " / ".join(states) or "无历史方案号",
               first(item, "legacy", "old", "uses"), first(item, "native", "native"),
               first(item, "host", "host", "direct"), first(item, "test", "test"),
               " ".join(sorted(item["check"]["gaps"])), " ".join(gaps), item["source"])


def tsv(headings, records):
    out = io.StringIO()
    writer = csv.writer(out, delimiter="\t", lineterminator="\n")
    writer.writerow(headings.split())
    for record in records:
        writer.writerow([port_batch.safe_text(value) for value in record])
    return out.getvalue()


def verify_widgets(ops, mix):
    expected = {code for code, row in ops.items() if "X143" in row[-1].split()}
    widgets = {}
    for code, names, _ in port_batch.read_table(PLAN.with_name("port_api_links.tsv"), 3):
        if code.startswith("W"):
            if code in widgets:
                raise ValueError(f"duplicate widget {code}")
            widgets[code] = names.split()
    if set(widgets) != expected:
        raise ValueError("X143 widget operations changed")
    # Reuse the 51-name check without changing the historical phase-two snapshot.
    port_api_plan.verify_widgets(widgets, mix)


def audit(db, roots):
    items, modules, _ = port_batch.analyze(db, roots)
    ops = operations(db, sdk_copies(roots))
    verify_widgets(ops, roots["Mix"])
    records = list(rows(items, ops))
    features = {row[0] for row in records}
    unknown = {feature for row in ops.values() for feature in row[-1].split()} - features
    if unknown:
        raise ValueError(f"unrecognized IDs {sorted(unknown)}")
    active = [i for i in items if i["scope"] == "待补"]
    print("清单", len(items), Counter((i["repo"], i["status"]) for i in items))
    print("操作", len(ops), Counter(row[4] for row in ops.values()))
    areas = [{m for i in active if i["repo"] == side for m in i["modules"]} for side in ("K", "P")]
    print("待补", len(active), "模块", len(modules), "两边都有待补", len(areas[0] & areas[1]), "未命中旧线索",
          sum(not i["check"]["old"] for i in active), "未命中测试",
          sum(not i["check"]["test"] for i in active), "未见字段直读",
          sum(bool(i["check"]["gaps"]) for i in active))
    print("文件", list(db.execute("select repo,layer,count(*),sum(parse_errors) from file group by 1,2 order by 1,2")))
    print("服务", list(db.execute("select role,count(*) from service group by role")))
    calls = {(name, side): n for name, side, n in db.execute(
        "select name,repo,count(*) from evidence where layer='legacy' and kind='call' group by name,repo")}
    print("旧版同名调用", [(s, calls.get((s, "K"), 0), calls.get((s, "Mix"), 0)) for s in SYMBOLS])
    return {
        "YRPP-X64-FEATURES.tsv": tsv("编号 标题 清单状态 候选模块 方案号 操作分类 旧源码线索 DLL线索 宿主线索 测试线索 未见直读的标签 未命中线索 清单位置", records),
        "YRPP-X64-OPERATIONS.tsv": tsv("方案号 责任方 能力 服务 成员 声明核对 公开表 原生入口或责任方引用 历史关联编号",
                                      ((code, *row) for code, row in ops.items())),
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true", help="compare reports without rewriting them")
    parser.add_argument("--store", type=Path, default=port_index.STORE)
    parser.add_argument("--out", type=Path, default=ROOT / "modern")
    roots = {"H": ROOT}
    for side, folder in (("K","Kaleidoscope"), ("P","Phobos-x64"), ("Mix","Phobos-Mix")):
        parser.add_argument("--" + side.lower(), type=Path, default=ROOT.parent / folder)
    args = parser.parse_args()
    roots.update({side: getattr(args, side.lower()).resolve() for side in ("K","P","Mix")})
    args.store.mkdir(parents=True, exist_ok=True)
    with closing(sqlite3.connect(args.store / "ports.sqlite", timeout=30)) as db:
        port_index.refresh(db, roots, False)
        output = audit(db, roots)
    for filename, value in output.items():
        path = args.out / filename
        if args.check:
            if not path.exists() or path.read_text("utf-8-sig") != value:
                parser.error(f"stale {filename}")
        else:
            args.out.mkdir(parents=True, exist_ok=True)
            path.write_text(value, encoding="utf-8-sig", newline="")


if __name__ == "__main__":
    main()
