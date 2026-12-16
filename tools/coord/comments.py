import os
import re
import subprocess


def source_paths(*args):
    names = subprocess.check_output(["git", *args, "-z", "--", "src", "include"])
    return set(os.fsdecode(names).split("\0")) - {""}


files = source_paths("diff", "HEAD", "--name-only") | source_paths("ls-files", "--others", "--exclude-standard")
MARK = re.compile(r"^\s*// (FUNCTION|TEMPLATE|SYNTHETIC|LIBRARY|GLOBAL|VTABLE|STRING|SYMBOL)|^\s*// [?_]")
def runs(text):
    out, cur = [], []
    for i, l in enumerate(text.splitlines()):
        if i < 4: continue
        if l.strip().startswith("//") and not MARK.match(l): cur.append(l.strip()); continue
        if len(cur) >= 3: out.append(tuple(cur))
        cur = []
    if len(cur) >= 3: out.append(tuple(cur))
    return out
for f in sorted(files):
    try: new = open(f).read()
    except FileNotFoundError: continue
    old = subprocess.run(["git", "show", f"HEAD:{f}"], capture_output=True, text=True).stdout
    o = set(runs(old))
    for r in runs(new):
        if r not in o: print(f, "|", " / ".join(r)[:300])
