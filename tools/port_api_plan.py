"""Validate the reviewed migration plan against the local port_index snapshot."""
import argparse
import csv
import re
import sqlite3
from urllib.parse import unquote
from collections import defaultdict, Counter
from pathlib import Path

HERE = Path(__file__).resolve().parent
KINDS = dict(N="新服务成员", E="表尾成员", F="既有契约补字段或取值", R="复用", H="原生内部")
BATCHES = ("battle", "unit", "ops", "display")


def check(ok, msg):
    if not ok:
        raise ValueError(msg)


def drafts(folder, routes, caps):
    """Optional, offline audit trail. Never execute model output."""
    seen = set()
    for batch in (*BATCHES, "base"):
        expected = caps if batch == "base" else routes
        request = (folder / (batch + ".txt")).read_text(encoding="utf-8-sig")
        pattern = r"^([GERD][0-9]{2}) " if batch == "base" else r"^([A-Z][0-9]{3}) "
        requested = set(re.findall(pattern, request, re.M))
        raw = (folder / (batch + ".out")).read_text(encoding="utf-8-sig")
        found = set()
        for line, row in enumerate(raw.splitlines(), 1):
            if not row.strip():
                continue
            fields = [v.strip() for v in row.strip().strip("|").split("|")]
            correction = ""
            if batch == "base":
                key, kind, service, prior, reason = fields
                refs, name = [key], key
            else:
                if batch == "display" and fields[:4] == ["雷达可见性过滤", "R", "yr.observation.policy", "E07"] and len(fields) == 5:
                    check("F131 雷达隐形阵营 " in request, "F131 title changed")
                    fields.insert(4, "F131")
                    correction = "原行无编号，按输入标题及唯一漏项补 F131"
                name, kind, service, prior, ids, reason = fields
                refs = ids.split()
            check(kind in {"G", "E", "U", "R"} and refs, row)
            for key in refs:
                check(key not in seen and key in expected, f"bad draft ID {key}")
                seen.add(key)
                found.add(key)
                yield key, batch, line, kind, name, service, prior, reason, correction
        check(requested == found, f"{batch} unmatched: {requested ^ found}")
    check(seen == routes | caps, f"uncovered: {(routes | caps) ^ seen}")


def load(db, plan):
    # The phase-two partition includes the historical contracts of paused features.
    from port_catalog import SEPARATE
    keys = ",".join("?" for _ in SEPARATE)
    features = {row["id"]: row for row in db.execute(
        f"select * from todo union all select * from feature where status in ({keys}) order by repo,id",
        SEPARATE)}
    routes = {r[0]: r[1] for r in db.execute("select feature,domain from route")}
    caps = {r[0]: r[1] for r in db.execute("select id,title from capability order by id")}
    original = defaultdict(list)
    for cap, key in db.execute("select cap,feature from member order by cap,feature"):
        original[key].append(cap)
    check(set(routes).isdisjoint(original) and set(routes) | set(original) == set(features), "partition changed")
    available = dict(db.execute("select id,role from service"))
    owners = {}
    existing = defaultdict(list)
    for label, name in db.execute(
            """select j.value,a.name from api a,json_each(a.services_json) j where a.kind='表成员'"""):
        existing[label.split(" ABI ")[0], name.split(".")[-1]].append((label, name))
    actions, mapping, unique = {}, defaultdict(list), set()
    with plan.open(encoding="utf-8-sig") as stream:
        for line, row in enumerate(csv.reader(stream, delimiter="\t", quoting=csv.QUOTE_NONE), 1):
            if not row or row[0].startswith("#"):
                continue
            code, kind, provider, table, op, title, refs, why, *approved = row
            check(len(approved) <= 1, f"bad columns {line}")
            prefix = approved[0] if approved and approved[0] != "-" else ""
            if prefix:
                check(kind in ("N", "E") and re.fullmatch(r"\w+V1", prefix), f"bad ABI {code}")
            check(code not in actions and kind in KINDS and provider in "HKP", f"bad row {line}")
            if kind in ("N", "E", "F", "R") and table != "-":
                check((table in available) == (kind != "N" or bool(prefix)), f"check service {table}")
                check(owners.setdefault(table, provider) == provider, f"multiple publishers: {table}")
                if table in available:
                    check((provider == "H") == (available[table] == "宿主发布"), f"wrong direction {table}")
            if kind in ("N", "E"):
                check(table != "-" and re.fullmatch("[a-z][a-z0-9_]*", op), code)
                check((table, op) not in unique, f"duplicate member {table}.{op}")
                if prefix:
                    check(existing[table, op] == [(table + " ABI 1", prefix + "." + op)],
                          f"rescan or check changed ABI {table}.{op}")
                else:
                    check((table, op) not in existing, f"duplicate member {table}.{op}")
                unique.add((table, op))
            actions[code] = (kind, provider, table, op, title, why)
            check(refs.split(), f"empty {code}")
            for key in refs.split():
                check(code not in mapping[key], f"duplicate {key} {code}")
                mapping[key].append(code)
    check(set(features) == set(mapping), f"reconcile checklist IDs: {sorted(set(features) ^ set(mapping))}")
    return features, routes, caps, original, actions, mapping



def links(caps, actions, original, mapping, mix):
    old, widgets = {}, {}
    with (HERE / "port_api_links.tsv").open(encoding="utf-8") as src:
        for row in csv.reader(src, delimiter="\t"):
            if not row or row[0].startswith("#"):
                continue
            key, items, reason = row
            if key.startswith("W"):
                check(key in mapping["X143"] and key not in widgets, key)
                widgets[key] = items.split()
            else:
                check(key in caps and key not in old, key)
                related = {code for fid in original if key in original[fid] for code in mapping[fid]}
                check(set(items.split()) <= related, f"{key} invalid operations {set(items.split()) - related}")
                old[key] = (items, reason)
    check(old.keys() == {k for k in caps if k[0] in "GE"}, "old groups changed")
    check(set(widgets) == set(mapping["X143"]), "widget actions changed")
    verify_widgets(widgets, mix)
    return old, widgets


def verify_widgets(widgets, mix):
    flat = [name for names in widgets.values() for name in names]
    check(len(flat) == len(set(flat)) == 51, "UI exports missing or repeated")
    if mix:
        text = (mix / "src/Interop/UIExt/UIExtApi.h").read_text(encoding="utf-8-sig")
        names = re.findall(r"^DEFINE_EXPORT\(\w+,\s*UIExt_(\w+)", text, re.M)
        check(sorted(flat) == sorted(names), "legacy UI exports changed")



def document_links(db, routes, features, phobos, mix):
    """Use the pinned checklist links, not a fuzzy document search."""
    if not mix:
        if db.execute("select 1 from sqlite_master where name='phase2_doc'").fetchone():
            return {k: (path, line, text) for k, path, line, text in db.execute("select * from phase2_doc")}
        return {}
    revision = db.execute("select revision from repo where code='Mix'").fetchone()
    check(revision, "scan with --mix before checking documentation")
    base = mix.resolve()
    root = "https://github.com/wenrui1245/Phobos-Recloud/blob/" + revision[0] + "/"
    lines = (phobos / "PORTING-CHECKLIST.md").read_text(encoding="utf-8-sig").splitlines()
    cache, docs = {}, {}
    for fid in sorted(routes):
        line = lines[features[fid]["line"] - 1]
        m = re.search(re.escape(f"[{fid}]({root}") + r"([^#)]+)#L(\d+)\)", line)
        check(m, f"{fid} requires matching Mix and checklist revisions")
        path, number = (base / unquote(m[1])).resolve(), int(m[2])
        check(path.is_relative_to(base) and path.suffix == ".md", f"bad path {fid}")
        if path not in cache:
            cache[path] = path.read_text(encoding="utf-8-sig").splitlines()
        check(0 < number <= len(cache[path]) and cache[path][number-1].strip(), f"empty reference {fid}")
        docs[fid] = (path.relative_to(base).as_posix(), number, cache[path][number-1].strip()[:160])
    return docs

def save(db, actions, mapping, features, old, widgets, raw, docs):
    # Keep this transaction separate from the scanner and its human review notes.
    tables = {
        "phase2_action": ("code primary key, kind, provider, service, member, title, reason",
                          [(k, *v) for k, v in actions.items()]),
        "phase2_feature": ("feature, code, signature, primary key(feature,code)",
                           [(f, c, features[f]["signature"]) for f in mapping for c in mapping[f]]),
        "phase2_prior": ("cap, code, reason, primary key(cap,code)",
                         [(k, c, why) for k, (codes, why) in old.items() for c in codes.split()]),
        "phase2_ui": ("legacy primary key, code", [("UIExt_" + n, k) for k in widgets for n in widgets[k]]),
    }
    if docs:
        tables["phase2_doc"] = ("feature primary key, path, line, heading", [(f, *v) for f, v in docs.items()])
    if raw:
        tables["phase2_sol"] = ("id primary key, batch, line, kind, title, service, prior, reason, correction", raw)
    for name, (schema, rows) in tables.items():
        db.execute(f"create table if not exists {name} ({schema})")
        db.execute(f"delete from {name}")
        if not rows:
            continue
        binds = ",".join("?" for _ in rows[0])
        db.executemany(f"insert into {name} values ({binds})", rows)


def run(db, args):
    features, routes, caps, original, actions, mapping = load(db, args.plan)
    old, widgets = links(caps, actions, original, mapping, args.mix)
    raw = list(drafts(args.sol, set(routes), set(caps))) if args.sol else []
    if db.execute("select 1 from sqlite_master where name='phase2_feature'").fetchone():
        drift = {fid for fid, sig in db.execute("select distinct feature, signature from phase2_feature")
                 if fid in features and features[fid]["signature"] != sig}
        check(not drift or args.reviewed, f"check changed features before --reviewed: {sorted(drift)}")
    docs = document_links(db, routes, features, args.p, args.mix)
    check(not docs or docs.keys() == routes.keys(), "stale documentation links")
    save(db, actions, mapping, features, old, widgets, raw, docs)
    db.execute("""create view if not exists phase3_declaration as
        select p.code, p.provider, p.service, p.member, a.name, a.path, a.line
        from phase2_action p join api a on a.kind='表成员'
          and substr(a.name,instr(a.name,'.')+1)=p.member
        join json_each(a.services_json) j on j.value=p.service || ' ABI 1'
        where p.kind in ('N','E')""")
    delivered = {r["code"]: r for r in db.execute("select * from phase3_declaration order by code")}
    drafts_by_id = {}
    if db.execute("select 1 from sqlite_master where name='phase2_sol'").fetchone():
        drafts_by_id = {r["id"]: r for r in db.execute("select * from phase2_sol")}
    check(not drafts_by_id or drafts_by_id.keys() == set(routes) | set(caps), "stale Sol batch")
    files = defaultdict(dict)
    for fid, repo, path, line in db.execute("select feature,repo,path,line from link order by repo,path,line"):
        files[fid].setdefault(repo, f"{path}#L{line}")
    sites = dict(db.execute("select id,json_extract(sites_json,'$[0]') from service"))
    tags = Counter(r[0] for r in db.execute("select feature from tag_match"))
    rows = [["编号", "项目", "标题", "状态", "原候选或分区", "评审归类", "全部方案号", "涉及新增成员",
             "验收依据与边界", "清单", "旧版定位之一", "同名命中数", "Sol初判", "初判操作", "初判服务", "校正", "旧版文档", "原文定位"]]
    summary, refs = Counter(), defaultdict(list)
    for key, f in features.items():
        codes = mapping[key]
        for code in codes:
            refs[code].append(key)
        kinds = {actions[c][0] for c in codes}
        outcome = "需成员" if kinds & {"N", "E"} else ("只补数据" if "F" in kinds else "复用或原生")
        summary[("新批" if key in routes else "前批", outcome)] += 1
        initial = drafts_by_id.get(key, {})
        members = [actions[c][2] + "." + actions[c][3] for c in codes if actions[c][0] in ("N", "E")]
        rows.append([key, f["repo"], f["title"], f["status"], routes.get(key) or " ".join(original[key]),
                     outcome, " ".join(codes), " ".join(members),
                     " / ".join(c + " " + actions[c][-1] for c in codes),
                     f'{f["path"]}#L{f["line"]}', files[key].get("Mix", ""), tags[key],
                     *(initial[k] if initial else "" for k in ("kind", "title", "service", "correction")),
                     f"{docs[key][0]}#L{docs[key][1]}" if key in docs else "", docs[key][2] if key in docs else ""])
    old_set = {k for k in original if any(x in old for x in original[k])}
    header = ["# 两个扩展的公共接口方案", "",
              "保留第二阶段设计口径。暂无法实现、加密包暂缓和地形专项仅保留既有接口归属，不进入常规待办。公开声明与玩法完成度分别跟踪。",
              "按服务表中的一个函数指针计一个入口。新增表与已有表尾都增加成员，不重复计算现有成员、参数、枚举、数据结构或委托签名。",
              "H 是宿主，K 是万花镜，P 是 Phobos。发布方提供表，另两方不能冒名发布同一服务。", "",
              "## 去重结果", "",
              "|范围|新服务表|表内成员|扩展已有表|追加成员|入口合计|",
              "|---|---:|---:|---:|---:|---:|"]
    def counts(label, codes):
        part = [actions[c] for c in set(codes)]
        new, extra = ([a[2] for a in part if a[0] == kind] for kind in ("N", "E"))
        header.append(f"|{label}|{len(set(new))}|{len(new)}|{len(set(extra))}|{len(extra)}|{len(new)+len(extra)}|")
    counts("整体", actions)
    counts("不含 X143", set(actions) - set(widgets))
    counts("仅 X143", widgets)
    for p in "HKP":
        counts("由 " + p + " 发布", [c for c in actions if actions[c][1] == p])
    first = {c for fid in old_set for c in mapping[fid]}
    rest = {c for fid in routes for c in mapping[fid]}
    direct = {c for codes, _ in old.values() for c in codes.split()}
    counts("原候选直接对应", direct)
    counts("原候选涉及的完整条目", first)
    counts("本轮条目", rest)
    counts("上述两者共用", first & rest)
    counts("仅其余复用与拆分组带入", set(actions) - first - rest)
    pending = {k for k, a in actions.items() if a[0] in ("N", "E")} - delivered.keys()
    header += ["", f"当前 ABI 已定位 {len(delivered)} 个入口，尚未定位 {len(pending)} 个。",
               "未定位的编号为 " + " ".join(sorted(pending)) + "。" if pending else "全部定位。"]
    changed = {a[2] for a in actions.values() if a[0] in ("E", "F")}
    fields = [a[2] for a in actions.values() if a[0] == "F"]
    header += ["", f"另有 {len(fields)} 组数据补充，涉及 {len(set(fields))} 张已有表。与追加成员的表去重后，共涉及 {len(changed)} 张已有表。旧签名保持不变。",
               f"原 {len(old)} 组候选对应 {len(old_set)} 项，另有 {len(original)-len(old_set)} 项仅在复用或拆分组。后者一并复核。上表各范围有交集。",
               f"总计 {len(features)} 项，明细见 [逐项表](phase2.tsv)。一项可涉及多个操作，按需成员、只补数据、复用或原生依次归入一列。",
               "", "|来源|需成员|只补数据|复用或原生|合计|", "|---|---:|---:|---:|---:|"]
    for group in ("前批", "新批"):
        nums = [summary[group, k] for k in ("需成员", "只补数据", "复用或原生")]
        header.append("|" + group + "|" + "|".join(map(str, [*nums, sum(nums)])) + "|")
    header += ["", "## 旧候选复核", "", "|编号|原操作|相关方案|处理|", "|---|---|---|---|"]
    for cap, (codes, reason) in old.items():
        header.append(f"|{cap}|{caps[cap]}|{codes}|{reason}|")
    header += ["", "## 合并边界", "",
               "- 宿主保留真实对象、模拟提交、随机序和回滚。扩展返回强类型规则或在已有阶段提供决策，原生路径共用一次状态变更。配置按规则装载或类型绑定读取，禁止每帧反查所有配置。",
               "- K 和 P 各自只发布自己的表。P 独立时不能借用 K 的单位、观察、武器或生产策略。X102 的生成通知由宿主在成功点发送至 K 的可选接收端，K 缺席时不改变游戏。",
               "- 追加成员前检查实际前缀、表长和指针，已带尺寸的返回结构也保留旧前缀。旧盾规则与对象快照没有尺寸，分别用 P01 和 B06/B07 处理。B01、B02 是旧组完整条目额外带入的施加与移除动作。",
               "- X143 单列可复用控件库。关窗先撤销事件路由，等在途回调退出再销毁子树。客户端断开只清理自身句柄，禁止跨插件持有内部地址。",
               "- 两个扩展的独立加载、互换顺序、缺服务、截短表、卸载及联机一致性属于实施验收。本次只核对静态映射，不能替代行为测试。"]
    for kind, label in KINDS.items():
        subset = [c for c in actions if actions[c][0] == kind]
        if not subset:
            continue
        header += ["", "## " + label, "", "|编号|发布方|表与成员或原生位置|能力|涉及条目|理由与验证|当前宿主位置之一|",
                   "|---|---|---|---|---|---|---|"]
        for code in subset:
            _, who, svc, op, title, why = actions[code]
            name = (svc + "." if svc != "-" else "") + op
            header.append(f"|{code}|{who}|{name}|{title}|{' '.join(refs[code])}|{why}|{sites.get(svc,'') or ''}|")
    header += ["", "## 第三阶段公开声明", "", "位置取自最近一次本地扫描。服务表声明不代表清单中的玩法都已接入。", "",
               "|编号|发布方|服务|实际成员|引擎头文件|","|---|---|---|---|---|"]
    for code, row in delivered.items():
        header.append(f"|{code}|{row['provider']}|{row['service']}|{row['name']}|{row['path']}#L{row['line']}|")
    header += ["", "## X143 旧接口逐个归并", "",
               "旧源码 src/Interop/UIExt/UIExtApi.h，以下省略 UIExt_ 前缀。仅映射功能，不承诺旧 DLL 二进制兼容。",
               "使用 --mix 时还会逐个校验头文件中的导出名称，离线重建仅校验映射内部一致性。", ""]
    for code, names in widgets.items():
        header.append(f"- {code} {actions[code][3]} ← " + "、".join(names))
    no_source = sorted(k for k in routes if "Mix" not in files[k])
    header += ["", "## 证据范围", "",
               "数据库工作树快照为 " + "、".join(k+" "+v[:10] for k,v in db.execute("select code,revision from repo order by code")) + "，包含本地未提交内容。",
               f"新批 {len(routes)} 项中 {len(routes)-len(no_source)} 项有索引定位的旧版源码。其余 {len(no_source)} 项需结合文档或手工核对，不能把同名命中当作行为验证。",
               "无自动旧版定位的编号为 " + " ".join(no_source) + "。"]
    if docs:
        header += ["", f"已按清单固定的旧版提交定位 {len(docs)} 项，涉及 {len({d[0] for d in docs.values()})} 份本地说明，见逐项表最后两列。文档定位仅证明存在对应说明。"]
    if drafts_by_id:
        tally = Counter(drafts_by_id[k]["kind"] for k in routes)
        header += ["", "历史初判为 " + "、".join(f"{k} {v}" for k,v in sorted(tally.items())) +
                   "。R 为复用，E 为扩展，G 为新增，U 为证据不足。原始建议与评审结果分列。F131 按唯一遗漏和原行标题归回。"]
    return rows, header


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--store", type=Path, default=HERE.parent / ".porting")
    ap.add_argument("--plan", type=Path, default=HERE / "port_api_plan.tsv")
    ap.add_argument("--sol", type=Path, help="optional offline draft directory")
    ap.add_argument("--reviewed", action="store_true", help="accept reviewed checklist signature changes")
    ap.add_argument("--p", type=Path, default=HERE.parent.parent / "Phobos-x64")
    ap.add_argument("--mix", type=Path, help="check legacy UI exports against this snapshot")
    args = ap.parse_args()
    path = args.store / "ports.sqlite"
    if not path.is_file():
        ap.error("Run port_index.py scan first")
    db = sqlite3.connect(path)
    db.row_factory = sqlite3.Row
    try:
        with db:
            db.execute("begin immediate")
            rows, report = run(db, args)
    finally:
        db.close()
    tsv = args.store / "phase2.tsv"
    with tsv.with_suffix(".tsv.tmp").open("w", encoding="utf-8-sig", newline="") as stream:
        csv.writer(stream, delimiter="\t", lineterminator="\n").writerows(rows)
    tsv.with_suffix(".tsv.tmp").replace(tsv)
    md = args.store / "phase2.md"
    md.with_suffix(".md.tmp").write_text("\n".join(report) + "\n", encoding="utf-8")
    md.with_suffix(".md.tmp").replace(md)
    print(f"{len(rows)-1} features -> {md} and {tsv}")


if __name__ == "__main__":
    main()
