# SPDX-License-Identifier: GPL-3.0-or-later
# Run in an x64 developer shell against a matching Release game build.
param(
    [Parameter(Mandatory)][string]$BuildDirectory,
    [Parameter(Mandatory)][string]$OutputDirectory,
    [string]$MixDirectory,
    [switch]$TerrainPlanOnly,
    [string]$EngineSourceDirectory = (Join-Path $PSScriptRoot '../../..'),
    [switch]$PanCommandsOnly
)

$ErrorActionPreference = 'Stop'
if ($TerrainPlanOnly -and $PanCommandsOnly) { throw 'Select one terrain check.' }
if (($TerrainPlanOnly -or $PanCommandsOnly) -and $MixDirectory) { throw 'Focused terrain checks use generated map cells only.' }
$build = (Resolve-Path -LiteralPath $BuildDirectory).Path
$repo = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '../../..')).Path
$out = (New-Item -ItemType Directory -Force -Path $OutputDirectory).FullName
$mix = if ($MixDirectory) { (Resolve-Path -LiteralPath $MixDirectory).Path }
$engine = (Resolve-Path -LiteralPath $EngineSourceDirectory).Path
. (Join-Path $repo 'modern/game/x64_regression_dependencies.ps1')
$dependencies = Get-X64RegressionDependencies $build

# The off-screen fixture links the production queue to inspect pending and published draws.
$flags = @('/nologo', '/c', '/std:c++20', '/O2', '/EHsc', '/MD', '/DNDEBUG', '/DWIN32',
    '/DYR_MODERN_BUILD', '/DYR_X64_DX11', '/DNO_BLOWFISH_DLL', '/D_CRT_SECURE_NO_WARNINGS',
    '/D_CRT_NONSTDC_NO_WARNINGS', '/Zc:strictStrings-',
    "/I$build/legacy-headers", "/I$build/legacy-headers/vqalib", "/I$engine/modern")
Push-Location -LiteralPath $out
try {
    $sources = @("$engine/modern/game/gpu_sprite_batch.cpp", "$PSScriptRoot/terrain_smudge_check.cpp", "$repo/src/tactical.cpp", "$repo/src/smudtype.cpp",
        "$repo/src/cell.cpp", "$repo/src/abuffer.cpp", "$repo/src/zbuffer.cpp",
        "$repo/src/dsurface.cpp", "$repo/src/xsurface.cpp",
        "$engine/modern/display/dx11_sprite_raster.cpp", "$engine/modern/game/gpu_shroud.cpp")
    $localObjects = $sources | ForEach-Object { [IO.Path]::GetFileNameWithoutExtension($_) + '.obj' }
    $objects = Get-X64GameObjects $build
    if ($objects.Name -contains 'yr_raster_bytecode.obj' -or $objects.Name -contains 'yr_raster_bytecode.cpp.obj') {
        $flags += '/DYR_PRECOMPILED_RASTER'
    }
    & cl.exe @flags /MP4 @sources
    if ($LASTEXITCODE) { throw 'Terrain smudge compilation failed.' }
    $inputs = foreach ($object in $objects) {
        if ($object.Name -ne 'gpu_sprite_batch.obj' -and $object.Name -notin $localObjects) {
            '"' + $object.FullName + '"'
        }
    }
    $exe = Join-Path $out 'terrain_smudge_check.exe'
    $arguments = @('/NOLOGO', '/MACHINE:X64', '/SUBSYSTEM:CONSOLE', '/INCREMENTAL:NO',
        '/OUT:terrain_smudge_check.exe') + $localObjects + $inputs +
        @('"' + "$build/Release/yr_modern_core.lib" + '"') + $dependencies.Libraries
    $response = Join-Path $out 'terrain_smudge.rsp'
    [IO.File]::WriteAllLines($response, $arguments, [Text.Encoding]::Unicode)
    & link.exe "@$response"
    if ($LASTEXITCODE) { throw 'Terrain smudge link failed.' }
    foreach ($device in 'warp', 'hardware') {
        $options = @($device)
        if ($TerrainPlanOnly) { $options += '--terrain-plan' }
        if ($PanCommandsOnly) { $options += '--pan-commands' }
        if ($mix) { $options += $mix }
        Invoke-X64RegressionFixture $exe $dependencies.RuntimeDirectory $options
        if ($device -eq 'hardware' -and $LASTEXITCODE -eq 77) {
            Write-Host 'SKIP hardware (D3D11 feature level 11 unavailable)'
            continue
        }
        if ($LASTEXITCODE) { throw "Terrain smudge check failed on $device (exit $LASTEXITCODE)." }
    }
} finally {
    Pop-Location
}
