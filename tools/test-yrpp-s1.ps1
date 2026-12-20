# SPDX-License-Identifier: GPL-3.0-or-later
# This integration test is opt-in. Neither plugin includes engine source files.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$PhobosSource,
    [Parameter(Mandatory)][string]$TelescopeSource,
    [string]$BuildDir = 'build/v145-x64',
    [switch]$SkipEngineBuild
)
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$p = (Resolve-Path -LiteralPath $PhobosSource).Path
$k = (Resolve-Path -LiteralPath $TelescopeSource).Path
if (![IO.Path]::IsPathRooted($BuildDir)) { $BuildDir = Join-Path $root $BuildDir }
$build = (Resolve-Path -LiteralPath $BuildDir).Path
$cmake = ((Select-String -LiteralPath (Join-Path $build 'CMakeCache.txt') -Pattern '^CMAKE_COMMAND:INTERNAL=').Line -split '=',2)[1]
foreach ($header in 'techno_ref_api.h','yrpp_read.hpp','yrpp_coord.hpp','yrpp_timer.hpp','yrpp_target.hpp') {
    # Separate Git checkouts may have different core.autocrlf settings.
    $canonical = [IO.File]::ReadAllText((Join-Path $root "modern/game/extensions/$header")).Replace("`r`n","`n")
    foreach ($src in $p,$k) {
        $copy = [IO.File]::ReadAllText((Join-Path $src "sdk/$header")).Replace("`r`n","`n")
        if (![string]::Equals($canonical, $copy, [StringComparison]::Ordinal)) {
            throw "SDK mismatch in $(Split-Path $src -Leaf)/sdk/$header"
        }
    }
}
$test = Join-Path $build 'yrpp-s1'
foreach ($side in 'phobos','telescope') {
    $source = if ($side -eq 'phobos') { $p } else { $k }
    $target = if ($side -eq 'phobos') { 'yr_phobos' } else { 'kaleidoscope_x64' }
    $dir = Join-Path $test $side
    & $cmake -S $source -B $dir -G 'Visual Studio 18 2026' -A x64 -T v145 -DBUILD_TESTING=OFF -DYRPP_S1_PROBE=ON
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
& (Join-Path $PSScriptRoot 'test-native-ares.ps1') @arguments
