# Run from an x64 MSVC developer shell with CMake's generated legacy headers.
param(
    [Parameter(Mandatory)][string]$LegacyHeaders,
    [Parameter(Mandatory)][string]$OutputDirectory,
    [string]$MediaBuild
)
$ErrorActionPreference = 'Stop'
$repo = Split-Path $PSScriptRoot -Parent
$headers = (Resolve-Path -LiteralPath $LegacyHeaders).Path
New-Item -ItemType Directory -Path $OutputDirectory -Force | Out-Null
$out = (Resolve-Path -LiteralPath $OutputDirectory).Path
$sources = @(
    'modern/theme_lifecycle_check.cpp', 'modern/audio/music_catalog.cpp',
    'src/theme.cpp', 'src/ccfile.cpp', 'src/cdfile.cpp', 'src/rawfile.cpp',
    'src/bfiofile.cpp', 'src/buff.cpp', 'src/random.cpp',
    'src/wpaudio/audplay.cpp', 'src/wpaudio/auddev.cpp', 'src/wpaudio/audchanl.cpp',
    'src/wpaudio/audattr.cpp', 'src/wpaudio/audlevel.cpp', 'src/wpaudio/audlists.cpp',
    'src/wpaudio/audsrc.cpp', 'src/wpaudio/audstrm.cpp'
) | ForEach-Object { Join-Path $repo $_ }
$mediaCompile = @()
$mediaLink = @()
$scenarios = @('switch', 'restart-fading', 'stop-fading', 'missing-during-fade', 'reopen', 'cache', 'cancel', 'pause', 'channel', 'unreadable')
$oldPath = $env:PATH
if ($MediaBuild) {
    $cache = Get-Content -LiteralPath (Join-Path $MediaBuild 'CMakeCache.txt')
    $sdk = ($cache | Where-Object { $_ -match '^FFmpeg_ROOT:PATH=' }) -replace '^FFmpeg_ROOT:PATH=', ''
    if (!$sdk) { throw 'Missing FFmpeg_ROOT in the media build' }
    $mediaCompile = @('/DYR_HAVE_AUDIO_OGG', "/I$sdk/include", "$PSScriptRoot/audio/ogg_stream.cpp")
    $components = 'avcodec', 'avformat', 'avutil', 'swresample'
    if (Test-Path -LiteralPath "$sdk/yr-static.txt") {
        $mediaCompile += '/DYR_FFMPEG_STATIC'
        $mediaLink += 'bcrypt.lib', 'ole32.lib', 'user32.lib'
        foreach ($name in $components) { $mediaLink += "$sdk/lib/$name.lib" }
    } else {
        foreach ($name in $components) {
            $lib = @(Get-ChildItem -LiteralPath (Join-Path $MediaBuild 'ffmpeg-msvc') -Filter "$name-*.lib")
            if ($lib.Count -ne 1) { throw "Expected one import library for $name" }
            $mediaLink += @($lib[0].FullName, "/DELAYLOAD:$($lib[0].BaseName).dll")
        }
        $env:PATH = "$sdk/bin;$env:PATH"
    }
    $scenarios += 'ogg'
}
Push-Location $out
try {
    & cl.exe /nologo /O2 /MD /Gy /Gw /EHsc /std:c++20 /Zc:strictStrings- /DNDEBUG /DWIN32 /DYR_MODERN_BUILD `
        /DYR_MUSIC_CHECK /D_CRT_SECURE_NO_WARNINGS /D_CRT_NONSTDC_NO_WARNINGS `
        "/I$headers" "/I$headers/vqalib" "/I$repo/modern" @mediaCompile @sources /Fe:theme_lifecycle_check.exe `
        /link /MACHINE:X64 /OPT:REF @mediaLink *> theme-build.log
    if ($LASTEXITCODE -ne 0) {
        Get-Content theme-build.log -Tail 60
        throw 'Theme lifecycle fixture build failed'
    }
    foreach ($scenario in $scenarios) {
        if ($scenario -eq 'ogg') {
            & .\theme_lifecycle_check.exe $scenario "$PSScriptRoot/audio/ogg_stream_fixture.ogg"
        } else {
            & .\theme_lifecycle_check.exe $scenario
        }
        if ($LASTEXITCODE -ne 0) { throw "Theme lifecycle scenario $scenario failed ($LASTEXITCODE)" }
    }
} finally {
    $env:PATH = $oldPath
    Pop-Location
}
