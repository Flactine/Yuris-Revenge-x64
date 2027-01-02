# Yuri's Revenge x64

> [Phase 6 handoff and migration ledger](modern/phase6/README.md)

[简体中文](README.zh-CN.md)

Yuri's Revenge x64 rebuilds the `gamemd.exe` engine from *Command & Conquer: Red Alert 2 — Yuri's Revenge* as a native Windows x64 program. The project uses Visual Studio 2026 and the MSVC v145 toolset. Its goals include native GPU rendering and a documented API for mods.

The project currently builds a standalone `gamemd_x64.exe` for testing campaigns and skirmishes. The default renderer prefers Direct3D 11 hardware. The CPU renderer can display the game with Direct3D 9 or Windows GDI without a Direct3D 11 device or runtime.

Start with the [native C++ API quickstart (简体中文)](modern/COMMON-API-QUICKSTART.md) to build and test a small gameplay rule. For a separate development DLL, see the [x64 extension host](modern/README.md#native-x64-extension-host).

## Officially supported open-source extensions

The Yuri's Revenge x64 project supports these two optional extensions. Each can be built and installed independently.

| Repository | What it adds |
| --- | --- |
| [Phobos-x64 · `phobos-x64` branch](https://github.com/wenrui1245/Phobos-Recloud/tree/phobos-x64) | Phobos gameplay and UI features for the x64 engine, including Attach Effects, projectile trajectories, superweapons and unit displays. |
| [Rename.dll · rename-x64](https://github.com/wenrui1245/rename-x64) | Reads `Rename.ini` at startup to set the game window title, replace the `md` suffix in names such as `rulesmd.ini` and `expandmd01.mix`, or select individual filenames. |

## Project developers

- [凌风之云awa (@wenrui1245)](https://github.com/wenrui1245)
- [小行星 (@AGAGUGUG)](https://github.com/AGAGUGUG)

The project builds on the reconstructed engine from [gibbo101/ra2-decomp](https://github.com/gibbo101/ra2-decomp).

## Build on Windows

Install Git, [Visual Studio 2026](https://visualstudio.microsoft.com/) with the **Desktop development with C++** workload, the **MSVC v145 x64** toolset, a Windows SDK, and **CMake 4.2 or later**. Run the following in Developer PowerShell for Visual Studio.

```powershell
git clone --branch modern/x64 https://github.com/wenrui1245/Yuris-Revenge-x64.git
Set-Location Yuris-Revenge-x64

New-Item -ItemType Directory -Force reference | Out-Null
git clone --filter=blob:none --no-checkout https://github.com/OpenTS-Developers/TibSun.git reference/tibsun
git -C reference/tibsun checkout --detach dbfbfbfaac40364ce7e1cd8fad7bcade5c6fb0d4

cmake --preset v145-x64
cmake --build --preset v145-x64 --target yr_game_x64
```

The executable is at `build/v145-x64/modern/game/Release/gamemd_x64.exe`. If you already have the pinned TibSun checkout, pass its `code` directory to CMake as `-DTIBSUN_CODE_DIR=<checkout>/code`.

To build and run the automated tests, use `cmake --build --preset v145-x64` followed by `ctest --preset v145-x64`.

### Debug in Visual Studio

Regenerate the solution with the path to your installed game data.

```powershell
cmake --preset v145-x64 "-DYR_GAME_DATA_DIR=C:/Games/YurisRevenge"
```

Open `YurisRevenge-x64.slnx` in the repository root with Visual Studio 2026, select **RelWithDebInfo | x64**, set `yr_game_x64` as the startup project, and press **F5**. This tracked solution references the CMake-generated game projects with relative paths. Run the configure command above after a fresh checkout or after cleaning `build`. The startup project runs the executable from the build directory and reads MIX, INI, and other game files from `YR_GAME_DATA_DIR`. When using a shared FFmpeg SDK, the debugger adds the SDK's `bin` directory to the process PATH.

To work with all automated test projects, open the generated `build/v145-x64/yr_modern.slnx` instead.

## Automatic builds

Every push runs the [native x64 build workflow](.github/workflows/build-x64.yml) on GitHub Actions with VS2026/v145. Download the dated game ZIP from **Artifacts**. It includes an EXE with built-in Bink and Ogg decoding. The ZIP includes the matching PDB and build.txt with the Git revision and file hashes. Source and log artifacts are available separately. [CI details](modern/CI.md)

## Run the game

1. Make a separate copy of an installed *Yuri's Revenge* 1.001 game directory, including its MIX archives and other assets.
2. Copy `gamemd_x64.exe` into that directory and launch it directly. The repository provides the engine source. Use your own installed game assets at runtime.

### Crash reports

When the game catches a fatal error, it writes `Debug\except.txt` and asks in English or Chinese whether to create a local minidump. Choose **Yes** to save `crash.dmp`, the report and the current session's log (when available) in `Debug\snapshot-YYYYMMDDhhmmssfff`. **Open Debug folder** opens the parent directory. Nothing is uploaded. Logs and dumps can contain private data, so share the folder privately with the author. [Troubleshooting and symbols](modern/EXCEPTION-REPORT.md)

### Launch games from CnCNet

Place `gamemd_x64.exe` in a test installation. Edit the existing `[Settings]` in `Resources\ClientDefinitions.ini`. This example uses the WD launcher name. Keep any additional required assets and client checks for your installation.

```ini
[Settings]
GameExecutableNames=gamemd_x64.exe
GameLauncherExecutableName=
ExtraCommandLineParams=
RequiredFiles=gamemd_x64.exe
CompatibilityCheckExecutables=WDLauncher.exe,gamemd_x64.exe
```

Restart the client. It writes `spawn.ini` and passes `-SPAWN` automatically. Run `.\gamemd_x64.exe -SPAWN` in the same directory to retest that request. The process exits after one game so the client can resume. Double-clicking the executable still opens the main menu.

Some older clients pin the game to a single logical processor. If the game stutters only when launched by the client, set `SingleCoreAffinity=false` in the active renderer section (for example, `[CnC_DDraw]`) in `Resources\Renderers.ini`. Fully exit and restart the client. The client applies this setting before the game starts.

- Skirmishes support one local player or observer and up to seven AI opponents, with countries, colors, handicaps, teams, starts and common match settings. Native lobby-dependent cooperative and siege modes and unavailable modes fall back to Battle.
- Campaign launches play one requested mission. Client launches save and load `Saved Games\*.SAV` in the current x64 save format. Standalone launches keep using the game directory.
- Offline client games rotate `AUTOSAVE1.SAV` through `AUTOSAVE5.SAV` every 7,200 simulation frames by default. Under `[Settings]`, set `AutoSaveInterval` or `AutoSaveCount` to `0` to disable periodic saves. `NextAutoSaveNumber` starts at `0`. `DisableSaveLoad=yes` disables saving and loading in new offline games.
- New multiplayer games require the same x64 build, map and rules on every machine. Use the same protocol on all peers (`Protocol=2` by default or `Protocol=0` for dynamic timing), a shared seed and game ID, and assigned countries and colors. The launcher can specify direct IPv4 endpoints or a tunnel. Two local clients have been tested. Separate machines and public servers still need verification.
- In `[CreditsFactor]`, `Multi2=1.5` gives the second slot 1.5 times the starting `Credits`, rounded down. Network games order humans by ascending color ID, followed by AI players.
- In `[Settings]`, `DefeatedBecomesObserver=yes` promotes a defeated player to observer if play continues. `ContinueWithoutHumans=yes` keeps the remaining AI players fighting after the last human falls. Both default to off. Initial spectators can still watch the AI finish.
- Hosts and guests can observe the same match. Each observer counts toward the eight slots and joins synchronization without reserving a map start or appearing in the score table. Multiple observers still need live multiplayer testing.
- Multiplayer saves are experimental. Resume with the original roster and each player's own save from the same frame. The client can change addresses and ports. Live multi-PC testing is pending.
- This path runs without Syringe or 32-bit plugins. Mixed x86/x64 games, legacy replays and client achievement reporting are unsupported.

### Renderer selection

Set `Renderer` under `[Video]` in `RA2MD.ini` and restart the game.

- `Auto` (default) tries Direct3D 11 hardware at feature level 11_0 or higher. If it succeeds, calibration can still select CPU battlefield drawing while keeping that display device.
- `GPU` prefers the same hardware without choosing CPU based on performance. Both modes fall back to CPU output if hardware initialization fails.
- `CPU` skips Direct3D 11 from the first window. The game draws in RGB565 and presents through Direct3D 9, with GDI as a fallback. The game retains RGB888 and effect preferences for the next compatible session.

Whenever the CPU draws the battlefield, including automatic fallback, extra visual effects such as dynamic shadows and weather are disabled. The effects panel (**Home** in a match or **Ctrl+Home** in a replay) is only available during GPU rendering.

Launchers and third-party extensions can have their own graphics requirements.

### Optional Bink video playback

Build the small static FFmpeg 8.1.4 SDK once to include Bink 1 movies and Ogg Vorbis music in `gamemd_x64.exe`. Run these commands at the repository root with Git for Windows and the x64 Visual Studio toolchain installed.

```powershell
pwsh -NoProfile -File .\tools\build-ffmpeg-static.ps1
cmake --preset v145-x64 "-DFFmpeg_ROOT=$PWD/reference/ffmpeg-static"
cmake --build --preset v145-x64 --target yr_game_x64
```

The resulting EXE needs no FFmpeg DLLs. A fresh configure picks up the local static SDK automatically. Reconfigure existing build trees explicitly as shown above, or set `-DFFmpeg_ROOT=` to disable both decoders. [Build options and offline inputs](modern/README.md)

To make a game ZIP with the matching notices, double-click `package_x64.cmd` in the repository root. [Offline packaging](modern/OFFLINE-PACKAGE.md)

### In-game performance display

Press the **~ key** below Esc without Shift during a match. The first press shows current and match-average FPS in the lower left. The second adds 1% Low, the third adds CPU, memory and GPU usage, and the fourth hides the display. Rebind `FPSCounter` under Development in the keyboard settings. Existing bindings take priority.

The third view measures the game process only. CPU shows its share of total processor capacity. RAM shows its resident working set in MiB and as a percentage of physical memory. GPU shows the game's highest engine utilization on the active graphics adapter. The CPU and GPU rows include the hardware models. Each metric changes independently from green to yellow to red on a translucent black background. A gray `--` means the reading is unavailable or still warming up.

### Battlefield zoom

In an x64 match, roll the wheel up over the battlefield to zoom in or down to zoom out. Each notch changes zoom by 25 percentage points between 50% and 200%. Double-click the middle mouse button to return to 100%. The camera keeps the map position under the pointer fixed where map boundaries permit.

The view changes smoothly. The sidebar keeps its own scale and wheel controls, and the bottom command bar stays the same size. Zoom resumes after a pause or scripted camera sequence. Loading a save resets it to 100%. The render buffer budget limits how far you can zoom out at high resolutions. At 3840×2160 the widest view is typically 75%.

### Sidebar scale

The match sidebar can be enlarged. Add a percentage to `RA2MD.INI` beside the game directory's `gamemd_x64.exe`:

```ini
[Video]
SidebarScale=150
```

`100` is the original 168-pixel sidebar and the default; `200` is twice that size, and any whole percentage from 100 to 200 is accepted. The sidebar keeps its original layout and is composited at that percentage, so the radar, cameos, money and buttons grow together while the battlefield and command bar take the remaining width. On a screen too short for two cameo rows the client lowers the size automatically. The value is read at startup, so restart the game after editing it. While a paused dialog is open, its backdrop still draws the original-size sidebar artwork.

### Sidebar columns

The build list can show three to five cameos per row. Add it to `RA2MD.INI`:

```ini
[Video]
SidebarColumns=3
```

`2` is the original two-column layout and the default. `3` to `5` shrink each cell with its picture, labels and progress clock; the sidebar width, battlefield, radar and command bar stay where they are. Other values read as `2`. Scrolling, hover, clicks and tooltips follow the smaller cells. Observer lists keep the original layout. The value is read at startup, so restart the game after editing it. With `SidebarScale` above 100, a grid of three or more columns is composed at the final screen resolution, so each cameo is scaled only once from its native artwork and the icons stay sharp; the sidebar header, tabs, radar and tooltips still follow the whole-sidebar scale.

### Modern controls

Units and buildings can use modern RTS mouse controls. Add the option to `RA2MD.INI` beside the game directory's `gamemd_x64.exe`:

```ini
[Options]
RightClickCommand=yes
```

`no` is the default and keeps the original controls. With the option on, the left mouse button selects a unit or building and drags a selection box; left-clicking open ground clears the selection, while Shift-left-clicking keeps it. The right mouse button issues the current selection's contextual order: move, attack, enter, capture, harvest, repair, deploy an already selected deployable unit, or make an already selected building primary. Right-clicking never selects anything, and in normal play it does not clear the selection. Right-dragging still pans the camera. Double-left-clicking a unit within the system double-click time selects your visible units of the same type by the game's type-select rule; Shift adds them to the current selection. Outside Planning Mode, the minimap keeps its original handler with the buttons swapped: left-click recenters the camera and right-click sends the selected units to that location. While Planning Mode is held (Z by default), left-click keeps its original order behavior and right-click issues the same orders, on both the battlefield and the minimap. Placement, repair, sell, power, waypoint, beacon, superweapon targeting and attack-move modes keep their original behavior. To deploy a unit or make a building primary, select it first and then right-click it. The value is read at startup, so restart the game after editing it.

### Health bar display

Set the display mode in `RA2MD.INI` next to `gamemd_x64.exe` and restart the game.

```ini
[Options]
HealthBarMode=1
```

Selected objects keep their normal bars. For unselected objects, `0` (default) shows bars on hover, `1` also shows bars on visible units and buildings, and `2` limits automatic bars to damaged units and buildings. Hover still works in all three modes. Automatic bars exclude disguised and hidden objects. Values are clamped to 0–2.

## Editable LLF text

Save `stringtable00.llf` as UTF-8 with or without a BOM in the game directory or a MIX mounted at language initialization. Restart the game after editing. Keep the base `ra2md.csf`. No extra DLL is required.

```yaml
# The first colon followed by a space separates the key from its value.
Name:Example: Dawn
Brief:Example: >-
  Move to the designated area.
  Objective: Protect the building. # inline comment
    [color=#FFAA00]Watch the clock[/color]
Tip:Example: First line
  Second line
```

- The engine loads all CSFs first, then `stringtable00.llf` through `stringtable99.llf` in ascending order. Gaps are allowed. Loose files take precedence over MIX entries of the same filename. Later tables override earlier labels, so even LLF 00 overrides CSF 99.
- Two leading spaces start a new line in the current value. Additional indentation is preserved. `>-` is optional and clears the value if used alone without continuations. Empty lines are ignored. Use a line containing two spaces to insert a blank line.
- A `#` at the start of a line or after a space begins a comment. Write `\#` there for a literal hash. `[color=#FFAA00]` needs no escaping.
- CSF limits apply to keys (255 bytes, ASCII case-insensitive) and the combined table (20,000 values). UTF-8 values need suitable font coverage. Keep format placeholders such as `%s` and `%d` intact.
- Duplicate labels in one file generate warnings. The last valid value wins. Invalid UTF-8 in a value or continuation discards that record and preserves any earlier value. When LLF files are present, `YR-LLF.log` in the game directory lists record counts and the first 100 warnings per file with line numbers.

## Smooth text on x64

Create `YR-Font.ini` in the game directory and restart the game to enable DirectWrite for text drawn through the main game font.

```ini
[Font]
Enabled=1
Family=Microsoft YaHei UI
File=
FaceIndex=0
Weight=400
LegacyWidths=0
```

- Set `File=Fonts\MyFont.ttf` to use a local TTF, OTF or TTC without installing it. `FaceIndex` selects a face starting at zero. Paths can contain Chinese characters and spaces. Save the INI as UTF-8 with or without a BOM, or UTF-16 LE with a BOM. Invalid UTF-8 falls back to the system code page.
- Missing characters fall back to the installed `Family` at the requested `Weight` (1–999), then to `GAME.FNT`. Keep the original font for line height and fallback. Artwork containing baked-in text stays unchanged.
- Natural widths can change wrapping. Set `LegacyWidths=1` for layouts that need the old character widths. Set `Enabled=0` or remove the INI to restore bitmap text.

### Combining fonts on one line

Use this standalone example to map Latin letters, digits, Chinese characters and punctuation without editing each CSF entry. Each alias in `[Fonts]` accepts an installed family or a path relative to the game directory, such as `Chinese=Fonts\中文 字体.ttf`. Unmapped categories use `Default`. Missing glyphs fall back to the main font.

```ini
[Font]
Enabled=yes
Default=Chinese

[Fonts]
Chinese=Microsoft YaHei UI
English=Segoe UI
Number=Consolas
Title=Georgia

[Font.Chinese]
Size=16
Weight=400

[FontMapping]
Chinese=Chinese
Latin=English
Digits=Number
Punctuation=Chinese

[TextStyle.Warning]
Font=Chinese
Color=255,70,70
Size=18
Bold=yes
Shadow=yes
```

A CSF or LLF value can contain `[Warning]Alert[/Warning] [font=Title][i]Power[/i][/font] [color=#FFAA00]350/620[/color]`. Other tags include `[b]bold[/b]`, `[shadow]shadow[/shadow]` and `[size=20]Title[/size]`. Close nested tags in reverse order or use `[reset]` to clear them together. Sizes range from 4 to 64. Fixed controls can clip oversized text. Chat and player names keep literal brackets.

### Rich text in CSF and LLF

Both bitmap and vector fonts support rich text in translated values without a separate switch. These examples use LLF. In a CSF editor, enter just the value.

```yaml
Brief:Bridge: [bg=#173653][color=#FFDC70][b]Primary objective[/b][/color][/bg][br]Hold the [u]east bridge[/u].
Info:Price: Cost[tab][s]1200[/s] [color=#66FF99]900[/color]
```

| Tag | Effect |
| --- | --- |
| `[u]text[/u]`, `[s]text[/s]` | Underline or strike through text in the current text color |
| `[bg=#173653]text[/bg]` | Fill the background of the marked span on each wrapped line. Decimal RGB such as `23,54,83` also works |
| `[br]`, `[tab]` | Start a new line or advance to the next tab stop |
| `[style=Warning]Alert[/style]` | Apply `[TextStyle.Warning]` from `YR-Font.ini`. The shorthand `[Warning]Alert[/Warning]` also works |
| `[[b]example[[/b]` | Display `[b]example[/b]` literally |

Presets also accept `Background=#173653`, `Underline=yes` and `Strike=yes`. Nest up to 16 levels and keep format placeholders intact, for example `[b]%s[/b]`. Styling applies to localized strings rendered with the main game font.

When vector fonts are disabled or unavailable, the game uses `GAME.FNT`. In bitmap mode, `[font=...]` keeps the same face and preserves other styles. `[size=...]` uses nearest-neighbor scaling and `[i]` slants the pixel rows. Missing characters still use the original placeholder.

#### Inline icons and gradients

```yaml
Info:Power: [pcx=power.pcx,16] Power [gradient=#8EEDFF,#3080FF]+200[/gradient]
Info:Rank: [shp=rank.shp,1,cameo.pal,18] [b]Promoted[/b]
```

Use filenames from the game directory or a loaded MIX. Rich text icons use palette index 0 for transparency in 8-bit indexed PCX and TS/RA2 SHP. For 24-bit RGB PCX icons, black is transparent after conversion to game color depth. SHP arguments are filename, zero-based frame, palette and height. The defaults are frame 0 and `cameo.pal`. Use `unit~~~.pal` for the current theater.

Source canvases can be up to 512×512. Display height defaults to 16 pixels and accepts 4 to 64. Width scales proportionally up to 128 pixels. Icons wrap, clip and reveal as a single character. Missing resources and unavailable frames take no space. Gradients advance per non-space letter and retain their positions across line breaks and partial reveals. Icons keep their own colors.

Define reusable names in `YR-Font.ini` to write `[icon=Rank] [Gold]Promoted[/Gold]` in translations. A font session supports up to 512 distinct icon specifications.

```ini
[Icons]
Power=power.pcx,16
Rank=rank.shp,1,cameo.pal,18

[TextStyle.Gold]
Color=#FFF4A8
GradientEnd=#FF8A30
Bold=yes
```

Use UTF-8 for loose file paths and for map and player names in `spawn.ini`. Existing filename limits still apply. In-game player slots hold up to 19 UTF-16 code units. Narrow names in legacy packets hold at most 19 bytes and stop at a complete UTF-8 character.

## Mod support

See the [mod migration guide (Chinese)](modern/MOD-MIGRATION.md) for INI differences from Ares 3.0p1, including AI difficulty ordering.

Place trusted native x64 extensions beside `gamemd_x64.exe` for automatic discovery. To specify an explicit list, use `YR_X64_EXTENSION` and `YR_X64_EXTENSIONS`. Extensions targeting the original 32-bit engine require a port to the x64 ABI. See [extension setup and ABI](modern/README.md#native-x64-extension-host).

## License

See [COPYING.md](COPYING.md) for the GPL-3.0-or-later game source and the applicable Electronic Arts terms. See [LICENSE](LICENSE) and the source file headers for tooling, data, and other components. This is an independent fan project.
