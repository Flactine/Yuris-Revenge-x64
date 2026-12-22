"""Offline x64 movement comparisons. Build with YR_PATH_BENCHMARK=ON."""
import argparse
import csv
import os
from pathlib import Path
import runpy
import shutil
import subprocess
import tempfile
from types import SimpleNamespace

zep = runpy.run_path(str(Path(__file__).with_name("bench-zep.py")))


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
    single=scene.startswith("single")
    count = 12 if single else 30 if narrow else 100
    for i in range(count):
        team = int((attack or scene in ("pass","vertical")) and i>=count//2)
        if single:
            team=int(scene!="singleOne" and i>=count//2)
            x,y=182-i%(12 if scene=="singleOne" else 6),200
        elif narrow:
            width=10 if scene=="oneway" else 5
            x,y = 182-i%width,199+(i//width)%3
        elif ore:
            x,y = 191+i%5,136+(i//10)*14+(i%10)//5
        else:
            x,y = 178-i%10,196+(i%50)//10 if attack else 182+(i//10)*4
        if team:
            x=400-x
        if scene=="singleLate" and team:
            x-=5
        if scene in ("vertical","singleY"):
            x,y=y,x
        owner = "Americans" if attack and team else "Russians"
        vehicle = "HARV" if ore else "HTNK"
        base += f"{i}={owner},{vehicle},256,{x},{y},{192 if team else 64},Guard,None,0,-1,0,-1,0,0\n"
    return base, count


def trial(folder, out, scene, old):
    name = scene + ("-old" if old else "-new")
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
    env = dict(os.environ, YR_PATH_TEST="traffic", YR_TRAFFIC=scene, LOCALAPPDATA=str(folder))
    env.pop("YR_TRAFFIC_BASELINE", None)
    env.pop("YR_TRAFFIC_PRIOR", None)
    if old:
        env["YR_TRAFFIC_PRIOR"]="1"
    log = folder/"nav.csv"
    log.unlink(missing_ok=True)
    try:
        subprocess.run([str(folder/"gamemd_x64.exe"), "-SPAWN", "-LOG", "-WIN", "-NOLOGO"],
                       cwd=folder, env=env, timeout=100, check=True)
    finally:
        for source,suffix in ((log,".csv"),(folder/"debug/debug.log",".log")):
            if source.exists():
                shutil.copyfile(source,out/(name+suffix))
    rows=list(csv.reader(log.read_text("ascii").splitlines()))
    if scene=="bridge":
        if not rows or rows[0][0]!="bridge":
            raise RuntimeError("Missing bridge span")
        _,vertical,_,a,b=rows.pop(0)
        # Each destination is four cells beyond the mirrored start.
        axis_sum=int(a)+int(b)
    if not rows or rows[0][:3]!=["start",scene,str(count)] or rows[-1][0]!="done":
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
    if not old and scene not in ("ore","attack"):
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
                if scene in ("vertical","singleY"):
                    gx,gy=sx,sy+(64 if sy<200 else -64)
                elif scene=="singleOrder" and sx>200:
                    gx,gy=sx+10,212
                else:
                    gx,gy=sx+(64 if sx<200 else -64),sy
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
    return SimpleNamespace(crossed=crossed,credits=credits,first=int(rows[-1][2]),served=arrived, retries=retries, p95=p95, ends=ends,
                           samples=[row[2:] for row in ticks])


def main():
    p=argparse.ArgumentParser(description=__doc__)
    for arg in ("game","exe","out"):
        p.add_argument("--"+arg,type=Path,required=True)
    cases=["single","singleY","singleOne","singleLate","singleOrder","column","pass","vertical","oneway","bridge","ore","attack"]
    p.add_argument("--cases",nargs="+",choices=cases,default=cases)
    args=p.parse_args()
    args.out.mkdir(parents=True,exist_ok=True)
    with tempfile.TemporaryDirectory(dir=args.out) as tmp:
        folder=Path(tmp).resolve()
        zep["setup"](SimpleNamespace(game=args.game,exe=args.exe,count=1,scene="zep",width=800,
                                     height=600,no_shadows=True),folder)
        for scene in args.cases:
            before=trial(folder,args.out,scene,True)
            after=trial(folder,args.out,scene,False)
            if scene=="ore" and (not before.credits or after.credits<before.credits or
                                 after.served<before.served or after.first>before.first or after.retries>before.retries):
                raise RuntimeError("Ore income, service, first delivery or retry count regressed")
            if scene=="attack" and (before.ends!=after.ends or before.samples!=after.samples):
                raise RuntimeError(f"Changed {scene} control")
            if scene in ("column","oneway","singleOne") and (after.p95>before.p95 or after.retries>before.retries):
                raise RuntimeError(f"Failed to improve {scene} queue")
            if scene in ("pass","vertical","bridge") and after.crossed<before.crossed:
                raise RuntimeError(f"Fewer vehicles crossed in {scene}")


if __name__=="__main__":
    main()
