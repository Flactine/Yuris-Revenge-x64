# SPDX-License-Identifier: GPL-3.0-or-later
"""Offline Windows S0 fixture. Only copies assets into a new private run directory."""
import argparse
import csv
from contextlib import contextmanager
import ctypes as c
import hashlib
import json
import math
import os
from pathlib import Path
import shutil
import statistics
import subprocess
import tempfile
import time

MIX = "cameo cameomd expandmd01 langmd language mapsmd03 multimd ra2 ra2md".split()
VIDEO = '[Video]\nScreenWidth=1024\nScreenHeight=768\nVideo.Windowed=yes\n[Options]\nGameSpeed=0\n[Audio]\nScoreVolume=0\nSoundVolume=0\nVoiceVolume=0\n'
SPAWN = """[Settings]
Scenario=spawnmap.ini
Name=S0
PlayerCount=1
Side=0
Color=7
AIPlayers=2
IsSpectator=True
GameSpeed=0
Seed=12345
ShortGame=yes
Credits=10000
TechLevel=10
UnitCount=1
Crates=no
MCVRedeploy=no
SkipScoreScreen=yes
[IsSpectator]
Multi1=True
[HouseHandicaps]
Multi2=1
Multi3=1
[HouseCountries]
Multi2=0
Multi3=2
[HouseColors]
Multi2=0
Multi3=2
[SpawnLocations]
Multi1=90
Multi2=0
Multi3=1
"""
RULES = """
[General]
ExtendedBuildingPlacing=yes
[ShieldTypes]
0=S0Shield
[S0Shield]
Strength=100
InitialStrength=10
SelfHealing=5
SelfHealing.Rate=0.05
[AttachEffectTypes]
0=S0Effect
[S0Effect]
Duration=180
ArmorMultiplier=1.1
""" + "".join(f"\n[{name}]\nShieldType=S0Shield\nAttachEffect.AttachTypes=S0Effect\n"
              for name in ("AMCV", "GACNST", "GAPOWR", "E1", "MTNK", "CMIN"))
MODES = ("none", "P", "K", "PK", "KP")


def digest(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


class Startup(c.Structure):
    _fields_ = [("cb", c.c_ulong), ("reserved", c.c_void_p), ("desktop", c.c_wchar_p),
                ("title", c.c_void_p), ("dimensions", c.c_ulong * 7), ("flags", c.c_ulong),
                ("show", c.c_ushort), ("reserved2", c.c_ushort), ("handles", c.c_void_p * 4)]


class Child(c.Structure):
    _fields_ = [("handle", c.c_void_p), ("thread", c.c_void_p),
                ("pid", c.c_ulong), ("tid", c.c_ulong)]

    def poll(self):
        code = c.c_ulong()
        if not kernel.GetExitCodeProcess(c.c_void_p(self.handle), c.byref(code)):
            raise c.WinError()
        return None if code.value == 259 else code.value


class StartupEx(Startup):
    _fields_ = [("attributes", c.c_void_p)]


kernel = c.WinDLL("kernel32", use_last_error=True)
user = c.WinDLL("user32", use_last_error=True)
user.CreateDesktopW.restype = c.c_void_p


@contextmanager
def desktop_startup(desk):
    # Opening a private desktop by name can fail in user32 initialization
    # (0xc0000142). Inherit only the desktop we created. An empty desktop
    # string selects inherited handles, whereas NULL selects the parent desktop.
    handle = c.c_void_p(desk)
    if not kernel.SetHandleInformation(handle, 1, 1):
        raise c.WinError(c.get_last_error())
    size = c.c_size_t()
    kernel.InitializeProcThreadAttributeList(None, 1, 0, c.byref(size))
    attrs = c.create_string_buffer(size.value)
    if not kernel.InitializeProcThreadAttributeList(attrs, 1, 0, c.byref(size)):
        raise c.WinError(c.get_last_error())
    try:
        # PROC_THREAD_ATTRIBUTE_HANDLE_LIST
        if not kernel.UpdateProcThreadAttribute(attrs, 0, 0x20002, c.byref(handle),
                                                c.sizeof(handle), None, None):
            raise c.WinError(c.get_last_error())
        yield StartupEx(cb=c.sizeof(StartupEx), desktop="", attributes=c.addressof(attrs))
    finally:
        kernel.DeleteProcThreadAttributeList(attrs)
        kernel.SetHandleInformation(handle, 1, 0)


@contextmanager
def isolated_game(exe, directory, env):
    # The game pauses on loss of activation. Give it its own non-interactive
    # desktop without switching the user's desktop or injecting input.
    name = f"YR_S0_{os.getpid()}_{time.monotonic_ns()}"
    desk = user.CreateDesktopW(name, None, None, 0, 0x1ff, None)
    if not desk:
        raise c.WinError(c.get_last_error())
    try:
        proc = Child()
        cmd = c.create_unicode_buffer(subprocess.list2cmdline([str(exe), "-SPAWN", "-WIN"]))
        block = c.create_unicode_buffer("".join(f"{k}={v}\0" for k, v in sorted(env.items())))
        with desktop_startup(desk) as si:
            if not kernel.CreateProcessW(str(exe), cmd, None, None, True, 0x80400, block,
                                         str(directory), c.byref(si), c.byref(proc)):
                raise c.WinError(c.get_last_error())
        kernel.CloseHandle(c.c_void_p(proc.thread))
        handle = c.c_void_p(proc.handle)
        try:
            proc.desktop = desk
            yield proc
        finally:
            if proc.poll() is None:
                kernel.TerminateProcess(handle, 0)
            kernel.WaitForSingleObject(handle, 5000)
            kernel.CloseHandle(handle)
    finally:
        user.CloseDesktop(c.c_void_p(desk))


def inspect_process(proc, expected):
    # Verify the actual game's window on our private desktop once per run.
    owners = set()
    @c.WINFUNCTYPE(c.c_int, c.c_void_p, c.c_ssize_t)
    def window_owner(window, _):
        pid = c.c_ulong()
        user.GetWindowThreadProcessId(c.c_void_p(window), c.byref(pid))
        owners.add(pid.value)
        return 1

    if not user.EnumDesktopWindows(c.c_void_p(proc.desktop), window_owner, 0) or proc.pid not in owners:
        raise RuntimeError("game did not run on its private desktop")
    # Match actual loaded filenames to detect partial group rollback.
    ps = c.WinDLL("psapi")
    handle = c.c_void_p(proc.handle)
    modules = (c.c_void_p * 1024)()
    size = c.c_ulong()
    if not ps.EnumProcessModules(handle, modules, c.sizeof(modules), c.byref(size)):
        raise c.WinError()
    paths = set()
    for module in modules[:size.value // c.sizeof(c.c_void_p)]:
        buf = c.create_unicode_buffer(1024)
        if ps.GetModuleFileNameExW(handle, c.c_void_p(module), buf, len(buf)):
            paths.add(Path(buf.value))
    if not expected <= paths or any(p.name.lower() in ("phobos-x64.dll", "kaleidoscope-x64.dll")
                                     and p not in expected for p in paths):
        raise RuntimeError("expected DLL absent")
    class Counters(c.Structure):
        _fields_ = [("size", c.c_ulong), ("faults", c.c_ulong), ("peak", c.c_size_t),
                    ("working", c.c_size_t), ("rest", c.c_size_t * 6)]
    counters = Counters()
    if not ps.GetProcessMemoryInfo(handle, c.byref(counters), c.sizeof(counters)):
        raise c.WinError()
    return round(counters.working / 1048576, 2)


class InvalidCadence(RuntimeError):
    pass


def run(args, directory, mode, label, trace):
    perf = directory / "YR-Performance"
    (perf / "capture.ini").write_text(f"[Performance]\nFrameCost={int(not trace)}\n", encoding="ascii")
    # Trace-only runs may coexist with another instance. Only the isolated
    # single-player fixture uses this option. Never change the user's INI.
    video = VIDEO + ("[Debug]\nSkipCreateAppMutex=yes\n" if args.trace_only else "")
    (directory / "RA2MD.INI").write_text(video, encoding="ascii")
    (directory / "spawn.ini").write_text(SPAWN, encoding="ascii")
    log = args.out / (label + ".log")
    check = args.out / (label + ".trace")
    env = {k: v for k, v in os.environ.items() if not k.upper().startswith("YR_X64_")}
    env.update(YR_X64_GAME_DIR=str(directory), YR_X64_STARTUP_TRACE=str(log))
    dlls = [{"P": args.phobos, "K": args.kaleidoscope}[key] for key in mode if key in "PK"]
    for key, dll in zip(("YR_X64_EXTENSION", "YR_X64_EXTENSIONS"), dlls):
        env[key] = str(dll)
    if trace:
        env.update(YR_X64_FRAME_TRACE=str(check), YR_X64_FRAME_TRACE_SUMMARY="1")
    old = set(perf.glob("cadence-*.csv"))
    deadline = time.monotonic() + 45
    with isolated_game(args.exe, directory, env) as proc:
        while proc.poll() is None and time.monotonic() < deadline:
            time.sleep(.08)
            if trace:
                # Trace output is exclusively locked while running. Wait for
                # the 3073-frame flush in this fixture, then validate the prefix.
                if not check.exists() or check.stat().st_size < 191000:
                    continue
                result = {}
            else:
                files = set(perf.glob(f"cadence-*-{proc.pid}.csv")) - old
                if not files:
                    continue
                try:
                    with next(iter(files)).open(newline="") as stream:
                        rows = list(csv.DictReader(stream))[:2400]
                except PermissionError:  # The engine may still be writing its batch.
                    continue
                if len(rows) < 2400 or None in rows[-1].values():
                    continue
                for i, row in enumerate(rows):
                    if int(row["frame"]) != i:
                        raise InvalidCadence(f"{label} expected frame {i}, got {row['frame']}")
                result = {}
                for field in ("frame_us", "logic_us", "work_us"):
                    vals = sorted(int(row[field]) for row in rows[600:])
                    result[field] = [statistics.median(vals)] + [
                        vals[math.ceil(len(vals)*q)-1] for q in (.95, .99)]
                result["presents"] = sum(int(row["presents"]) for row in rows[600:])
            result["working_MiB"] = inspect_process(proc, set(dlls))
            break
        else:
            raise RuntimeError(f"{label} timed out or exited ({proc.poll()})")
    startup = log.read_bytes()
    if (b"rolled back" in startup or b"focus lost" in startup
            or (b"Native extension loaded" in startup) != bool(dlls)):
        raise RuntimeError(f"focus or extension failure in {label}")
    if trace:
        lines = check.read_bytes().splitlines()[:4800]
        if len(lines) < 4800 or len(lines[-1]) < 18:
            raise RuntimeError("short trace")
        for i in range(2400):
            frame = lines[2*i].split()
            if (frame[:2] != [b"F2", str(i).encode()] or frame[-1] != b"12345"
                    or not lines[2*i+1].startswith(b"E ")):
                raise RuntimeError("unexpected trace frame or seed")
        data = b"\n".join(lines) + b"\n"
        result["sha256"] = hashlib.sha256(data).hexdigest()
        check.write_bytes(data)
    else:
        with (args.out / (label+".csv")).open("w", newline="") as stream:
            writer = csv.DictWriter(stream, fieldnames=rows[0])
            writer.writeheader()
            writer.writerows(rows)
    print(label, result, flush=True)
    return result


def summarize(out, results):
    with (out / "summary.csv").open("w", newline="") as stream:
        writer = csv.writer(stream)
        writer.writerow("mode round frame_p50_us frame_p95_us frame_p99_us logic_p50_us "
                        "logic_p95_us logic_p99_us working_MiB presents".split())
        for mode in MODES:
            for i in range(5):
                row = results[f"cost{i}-{mode}"]
                writer.writerow([mode, i, *row["frame_us"], *row["logic_us"],
                                 row["working_MiB"], row["presents"]])


def verify_traces(out, results):
    # A cross-configuration difference may be intentional. Only reject
    # repeat mismatches or a change caused solely by reversed load order.
    for mode in MODES:
        for other in ([f"trace1-{mode}", "trace0-KP"] if mode == "PK" else [f"trace1-{mode}"]):
            base = f"trace0-{mode}"
            if results[base]["sha256"] == results[other]["sha256"]:
                continue
            a, b = [(out / (key + ".trace")).read_bytes().splitlines() for key in (base, other)]
            line = next(j for j in range(len(a)) if a[j] != b[j])
            raise RuntimeError(f"{base} vs {other} diverged at frame {line//2}: {a[line]} / {b[line]}")


def main():
    parser = argparse.ArgumentParser()
    for name in ("exe", "phobos", "kaleidoscope", "assets", "map", "out"):
        parser.add_argument("--"+name, type=lambda s: Path(s).resolve(), required=True)
    parser.add_argument("--rules", action="store_true", help="add S0 rules to a clean fixture map")
    parser.add_argument("--trace-only", action="store_true",
                        help="isolated single-player traces only, allow another instance, omit cost samples")
    args = parser.parse_args()
    args.out.mkdir(parents=True, exist_ok=False)
    with tempfile.TemporaryDirectory(dir=args.out) as temp:
        directory = Path(temp)
        (directory / "YR-Performance").mkdir()
        for name in MIX:
            shutil.copyfile(args.assets / (name+".mix"), directory / (name+".mix"))
        scenario = args.map.read_bytes()
        if args.rules:
            for line in RULES.splitlines():
                if line.startswith("[") and line.lower().encode() in scenario.lower():
                    raise ValueError("fixture section already present " + line)
            scenario += RULES.replace("\n", "\r\n").encode("ascii")
        (directory / "spawnmap.ini").write_bytes(scenario)
        info = {p.name: digest(p) for p in (args.exe, args.phobos, args.kaleidoscope, args.map,
                *directory.glob("*.mix"), directory / "spawnmap.ini")}
        (args.out / "inputs.json").write_text(json.dumps(info, indent=2))
        results = {}
        for trace, count in ((True, 2), (False, 0 if args.trace_only else 5)):
            for i in range(count):
                for mode in MODES[i:] + MODES[:i]:
                    label = f"{'trace' if trace else 'cost'}{i}-{mode}"
                    try:
                        row = run(args, directory, mode, label, trace)
                    except InvalidCadence as exc:
                        # Never splice together two matches or discard slow frames.
                        print(exc, flush=True)
                        (args.out / (label+".log")).rename(args.out / (label+".rejected.log"))
                        (args.out / (label+".rejected.txt")).write_text(str(exc))
                        row = run(args, directory, mode, label, trace)
                    results[label] = row
                    (args.out / "results.json").write_text(json.dumps(results, indent=2))
        if not args.trace_only:
            summarize(args.out, results)
        verify_traces(args.out, results)


if __name__ == "__main__":
    main()
