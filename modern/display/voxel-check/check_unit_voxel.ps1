# SPDX-License-Identifier: GPL-3.0-or-later
# Run from an x64 MSVC developer shell with a Release x64 game build.
param(
    [Parameter(Mandatory)][string]$BuildDirectory,
    [Parameter(Mandatory)][string]$OutputDirectory,
    [Parameter(Mandatory)][string]$MixDirectory,
    [string]$HeaderDirectory = "$BuildDirectory/legacy-headers",
    [switch]$PowerSaving,
    [switch]$WaterOnly,
    [switch]$FactoryOnly,
    [switch]$VoxelRowsOnly
)

$ErrorActionPreference = 'Stop'
$build = (Resolve-Path -LiteralPath $BuildDirectory).Path
$mix = (Resolve-Path -LiteralPath $MixDirectory).Path
$repo = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '../../..')).Path
$output = (New-Item -ItemType Directory -Force -Path $OutputDirectory).FullName
$projectFile = Join-Path $build 'modern/game/yr_game_x64.vcxproj'
$project = if (Test-Path -LiteralPath $projectFile) { Get-Content -LiteralPath $projectFile -Raw }
$runtime = if ($project -match '<RuntimeLibrary>MultiThreaded</RuntimeLibrary>') { '/MT' } else { '/MD' }
$flags = @('/nologo', '/c', '/std:c++20', '/O2', '/EHsc', $runtime, '/DNDEBUG', '/DWIN32', '/D_WINDOWS',
    '/DYR_MODERN_BUILD', '/DYR_X64_DX11', '/DNO_BLOWFISH_DLL', '/D_CRT_SECURE_NO_WARNINGS',
    '/D_CRT_NONSTDC_NO_WARNINGS', '/Zc:strictStrings-', "/I$HeaderDirectory",
    "/I$HeaderDirectory/vqalib", "/I$repo/src/resources", "/I$repo/modern")
if ($project -match 'YR_UNIT_GLB') { $flags += '/DYR_UNIT_GLB' }

# The batch is compiled into this fixture. Rebuild its HUD caller as well
# when linking against a donor predating the inline sidebar pip wrapper.
$sources = @("$repo/modern/game/gpu_sprite_batch.cpp", "$PSScriptRoot/unit_voxel_check.cpp", "$repo/src/unit.cpp", "$repo/src/techno.cpp",
    "$repo/src/objtype.cpp", "$repo/src/blit.cpp", "$repo/src/bullet.cpp", "$repo/src/voxlib.cpp", "$repo/src/power.cpp",
    "$repo/modern/display/dx11_voxel_raster.cpp", "$repo/modern/display/dx11_sprite_raster.cpp")
. (Join-Path $repo 'modern/game/x64_regression_dependencies.ps1')
$objects = Get-X64GameObjects $build
$selection = @()
if ($WaterOnly) { $selection += 'water' }
if (($FactoryOnly -and $VoxelRowsOnly) -or ($WaterOnly -and ($FactoryOnly -or $VoxelRowsOnly))) { throw 'Choose one focused vehicle check.' }
if ($FactoryOnly -or $VoxelRowsOnly) {
    # Targeted checks use the current Release objects, including the real queue and game callers.
    if ($objects.Name -notcontains 'yr_raster_bytecode.obj' -and $objects.Name -notcontains 'yr_raster_bytecode.cpp.obj') {
        throw 'Build the matching Release yr_game_x64 for a targeted vehicle check.'
    }
    $sources = @("$PSScriptRoot/unit_voxel_check.cpp")
    $selection += if ($FactoryOnly) { '--factory-only' } else { '--voxel-rows-only' }
}
# Exercise the game shader set, including the packed radius/opacity contract.
# Older build snapshots only provide the runtime shader compiler.
if ($objects.Name -contains 'yr_raster_bytecode.obj' -or $objects.Name -contains 'yr_raster_bytecode.cpp.obj') {
    $flags += '/DYR_PRECOMPILED_RASTER'
}
if ((Test-Path "$repo/modern/game/gpu_shroud.cpp") -and
    $objects.Name -notcontains 'gpu_shroud.obj' -and $objects.Name -notcontains 'gpu_shroud.cpp.obj') {
    $sources += @("$repo/modern/game/gpu_shroud.cpp", "$repo/modern/display/dx11_shroud_mask.cpp",
        "$repo/modern/shroud_blit.cpp")
}
& cl.exe @flags /MP4 "/Fo$output/" @sources
if ($LASTEXITCODE) { throw 'Vehicle fixture compilation failed.' }

$recompiled = @($sources | ForEach-Object { [IO.Path]::GetFileNameWithoutExtension($_) + '.obj' })
$inputs = foreach ($object in $objects) {
    if ($object.Name -notin $recompiled) { '"' + $object.FullName + '"' }
}
$dependencies = Get-X64RegressionDependencies $build
$exe = Join-Path $output 'unit_voxel_check.exe'
$response = Join-Path $output 'link.rsp'
# The nested vehicle and replay fixtures exceed the default 1 MiB stack.
# Reserve space in this diagnostic executable only.
$arguments = @('/NOLOGO', '/MACHINE:X64', '/SUBSYSTEM:CONSOLE', '/STACK:16777216', '/INCREMENTAL:NO', ('/OUT:"' + $exe + '"')) +
    @($sources | ForEach-Object { '"' + (Join-Path $output ([IO.Path]::GetFileNameWithoutExtension($_) + '.obj')) + '"' }) +
    $inputs + @('"' + "$build/Release/yr_modern_core.lib" + '"') + $dependencies.Libraries
[IO.File]::WriteAllLines($response, $arguments, [Text.Encoding]::Unicode)
& link.exe "@$response"
if ($LASTEXITCODE) { throw 'Vehicle fixture link failed.' }
$devices = 'warp', 'hardware'
if ($PowerSaving) { $devices += 'power-saving' }
foreach ($device in $devices) {
    Invoke-X64RegressionFixture $exe $dependencies.RuntimeDirectory (@($device, $mix) + $selection)
    if ($device -eq 'hardware' -and $LASTEXITCODE -eq 77) { continue }
    if ($LASTEXITCODE) { throw "Vehicle fixture failed on $device (exit $LASTEXITCODE)." }
}
