# SPDX-License-Identifier: GPL-3.0-or-later
# VS2026 x64 developer shell, Release x64 objects with native FFmpeg enabled.
param(
    [Parameter(Mandatory)][string]$BuildDirectory,
    [Parameter(Mandatory)][string]$OutputDirectory,
    [Parameter(Mandatory, ParameterSetName='Movies')][string]$MixDirectory,
    [Parameter(Mandatory, ParameterSetName='Synthetic')][switch]$VqaOnly
)

$ErrorActionPreference = 'Stop'
$repo = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '../../..')).Path
$build = (Resolve-Path -LiteralPath $BuildDirectory).Path
$output = (New-Item -ItemType Directory -Force -Path $OutputDirectory).FullName
$archives = @()
if (!$VqaOnly) {
    $archives += (Resolve-Path -LiteralPath (Join-Path $MixDirectory 'MOVMD03.MIX')).Path
    $language = Join-Path $MixDirectory 'LANGMD.MIX'
    if (Test-Path -LiteralPath $language) { $archives += (Resolve-Path -LiteralPath $language).Path }
}
. (Join-Path $repo 'modern/game/x64_regression_dependencies.ps1')
$dependencies = Get-X64RegressionDependencies $build
if (!$dependencies.RuntimeDirectory) { throw 'Use a native FFmpeg x64 build.' }

# The generated legacy headers can predate the movie implementation.
$overlay = (New-Item -ItemType Directory -Force -Path "$output/movie-headers").FullName
Copy-Item -LiteralPath "$repo/include/vqa.h" -Destination $overlay
$flags = @('/nologo', '/c', '/std:c++20', '/O2', '/EHsc', '/MD', '/DNDEBUG', '/DWIN32',
    '/DYR_MODERN_BUILD', '/DYR_X64_DX11', '/DNO_BLOWFISH_DLL', '/D_CRT_SECURE_NO_WARNINGS',
    '/D_CRT_NONSTDC_NO_WARNINGS', '/Zc:strictStrings-', "/I$overlay", "/I$build/legacy-headers",
    "/I$build/legacy-headers/vqalib", "/I$repo/src/resources", "/I$repo/modern",
    "/I$($dependencies.RuntimeDirectory)/../include")
$units = 'bfiofile2', 'movie', 'sidebar', 'cctooltip', 'movies', 'vqa'
$sources = foreach ($unit in $units) { "$repo/src/$unit.cpp" }
$units += 'gpu_sprite_batch', 'dx11_presenter', 'dx11_sprite_raster'
$sources += "$repo/modern/game/gpu_sprite_batch.cpp", "$repo/modern/display/dx11_presenter.cpp",
    "$repo/modern/display/dx11_sprite_raster.cpp"
& cl.exe @flags "/Fo$output/" @sources "$PSScriptRoot/fullscreen_movie_check.cpp"
if ($LASTEXITCODE) { throw 'Movie fixture compilation failed.' }

# The fixture includes game_display.cpp to inspect the render target before Present.
$objects = Get-ChildItem -LiteralPath "$build/modern/game/yr_game_x64.dir/Release" -Recurse -File -Filter '*.obj'
$inputs = foreach ($file in $objects) {
    if ($file.BaseName -in $units) { '"' + (Join-Path $output $file.Name) + '"' }
    elseif ($file.Name -ne 'game_display.obj') { '"' + $file.FullName + '"' }
}
$exe = Join-Path $output 'fullscreen_movie_check.exe'
$arguments = @('/NOLOGO', '/MACHINE:X64', '/SUBSYSTEM:CONSOLE', '/INCREMENTAL:NO', "/OUT:`"$exe`"",
    "`"$output/fullscreen_movie_check.obj`"") + $inputs +
    @("`"$build/Release/yr_modern_core.lib`"") + $dependencies.Libraries
$response = Join-Path $output 'fullscreen_movie_link.rsp'
try {
    [IO.File]::WriteAllLines($response, $arguments, [Text.Encoding]::Unicode)
    & link.exe "@$response"
    if ($LASTEXITCODE) { throw 'Movie fixture link failed.' }
} finally {
    Remove-Item -LiteralPath $response -ErrorAction SilentlyContinue
}

Push-Location -LiteralPath $output
try {
    foreach ($driver in 'warp', 'hardware') {
        Invoke-X64RegressionFixture $exe $dependencies.RuntimeDirectory (@($driver) + $archives)
        if ($LASTEXITCODE -eq 77) { Write-Host "SKIP $driver"; continue }
        if ($LASTEXITCODE) { throw "Movie fixture failed on $driver (exit $LASTEXITCODE)." }
    }
} finally {
    Pop-Location
}
