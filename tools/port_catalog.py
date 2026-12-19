"""Checklist ingestion and conservative, repeatable API triage."""
from __future__ import annotations
import hashlib
from pathlib import Path
import re
from urllib.parse import unquote

import api_index

ACTIVE = ("部分接入", "待接入")
# Retain reviewed API relationships without scheduling these entries again.
SEPARATE = ("暂无法实现", "加密包暂缓", "地形专项")
RULES = Path(__file__).with_name("port_rules.tsv")
SCHEMA = """
create table if not exists feature(id text primary key, repo text,title text,status text,
    batch text,path text,line integer,detail text,signature text);
create table if not exists tag(feature text, key text collate nocase,source text,line integer,
    primary key(feature,key));
create index if not exists tag_key on tag(key);
create table if not exists link(feature text,repo text,path text,line integer,reason text,
    primary key(feature,repo,path,line));
create table if not exists cross_ref(group_id text,title text,feature text,line integer,
    primary key(group_id,feature));
create table if not exists usage(service text,repo text,path text,line integer,token text,
    primary key(service,repo,path,line));
create table if not exists capability(id text primary key,title text,action text,verify text);
create table if not exists member(cap text,feature text,primary key(cap,feature));
create table if not exists reuse(cap text,service text,primary key(cap,service));
create table if not exists route(feature text primary key,domain text,source text);
create table if not exists anchor(cap text,path text,name text,line integer);
create table if not exists review(id integer primary key,feature text,signature text,
    note text,stamp text default current_timestamp);
create view if not exists todo as select * from feature where status in ('部分接入','待接入');
create view if not exists tag_match as
    select tag.feature,tag.key,file.repo,file.layer,file.path,fact.line,fact.kind,fact.owner
    from tag join fact on fact.name=tag.key collate nocase join file on file.id=fact.fid
    where fact.kind in ('key','string');
create view if not exists shared_key as
    select a.key as name,a.feature as k,b.feature as p from tag a join tag b on a.key=b.key
    join todo x on x.id=a.feature join todo y on y.id=b.feature where x.repo='K' and y.repo='P';
create view if not exists open_cross as
    select distinct a.group_id,a.title,a.feature as k,b.feature as p from cross_ref a
    join cross_ref b on a.group_id=b.group_id join todo t on t.id=a.feature
    join todo u on u.id=b.feature where t.repo='K' and u.repo='P';
"""
KROW = re.compile(r"^- \[.\] \[(\d+\.\d+) ([^\]]+)\]\([^)]+\)\s*\*\*(.+?)\*\*\s*(.*)")
PROW = re.compile(r"^- \[.\] \[([A-Z]\d+)\]\([^)]+\)\s*\*\*(.+?)\*\*(.*)")
PHEAD = re.compile(r"### (P\d+) (.+?)（(\d+)）")
SECTION = re.compile(r"^### (\d+\.\d+) ")
KEY = re.compile(r"^\s*([A-Za-z][.\w$-]{2,99})\s*=")
INLINE = re.compile(r"`([A-Za-z_$][\w.$-]{2,99})`")
BLOB = re.compile(r"/blob/([0-9a-f]{7,40})/([^#)]+)(?:#L(\d+))?")
CHECK = {"K":"Telescope-x64/PORTING-CHECKLIST.md","P":"PORTING-CHECKLIST.md"}
MANUAL = "Kaleidoscope_说明书.md"
CROSS = "Telescope-x64/PHOBOS-DEPENDENCIES.md"


def k_sections(text):
    sections = {}
    current = None
    for i, line in enumerate(text.splitlines(),1):
        if line.startswith("##"):
            m = SECTION.match(line)
            if m:
                current = "K"+m[1]
                sections[current] = (i,[],{})
            elif line.startswith(("## ","### ")):
                current = None
        if current:
            _, lines, keys = sections[current]
            lines.append(line)
            m = KEY.match(line)
            if m:
                keys.setdefault(m[1],i)
    return sections


def checklist(repo,text):
    batch = status = ""
    for i, line in enumerate(text.splitlines(),1):
        if repo=="P":
            head = PHEAD.match(line)
            if head:
                batch,status,_ = head.groups()
            m = PROW.match(line)
            if not m:
                continue
            number,title,detail = m.groups()
        else:
            m = KROW.match(line)
            if not m:
                continue
            number,title,status,detail = m.groups()
            batch = "K"+number.split(".")[0]
            number = "K"+number
        if status not in (*ACTIVE,*SEPARATE,"主流程已接入","宿主替代","待核实"):
            raise ValueError(f"Unknown status for {number}: {status}")
        clean = re.sub(r"\[([^\]]+)\]\([^)]+\)",r"\1",detail).strip(" ·　")
        yield number,title,status,batch,i,clean,line


def dependencies(text):
    for i,line in enumerate(text.splitlines(),1):
        m = re.search(r'<a id="[abc]\d+"></a>\*\*([ABC]\d+) (.+?)\*\*',line)
        if not m:
            continue
        cells = line.split("|")
        for number in re.findall(r"\d+\.\d+",cells[2]):
            yield m[1],m[2],"K"+number,i
        for number in re.findall(r"[A-Z]\d{3}",cells[3]):
            yield m[1],m[2],number,i


def import_features(db,roots):
    known = {(r,p) for r,p in db.execute("select repo,path from file")}
    mix_sha = dict(db.execute("select code,revision from repo")).get("Mix","")
    sections = k_sections((roots["K"]/MANUAL).read_text("utf-8-sig"))
    for table in ("feature","tag","link","cross_ref"):
        db.execute("delete from "+table)
    for code,path in CHECK.items():
        doc = (roots[code]/path).read_text("utf-8-sig")
        items = list(checklist(code,doc))
        if code=="P":
            for line in doc.splitlines():
                head = PHEAD.match(line)
                if head and head[2]!="同项索引":
                    actual = sum(b==head[1] and s==head[2] for _,_,s,b,*_ in items)
                    if actual!=int(head[3]):
                        raise ValueError(f"{head[1]} {head[2]} expected {head[3]}, got {actual}")
        for fid,title,status,batch,i,detail,line in items:
            tags = {}
            extra = ""
            if code=="K" and fid in sections:
                at,lines,tags = sections[fid]
                extra = "\n".join(lines)
                db.execute("insert into link values(?,?,?,?,?)",(fid,"K",MANUAL,at,"说明书"))
            if code=="P":
                tags = dict.fromkeys(INLINE.findall(line),i)
            signature = hashlib.sha256((status+"\n"+line+"\n"+extra).encode()).hexdigest()
            db.execute("insert into feature values(?,?,?,?,?,?,?,?,?)",
                       (fid,code,title,status,batch,path,i,detail,signature))
            db.executemany("insert or ignore into tag values(?,?,?,?)",
                ((fid,k,MANUAL if code=="K" else path,n) for k,n in tags.items()))
            for sha,p,n in BLOB.findall(line):
                p = unquote(p)
                if not n or not p.startswith("src/"):
                    continue
                if mix_sha and (mix_sha.startswith(sha) or sha.startswith(mix_sha)) and ("Mix",p) in known:
                    db.execute("insert or ignore into link values(?,?,?,?,?)",(fid,"Mix",p,int(n),"旧版引用"))
            for p in re.findall(r"\]\(((?:src|tests|sdk)/[^)#]+)",line):
                p = ("Telescope-x64/" if code=="K" else "")+unquote(p)
                if (code,p) in known:
                    db.execute("insert or ignore into link values(?,?,?,?,?)",(fid,code,p,1,"清单引用"))
        if not items:
            raise ValueError("Empty checklist "+code)
    db.executemany("insert or ignore into cross_ref values(?,?,?,?)",
                   dependencies((roots["K"]/CROSS).read_text("utf-8-sig")))


def index_usage(db,roots):
    services = {r[0] for r in db.execute("select distinct id from service")}
    db.execute("delete from usage")
    for repo in ("K","P"):
        macros = {}
        for path, in db.execute("select path from file where repo=? and layer='sdk'",(repo,)):
            macros.update(api_index.MACRO.findall((roots[repo]/path).read_text("utf-8-sig",errors="replace")))
        tokens = {k:v for k,v in macros.items() if v in services}
        tokens.update({'"'+x+'"':x for x in services})
        pattern = re.compile(r"(?<!\w)(?:"+"|".join(map(re.escape,tokens))+r")(?!\w)")
        for path, in db.execute("select path from file where repo=? and layer='native'",(repo,)):
            text = api_index.uncomment((roots[repo]/path).read_text("utf-8-sig",errors="replace"))
            for m in pattern.finditer(text):
                db.execute("insert or ignore into usage values(?,?,?,?,?)",
                           (tokens[m[0]],repo,path,text.count("\n",0,m.start())+1,m[0]))


def rules(db, text):
    for table in ("capability","member","reuse","anchor"):
        db.execute("delete from "+table)
    ids = {x[0] for x in db.execute("select id from feature")}
    for line in text.splitlines():
        if not line.strip() or line.startswith("#"):
            continue
        group,action,title,features,api,anchors,verify = line.split("\t")
        db.execute("insert into capability values(?,?,?,?)",(group,title,action,verify))
        for anchor in anchors.split():
            if anchor=="-":
                continue
            path, name = anchor.split("@")
            path = api_index.EXT+path
            line = db.execute("""select min(line) from evidence where repo='H'
                and path=? and name=? collate nocase and kind='def' and name=?""",(path,name,name)).fetchone()[0]
            db.execute("insert into anchor values(?,?,?,?)",(group,path,name,line))
        for fid in features.split():
            if fid not in ids:
                raise ValueError(f"{group}: missing feature {fid}")
            db.execute("insert into member values(?,?)",(group,fid))
        for service in api.split():
            db.execute("insert into reuse values(?,?)",(group,service))


DOMAIN = {
    "UI": ("界面与输入","Phobos.HUD Phobos.SelectedDisplay Phobos.Tooltips yr.selection.filter"),
    "VIEW": ("视觉与资源","yr.loose.assets yr.cinema yr.health_bar"),
    "OBJ": ("对象与状态","yr.techno.reader yr.observation.policy phobos.attach_effect"),
    "MOVE": ("移动与停靠","yr.unit.policy yr.aircraft.heading Phobos.AirportExit"),
    "LINK": ("所属与载员","yr.unit.policy yr.counter.policy Phobos.TeamLoad"),
    "SHOT": ("开火与弹体","yr.weapon.policy yr.observation.policy phobos.interceptor"),
    "HIT": ("命中与击杀","yr.directional.armor yr.settlement yr.shield.policy"),
    "PROD": ("生产建造","yr.production.dispatch yr.production.gate Phobos.BuildLimits"),
    "ECON": ("资源与电力","yr.counter.policy yr.power.enhancer yr.production.cash"),
    "TEAM": ("AI 与小队","Phobos.TeamFlow Phobos.TeamOrders Phobos.TeamCombat"),
    "MAP": ("地图与触发","Phobos.MapEvents Phobos.MapActions Phobos.MapVariables"),
    "SW": ("超武与任务","yr.super.action Phobos.Mission yr.mission.display"),
    "ENV": ("地形与天气","yr.environment.effects"),
    "SYS": ("配置与系统","yr.ini.keys yr.simulation.v1"),
    "UNK": ("暂未判断",""),
}


def routing(db):
    db.execute("delete from route")
    data = Path(__file__).with_name("port_routes.tsv")
    if not data.exists():
        return
    titles = dict(db.execute("select id,title from todo"))
    for line in data.read_text("utf8").splitlines():
        if not line or line.startswith("#"):
            continue
        domain, fid, signature = line.split("\t")
        if domain not in DOMAIN:
            raise ValueError("Unknown routing domain "+domain)
        if fid in titles and hashlib.sha256(titles[fid].encode()).hexdigest()[:16] == signature:
            db.execute("insert into route values(?,?,'标题初筛')",(fid,domain))


def update_catalog(db,roots,force):
    if force:
        import_features(db,roots)
        index_usage(db,roots)
    rules(db,RULES.read_text("utf8"))
    routing(db)
