# Modern Windows build baseline

The game port targets x64. The original x86 engine is the behavioral
reference. The Win32 CMake preset runs the existing standalone comparisons.

Install Visual Studio 2026 with the Desktop development with C++ workload,
the v145 toolset for each architecture you plan to build, and a Windows SDK.
Use CMake 4.2 or newer. In Developer PowerShell, use `cmake --version` and
`cmake --list-presets` to check the CMake installation. See the
[native Bink setup](README.md) to enable Bink playback in the x64 build.

From the repository root, prepare the reference headers at the revision used
by the original build. This is the only reference checkout needed for the
modern test targets.

```powershell
$tibsunRevision = 'dbfbfbfaac40364ce7e1cd8fad7bcade5c6fb0d4'
New-Item -ItemType Directory -Force reference | Out-Null
git clone --filter=blob:none --no-checkout https://github.com/OpenTS-Developers/TibSun.git reference/tibsun
git -C reference/tibsun checkout --detach $tibsunRevision
git -C reference/tibsun rev-parse HEAD
```

For an existing checkout at that revision, pass its `code` directory as
`-DTIBSUN_CODE_DIR=<checkout>/code` during configuration.

```powershell
cmake --preset v145-win32
cmake --build --preset v145-win32
ctest --preset v145-win32

cmake --preset v145-x64
cmake --build --preset v145-x64
ctest --preset v145-x64
```

For a build outside the checkout, add `-B <directory>` to the configure command.
Use `cmake --build <directory> --config Release` and
`ctest --test-dir <directory> -C Release --output-on-failure` for that directory.
Use a separate directory for each architecture.

## Native regression builds

For a configured x64 build, choose the configuration that produced the game
objects. The native Ares script builds the game first unless given `-SkipBuild`.
Debug uses the debug runtime and keeps assertions enabled.

```powershell
.\tools\test-native-ares.ps1 -BuildDir build/v145-x64 -Configuration Debug
```

For a copied build, keep the matching `modern/game/yr_game_x64-<configuration>.objects`
file. It lists the target's object files so an old OBJ left in the directory
cannot enter the link. Older builds can use the MSBuild tracking log or project
instead. If a snapshot only has objects, use a clean snapshot.

To run the standalone speech, radio and glyph tests, use an x64 Visual Studio
developer shell after building `yr_game_x64` in Release.

```powershell
$build = 'build/v145-x64'
.\modern\vox_queue_check.ps1 -LegacyHeaders "$build/legacy-headers" -OutputDirectory "$build/voice-check"
.\modern\game\check_radio_messages.ps1 -BuildDirectory $build
.\modern\display\check\check_battlefield_anim.ps1 -BuildDirectory $build -OutputDirectory "$build/glyph-check" -Fixture glyph_mask_check
```

## Python tool tests on Windows

When a commit changes Python files under `tools/`, the repository hook runs
the same unit tests as the Windows and Ubuntu jobs. On Windows the hook uses
`.venv/Scripts/python.exe` when present, then tries `uv` or `python3`.
To set up a checkout with Python 3.12, run these commands from the repository root.

```powershell
python -m venv .venv
.\.venv\Scripts\python.exe -m pip install capstone pefile tree-sitter tree-sitter-cpp
.\.venv\Scripts\python.exe -m unittest discover -s tools
```

Journal imports and landing share a writer lock. On Windows the ignored
`.ra2-tables.lock` file can stay in the table directory between runs. The
operating system releases the lock when the writer closes its handle.

## Verified baseline

At `dff6501b`, both presets configured and built from empty directories with
Visual Studio 2026, MSVC 19.51.36263.0, Windows SDK 10.0.26100.0, and
CMake 4.3.1-msvc1. Each Release configuration passed all five CTest tests.
The x64 build at that revision also produced the Win32 Bink helper.

These tests ran without a retail executable, game resources, a Bink DLL, or
Syringe. They covered the standalone CMake targets available at that revision.
