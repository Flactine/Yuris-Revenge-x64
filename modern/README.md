# Modern Windows port

The Visual Studio 2026 presets use the v145 toolset. The default x64
target builds the LCW block codec, the existing Pipe and Straw
stream classes, the CRC implementation, and XSurface software drawing with
Alpha and depth buffers. The Win32 preset is for standalone comparison
tests. Game-port changes target x64.

See the [performance plan and frame-time diagnostics](PERFORMANCE.md) for x64 hot paths, coverage and limitations.
The [rendering architecture plan](RENDER-ARCHITECTURE.md) tracks frame ownership, CPU replay, DX11 submission and targeted validation.
The [RGB888 renderer](RGB888-PLAN.md) reads `UseRGB888=yes` or `no` from `[AudioVisual]` in the active rules INI.
Players can override either value in `ra2md.ini` under `[Video]` with the same key. Remove the player key to inherit the mod setting.
The default is RGB565. Unsupported devices and outputs fall back to RGB565. Use `-LOG` to inspect `scene-color:` in `Debug/debug.log`.
The [CPU parallelism review and plan](CPU-PARALLELISM.md) covers thread ownership, candidate workloads and validation against serial execution.
The [native Phobos DLL plan](PHOBOS-EXTENSION.md) covers optional new features.
The [Phobos fixes plan](PHOBOS-FIXES.md) tracks corrections and optimizations to existing YR and Ares behavior.

Use Visual Studio 2026 with the Desktop development with C++ workload,
MSVC v145, a Windows SDK, and CMake 4.2 or newer. The default header
input is the TibSun checkout under `reference/tibsun/code`. The upstream
toolchain setup pins that checkout to
`dbfbfbfaac40364ce7e1cd8fad7bcade5c6fb0d4`. Supply
`-DTIBSUN_CODE_DIR=<checkout>/code` when using an existing checkout.

From a Developer PowerShell for Visual Studio:

```powershell
cmake --preset v145-x64
cmake --build --preset v145-x64 --target yr_game_x64
cmake --build --preset v145-x64
ctest --preset v145-x64
```

The standard game target builds [GLB model support](game/glb/README.md)
alongside VXL/HVA. Set `-DYR_ENABLE_GLB=OFF` to omit the 3D mesh importer.

The core check executable is `yr_modern_check.exe`. It exercises LCW opcode
fixtures, malformed blocks, multi-block Pipe/Straw round trips, CRC32, and
vector pointer indexing with valid, out-of-range, and unaligned addresses.
`yr_raster_check.exe` exercises transparent blits, palette remapping,
and high-color fills with aligned, unaligned, and reverse-stride rows.
It also verifies Alpha and depth buffer address round trips, wrapping
after panning, and a blit that reads Alpha and tests and writes depth.
The isometric tile extra-image check covers clipped source rows,
transparency, lighting, equal-depth pixels and independent buffer wraps.
The TMP file check covers 32-bit offset tables, missing subtiles,
unaligned records, and truncated image or depth data.
`yr_vqa_audio_check.exe` exercises the WinMM timer start and stop and the
VQA audio submission and completion callbacks. It also checks mono and stereo
SND2 PCM output, predictor state, and overlapping compressed and PCM buffers.
The SND1 tests cover 8-bit PCM decoding, packet padding, incomplete reads,
and loading a packet into the temporary or ring buffer.
`yr_vqa_video_check.exe` exercises full-frame decoding for 4×2 and 4×4
indexed blocks, half-resolution 4×4 indexed blocks, and 4×4 RGB555 blocks.
It also checks nonzero draw origins, row padding, and invalid buffer bounds.
The 16-bit lookup-table cases check solid colors, preconverted codebook
pixels, untouched rows in alternate-row mode, and backward row offsets
in delta frames.
The VQA buffer checks exercise allocation and the frame drawer's lock and
unlock events, including a surface address above 4 GiB on x64.
The video checks also cover both VQA LCW reference modes, in-place decoding,
truncated packets, and the decoded sizes of codebooks, palettes, and indices.
`yr_vqa_stream_check.exe` exercises the VQA loop cache, including cache
replay, suspended reads, capacity checks, and resuming the backing stream.
It also checks disk and memory callback seeks, byte probes, and end-of-stream
handling. The MIX playback callback uses offsets relative to its movie entry.
The CMake targets require no game EXE, assets, or Syringe. The original
VC6 source-matching and link commands still select the original LCW code.

The x64 release can decode loose and MIX Bink 1 movies and Ogg Vorbis
music inside the executable. Use PowerShell 7, Git for Windows, the Visual
Studio x64 C++ tools and Windows tar.exe with XZ and Zstandard support.

```powershell
pwsh -NoProfile -File .\tools\build-ffmpeg-static.ps1
cmake --preset v145-x64 "-DFFmpeg_ROOT=$PWD/reference/ffmpeg-static"
cmake --build --preset v145-x64 --target yr_game_x64
```

The script verifies the SHA-256 of the FFmpeg 8.1.4 source, NASM and GNU
Make archives in `build/ffmpeg-inputs`. Use `-ArchiveDirectory` to relocate
the cache and `-Offline` to require all inputs locally. It installs static
libraries, headers, the license, the build recipe and `yr-static.txt` in
`reference/ffmpeg-static`. A fresh configure uses that SDK when present.
The static EXE has no normal or delayed FFmpeg DLL imports. The link
checks produce a matching `.ffmpeg-static.sha256` record for packaging.

For a legacy shared build, point `FFmpeg_ROOT` at the shared AMD64 SDK
with `include`, `lib` and `bin` directories. Install its matching
`avcodec-62.dll`, `avformat-62.dll`, `avutil-60.dll`, `swresample-6.dll` and
`swscale-9.dll` next to the game. Only this build delay-loads the five DLLs.

An empty `FFmpeg_ROOT` disables Bink and Ogg decoding. The game skips
unavailable movies and can still use matching WAV tracks. To opt out in an
existing build tree, reconfigure with `-DFFmpeg_ROOT=`. The Win32 build
uses its original Bink DLL imports.

### Older Windows desktops

The x64 file wrapper resolves `CreateFile2` once and uses `CreateFileW`
when the entry point is missing or flags cannot be mapped safely. File
errors never trigger a second open. Window sizing uses system metrics
without per-monitor APIs. The MSVC link.exe post-build step checks the final
image for mandatory imports of newer DPI APIs even with tests disabled.
At initialization and device recovery only, DXGI
tries at most two flip modes before using a windowed discard chain.
An actual creation attempt is needed because the factory interface alone
does not guarantee support for either mode on the selected device.
Without the Windows compression API, replay recording and sequential
playback omit embedded keyframe support.

These fallbacks do not guarantee Windows 7 support. The executable still
requires a compatible VC runtime and UCRT. The Release build embeds the game
shaders. The engine resolves graphics runtimes on demand. Set `[Video]`
`Renderer=CPU` to skip DX11 and use DX9 presentation with a GDI fallback.
Check the launcher and third-party extension imports separately.

### Ogg Vorbis music and sound effects

The FFmpeg build reads mono and stereo Ogg Vorbis from the game directory
and loaded MIX files. Themes stream `<Sound>.ogg` in preference to the
same-named WAV. For sound effects, use the usual `soundmd.ini` syntax.

```ini
[CannonFire]
Sounds=cannon1 cannon2.ogg
```

- A bare name such as `cannon1` keeps the existing BAG/IDX lookup first.
  If the name is absent from the index, the engine tries `cannon1.ogg`
  before `cannon1.wav`.
- Write `cannon2.ogg` to select a loose or MIX sample even if the BAG has
  a `cannon2` entry. The usual `$` and `#` prefixes still work.
- Effects decode to 16-bit PCM on a cache miss and share the existing
  sound cache. Use themes for long music tracks. A missing or undecodable
  OGG falls back to the same-named WAV. Builds without `FFmpeg_ROOT`
  skip OGG lookup. Ogg Opus is unsupported.

## Map dimensions (x64)

The limit applies to the width and height in `[Map] Size`, before cropping by
`LocalSize`. Their sum can be **800**, including 400 × 400 and 600 × 200.
The engine rejects larger maps before cell allocation. Editors and clients
may still have their own limits. Cell coordinates use the original diamond
and decimal waypoint encoding. Do not use the padded 832-cell memory pitch
as the map width.

* `IsoMapPack5` keeps its original records. `OverlayPack` and `OverlayDataPack`
  use square, row-major byte planes indexed by `y * side + x`. Write side 512
  for sums up to 512, otherwise 800. Reading also accepts square planes from
  512 through 1024. A legacy plane cannot supply cells beyond coordinate 511.
  Reading or writing must consume the dense planes once per map, including
  empty slots, to preserve row positions. Processing bounded LCW blocks avoids
  a screen-sized staging surface and adds no per-frame traversal.
* Hierarchical path IDs are 32-bit, including in saves. The independent
  terrain flood-fill table retains its limit of 65,533 distinct terrain
  components and rejects excess fragmentation before an ID can wrap.
  The enlarged house threat grid changes save layout. Use a new game and
  matching network builds. Old map files do not need conversion.
* Run `yr_map_pack_check` for size and compression limits. Use
  `modern/display/check/check_battlefield_anim.ps1 -Fixture large_map_check`
  with a matching Release build, `-BuildDirectory`, `-OutputDirectory` and
  `-UseGameShaders` for real cell allocation, terrain and overlay I/O, path
  graph save/load, hierarchical A* and edge banning without launching a game.

## Local archive checks

Without `-CD`, an existing local game archive selects local installation mode
without requiring optional map or movie archives. `RA2.MIX`, `RA2MD.MIX` and the
configured multi-player archive must be present and nonempty; a missing one is
reported before the game exits instead of entering the disc lookup path.
Matching map and movie archives are mounted when available, and missing media
is skipped without preventing startup.

## Native x64 extension host

With no explicit extension paths, the host discovers trusted native extensions
beside its own EXE. A CNCNet client may launch the EXE directly: no wrapper or
persistent environment settings are required. Discovery ignores the current
working directory, subdirectories, reparse points, Win32 DLLs and ordinary
runtime DLLs. Read-only PE inspection requires an AMD64 DLL with a direct,
executable `YR_Extension_Query` or `YR_Extension_Bootstrap` export. This
inspection does not run candidate code or imports.
The existing loader then checks the versioned ABI before initialization.
Only install trusted DLLs: this filter is not a sandbox or signature check.

Set `YR_X64_AUTOLOAD=0` to disable discovery and run the pure engine. Unset, empty
or `1` enables it; any other value disables discovery with a diagnostic.
An explicit `YR_X64_EXTENSION` selects a primary and `YR_X64_EXTENSIONS` adds
companions using semicolon-separated absolute local paths. Nonempty explicit
paths override discovery even with autoload disabled. Without a primary, the
first regular companion becomes primary. Discovered DLLs are sorted by ordinal,
case-insensitive filename, with an ordinal case-sensitive tie-break. The first
regular extension becomes primary. Automatic
discovery requires a local EXE directory without semicolons.

Discovery enumerates only the EXE directory once per inactive startup, maps
each regular DLL read-only and binary-searches its export names. Enumeration is
necessary for unknown third-party extensions; fixed filenames or a manifest
would require registration and would not provide drop-in installation. No
discovery or directory cache is used in frame, UI or simulation callbacks.
Remove an extension only after exit and restart all peers with matching modules.
Existing save, network and replay module checks still apply.

### Startup file names and window title

[Rename.dll](https://github.com/wenrui1245/rename-x64) is an optional startup
provider. Put the DLL beside the EXE and its UTF-8 `Rename.ini` in the game
directory. This works for both direct and `-SPAWN` launches. For example,
`[General] FileSuffix=wod` selects `RULESwod.INI` and `EXPANDwod99.MIX`
through `EXPANDwod00.MIX`. Use `[FileNames] Settings=RA2MD.INI` to keep an
existing player profile. See the provider README for all slots and fallbacks.

After selecting the data directory and before reading settings, the host
queries the startup group through `YR_Extension_Bootstrap` (same signature
as `YR_Extension_Query`). The provider uses `YR_Extension_Services` to publish
an immutable [`YR_BootstrapNamesV1`](game/extensions/bootstrap.h) under
`yr.bootstrap.names`, ABI 1. The host validates and copies the table, then
disconnects and unloads the group. Missing, duplicate or invalid tables leave
engine defaults in place. A startup-only extension never becomes the regular
primary. A DLL that exports both entry points must handle two separate
lifetimes. Discovery happens once and normal extensions load at their usual
phase with their existing services.

The engine resolves a fixed list of logical resources as their archives become
available. Numbered expansion patches are mounted in descending order per
prefix. No per-file interception or per-frame callback is required. Match the
effective game data across peers. The title alone does not affect simulation.

### Regular services

Optional YR_Extension_Services hooks publish
versioned tables before binding peers. On group failure the host disconnects
and unloads the group before retrying the primary alone. Test this with
yr_extension_services_check. `yr_extension_autoload_check` covers bounded PE
inspection and real subprocesses with different working directories, Unicode
paths, non-plugin DLL side effects, explicit overrides, disable and rollback.
Startup diagnostics
and extension log messages are visible in the debugger and in the existing
`YR_X64_STARTUP_TRACE` log when enabled.

Build `yr_extension_sample` with tests enabled for a minimal example. The
public C ABI is in [extension.h](game/extensions/extension.h). The DLL
exports `YR_Extension_Query` and returns a versioned, size-checked table.
Initialization runs on the game thread before the game entry, and normal
shutdown calls the extension's stop callback before releasing its library.
The optional frame callback sees the completed simulation frame number
after logic in a live offline campaign or skirmish. Restore plugin state
before returning a failed initialization and finish any plugin-owned work
before returning from stop. Callbacks must return normally.

`ctest --preset v145-x64 -R '^yr_extension_check$'` runs the host and sample
DLL without game assets. The fixture checks activation, incompatible ABI
and failed initialization, frame delivery, and release. The host checks V2 first, then V1 if the extension returns null.
V2 adds read-only sidebar configuration, credit display steps and two local
labels. The optional display tail adds harvester counters, production tabs
and timer styles. It does not grant unit or command access. Build and test the
optional DLL with the [Phobos instructions](PHOBOS-EXTENSION.md).

The `yr_game_x64` target links the standalone engine at
`build/v145-x64/modern/game/Release/gamemd_x64.exe`. Use a separate copy of
your installed Yuri's Revenge game directory to run it.

## Local battlefield lighting (x64 DX11)

Home toggles the local Scene, Bloom and Water panel during play. Replay
uses Ctrl+Home. The panel draws at most eight rows into one HUD region.
The daylight tint travels with the retained scene and uses the
existing world composite even with water and bloom disabled. Changes to
the enabled material channels invalidate the terrain cache once. A change
in hour alone does not force a terrain rebuild.

The optional daylight clock uses the signed simulation frame delta on
live tactical draws. Integer quarter-speed units preserve fractional time
through skipped draws, repeated frames and reverse seeks. A new match
starts at the selected hour. Tint follows whole minutes and shadow poses
share a five-minute direction to limit cache churn. The clock is local
to the renderer and never enters saves or synchronization checks.

The Detail page has separate Clouds, Cloud opacity and Cloud speed controls.
Opacity is 0..1 (0 is fully transparent); speed is 0..4x in 0.05x steps,
with 0 freezing the current pattern. At 1x the cloud field travels at
(48,-24) world pixels per 60 simulation ticks, independently of water or
the daylight clock. Changing speed does not reposition the pattern. Pause,
skipped draws and reverse replay seeks use signed simulation-frame deltas;
each match/load starts a fresh local phase. A coherent 8-byte publication
refreshes cloud phase/opacity on live retained redraws without rerasterizing
the world. Frozen chrono snapshots retain their captured cloud view.

The existing debounced Video settings writer persists `CloudShadow.Enabled`,
`CloudShadow.Opacity` and `CloudShadow.Speed`. An old numeric `CloudShadow`
still supplies the initial opacity and enabled state when the new keys are
absent. An unconfigured installation remains off, with 0.35 opacity and 1x
speed ready for the enable switch. High visual detail and GPU rendering
remain required, and temporarily lowering quality preserves requested values.

Right-button drag scrolling uses full-size Ares `[MouseCursors]` entries.
The interior uses `Scroll`. From the north edge clockwise, the edges and
corners use `ScrollESW`, `ScrollSW`, `ScrollNSW`, `ScrollNW`, `ScrollNEW`,
`ScrollNE`, `ScrollNES` and `ScrollES`. The suffix lists available directions.
Default frames are 385 through 393 with centered hotspots. Edge scrolling
still uses `Move` and `NoMove`. Release, capture cancellation and focus loss
restore the normal full-size cursor. Legacy x86 input is unchanged.

Ground units use the same Shadows, Opacity and five-minute sun direction as
buildings. SHP casters scale projected height by 1.75. VXL casters extend
the ground ray before the 30-degree camera foreshortening to keep the
shadow visible beyond low chassis. The DX11 vehicle pass projects the current body, turret
and barrel geometry onto the ground before drawing the vehicle. A 512-slot
direct cache reuses transforms for matching model, motion, frame, matrix
and angle. Model disposal and pose resets invalidate borrowed data by
generation. Each visible caster adds one GPU projection of up to three
parts, with no readback or search through other units.

For SHP infantry and vehicles the ground contact is estimated from the
boots or the lower track contour. A 512-entry FIFO caches the combined
frame and turret mask. A miss projects at most 65,536 occupied pixels
and filters at most 65,536 mask pixels to soften the silhouette. Airborne
units, unsupported art and unavailable projection paths retain the normal
shadow rules. No depth pack is required for mobile shadows.

Dynamic building shadows reuse the foreground selectable-building pass.
Each visible candidate checks its 21 fixed animation slots to identify the
current pose without walking the global animation list. Frame changes,
placement offsets, damage, construction and the sun angle affect the mask.
A 256-entry FIFO caches SHP runs. On a miss, the next populated frame
bounds the compressed rows. Each SHP costs at most 512 × 512 input pixels
and 8192 opaque runs. A separate 128-entry FIFO stores projections keyed
by type, foundation, body and attachment frames and offsets.

When YRDepth.bin contains a matching height field, Shadows also shades the
visible building itself. A 64-entry cache stores one byte per height sample
and refreshes it on sun angle or opacity changes. Normals use the projected
height gradients and five samples toward the light estimate self-occlusion.
Qualifying attachments sample the same field at their drawing position.
Separate moving parts have no independent surface reconstruction. Missing
height fields and construction frames retain their original surface colors.

Only a new pose or angle needs projection. While finding ground contacts,
check one roof sample per body column at least a cell (30 pixels) tall.
If half or more of at least eight valid roof samples are effectively at
ground level, use a continuous contour lower bound, retaining higher
measured details. Otherwise a missing sample can borrow height from its
four immediate neighbours. This avoids sending isolated missing samples
to the front of the foundation. Measured and estimated heights share
the same 30° back-projection. Neither step scans unrelated buildings.

At most 512 Ki opaque samples
contribute to a mask of up to 256 KiB. Only the highest sample at a ground
contact needs a sweep (up to 128 steps). The union receives a separable
filter and one silhouette cut to prevent fixed fringes or double shading.
Opacity uses the existing depth-tested raw shadow command, independent
of the projected pixels. The software reference
blitter outside sprite capture uses its original half-bright blend.

See [video settings](MOD-MIGRATION.md#战场动态光照). Tactical rendering
collects transient lights from existing animation and laser draws. At
publication, the renderer visits up to 160 sources once to emit commands
between the world and foreground markers. This bounded list lets beams
drawn after markers illuminate the world without tinting the HUD. It avoids
scanning map objects or persisting pointers across frames. Each command uses
the existing 16×8 sprite bins and a radius of at most 144 pixels. Long
diagonals use disjoint 96-row strips to bound excess shading. No full-screen
lighting pass, GPU readback or per-frame model inference is required.

The shader uses the tactical depth gradient to approximate a difference in
elevation and rejects black or zero-alpha receivers. This does not resolve
occlusion by walls. The DX11 emission checks cover falloff, clipping and
unchanged depth with Bloom disabled. The terrain smudge fixture checks that
illumination stays out of the reusable terrain prefix and CPU replay.

### Water reflections and selection labels

The DX11 water pass projects each visible building column from its foundation.
Ships use the lower silhouette of their visible hull and attachments. Wet
infantry use the team-color band as a chest line, with a midpoint fallback
for unremappable art. The original wet sequences use palette indices 192–199
for water. Swim strokes also use the current eight-way sprite heading to
exclude trailing legs. These are image-space estimates. Custom sprites
with different palette conventions may need adjusted art.

When reflections are enabled, the existing command validation walk collects
one 24-byte record per visible mobile caster group. The records and GPU
upload buffer retain capacity between frames. A compute group scans each
clipped rectangle after occlusion, using up to 512 shared hull columns.
Wider sprites use the local bottom for further columns. There is no CPU
readback or extra full-frame render target. Cost scales with the sum of
these rectangles, including overlap. Frames without mobile casters skip
this dispatch.

Before a foreground primitive covers a reflection source, its otherwise
unused receiver slot retains the original 565 or 888 color. The label
continues to mask any water directly beneath it. Ordinary world occluders
still invalidate the underlying source. To exercise both paths, run the
`yr_game_raster` CTest pair and use
`modern/display/voxel-check/check_unit_voxel.ps1 -WaterOnly` with the x64
Release build, output and game MIX directories.

### Directional VXL response

Opaque DX11 voxel projections sample the combined incoming light direction
at the centre of their visible rectangle. The receiver height comes from the
same row depth used for compositing. The projection shader transforms the
light into each layer's local axes, corrects reversed traversal and uses the
model's original normal index to add up to eight VPL shade levels. The
existing scene light supplies colour. Opposing lights may cancel the
directional contribution. Colour-only layers retain their original shading.
Clipped models use the visible centre, so response can shift at screen edges.

The first source of an active frame clears a 6 KiB per-thread index. Each
source marks its covered 128-pixel bins on both axes, at most 128 per axis
even for long beams. A published opaque pose intersects up to three pairs
of bit masks and tests only the matching candidates for distance, elevation
and beam position. This avoids a scene traversal or testing all 160 lights
on every vehicle. The bounded candidate loop is needed to combine multiple
nearby sources. The GPU uploads the four normal sets once per device on
first use (12 KiB). No extra draw pass or per-vehicle normal table is needed.
Affected buffered poses bypass the static projection cache for that draw.
Sub-threshold light leaves the cache available. Neither the retained pose
nor the CPU replay and shadow contour receive transient lighting.

The voxel projection tests cover opposing normals, signed traversal,
transparency and buffered cache recovery. The unit fixture also checks a
real three-part HTNK against its unlit colour and depth baseline.

### Optional building depth atlas

Run `python modern/tools/build_shadow_depth.py input.zip YRDepth.bin`
with NumPy and Pillow. The input is the original-building depth archive
with `index.json`, per-building camera metadata, front depth and confidence
images. The converter verifies their digests and recovers world height
using the 30° camera and calibrated ground. Relative depth predictions
require scale and ground calibration before they can serve as inputs.

See the [offline GLB and AI exporters](tools/README.md) for drag-and-drop
conversion and custom registration. A single offline pass reads each
input and, when merging, the remaining reference entries. GLB alignment
scores candidate views against a 112-pixel silhouette, then rasterizes
the indexed mesh once in batches of at most 32,768 triangles and 262,144
candidate pixels. AI conversion fits two coefficients from corresponding
foreground samples with up to three outlier rejection passes. This work
requires the source geometry or prediction and stays outside the game.
Run `python modern/tools/test_shadow_depth.py` for asset-free checks.

Place the result beside the game executable or in a loaded MIX. The first
eligible caster reads the atlas once per scenario (64 MiB limit). The
sorted YRD1 index maps building IDs to aligned byte planes by binary search.
Zero means missing, 1–255 encode 0–254 height units. The current SHP pose
controls coverage. Missing samples and construction frames use a contour
estimate. The intact reference cannot describe every moving part or damaged
surface. No inference or extra game dependency is required.

## Sidebar scale

`RA2MD.INI` `[Video] SidebarScale=<100..200>` enlarges the in-match sidebar. The
sidebar surface keeps the original 168-pixel layout and the finished surface is
composited at the chosen percentage, so every part scales together without a
second drawing path. Only screen-space boundaries convert: the battlefield and
command bar take the remaining width, sidebar controls map the mouse back into
the original layout, and `yr_sidebar_scale_check` covers the mapping and the
fit that keeps two cameo rows on short screens. A non-original scale turns off
the deferred GPU sidebar HUD and the GPU radar panel so their software result
is what the scaled copy shows; the scaled copy itself uses the existing
DSurface scaled blit. [Running the game](../README.md#sidebar-scale)

`[Video] SidebarColumns=<2..5>` widens the build grid without moving the
sidebar. Above two columns each cell is drawn at its native size into a
reusable 16-bit surface and copied to its smaller design rectangle; the row
keeps the SIDE2 panel edges at full width and the cell frames scale with the
cells. With a sidebar scale above 100 the same native cell is instead scaled
once into a screen-resolution grid surface, which is overlaid after the
finished sidebar copy; the sidebar tooltip rectangle is left out of that
overlay so the scaled sidebar keeps the tooltip. The extra surface and copy
exist only when both options are active; the 100% and two-column paths are
unchanged. The button storage holds `SELECT_STRIDE` slots per strip, rows are
clamped to that capacity, and the deferred HUD is off while columns differ
from two because the software cell copy owns the result. The deferred HUD is
also off when the visible grid needs more than the 60 cameo panel parts, which
is what a native two-column grid needs above 1080 pixels. Observer lists keep
the two-column layout. `yr_sidebar_scale_check` covers the row height, column
positions and cameo sizes for two to five columns. The cameo tooltip list has
one entry per visible cell (bounded by `SELECT_STRIDE` per strip) and is rebuilt
on reposition; the tooltip manager's existing positional lookup visits those
entries on mouse moves. Per-cell regions are required for per-cell help text;
avoiding them would need a grid lookup inside the tooltip manager.

## Modern controls

`RA2MD.INI` `[Options] RightClickCommand=yes` selects modern RTS mouse controls;
`no` is the default and preserves the original input. The normal-mode gate
excludes placement, repair, sell, power, waypoint, beacon, targeting and
attack-move modes, and requires Planning Mode to be inactive. A separate
right-order gate allows Planning Mode while keeping those other exclusions. In
normal mode, the left release path rewrites contextual object actions to
selection before the existing selection branch, clears the selection on open
ground unless Shift is down, and leaves rubber-band handling alone. Right-click
orders use the existing `What_Action` and `Active_Click` path; Planning Mode
runs the same `Is_Planning_Selection_Valid` and `Planning_Can_Add` checks as a
left-click order. The right-click path never selects or clears the selection
when no order applies. In normal mode the minimap gadget swaps its button flags
so left-click recenters the camera and right-click issues orders through the
existing radar command path; in Planning Mode it maps the right button onto the
left order path so both buttons issue orders while the left-click behavior
stays. Right-drag keeps its early return.

Double-left-click records the last clicked unit and message time. A second
click on the same unit, infantry or aircraft object within
`GetDoubleClickTime()` calls a visible type-selection helper that collects
owned visible objects and applies the game's selectability filter for the
clicked type's group and deploy-pair groups; the operation adds to the current
selection, so Shift-double-click stays additive. This uses the existing
visible-unit collection and runs only on a double-click; the normal mouse paths
do no new collection scans. The rewrite and detector use the normal-mode gate,
so Planning Mode's left-click order behavior is unchanged; the right button
additionally orders there. `type_selection_check` covers the visible-only
additive selection used by the double-click path, and the mouse path itself
needs a running match to verify.

The x64 migration checklist is in [MIGRATION.md](MIGRATION.md).

## Health bar display

Set `HealthBarMode` in the `[Options]` section of `RA2MD.INI`. The default
(`0`) retains the hover and selection rules. Mode `1` adds automatic bars on
visible units and buildings. Mode `2` limits automatic bars to damaged objects.
Automatic bars skip hidden and disguised objects. The renderer reuses the
veterancy visibility check and draws at most one health bar per marker pass.
This local preference stays outside the serialized recording settings.
Run `check_unit_hud.ps1` to compare hardware and WARP rendering.

## Hotkey editor

The native x64 keyboard page replaces the old category combo and live-edit
workflow. It reuses the original dialog frame, fonts, list rendering,
scrollbars and checkboxes. Content actions explicitly use the native YR
CloseButtonShape skin, not the generic TS-style owner-draw fallback. Their
83x15 dialog-unit size matches the original small buttons. The native return
control 1670 occupies the stock bottom-right sidebar slot; content stays out of
that sidebar. No new artwork or dictionary files are required.
Categories are on the left, command and key columns on the right,
with descriptions and binding controls below. `*` marks an unsaved edit;
`xN` marks a key shared by N commands, not an error.

- Search accepts localized names, English command identifiers, full pinyin,
  pinyin initials and key names. Space-separated terms are combined with AND.
  Typing searches all categories; selecting a category narrows the results.
  Ctrl+F focuses search, Enter in the command list starts recording, and Esc
  cancels recording. Search retains normal IME composition handling.
- Recording immediately changes the draft, not the active bindings. Unbind,
  reset selected and reset all operate on the draft. Apply saves and publishes
  it; OK additionally closes the page. Back, Esc outside recording, and window
  close prompt if changes remain since the last successful Apply: save and
  return, keep editing, or explicitly discard. Escape/closing the prompt selects
  keep editing, not discard. A failed save cannot close the page.
  Saving preserves unknown command entries and other
  INI sections, but not comments or original formatting. A same-directory
  temporary file is replaced atomically before the live table is switched.
  A failed save retains both the draft and the previous live bindings.
- Defaults come directly from the loaded MIX member, bypassing the loose user
  `KEYBOARDMD.INI`. Missing or unreadable archive defaults disable reset rather
  than deleting the user file. Explicit zero bindings survive reload, including
  the native Delete, Options, recent-event and FPS commands. The engine retains
  its existing unassigned Esc, Tab and arrow-key fallback behavior.
- Each command still has one full key combination. Several commands may share
  that same combination and are dispatched in stable unique-identifier order
  from one input event. Each keeps its own context and release conditions;
  contradictory orders may override one another through their original logic.
  Existing plain-key commands that reserve modifiers retain that precedence;
  the editor explains that restriction separately from harmless key sharing.
- `AttackMove` provides press-once targeting through the existing sidebar
  action. `AttackMoveModifier` supplies the held variant, initially Ctrl+Shift,
  independently of ForceAttack/Select preferences. Only the held variant accepts
  modifier-only combinations. Unbinding it removes the old implicit chord.
  Both are stored in `[Hotkey]` of `KEYBOARDMD.INI`; zero means unbound.

Pinyin is indexed once per dialog through the optional Windows system ICU
`Han-Latin; Latin-ASCII; Lower` transliterator, loaded only from System32.
Common 重 phrases have alternate readings. This is not complete polyphonic
disambiguation. On systems without those ICU exports, localized-name, English
ID and key search remain available and the page reports the missing facility.
There is no new static DLL dependency. API reference:
[ICU transliteration](https://unicode-org.github.io/icu-docs/apidoc/dev/icu4c/utrans_8h.html).

`yr_hotkey_check` covers grouping, immutable snapshots, editor drafts, search,
content-button skin selection and all unsaved-exit decisions.
`check_type_selection.ps1` additionally exercises the actual production keyboard
dispatcher, shared releases, repeat suppression, locking, modifier precedence,
configurable attack-move registration and unchanged scenario RNG, twice. It
also saves and reloads shared and zero bindings through the real INI layer,
checks unknown-entry preservation, and verifies a read-only destination cannot
replace the original configuration or publish an unsaved draft. Run native
fixtures with TEMP and TMP pointing to an existing writable build scratch leaf.
`python tools/check_hotkey_dialog.py <player-exe>` validates the linked dialog's
control IDs, classes, bounds, original font, native small-button dimensions,
reserved sidebar and the stock return-control slot.
These headless checks do not replace a live-game check of clipping, theme
materials, physical IME/key capture, move-order targeting or CNCNet operation.

The optional `translations/stringtable98.llf` now supplies all new hotkey page
labels, status messages, unsaved-exit choices and both attack-move descriptions,
as well as the existing lighting/cloud panel translations. Install the updated
file even if an earlier lighting-only version is present. Merge into a MOD's
existing file or choose a free numbered LLF slot rather than overwriting its
translations. `tools/test_hotkey_translation.py` checks coverage, duplicates and
printf arguments; the native LLF fixture checks lookup before language fallback.

## Loading page pixel size

Loading presentation does not upscale its logical canvas to fill a larger
client. An 800x600 loading page stays 800x600, centered at (560,240) in a
1920x1080 client; its image, text, preview and progress bar retain one transform.
Mouse mapping and the GPU cursor use the same centered viewport. Smaller
clients still downscale to fit. The PCX background helper also never enlarges
an image merely because it exceeds the stock panel; oversized images may only
shrink to fit their loading surface. Stock panel and authored overlay offsets
are unchanged. Menus, movies and battlefield presentation keep their existing
scaling; loading error dialogs temporarily use normal presentation.

Software page replay and device restoration retain this loading-only policy
until loading cleanup, rather than tying it to the GPU page's lifetime.
`yr_game_loading_{warp,hardware}` and `yr_game_cursor_{warp,hardware}` exercise
the embedded production shaders; the standalone display checks exercise
source-compiled programs, and the window fixture checks native input mapping.
The real-extension fixture includes native-size PCX placement and oversized
downscale checks. These are offscreen regressions, not a live MOD screenshot.

## Native UI update — 2026-12-25

- Rebuild the hotkey editor around categorized command/key lists, Chinese and
  English search, optional pinyin/initials, draft edits, MOD-supplied defaults
  and atomic Apply/OK saves. Shared keys dispatch every applicable command in
  stable order; press-once and held attack move are independently configurable.
- Use native YR content-button skins and the stock sidebar return slot. Unsaved
  exit offers save, keep editing or discard; Escape and failed saves preserve
  the draft. Add 40 Chinese LLF entries without removing lighting translations.
- Keep loading pages at native pixel size when the client is larger, including
  text, preview, progress and cursor mapping. PCX backgrounds never upscale;
  oversized content can downscale. Retain the policy through software replay
  and device restoration without changing ordinary menu/movie scaling.
- Separate cloud enablement, opacity and drift speed, including retained GPU
  animation. Keep edge-scroll artwork separate from right-drag cursors and
  restore the normal pointer when the game loses focus.

Validation for this update: canonical `yr_game_x64` Release build and final
embedded-shader/DPI receipt; 14 selected engine/embedded-rendering CTests;
4 source-program display/cursor CTests and 1 window/input-mapping CTest;
production keyboard/configuration fixtures repeated twice; native LLF lookup;
the real optional-extension loading/unloading matrix; linked dialog and binary
privacy checks. The Python tools suite ran 633 tests with 10 conditional skips.
No live MOD session, physical input/IME or CNCNet multiplayer test is claimed.
Save, layout and network versions are unchanged; this update adds no persisted
simulation fields, proprietary artwork or required extension DLL dependency.
