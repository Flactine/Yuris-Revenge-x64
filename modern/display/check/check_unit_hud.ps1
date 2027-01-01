# SPDX-License-Identifier: GPL-3.0-or-later
# Run from a VS x64 developer shell with matching Release objects.
param(
    [Parameter(Mandatory)][string]$BuildDirectory,
    [Parameter(Mandatory)][string]$OutputDirectory,
    [string]$MixDirectory,
    [switch]$BattleEffectsOnly,
    [switch]$NestedDrawOnly,
    [switch]$PointerOnly,
    [switch]$TacticalMarkersOnly,
    [switch]$PlanningOnly,
    [switch]$SparklesOnly,
    [switch]$RadialOnly,
    [switch]$VehicleShapeOnly,
    [switch]$HealthOnly,
    [switch]$ActorShapesOnly,
    [switch]$ProgressServiceOnly,
    [string]$EngineSourceDirectory = (Join-Path $PSScriptRoot '../../..'),
    [string]$GameSourceDirectory = (Join-Path $PSScriptRoot '../../../src')
)

$ErrorActionPreference = 'Stop'
$fixtures = @(
    if ($BattleEffectsOnly)  { @{ Option = '--battle-effects' } }
    if ($PointerOnly)        { @{ Option = '--pointer'; Native = '--native-pointer' } }
    if ($NestedDrawOnly)     { @{ Option = '--nested-draw'; Native = '--native-walk' } }
    if ($TacticalMarkersOnly){ @{ Option = '--tactical-markers'; Native = '--native-markers' } }
    if ($PlanningOnly)       { @{ Option = '--planning'; Native = '--native-planning' } }
    if ($SparklesOnly)       { @{ Option = '--sparkles'; Native = '--native-sparkles' } }
    if ($RadialOnly)         { @{ Option = '--radial'; Native = '--native-radial' } }
    if ($VehicleShapeOnly)   { @{ Option = '--vehicle-shape' } }
    if ($HealthOnly)         { @{ Option = '--health-runs' } }
    if ($ActorShapesOnly)    { @{ Option = '--actor-shapes' } }
    if ($ProgressServiceOnly) { @{ Option = '--progress-service' } }
)
# Multiple focused cases use the same Release inputs. Link once and launch
# a clean fixture process for each requested case and traversal mode.
$repo = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '../../..')).Path
$engine = (Resolve-Path -LiteralPath $EngineSourceDirectory).Path
$game = (Resolve-Path -LiteralPath $GameSourceDirectory).Path
$build = (Resolve-Path -LiteralPath $BuildDirectory).Path
$out = (New-Item -ItemType Directory -Force -Path $OutputDirectory).FullName
$mix = if ($MixDirectory) { (Resolve-Path -LiteralPath $MixDirectory).Path }
. (Join-Path $repo 'modern/game/x64_regression_dependencies.ps1')
$dependencies = Get-X64RegressionDependencies $build
$flags = @('/nologo', '/c', '/std:c++20', '/O2', '/EHsc', '/MD', '/DNDEBUG', '/DWIN32',
    '/DYR_MODERN_BUILD', '/DYR_X64_DX11', '/DNO_BLOWFISH_DLL', '/D_CRT_SECURE_NO_WARNINGS',
    '/D_CRT_NONSTDC_NO_WARNINGS', '/Zc:strictStrings-', "/I$build/legacy-headers",
    "/I$build/legacy-headers/vqalib", "/I$engine/src/resources", "/I$engine/modern")

$savedPeer = $env:YR_TEST_PROGRESS_DLL
Push-Location -LiteralPath $out
try {
    if ($ProgressServiceOnly) {
        # Only the YR_B_PROBE_REFS variant registers the progress bar service.
        $peer = "$build/modern/game/Release/yrpp_b_refs_peer.dll"
        if (!(Test-Path -LiteralPath $peer)) { throw 'Build yrpp_b_refs_peer (Release) for -ProgressServiceOnly.' }
        $env:YR_TEST_PROGRESS_DLL = (Resolve-Path -LiteralPath $peer).Path
    }
    # For a focused check of this workspace, link the fixture to the same
    # Release objects as the game. Keep source overrides for comparisons.
    $replacements = @()
    $sources = @("$PSScriptRoot/unit_hud_check.cpp")
    if (!$fixtures.Count -or $engine -ne $repo -or $game -ne (Join-Path $repo 'src')) {
        $sources += @("$engine/modern/game/gpu_sprite_batch.cpp", "$game/tactical.cpp", "$game/techno.cpp")
        $replacements = @('gpu_sprite_batch.obj', 'tactical.obj', 'techno.obj')
    }
    & cl.exe @flags /MP3 @sources
    if ($LASTEXITCODE) { throw 'Unit HUD compilation failed.' }
    $objects = Get-X64GameObjects $build
    $inputs = foreach ($object in $objects) {
        if ($object.Name -notin $replacements) { '"' + $object.FullName + '"' }
    }
    $exe = Join-Path $out 'unit_hud_check.exe'
    $arguments = @('/NOLOGO', '/MACHINE:X64', '/SUBSYSTEM:CONSOLE', '/INCREMENTAL:NO',
        '/OUT:unit_hud_check.exe', 'unit_hud_check.obj') + $replacements +
        $inputs + @('"' + "$build/Release/yr_modern_core.lib" + '"') + $dependencies.Libraries
    $response = Join-Path $out 'unit_hud_link.rsp'
    [IO.File]::WriteAllLines($response, $arguments, [Text.Encoding]::Unicode)
    & link.exe "@$response"
    if ($LASTEXITCODE) { throw 'Unit HUD link failed.' }
    if (!$fixtures.Count) { $fixtures = @(@{ Option = $mix }) }
    foreach ($device in 'warp', 'hardware') {
        foreach ($fixture in $fixtures) {
            $options = @($device)
            if ($fixture.Option) { $options += $fixture.Option }
            Invoke-X64RegressionFixture $exe $dependencies.RuntimeDirectory $options
            if ($device -eq 'hardware' -and $LASTEXITCODE -eq 77) {
                Write-Host 'SKIP hardware (D3D feature level 11.0 unavailable)'
                break
            }
            if ($LASTEXITCODE) { throw "Unit HUD check failed on $options (exit $LASTEXITCODE)." }
            if ($fixture.ContainsKey('Native')) {
                $native = $fixture.Native
                Invoke-X64RegressionFixture $exe $dependencies.RuntimeDirectory @($device, $native)
                if ($LASTEXITCODE) { throw "Native display walk $native failed on $device (exit $LASTEXITCODE)." }
            }
        }
    }
} finally {
    if ($ProgressServiceOnly) { $env:YR_TEST_PROGRESS_DLL = $savedPeer }
    Pop-Location
}
