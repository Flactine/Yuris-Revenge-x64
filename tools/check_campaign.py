# SPDX-License-Identifier: GPL-3.0-or-later
"""Read-only RA2/YR campaign reference checks for plain text maps and INIs."""
import argparse
from collections import defaultdict
from pathlib import Path
from typing import NamedTuple

from campaign_refs import ACTIONS, DECLARATIONS, EVENTS, KINDS, SCRIPTS, append_local, operand, records, registry, source_slot

HOUSE_EVENTS = {1, 3, 5, 9, 10, 11, 24, 25, 26, 30, 53, 55, 56, 58, 59,
                63, 65, 68, 70, 72, 74, 84, 85, 87, 88}
HOUSE_ACTIONS = {1, 2, 3, 6, 9, 13, 14, 36, 37, 38, 74, 75, 113, 119, 120, 121, 122, 123, 124, 126, 130}
PLACEMENTS = {"structures": "Building", "units": "Unit", "infantry": "Infantry", "aircraft": "Aircraft"}
EMPTY = {"", "none", "<none>", "-1"}


class Entry(NamedTuple):
    line: int
    section: str
    key: str
    value: str


def read_ini(data):
    if b"\0" in data:
        raise ValueError("Expected a plain text INI")
    try:
        text = data.decode("utf-8-sig")
    except UnicodeDecodeError:
        text = data.decode("gb18030", errors="replace")
    section = ""
    result = defaultdict(list)
    for n, line in enumerate(text.split("\n"), 1):
        body = line.partition(";")[0].strip()
        if body.startswith("[") and body.endswith("]"):
            section = body[1:-1].strip().lower()
            result.setdefault(section, [])
        elif section and "=" in body:
            key, value = body.split("=", 1)
            result[section].append(Entry(n, section, key.strip(), value.strip()))
    return result


def values(ini, section):
    return {row.value.lower() for row in ini.get(section, [])}


def options(ini, section):
    return {row.key.lower(): row.value for row in ini.get(section, [])}


def audit(data, profile, *, rules=(), ai=(), compat=b""):
    doc = read_ini(data)
    if "basic" not in doc:
        raise ValueError("Missing [Basic]")
    if options(doc, "basic").get("referenceprofile", profile).upper() != profile:
        raise ValueError("ReferenceProfile conflicts with selected registry")
    tables = registry(profile, include_countries=True)
    # Never append MOD registrations to the source index space.
    catalog = {kind: set(reverse) for kind, (_, reverse) in tables.items()}
    if rules:
        layers = [read_ini(item) for item in rules]
        for section, kind in DECLARATIONS.items():
            catalog[kind] = set().union(*(values(layer, section) for layer in layers))
    for section in DECLARATIONS:
        for row in doc[section]:
            append_local(tables, section, row.value)
            catalog[DECLARATIONS[section]].add(row.value.lower())
    config = read_ini(compat)
    aliases = {name: options(config, f"{profile}.{name}".lower())
               for name in (*KINDS.values(), "Houses", "Countries", "CountrySlots")}
    countries = list(tables["Country"][1])
    for row in doc["countries"]:
        if row.value.lower() not in countries:
            countries.append(row.value.lower())
    houses = values(doc, "houses")
    original, mapped = defaultdict(set), defaultdict(set)
    for name in houses:
        country = options(doc, name).get("country", name).lower()
        original[country].add(name)
        mapped[aliases["Countries"].get(country, country).lower()].add(name)

    issues = []

    def report(row, message):
        issues.append((row.line, f"[{row.section}] {row.key}  {message}"))

    def owner(row, token, label=False):
        key = token.lower()
        if key in EMPTY:
            return
        if key.removeprefix("-").isdigit():
            index = int(key)
            if index < 0 or index == 8997 or 4475 <= index <= 4482:
                return
            key = aliases["CountrySlots"].get(str(index), countries[index] if index < len(countries) else "").lower()
            if not key:
                report(row, f"国家编号越界 {token}")
                return
        explicit = key.startswith("@")
        if key.startswith("@house:"):
            hits = houses & {key[7:]}
        elif key in aliases["Houses"] and not explicit:
            hits = houses & {aliases["Houses"][key].lower()}
        else:
            key = key.removeprefix("@country:")
            hits = original.get(key) or mapped.get(aliases["Countries"].get(key, key).lower(), set())
            if not hits and not explicit and key not in aliases["Countries"]:
                hits = houses & {key}
            if not hits and label and not explicit and key in countries:
                return  # A stock trigger may use an unowned country as a label.
        if not hits:
            report(row, f"缺少所属方 {token}")
        elif len(hits) > 1:
            report(row, f"所属方不唯一 {token} ({', '.join(sorted(hits))})")

    def check_id(row, kind, name):
        if name.lower() not in catalog[kind]:
            report(row, f"缺少 {kind} ID {name}")

    def asset(row, kind, token, packed=False):
        if token == "-1":
            return
        group = aliases[KINDS[kind]]
        if token.startswith("@"):
            operand(token, kind, tables, False, packed)
            name = token.split(":", 1)[1].partition("|")[0]
        else:
            index = source_slot(int(token), kind, packed)
            name = group.get(str(index))
            if not name:
                names = tables[kind][0]
                if not 0 <= index < len(names):
                    raise ValueError(f"No stock {kind} at {index}")
                name = names[index]
        # Weapon/animation registries also have implicit entries. With custom
        # rules only check the source slot, never infer those target indices.
        if kind in DECLARATIONS.values() or not rules and not group:
            check_id(row, kind, group.get(name.lower(), name))

    lists = ("teamtypes", "taskforces", "scripttypes")
    known = {section: values(doc, section) for section in lists}
    for item in ai:
        global_ai = read_ini(item)
        for section in lists:
            known[section].update(values(global_ai, section))
    for section in ("triggers", "tags"):
        known[section] = set(options(doc, section))

    def link(row, section, name, indexed=False):
        if indexed and len(name) < 3 and name.isdigit() and int(name) < len(known[section]):
            return
        if name.lower() not in EMPTY and name.lower() not in known[section]:
            report(row, f"缺少 [{section}] 引用 {name}")

    for section, kind in PLACEMENTS.items():
        for row in doc[section]:
            fields = [v.strip() for v in row.value.split(",")]
            if len(fields) < 2:
                report(row, "预放对象字段不足")
                continue
            if fields[0].lower() not in houses:
                report(row, f"缺少地图所属方 {fields[0]}")
            check_id(row, kind, fields[1])
            if section == "structures":
                for upgrade in fields[12:15]:
                    if upgrade.lower() not in EMPTY:
                        check_id(row, kind, upgrade)

    for section in lists:
        for ref in doc[section]:
            name = ref.value.lower()
            if not doc.get(name):
                report(ref, f"缺少定义 [{ref.value}]")
                continue
            for row in doc[name]:
                key = row.key.lower()
                if section == "teamtypes":
                    if key == "house":
                        owner(row, row.value)
                    elif key in ("taskforce", "script"):
                        link(row, "taskforces" if key == "taskforce" else "scripttypes", row.value)
                elif key.isdigit():
                    code, sep, token = row.value.partition(",")
                    token = token.strip()
                    if not sep or not token:
                        report(row, "缺少参数")
                    elif section == "taskforces":
                        if not any(token.lower() in catalog[k] for k in DECLARATIONS.values()):
                            report(row, f"缺少小队成员 ID {token}")
                    else:
                        try:
                            op = int(code)
                            if op in SCRIPTS:
                                asset(row, SCRIPTS[op], token, True)
                            elif op == 20:
                                owner(row, token)
                        except ValueError as exc:
                            report(row, str(exc))

    for section in ("triggers", "tags", "events", "actions"):
        for row in doc[section]:
            fields = [v.strip() for v in row.value.split(",")]
            if section in ("triggers", "tags"):
                if section == "triggers":
                    owner(row, fields[0], True)
                pos = 1 if section == "triggers" else 2
                if len(fields) > pos:
                    link(row, "triggers", fields[pos])
                else:
                    report(row, "缺少触发字段")
                continue
            link(row, "triggers", row.key)
            actions = section == "actions"
            try:
                for code, fmt, pos in records(section, fields):
                    token = fields[pos]
                    try:
                        if fmt in ((0, 11) if actions else (0, 2)):
                            kind = (ACTIONS if actions else EVENTS).get(code)
                            if kind:
                                asset(row, kind, token)
                            elif code in (HOUSE_ACTIONS if actions else HOUSE_EVENTS) or (
                                    not actions and code == 44 and token.startswith("@")):
                                owner(row, token)
                        elif fmt == 1 or actions and fmt == 5:
                            link(row, "teamtypes", token, actions)
                        elif actions and fmt in (2, 3):
                            link(row, "triggers" if fmt == 2 else "tags", token, True)
                        elif actions and fmt in (9, 10) and code in (125, 131):
                            check_id(row, "Building", token[10:] if token.lower().startswith("@building:") else token)
                    except ValueError as exc:
                        report(row, f"{code}  {exc}")
            except ValueError as exc:
                report(row, str(exc))
    return sorted(issues)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("maps", nargs="+", type=Path)
    parser.add_argument("--profile", required=True, choices=["RA2", "YR"])
    parser.add_argument("--rules", action="append", default=[], type=Path,
                        help="Complete target type lists, repeat for split INIs")
    parser.add_argument("--ai", action="append", default=[], type=Path, help="Additional global AI lists")
    parser.add_argument("--compat", type=Path, help="CampaignCompatibility.ini")
    args = parser.parse_args()
    total = 0
    try:
        rules = [path.read_bytes() for path in args.rules]
        ai = [path.read_bytes() for path in args.ai]
        compat = args.compat.read_bytes() if args.compat else b""
        for path in args.maps:
            issues = audit(path.read_bytes(), args.profile, rules=rules, ai=ai, compat=compat)
            for line, message in issues:
                print(f"{path}:{line}  {message}")
            total += len(issues)
    except (OSError, ValueError) as exc:
        parser.error(str(exc))
    print(f"{len(args.maps)} maps, {total} findings")
    return int(bool(total))


if __name__ == "__main__":
    raise SystemExit(main())
