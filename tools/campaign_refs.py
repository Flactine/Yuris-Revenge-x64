# SPDX-License-Identifier: GPL-3.0-or-later
"""Convert stock campaign trigger and script operands in a new map copy for x64 or FA2sp."""
import argparse
import json
from pathlib import Path
import re

STOCK = Path(__file__).resolve().parents[1] / "modern/game/campaign_stock.h"
KINDS = {"Anim": "Animations", "Weapon": "Weapons", "VoxelAnim": "VoxelAnims",
         "SuperWeapon": "SuperWeapons", "Building": "Buildings", "Unit": "Units",
         "Infantry": "Infantry", "Aircraft": "Aircraft"}
DECLARATIONS = {"buildingtypes": "Building", "vehicletypes": "Unit",
                "infantrytypes": "Infantry", "aircrafttypes": "Aircraft"}
EVENTS = {19: "Building", 20: "Unit", 21: "Infantry", 22: "Aircraft",
          32: "Building", 54: "Infantry", 57: "Building"}
SCRIPTS = {46: "Building", 47: "Building", 56: "Building", 58: "Building", 51: "Anim"}
ACTIONS = {41: "Anim", 42: "Weapon", 43: "VoxelAnim",
           **dict.fromkeys((33, 34, 129, 132, 133, 134), "SuperWeapon")}


def registry(profile, *, include_countries=False):
    text = STOCK.read_text(encoding="ascii")
    result = {}
    groups = dict(KINDS, Country="Countries") if include_countries else KINDS
    for kind, group in groups.items():
        match = re.search(rf"\b{profile}{group}\[\] = \{{([^}}]+)\}};", text)
        if not match:
            raise ValueError(f"Missing {profile} {group} registry")
        names = json.loads("[" + match[1].strip().rstrip(",") + "]")
        reverse = {name.lower(): i for i, name in enumerate(names)}
        if not names or len(reverse) != len(names):
            raise ValueError(f"Empty or ambiguous {profile} {group} registry")
        result[kind] = names, reverse
    return result


def append_local(tables, section, value):
    names, reverse = tables[DECLARATIONS[section]]
    value = value.strip()
    if value and value.lower() not in reverse:
        reverse[value.lower()] = len(names)
        names.append(value)


def records(section, fields):
    """Yield (opcode, format, operand offset) without touching trailing event strings."""
    pos = 1
    count = int(fields[0])
    if count < 0:
        raise ValueError("Negative record count")
    for _ in range(count):
        if pos + 3 > len(fields):
            raise ValueError("Truncated trigger record")
        code, fmt = int(fields[pos]), int(fields[pos+1])
        yield code, fmt, pos+2
        pos += 8 if section == "actions" else (4 if fmt == 2 else 3)
    if pos != len(fields):
        raise ValueError("Trigger record count or field width mismatch")


def source_slot(value, kind, packed):
    if packed and not -(2**31) <= value < 2**31:
        raise ValueError(f"Invalid packed operand {value}")
    if packed and kind == "Building" and not 0 <= (value >> 16) <= 3:
        raise ValueError(f"Invalid target property in {value}")
    return value & 65535 if packed else value


def operand(raw, kind, tables, numbers, packed=False):
    names, reverse = tables[kind]
    token = raw.strip()
    if token.startswith("@"):
        prefix = f"@{kind}:"
        if not token.lower().startswith(prefix.lower()):
            raise ValueError(f"Expected {prefix} instead of {token}")
        name, sep, repeats = token[len(prefix):].partition("|")
        limit = 3 if kind == "Building" else 65535
        if not name or sep and (not packed or not repeats.isascii() or not repeats.isdigit() or int(repeats) > limit):
            raise ValueError(f"Invalid packed parameter in {token}")
        if not numbers:
            return raw
        if name.lower() not in reverse:
            raise ValueError(f"No stock index for {token}")
        value = reverse[name.lower()] | ((int(repeats) if sep else 0) << 16)
        new = str(value if value < 2**31 else value - 2**32)
    else:
        value = int(token)
        if numbers or value == -1:
            return raw
        index = source_slot(value, kind, packed)
        if not 0 <= index < len(names):
            raise ValueError(f"No stock {kind} at {index}")
        new = f"@{kind}:{names[index]}"
        if packed and value >> 16:
            new += f"|{(value >> 16) & 65535}"
    return raw.replace(token, new, 1)


def convert(data, profile, numbers=False):
    # Latin-1 is a reversible byte view, including for GBK/UTF-8 map comments.
    if b"\0" in data:
        raise ValueError("Expected a plain text campaign map")
    bom = b"\xef\xbb\xbf" if data.startswith(b"\xef\xbb\xbf") else b""
    text = data[len(bom):].decode("latin1")
    lines = text.split("\n")
    tables = registry(profile)
    scripts, rows = set(), []
    section = ""
    basic = None
    configured = False
    digest = set()
    for i, line in enumerate(lines):
        body = line.partition(";")[0]
        header = re.fullmatch(r"\s*\[([^\]]+)\]\s*", body)
        if header:
            section = header[1].strip().lower()
            if section == "basic":
                basic = i
            continue
        key, eq, value = body.partition("=")
        if not eq:
            continue
        key = key.strip().lower()
        if section == "basic" and key == "referenceprofile":
            if value.strip().upper() != profile:
                raise ValueError("Existing ReferenceProfile conflicts with the selected registry")
            configured = True
        elif section in DECLARATIONS:
            append_local(tables, section, value)
        elif section == "scripttypes":
            scripts.add(value.strip().lower())
        elif section == "digest" and key.isdigit():
            digest.add(i)
        elif section and (section in ("actions", "events") or key.isdigit()):
            rows.append((i, section, value))
    if basic is None:
        raise ValueError("Missing [Basic]")
    changed = 0
    for i, section, value in rows:
        if section not in ("actions", "events") and section not in scripts:
            continue
        fields = value.split(",")
        original = fields.copy()
        try:
            if section in ("actions", "events"):
                kinds = ACTIONS if section == "actions" else EVENTS
                for code, fmt, pos in records(section, fields):
                    kind = kinds.get(code)
                    if kind and fmt in ((0, 11) if section == "actions" else (0, 2)):
                        fields[pos] = operand(fields[pos], kind, tables, numbers)
            elif int(fields[0]) in SCRIPTS:
                if len(fields) != 2:
                    raise ValueError("Invalid packed script")
                fields[1] = operand(fields[1], SCRIPTS[int(fields[0])], tables, numbers, packed=True)
        except ValueError as exc:
            raise ValueError(f"Line {i+1}: {exc}") from exc
        if original != fields:
            changed += sum(a != b for a, b in zip(original, fields))
            body, marker, comment = lines[i].partition(";")
            lines[i] = body.partition("=")[0] + "=" + ",".join(fields) + marker + comment
    if not changed:
        return data, 0
    # Editing changes the map ID, so pin the original semantics for all other operands.
    if not configured:
        ending = "\r" if lines[basic].endswith("\r") else ""
        lines[basic] += "\nReferenceProfile=" + profile + ending
    result = "\n".join(line for i, line in enumerate(lines) if i not in digest)
    return bom + result.encode("latin1"), changed


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("--profile", required=True, choices=["RA2", "YR"])
    parser.add_argument("--to", choices=["ids", "numbers"], default="ids")
    parser.add_argument("--out", type=Path, help="New file only. Omit for a dry run.")
    args = parser.parse_args()
    try:
        data, count = convert(args.source.read_bytes(), args.profile, args.to == "numbers")
        if args.out:
            with args.out.open("xb") as stream:
                stream.write(data)
        print(f"{count} operands converted" if args.out else f"{count} operands would change")
    except (OSError, ValueError) as exc:
        parser.error(str(exc))


if __name__ == "__main__":
    main()
