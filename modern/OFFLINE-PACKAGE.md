# Native x64 offline test package

Build the v145-x64 game with `FFmpeg_ROOT` set to the AMD64 shared SDK. Then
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

For an executable outside the CMake build tree, copy the matching verification
record beside it and pass the same SDK used to link it. Rebuild older EXEs
with the current `yr_game_x64` target to produce the record.

```powershell
./modern/package_x64.ps1 `
  -ExecutablePath D:/local-build/gamemd_x64.exe `
  -FFmpegRoot C:/path/to/ffmpeg-sdk `
  -OutputDirectory ./build/offline-package
```

The ZIP contains `gamemd_x64.exe` and the SDK's `avcodec`, `avformat`, `avutil`,
`swresample`, and `swscale` runtime DLLs beside it. It also includes the project
license files, `FFmpeg-LICENSE.txt`, and `README.txt`. Before writing a ZIP, the
script checks the AMD64 headers and the FFmpeg DLL names imported by the game
and the five runtime libraries. It also checks embedded original filenames and
major versions when present. Use the SDK that built the game even when two
builds use the same DLL names. Import names alone cannot distinguish patch releases.

The packager reads each binary's section table and import descriptors once per
package and reuses the current section for adjacent DLL names. This checks
transitive dependencies without loading DLLs or requiring Visual Studio on the
packaging machine. The same files remain open through compression. Every ZIP
entry is checked against its source SHA-256 before publication.

To check rejection of mismatched runtimes, run `tools/test-package-x64.ps1`
with `-ExecutablePath` and `-FFmpegRoot` as above. It uses private copies of
the SDK files and leaves the original SDK and existing packages unchanged.

Extract the ZIP and copy its EXE and DLLs into a test copy of your installed
Yuri's Revenge game directory. See the [native Bink setup](../README.md#optional-bink-video-playback)
for the supported SDK and build commands.
