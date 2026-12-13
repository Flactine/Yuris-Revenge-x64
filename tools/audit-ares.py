#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Inventory Ares 3.0p1 INI declarations. Text hits alone cannot verify behavior."""
import argparse
import csv
from pathlib import Path
import re
from collections import defaultdict, Counter


DECLARATION = re.compile(r"^\s*\[([^\]\n]+)\]\s*([A-Za-z0-9_.$~<>:%\-#]+)\s*=")
LITERAL = re.compile(r'"([^"\n]{1,120})"')
# Keep these scoped to the documentation page. Other sections use e.g. Message.Lost.
# Placeholder examples and explicitly out-of-scope entries remain visible in the CSV.
EXAMPLES = {
    ("new/additionalarmortypesandverses", "paper"): "ArmorTypes",
    ("new/additionalarmortypesandverses", "flakimmunetofrost"): "ArmorTypes",
    ("new/prerequisites", "navalyard"): "GenericPrerequisites",
    ("new/evatypes", "cabal"): "EVATypes",
}
GENERATED = [
    ("new/gunner", "WeaponTurretIndexX", "src/techtype.cpp", "WeaponTurretIndex%d"),
    ("new/gunner", "WeaponUINameX", "src/techtype.cpp", "WeaponUIName%d"),
    ("ui-features/customizabledropdowncolors", r"SlotX\.DisplayColor", "modern/game/ares_slot_colors.h", "%s.DisplayColor"),
    ("ui-features/customizabledropdowncolors", r"SlotX\.ColorScheme", "modern/game/ares_slot_colors.h", 'text("ColorScheme"'),
    ("ui-features/customizabledropdowncolors", r"SlotX\.Tooltip", "modern/game/ares_slot_colors.h", 'text("Tooltip"'),
    ("new/survivors", r"Survivor\.Side#", "src/techtype.cpp", "Survivor.Side%d"),
    ("ui-features/userinterfacecolors", r"Color\.X\.Text", "modern/game/ares_ui_colors.h", '"Color.List.Text"'),
    ("ui-features/userinterfacecolors", r"Color\.X\.Selection", "modern/game/ares_ui_colors.h", '"Color.List.Selection"'),
    ("ui-features/userinterfacecolors", r"Color\.X\.Disabled", "modern/game/ares_ui_colors.h", '"Color.List.Disabled"'),
    ("new/superweapons/", r"(Message|EVA)\.(Detected|Ready|Launch|Activate|Activated|Abort|InsufficientFunds|CannotFire|Impatient|SelectTarget)", "modern/game/ares_sw.cpp", "Message.%s"),
    ("new/superweapons/types/paradrop", r"ParaDrop\.Count", "modern/game/ares_delivery.cpp", '"ParaDrop."'),
    ("new/buildings/urbancombattrenches", r"Rubble\.(Destroyed|Intact)\.(Remove|Strength|Anim|Owner)", "modern/game/ares_defence.cpp", '"Rubble.Destroyed"'),
    ("new/additionalarmortypesandverses", r"Versus\..+", "modern/game/ares_armor.cpp", '"Versus."'),
    ("new/prerequisites", r"Prerequisite\.List#", "modern/game/ares_requirements.cpp", "Prerequisite.List%d"),
    ("new/prerequisites", "PrerequisiteXAlternate", "modern/game/ares_requirements.cpp", "Prerequisite%sAlternate"),
    ("ui-features/customizablecampaignbuttons", r"CampaignX(\.(Image|Palette|Subline|Tooltip))?", "src/campaign.cpp", "Campaign%d"),
]


def sources(root):
    locations = defaultdict(list)
    generated = []
    for folder in ("src", "include", "modern"):
        for path in sorted((root / folder).rglob("*")):
            if path.suffix not in {".cpp", ".h", ".hh", ".inl"} or re.search("check|test", path.name):
                continue
            name = path.relative_to(root).as_posix()
            patterns = [(page, key, marker) for page, key, file, marker in GENERATED if file == name]
            for number, line in enumerate(path.read_text("utf-8-sig", errors="replace").splitlines(), 1):
                line = line.partition("//")[0]
                location = f"{name}:{number}"
                for literal in LITERAL.findall(line):
                    locations[literal.lower()].append(location)
                for page, key, marker in patterns:
                    if marker in line:
                        generated.append((page, key, location))
    return locations, generated


def mod_counts(root):
    # Only explicit, nonempty lines from loose root files and their local includes.
    counts = Counter()
    if not root:
        return counts
    root = root.resolve()
    pending = [root / file for file in ("rulesmd.ini", "artmd.ini", "uimd.ini")]
    seen = set()
    while pending:
        file = pending.pop().resolve()
        if file in seen or root not in file.parents or not file.is_file():
            continue
        seen.add(file)
        section = ""
        for line in file.read_bytes().decode("latin1").split("\n"):
            line = line.partition(";")[0].strip()
            if line.startswith("["):
                section = line[1:].partition("]")[0].lower()
                continue
            key, _, value = line.partition("=")
            if value.strip():
                if section in {"$include", "#include"}:
                    pending.append(root / value.strip())
                else:
                    counts[key.strip().lower()] += 1
    print(f"Loose INI files: {len(seen)}")
    return counts


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("documentation", type=Path, help="Documentation folder containing _sources")
    parser.add_argument("--mod", type=Path, help="optional directory with rulesmd.ini, artmd.ini and uimd.ini")
    parser.add_argument("--output", type=Path, default=Path("build/ares-audit.csv"))
    args = parser.parse_args()
    docs = args.documentation / "_sources"
    sections = ("new", "restored", "ui-features")
    if not all((docs / name).is_dir() for name in sections):
        parser.error("Ares documentation sources not found")
    locations, generated = sources(Path(__file__).resolve().parents[1])
    counts = mod_counts(args.mod)
    coverage = defaultdict(set)
    pages = 0
    args.output.parent.mkdir(parents=True, exist_ok=True)
    with args.output.open("w", newline="", encoding="utf-8-sig") as output:
        table = csv.writer(output)
        table.writerow(("文档", "行号", "节", "键", "源码线索（不代表已生效）", "位置", "MOD 同名声明次数"))
        for folder in sections:
            for file in sorted((docs / folder).rglob("*.txt")):
                if file.stem == "index":
                    continue
                pages += 1
                page = file.relative_to(docs).with_suffix("").as_posix()
                has_key = False
                lines = file.read_text("utf-8-sig").splitlines()
                for number, line in enumerate(lines, 1):
                    if line.strip().endswith("]") and number < len(lines):
                        # A few examples put their first assignment just below the section.
                        line += lines[number]
                    match = DECLARATION.match(line)
                    if not match:
                        continue
                    has_key = True
                    section, key = match.groups()
                    hits = locations.get(key.lower(), [])
                    status = "同名字符串"
                    if not hits:
                        hits = [loc for prefix, regex, loc in generated
                                if page.startswith(prefix) and re.fullmatch(regex, key, re.I)]
                        status = "动态组合" if hits else "待核查"
                    example = EXAMPLES.get((page, key.lower()))
                    if example:
                        status, hits = "示例键名", [example]
                    elif page == "ui-features/graphicssurfacedrawing" and key == "DirectX.Force":
                        status, hits = "不移植", []
                    coverage[status].add(key.lower())
                    table.writerow((page, number, section, key, status, " | ".join(hits[:4]),
                                    counts[key.lower()] if args.mod else ""))
                if not has_key:
                    table.writerow((page, "", "", "", "无匹配声明，需核查行为", "", ""))
    print(f"Pages: {pages}, distinct names: {len(set().union(*coverage.values()))}")
    for status, names in sorted(coverage.items()):
        print(f"{status}: {len(names)}")


if __name__ == "__main__":
    main()
