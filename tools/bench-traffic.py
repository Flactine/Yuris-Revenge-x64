"""Offline x64 movement comparisons. Build with YR_PATH_BENCHMARK=ON."""
import argparse
import csv
import filecmp
from itertools import groupby
import os
from pathlib import Path
import runpy
import shutil
from statistics import median
import subprocess
import tempfile
from types import SimpleNamespace

zep = runpy.run_path(str(Path(__file__).with_name("bench-zep.py")))


# One MOVE per vehicle through the column fixture, independent of the
# 256-member limit on a single player selection's formation slots.
batches={"batch1":(1,1),"batch8":(4,2),"batch32":(8,4),"batch100":(10,10),"batch500":(20,25)}


flows={name.replace("batch","flow"):shape for name,shape in batches.items()}
flows.update(flowRecall=(10,10),flowLake=(10,10),flowRedirect=(10,10),flowNorth=(10,10),flowSouth=(10,10),flowAttack=(10,10))
lines=("flowLine","flowUp","flowDown","flowWest","flowBank")
flows.update(dict.fromkeys(lines,(32,1)))
sizes={**batches,**flows}
shore_cases=("formFallback","formFallbackLeft","formFallbackY")


def scenario(scene):
    attack = scene == "attack"
    ore = scene == "ore"
    base = zep["mission"](100, "combat" if attack else "zep").split("[Units]")[0]
    if ore:
        base += "[NAREFN]\nFreeUnit=none\n[Structures]\n"
        for i in range(10):
            base += f"{i}=Russians,NAREFN,256,184,{135+i*14},0,None,1,0,1,0,0,None,None,None,0,0\n"
    base += "[Units]\n"
    if scene=="bridge":
        return base,12
    narrow=scene in ("pass","vertical","oneway")
    junction=scene in ("junction","junctionRev","junctionLate","cross")
    single=scene.startswith("single") or scene in ("mixed","mixedOne")
    count = 16 if scene=="formDetour" else 256 if scene=="formLarge" else 1 if scene=="formSingle" else 30 if scene in ("formPass","formFunnel") else 16 if junction else 12 if single else 30 if narrow else 100
    if scene in sizes:
        width,height=sizes[scene]
        count=width*height
    for i in range(count):
        team = int((attack or scene in ("pass","vertical")) and i>=count//2)
        if scene in sizes:
            x,y=182-i%width,200-height//2+i//width
            if scene in flows:
                if scene in lines:
                    x,y=(200+i if scene in ("flowUp","flowWest") else 200-i),201
                    if scene in ("flowUp","flowDown"):
                        x,y=y,x
                else:
                    x+=6
        elif scene=="formLarge":
            x,y=185-i%16,193+i//16
        elif scene=="formDetour":
            x,y=179-i%4,199+i//4
        elif scene=="formFunnel":
            x,y=180-i%6,198+i//6
        elif scene.startswith("form"):
            x,y=182-i%10, (199 if scene=="formPass" else 200 if scene=="formSingle" else 196)+i//10
        elif junction:
            x,y=182-i%8,200
            team=int(scene=="junctionRev")
            if scene=="junctionLate" and i>=8:
                x+=5
        elif single:
            one=scene in ("singleOne","mixedOne")
            team=int(not one and i>=count//2)
            start=170 if scene.startswith("singleLong") else 182
            x,y=start-i%(12 if one else 6),200
        elif narrow:
            width=10 if scene=="oneway" else 5
            x,y = 182-i%width,199+(i//width)%3
        elif ore:
            x,y = 191+i%5,136+(i//10)*14+(i%10)//5
        else:
            x,y = 178-i%10,196+(i%50)//10 if attack else 182+(i//10)*4
        if scene=="formReverse":
            x=401-x
        if scene=="formCombined" and i>=50:
            if i==50:
                base+="[Infantry]\n"
            base+=f"{i}=Russians,E2,256,{x},{y},0,Guard,64,None,0,-1,0,0,0\n"
            continue
        if team:
            x=400-x
        if scene in ("singleLate","singleLongLate") and team:
            x-=5
        facing=192 if team else 64
        if scene in ("vertical","singleY","singleLongY","formY","formFallbackY") or (junction and i>=8):
            x,y=y,x
            if junction:
                facing=0 if team else 128
        owner = "Americans" if attack and team else "Russians"
        vehicle = "HARV" if ore else "HTNK"
        if scene in ("mixed","mixedOne","mixedOpen","singleLongMixed","formMixed") and i%2:
            vehicle="FV"
        base += f"{i}={owner},{vehicle},256,{x},{y},{facing},Guard,None,0,-1,0,-1,0,0\n"
    return base, count


def edge_summary(trace):
    """Count reuse opportunities, never assume identical cells imply identical moves."""
    with trace.open(newline="",encoding="ascii") as src, trace.with_suffix(".summary.csv").open(
            "w",newline="",encoding="ascii") as dst:
        reader=csv.reader(src)
        if next(reader,None)!=["frame","search","x","y","face","height","layer","speed","zone","move","empty"]:
            raise RuntimeError(f"Unexpected edge format in {trace}")
        out=csv.writer(dst)
        out.writerow(["frame","searches","checks","tunnel","distinct","cross_search","different_moves",
                      "empty_checks","empty_different_moves"])
        for frame,rows in groupby(reader,key=lambda r:r[0]):
            # Retain just the current simulation frame. Tunnel exits have no
            # adjacent source implied by their facing, so count them separately.
            seen={}
            searches=set()
            checks=tunnel=empty=0
            for r in rows:
                checks+=1
                searches.add(r[1])
                if not 0<=int(r[4])<8:
                    tunnel+=1
                    continue
                key=tuple(r[2:9])
                first,other,moves,vacant=seen.get(key,(r[1],False,0,0))
                bit=1<<int(r[9])
                if r[10]=="1":
                    empty+=1
                    vacant|=bit
                seen[key]=(first,other or first!=r[1],moves|bit,vacant)
            out.writerow([frame,len(searches),checks,tunnel,len(seen),
                          sum(v[1] for v in seen.values()),
                          sum(bool(v[2] & (v[2]-1)) for v in seen.values()),empty,
                          sum(bool(v[3] & (v[3]-1)) for v in seen.values())])


def trial(folder, out, scene, old, costs=False, check_sight=False, old_sight=False, edges=False, old_edges=False,
          routes=False, no_corridor=False, flat=False, short_slots=False, no_flow=False, no_convoy=False, no_relief=False):
    name = scene + ("-old" if old else "-reference" if old_sight or old_edges or no_corridor or short_slots or no_flow or no_convoy or no_relief else "-new")
    level, count = scenario(scene)
    (folder/"YRNAV.MAP").write_text(level, "ascii")
    (folder/"spawn.ini").write_text(
        "[Settings]\nScenario=YRNAV.MAP\nIsSinglePlayer=Yes\nCampaignID=-1\nSeed=382\nDisableSaveLoad=yes\nGameSpeed=0\n", "ascii")
    if scene=="bridge":
        (folder/"spawn.ini").write_text(
            "[Settings]\nScenario=XMP27T8.MAP\nName=Navigation\nPlayerCount=1\nSide=0\nColor=7\n"
            "AIPlayers=7\nGameSpeed=0\nSeed=382\nShortGame=yes\nUnitCount=8\nCredits=10000\n"
            "TechLevel=10\nCrates=no\nDisableSaveLoad=yes\nSkipScoreScreen=yes\n"
            "[SpawnLocations]\n"+"".join(f"Multi{i+1}={i}\n" for i in range(8)), "ascii")
    (folder/"ra2md.ini").write_text(
        "[Video]\nScreenWidth=800\nScreenHeight=600\nVideo.Windowed=yes\n[Options]\nGameSpeed=0\nDetailLevel=0\nQuickExit=yes\nRunInBackground=yes\n", "ascii")
    fixture="column" if scene in batches else scene
    env = dict(os.environ, YR_PATH_TEST="traffic", YR_TRAFFIC=fixture, LOCALAPPDATA=str(folder))
    env.pop("YR_TRAFFIC_BASELINE", None)
    env.pop("YR_TRAFFIC_PRIOR", None)
    env.pop("YR_TRAFFIC_PREVIOUS", None)
    env.pop("YR_TRAFFIC_OLD_SLOTS", None)
    if old:
        env["YR_TRAFFIC_OLD_SLOTS"]="1"
    for key,value in (("YR_TRAFFIC_CHECK_SIGHT",check_sight),("YR_TRAFFIC_OLD_SIGHT",old_sight),
                      ("YR_TRAFFIC_OLD_EDGES",not flat or old_edges),("YR_TRAFFIC_EDGES",edges),
                      ("YR_TRAFFIC_NO_CORRIDOR",no_corridor or old),("YR_TRAFFIC_ROUTES",routes),
                      ("YR_TRAFFIC_SHORT_SLOTS",short_slots),
                      ("YR_TRAFFIC_NO_FLOW",no_flow),("YR_TRAFFIC_NO_CONVOY",no_convoy),
                      ("YR_TRAFFIC_NO_RELIEF",no_relief)):
        env.pop(key,None)
        if value:
            env[key]="1"
    raw_log=folder/"nav-raw.csv"
    raw_log.unlink(missing_ok=True)
    edge_log=folder/"nav-edges.csv"
    edge_log.unlink(missing_ok=True)
    if costs:
        env["YR_TRAFFIC_COSTS"]="1"
    else:
        env.pop("YR_TRAFFIC_COSTS",None)
    profile=folder/"nav-cost.csv"
    profile.unlink(missing_ok=True)
    log = folder/"nav.csv"
    log.unlink(missing_ok=True)
    try:
        subprocess.run([str(folder/"gamemd_x64.exe"), "-SPAWN", "-LOG", "-WIN", "-NOLOGO"],
                       cwd=folder, env=env, timeout=100, check=True)
    finally:
        for source,suffix in ((log,".csv"),(raw_log,".raw.csv"),(edge_log,".edges.csv"),(profile,".cost.csv"),(folder/"debug/debug.log",".log")):
            if source.exists():
                shutil.copyfile(source,out/(name+suffix))
    if routes and (not raw_log.is_file() or not raw_log.stat().st_size):
        raise RuntimeError(f"Missing raw route trace in {name}")
    if edges and (not edge_log.is_file() or not edge_log.stat().st_size):
        raise RuntimeError(f"Missing edge trace in {name}")
    rows=list(csv.reader(log.read_text("ascii").splitlines()))
    if scene=="bridge":
        if not rows or rows[0][0]!="bridge":
            raise RuntimeError("Missing bridge span")
        _,vertical,_,a,b=rows.pop(0)
        # Each destination is four cells beyond the mirrored start.
        axis_sum=int(a)+int(b)
    if not rows or rows[0][:3]!=["start",fixture,str(count)] or rows[-1][0]!="done":
        raise RuntimeError(f"Incomplete {name} trace: {rows[:1]} {rows[-1:]}")
    ticks=[list(map(int,r[1:])) for r in rows if r[0]=="tick"]
    ends=[list(map(int,r[1:])) for r in rows if r[0]=="end"]
    if len(ends)!=count or len(ticks)!=int(rows[0][3]) or int(rows[0][4])!=old:
        raise RuntimeError("Wrong fixture or incomplete sampling")
    t=sorted(r[1] for r in ticks)
    _,_,plans,retries,blocks,waits,alive,crossed,arrived,_,longest,credits=ticks[-1]
    arrivals=sorted(r[4] if r[4]>=0 else len(ticks)+1 for r in ends)
    p95=arrivals[(count*95-1)//100]
    display_p95=p95 if p95<=len(ticks) else "n/a"
    print(name,"plans/replans/blocks/waits",plans,retries,blocks,waits,
          "alive/crossed/arrived",alive,crossed,arrived,"p95/maxidle",display_p95,longest,
          "ore/first",credits,rows[-1][2],"logic_us",t[len(t)*95//100]//1000,t[len(t)*99//100]//1000,flush=True)
    shared=scene in ("formSealed","formHidden","formFog") or (scene in shore_cases and short_slots)
    if scene.startswith("form"):
        click=next(row for row in rows if row[0]=="click")
        slots={(int(r[1]),int(r[2])):(int(r[3]),int(r[4])) for r in rows if r[0]=="slot"}
        if len(slots)!=count or int(click[3])!=count or len(set(slots.values()))!=(1 if old or shared else count):
            raise RuntimeError(f"{name} missing or conflicting group orders")
        if scene=="formTurn":
            turns=[list(map(int,r[1:])) for r in rows if r[0]=="turn"]
            if len(turns)!=count or not all(sx<px<slots[sx,sy][0] for sx,sy,px,py,*_ in turns):
                raise RuntimeError(f"{name} missed moving orders")
            targets={(sx,sy):(tx,ty) for sx,sy,px,py,tx,ty in turns}
            if len(targets)!=count or len(set(targets.values()))!=(1 if old else count):
                raise RuntimeError(f"{name} conflicting replacement orders")
        if shared and set(slots.values())!={(int(click[1]),int(click[2]))}:
            raise RuntimeError(f"{name} failed to retain original click")
    if scene in shore_cases:
        def deviation(sx,sy,x,y,*rest):
            dx,dy=(0,64) if scene=="formFallbackY" else (64,0)
            return max(abs(sx+dx-x),abs(sy+dy-y))
        errors=[deviation(*r) for r in ends]
        print(name,"unshifted final within one/max error",sum(e<=1 for e in errors),max(errors),flush=True)
    if scene in flows:
        # All units are deliberately ordered onto ONE cell. Record congestion
        # and compare exact motion against the baseline, not distinct slots.
        print(name,"distinct end cells",len({tuple(r[2:4]) for r in ends}),flush=True)
        if scene=="flowRecall":
            recalls=[tuple(map(int,r[1:])) for r in rows if r[0]=="recall"]
            expected={(sx,sy):(180+3*(sx-184),200+3*(sy-200)) for sx,sy,*_ in ends}
            if (len(recalls)!=count or len(expected)!=count or
                    {(x,y):(tx,ty) for x,y,tx,ty,*_ in recalls}!=expected or
                    not any(r[4] and r[5] for r in recalls) or
                    any(blocked or delay for *_,blocked,delay in recalls) or
                    any((x,y)!=expected[sx,sy] or reached<=800 for sx,sy,x,y,reached,_ in ends)):
                raise RuntimeError(f"{name} failed to interrupt queues or return to separate slots")
        if scene=="flowRedirect":
            changes=[r[1:] for r in rows if r[0]=="redirect"]
            redirected=[r[2:4] for r in ends if r[:2]==[179,200]]
            if changes!=[["45","165","200"]] or redirected!=[[165,200]]:
                raise RuntimeError(f"{name} failed to redirect the rear vehicle")
        if alive!=count or not crossed:
            raise RuntimeError(f"{name} missing units or failed to advance")
    if not old and not shared and scene not in flows and scene not in ("ore","attack"):
        if scene=="singleOrder":
            change=next((row for row in rows if row[0]=="change"),[])
            if change[1:]!=["208","200","1"]:
                raise RuntimeError(f"Order did not interrupt a waiting vehicle: {change}")
        expected=count//2 if scene=="singleOrder" else count
        if crossed!=expected or alive!=count or arrived!=count:
            raise RuntimeError(f"{name} stalled or missed full arrival within one cell")
        if len({(x,y) for _,_,x,y,_,_ in ends})!=count:
            raise RuntimeError(f"{name} ended with stacked vehicles")
        # Crossing a goal once does not imply a vehicle stayed there.
        if scene!="bridge":
            for sx,sy,x,y,_,_ in ends:
                length=80 if scene.startswith("singleLong") else 64
                if scene in ("vertical","singleY","singleLongY","formY","formFallbackY") or ((scene.startswith("junction") or scene=="cross") and sx==200):
                    gx,gy=sx,sy+(length if sy<200 else -length)
                elif scene in ("formDiagonal","formDetour"):
                    gx,gy=sx+44,sy+44
                elif scene=="formReverse":
                    gx,gy=sx-44,sy-44
                elif scene=="singleOrder" and sx>200:
                    gx,gy=sx+10,212
                else:
                    gx,gy=sx+(length if sx<200 else -length),sy
                if scene in shore_cases:
                    # Independent geometry oracle. The affected flank
                    # backs up behind the strip, without crossing.
                    if scene=="formFallbackY":
                        if 201<=sx<=203:
                            gy-=9
                    elif (197<=sy<=199 if scene=="formFallbackLeft" else 201<=sy<=203):
                        gx-=8 if scene=="formFallbackLeft" else 7
                if scene=="formBlocked" and sy==201 and sx<=180:
                    gx-=1
                if scene.startswith("form") and slots[sx,sy]!=(gx,gy):
                    raise RuntimeError(f"{name}: incorrect slot for {(sx,sy)}")
                if scene=="formTurn":
                    gx,gy=targets[sx,sy]
                    if (gx,gy)!=(sx+15,sy+46):
                        raise RuntimeError(f"{name} lost rank after turn {(sx,sy)} -> {(gx,gy)}")
                tolerance=1 if scene in ("pass","vertical") else 0
                if max(abs(x-gx),abs(y-gy))>tolerance:
                    raise RuntimeError(f"{name}: {(sx,sy)} stopped at {(x,y)}, expected {(gx,gy)}")
        else:
            for sx,sy,x,y,_,_ in ends:
                start,end=(sy,y) if int(vertical) else (sx,x)
                offset=4 if 2*start<axis_sum else -4
                if end!=axis_sum-start+offset or (sx!=x if int(vertical) else sy!=y):
                    raise RuntimeError("A vehicle missed its assigned bridge exit")
    # Compare deterministic observations only. Never gate on wall-clock time.
    sight=[row[1:] for row in rows if row[0]=="sight"]
    if check_sight and [int(row[0]) for row in sight]!=sorted({n for n in (1,2,13,46,300,600,len(ticks)) if n<=len(ticks)}):
        raise RuntimeError(f"Incomplete shroud samples in {name}")
    redraw=[row[1:] for row in rows if row[0]=="redraw"]
    if check_sight and [r[0] for r in redraw]!=[r[0] for r in sight]:
        raise RuntimeError(f"Missing redraw samples in {name}")
    positions=[row[1] for row in rows if row[0]=="positions"]
    if check_sight and len(positions)!=1:
        raise RuntimeError(f"Missing position digest in {name}")
    return SimpleNamespace(sight=sight,redraw=redraw,positions=positions,crossed=crossed,credits=credits,first=int(rows[-1][2]),served=arrived, retries=retries, p95=p95, ends=ends,
                           orders=[row for row in rows if row[0] in ("slot","turn","done")],
                           samples=[row[2:] for row in ticks])


def check_convoy(scene,out,reference,after,relief):
    def counts(version,run):
        with (out/f"{scene}-{version}.cost.csv").open() as trace:
            rows=list(csv.DictReader(trace))
        def total(key):
            return sum(int(r[key]) for r in rows)
        retries=[total("retry_"+s) for s in ("near","mid","far","empty","shared","failed")]
        if sum(retries[:3])!=run.retries or (version=="reference" and not relief and
                (total("deferred") or total("merges"))):
            raise RuntimeError(f"Invalid replan counters in {scene}-{version}")
        gx,gy=(241,200) if scene.startswith("form") else (233,200)
        if scene=="flowNorth": gy=194
        if scene=="flowSouth": gy=206
        if scene=="flowWest": gx=167
        if scene in ("flowUp","flowDown"): gx,gy=200,167 if scene=="flowUp" else 233
        def distance(sx,sy,x,y,*_):
            if scene=="flowRecall":
                return max(abs(x-180-3*(sx-184)),abs(y-200-3*(sy-200)))
            target=165 if scene=="flowRedirect" and (sx,sy)==(179,200) else gx
            return max(abs(x-target),abs(y-gy))
        distances=sorted(distance(*r) for r in run.ends)
        metrics=(total("expanded"),median(distances),distances[(95*len(distances)-1)//100],
                 sum(d<=12 for d in distances),len({tuple(r[2:4]) for r in run.ends}))
        print(scene,version,"near/mid/far/empty/shared/failed",*retries,"deferred/merges",total("deferred"),total("merges"),
              "nodes/median/p95/within12/distinct",*metrics,flush=True)
        if relief:
            waits=sorted(r[-1] for r in run.ends)
            p95=waits[(95*len(waits)-1)//100]
            print(scene,version,"kept/boxed/saved",total("kept_deadline"),total("boxed_retry"),
                  total("self_scatter_avoided"),
                  "stall p95/max/200+",p95,waits[-1],sum(x>=200 for x in waits),flush=True)
            if version=="reference" and (total("kept_deadline") or total("boxed_retry") or
                                         total("self_scatter_avoided")):
                raise RuntimeError("Relief active on reference")
            if version=="new" and scene=="flow500" and not (total("kept_deadline") and total("boxed_retry")):
                raise RuntimeError("Missing dense queue coverage")
            if version=="new" and scene=="flowRecall" and not total("self_scatter_avoided"):
                raise RuntimeError("Recall no longer exercises self-scatter")
            return (*metrics,p95,waits[-1],sum(x>=200 for x in waits))
        return metrics
    base=counts("reference",reference)
    now=counts("new",after)
    if relief and scene in ("flow100","flow500"):
        # One fewer crossing is allowed in the stress test only when
        # both median distance and the count within 12 cells improve.
        lost_crossing=reference.crossed-after.crossed
        if (after.orders!=reference.orders or after.served<reference.served or
                after.retries>=reference.retries or now[5]>=base[5] or now[6]>=base[6] or
                now[7]>=base[7] or now[3]<base[3] or now[4]<base[4] or
                (lost_crossing>0 and (scene!="flow500" or lost_crossing>1 or now[3]<=base[3])) or
                (scene=="flow500" and (now[0]>=base[0] or now[1]>=base[1]))):
            raise RuntimeError(f"Congestion regression in {scene}")
        return
    if reference.orders!=after.orders or after.crossed<reference.crossed:
        raise RuntimeError(f"Changed orders or fewer crossings in {scene}")
    if scene in ("flow100","flow500") and (after.retries>=reference.retries or now[0]>=base[0] or
            now[3]<base[3] or after.served<reference.served or now[4]<base[4]):
        raise RuntimeError(f"Convoy regression in {scene}")
    if scene=="flow500" and (now[1]>=base[1] or now[2]>=base[2] or after.crossed<=reference.crossed):
        raise RuntimeError("Dense group made insufficient progress")


def time_search(folder,out,scene,pairs,flow,convoy,relief):
    # Keep game startup and presentation out of the measurement. Alternate
    # pair order to reduce bias from warming up and changing CPU clocks.
    results={True:[],False:[]}
    for i in range(pairs):
        dest=out/f"pair-{i+1}"
        dest.mkdir(exist_ok=True)
        for disabled in ((False,True) if i%2 else (True,False)):
            trial(folder,dest,scene,False,costs=True,no_corridor=disabled and not (flow or convoy or relief),
                  no_flow=disabled and flow,no_convoy=disabled and convoy,no_relief=disabled and relief)
            version="reference" if disabled else "new"
            with (dest/f"{scene}-{version}.cost.csv").open() as trace:
                rows=list(csv.DictReader(trace))
            burst=max(rows,key=lambda r:int(r["search_calls"]))
            results[disabled].append((int(burst["tick"]),int(burst["search_ns"]),int(burst["ns"]),
                                      sum(int(r["search_ns"]) for r in rows),sum(int(r["ns"]) for r in rows)))
    for disabled,runs in results.items():
        print(scene,"off" if disabled else "on","median burst tick/search_ns/logic_ns, total search_ns/logic_ns",
              *map(median,zip(*runs)),flush=True)


def main():
    p=argparse.ArgumentParser(description=__doc__)
    for arg in ("game","exe","out"):
        p.add_argument("--"+arg,type=Path,required=True)
    cases=["formDetour","formLarge","formCombined","formTurn","formDiagonal","formReverse",*shore_cases,"formSealed","formHidden","formFog","formY","formFunnel","form","formPass","formMixed","formBlocked","formSingle","mixedOpen","singleLongMixed","junctionLate","cross","singleLong","singleLongY",
           "singleLongLate","junction","junctionRev","mixed","mixedOne","single","singleY",
           "singleOne","singleLate","singleOrder","column","pass","vertical","oneway","bridge","ore","attack"]
    p.add_argument("--cases",nargs="+",choices=cases+list(sizes),default=cases)
    p.add_argument("--costs", action="store_true", help="Record exclusive per-stage timing and call counts")
    p.add_argument("--check-sight", action="store_true", help="Compare visibility samples against the original sight loop with identical orders")
    p.add_argument("--edges", action="store_true", help="Trace actual directed edges on the new run (distorts timing)")
    p.add_argument("--check-flat", action="store_true", help="Compare with flat cell shortcut disabled; includes edge trace and position checks")
    p.add_argument("--check-corridor",action="store_true",help="Compare identical commands and raw routes with and without straight corridors")
    p.add_argument("--check-relief",action="store_true",help="Compare parking retries against the previous convoy rules")
    p.add_argument("--time-relief",type=int,metavar="PAIRS",help="Alternate parking retry off/on")
    p.add_argument("--check-convoy",action="store_true",help="Compare same-goal convoy handling with identical commands")
    p.add_argument("--time-convoy",type=int,metavar="PAIRS",help="Alternate convoy off/on with identical fixtures")
    p.add_argument("--check-flow",action="store_true",help="Compare shared goal flow against native routes and execution")
    p.add_argument("--check-banks",action="store_true",help="Compare against six-cell slot search with current traffic and corridors")
    p.add_argument("--time-flow",type=int,metavar="PAIRS",
                   help="Alternate shared flow off/on, keeping corridors and all gameplay settings fixed")
    p.add_argument("--time-corridor",type=int,metavar="PAIRS",
                   help="Alternate corridor off/on with stage timers only. Specify scenes via --cases.")
    args=p.parse_args()
    if args.check_convoy or args.check_relief: args.costs=True
    timings=[v for v in (args.time_flow,args.time_corridor,args.time_convoy,args.time_relief) if v is not None]
    timing=timings[0] if timings else None
    checks=sum((args.check_flow,args.check_corridor,args.check_banks,args.check_convoy,args.check_relief))
    if timing is not None and (timing<1 or checks or args.check_flat or args.check_sight or args.edges or
                               args.cases is cases or len(timings)>1):
        p.error("Specify one timing mode, positive PAIRS and explicit --cases without trace options")
    if checks and (checks>1 or args.check_flat or args.check_sight or args.edges):
        p.error("Use one of --check-relief, --check-convoy, --check-flow, --check-banks or --check-corridor without other trace options")
    args.out.mkdir(parents=True,exist_ok=True)
    with tempfile.TemporaryDirectory(dir=args.out) as tmp:
        folder=Path(tmp).resolve()
        zep["setup"](SimpleNamespace(game=args.game,exe=args.exe,count=1,scene="zep",width=800,
                                     height=600,no_shadows=True),folder)
        for scene in args.cases:
            if timing:
                time_search(folder,args.out,scene,timing,args.time_flow is not None,args.time_convoy is not None,args.time_relief is not None)
                continue
            if not checks:
                before=trial(folder,args.out,scene,True,args.costs)
            verify=args.check_sight or args.check_flat or bool(checks)
            after=trial(folder,args.out,scene,False,args.costs,verify,edges=args.edges or args.check_flat,
                        routes=bool(checks),flat=args.check_flat)
            if args.edges or args.check_flat:
                edge_summary(args.out/(scene+"-new.edges.csv"))
            if verify:
                reference=trial(folder,args.out,scene,False,args.costs,True,old_sight=args.check_sight,
                                edges=args.check_flat,old_edges=args.check_flat,
                                routes=bool(checks),no_corridor=args.check_corridor,no_flow=args.check_flow,
                                short_slots=args.check_banks,no_convoy=args.check_convoy,no_relief=args.check_relief)
                if (args.check_convoy or args.check_relief) and ((scene in flows and scene not in ("flow1","flowAttack")) or
                                          scene in ("formHidden","formSealed","formFog")):
                    check_convoy(scene,args.out,reference,after,args.check_relief)
                    continue
                if args.check_banks and scene in shore_cases:
                    if after.retries>=reference.retries or after.served<=reference.served:
                        raise RuntimeError(f"No improvement on obstructed flank in {scene}")
                    continue
                if (args.check_convoy or args.check_relief) and scene=="bridge":
                    # Seven other houses issue independent MOVE orders. Compare
                    # the actual bridge paths and all 12 vehicle tracks, while
                    # allowing unrelated AI paths and global counters to differ.
                    def span_routes(version):
                        stem=args.out/f"bridge-{version}"
                        with stem.with_suffix(".csv").open() as f:
                            _,vertical,axis,a,b=next(csv.reader(f))
                        def on_span(x,y):
                            across,along=(x,y) if int(vertical) else (y,x)
                            return abs(across-int(axis))<=1 and int(a)-2<=along<=int(b)+2
                        with stem.with_suffix(".raw.csv").open() as f:
                            return [r for r in csv.reader(f) if on_span(int(r[0]),int(r[1]))]
                    paths=span_routes("reference")
                    if (not paths or span_routes("new")!=paths or reference.positions!=after.positions or
                            reference.ends!=after.ends or reference.sight!=after.sight or
                            [r[4:] for r in reference.samples]!=[r[4:] for r in after.samples]):
                        raise RuntimeError("Bridge traffic changed")
                    continue
                if checks and not filecmp.cmp(
                        args.out/(scene+"-new.raw.csv"),args.out/(scene+"-reference.raw.csv"),shallow=False):
                    raise RuntimeError(f"Changed raw path or cost in {scene}")
                if args.check_flat and not filecmp.cmp(args.out/(scene+"-new.edges.csv"),
                                                       args.out/(scene+"-reference.edges.csv"),shallow=False):
                    raise RuntimeError(f"Changed directed edge decisions in {scene}")
                if reference.redraw!=after.redraw:
                    print(scene,"redraw flags or fog images differ on ticks",
                          [x[0] for x,y in zip(reference.redraw,after.redraw) if x!=y],flush=True)
                if (reference.sight!=after.sight or reference.positions!=after.positions or
                        reference.ends!=after.ends or reference.samples!=after.samples or reference.orders!=after.orders):
                    raise RuntimeError(f"Changed sight or movement in {scene}")
            if args.check_flow:
                if args.costs:
                    def flow_totals(version):
                        with (args.out/f"{scene}-{version}.cost.csv").open() as trace:
                            rows=list(csv.DictReader(trace))
                        return [sum(int(r[k]) for r in rows) for k in
                                ("expanded","flow_requests","flow_builds","flow_cells","flow_queries","flow_hits")]
                    base=flow_totals("reference")
                    now=flow_totals("new")
                    print(scene,"nodes",base[0],"->",*now,"(requests/builds/cells/lookups/hits)",flush=True)
                    if (any(base[1:]) or now[0]>base[0] or now[3]>564*now[2] or now[5]>now[4] or
                            (scene=="flowLine" and (not now[5] or now[0]==base[0])) or
                            (scene in ("flow1","formLarge") and now[2])):
                        raise RuntimeError(f"Flow counters failed in {scene}")
                continue
            if args.check_banks or args.check_convoy or args.check_relief:
                continue
            if args.check_corridor:
                if args.costs:
                    def totals(version):
                        with (args.out / f"{scene}-{version}.cost.csv").open() as trace:
                            rows=list(csv.DictReader(trace))
                        return [sum(int(row[k]) for row in rows)
                                for k in ("expanded","candidates","reused","steps")]
                    base,_,ref_hits,_=totals("reference")
                    expanded,candidates,hits,steps=totals("new")
                    print(scene,"nodes",base,"->",expanded,"candidates/hits/checks",candidates,hits,steps,flush=True)
                    if ref_hits or expanded>base or (scene=="formLarge" and (not hits or expanded==base)):
                        raise RuntimeError(f"Corridor check failed in {scene}")
                continue
            if scene=="ore" and (not before.credits or after.credits<before.credits or
                                 after.served<before.served or after.first>before.first or after.retries>before.retries):
                raise RuntimeError("Ore income, service, first delivery or retry count regressed")
            if scene in ("attack","mixedOpen","cross","formSealed","formHidden","formFog","formSingle") and (before.ends!=after.ends or before.samples!=after.samples):
                raise RuntimeError(f"Changed {scene} control")
            if scene in ("form","formY","formFunnel","formMixed","formBlocked","formPass","column","oneway","singleOne","mixedOne","junction","junctionRev","junctionLate") and (after.p95>before.p95 or after.retries>before.retries):
                raise RuntimeError(f"Failed to improve {scene} queue")
            if scene in ("pass","vertical","bridge") and after.crossed<before.crossed:
                raise RuntimeError(f"Fewer vehicles crossed in {scene}")


if __name__=="__main__":
    main()
