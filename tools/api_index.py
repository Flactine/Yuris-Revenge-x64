# SPDX-License-Identifier: GPL-3.0-or-later
"""Build the native x64 API catalogue without loading binaries or peer worktrees."""
import argparse
from collections import Counter, defaultdict
from dataclasses import dataclass, field, asdict
import json
from pathlib import Path
import posixpath
import re
import subprocess
from urllib.parse import quote

from tree_sitter import Language, Parser
import tree_sitter_cpp

ROOT = Path(__file__).resolve().parents[1]
GAME = "modern/game/"
EXT = GAME + "extensions/"
INDEX = "modern/API-INDEX.md"
CPP = "引擎内部"
ABI = "扩展 ABI"
TOPICS = {
    "combat": "生命、伤害与失能", "config": "INI 配置与难度列表",
    "contract": "捕获、延后执行与计时", "conversion": "对象转型",
    "counts": "阵营拥有、在场与交付计数", "coverage": "地格覆盖与进出",
    "draw": "投影与本地绘制", "economy": "经济与资金",
    "house": "阵营关系与电力", "house_sync": "阵营同步校验",
    "input": "本地输入", "lifetime": "对象生命周期与事件",
    "object": "对象引用与解析", "orders": "目标与命令",
    "presentation": "本地显示与选中对象", "production": "生产、前置与工厂",
    "relations": "乘员与对象关系", "rule_config": "规则读取与覆盖",
    "scenario": "对局阶段与订阅", "space": "地形、通行与着陆",
    "super": "超级武器", "sync": "同步命令", "access": "运行阶段、代次与通知",
}

# Human search terms only. IDs, versions, types and signatures come from source.
TERMS = {
    "adjacency_api": "建筑邻接", "ai_conditions_api": "AI 触发条件",
    "airport_exit": "机场出厂", "banner_api": "地图横幅", "brief": "任务简报",
    "bootstrap": "启动时的窗口标题、资源后缀和文件名",
    "build_limits_api": "建造限制", "build_speed": "建造速度", "cameo_order_api": "图标排序",
    "cinema": "过场与字幕", "companion_ui": "HUD 联动",
    "core_policy": "建筑核心交付", "country_crew": "国家乘员",
    "cursor_art": "光标素材", "drop_crate_api": "掉落箱子", "engineer_rules": "工程师规则",
    "extension": "扩展加载、侧栏与注册表", "factory_bars": "工厂进度与样式",
    "health_bar": "血条", "house_actions_api": "所属方动作", "ime_follow": "输入法跟随",
    "loadscreen": "载入画面", "map_actions_api": "地图动作", "map_events_api": "地图事件",
    "map_variables": "地图变量", "mission_api": "任务与计时器", "mouse_control": "鼠标控制",
    "placing_api": "放置、让路与部署", "production_cash": "生产资金",
    "placing_candidates": "建筑让路候选批次",
    "production_dispatch": "多生产线、等待队列与分派", "production_gate": "生产资格",
    "queue_policy": "建筑排队", "range_extras": "额外建造范围来源",
    "range_policy": "建造范围与来源资格", "reactor_power": "反应堆电力",
    "recruit_identity": "招募身份", "refund": "退款与回收",
    "scenario_display": "对局显示、资金文本与选择", "selected_display_api": "选中栏",
    "ini_keys": "按来源读取 INI 节内键名",
    "cargo_display": "原生货舱格子显示",
    "experience_growth": "经验换算与晋升",
    "upgrade_policy": "建筑插件独立订单",
    "environment_policy": "场景地形与光照", "power_enhancer": "电厂增幅",
    "counter_slots": "乘员和心控槽位", "shield_policy": "护盾与伤害吸收",
    "mission_display": "任务显示", "interceptor_policy": "抛射体拦截",
    "counter_policy": "通用计数器", "counter_replay": "通用计数器单机回放",
    "synced_rules": "联机和录像共享规则",
    "choice_route": "协议选择路由", "observation_policy": "附加效果与命中",
    "achievement": "成就记录", "control_policy": "离线操作控制",
    "attach_effect": "附加效果及其来源", "directional_armor": "方向装甲与来袭角度",
    "directional": "航空队航向", "loose_assets": "资源搜索路径",
    "unit_policy": "建筑处置与电力", "weapon_policy": "武器选择与发射", "super_action": "超武操作分类",
    "settlement_api": "载员逃生与击杀经验", "simulation_api": "模拟随机数与延后捕获", "site_policy": "工地、AI 与效果",
    "strike_api": "地图发射超武", "sw_sidebar_api": "超武侧栏", "tactical_zoom": "视角与缩放",
    "team_chrono_api": "超时空小队", "team_combat_api": "小队战斗", "team_flow_api": "脚本流程",
    "team_load_api": "小队装载与运输机登机", "team_orders_api": "小队命令",
    "team_raid_api": "工程师突袭", "team_repair_api": "小队维修",
    "controls_api": "本地控件、布局、分页与输入",
    "render_api": "本地 DX11 设备代次、可见战场合成与逐帧参数",
    "local_events_api": "离线只读场景、对象与地图通知",
    "scenario_commands_api": "受控效果操作与场景变量",
    "phase3_rules_api": "弹体、超武、世界、美术与 AI 规则",
    "techno_policy_api": "单位规则、战斗与箱子", "techno_ref_api": "对象、类型、效果摘要、所属方关系与分层地格",
    "tooltip_api": "提示文字", "yard_skin": "建造场皮肤",
}

@dataclass
class Entry:
    scope: str
    kind: str
    name: str
    signature: str
    path: str
    line: int
    topic: str
    note: str = ""
    optional: bool = False
    services: list = field(default_factory=list)
    refs: list = field(default_factory=list)
    header_refs: list = field(default_factory=list)


def clean(s):
    return " ".join(re.sub(r"//[^\n]*|/\*.*?\*/", " ", s, flags=re.S).split()).rstrip(";")


def value(node):
    return node.text.decode() if node else ""


def identifier(decl):
    """Follow the declared name, never a function-pointer parameter's name."""
    while decl:
        if decl.type in ("identifier", "type_identifier", "field_identifier", "operator_name"):
            return value(decl)
        if decl.type == "parenthesized_declarator":
            decl = decl.named_children[-1]
        else:
            decl = decl.child_by_field_name("declarator")
    return ""


def pointer_aliases(source):
    return {m[1]: m[0] for m in re.finditer(
        r"typedef\s+[^;{}]*?\(\s*__cdecl\s*\*\s*(\w+)\s*\)\s*\([^;{}]*?\);", clean(source))}


def header_entries(path, source, parser, aliases=None):
    external = path.startswith(EXT)
    scope = ABI if external else CPP
    stem = Path(path).stem.removeprefix("common_")
    topic = (TERMS if external else TOPICS).get(stem, stem)
    if external:
        # C++ linkage guards in C-compatible headers span separate #if blocks.
        # Preserve line numbers. Host-side namespace helpers are not public ABI.
        source = re.sub(r'(?m)^#ifdef __cplusplus[ \t]*\n(?:extern "C" *\{|})[ \t]*$',
                        "\n", source)
        source = re.sub(r'(?m)^[ \t]*#(?:if|else|elif|endif)\w*\b.*$', "", source)
    if aliases is None:
        aliases = pointer_aliases(source)
    lines = source.splitlines()
    tree = parser.parse(source.encode())
    entries = []

    def emit(n, kind, name, sig, note=""):
        line = n.start_point.row
        if not name or not sig:
            raise ValueError(f"{path}:{line+1}: incomplete {kind}: {value(n)[:100]}")
        if not note:
            start = line
            while start and lines[start-1].strip().startswith("//"):
                start -= 1
            note = " ".join(t.strip()[2:].strip() for t in lines[start:line])
        entries.append(Entry(scope, kind, name, clean(sig), path, line+1, topic, note))

    def visit(block, prefix="", record=False, public=True, template=""):
        for n in block.named_children:
            t = n.type
            if t == "access_specifier":
                public = value(n) == "public"
                continue
            if not public or t in ("comment", "preproc_include", "preproc_call"):
                continue
            if t == "namespace_definition":
                name = value(n.child_by_field_name("name"))
                full = prefix + name + "::"
                if not external and not {"Detail", "Engine"}.intersection(full.split("::")):
                    visit(n.child_by_field_name("body"), full)
                continue
            if t in ("preproc_if", "preproc_ifdef", "preproc_else", "preproc_elif", "linkage_specification"):
                visit(n, prefix, record, public)
                continue
            if not external and not prefix.startswith("YR::Common::"):
                continue
            if t == "template_declaration":
                visit(n, prefix, record, public, "template" + value(n.child_by_field_name("parameters")) + " ")
                continue
            if t == "type_definition" and n.child_by_field_name("type").type in (
                    "struct_specifier", "class_specifier", "enum_specifier"):
                n = n.child_by_field_name("type")
                t = n.type
            if t in ("struct_specifier", "class_specifier", "enum_specifier"):
                name = prefix + value(n.child_by_field_name("name"))
                body = n.child_by_field_name("body")
                if not body:
                    continue
                if t == "enum_specifier":
                    if name == prefix:
                        name = value(body.named_children[0].child_by_field_name("name"))
                    emit(n, "枚举", name, value(n))
                else:
                    fields = []
                    visible = t == "struct_specifier"
                    for item in body.named_children:
                        if item.type == "access_specifier":
                            visible = value(item) == "public"
                        if visible and item.type == "field_declaration" and not (
                                value(item.child_by_field_name("type")) in aliases or
                                re.search(r"\(\s*__cdecl\s*\*", value(item))):
                            fields.append(clean(value(item)))
                    emit(n, "结构", name, "; ".join(fields) or name)
                    visit(body, name + ("." if external else "::"), True, t == "struct_specifier")
            elif t == "preproc_def" and external:
                name = value(n.child_by_field_name("name"))
                arg = value(n.child_by_field_name("value")).strip()
                if name.endswith("_EXPORT"):
                    emit(n, "导出", arg.strip('"'), name + " " + arg)
                elif not name.endswith("_SERVICE") and arg:
                    emit(n, "常量", name, name + " " + arg)
            elif t == "alias_declaration":
                emit(n, "别名", prefix + value(n.child_by_field_name("name")), template + value(n))
            elif t in ("field_declaration", "function_definition", "declaration", "type_definition"):
                d = n.child_by_field_name("declarator")
                # Inline union/struct payloads can contain callbacks. Follow
                # the field path without descending into parameter types.
                if external and t == "field_declaration":
                    nested = n.child_by_field_name("type")
                    if nested and nested.type in ("struct_specifier", "union_specifier"):
                        body = nested.child_by_field_name("body")
                        if body:
                            member = identifier(d)
                            visit(body, prefix + (member + "." if member else ""), True)
                            continue
                if not d:
                    continue
                if "delete_method_clause" in [c.type for c in n.named_children]:
                    continue
                body = n.child_by_field_name("body")
                end = next((k.start_byte for k in n.named_children if k.type == "field_initializer_list"),
                           body.start_byte if body else n.end_byte)
                sig = template + n.text[:end-n.start_byte].decode()
                if re.search(r"=\s*delete\s*;", sig):
                    continue
                inner = d
                while inner and inner.type != "function_declarator":
                    inner = inner.child_by_field_name("declarator")
                if inner:
                    if inner.has_error:
                        raise ValueError(f"unparsed signature {path}:{n.start_point.row+1}")
                    kind = ("回调类型" if t == "type_definition" else ("表成员" if record else "C 声明")) if external else (
                        "方法" if record else "函数")
                    emit(n, kind, prefix + identifier(d), sig)
                elif record and value(n.child_by_field_name("type")) in aliases:
                    alias = value(n.child_by_field_name("type"))
                    for member in n.children_by_field_name("declarator"):
                        emit(n, "表成员", prefix + identifier(member), sig, aliases[alias])
                elif t == "type_definition":
                    emit(n, "别名", prefix + identifier(d), sig)
                elif t == "declaration" and not record:
                    emit(n, "常量" if "const" in sig else "变量", prefix + identifier(d), sig)
            elif t == "ERROR":
                raise ValueError(f"unparsed public declaration {path}:{n.start_point.row+1}")
    visit(tree.root_node)
    if external:
        # A callback may itself accept function pointers. They belong to its
        # signature, not to additional fields in the service table.
        pointer = re.compile(r"\(\s*__cdecl\s*\*\s*(\w+)\s*\)")
        expected = Counter(pointer.findall(clean(source)))
        found = Counter()
        for entry in entries:
            if entry.kind in ("表成员", "回调类型", "C 声明"):
                found.update(pointer.findall(entry.signature))
        if expected != found:
            raise ValueError(f"{path}: missing callbacks {expected-found}, unexpected {found-expected}")
    optional_tail = set()
    for e in entries:
        if e.kind not in ("结构", "表成员"):
            continue
        table = e.name.split(".")[0]
        if re.search(r"optional (?:V\d+ )?tail", e.note, re.I) or table in ("YR_DisplayExtrasV2", "PhobosPlacingAutoV1"):
            optional_tail.add(table)
        if e.kind == "表成员":
            e.optional = table in optional_tail or bool(re.search(
                r"\boptional\b", e.note + " " + lines[e.line-1].partition("//")[2], re.I))
            if e.name == "YR_ServiceHooksV1.connect":
                e.optional = True
    return entries


# Raw Service()/FindService() use erased pointers; verify these bindings against
# the headers as well. Typed Lookup<T>() and publish(...,sizeof(T)) are discovered.
ERASED = {
    "yr.simulation.actions": "YR_ActionsV1",  # Actions()->struct_size publishes the negotiated suffix
    "yr.b.operations": "YR_BOperationsV1",  # Operations()->struct_size can publish a suffix
    "Phobos.ExtendedBuildingPlacing": "PhobosPlacingV1",  # placing.cpp rechecks registered tail size
    "yr.client.presentation": "YR_ClientPresentationV1",  # PresentationTail<T> checks the same base
    "Phobos.Mission": "PhobosMissionV1",  # optional presence check beside the typed lookup
    "yr.unit.policy": "YR_UnitPolicyV1",
    "yr.construction.core": "YR_CorePolicyV1",
    "yr.counter.policy": "YR_CounterPolicyV1",
    "yr.counter.queue": "YR_CounterQueueV1",  # QueueBindings queries only the prefix before meter_id
    "yr.observation.policy": "YR_ObservationPolicyV1",
    "Phobos.Tooltips": "PhobosTooltipV1",
    "Phobos.SWSidebar": "PhobosSWBarV1",
    "Phobos.SelectedDisplay": "PhobosSelectedV1",
    "Phobos.TechnoPolicy": "PhobosTechnoPolicyV1",
}
CALL = re.compile(
    r'\b(?:(?:(?:Lookup|RuleTail)\s*<\s*(?P<table>\w+)\s*>|(?:Find)?Service)\s*\(\s*'
    r'|(?P<publish>publish)\s*\(\s*[^,()]+,\s*)'
    r'(?P<key>"[^"\n]+"|\w+_SERVICE)\s*,\s*(?P<version>\d+)\b')
MACRO = re.compile(r'(?m)^\s*#define\s+(\w+_SERVICE)\s+"([^"]+)"')
# Keep string literals, but don't count commented calls as evidence.
COMMENTS = re.compile(r'"(?:\\.|[^"\\])*"|//[^\n]*|/\*.*?\*/', re.S)


def uncomment(s):
    return COMMENTS.sub(lambda m: m[0] if m[0][0] == '"' else "\n" * m[0].count("\n"), s)


def call_tail(text, start):
    """Limit sizeof inference to this call, even in a chain of registrations."""
    # The indexer visits only the argument tokens of each untyped call.
    depth = 1
    for token in re.compile(r'"(?:\\.|[^"\\])*"|[();]').finditer(text, start):
        if token[0] == '(':
            depth += 1
        elif token[0] == ')':
            depth -= 1
            if not depth:
                return text[start:token.start()]
        elif token[0] == ';':
            break
    raise ValueError("unterminated service call")


# These tables borrow the binary prefix of another service, without
# inheriting its service ID or any of its optional sibling tables.
BORROWED_PREFIXES = {
    "YR_AIPlansV1": ("yr.ai.routes", "YR_AIPlanningV1"),
    "YR_ObservationLayersV1": ("yr.ae.observation", "YR_AttachEffectV1"),
}


def connect_services(entries, headers, sources):
    ids = {}
    for path, source in headers.items():
        for macro, service in MACRO.findall(uncomment(source)):
            if macro in ids and ids[macro] != service:
                raise ValueError(f"{path}: conflicting {macro}")
            ids[macro] = service
    structures = {e.name: e for e in entries if e.scope == ABI and e.kind == "结构"}
    bindings = {}
    for path, source in sources:
        if "Lookup" not in source and "Service" not in source and "publish" not in source and "Tail<" not in source:
            continue
        text = uncomment(source)
        # These helpers hard-code ABI 1. Preserve newlines for the site index.
        if path.endswith(("/phase3_rules.cpp", "/optional_policies.h", "/yrpp_b2_access.h")):
            text = re.sub(r'\b(?:Prefix|Tail)<(\w+)>\((\w+_SERVICE)\)', r'Lookup<\1>(\2,1)', text)
        # GameExtensions::Policies::Tail<T> queries ABI 1 even at call
        # sites outside optional_policies.h. Do not infer unrelated Tail<T>.
        if path.startswith(EXT) and "Policies::Tail" in text:
            text = re.sub(r'\bPolicies::Tail<(\w+)>\((\w+_SERVICE)\)', r'Lookup<\1>(\2,1)', text)
        for m in CALL.finditer(text):
            key = m["key"]
            service = ids[key] if key[0] != '"' else key[1:-1]
            role = "宿主发布" if m["publish"] else "宿主查询"
            table = m["table"]
            if not table:
                size = re.search(r'\bsizeof\s*\(\s*(\w+)\s*\)', call_tail(text, m.end()))
                table = size[1] if size and size[1] in structures else ERASED.get(service)
            if not table or table not in structures:
                raise ValueError(f"{path}: verify service table for {service} ({table})")
            label = f'{service} ABI {m["version"]}'
            row = bindings.setdefault(label, dict(id=service, version=int(m["version"]),
                role=role, tables=[], sites=[], refs=[]))
            if role != row["role"]:
                raise ValueError(f"ambiguous direction for {label}")
            if table not in row["tables"]:
                row["tables"].append(table)
            line = text.count("\n", 0, m.start()) + 1
            row["sites"].append(f"{path}#L{line}")
    missing = set(ids.values()) - {s["id"] for s in bindings.values()}
    if missing:
        raise ValueError(f"service ID without confirmed ABI or lookup: {sorted(missing)}")
    # A versioned tail may embed a previous table as its first field.
    # Index those members on the same service, never as new service IDs.
    tails = defaultdict(set)
    for table, decl in structures.items():
        prefix = re.match(r'(\w+)\s+base(?:\s*;|$)', decl.signature)
        if prefix and table in BORROWED_PREFIXES and BORROWED_PREFIXES[table][1] == prefix[1]:
            continue
        if prefix and prefix[1] in structures:
            tails[prefix[1]].add(table)
            tails[table].add(prefix[1])
    for label, row in sorted(bindings.items()):
        seen = set(row["tables"])
        pending = list(seen)
        while pending:
            for table in tails[pending.pop()] - seen:
                pending.append(table)
                seen.add(table)
        row["tables"] = sorted(seen)
        row["sites"] = list(dict.fromkeys(row["sites"]))
        row["topic"] = structures[row["tables"][0]].topic
        for e in entries:
            if e.scope == ABI and e.name.split(".")[0] in row["tables"]:
                e.services.append(label)
    return dict(sorted(bindings.items()))


def chapter_refs(entries, services, docs):
    """Record explicit mentions, not guessed invocations from prose or filenames."""
    symbols = defaultdict(list)
    headers = defaultdict(list)
    aliases = {}
    short = defaultdict(set)
    for e in entries:
        headers[e.path].append(e)
        symbols[e.name].append(e.refs)
        if e.scope == CPP:
            aliases[e.name.removeprefix("YR::")] = e.name
            suffix = e.name.removeprefix("YR::Common::")
            if "::" in suffix:
                aliases[suffix] = e.name
            elif e.kind in ("函数", "结构", "别名", "枚举"):
                short[suffix].add(e.name)
    for row in services.values():
        symbols[row["id"]].append(row["refs"])
    # Respect C/C++ token boundaries even when Chinese prose touches a symbol.
    terms = sorted(set(symbols) | set(aliases), key=lambda k: (-len(k), k))
    pattern = re.compile(r'(?<![a-zA-Z0-9_:])(?:' +
                         '|'.join(map(re.escape, terms)) +
                         r')(?![a-zA-Z0-9_]|::|\.[A-Za-z_])')
    chapters = {}
    for path, text in docs:
        title, first = Path(path).stem, 1
        fence = ""
        for lineno, line in enumerate(text.splitlines(), 1):
            marker = re.match(r'^\s*(`{3,}|~{3,})', line)
            if marker:
                if not fence:
                    fence = marker[1]
                elif marker[1].startswith(fence):
                    fence = ""
                continue
            heading = None if fence else re.match(r'^#{1,6}\s+(.+?)\s*$', line)
            if heading:
                title, first = heading[1], lineno
            ident = f"{path}#L{first}"
            # A link to a public header is evidence about the module, not every method.
            for target in re.findall(r'\]\(([^#)?]+\.h(?:pp)?)(?:[#?][^)]*)?\)', line):
                target = posixpath.normpath(posixpath.join(posixpath.dirname(path), target))
                if target in headers:
                    chapter = chapters.setdefault(ident, {"title": title, "symbols": [], "headers": []})
                    if target not in chapter["headers"]:
                        chapter["headers"].append(target)
                        for e in headers[target]:
                            e.header_refs.append(ident)
            line = re.sub(r'\]\([^)]+\)', ']', line)
            names = [aliases.get(m[0], m[0]) for m in pattern.finditer(line)]
            # The two Common API guides also use [Owned / Active / Produced]
            # and standalone code labels. Don't infer those from ordinary prose.
            if path in ("modern/COMMON-API.md", "modern/COMMON-API-QUICKSTART.md"):
                for alias in re.findall(r"`([A-Za-z_]\w*)(?:\(\))?`|\[([\w /()、]+)\]|^\| ([\w /()]+) \|", line):
                    for part in re.split("[/、]", "".join(alias)):
                        names.extend(short.get(part.strip().removesuffix("()"), ()))
            for sym in dict.fromkeys(names):
                chapter = chapters.setdefault(ident, {"title": title, "symbols": [], "headers": []})
                if sym not in chapter["symbols"]:
                    chapter["symbols"].append(sym)
                for refs in symbols[sym]:
                    if ident not in refs:
                        refs.append(ident)
    return chapters


def read(path):
    return (ROOT / path).read_text(encoding="utf-8-sig", errors="replace")


def collect(files=None):
    if files is None:
        files = subprocess.check_output(["git", "ls-files", "-z"], cwd=ROOT).decode().split("\0")
        files += subprocess.check_output(["git", "ls-files", "--others", "--exclude-standard",
                                         "-z", "--", EXT], cwd=ROOT).decode().split("\0")
    files = {p for p in files if (p.endswith(".md") or (p.startswith(("modern/", "src/"))
             and p.endswith((".h", ".cpp", ".inc", ".hpp")))) and (ROOT / p).is_file()}
    # These documents may accompany the first run before they have been staged.
    for p in ("modern/EXTENSION-PORTING.md", "modern/EXTENSION-WORK.md"):
        if (ROOT / p).is_file():
            files.add(p)
    parser = Parser(Language(tree_sitter_cpp.language()))
    entries, headers = [], {}
    for path in sorted(files):
        if not path.endswith((".h", ".hpp")) or not path.startswith(GAME):
            continue
        if path.startswith(EXT):
            s = read(path)
            if not (re.search(r"#pragma\s+pack\s*\(\s*push", s) or MACRO.search(s)):
                continue
            headers[path] = s
        elif path.startswith(GAME + "common_") or path.startswith(GAME + "runtime/"):
            entries.extend(header_entries(path, read(path), parser))
    aliases = {}
    for s in headers.values():
        aliases.update(pointer_aliases(s))
    for path, s in headers.items():
        entries.extend(header_entries(path, s, parser, aliases))
    sources = ((p, read(p)) for p in sorted(files)
               if p.startswith(("modern/", "src/")) and p.endswith((".cpp", ".h", ".hpp", ".inc"))
               and "check" not in Path(p).stem and not p.endswith(
                   ("extension_sample.cpp", "extension_peer.cpp", "bootstrap_sample.cpp"))
               # The yrpp_* peer DLLs and their test drivers consume the host API.
               and not re.fullmatch(r"modern/game/yrpp_\w+_(?:peer|test)\.(?:cpp|inc)", p))
    services = connect_services(entries, headers, sources)
    docs = ((p, read(p)) for p in sorted(files) if p.lower().endswith(".md") and p != INDEX)
    chapters = chapter_refs(entries, services, docs)
    return entries, services, chapters


def label(e):
    if e.kind == "表成员" and not e.services:
        return "基础回调" if e.path == EXT + "extension.h" else "辅助回调"
    return e.kind


def describe(entries, services, chapters):
    counts = defaultdict(int)
    for e in entries:
        counts[label(e)] += 1
    return (f"{len(services)} 组服务与 ABI 版本 · {counts['函数'] + counts['方法']} 个引擎函数和方法 · "
            f"{counts['表成员']} 个服务表成员 · {counts['基础回调'] + counts['辅助回调']} 个基础或辅助回调 · "
            f"{counts['回调类型']} 个回调类型 · {len(chapters)} 个引用章节")


def escaped(s):
    return s.replace("|", "\\|").replace("\n", " ")


def render(entries, services, chapters, base="../"):
    """Markdown links are relative in the repo and revision-pinned in CI."""
    ids = {k: f"D{i:03d}" for i, k in enumerate(chapters, 1)}

    def link(path):
        path, sep, line = path.partition("#")
        return base + quote(path) + ("?plain=1" if path.endswith(".md") else "") + sep + line

    def refs(keys):
        return " ".join(f"[{ids[k]}]({link(k)})" for k in keys) or "—"

    out = ["# 原生 x64 API 暴露索引", "",
           describe(entries, services, chapters), "",
           "由 [tools/api_index.py](" + base + "tools/api_index.py) 生成。请修改声明或功能文档后重新生成。"
           "使用 Ctrl+F 搜中文用途、服务 ID、表成员、类型或函数。"
           " [服务目录](#服务目录) · [扩展接口](#扩展接口) · [通用接口](#通用接口) · [章节反查](#章节反查)", "",
           "- 范围为本仓库的服务发现与发布、扩展公开 C 接口、`YR::Common` 对内接口及关联类型。"
           "排除 `Detail`、`Engine`、私有成员、函数体和测试服务。每个重载分别列出。",
           "- 宿主查询说明存在查询代码。实际可用性还取决于提供方、ABI 长度、必需指针和当前模式。"
           "可选标注来自声明，不代表其他成员在所有配置下一定存在。声明行链接可查完整约束。",
           "- D 编号链接到对应文档章节。仅按明确的限定名、表名、成员名或服务 ID 关联。"
           "引用可能是说明、示例或测试。服务和头文件的引用单列，重载共用同名引用。"
           "横线表示未找到明确引用。", "",
           "## 服务目录", "", "服务 ID 和版本 | 用途 | 宿主动作与源码 | 接口表 | 章节", "---|---|---|---|---"]
    structs = {e.name: link(f"{e.path}#L{e.line}") for e in entries if e.kind == "结构"}
    for name, row in services.items():
        sites = " ".join(f"[{i}]({link(p)})" for i, p in enumerate(row["sites"], 1))
        tables = " ".join(f"[`{t}`]({structs[t]})" for t in row["tables"])
        out.append(f"`{name}` | {row['topic']} | {row['role']} {sites} | {tables} | {refs(row['refs'])}")
    for scope, title in [(ABI, "扩展接口"), (CPP, "通用接口")]:
        out.extend(["", "## " + title])
        last = None
        for e in entries:
            if e.scope != scope:
                continue
            if e.path != last:
                last = e.path
                out.extend(["", f"### {e.topic} · [{Path(e.path).name}]({link(e.path)})", ""])
                if e.header_refs:
                    out.extend(["引用本头文件的章节　" + refs(e.header_refs), ""])
                out.extend(["类型 | 名称与源码 | 声明或数据字段 | 章节", "---|---|---|---"])
            source = link(f"{e.path}#L{e.line}")
            qual = " · 可选" if e.optional else ""
            signature = escaped(e.signature)
            out.append(f"{label(e)}{qual} | [`{e.name}`]({source}) | `{signature}` | {refs(e.refs)}")
    out.extend(["", "## 章节反查", "", "编号 | 文档 | 章节 | 接口或类型 | 引用的头文件", "---|---|---|---|---"])
    for ident, ref in chapters.items():
        symbols = "、".join("`"+s+"`" for s in ref["symbols"])
        title = escaped(re.sub(r"\[([^]]+)\]\([^)]+\)", r"\1", ref["title"]))
        headers = "、".join(f"[{Path(p).name}]({link(p)})" for p in ref["headers"])
        out.append(f"[{ids[ident]}]({link(ident)}) | {Path(ident.split('#')[0]).name} | {title} | "
                   f"{symbols or '—'} | {headers or '—'}")
    return "\n".join(out) + "\n"


def write_bundle(directory, data, base, revision):
    entries, services, chapters = data
    directory.mkdir(parents=True, exist_ok=True)
    model = {"revision": revision, "summary": describe(*data), "base": base,
             "services": services, "entries": [dict(asdict(e), kind=label(e)) for e in entries],
             "chapters": chapters}
    payload = json.dumps(model, ensure_ascii=False, indent=2)
    (directory / "api-index.json").write_text(payload + "\n", encoding="utf-8", newline="\n")
    template = (ROOT / "tools/api_index.html").read_text("utf-8")
    (directory / "index.html").write_text(template.replace("__INDEX_DATA__", payload.replace("<", "\\u003c")),
                                          encoding="utf-8", newline="\n")
    (directory / "API-INDEX.md").write_text(render(*data, base=base), encoding="utf-8", newline="\n")


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--check", action="store_true", help="fail on a stale checked-in Markdown index")
    cli.add_argument("--bundle", type=Path, help="also export a searchable HTML, JSON and Markdown bundle")
    cli.add_argument("--repository", default="wenrui1245/Yuris-Revenge-x64")
    args = cli.parse_args()
    data = collect()
    content = render(*data)
    print(describe(*data))
    if args.bundle:
        revision = subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=ROOT, text=True).strip()
        base = f"https://github.com/{args.repository}/blob/{revision}/"
        write_bundle(args.bundle, data, base, revision)
    if args.check:
        if not (ROOT / INDEX).exists() or read(INDEX) != content:
            raise SystemExit("更新索引请运行 python tools/api_index.py")
    else:
        (ROOT / INDEX).write_text(content, encoding="utf-8", newline="\n")


if __name__ == "__main__":
    main()
