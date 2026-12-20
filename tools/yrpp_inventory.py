# SPDX-License-Identifier: GPL-3.0-or-later
"""Offline S3 inventory. Read committed blobs without changing either reference checkout."""
import argparse
from collections import Counter
import csv
import io
from pathlib import Path
import re
import subprocess

ROOT = Path(__file__).resolve().parents[1]
REPORT = ROOT / "modern/YRPP-X64-S3.md"
SUFFIXES = {".cpp", ".cxx", ".cc", ".h", ".hpp", ".hxx", ".inl", ".inc"}
# Strip comments/literals before matching, including raw strings and escaped quotes.
SKIP = re.compile(r'//(?:\\\r?\n|[^\n])*|/\*.*?(?:\*/|\Z)|R"([^\s()\\]{0,16})\(.*?\)\1"'
                  r'|"(?:\\.|[^"\\\n])*"|(?<!\w)\'(?:\\.|[^\'\\\n])*\'|^\s*#\s*include\b[^\n]*', re.S | re.M)
TYPES = re.compile(r'\b(?:class|struct|enum(?:\s+class)?|namespace)\s+(?:NOVTABLE\s+)?(\w+)|'
                   r'\busing\s+(\w+)\s*=|\btypedef\s+[^;{}()]*?\b(\w+)\s*;')
# Declaration candidates only. There is no AST binding of a receiver at the use site.
METHODS = re.compile(r'^[ \t]*(?!(?:if|return|switch|else|while|for|case|new)\b)'
                     r'(?:[\w:<>,]+[ \t*&]+)+(\w+)[ \t]*\(', re.M)
FIELDS = re.compile(r'^[ \t]*(?!(?:return|class|struct|namespace|using|typedef|enum|delete|throw)\b)'
                    r'(?:[\w:<>,]+[ \t*&]+)+(\w+)[ \t]*(?:;|\[|=(?!=)|:\s*\d)', re.M)
REFERENCE = re.compile(r'\bDEFINE_(?:REFERENCE|POINTER)\s*\([^()\n]*,\s*(\w+)\s*,')
USES = re.compile(r'(?P<op>->|\.)\s*(?P<member>[A-Za-z_]\w*)\b(?P<call>\s*\()?'
                  r'|\b(?P<type>[A-Za-z_]\w*)\b(?:\s*::\s*(?P<static>[A-Za-z_]\w*))?')
TOOLS = {"CanTargetHouse", "CanTargetHouseDetailed", "CanTargetVeterancy", "IsCellEligible", "IsTechnoEligible"}
GROUPS = ("type", "static", "method", "field", "filter")
LABELS = ("类型与命名空间", "限定名", "方法名候选", "字段名候选", "目标工具")
COLUMNS = ["category", "name", "P_hits", "P_files", "K_hits", "K_files", "P_example", "K_example"]


def clean(text):
    return SKIP.sub(lambda m: " " + "\n" * m[0].count("\n"), text)


def git(repo, *args, data=None):
    return subprocess.run(["git", "-C", str(repo), *args], input=data, stdout=subprocess.PIPE, check=True).stdout


def files(repo, commit, folder):
    """One tree listing and one batch read. No working files, generated output or symlinks."""
    blobs = []
    for record in git(repo, "ls-tree", "-rz", commit, "--", folder).split(b"\0"):
        if not record:
            continue
        meta, path = record.split(b"\t", 1)
        mode, kind, sha = meta.split()
        path = path.decode("utf-8")
        if kind != b"blob" or mode == b"120000" or Path(path).suffix.lower() not in SUFFIXES:
            continue
        if path.startswith(("src/ThirdParty/", "src/Blowfish/")):
            continue
        blobs.append((path, sha))
    if not blobs:
        raise ValueError(f"No C++ files in {folder} at {commit}")
    stream = io.BytesIO(git(repo, "cat-file", "--batch", data=b"".join(h + b"\n" for _, h in blobs)))
    for path, sha in blobs:
        actual, kind, size = stream.readline().split()
        if actual != sha or kind != b"blob":
            raise ValueError("Unexpected Git batch output")
        raw = stream.read(int(size))
        if stream.read(1) != b"\n":
            raise ValueError("Incomplete Git batch output")
        yield path, clean(raw.decode("utf-8", errors="replace"))


def vocabulary(headers):
    types, methods, fields = set(), set(), set()
    for _, text in headers:
        types.update(a or b or c for a, b, c in TYPES.findall(text))
        methods.update(METHODS.findall(text))
        fields.update(FIELDS.findall(text))
        fields.update(REFERENCE.findall(text))
    types.difference_update({"class", "struct", "typename", "std", "final", "auto", "type"})
    return {t for t in types if len(t) > 2}, methods, fields


def uses(text, symbols):
    types, methods, fields = symbols
    for match in USES.finditer(text):
        member, owner, suffix = match["member"], match["type"], match["static"]
        if member:
            if match["call"] and member in methods:
                yield "method", member, match.start()
            elif not match["call"] and member in fields:
                yield "field", member, match.start()
        elif owner == "EnumFunctions" and suffix in TOOLS:
            yield "filter", suffix, match.start()
        elif owner in types:
            yield "type", owner, match.start()
            if suffix:
                yield "static", owner + "::" + suffix, match.start()


def inventory(repo, plugin, revision):
    commit = git(repo, "rev-parse", "--verify", "--end-of-options", revision + "^{commit}").decode().strip()
    if plugin == "P":
        sdk = git(repo, "rev-parse", commit + ":YRpp").decode().strip()
        headers = files(repo / "YRpp", sdk, ".")
    else:
        sdk = git(repo, "rev-parse", commit + ":integration/YRpp").decode().strip()
        headers = files(repo, commit, "integration/YRpp")
    symbols = vocabulary(headers)
    hits, counts, first = Counter(), Counter(), {}
    total = 0
    for path, text in files(repo, commit, "src"):
        total += 1
        seen = set()
        for group, name, pos in uses(text, symbols):
            if group == "filter" and path.endswith("/EnumFunctions.cpp"):
                continue
            key = (group, name)
            hits[key] += 1
            seen.add(key)
            if key not in first:
                first[key] = f"{path}:{text.count(chr(10), 0, pos)+1}"
        counts.update(seen)
    return hits, counts, first, (plugin, commit, sdk, total)


def rows(p, k):
    keys = p[0].keys() | k[0].keys()
    # Rank first by number of files across both plugins, then total occurrences.
    for key in sorted(keys, key=lambda x: (GROUPS.index(x[0]), -p[1][x]-k[1][x], -p[0][x]-k[0][x], x[1])):
        yield [*key, p[0][key], p[1][key], k[0][key], k[1][key], p[2].get(key, ""), k[2].get(key, "")]


def render(table, p, k):
    lines = ["# S3 · YRpp 源码使用盘点", "",
             "由 [yrpp_inventory.py](../tools/yrpp_inventory.py) 从两个旧项目各自的 Git 提交及其配套 YRpp 生成。只读已提交源码，忽略本地草稿。", "",
             "项目 | 源码提交 | YRpp 提交或目录树 | 源文件数", "---|---|---|---:"]
    for tag, commit, sdk, total in (p[3], k[3]):
        lines.append(f"{tag} | `{commit[:12]}` | `{sdk[:12]}` | {total}")
    lines += ["", "P 为 Phobos-Mix，K 为万花镜 Telescope。扫描 `src` 的 C++ 源码和头文件，排除 ThirdParty、Blowfish、注释、字符串与 include 行。"
              "按涉及文件总数排序，同数时按出现次数和名称排序。表内为出现次数 / 文件数，各类最多列 20 项。为减小常见容器方法等噪声，摘要仅列大写字母开头的名字。完整 CSV 保留小写名字及两边第一处相对路径和行号。",
              "", "这是静态候选清单。限定名同时计入左侧类型，不能跨表相加。方法和字段按各自 YRpp 头文件的声明名匹配，未解析接收者类型。"
              "同名的扩展成员可能混入，宏生成、重载运算符、跨行声明和隐式调用可能漏计。保留条件编译分支。过滤工具按 EnumFunctions 限定名统计，排除本文件内的定义和自调用。"
              "次数不能当作运行频率、可复用率或移植完成度。", ""]
    for group, label in zip(GROUPS, LABELS):
        entries = [r for r in table if r[0] == group]
        lines += [f"## {label}（共 {len(entries)} 项）", "", "名称 | P | K", "---|---:|---:"]
        sample = [row for row in entries if row[1][0].isupper()][:20]
        lines += [f"`{name}` | {ph} / {pf} | {kh} / {kf}" for _, name, ph, pf, kh, kf, *_ in sample]
        lines.append("")
    return "\n".join(lines)


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--phobos", type=Path, required=True)
    cli.add_argument("--telescope", type=Path, required=True)
    cli.add_argument("--phobos-rev", default="HEAD")
    cli.add_argument("--telescope-rev", default="HEAD")
    cli.add_argument("--csv", type=Path, help="Optional full candidate inventory with source locations")
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    p = inventory(args.phobos, "P", args.phobos_rev)
    k = inventory(args.telescope, "K", args.telescope_rev)
    table = list(rows(p, k))
    report = render(table, p, k)
    if args.check:
        if REPORT.read_text(encoding="utf-8") != report:
            raise SystemExit("S3 report differs from the selected reference commits")
    else:
        REPORT.write_text(report, encoding="utf-8", newline="\n")
    if args.csv:
        args.csv.parent.mkdir(parents=True, exist_ok=True)
        with args.csv.open("w", encoding="utf-8-sig", newline="") as f:
            writer = csv.writer(f)
            writer.writerow(COLUMNS)
            writer.writerows(table)
    print(f"S3: {p[3][-1]} + {k[3][-1]} source files, {len(table)} distinct category/name pairs")


if __name__ == "__main__":
    main()
