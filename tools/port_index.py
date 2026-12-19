"""Incremental, local-only evidence index for the engine and its extensions."""
from __future__ import annotations

import argparse
import hashlib
import importlib.metadata
import json
from pathlib import Path
import re
import sqlite3
import subprocess
import time
from contextlib import closing

from tree_sitter import Language, Parser, Query, QueryCursor
import tree_sitter_cpp
import api_index

ROOT = Path(__file__).resolve().parents[1]
STORE = ROOT / ".porting"
CPP = (".cpp", ".cc", ".c", ".h", ".hpp", ".inl", ".inc", ".cxx", ".hh")
DOCS = {"K": ("Telescope-x64/PORTING-CHECKLIST.md", "Kaleidoscope_说明书.md",
              "Telescope-x64/PHOBOS-DEPENDENCIES.md"),
        "P": ("PORTING-CHECKLIST.md",)}
PREFIXES = {"H": ("src/", "include/", "modern/"),
            "K": ("src/", "Telescope-x64/src/", "Telescope-x64/sdk/", "Telescope-x64/tests/"),
            "P": ("src/", "sdk/", "tests/"), "Mix": ("src/",)}
SCHEMA = """
create table if not exists meta(key text primary key,value text);
create table if not exists repo(code text primary key,revision text,branch text);
create table if not exists file(id integer primary key,repo text,path text,layer text,
    digest text,encoding text,parse_errors integer,unique(repo,path));
create table if not exists fact(fid integer references file on delete cascade,
    line integer,kind text,name text,owner text);
create index if not exists fact_file on fact(fid);
create index if not exists fact_name on fact(name collate nocase,kind);
create index if not exists fact_owner on fact(owner,kind);
create view if not exists evidence as
    select repo,path,layer,line,kind,name,owner from fact join file on file.id=fact.fid;
create table if not exists run(id integer primary key,stamp text default current_timestamp,
    revisions text,changed integer,removed integer,manifest text);
create table if not exists change(run integer,repo text,path text,old_digest text,new_digest text);
create table if not exists service(id text,version integer,role text,topic text,
    tables_json text,sites_json text,primary key(id,version));
create table if not exists api(scope text,kind text,name text,signature text,path text,
    line integer,services_json text);
"""
LANG = Language(tree_sitter_cpp.language())
QUERY = Query(LANG, """
(function_definition) @def
(call_expression function: (_) @call)
(field_expression field: (field_identifier) @field)
(string_literal (string_content) @string)
(preproc_include path: (_) @include)
""")
PARSER = Parser(LANG)
HOOK = re.compile(rb"(?m)^[ \t]*(?:DEFINE_HOOK(?:_AGAIN)?|DEFINE_JUMP|DEFINE_FUNCTION_JUMP)"
                  rb"\s*\(\s*(?:[A-Za-z_]\w*\s*,\s*)?(0[xX][\da-fA-F]+)\s*,\s*([\w:]+)")
TOKEN = re.compile(r"[a-zA-Z_$][\w$.:@%\-]{0,126}\Z")
VERSION = "cpp-1/" + "/".join(importlib.metadata.version(n) for n in ("tree-sitter","tree-sitter-cpp"))


def digest(data):
    return hashlib.sha256(data).hexdigest()


def git(root, *args):
    return subprocess.check_output(["git", "-C", str(root), *args]).decode("utf-8").strip("\n\0")


def decode(raw):
    for enc in ("utf-8-sig", "gb18030", "latin1"):
        try:
            return raw.decode(enc), enc
        except UnicodeDecodeError:
            pass


def files(root, code):
    # Include new, uncommitted code. Do not traverse ignored build trees, data or private copies.
    if Path(git(root, "rev-parse", "--show-toplevel")).resolve() != root.resolve():
        raise ValueError(f"{code}: expected a git root")
    tracked = git(root, "ls-files", "--cached", "--others", "--exclude-standard", "-z")
    for path in sorted(set(tracked.split("\0"))):
        if path in DOCS.get(code, ()):
            layer = "doc"
        elif path.startswith(PREFIXES[code]) and path.lower().endswith(CPP):
            if code == "Mix" or (code == "K" and path.startswith("src/")):
                layer = "legacy"
            elif "/tests/" in "/"+path or (code == "H" and "_check" in Path(path).stem):
                layer = "test"
            elif "/sdk/" in "/"+path:
                layer = "sdk"
            else:
                layer = "host" if code == "H" else "native"
        else:
            continue
        f = root / path
        if f.is_file() and not f.is_symlink() and f.resolve().is_relative_to(root.resolve()):
            yield path, layer, f


def func_name(n):
    while n is not None:
        if n.type == "qualified_identifier":
            return n.text.decode("utf8", "replace")[:180]
        if n.type in ("identifier", "field_identifier", "destructor_name", "operator_name"):
            return n.text.decode("utf8", "replace")
        n = n.child_by_field_name("declarator") or n.child_by_field_name("name")
    return ""


def parse_cpp(text):
    data = text.encode()
    root = PARSER.parse(data).root_node
    captures = QueryCursor(QUERY).captures(root)
    results, spans = [], []
    for n in captures.get("def", []):
        name = func_name(n)
        if name:
            spans.append((n.start_byte, n.end_byte, name))
            results.append((n.start_point.row+1, "def", name, ""))
    for m in HOOK.finditer(data):
        n = root.descendant_for_byte_range(m.start(), m.start()+1)
        if n.type == "comment":
            continue
        name = m[2].decode()
        results.append((n.start_point.row+1, "hook", name, m[1].decode()))
        # The preprocessor often leaves a free compound statement in the C++ tree.
        brace = data.find(b"{", m.end(), m.end()+256)
        if brace >= 0:
            block = root.descendant_for_byte_range(brace, brace+1).parent
            if block and block.type == "compound_statement":
                spans.append((brace, block.end_byte, name))
    spans.sort()
    for kind in ("call", "field", "string", "include"):
        pos, active = 0, []
        for n in sorted(captures.get(kind, []), key=lambda x: x.start_byte):
            start = n.start_byte
            while pos < len(spans) and spans[pos][0] <= start:
                active.append(spans[pos])
                pos += 1
            while active and active[-1][1] <= start:
                active.pop()
            owner = active[-1][2] if active else ""
            tag = kind
            if kind == "call":
                if n.type == "field_expression":
                    n = n.child_by_field_name("field")
                name = func_name(n)
                if not name or name.startswith("DEFINE_HOOK"):
                    continue
            elif kind == "field":
                field = n.parent
                parent = field.parent
                if parent and parent.type == "call_expression" and parent.child_by_field_name("function") == field:
                    continue
                if parent and parent.type == "assignment_expression" and parent.child_by_field_name("left") == field:
                    op = parent.child_by_field_name("operator")
                    tag = "write" if op and op.text == b"=" else "update"
                elif parent and parent.type == "update_expression":
                    tag = "update"
                else:
                    tag = "read"
                name = n.text.decode("utf8","replace")
            else:
                if n.end_byte-start > 180:
                    continue
                name = n.text.decode("utf8","replace").strip('<>"')
                if kind == "string":
                    if not TOKEN.fullmatch(name):
                        continue
                    call = n.parent.parent
                    if call and call.type == "argument_list" and call.parent.type == "call_expression":
                        fn = call.parent.child_by_field_name("function")
                        if fn and re.search(rb"(?i)read|get_|parse|text|flag|number|integer|list|entry|key|ini",fn.text):
                            tag = "key"
            results.append((n.start_point.row+1, tag, name, owner))
    return sorted(set(results)), int(root.has_error)


def setup(db):
    db.execute("pragma foreign_keys=ON")
    version = db.execute("pragma user_version").fetchone()[0]
    if version not in (0, 1):
        raise ValueError(f"Unexpected database schema {version}")
    db.executescript(SCHEMA)
    db.execute("pragma user_version=1")


def meta(db, key):
    row = db.execute("select value from meta where key=?", (key,)).fetchone()
    return row[0] if row else None


def scan(db, roots, rebuild=False):
    current = {(r,p):(i,h) for i,r,p,h in db.execute("select id,repo,path,digest from file")}
    manifest, changes, counts = [], [], {}
    rebuild = rebuild or meta(db,"parser") != VERSION
    revisions = {}
    db.execute("delete from repo")
    for code, root in roots.items():
        revisions[code] = git(root,"rev-parse","HEAD")
        db.execute("insert into repo values(?,?,?)",(code,revisions[code],git(root,"branch","--show-current")))
        count = parsed = 0
        for path, layer, f in files(root, code):
            count += 1
            raw = f.read_bytes()
            h = digest(raw)
            manifest.append((code,path,h))
            fid, old = current.pop((code,path), (None,None))
            if h == old and not rebuild:
                continue
            text, enc = decode(raw)
            facts, errors = ([],0) if layer == "doc" else parse_cpp(text)
            if fid:
                db.execute("delete from file where id=?", (fid,))
            row = db.execute("insert into file(repo,path,layer,digest,encoding,parse_errors) values(?,?,?,?,?,?)",
                             (code,path,layer,h,enc,errors))
            db.executemany("insert into fact values(?,?,?,?,?)", ((row.lastrowid,*x) for x in facts))
            changes.append((code,path,old,h))
            parsed += 1
        if not count:
            raise ValueError(f"{code}: no input files")
        counts[code] = (count,parsed)
        print(code, count, "files,", parsed, "indexed", flush=True)
    for (code,path),(fid,h) in current.items():
        db.execute("delete from file where id=?", (fid,))
        changes.append((code,path,h,None))
    fingerprint = digest(json.dumps(sorted(manifest)).encode())
    run = db.execute("insert into run(revisions,changed,removed,manifest) values(?,?,?,?)",
                     (json.dumps(revisions),len(changes)-len(current),len(current),fingerprint)).lastrowid
    db.executemany("insert into change values(?,?,?,?,?)", ((run,*x) for x in changes))
    db.execute("insert or replace into meta values('parser',?)",(VERSION,))
    return counts, changes


def index_api(db, changes):
    version = digest(Path(api_index.__file__).read_bytes())
    if meta(db,"api") == version and not any(row[0]=="H" for row in changes):
        return
    paths = [row[0] for row in db.execute("select path from file where repo='H'")]
    entries, services, _ = api_index.collect(paths)
    db.execute("delete from service")
    db.execute("delete from api")
    db.executemany("insert into service values(?,?,?,?,?,?)",
        ((v["id"],v["version"],v["role"],v["topic"],json.dumps(v["tables"]),json.dumps(v["sites"]))
         for v in services.values()))
    db.executemany("insert into api values(?,?,?,?,?,?,?)",
        ((e.scope,e.kind,e.name,e.signature,e.path,e.line,json.dumps(e.services)) for e in entries))
    db.execute("insert or replace into meta values('api',?)",(version,))



def rows(db,query,*args):
    return db.execute(query,args).fetchall()


def service_detail(db, name):
    record = {}
    for v,role,topic,tables,sites in rows(db,"select version,role,topic,tables_json,sites_json from service where id=? order by version",name):
        label = f"{name} ABI {v}"
        record[label] = dict(direction=role,topic=topic,tables=json.loads(tables),host=json.loads(sites),
            references=rows(db,"select repo,path,line from usage where service=? order by repo,path,line",name),
            members=rows(db,"""select name,signature,path,line from api where kind='表成员'
                and exists(select 1 from json_each(services_json) where value=?) order by name""",label))
    return record


def feature_detail(db, number):
    info = db.execute("select title,status,path,line,detail,signature from feature where id=?",(number,)).fetchone()
    if not info:
        raise ValueError("unknown ID: "+number)
    title,status,path,line,detail,sig = info
    from port_catalog import DOMAIN
    direction = db.execute("select domain from route where feature=?",(number,)).fetchone()
    return dict(id=number,title=title,status=status,checklist=f"{path}#L{line}",detail=detail,
        links=rows(db,"select repo,path,line,reason from link where feature=? order by repo,path,line",number),
        groups=rows(db,"""select c.id,c.title,c.action,c.verify,group_concat(distinct r.service)
            from member m join capability c on c.id=m.cap left join reuse r on r.cap=c.id
            where m.feature=? group by c.id order by c.id""",number),
        anchors=rows(db,"select a.cap,path,line,name from anchor a join member m on m.cap=a.cap where m.feature=? order by a.cap,path,line",number),
        peers=rows(db,"""select distinct a.group_id,b.feature,t.status from cross_ref a join cross_ref b
            on a.group_id=b.group_id join feature t on t.id=b.feature where a.feature=? and
            t.repo<>(select repo from feature where id=?) order by 1,2""",number,number),
        tags=rows(db,"select key,line from tag where feature=? order by line,key",number),
        hits=rows(db,"""select key,repo,path,line,owner from tag_match where feature=? and layer in
            ('legacy','host','native') order by case layer when 'native' then 0 when 'host' then 1 else 2 end,
            kind,key,path,line limit 35""",number),
        title_hint=DOMAIN[direction[0]] if direction else None,
        shared_keys=rows(db,"select name,k,p from shared_key where k=? or p=?",number,number),
        notes=rows(db,"select stamp,note,signature=? as same_checklist from review where feature=? order by id",sig,number))


def render(db,out):
    from collections import defaultdict
    from port_catalog import DOMAIN
    import csv
    run, stamp, revisions, changed, removed, manifest = rows(db,"select * from run order by id desc limit 1")[0]
    def count(sql): return db.execute(sql).fetchone()[0]
    def group(sql):
        data = defaultdict(list)
        for key,val in db.execute(sql):
            data[key].append(val)
        return data
    groups = group("select cap,feature from member join todo on feature=id order by cap,feature")
    candidates = group("select feature,cap from member order by cap")
    refs = group("select feature,group_id from cross_ref order by group_id")
    services = group("select cap,service from reuse order by cap,service")
    anchors = group("""select cap,path||'#'||name||' L'||coalesce(line,'待复查')
                       from anchor order by cap,path,name""")
    tags = group("select feature,key from tag order by feature,key")
    matches = {}
    for fid,layer,n in db.execute("""select feature,layer,count(distinct key) from tag_match
        where layer in ('legacy','native','host') group by feature,layer"""):
        matches[fid,layer] = n
    links = dict(db.execute("select feature,count(*) from link where reason='旧版引用' group by feature"))
    todo = rows(db,"""select t.id,repo,status,title,path,line,batch,detail,domain,source from todo t
        left join route r on t.id=r.feature order by repo,line""")
    target = out/"backlog.tsv"
    with target.with_suffix(".tmp").open("w",encoding="utf-8-sig",newline="") as f:
        writer = csv.writer(f, delimiter="\t",lineterminator="\n")
        writer.writerow(("编号","仓库","状态","标题","批次","操作分组","旧联动表","初筛方向","分流来源",
                         "文档键候选","旧版同名","当前扩展同名","引擎同名","旧版源码引用","清单定位","说明"))
        for fid,repo,status,title,path,line,batch,detail,domain,source in todo:
            values = (fid,repo,status,title,batch," ".join(candidates[fid])," ".join(refs[fid]),
                      DOMAIN.get(domain,("待核实",))[0],source or "",len(tags[fid]),
                      *(matches.get((fid,k),0) for k in ("legacy","native","host")),
                      links.get(fid,0),f"{path}#L{line}",detail)
            writer.writerow(["'"+v if isinstance(v,str) and v.startswith(("=","+","-","@")) else v for v in values])
    target.with_suffix(".tmp").replace(target)
    lines = ["# 两个扩展的公共 API 初筛","",
             f"扫描 {run} · {stamp} UTC · 工作区内容摘要 {manifest[:16]}",
             "","版本取自本机工作区，包含未提交和未忽略的新源码。报告不修改移植状态。","",
             "| 来源 | HEAD | 输入文件 | 有语法恢复标记的文件 |","|---|---|---:|---:|"]
    for r,sha,n,errors in db.execute("""select code,revision,count(*),sum(parse_errors)
            from file join repo on repo=code group by code order by code"""):
        lines.append(f"| {r} | {sha[:10]} | {n} | {errors} |")
    lines.extend(["","H 为引擎，K 为万花镜，P 为 Phobos x64，Mix 为可选旧版参照。"
        "宏和条件编译可触发语法恢复，提取结果仅作定位。","",
        "| 仓库 | 清单状态 | 条目 |","|---|---|---:|"])
    for r,state,n in db.execute("select repo,status,count(*) from feature group by repo,status order by 1,2"):
        lines.append(f"| {r} | {state} | {n} |")
    lines.extend(["",f"共 {len(todo)} 项部分接入或待接入。"
        f"{sum(bool(candidates[x[0]]) for x in todo)} 项命中具体操作或区分规则，"
        f"{sum(not candidates[x[0]] for x in todo)} 项仍需按模块核实。"
        f"旧联动表按两边当前未完成状态过滤后保留 {count('select count(distinct group_id) from open_cross')} 组。",
        "",f"引擎有 {count('select count(*) from service')} 组服务与 ABI 版本，"
        f"{count('select count(distinct service) from usage')} 个服务 ID 在当前扩展实现中有字面或宏引用。"
        "引用不保证发布成功，未命中也可能是动态注册。","",
        "## 按操作查重","",
        "下表按已审阅的规则聚合当前待办，一项可关联多组。提议的动作需要进一步核实，不能用组数推算新增函数数量。"
        "表中的服务为优先核对对象，详见 [服务与使用位置](services.md)。"
        "源码锚点在引擎 modern/game/extensions 下，若缺失则需重新审查。",""])
    known = {x[0] for x in db.execute("select id from service")}
    for action, in db.execute("""select action from capability group by action
            order by instr('GERD',substr(min(id),1,1))"""):
        group_rows = [x for x in rows(db,"select id,title,verify from capability where action=? order by id",action) if groups[x[0]]]
        lines.extend([f"### {action}（{len(group_rows)} 组）","",
                      "| 编号和操作 | 待办 | 先查接口及宿主位置 | 需核实 |","|---|---|---|---|"])
        for cap,title,verify in group_rows:
            sites = [x if x in known else x+"（未检出）" for x in services[cap]]
            sites.extend(x.replace(api_index.EXT,"") for x in anchors[cap])
            lines.append(f"| {cap} {title} | {'、'.join(groups[cap])} | {'<br>'.join(sites)} | {verify} |")
        lines.append("")
    lines.extend(["## 尚未归入具体操作的条目","",
                  "仅按短标题推荐检索方向，未据此认定接口缺失。逐项清单、键名命中数量和行号见 [backlog.tsv](backlog.tsv)。","",
                  "| 方向 | 数量 | 可先核对的服务 |","|---|---:|---|"])
    for code,n in rows(db,"""select domain,count(*) from todo t left join route r on t.id=r.feature
            where not exists(select 1 from member where feature=t.id) group by domain order by 2 desc,1"""):
        title, hints = DOMAIN.get(code,("待核实",""))
        lines.append(f"| {title} | {n} | {'、'.join(s for s in hints.split() if s in known) or '人工核实'} |")
    lines.extend(["","## 从旧联动表自动筛出的交叉线索","",
                  "同组只表示需要对照，不能断言每对子项存在直接调用。","",
                  "| 旧编号 | 主题 | 万花镜 | Phobos |","|---|---|---|---|"])
    for key,title,k,p in rows(db,"""select group_id,title,group_concat(distinct k),group_concat(distinct p)
            from (select * from open_cross order by group_id,k,p) group by group_id order by group_id"""):
        lines.append(f"| {key} | {title} | {k} | {p} |")
    lines.extend(["","## 根据 INI 同名键自动发现的交集","",
        "只比较已提取的键或文档标识符。拼接键可能漏报，类似 Duration 的通用名不能认定为同一机制。","",
        "| 键名 | 万花镜 | Phobos |","|---|---|---|"])
    for key,k,p in rows(db,"select name,group_concat(distinct k),group_concat(distinct p) from shared_key group by name order by name"):
        lines.append(f"| {key} | {k} | {p} |")
    lines.extend(["","## 人工复核记录",""])
    for fid,note,same in rows(db,"""select r.feature,r.note,r.signature=f.signature from review r
            left join feature f on f.id=r.feature order by r.id"""):
        lines.append(f"- {fid} {'清单未变' if same else '清单有变或已移除'}　{note}")
    lines.extend(["","若代码变化但清单未变，请另查变更记录。完整查询说明见引擎 tools/PORT-INDEX.md。",""])
    write_report(out/"report.md",lines)
    lines = ["# 服务、方向及定位","","方向以宿主为准，扩展引用为候选命中，可能只是查询。",""]
    for name,ver,role,topic,tables,sites in rows(db,"select * from service order by id,version"):
        lines.append(f"## {name} ABI {ver} · {topic}")
        lines.extend(["",role+"　"+"、".join(json.loads(tables)),""])
        for site in json.loads(sites):
            lines.append("- H "+site)
        for repo,path,line in rows(db,"select repo,path,line from usage where service=? order by repo,path,line",name):
            lines.append(f"- {repo} {path}#L{line}")
        lines.append("")
    write_report(out/"services.md",lines)


def write_report(path,lines):
    tmp = path.with_suffix(".tmp")
    tmp.write_text("\n".join(lines)+"\n",encoding="utf8")
    tmp.replace(path)

def refresh(db,roots,rebuild):
    import port_catalog
    setup(db)
    db.executescript(port_catalog.SCHEMA)
    with db:
        db.execute("begin immediate")
        previous = dict(db.execute("select code,revision from repo"))
        counts, changes = scan(db,roots,rebuild)
        index_api(db, changes)
        version = digest(Path(port_catalog.__file__).read_bytes())
        current = dict(db.execute("select code,revision from repo"))
        force = changes or previous!=current or meta(db,"catalog")!=version or rebuild
        port_catalog.update_catalog(db,roots,force)
        db.execute("insert or replace into meta values('catalog',?)",(version,))
    return counts


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--store",type=Path,default=STORE)
    sub = ap.add_subparsers(dest="command",required=True)
    sc = sub.add_parser("scan")
    sc.add_argument("--k",type=Path,default=ROOT.parent/"Kaleidoscope")
    sc.add_argument("--p",type=Path,default=ROOT.parent/"Phobos-x64")
    sc.add_argument("--mix",type=Path,help="optional local original Phobos reference")
    sc.add_argument("--no-mix",action="store_true",help="drop previously indexed reference")
    sc.add_argument("--rebuild",action="store_true")
    sub.add_parser("report")
    sub.add_parser("changes")
    sub.add_parser("stats")
    sub.add_parser("show").add_argument("feature")
    sub.add_parser("api").add_argument("service")
    note = sub.add_parser("note")
    note.add_argument("feature")
    note.add_argument("text")
    find = sub.add_parser("find")
    find.add_argument("name")
    find.add_argument("--repo",choices=PREFIXES)
    find.add_argument("--kind",choices=("def","call","hook","include","key","string","read","write","update"))
    find.add_argument("--limit",type=int,default=30)
    args = ap.parse_args()
    start = time.monotonic()
    out = args.store.resolve()
    path = out/"ports.sqlite"
    if args.command!="scan" and not path.exists():
        ap.error("No local database. Run scan first.")
    out.mkdir(parents=True,exist_ok=True)
    def emit(value):
        print(json.dumps(value,ensure_ascii=False,indent=2))
    with closing(sqlite3.connect(path,timeout=30)) as db:
        if args.command=="scan":
            roots = {"H":ROOT,"K":args.k.resolve(),"P":args.p.resolve()}
            if args.mix and args.no_mix:
                ap.error("Use only one of --mix or --no-mix.")
            if args.mix:
                roots["Mix"] = args.mix.resolve()
            elif not args.no_mix and db.execute("pragma user_version").fetchone()[0] and db.execute(
                    "select 1 from repo where code='Mix'").fetchone():
                ap.error("Reference already indexed. Pass --mix PATH or explicitly --no-mix.")
            refresh(db,roots,args.rebuild)
            render(db,out)
            print(f"{time.monotonic()-start:.2f}s including reports")
        elif args.command=="report":
            render(db,out)
        elif args.command=="stats":
            emit(dict(files=rows(db,"select repo,layer,count(*),sum(parse_errors) from file group by repo,layer"),
                facts=rows(db,"select kind,count(*) from fact group by kind"),
                features=rows(db,"select repo,status,count(*) from feature group by repo,status"),
                latest=rows(db,"select * from run order by id desc limit 1")))
        elif args.command=="changes":
            emit(rows(db,"""select repo,path,case when old_digest is null then 'added'
                when new_digest is null then 'removed' else 'changed' end from change
                where run=(select max(id) from run) order by repo,path"""))
        elif args.command=="api":
            result = service_detail(db,args.service)
            if not result:
                ap.error("Service not indexed")
            emit(result)
        elif args.command=="show":
            emit(feature_detail(db,args.feature.upper()))
        elif args.command=="note":
            fid = args.feature.upper()
            with db:
                row = db.execute("insert into review(feature,signature,note) select id,signature,? from feature where id=?",
                                 (args.text,fid))
                if row.rowcount!=1:
                    ap.error("Unknown feature")
            render(db,out)
        elif args.command=="find":
            emit(rows(db,"""select repo,path,line,kind,name,owner from evidence
                where name=? collate nocase and (? is null or repo=?) and (? is null or kind=?)
                order by repo,path,line,kind limit ?""",args.name,args.repo,args.repo,args.kind,args.kind,
                min(500,max(1,args.limit))))


if __name__=="__main__":
    main()
