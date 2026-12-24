"""Preview YRpp SDK replacements. Never modify input or generate engine writes."""
from __future__ import annotations

import argparse
from collections import Counter
import difflib
import json
from pathlib import Path
import re

from tree_sitter import Language, Parser
import tree_sitter_cpp


LANG = Language(tree_sitter_cpp.language())
ATOM = r'(?:[A-Za-z_]\w*|"[A-Za-z0-9_.-]+")'
PAIR = re.compile(
    rf'flag\(\*cfg, YR_INI_MAP, ({ATOM}), ({ATOM}), '
    r'flag\(\*cfg, YR_INI_RULES, \1, \2, false\)\)')
AMMO = {
    "m.capacity <= 0 || m.ammo >= m.capacity": "!YRpp::AmmoView{m.ammo,m.capacity}.NeedsReload()",
    "m.airport_bound && m.capacity > 0 && m.ammo <= 0": "m.airport_bound && YRpp::AmmoView{m.ammo,m.capacity}.Empty()",
}
MANUAL = {"QueueMission", "SetDestination", "SetTarget", "ReceiveDamage", "Fire",
          "UnInit", "Save", "Load", "Process", "ChangeOwner", "SetOwningHouse"}
READ = {"GetTechnoType", "GetCoords", "GetWeapon", "IsAlliedWith", "WhatAmI",
        "TryGetCellAt", "GetCell", "GetMapCoords", "Read", "ReadBool", "ReadInteger"}


def walk(root):
    pending = [root]
    while pending:
        node = pending.pop()
        if node.type.startswith("preproc_") and node.type not in {
            "preproc_if", "preproc_ifdef", "preproc_else", "preproc_elif"
        }:
            continue
        if node.type in {"call_expression", "binary_expression", "assignment_expression", "update_expression",
                         "qualified_identifier"}:
            yield node
        pending.extend(reversed(node.named_children))


def complete_function(node):
    # Legacy files often have assembly and hook macros in other functions.
    # Refuse a candidate if its own enclosing function required recovery.
    while node:
        if node.type == "function_definition":
            return not node.has_error
        if node.type in {"ERROR", "preproc_def", "preproc_function_def"}:
            return False
        node = node.parent
    return False


def preview(source: bytes, profile="inventory", ini_object=None, cell_units=None):
    """Match whole AST nodes. A profile asserts reviewed types and semantics.

    The optional legacy binding assumes the destination function already has
    a borrowed config reference called cfg and an explicit INI layer source.
    """
    tree = Parser(LANG).parse(source)
    findings, edits, skipped = [], [], 0
    valid = not tree.root_node.has_error
    for node in walk(tree.root_node):
        if node.start_byte < skipped:
            continue
        line = node.start_point.row + 1
        text = node.text.decode("utf-8", errors="replace")
        before, after, category = "", "", "review"
        if node.type == "qualified_identifier":
            if text!="Unsorted::LeptonsPerCell" or node.parent.type=="qualified_identifier":
                continue
            before=text
            if cell_units==256 and node.parent.type in {"binary_expression","cast_expression","argument_list"}:
                after="YRpp::Unsorted::LeptonsPerCell"
        elif node.type == "binary_expression":
            if profile != "team" or text not in AMMO:
                continue
            before, after = text, AMMO[text]
        elif node.type in {"assignment_expression", "update_expression"}:
            left = node.named_children[0] if node.named_children else None
            if not left or left.type != "field_expression" or b"->" not in left.text:
                continue
            before, category = left.text.decode(errors="replace"), "manual"
        else:
            callee = node.child_by_field_name("function")
            if not callee:
                continue
            name = callee.text.decode(errors="replace")
            leaf = re.split(r"::|->|\.",name)[-1]
            match = PAIR.fullmatch(" ".join(text.split())) if name=="flag" and profile=="controls" else None
            if match:
                before = text
                after = f"YRpp::Ini::RulesFlag(*cfg,{match[1]},{match[2]},false)"
            elif ini_object and name == ini_object+"->ReadBool":
                before = text
                args = node.child_by_field_name("arguments")
                if args and re.fullmatch(rf'\(\s*{ATOM}\s*,\s*{ATOM}\s*,\s*[A-Za-z_]\w*\s*\)',args.text.decode(errors="replace")):
                    after = "YRpp::Ini::FirstBool(cfg,source,"+args.text[1:-1].decode()+")"
            elif leaf in MANUAL or name.startswith(("DEFINE_HOOK", "DEFINE_JUMP")):
                before, category = name, "manual"
            elif name.startswith("YRpp::") or name=="ReadField" and profile=="rules":
                before, category = name, "retained"
            elif leaf in READ:
                before = name
            else:
                continue
        if after and complete_function(node):
            edits.append((node.start_byte,node.end_byte,after.encode()))
            skipped=node.end_byte
            category="replace"
        elif after:
            after=""
        findings.append(dict(line=line, category=category, before=before, after=after))
    # Offsets refer to UTF-8 bytes. Splice once to avoid quadratic copying.
    parts, pos = [], 0
    for begin,end,replacement in edits:
        parts.extend((source[pos:begin],replacement))
        pos=end
    parts.append(source[pos:])
    report=dict(parse_ok=valid, counts=dict(Counter(f["category"] for f in findings)), sites=findings)
    return report,b"".join(parts)


def main():
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument("files",nargs="+",type=Path)
    cli.add_argument("--profile",choices=["inventory","rules","controls","team"],default="inventory")
    cli.add_argument("--ini-object",help="reviewed INIClass receiver using first-byte booleans, cfg and source")
    cli.add_argument("--cell-units",type=int,choices=[256],help="confirmed constant in the source SDK")
    cli.add_argument("--diff",action="store_true",help="emit a preview patch instead of JSON")
    args=cli.parse_args()
    if args.ini_object and not re.fullmatch(r"[A-Za-z_]\w*",args.ini_object):
        cli.error("expected a simple receiver name")
    for path in args.files:
        original=path.read_bytes()
        report,updated=preview(original,args.profile,args.ini_object,args.cell_units)
        if args.diff:
            print("".join(difflib.unified_diff(
                original.decode().splitlines(True), updated.decode().splitlines(True),
                fromfile="a/"+path.name,tofile="b/"+path.name)),end="")
        else:
            print(json.dumps(dict(file=path.name,**report),ensure_ascii=False))


if __name__=="__main__":
    main()
