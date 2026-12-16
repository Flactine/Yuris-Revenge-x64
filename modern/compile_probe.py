#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Compile each reconstructed game input independently with the v145 toolset."""

import argparse
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
import json
import os
from pathlib import Path
import re
import shutil
import subprocess

from source_inventory import ROOT, SOURCE_KINDS, game_sources


PRESETS = {"Win32": "v145-win32", "x64": "v145-x64"}
DIAGNOSTIC = re.compile(r"\b(?P<severity>fatal error|error|warning)\s+(?P<code>[A-Z]+\d+):", re.I)
POINTER_CODES = {"C4302", "C4311", "C4312"}
POINTER_ABI = re.compile(
    r"\b(?:DLGPROC|WNDPROC|LPTIMECALLBACK|U?INT_PTR|U?LONG_PTR|DWORD_PTR"
    r"|GWL_(?:HWNDPARENT|HINSTANCE|USERDATA|WNDPROC)|DWL_(?:MSGRESULT|DLGPROC|USER))\b"
)
CPP_FLAGS = ("/nologo", "/c", "/MD", "/O2", "/std:c++20", "/EHsc", "/W3", "/FC", "/Zc:strictStrings-",
             "/DNDEBUG", "/DWIN32", "/DYR_MODERN_BUILD", "/D_CRT_SECURE_NO_WARNINGS", "/D_CRT_NONSTDC_NO_WARNINGS")


def run(command, env):
    result = subprocess.run(list(map(str, command)), cwd=ROOT, env=env,
                            stdout=subprocess.PIPE, stderr=subprocess.STDOUT, check=False)
    try:
        output = result.stdout.decode("utf-8-sig")
    except UnicodeDecodeError:
        output = result.stdout.decode("oem", errors="replace")
    return result.returncode, output


def diagnostics(output):
    for line in output.splitlines():
        match = DIAGNOSTIC.search(line)
        if match:
            yield match["severity"].lower(), match["code"].upper(), line.strip()


def error_category(source, code, message):
    if code in {"C1083", "RC1015", "A1000"}:
        return "missing include or input"
    if code.startswith(("D", "LNK", "RC")) or code in {"C1107", "C1853", "C1900"}:
        return "tool or dependency"
    if source.suffix == ".asm" or code == "C4235" or (code.startswith("C24") and "asm" in message.lower()):
        return "assembly"
    if code in POINTER_CODES or POINTER_ABI.search(message):
        return "pointer width or callback ABI"
    return "C++ language or API compatibility" if code else "tool or dependency"


def probe_command(source, artifact, compiler, assembler, resources, headers, tibsun, arch):
    if source.suffix == ".cpp":
        return [compiler, *CPP_FLAGS, f"/I{headers}", f"/I{headers / 'vqalib'}", f"/I{ROOT / 'modern'}",
                f"/Fo{artifact}", source]
    if source.suffix == ".asm":
        flags = ("/coff", "/Cx") if arch == "Win32" else ()
        return [assembler, "/nologo", "/c", *flags, f"/I{tibsun}", f"/Fo{artifact}", source]
    return [resources, "/nologo", f"/fo{artifact}", source]


def probe(source, output, tools, headers, tibsun, arch, env):
    path = source.relative_to(ROOT)
    artifact = output / "objects" / path.with_suffix(path.suffix + (".res" if path.suffix == ".rc" else ".obj"))
    log_path = output / "logs" / path.with_suffix(path.suffix + ".log")
    artifact.parent.mkdir(parents=True, exist_ok=True)
    log_path.parent.mkdir(parents=True, exist_ok=True)
    command = probe_command(source, artifact, *tools, headers, tibsun, arch)
    exit_code, log = run(command, env)
    log_path.write_text(log, encoding="utf-8")
    row = {"source": path.as_posix(), "kind": SOURCE_KINDS[source.suffix],
           "exit_code": exit_code, "log": log_path.relative_to(output).as_posix()}
    entries = list(diagnostics(log))
    width = next((line for _, code, line in entries if code in POINTER_CODES), None)
    if width:
        row["first_pointer_diagnostic"] = width
    if exit_code == 0 and artifact.is_file():
        row["status"] = "compiled"
        return row

    first = next(((code, line) for severity, code, line in entries if severity != "warning"), None)
    code, message = first or (None, f"No recognized error message (exit code {exit_code}). See the source log.")
    row.update(status="failed", category=error_category(source, code or "", message),
               first_error_code=code, first_error=message)
    return row


def configure(output, arch, tibsun, env):
    build = output / "configure"
    command = ["cmake", "--preset", PRESETS[arch], "-B", build, "-DBUILD_TESTING=OFF", f"-DTIBSUN_CODE_DIR={tibsun}"]
    # MSBuild's compiler discovery output can lose non-ASCII characters when
    # decoded by CMake. Pass the developer shell's path as one Unicode argument.
    cl = shutil.which("cl.exe", path=env.get("PATH"))
    if cl and not cl.isascii():
        command.append(f"-DCMAKE_CXX_COMPILER:FILEPATH={cl}")
    exit_code, log = run(command, env)
    (output / "configure.log").write_text(log, encoding="utf-8")
    if exit_code != 0:
        raise ValueError(f"CMake could not configure {arch}. See {output / 'configure.log'}.")
    compiler_files = sorted(build.glob("CMakeFiles/*/CMakeCXXCompiler.cmake"))
    if not compiler_files:
        raise ValueError("CMake did not report the selected C++ compiler.")
    text = compiler_files[-1].read_text(encoding="utf-8")
    settings = dict(re.findall(r'^set\((CMAKE_CXX_COMPILER(?:_VERSION)?) "([^"]+)"\)$', text, re.M))
    if not {"CMAKE_CXX_COMPILER", "CMAKE_CXX_COMPILER_VERSION"} <= settings.keys():
        raise ValueError("Could not read the C++ compiler and version selected by CMake.")
    compiler = Path(settings["CMAKE_CXX_COMPILER"])
    assembler = compiler.with_name("ml.exe" if arch == "Win32" else "ml64.exe")
    resources = shutil.which("rc", path=env.get("PATH"))
    if not compiler.is_file() or not assembler.is_file() or resources is None:
        raise ValueError("Missing MSVC, MASM, or the Windows SDK resource compiler.")
    return build / "legacy-headers", (compiler, assembler, resources), settings["CMAKE_CXX_COMPILER_VERSION"]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--arch", choices=PRESETS, required=True)
    parser.add_argument("--output", type=Path, required=True, help="new directory for objects, logs and report")
    parser.add_argument("--tibsun", type=Path, default=ROOT / "reference/tibsun/code")
    parser.add_argument("--jobs", type=int, default=4)
    parser.add_argument("--source", action="append", type=Path, help="probe only this game source; can be repeated")
    args = parser.parse_args()

    env = os.environ.copy()
    expected = {"x86"} if args.arch == "Win32" else {"x64", "amd64"}
    if env.get("VSCMD_ARG_TGT_ARCH", "").lower() not in expected:
        parser.error(f"Use Visual Studio Developer PowerShell for {args.arch}.")
    if args.jobs < 1:
        parser.error("--jobs must be positive.")
    env.update(VSLANG="1033")
    for name in ("CL", "_CL_", "ML", "ML64"):
        env.pop(name, None)

    sources = game_sources()
    if args.source:
        selected = {(ROOT / path).resolve() for path in args.source}
        unknown = selected - set(sources)
        if unknown:
            parser.error("Unknown game sources: " + ", ".join(map(str, sorted(unknown))))
        sources = [source for source in sources if source in selected]

    output = args.output.resolve()
    tibsun = args.tibsun.resolve()
    if not (tibsun / "always.h").is_file():
        parser.error("--tibsun must point to the reference checkout's code directory.")
    try:
        output.mkdir(parents=True, exist_ok=False)
        headers, tools, compiler_version = configure(output, args.arch, tibsun, env)
        rows = []
        with ThreadPoolExecutor(max_workers=args.jobs) as executor:
            results = executor.map(lambda source: probe(source, output, tools, headers, tibsun, args.arch, env), sources)
            for row in results:
                rows.append(row)
                if len(rows) % 50 == 0:
                    print(f"{args.arch}: {len(rows)}/{len(sources)} inputs", flush=True)
        counts = Counter(row.get("category", "compiled") for row in rows)
        report = {"architecture": args.arch, "compiler": str(tools[0]), "compiler_version": compiler_version,
                  "cpp_flags": CPP_FLAGS, "counts": dict(sorted(counts.items())), "sources": rows}
        (output / "report.json").write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    except (OSError, ValueError) as error:
        parser.error(str(error))
    print(f"{args.arch}: {counts['compiled']}/{len(rows)} compiled. See {output / 'report.json'}.")
    return int(counts["compiled"] != len(rows))


if __name__ == "__main__":
    raise SystemExit(main())
