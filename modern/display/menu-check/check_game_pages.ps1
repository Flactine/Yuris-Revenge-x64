# SPDX-License-Identifier: GPL-3.0-or-later
# VS x64 developer shell and matching Release objects. Omit MIX for isolated RGB888 pages.
param(
    [Parameter(Mandatory)][string]$BuildDirectory,
    [Parameter(Mandatory)][string]$OutputDirectory,
    [string]$MixDirectory,
    [string[]]$ReplacementObjects = @(),
    # Load the public programs from the matching game's linked bytecode.
    [switch]$UseGameShaders
)

$ErrorActionPreference = 'Stop'
$repo = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '../../..')).Path
$build = (Resolve-Path -LiteralPath $BuildDirectory).Path
$output = (New-Item -ItemType Directory -Force -Path $OutputDirectory).FullName
$mix = if ($MixDirectory) { (Resolve-Path -LiteralPath $MixDirectory).Path }
. (Join-Path $repo 'modern/game/x64_regression_dependencies.ps1')
$dependencies = Get-X64RegressionDependencies $build
$overrides = @{}
foreach ($file in $ReplacementObjects) {
    $item = Get-Item -LiteralPath $file
    $overrides[$item.Name] = $item.FullName
}

Push-Location -LiteralPath $output
try {
    $flags = @('/nologo', '/c', '/std:c++20', '/O2', '/EHsc', '/MD', '/DNDEBUG', '/DWIN32',
        '/DYR_MODERN_BUILD', '/DYR_X64_DX11', '/DNO_BLOWFISH_DLL', '/D_CRT_SECURE_NO_WARNINGS',
        '/D_CRT_NONSTDC_NO_WARNINGS', '/Zc:strictStrings-', "/I$build/legacy-headers",
        "/I$build/legacy-headers/vqalib", "/I$repo/modern", "/I$repo/src/resources")
    if ($UseGameShaders) { $flags += '/DYR_PRECOMPILED_RASTER' }
    & cl.exe @flags "$PSScriptRoot/dx11_page_check.cpp"
    if ($LASTEXITCODE) { throw 'Game page compilation failed.' }
    $objects = Get-X64GameObjects $build
    $inputs = foreach ($file in $objects) {
        $path = $file.FullName
        if ($overrides.ContainsKey($file.Name)) { $path = $overrides[$file.Name] }
        '"' + $path + '"'
    }
    $arguments = @('/NOLOGO', '/MACHINE:X64', '/SUBSYSTEM:CONSOLE', '/INCREMENTAL:NO',
        '/OUT:game_pages.exe', 'dx11_page_check.obj') + $inputs +
        @('"' + "$build/Release/yr_modern_core.lib" + '"') + $dependencies.Libraries
    if (!$UseGameShaders) { $arguments += 'd3dcompiler.lib' }
    $response = Join-Path $output 'game_pages.rsp'
    [IO.File]::WriteAllLines($response, $arguments, [Text.Encoding]::Unicode)
    & link.exe "@$response"
    if ($LASTEXITCODE) { throw 'Game page link failed.' }
    foreach ($device in 'warp', 'hardware') {
        $fixtureArgs = @($device)
        if ($mix) { $fixtureArgs += $mix }
        Invoke-X64RegressionFixture "$output/game_pages.exe" $dependencies.RuntimeDirectory $fixtureArgs
        if ($device -eq 'hardware' -and $LASTEXITCODE -eq 77) {
            Write-Host 'SKIP hardware (D3D11 unavailable)'
        } elseif ($LASTEXITCODE) { throw "Game page check failed on $device ($LASTEXITCODE)." }
    }
} finally {
    Pop-Location
}
