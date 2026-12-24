"""Generate offline, opt-in C++ adapters. No input source is modified."""
from collections import defaultdict
from dataclasses import dataclass
from pathlib import Path
import re


@dataclass(frozen=True, order=True)
class Field:
    header: str
    record: str
    member: str
    scalar: str
    mask: str
    site: str


def records(header):
    # Require both the mask and a named scalar member on the public ABI.
    result = {}
    header = re.sub(r"//[^\n]*|/\*.*?\*/", "", header, flags=re.S)
    for name, body in re.findall(r"typedef\s+struct\s+(\w+)\s*\{([^{}]*)\}\s*\1\s*;", header):
        if re.search(r"\buint32_t\s+present\s*;", body):
            for typ, field in re.findall(r"\b(int32_t|uint32_t|double)\s+(\w+)\s*;", body):
                if field != "present":
                    result[name, field] = typ
    return result


def bindings(source, header, sdk, path, valid_keys):
    """Only recognize the two concrete reader idioms. Skip arrays, casts and lists."""
    columns = records(header)
    mirrors = records(sdk)
    result = defaultdict(set)
    lines = source.splitlines()
    record = ""
    for i, line in enumerate(lines, 1):
        head = re.search(r"\b(?:PH|YR)_\w+V1\b(?=\s*(?:\*\s*out\b|\s+value\b))", line)
        if head:
            record = head[0]
        if line.startswith("}"):
            record = ""
        call = re.search(r'\b(ReadField|ParseInt|ParseBool|ParseReal|Clamped)\(.*?"([\w.-]+)".*?(?:out->|value\.)(\w+)\b', line)
        if not call or (i, call[2].casefold()) not in valid_keys:
            continue
        typ = columns.get((record, call[3]))
        if not typ or mirrors.get((record, call[3])) != typ:
            continue
        tail = line[call.end():]
        if "present" not in tail and i < len(lines):
            tail += lines[i]
        bit = re.search(r"(?:out->|value\.)present\s*\|=\s*(1u\s*<<\s*\d+|YR_\w+)\s*;", tail)
        if not bit:
            continue
        mask = bit[1]
        if mask.startswith("YR_"):
            expr = rf"\b{mask}\s*=\s*1u\s*<<\s*(\d+)\b"
            a, b = re.search(expr, header), re.search(expr, sdk)
            if not a or not b or a[1] != b[1]:
                continue
            number = int(a[1])
        else:
            number = int(mask.split("<<")[1])
        if number < 32:
            result[call[2].casefold()].add(Field(Path(path).name, record, call[3], typ,
                                                mask, f"P/{path}:{i}"))
    return result


# The typed reader is provided by the extension. Never substitute a different
# boolean grammar, map precedence, overflow behavior or missing-value default.
OLD = re.compile(r'\bthis->(\w+)\.Read\(\w+,\s*[\w:]+,\s*"([\w.-]+)"\s*\)\s*;')
INI = re.compile(r'\b\w+->Read(Integer|Bool|Double)\(\s*[\w:>.-]+,\s*"([\w.-]+)"\s*,\s*[\w.>-]+\s*\)')


def conversions(fid, reads, views):
    """One adapter per unambiguous rule, with provenance. Only convert scalar reads."""
    out = []
    for key, sites in sorted(reads.items()):
        if len(sites) != 1:
            continue
        where, line = next(iter(sites))
        name = "read_" + re.sub(r"[^A-Za-z0-9]", "_", fid) + "_" + str(len(out))
        if fid.startswith("K"):
            matches = [m for m in INI.finditer(line) if m[2].casefold() == key]
            if len(matches) != 1:
                continue
            m = matches[0]
            typ = {"Bool":"bool", "Integer":"int32_t", "Double":"double"}[m[1]]
            args = (f'const YR_SidebarConfigV2& cfg, uint32_t source, const char* section, '
                    f'{typ} fallback, {typ} (*read)(const YR_SidebarConfigV2&, uint32_t, '
                    f'const char*, const char*, {typ})')
            body = f'return read ? read(cfg, source, section, "{m[2]}", fallback) : fallback;'
            original, access = m[0], "typed reader"
            check = f'''    {{
        YR_SidebarConfigV2 cfg{{}};
        if ({name}(cfg, 3, "S", {typ}(1), nullptr) != 1) return __LINE__;
        auto reader = +[](const YR_SidebarConfigV2&, uint32_t source, const char* section,
                           const char* key, {typ} fallback) -> {typ} {{
            return source != 3 || std::strcmp(section, "S") || std::strcmp(key, "{m[2]}") || fallback != 1;
        }};
        if ({name}(cfg, 3, "S", {typ}(1), reader) != 0) return __LINE__;
    }}'''
        else:
            matches = [m for m in OLD.finditer(line) if m[2].casefold() == key]
            if len(matches) != 1 or len(views.get(key, ())) != 1:
                continue
            m = matches[0]
            v = next(iter(views[key]))
            typ = v.scalar
            args = f'const {v.record}& view, {typ} fallback'
            body = f'return (view.present & ({v.mask})) ? view.{v.member} : fallback;'
            original, access = m[0], v.site
            check = f'''    {{
        {v.record} view{{}};
        view.present = ~uint32_t({v.mask});
        if ({name}(view, 7) != 7) return __LINE__;
        view.present = {v.mask};
        if ({name}(view, 7) != 0) return __LINE__;
        view.{v.member} = 1;
        if ({name}(view, 7) != 1) return __LINE__;
    }}'''
        code = f'inline {typ} {name}({args}) {{ {body} }}'
        out.append((fid, key, where, original, access, name, code, check))
    return out


def header(rows, phobos):
    lines = ["// Local review only. Call after a successful ABI size/version check.",
             "#pragma once", '#include "extension.h"']
    if phobos:
        lines += ['#include "phobos_rule_views.h"', '#include "phase3_rules_api.h"']
    lines.append("namespace port_preview {")
    lines.extend(row[6] for row in rows)
    return "\n".join(lines + ["}", ""])


def checks(rows, repo):
    return "\n".join(['#include <cstring>', f'#include "{repo}_preview.h"',
                      'using namespace port_preview;', 'int main() {',
                      *(row[7] for row in rows), '    return 0;', '}', ''])

