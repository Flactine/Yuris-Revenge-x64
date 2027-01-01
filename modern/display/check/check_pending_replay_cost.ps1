# SPDX-License-Identifier: GPL-3.0-or-later
# Run from an x64 VS developer shell at the repo root.
param([string]$BuildDirectory = 'build/combo-input/current',
      [string]$OutputDirectory = 'build/gpu-c1-cost',
      [switch]$TerrainMirrorsOnly)
$ErrorActionPreference = 'Stop'
$build = (Resolve-Path -LiteralPath $BuildDirectory).Path
$repo = (Resolve-Path -LiteralPath "$PSScriptRoot/../../..").Path
$out = (New-Item -ItemType Directory -Force -Path $OutputDirectory).FullName
. "$repo/modern/game/x64_regression_dependencies.ps1"
$deps = Get-X64RegressionDependencies $build
$fixture = 'pending_replay_cost'
$flags = '/nologo','/c','/std:c++20','/O2','/EHsc','/MD','/DNDEBUG','/DWIN32',
    '/DYR_MODERN_BUILD','/DYR_X64_DX11','/DNO_BLOWFISH_DLL','/D_CRT_SECURE_NO_WARNINGS',
    '/D_CRT_NONSTDC_NO_WARNINGS','/Zc:strictStrings-',"/I$build/legacy-headers",
    "/I$build/legacy-headers/vqalib","/I$repo/modern","/I$repo/modern/game","/I$out"
# Each executable links the Release objects once, replacing only the batch TU.
$objects = foreach ($obj in Get-X64GameObjects $build) {
    if ($obj.Name -notin 'gpu_sprite_batch.obj','gpu_sprite_batch.cpp.obj') { '"' + $obj.FullName + '"' }
}
$sourcePath = "$repo/modern/game/gpu_sprite_batch.cpp"
function Get-BatchDigest {
    $sha = [Security.Cryptography.SHA256]::Create()
    try { [BitConverter]::ToString($sha.ComputeHash([IO.File]::ReadAllBytes($sourcePath))).Replace('-', '') }
    finally { $sha.Dispose() }
}
$hash = Get-BatchDigest
Write-Host "gpu_sprite_batch.cpp SHA256 $hash"
$batch = Get-Content -LiteralPath $sourcePath -Raw -Encoding UTF8
# Instrument only a private build input. Fail on drift rather than silently miscount.
function Add-CostProbe([string]$source, [string]$anchor, [string]$probe) {
    if ($source.IndexOf($anchor) -lt 0 -or $source.IndexOf($anchor) -ne $source.LastIndexOf($anchor)) {
        throw "Update C1 probe at $anchor"
    }
    return $source.Replace($anchor, "$probe $anchor")
}
$passes = @('time')
$fixtureArgs = @('--terrain-mirrors')
if (!$TerrainMirrorsOnly) {
    $passes = @('count','time')
    $fixtureArgs = @()
    $batch = Add-CostProbe $batch 'auto selected = range.count;' '::ReplayCost::initialHits = range.count;'
    $batch = Add-CostProbe $batch 'const auto& earlier = batch.pending[i - 1];' '++::ReplayCost::visited;'
    $batch = Add-CostProbe $batch 'if (!Is_Warp(c.mode) && !index.box.Hits' '++::ReplayCost::visited;'
    $batch = Add-CostProbe $batch 'if (Needs_Earlier_Draw(tail, area, earlier))' '++::ReplayCost::compared;'
    $batch = Add-CostProbe $batch 'const auto& later = batch.pending[next];' '++::ReplayCost::compared;'
    $counterDecl = 'namespace ReplayCost { extern unsigned long long initialHits, visited, compared; }'
}
Push-Location -LiteralPath $out
try {
    foreach ($mode in $passes) {
        $name = "${fixture}_$mode"
        $options = $flags + "/Fo$name.obj"
        $queue = $sourcePath
        if ($mode -eq 'count') {
            [IO.File]::WriteAllText("$out/c1_counted.cpp", "$counterDecl`n$batch")
            $options += '/DC1_COUNT'
            $queue = "$out/c1_counted.cpp"
        }
        & cl.exe @flags "/Fo${name}_queue.obj" $queue
        if ($LASTEXITCODE) { throw "$name queue compile failed" }
        & cl.exe @options "$PSScriptRoot/$fixture.cpp"
        if ($LASTEXITCODE) { throw "$name compile failed" }
        $link = @('/NOLOGO','/MACHINE:X64','/SUBSYSTEM:CONSOLE','/INCREMENTAL:NO',
            "/OUT:$name.exe","$name.obj","${name}_queue.obj") + $objects + @('"' + "$build/Release/yr_modern_core.lib" + '"') + $deps.Libraries
        [IO.File]::WriteAllLines("$out/$name.rsp", $link, [Text.Encoding]::Unicode)
        & link.exe "@$name.rsp"
        if ($LASTEXITCODE) { throw "$name link failed" }
        Invoke-X64RegressionFixture "$out/$name.exe" $deps.RuntimeDirectory $fixtureArgs
        if ($LASTEXITCODE) { throw "$name failed" }
        if ($mode -eq 'time' -and !$TerrainMirrorsOnly) {
            foreach ($trace in 'off','default','fast') {
                $csv = "gpu_cost_$trace.csv"
                Invoke-X64RegressionFixture "$out/$name.exe" $deps.RuntimeDirectory @($trace, $csv)
                if ($LASTEXITCODE) { throw "C8 $trace failed" }
                if ($trace -ne 'off') {
                    $rows = Import-Csv -LiteralPath $csv
                    if ($rows.Count -ne 4098 -or $rows[4095].commands -ne '4095' -or
                        $rows[4095].caller -ne 'cost.lock' -or $rows[-2].operation -ne 'replay_selected' -or
                        $rows[-2].reason -ne 'region' -or $rows[-2].caller -ne 'XSurface.Get_Pixel' -or
                        $rows[-2].commands -ne '2' -or $rows[-2].x -ne '4' -or $rows[-2].y -ne '2' -or
                        $rows[-2].width -ne '1' -or $rows[-2].height -ne '1' -or
                        $rows[-1].reason -ne 'unbounded' -or $rows[-1].caller -ne 'DSurface.Lock' -or
                        $rows[-1].width -ne '12' -or $rows[-1].height -ne '6' -or
                        ($trace -eq 'fast' -and ($rows[-2].caller_rvas -or $rows[-1].caller_rvas)) -or
                        ($trace -eq 'default' -and (!$rows[-2].caller_rvas -or !$rows[-1].caller_rvas))) {
                        throw "C8 $trace log mismatch"
                    }
                }
            }
        }
    }
    if ((Get-BatchDigest) -ne $hash) {
        throw 'Batch source changed during measurement. Rerun both passes.'
    }
} finally {
    Pop-Location
}
