# Native x64 offline test package

Build the [static FFmpeg SDK and x64 game](../README.md#optional-bink-video-playback), then
double-click `package_x64.cmd` in the repository root. It uses Windows
PowerShell 5.1, selects the newest `gamemd_x64.exe` from the v145-x64 Release and
RelWithDebInfo directories, and reads `FFmpeg_ROOT` from the build's CMake cache.
Run `package_x64.cmd --no-pause` to skip the final prompt when scripting.

The output is `build/offline-package/Yuris Revenge x64 YYYY-MM-DD.zip`. The date
comes from the EXE's last-write time. If a package already has that name, the
script adds `(2)`, `(3)`, and so on.

After linking, the game target checks the embedded DPI policy and compares the
compiled shader programs against the actual executable. It writes
`gamemd_x64.exe.verified.sha256` beside the EXE on success. The packager checks
this hash before publishing the ZIP. This is a build consistency check and
does not authenticate the publisher. The game runs without the record.

For static builds, the packager also requires the matching
`gamemd_x64.exe.ffmpeg-static.sha256` record, checks the SDK marker
`yr-static.txt` and rejects FFmpeg imports in either import table.
When moving the EXE for packaging, keep its verification records beside
it and pass the original SDK directory. Rebuild older EXEs with the
current `yr_game_x64` target to produce the records.

```powershell
./modern/package_x64.ps1 `
  -ExecutablePath D:/local-build/gamemd_x64.exe `
  -FFmpegRoot C:/path/to/ffmpeg-sdk `
  -OutputDirectory ./build/offline-package
```

The static package includes `gamemd_x64.exe`, the project licenses,
`FFmpeg-LICENSE.txt`, `README.txt`, the optional Chinese lighting HUD
translation and the FFmpeg recipe in `ffmpeg/`. It contains no FFmpeg
DLLs. The workflow publishes matching engine and FFmpeg sources separately.

For a shared build only, the packager includes the five matching AMD64
runtime DLLs. It checks their dependencies, original filenames and major
versions when available. Always use the same SDK that built the game.

The packager reads each binary's section table and import descriptors once per
package and reuses the current section for adjacent DLL names. This checks
transitive dependencies without loading DLLs or requiring Visual Studio on the
packaging machine. The same files remain open through compression. Every ZIP
entry is checked against its source SHA-256 before publication.

To check rejection of mismatched runtimes, run `tools/test-package-x64.ps1`
with `-ExecutablePath` and `-FFmpegRoot` as above. It uses private copies of
the SDK files and leaves the original SDK and existing packages unchanged.

Copy the EXE into a test installation of Yuri's Revenge. For a shared
build, copy its five runtime DLLs too. Clients that check `RequiredFiles`
should only require those DLLs for shared builds.
