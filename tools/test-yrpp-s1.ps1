# SPDX-License-Identifier: GPL-3.0-or-later
# This integration test is opt-in. Neither plugin includes engine source files.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$PhobosSource,
    [Parameter(Mandatory)][string]$TelescopeSource,
    [string]$BuildDir = 'build/v145-x64',
    [switch]$SkipEngineBuild,
    [switch]$MeasureArea
)
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$p = (Resolve-Path -LiteralPath $PhobosSource).Path
$k = (Resolve-Path -LiteralPath $TelescopeSource).Path
if (![IO.Path]::IsPathRooted($BuildDir)) { $BuildDir = Join-Path $root $BuildDir }
$build = (Resolve-Path -LiteralPath $BuildDir).Path
$cmake = ((Select-String -LiteralPath (Join-Path $build 'CMakeCache.txt') -Pattern '^CMAKE_COMMAND:INTERNAL=').Line -split '=',2)[1]
# Preserve an explicit host compiler path when VS discovery cannot round-trip
# a non-ASCII installation directory. No project or import library is shared.
$toolchain = @()
$entry = Select-String -LiteralPath (Join-Path $build 'CMakeCache.txt') -Pattern '^CMAKE_CXX_COMPILER:[^=]+=(.+)$'
if ($entry -and (Test-Path -LiteralPath $entry.Matches[0].Groups[1].Value -PathType Leaf)) {
    $toolchain += "-DCMAKE_CXX_COMPILER=$($entry.Matches[0].Groups[1].Value)"
}
foreach ($header in 'techno_ref_api.h','yrpp_read.hpp','yrpp_coord.hpp','yrpp_timer.hpp','yrpp_target.hpp',
                      'yrpp_cell.hpp','yrpp_space.hpp','simulation_api.h','scenario_commands_api.h','yrpp_simulation.hpp',
                      'yrpp_ini.hpp','yrpp_events.hpp','yrpp_state.hpp','yrpp_services.hpp','yrpp_sdk.hpp','ini_keys.h','extension.h','team_load_api.h','controls_api.h','local_events_api.h',
                      'yrpp_bind.hpp','yrpp_catalog.hpp','yrpp_contracts.inc') {
    # Separate Git checkouts may have different core.autocrlf settings.
    $canonical = [IO.File]::ReadAllText((Join-Path $root "modern/game/extensions/$header")).Replace("`r`n","`n")
    foreach ($src in $p,$k) {
        $copy = [IO.File]::ReadAllText((Join-Path $src "sdk/$header")).Replace("`r`n","`n")
        if (![string]::Equals($canonical, $copy, [StringComparison]::Ordinal)) {
            throw "SDK mismatch in $(Split-Path $src -Leaf)/sdk/$header"
        }
    }
}
# The counter provider and its local policy helpers are maintained separately.
foreach ($header in 'yrpp_counter.hpp','counter_policy.h','unit_policy.h','core_policy.h','upgrade_policy.h','counter_slots.h') {
    $native = [IO.File]::ReadAllText((Join-Path $root "modern/game/extensions/$header")).Replace("`r`n","`n")
    $copy = [IO.File]::ReadAllText((Join-Path $k "sdk/$header")).Replace("`r`n","`n")
    if ($native -cne $copy) { throw "Telescope SDK mismatch in $header" }
}
$test = Join-Path $build 'yrpp-s1'
foreach ($side in 'phobos','telescope') {
    $source = if ($side -eq 'phobos') { $p } else { $k }
    $target = if ($side -eq 'phobos') { 'yr_phobos' } else { 'kaleidoscope_x64' }
    $dir = Join-Path $test $side
    & $cmake -S $source -B $dir -G 'Visual Studio 18 2026' -A x64 -T v145 @toolchain -DBUILD_TESTING=OFF -DYRPP_S1_PROBE=ON
    if ($LASTEXITCODE) { throw "Cannot configure $side S1 probe" }
    & $cmake --build $dir --config Release --target $target --parallel 6
    if ($LASTEXITCODE) { throw "Cannot build $side S1 probe" }
}
$arguments = @{
    BuildDir = $build
    Configuration = 'Release'
    Suite = 'yrpp'
    SkipBuild = $SkipEngineBuild
    PhobosDll = Join-Path $test 'phobos/Release/Phobos-x64.dll'
    KaleidoscopeDll = Join-Path $test 'telescope/Release/Kaleidoscope-x64.dll'
}
$prior = $env:YRPP_MEASURE_AREA
try {
    if ($MeasureArea) { $env:YRPP_MEASURE_AREA = '1' }
    & (Join-Path $PSScriptRoot 'test-native-ares.ps1') @arguments
} finally {
    $env:YRPP_MEASURE_AREA = $prior
}
