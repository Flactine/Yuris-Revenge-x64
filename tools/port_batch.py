"""Trace old inputs, group porting work, preview adapters and verify static evidence."""
from __future__ import annotations

import argparse
from collections import Counter, defaultdict
from contextlib import closing
import csv
import json
from pathlib import Path
import re
import sqlite3

import port_convert
import port_index

HERE = Path(__file__).resolve().parent
ACTIVE = {"待接入", "部分接入"}
PAUSED = {"加密包暂缓", "地形专项", "暂无法实现"}
OTHER = {"主流程已接入", "宿主替代"}
READERS = {"src/rule_views.cpp":"phobos_rule_views.h",
           "src/phase3_rules.cpp":"phase3_rules_api.h"}


def bucket(status):
    if status in ACTIVE:
        return "待补"
    if status in PAUSED:
        return "暂缓"
    if status in OTHER:
        return "回查"
    return "核实"


def read_table(path, n):
    for i, line in enumerate(path.read_text(encoding="utf-8-sig").splitlines(), 1):
        if line and not line.startswith("#"):
            fields = line.split("\t")
            if len(fields) != n:
                raise ValueError(f"{path.name} line {i}: expected {n} columns")
            yield fields


def load_routes(path, host_files, codes):
    """Overrides replace coarse plan defaults. Repeated IDs allow joint review."""
    modules, defaults, direct = {}, defaultdict(set), defaultdict(set)
    for name, files, plans, overrides in read_table(path, 4):
        if name in modules or not files.split():
            raise ValueError(f"Invalid module {name}")
        for file in files.split():
            if file not in host_files:
                raise ValueError(f"{name}: unindexed engine anchor {file}")
        modules[name] = files.split()
        for code in set(plans.split()) - {"-"}:
            if code not in codes:
                raise ValueError(f"Unknown action {code}")
            defaults[code].add(name)
        for feature in set(overrides.split()) - {"-"}:
            direct[feature].add(name)
    return modules, defaults, direct


def routes_for(fid, actions, defaults, direct):
    if fid in direct:
        return sorted(direct[fid])
    return sorted({name for action in actions for name in defaults.get(action, ())})


def load_plan(db):
    plans, service, names = defaultdict(set), {}, {}
    for code, _, _, api, member, label, ids, _, _ in read_table(HERE/"port_api_plan.tsv", 9):
        if code in service:
            raise ValueError("Duplicate action " + code)
        service[code], names[code] = api, f"{api}.{member}"
        for fid in ids.split():
            plans[fid].add(code)
    stale = set()
    if db.execute("select 1 from sqlite_master where name='phase2_feature'").fetchone():
        stale.update(row[0] for row in db.execute(
            "select distinct feature from phase2_feature p join feature f on p.feature=f.id "
            "where p.signature<>f.signature"))
    return plans, service, names, stale


def location(repo, path, line, owner=""):
    return f"{repo}/{path}:{line}" + (f" {owner}" if owner else "")


def join(items):
    return " | ".join(sorted(set(items)))


def legacy_members(line, key):
    m = re.search(r'(\w+)\.Read(?:<[^>]+>)?\([^;]*?"' + re.escape(key) + '"', line, re.I)
    if m:
        return {m[1]}
    m = re.search(r'\b(\w+)\s*=\s*[^;]*?"' + re.escape(key) + '"', line, re.I)
    if m:
        return {m[1]}
    return set()


def method_index(rows):
    index = defaultdict(set)
    for name, path, line in rows:
        m = re.search(r"\b(\w+Class)::(\w+)$", name)
        if m:
            index[m[1].casefold(), m[2].replace("_", "").casefold()].add(
                location("H", path, line, m[0]))
    return index


def host_methods(hooks, index):
    """Use the longest matching class and method prefix at a hook token boundary."""
    hits = set()
    for hook in hooks:
        cls, *parts = hook.rsplit(" ", 1)[-1].casefold().split("_")
        for n in range(len(parts), 0, -1):
            match = index.get((cls, "".join(parts[:n])))
            if match:
                hits.update(match)
                break
    return sorted(hits)


class Evidence:
    def __init__(self, db, roots, keys):
        self.db, self.roots = db, roots
        self.files = {(r,p):(layer,h,enc) for r,p,layer,h,enc in
                      db.execute("select repo,path,layer,digest,encoding from file")}
        self.sources = {}
        self.sites = defaultdict(list)
        self.by_field = defaultdict(list)
        self.tests = defaultdict(set)
        self.host = defaultdict(set)
        self.public = defaultdict(set)
        self.views = defaultdict(set)
        self.calls = defaultdict(set)
        self.methods = defaultdict(set)
        self.references = defaultdict(list)
        self.host_defs = method_index(db.execute(
            "select name,path,line from evidence where layer='host' and kind='def' and path like 'src/%.cpp'"))
        for fid, repo, path, line, reason in db.execute("select * from link order by feature,path,line"):
            if (repo,path) in self.files:
                self.references[fid].append((self.files[repo,path][0], location(repo,path,line)))
        for svc, sites in db.execute("select id,sites_json from service"):
            self.public[svc].update(json.loads(sites))
        valid = defaultdict(set)
        for r,p,layer,i,kind,name,owner in db.execute(
                "select * from evidence where kind in ('key','string') order by repo,path,line,name"):
            key = name.casefold()
            if key not in keys:
                continue
            if layer == "test":
                self.tests[key].add(location(r,p,i,owner))
            elif layer in {"legacy","native","host"}:
                self.sites[r,layer,key].append((p,i,owner,kind))
                if layer == "native" and r == "P":
                    valid[p].add((i,key))
        for path, header in READERS.items():
            if not valid[path]:
                continue
            found = port_convert.bindings(
                "\n".join(self.lines("P", path)),
                "\n".join(self.lines("H","modern/game/extensions/"+header)),
                "\n".join(self.lines("P","sdk/"+header)), path, valid[path])
            for key, matches in found.items():
                self.views[key].update(matches)
        fields = {v.member for group in self.views.values() for v in group}
        needed = set()
        self.original = defaultdict(set)
        for (r,layer,key), hits in self.sites.items():
            if layer != "legacy":
                continue
            for path,line,_,_ in hits:
                for member in legacy_members(self.lines(r,path)[line-1],key):
                    self.original[r,key].add(member)
                    needed.add((r,member))
        # One pass through the indexed member references for both DLLs and the host.
        for r,p,layer,i,kind,name,owner in db.execute(
                "select * from evidence where kind in ('read','write','update','call','hook')"):
            if layer == "host" and name in fields and kind in {"read","update"}:
                self.host[name].add(location(r,p,i,owner))
            if layer == "legacy" and kind in {"read","write","update"} and (r,name) in needed:
                if owner and not re.search(r"Serialize|LoadFrom|ReadINI|SaveTo", owner, re.I):
                    self.by_field[r,name].append((p,i,owner))
            if layer == "legacy" and kind=="hook":
                self.methods[r,name].add(location(r,p,i))
            if layer=="legacy" and kind=="call" and owner:
                self.calls[r,name.split("::")[-1]].add((p,i,owner))

        # Check even macros, comments and unparsed regions before reporting a
        # declaration-only field. Stream one host file at a time.
        self.other_sites = defaultdict(set)
        pending = fields.difference(self.host)
        headers = {"modern/game/extensions/"+h for h in READERS.values()}
        if pending:
            for (repo,path),(layer,_,_) in self.files.items():
                if repo == "H" and layer == "host" and path not in headers:
                    tokens = set(re.findall(r"\b\w+\b", self.source(repo,path)))
                    for field in pending.intersection(tokens):
                        self.other_sites[field].add(path)

    def source(self, repo, path):
        _, expected, encoding = self.files[repo,path]
        raw = (self.roots[repo]/path).read_bytes()
        if port_index.digest(raw) != expected:
            raise ValueError("Stale index, scan again: " + path)
        return raw.decode(encoding)

    def lines(self, repo, path):
        if (repo,path) not in self.sources:
            self.sources[repo,path] = self.source(repo,path).splitlines()
        return self.sources[repo,path]

    def legacy(self, repo, key):
        raw = self.sites[repo,"legacy",key]
        inputs = {(p,i) for p,i,_,_ in raw}
        reads, uses, hooks = set(), set(), set()
        for p,i,owner,kind in raw:
            where = location(repo,p,i,owner)
            reads.add((where,self.lines(repo,p)[i-1]))
        for member in self.original[repo,key]:
            for p,i,owner in self.by_field[repo,member]:
                if (p,i) in inputs:
                    continue
                uses.add(location(repo,p,i,owner))
                if self.methods.get((repo,owner)):
                    hooks.add(location(repo,p,i,owner))
                elif len(self.calls.get((repo,owner.split("::")[-1]),())) <= 12:
                    for cp,ci,caller in self.calls.get((repo,owner.split("::")[-1]),()):
                        if self.methods.get((repo,caller)):
                            hooks.add(location(repo,cp,ci,caller))
        return reads, uses, hooks

    def trace(self, repo, key):
        old = "Mix" if repo=="P" else "K"
        reads, uses, hooks = self.legacy(old,key)
        native = {location(repo,p,i,owner) for p,i,owner,_ in self.sites[repo,"native",key]}
        direct = {location("H",p,i,owner) for p,i,owner,_ in self.sites["H","host",key]}
        views = sorted(self.views[key]) if repo=="P" else []
        host = {where for v in views for where in self.host[v.member]}
        return dict(key=key, old=sorted({loc for loc,_ in reads}), fields=sorted(self.original[old,key]),
                    uses=sorted(uses), hooks=sorted(hooks), mirror=host_methods(hooks,self.host_defs),
                    native=sorted(native),
                    view=[v.record+"."+v.member for v in views], host=sorted(host),
                    extra=sorted({p for v in views for p in self.other_sites[v.member]}),
                    direct=sorted(direct), test=sorted(self.tests[key])), reads



def verify(item):
    keys = item["trace"]
    missing = [t["key"] for t in keys if t["view"] and not t["host"]]
    declaration = [t["key"] for t in keys if t["view"] and not t["host"] and not t["extra"]]
    evidence = {
        "old": any(t["old"] for t in keys) or bool(item["refs"]["legacy"]),
        "native": any(t["native"] for t in keys) or bool(item["refs"]["native"]),
        "api": bool(item["services"]),
        "host": any(t["host"] or t["direct"] for t in keys),
        "test": any(t["test"] for t in keys) or bool(item["refs"]["test"]),
    }
    if item["stale"]:
        reason = "清单签名变化"
    elif not item["modules"]:
        reason = "未定位"
    elif missing:
        reason = "未见字段直读"
    elif evidence["host"]:
        reason = "核对宿主行为"
    elif evidence["native"]:
        reason = "追查扩展回调"
    elif evidence["old"]:
        reason = "核对旧执行点"
    else:
        reason = "补定位证据"
    return dict(reason=reason, gaps=missing, declaration=declaration, **evidence)


def analyze(db, roots):
    plans, service, names, stale = load_plan(db)
    features = db.execute("select id,repo,title,status,path,line,signature,detail from feature order by repo,line").fetchall()
    keys = defaultdict(set)
    for fid, key in db.execute("select feature,key from tag"):
        keys[fid].add(key.casefold())
    ev = Evidence(db,roots,set().union(*keys.values()))
    anchors = {p for (r,p),(layer,_,_) in ev.files.items() if r=="H" and layer=="host"}
    modules, defaults, overrides = load_routes(HERE/"port_modules.tsv", anchors, service)
    items, converted = [], []
    for fid,repo,title,status,path,line,signature,detail in features:
        raw, trace = {}, []
        for key in sorted(keys[fid]):
            entry, raw[key] = ev.trace(repo,key)
            trace.append(entry)
        refs = defaultdict(list)
        for layer, where in ev.references[fid]:
            refs[layer].append(where)
        actions = sorted(plans[fid])
        routes = routes_for(fid,actions,defaults,overrides)
        adapt = []
        if bucket(status)=="待补" and fid not in stale:
            adapt = port_convert.conversions(fid,raw,ev.views)
            converted.extend(adapt)
        sites = {service[c]:sorted(ev.public[service[c]]) for c in actions if ev.public.get(service[c])}
        record = dict(id=fid,repo=repo,title=title,status=status,scope=bucket(status),detail=detail,
                      mirror=sorted({loc for t in trace for loc in t["mirror"]}),
                      routing="编号" if fid in overrides else "方案" if routes else "未定位",
                      source=location(repo,path,line),signature=signature,stale=fid in stale,
                      actions=actions,contracts=[names[c] for c in actions],services=sites,
                      modules=routes,refs=refs,trace=trace,generated=len(adapt))
        record["check"] = verify(record)
        items.append(record)
    return items, modules, converted


def groups(items, modules):
    by_module = defaultdict(list)
    for item in items:
        for name in item["modules"]:
            by_module[name].append(item)
    result = []
    for module, paths in modules.items():
        relevant = by_module[module]
        active = [x for x in relevant if x["scope"]=="待补"]
        review = [x for x in relevant if x["scope"]=="核实"]
        if active or review:
            confirmed = [x["id"] for x in active if any(
                loc.split(":", 1)[0][2:] in paths for loc in x["mirror"])]
            result.append(dict(module=module,paths=paths,
                mirror=confirmed,
                declaration=[x["id"] for x in active if x["check"]["reason"]=="未见字段直读"
                             and x["check"]["declaration"]],
                K=[x["id"] for x in active if x["repo"]=="K"],
                P=[x["id"] for x in active if x["repo"]=="P"],
                gap=[x["id"] for x in active if x["check"]["reason"]=="未见字段直读"],
                review=[x["id"] for x in review],total=len(active)))
    return sorted(result,key=lambda x:(-len(x["declaration"]),-len(x["gap"]),-x["total"],x["module"]))


def safe_text(x):
    # Keep dynamic source text inert when a TSV is opened in a spreadsheet.
    s = str(x).replace("\n"," ").replace("\r"," ").replace("\t"," ")
    return "'" + s if s.lstrip().startswith(("=","+","-","@")) else s


def table(out, filename, headings, rows):
    path = out/filename
    temp = path.with_suffix(".tmp")
    with temp.open("w",encoding="utf-8-sig",newline="") as stream:
        writer = csv.writer(stream, delimiter="\t", lineterminator="\n")
        writer.writerow(headings.split())
        for row in rows:
            writer.writerow([safe_text(c) for c in row])
    temp.replace(path)


def save(path, text):
    tmp = path.with_suffix(path.suffix+".tmp")
    tmp.write_text(text,encoding="utf8")
    tmp.replace(path)


def report(items, grouped, snapshot):
    active = [x for x in items if x["scope"]=="待补"]
    unknown = [x for x in items if x["scope"]=="核实"]
    pending = [x for x in items if x["scope"]=="暂缓"]
    counts = Counter((i["repo"],i["status"]) for i in items)
    active_groups = [x for x in grouped if x["total"]]
    joint = sum(bool(x["K"] and x["P"]) for x in active_groups)
    gaps = sum(i["check"]["reason"]=="未见字段直读" for i in active)
    declaration = {fid for g in active_groups for fid in g["declaration"]}
    focus = [(x,t) for x in active if x["id"] in declaration for t in x["trace"]
             if t["key"] in x["check"]["declaration"] and t["mirror"]]
    focus_groups = {module for x,t in focus for module in x["modules"]}
    categories = defaultdict(list)
    for g in active_groups:
        key = "两边共用" if g["K"] and g["P"] else "仅万花镜" if g["K"] else "仅 Phobos"
        categories[key].append(g["module"])
    totals = Counter(x["repo"] for x in active)
    multi = sum(len(i["modules"])>1 for i in active)
    missing = [i["id"] for i in active if not i["modules"]]
    lines = ["# 万花镜与 Phobos 的引擎模块清单","",snapshot,"",
        f"万花镜 {totals['K']} 条、Phobos {totals['P']} 条，合计 **{len(active)}** 个去重待补条目，落在 **{len(active_groups)}** 个候选模块上。"
        f"其中 **{joint}** 个模块同时涉及两个扩展。{multi} 条跨模块，{len(missing)} 条未归类。",
        "", *[f"- {name}（{len(names)}）　" + "、".join(names) for name,names in sorted(categories.items())],
        "", f"建议先查 **{sum(bool(x['declaration']) for x in active_groups)}** 个模块里的 **{len(declaration)}** 条。"
        "这些条目的部分字段在宿主索引里只出现在两个公开规则头文件内。"
        f"把有同名文本、没有识别到直接读取的也算上，共 **{sum(bool(x['gap']) for x in active_groups)}** 个模块、**{gaps}** 条。"
        "此项检查仅覆盖 Phobos 的两种标量规则读取器，万花镜这一栏为零并不能排除缺口。"
        "间接调用、整表传递、宏、同名字段及其他实现都需复核。",
        "", f"旧 Hook 名称与宿主类及方法匹配到 {sum(bool(x['mirror']) for x in active)} 条待补项，具体位置见逐键证据。"
        f"另有 {len(unknown)} 条待核实，{sum(not i['modules'] for i in unknown)} 条未定位。"
        "待核实、已接主流程、宿主替代和暂缓项均不计入待补总数。",
        "", f"按现有源码职责归并。{sum(x['routing']=='方案' for x in active)} 条按旧方案归类，"
        f"{sum(x['routing']=='编号' for x in active)} 条按功能编号指定。跨模块条目会重复出现。定位文件是人工指定的检查起点。"
        "数量不能解释为必须修改的源文件数或已经证明的缺陷数。没有改动任何条目的完成状态。",
        "", "[逐条核对](verification.tsv) · [模块与编号](modules.tsv) · [逐键证据](trace.tsv) · [转换预览](adapters.tsv)",
        "", "|模块|万花镜|Phobos|仅见声明|未见直读（含仅见声明）|另需核实|优先检查的文件|","|---|---:|---:|---:|---:|---:|---|"]
    for g in grouped:
        lines.append(f"|{g['module']}|{len(g['K'])}|{len(g['P'])}|{len(g['declaration'])}|{len(g['gap'])}|{len(g['review'])}|"
                     + "、".join(f"\x60{p}\x60" for p in g["paths"])+"|")
    lines.extend(["","## 有具体方法可查的字段","",
        f"以下 {len(set(x['id'] for x,t in focus))} 条涉及 {len(focus_groups)} 个模块，同时满足两个条件。字段只见声明，"
        "且同一个键能从旧 Hook 名称匹配到宿主方法。先查这些方法是否有等价实现，以及能否复用现有服务。"
        "方法名匹配可能落在通用调用或同名成员上，仍需核实实际分支。","",
        "|编号|模块|功能|公开字段|宿主方法候选|","|---|---|---|---|---|"])
    for x,t in focus:
        lines.append("|" + "|".join([x["id"],"、".join(x["modules"]),x["title"].replace("|","／"),"、".join(t["view"]),
                                     "<br>".join(t["mirror"])])+"|")
    lines.extend(["","## 范围核对",""]+[f"- {r} {status} {n}" for (r,status),n in sorted(counts.items())])
    if missing:
        lines.append("- 待补未定位 " + " ".join(missing))
    lines.extend(["", "暂缓或另行处理的项目为 " + "、".join(x["id"]+x["title"] for x in pending), "",
        "## 分模块清单",""])
    lookup = {x["id"]:x for x in items}
    for g in grouped:
        lines.extend([f"### {g['module']}",""])
        if g["declaration"]:
            lines.append("优先查看 " + " ".join(g["declaration"]) + "\n")
        for fid in g["K"]+g["P"]:
            x = lookup[fid]
            lines.append(f"- {fid} {x['title']}（{x['status']}，{x['check']['reason']}）")
            if x["status"]=="部分接入" and x["detail"]:
                lines.append("  - 原清单记录　" + x["detail"].replace("\n"," "))
        if g["review"]:
            lines.append("\n另核实 " + " ".join(g["review"]))
        lines.append("")
    return "\n".join(lines)


def export(db, out, items, modules, converted, mode):
    out.mkdir(parents=True,exist_ok=True)
    grouped = groups(items,modules)
    run, fingerprint = db.execute("select id,manifest from run order by id desc limit 1").fetchone()
    revision = "，".join(f"{r} {sha[:8]}" for r,sha in db.execute("select code,revision from repo order by code"))
    snapshot = f"扫描 {run}，{revision}。包含工作区内容，清单摘要 {fingerprint[:12]}。"
    if mode in ("trace","all"):
        save(out/"evidence.json", json.dumps(dict(snapshot=snapshot,items=items), ensure_ascii=False,indent=1)+"\n")
        table(out,"trace.tsv","编号 标签 旧读取 旧字段 旧成员引用 旧Hook候选 同类同方法 扩展位置 公开字段 宿主同名读取 宿主同名键 测试同名键 未见直读时的同名文本",
              ([x["id"],t["key"]]+[join(t[c]) for c in ("old","fields","uses","hooks","mirror","native","view","host","direct","test","extra")]
               for x in items for t in x["trace"]))
    if mode in ("modules","all"):
        table(out,"modules.tsv","模块 待补数 万花镜 Phobos 仅见声明 未见直读 待核实 源码定位 定位文件命中同名方法",
              ([g["module"],g["total"]]+[" ".join(g[c]) for c in ("K","P","declaration","gap","review","paths","mirror")] for g in grouped))
    if mode in ("convert","all"):
        table(out,"adapters.tsv","编号 标签 旧位置 旧表达式 依据 函数 转换候选",(row[:7] for row in converted))
        for repo in ["K","P"]:
            part = [x for x in converted if x[0].startswith("K") == (repo=="K")]
            save(out/(repo+"_preview.h"),port_convert.header(part, repo=="P"))
            save(out/(repo+"_check.cpp"),port_convert.checks(part, repo))
    if mode in ("verify","all"):
        table(out,"verification.tsv","编号 标题 范围 原状态 模块 复核方向 缺直读标签 标签数 旧源码 扩展线索 服务定位 宿主同名 测试线索 转换数 方案 服务成员候选 配套服务位置 清单位置 旧引用 扩展引用 测试引用 分组依据 同类同方法 仅见声明标签 原清单说明",
              ([x["id"],x["title"],x["scope"],x["status"],join(x["modules"]),x["check"]["reason"],
                join(x["check"]["gaps"]),len(x["trace"])] +
               [int(x["check"][k]) for k in ("old","native","api","host","test")] +
               [x["generated"],join(x["actions"]),join(x["contracts"]),join(loc for locs in x["services"].values() for loc in locs),
                x["source"],join(x["refs"]["legacy"]),join(x["refs"]["native"]),join(x["refs"]["test"]),
                x["routing"],join(x["mirror"]),join(x["check"]["declaration"]),x["detail"]]
               for x in items))
    if mode in ("modules","all"):
        save(out/"modules.md",report(items,grouped,snapshot))
    print(snapshot)
    print("待补",Counter(x["check"]["reason"] for x in items if x["scope"]=="待补"))
    print("归类",sum(g["total"]>0 for g in grouped),"优先",sum(bool(g["gap"]) for g in grouped),
          "跨扩展",sum(bool(g["K"] and g["P"]) for g in grouped),"转换",len(converted))


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("mode", choices=["all","trace","modules","convert","verify"])
    p.add_argument("--store",type=Path,default=port_index.STORE)
    p.add_argument("--out",type=Path)
    p.add_argument("--cached",action="store_true",help="reuse a just refreshed local index")
    roots = {"H":port_index.ROOT}
    for name, folder in (("K","Kaleidoscope"),("P","Phobos-x64"),("Mix","Phobos-Mix")):
        p.add_argument("--"+name.lower(),type=Path,default=port_index.ROOT.parent/folder)
    args = p.parse_args()
    roots.update({r:getattr(args,r.lower()).resolve() for r in ["K","P","Mix"]})
    path = args.store/"ports.sqlite"
    if not args.cached:
        args.store.mkdir(parents=True, exist_ok=True)
        with closing(sqlite3.connect(path,timeout=30)) as db:
            port_index.refresh(db,roots,False)
    with closing(sqlite3.connect(path.resolve().as_uri()+"?mode=ro",uri=True)) as db:
        if set(dict(db.execute("select code,revision from repo"))) != set(roots):
            p.error("Expected the engine, both DLLs and Phobos-Mix. Scan again.")
        items, modules, converted = analyze(db,roots)
        export(db,args.out or args.store/"batch",items,modules,converted,args.mode)


if __name__=="__main__":
    main()

