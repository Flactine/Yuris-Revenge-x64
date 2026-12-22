"""Offline bank-crossing regression. Requires a YR_PATH_BENCHMARK build."""
import argparse
import csv
import os
from pathlib import Path
import runpy
import shutil
import subprocess
import tempfile
import time
from types import SimpleNamespace

setup = runpy.run_path(str(Path(__file__).with_name("bench-zep.py")))["setup"]
distances = [1, 2, 4, 8, 16]


def layout():
    for cx in [136, 200, 264]:
        for cy, d in zip([144, 172, 200, 228, 256], distances):
            yield cx+12-d, cy-6, d


def run(args, folder, mode):
    coords = list(layout())
    units = [f"{i}=Russians,{args.vehicle},256,{x},{y},128,Guard,None,0,-1,0,-1,0,0"
             for i, (x, y, _) in enumerate(coords)]
    m = (folder / "ZEPBENCH.MAP").read_text("ascii").split("[Units]")[0]
    override = "[MTNK]\nSpeedType=Amphibious\nMovementZone=Amphibious\n" if args.vehicle == "MTNK" else ""
    if args.slow:
        override += "[Water]\nAmphibious=10%\n"
    (folder / "YRNAV.MAP").write_text(m + override + "\n[Units]\n" + "\n".join(units) + "\n", "ascii")
    (folder / "spawn.ini").write_text(
        "[Settings]\nScenario=YRNAV.MAP\nIsSinglePlayer=Yes\nCampaignID=-1\nSeed=382\nDisableSaveLoad=yes\nGameSpeed=1\n", "ascii")
    (folder / "ra2md.ini").write_text(
        "[Video]\nScreenWidth=800\nScreenHeight=600\nVideo.Windowed=yes\n[Options]\nGameSpeed=1\nDetailLevel=0\nQuickExit=yes\nRunInBackground=yes\n", "ascii")
    log = folder / "nav.csv"
    log.unlink(missing_ok=True)
    env = dict(os.environ, YR_PATH_TEST=mode, LOCALAPPDATA=str(folder))
    try:
        subprocess.run([str(folder / "gamemd_x64.exe"), "-SPAWN", "-LOG", "-WIN", "-NOLOGO"],
                       cwd=folder, env=env, timeout=55, check=True)
    finally:
        if (folder / "debug/debug.log").exists():
            shutil.copyfile(folder / "debug/debug.log", args.out / (mode + ".log"))
        if log.exists():
            shutil.copyfile(log, args.out / (mode + ".csv"))
    if not log.exists():
        raise RuntimeError("No nav.csv. Check YR_PATH_BENCHMARK and whether another game instance is running.")
    with log.open(encoding="ascii") as stream:
        rows = list(csv.reader(stream))
    if not rows or rows[-1][0]!="done" or sum(r[0]=="unit" for r in rows)!=len(coords):
        raise RuntimeError("Incomplete bank trace")
    wet = {r[2] for r in rows if r[0]=='step' and r[5]=='1'}
    print(mode, rows[-1], "crossings", len(wet), "of", len(coords), flush=True)
    if mode not in ("new", "worker"):
        return
    if int(rows[-1][2]) != len(coords):
        raise RuntimeError("A vehicle failed to reach its goal")
    if args.vehicle == "HTNK" or (args.vehicle == "MTNK" and args.slow):
        if wet:
            raise RuntimeError("Water selected for an impassable or slow river")
    elif len(wet)!=len(coords):
        raise RuntimeError("Missed a legal crossing")
    if mode=="worker":
        shadow=next((r for r in rows if r[0]=="shadow"),None)
        batch=next((r for r in rows if r[0]=="batch_ns"),None)
        if not shadow or int(shadow[1])!=len(coords) or int(shadow[3]) or not batch or int(batch[-1]):
            raise RuntimeError("Missing worker or divergent paths")
        terrain=next((r for r in rows if r[0]=="terrain"),None)
        elapsed=next((r for r in rows if r[0]=="terrain_ns"),None)
        if not terrain or not elapsed or int(terrain[-1]) or int(terrain[1]) or int(terrain[3]) or int(terrain[5])>int(terrain[4]):
            raise RuntimeError("Terrain invalidation or shared search mismatch")
        print(shadow, batch, terrain, elapsed, flush=True)
    return [r for r in rows if r[0] in ("unit", "bank", "fixed", "step", "done")]


def stock(args, folder):
    # Loaded through the engine from the installed MIX archives.
    # The benchmark never distributes or rewrites the map.
    (folder / "spawn.ini").write_text(
        f"[Settings]\nScenario={args.stock}.MAP\nName=Navigation\nPlayerCount=1\nSide=0\nColor=7\n"
        "AIPlayers=7\nGameSpeed=0\nSeed=382\nShortGame=yes\nUnitCount=8\nCredits=10000\n"
        "TechLevel=10\nCrates=no\nDisableSaveLoad=yes\nSkipScoreScreen=yes\n"
        "[SpawnLocations]\n" + "".join(f"Multi{i+1}={i}\n" for i in range(8)), "ascii")
    (folder / "ra2md.ini").write_text(
        "[Video]\nScreenWidth=800\nScreenHeight=600\nVideo.Windowed=yes\n[Options]\n"
        "RunInBackground=yes\nGameSpeed=0\nDetailLevel=0\nQuickExit=yes\n", "ascii")
    env = dict(os.environ, YR_PATH_TEST="stock", LOCALAPPDATA=str(folder), YR_X64_GAME_DIR=str(folder))
    env.pop("YR_PATH_ZONES", None)
    if args.zones:
        env["YR_PATH_ZONES"]="1"
    cmd = [str(folder / "gamemd_x64.exe"), "-SPAWN", "-LOG", "-WIN", "-NOLOGO"]
    try:
        if args.pair:
            # Start the peer only once the primary has created its map log.
            # Verify both finish the same 360 frames while sharing one folder.
            spawn = (folder / "spawn.ini").read_bytes()
            with subprocess.Popen(cmd, cwd=folder, env=env) as primary:
                try:
                    until=time.monotonic()+30
                    while not (folder/"nav.csv").exists():
                        if primary.poll() is not None or time.monotonic()>until:
                            raise RuntimeError("Primary failed to reach stock map")
                        time.sleep(.02)
                    subprocess.run(cmd,cwd=folder,env=env,timeout=80,check=True)
                    if primary.wait(timeout=80):
                        raise RuntimeError("Primary exited with an error")
                finally:
                    if primary.poll() is None:
                        primary.kill()
            if (folder/"spawn.ini").read_bytes()!=spawn:
                raise RuntimeError("Spawn configuration changed")
            copies=list(folder.glob("nav.*.csv"))
            if len(copies)!=1:
                raise RuntimeError("Missing or ambiguous second map trace")
            pid=copies[0].name.split(".")[1]
            other=folder/"debug"/f"debug.{pid}.log"
            for path, owner in ((other,pid),(folder/"debug/debug.log",str(primary.pid))):
                with path.open("rb") as stream:
                    if not stream.readline().rstrip().endswith(f"pid={owner}".encode()):
                        raise RuntimeError("Instance log belongs to another process")
            shutil.copyfile(other,args.out/"peer.log")
            shutil.copyfile(copies[0],args.out/"peer.csv")
            with copies[0].open(encoding="ascii") as stream:
                second=list(csv.reader(stream))
            if (second[-1][:2]!=["done","360"] or sum(row[0]=="audit" for row in second)!=2
                    or any(any(map(int,row[6:9])) for row in second if row[0]=="audit")):
                raise RuntimeError("Second game did not finish or diverged")
            print("Same-directory processes",primary.pid,pid,second[-1],flush=True)
        else:
            subprocess.run(cmd, cwd=folder, env=env, timeout=80, check=True)
    finally:
        for source, dest in (("nav.csv", "stock.csv"), ("debug/debug.log", "stock.log")):
            if (folder / source).is_file():
                shutil.copyfile(folder / source, args.out / dest)
    with (folder / "nav.csv").open(encoding="ascii") as stream:
        rows=list(csv.reader(stream))
    print(rows,flush=True)
    audits=[r for r in rows if r[0]=="audit"]
    if (len(audits)!=2 or rows[0][:2]!=["stock","8"] or rows[-1][0]!="done"
            or rows[-2][0]!="stock_ns" or int(rows[-2][-1])
            or any(any(map(int,r[6:9])) for r in audits)):
        raise RuntimeError("Stock map start, snapshot or route check failed")
    if args.zones:
        done = next((r for r in rows if r[0]=="zone_done"), [])
        live = next((r for r in rows if r[0]=="route_live"), [])
        timings = [r for r in rows if r[0]=="route_ns"]
        if (len(done)!=7 or done[2:4]!=["1","1"] or int(done[-1]) or
                len(live)!=5 or int(live[-1]) or live[2]!=live[3] or not int(live[3]) or
                len(timings)!=10 or any(int(r[-1]) for r in timings) or rows[-1][1]!="1800" or
                (args.stock=="XMP27T8" and (not int(done[1]) or done[4:6]!=["1","1"]))):
            raise RuntimeError("Missing topology event, incomplete route coverage or differential mismatch")


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--game", type=Path, required=True)
    p.add_argument("--exe", type=Path, required=True)
    p.add_argument("--out", type=Path, required=True)
    p.add_argument("--vehicle", choices=["MTNK", "LCRF", "HTNK"], default="MTNK")
    p.add_argument("--slow", action="store_true")
    p.add_argument("--modes", nargs="+", choices=["old", "open", "new", "worker"], default=["old", "open", "new"])
    p.add_argument("--stock", nargs="?", const="XMP22S8", choices=["XMP22S8","XMP27T8","XMP32S8"],
                   help="Run 360 skirmish frames on a stock eight-player map (default Arctic Circle)")
    p.add_argument("--pair",action="store_true",help="Start two stock games sharing a temporary game folder")
    p.add_argument("--zones", action="store_true",
                   help="Verify live route hits for 1800 frames, then exercise topology changes in memory")
    args = p.parse_args()
    if args.zones and (not args.stock or args.pair):
        p.error("--zones requires --stock without --pair")
    if args.pair and not args.stock:
        p.error("--pair requires --stock")
    if "worker" in args.modes and args.vehicle=="HTNK":
        p.error("The worker probe requires a homogeneous amphibious cohort.")
    args.out.mkdir(exist_ok=True, parents=True)
    with tempfile.TemporaryDirectory(dir=args.out) as tmp:
        folder = Path(tmp).resolve()
        setup(SimpleNamespace(game=args.game, exe=args.exe, count=1, scene="zep", width=800,
                              height=600, no_shadows=True), folder)
        if args.stock:
            stock(args, folder)
            return
        traces = {mode: run(args, folder, mode) for mode in args.modes}
        if "worker" in traces and "new" in traces and traces["new"] != traces["worker"]:
            raise RuntimeError("Worker and serial movement traces differ")


if __name__ == "__main__":
    main()
