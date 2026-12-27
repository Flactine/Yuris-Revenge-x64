# SPDX-License-Identifier: GPL-3.0-or-later
# Run in a VS2026 x64 developer shell against a Release x64 object snapshot.
param(
    [Parameter(Mandatory)][string]$BuildDirectory,
    [Parameter(Mandatory)][string]$OutputDirectory,
    [string]$MixDirectory,
    # Use the radar filter and sprite raster from a matching Release game build.
    [switch]$UseGameShaders
)

$ErrorActionPreference = 'Stop'
$repo = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '../../..')).Path
$build = (Resolve-Path -LiteralPath $BuildDirectory).Path
$output = (New-Item -ItemType Directory -Force -Path $OutputDirectory).FullName
$assets = if ($MixDirectory) { (Resolve-Path -LiteralPath $MixDirectory).Path }
$object = Join-Path $output 'sidebar_hud_check.obj'
$exe = Join-Path $output 'sidebar_hud_check.exe'
$flags = @('/nologo', '/c', '/std:c++20', '/O2', '/EHsc', '/MD', '/DNDEBUG', '/DWIN32',
    '/DYR_MODERN_BUILD', '/DYR_X64_DX11', '/DNO_BLOWFISH_DLL', '/D_CRT_SECURE_NO_WARNINGS',
    '/D_CRT_NONSTDC_NO_WARNINGS', '/Zc:strictStrings-', "/I$build/legacy-headers",
    "/I$build/legacy-headers/vqalib", "/I$repo/src/resources", "/I$repo/modern")
if ($UseGameShaders) { $flags += '/DYR_PRECOMPILED_RASTER' }
& cl.exe @flags "/Fo$object" (Join-Path $PSScriptRoot 'sidebar_hud_check.cpp')
if ($LASTEXITCODE) { throw 'Sidebar HUD fixture compilation failed.' }

# The donor can predate the voxel projection layout used by the current rasterizer.
$sources = @('modern/game/gpu_sprite_batch.cpp', 'src/shapebtn.cpp', 'src/draw.cpp', 'src/tab.cpp', 'src/power.cpp', 'src/radar.cpp', 'src/revent.cpp', 'src/beacon.cpp', 'src/sidebar.cpp', 'src/xsurface.cpp', 'src/dsurface.cpp',
    'src/techno.cpp', 'src/unit.cpp', 'src/voxlib.cpp', 'src/tactical.cpp', 'src/cctooltip.cpp',
    'modern/display/dx11_sprite_raster.cpp', 'modern/display/dx11_voxel_raster.cpp')
if (Test-Path -LiteralPath "$repo/modern/game/gpu_shroud.cpp") {
    $sources += 'modern/game/gpu_shroud.cpp', 'modern/display/dx11_shroud_mask.cpp', 'modern/shroud_blit.cpp'
}
# The queue is a white-box fixture boundary. Keep the actual game shaders,
# renderer and all other objects intact for same-source bytecode validation.
if ($UseGameShaders) { $sources = @('modern/game/gpu_sprite_batch.cpp') }
$updated = foreach ($source in $sources) {
    $file = Join-Path $output ([IO.Path]::GetFileNameWithoutExtension($source) + '.obj')
    & cl.exe @flags "/Fo$file" (Join-Path $repo $source) | Out-Host
    if ($LASTEXITCODE) { throw "Compilation failed for $source." }
    $file
}

. (Join-Path $repo 'modern/game/x64_regression_dependencies.ps1')
$dependencies = Get-X64RegressionDependencies $build
$objects = Get-X64GameObjects $build
$replaced = @($updated | ForEach-Object { Split-Path -Leaf $_ })
$inputs = foreach ($file in $objects) {
    if ($file.Name -notin $replaced) { '"' + $file.FullName + '"' }
}
$inputs += $updated | ForEach-Object { '"' + $_ + '"' }
$arguments = @('/NOLOGO', '/MACHINE:X64', '/SUBSYSTEM:CONSOLE', '/INCREMENTAL:NO', "/OUT:`"$exe`"", "`"$object`"") +
    $inputs + @("`"$build/Release/yr_modern_core.lib`"") + $dependencies.Libraries
$response = Join-Path $output 'sidebar_hud_link.rsp'
try {
    [IO.File]::WriteAllLines($response, $arguments, [Text.Encoding]::Unicode)
    & link.exe "@$response"
    if ($LASTEXITCODE) { throw 'Sidebar HUD fixture link failed.' }
} finally {
    Remove-Item -LiteralPath $response -ErrorAction SilentlyContinue
}
foreach ($device in 'warp', 'hardware') {
    $fixtureArgs = @($device)
    if ($assets) { $fixtureArgs += $assets }
    Invoke-X64RegressionFixture $exe $dependencies.RuntimeDirectory $fixtureArgs
    if ($device -eq 'hardware' -and $LASTEXITCODE -eq 77) {
        Write-Host 'SKIP hardware (D3D feature level 11.0 unavailable)'
        continue
    }
    if ($LASTEXITCODE) { throw "Sidebar HUD fixture failed on $device (exit $LASTEXITCODE)." }
}
