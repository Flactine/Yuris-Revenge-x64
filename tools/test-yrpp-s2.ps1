# SPDX-License-Identifier: GPL-3.0-or-later
# Explicit opt-in integration. The engine and each plugin still build separately.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$PhobosSource,
    [string]$BuildDir = 'build/v145-x64'
)
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$source = (Resolve-Path -LiteralPath $PhobosSource).Path
if (![IO.Path]::IsPathRooted($BuildDir)) { $BuildDir = Join-Path $root $BuildDir }
$build = (Resolve-Path -LiteralPath $BuildDir).Path
$cmake = ((Select-String -LiteralPath (Join-Path $build 'CMakeCache.txt') -Pattern '^CMAKE_COMMAND:INTERNAL=').Line -split '=',2)[1]
$ctest = Join-Path (Split-Path $cmake) 'ctest.exe'
$toolchain = @()
$entry = Select-String -LiteralPath (Join-Path $build 'CMakeCache.txt') -Pattern '^CMAKE_CXX_COMPILER:[^=]+=(.+)$'
if ($entry -and (Test-Path -LiteralPath $entry.Matches[0].Groups[1].Value -PathType Leaf)) {
    $toolchain += "-DCMAKE_CXX_COMPILER=$($entry.Matches[0].Groups[1].Value)"
}
foreach ($header in 'placing_candidates.h','phobos_rule_views.h','yrpp_building.h','phase3_rules_api.h','placing_api.h','techno_ref_api.h','yrpp_read.hpp','yrpp_coord.hpp',
                     'yrpp_timer.hpp','yrpp_events.hpp','yrpp_ini.hpp') {
    $native = [IO.File]::ReadAllText((Join-Path $root "modern/game/extensions/$header"))
    $sdk = [IO.File]::ReadAllText((Join-Path $source "sdk/$header"))
    # The standalone SDK ships the same SelectedDisplay contract under a shorter name.
    if ($header -eq 'phobos_rule_views.h') {
        $sdk = $sdk.Replace('#include "selected_display.h"', '#include "selected_display_api.h"')
    }
    if ($header -eq 'phase3_rules_api.h') {
        $sdk = $sdk -replace '(?s)\r?\n// Provider-local entry points.*?(?=#ifdef __cplusplus)', ''
    }
    if ($native.Replace("`r`n","`n") -cne $sdk.Replace("`r`n","`n")) { throw "SDK mismatch in $header" }
}
& $cmake --build $build --config Release --target yr_game_x64 --parallel 6
if ($LASTEXITCODE) { throw 'Release engine build failed' }
foreach ($mode in 'OFF','ON') {
    $dir = Join-Path $build "yrpp-s2/$mode"
    & $cmake -S $source -B $dir -G 'Visual Studio 18 2026' -A x64 -T v145 @toolchain -DBUILD_TESTING=ON -DYRPP_S1_PROBE=OFF "-DYRPP_S2_PLACEMENT=$mode"
    if ($LASTEXITCODE) { throw "Cannot configure S2 $mode" }
    & $cmake --build $dir --config Release --parallel 6
    if ($LASTEXITCODE) { throw "Cannot build S2 $mode" }
    & $ctest --test-dir $dir -C Release --output-on-failure --no-tests=error
    if ($LASTEXITCODE) { throw "Standalone tests failed for S2 $mode" }
    $dll = Join-Path $dir 'Release/Phobos-x64.dll'
    $result = & (Join-Path $PSScriptRoot 'test-native-ares.ps1') -Suite phobos -Configuration Release -SkipBuild -BuildDir $build -PhobosDll $dll
    $result
    $expected = if ($mode -eq 'ON') { '^PASS S2 512 rows agree' } else { '^PASS S2 short table keeps native filter' }
    if (!($result -match $expected)) { throw "Missing placement result for S2 $mode" }
}
