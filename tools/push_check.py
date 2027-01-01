# SPDX-License-Identifier: GPL-3.0-or-later
"""Local pre-push checks for the engine or one standalone x64 provider."""

import argparse
from contextlib import contextmanager
import hashlib
import importlib.metadata
import json
import os
from pathlib import Path
import re
import shlex
import shutil
import subprocess
import sys
import time
from xml.etree import ElementTree

ROOT = Path.cwd()
SCRIPT = Path(__file__).resolve()
ENGINE = "engine"
KA = "kaleidoscope"
PH = "phobos"


def require(ok, message):
    if not ok:
        raise RuntimeError(message)


def git(*args):
    return subprocess.check_output(["git", *args], text=True, encoding="utf-8").strip()


def config(key, default=""):
    result = subprocess.run(["git", "config", "--get", key], stdout=subprocess.PIPE,
                            text=True, encoding="utf-8")
    require(result.returncode in (0, 1), "cannot read " + key)
    return result.stdout.strip() or default


def project():
    if (ROOT / "tools/yrpp_sdk.py").is_file():
        return ENGINE
    if (ROOT / "Telescope-x64/CMakeLists.txt").is_file():
        return KA
    if (ROOT / "src/attach_effect.cpp").is_file() and (ROOT / "sdk/attach_effect.h").is_file():
        return PH
    raise RuntimeError("unknown x64 checkout")


def refs(lines, kind):
    """Only verify what is going to the remote. Never test HEAD for another commit."""
    branch = {KA: "refs/heads/port/x64", PH: "refs/heads/phobos-x64"}.get(kind)
    targets = set()
    for line in lines:
        if not line.strip():
            continue
        local, oid, remote, old = line.split()
        require(re.fullmatch(r"(?:[0-9a-f]{40}|[0-9a-f]{64})", oid), "invalid object ID")
        if not int(oid, 16) or (branch and remote != branch):
            continue
        targets.add(git("rev-parse", "--verify", oid + "^{commit}"))
    if targets:
        require(targets == {git("rev-parse", "HEAD")}, "check out the actual push candidate first")
    return bool(targets)


def digest(path):
    with path.open("rb") as f:
        return hashlib.file_digest(f, "sha256").hexdigest()


def identity():
    # The staged tree also identifies the eventual commit when it has exactly these inputs.
    require(not git("diff", "--name-only", "--ignore-submodules=none"), "unstaged changes")
    require(not git("ls-files", "--others", "--exclude-standard"), "untracked inputs")
    return git("write-tree")


def developer_environment():
    if os.name != "nt" or (shutil.which("cl") and os.getenv("VSCMD_ARG_TGT_ARCH") == "x64"):
        return
    locator = Path(os.environ["ProgramFiles(x86)"]) / "Microsoft Visual Studio/Installer/vswhere.exe"
    root = subprocess.check_output([locator, "-latest", "-products", "*", "-utf8", "-requires",
                                    "Microsoft.VisualStudio.Component.VC.Tools.x86.x64",
                                    "-property", "installationPath"], encoding="utf-8").strip()
    setup = Path(root) / "VC/Auxiliary/Build/vcvars64.bat"
    require(setup.is_file(), "x64 MSVC developer environment missing")
    output = subprocess.check_output(
        ["cmd.exe", "/d", "/u", "/c", "call vcvars64.bat >nul && set"],
        cwd=setup.parent, encoding="utf-16le")
    for line in output.splitlines():
        key, _, value = line.partition("=")
        if key.upper() in {"PATH", "INCLUDE", "LIB", "LIBPATH", "VCTOOLSVERSION", "VCTOOLSINSTALLDIR",
                           "WINDOWSSDKVERSION", "WINDOWSSDKDIR", "VSCMD_ARG_TGT_ARCH"}:
            os.environ[key] = value
    require(shutil.which("cl") and os.environ.get("VSCMD_ARG_TGT_ARCH") == "x64", "no x64 cl.exe")


def install(kind, build, cmake):
    require(build.is_dir() and (build / "CMakeCache.txt").is_file(), "configure the build directory first")
    require(cmake.is_file() and cmake.with_name("ctest" + cmake.suffix).is_file(), "CMake/CTest missing")
    hook = Path(git("rev-parse", "--git-path", "hooks/pre-push")).resolve()
    if kind == ENGINE:
        require(SCRIPT == ROOT / "tools/push_check.py", "use the engine's own checker")
        expected = ROOT / "tools/hooks/pre-push"
        require(not config("core.hooksPath") or hook == expected, "preserve existing hooksPath")
        if hook != expected:
            require(not any(p.is_file() and p.suffix != ".sample" for p in hook.parent.glob("*")),
                    "preserve existing Git hooks")
        git("config", "--local", "yr.toolTestsPython", Path(sys.executable).as_posix())
        git("config", "--local", "core.hooksPath", "tools/hooks")
    else:
        require(not config("core.hooksPath"), "refusing to replace a hooksPath")
        hook.parent.mkdir(parents=True, exist_ok=True)
        # Install a self-contained copy. Providers never need the engine checkout at build time.
        copy = hook.with_name("yr-push-check.py")
        marker = "#!/bin/sh\n# yr-x64 pre-push\n"
        require(not hook.exists() or hook.read_text("utf-8").startswith(marker), "existing pre-push hook")
        require(not copy.exists() or hook.is_file(), "existing unowned checker")
        shutil.copyfile(SCRIPT, copy)
        hook.write_text(marker + "exec " + shlex.quote(Path(sys.executable).as_posix()) +
                        ' -B "$(dirname "$0")/yr-push-check.py" --push\n', encoding="utf-8", newline="\n")
        hook.chmod(0o755)
    git("config", "--local", "yr.pushBuild", build.as_posix())
    git("config", "--local", "yr.pushCMake", cmake.as_posix())
    print("Installed local pre-push checks for", kind)


def run(name, command, folder, log, cwd=ROOT):
    with log.open("ab") as out:
        result = subprocess.run(command, cwd=cwd, stdout=out, stderr=subprocess.STDOUT,
                                stdin=subprocess.DEVNULL)
    if result.returncode:
        lines = log.read_text("utf-8", errors="replace").splitlines()
        first = next((line for line in lines if re.search(r"error [A-Z]+\d+|^(ERROR|FAIL):", line)), "")
        print("\n".join([first, *lines[-22:]]), file=sys.stderr)
        raise RuntimeError(f"{name} exited {result.returncode} (see {folder.name}/{log.name})")


def evidence(outputs):
    files = list(outputs)
    require(files, "missing check outputs")
    return {str(p): digest(p) for p in files}


def checked(cache, name, key, action, outputs):
    folder = cache / name
    folder.mkdir(parents=True, exist_ok=True)
    record = folder / "passed.json"
    if record.is_file():
        try:
            receipt = json.loads(record.read_text("utf-8"))
            if receipt["inputs"] == key and receipt["outputs"] == evidence(outputs(folder)):
                print("REUSE", name, flush=True)
                return
        except (OSError, KeyError, ValueError, RuntimeError, TypeError):
            pass
        record.unlink()
    print("RUN", name, flush=True)
    log = folder / "check.log"
    if log.exists():
        log.replace(folder / f"previous-{time.time_ns()}.log")
    action(folder, log)
    require(identity() == key["tree"], "inputs changed during " + name)
    hashes = evidence(outputs(folder))
    temp = folder / "passed.tmp"
    temp.write_text(json.dumps(dict(inputs=key, outputs=hashes), indent=1), encoding="utf-8")
    temp.replace(record)
    print("PASS", name, flush=True)


def tools(folder, log):
    run("tools", [sys.executable, "-B", "-m", "unittest", "discover", "-s", "tools", "-v"],
        folder, log)
    report = log.read_text("utf-8", errors="replace")
    require(re.search(r"Ran [1-9]\d* tests?", report) and re.search(r"^OK\b", report, re.M),
            "incomplete unittest report")
    require("test_standalone_package (" in report, "SDK package test was not collected")
    require(not re.search(r"test_standalone_package .*skipped", report), "SDK consumer was skipped")


def catalogue(folder, log):
    run("api", [sys.executable, "-B", "tools/api_index.py", "--check", "--bundle", folder],
        folder, log)
    data = json.loads((folder / "api-index.json").read_text("utf-8"))
    page = (folder / "index.html").read_text("utf-8")
    embedded = page.split('id="data">', 1)[1].split("</script>", 1)[0]
    require(json.loads(embedded) == data and data["revision"] == git("rev-parse", "HEAD"),
            "API bundle revision or embedded data mismatch")
    require(data["entries"] and data["services"] and data["summary"] in
            (folder / "API-INDEX.md").read_text("utf-8"), "incomplete API bundle")
    run("sdk", [sys.executable, "-B", "tools/yrpp_sdk.py", "--zip", folder / "sdk.zip"], folder, log)


def external_inputs(opts):
    """CMake copies headers and links libraries outside the Git tree."""
    code = Path(opts["TIBSUN_CODE_DIR"])
    require((code / "always.h").is_file(), "missing TibSun headers")
    files = {p for p in code.rglob("*") if p.suffix.lower() in {".h", ".hpp", ".hh", ".inl"} and p.is_file()}
    if opts.get("FFmpeg_ROOT"):
        sdk = Path(opts["FFmpeg_ROOT"])
        require((sdk / "include/libavformat/avformat.h").is_file(), "missing FFmpeg SDK")
        files.update(p for d in ("include", "lib", "bin") for p in (sdk / d).rglob("*") if p.is_file())
        if (sdk / "yr-static.txt").is_file():
            files.add(sdk / "yr-static.txt")
    files.update(Path(opts[k]) for k in ("YR_FXC", "YR_GLB_FXC") if opts.get(k))
    return hashlib.sha256(json.dumps(evidence(files), sort_keys=True).encode()).hexdigest()


def engine_outputs(build, ffmpeg):
    # Extra checks share this build tree. Their binaries are not inputs to these targets.
    game = build / "modern/game"
    release = game / "Release"
    yield build / "Release/yrpp_catalog_check.exe"
    yield game / "shader-tool/Release/yr_build_raster_shaders.exe"
    yield release / "gamemd_x64.exe"
    yield release / "gamemd_x64.exe.verified.sha256"
    if ffmpeg:
        yield release / "yr_ogg_stream_check.exe"
        if (Path(ffmpeg) / "yr-static.txt").is_file():
            yield release / "gamemd_x64.exe.ffmpeg-static.sha256"


def native(cache, kind, key):
    source = ROOT / "Telescope-x64" if kind == KA else ROOT
    build = Path(config("yr.pushBuild", str(source / "build/v145-x64"))).resolve()
    tool = config("yr.pushCMake") or shutil.which("cmake")
    require(tool, "configure yr.pushCMake or put CMake on PATH")
    cmake = Path(tool).resolve()
    ctest = cmake.with_name("ctest" + cmake.suffix)
    settings = build / "CMakeCache.txt"
    require(settings.is_file(), "configure this checkout first and set yr.pushBuild")
    opts = dict(re.findall(r"^(\w+):\w+=(.*)$", settings.read_text("utf-8"), re.M))
    require(Path(opts["CMAKE_HOME_DIRECTORY"]).resolve() == source, "build belongs to another checkout")
    require((opts["CMAKE_GENERATOR"], opts["CMAKE_GENERATOR_PLATFORM"], opts["CMAKE_GENERATOR_TOOLSET"])
            == ("Visual Studio 18 2026", "x64", "v145"), "expected VS2026 x64 v145")
    require(opts.get("BUILD_TESTING") == ("OFF" if kind == KA else "ON") and
            (kind != KA or opts.get("KALEIDO_LOCAL_RULE_TESTS") == "ON"), "test targets not enabled")
    if kind == KA:
        require(Path(opts["TELESCOPE"]).resolve() == ROOT, "standalone build must use its own sources")
    targets = []
    names = []
    if kind == ENGINE:
        require(not opts.get("YR_PHOBOS_DIR") and not opts.get("YR_DILIGENT_DIR"),
                "use a standalone engine build for pre-push checks")
        key = dict(key, external=external_inputs(opts))
        targets = ["yrpp_catalog_check", "yr_game_x64"]
        names = ["yrpp_catalog_check", "yr_game_imports_check"]
        if opts.get("FFmpeg_ROOT"):
            targets.append("yr_ogg_stream_check")
            names.append("yr_ogg_stream_check")
        else:
            print("Local FFmpeg disabled; standalone media and package checks still required in CI.")
    def outputs(folder):
        yield folder / "check.log"
        yield folder / "tests.xml"
        yield settings
        yield from build.rglob("CTestTestfile.cmake")
        if kind == ENGINE:
            yield from engine_outputs(build, opts.get("FFmpeg_ROOT"))
            return
        for file in build.rglob("Release/*"):
            if file.suffix.lower() in (".exe", ".dll", ".sha256") and "CMakeFiles" not in file.parts:
                yield file

    def verify(folder, log):
        run("configure", [cmake, "-S", source, "-B", build], folder, log)
        build_args = ["--target", *targets] if targets else []
        run("build", [cmake, "--build", build, "--config", "Release", "--parallel", "4", *build_args],
            folder, log)
        xml = folder / "tests.xml"
        xml.unlink(missing_ok=True)
        select = ["-R", "^(" + "|".join(names) + ")$"] if names else []
        run("ctest", [ctest, "--test-dir", build, "-C", "Release", "--no-tests=error",
                      "--output-on-failure", "--output-junit", xml, *select], folder, log)
        cases = ElementTree.parse(xml).findall(".//testcase")
        actual = {case.get("name") for case in cases}
        declared = json.loads(subprocess.check_output(
            [ctest, "--test-dir", build, "-C", "Release", *select, "--show-only=json-v1"]))
        require(actual == {test["name"] for test in declared["tests"]}, "CTest result does not cover the plan")
        require(cases and len(actual) == len(cases) and all(c.get("status") == "run" and
                not any(c.find(x) is not None for x in ("failure", "error", "skipped")) for c in cases),
                "missing, skipped or failed native tests")
        if kind == ENGINE:
            require(actual == set(names), "missing engine checks")
            require(external_inputs(opts) == key["external"], "external headers or libraries changed")
            game = build / "modern/game/Release/gamemd_x64.exe"
            image = digest(game)
            for path in engine_outputs(build, opts.get("FFmpeg_ROOT")):
                if path.suffix == ".sha256":
                    require(image == path.read_text("utf-8-sig").strip().lower(),
                            "missing or stale final game verification: " + path.name)
        else:
            dll = "Kaleidoscope-x64.dll" if kind == KA else "Phobos-x64.dll"
            require((build / "Release" / dll).is_file(), "missing " + dll)
            required = {"local_counter_policy", "local_extension"} if kind == KA else {"yr_phobos_check"}
            require(required <= actual, "missing provider checks")
        print(f"{len(cases)} CTest cases passed", flush=True)
    checked(cache, "native", dict(key, build=str(build), cmake=digest(cmake), ctest=digest(ctest)),
            verify, outputs)


@contextmanager
def exclusive(cache):
    # An OS file lock is released even when the user interrupts git push.
    with (cache / "check.lock").open("a+b") as f:
        f.seek(0)
        if os.name == "nt":
            import msvcrt
            msvcrt.locking(f.fileno(), msvcrt.LK_NBLCK, 1)
        else:
            import fcntl
            fcntl.flock(f.fileno(), fcntl.LOCK_EX | fcntl.LOCK_NB)
        yield


def validate(kind, staged):
    # Keep nested Git repositories in the tests independent of the parent hook's index.
    tree = identity()
    sha = git("rev-parse", "HEAD")
    if not staged:
        require(tree == git("rev-parse", "HEAD^{tree}"), "staged changes do not match the push")
    cache = Path(git("rev-parse", "--git-path", "yr-checks")).resolve()
    cache.mkdir(parents=True, exist_ok=True)
    print(f"{kind} check {tree[:12]} (logs under Git's yr-checks directory)", flush=True)
    with exclusive(cache):
        validate_locked(kind, staged, tree, sha, cache)


def validate_locked(kind, staged, tree, sha, cache):
    for name in git("rev-parse", "--local-env-vars").splitlines():
        os.environ.pop(name, None)
    os.environ.update(PYTHONDONTWRITEBYTECODE="1", PYTHONUTF8="1")
    developer_environment()
    cl = shutil.which("cl")
    key = dict(tree=tree, root=str(ROOT), runner=digest(SCRIPT), python=digest(Path(sys.executable)),
               compiler=digest(Path(cl)) if cl else "", env={k: os.environ.get(k) for k in
               ("INCLUDE", "LIB", "LIBPATH", "VCToolsVersion", "WindowsSDKVersion", "PYTHONPATH", "PATH",
                "CL", "_CL_", "LINK", "_LINK_", "CTEST_PARALLEL_LEVEL")})
    failures = []
    if kind == ENGINE:
        key["packages"] = {name: importlib.metadata.version(name)
                           for name in ("tree-sitter", "tree-sitter-cpp", "capstone", "pefile")}
        try:
            checked(cache, "tools", key, tools, lambda p: [p / "check.log"])
        except (RuntimeError, OSError) as error:
            failures.append(str(error))
        if not staged:
            try:
                checked(cache, "api", dict(key, revision=sha), catalogue,
                        lambda p: [p / f for f in ("check.log", "api-index.json", "index.html",
                                                     "API-INDEX.md", "sdk.zip")])
            except (RuntimeError, OSError) as error:
                failures.append(str(error))
    require(not failures, ", ".join(failures))
    if not staged:
        native(cache, kind, key)
        require(git("rev-parse", "HEAD") == sha, "HEAD moved during checks")
    require(identity() == tree, "worktree changed during checks")


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    mode = cli.add_mutually_exclusive_group()
    mode.add_argument("--push", action="store_true", help="read pre-push refs from stdin")
    mode.add_argument("--tools", action="store_true", help="check the staged tools before committing")
    mode.add_argument("--install", action="store_true", help="install in this checkout only")
    cli.add_argument("--build-dir", type=Path)
    cli.add_argument("--cmake", type=Path)
    args = cli.parse_args()
    kind = project()
    if args.install:
        require(args.build_dir and args.cmake, "provide --build-dir and --cmake")
        install(kind, args.build_dir.resolve(), args.cmake.resolve())
    elif not args.push or refs(sys.stdin, kind):
        validate(kind, args.tools)


if __name__ == "__main__":
    try:
        main()
    except (RuntimeError, OSError, ValueError, KeyError, subprocess.CalledProcessError,
            importlib.metadata.PackageNotFoundError, ElementTree.ParseError) as e:
        sys.exit(f"push-check blocked: {e}")
