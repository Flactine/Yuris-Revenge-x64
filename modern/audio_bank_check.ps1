# SPDX-License-Identifier: GPL-3.0-or-later
# Run from an x64 developer shell with a Release game build and local language MIX files.
param(
    [Parameter(Mandatory)][string]$BuildDirectory,
    [Parameter(Mandatory)][string]$OutputDirectory,
    [Parameter(Mandatory)][string[]]$Archive,
    [switch]$Benchmark
)
$ErrorActionPreference = 'Stop'
$repo = Split-Path $PSScriptRoot -Parent
$build = (Resolve-Path -LiteralPath $BuildDirectory).Path
$out = (New-Item -ItemType Directory -Path $OutputDirectory -Force).FullName
$paths = (Resolve-Path -LiteralPath $Archive).Path
. "$PSScriptRoot/game/x64_regression_dependencies.ps1"
$dependencies = Get-X64RegressionDependencies $build
$headers = "$build/legacy-headers"
$response = Join-Path $out ([IO.Path]::GetRandomFileName())
Push-Location -LiteralPath $out
try {
    & cl.exe /nologo /c /O2 /Gy /Gw /MD /EHsc /std:c++20 /Zc:strictStrings- /DNDEBUG /DWIN32 `
        /DYR_MODERN_BUILD /DYR_X64_DX11 /DNO_BLOWFISH_DLL /D_CRT_SECURE_NO_WARNINGS /D_CRT_NONSTDC_NO_WARNINGS `
        "/I$headers" "/I$headers/vqalib" "/I$repo/modern" "/I$repo/src/wpaudio" "$PSScriptRoot/audio_bank_check.cpp"
    if ($LASTEXITCODE) { throw 'Audio bank fixture build failed.' }
    $objects = foreach ($file in (Get-X64GameObjects $build)) {
        '"' + $file.FullName + '"'
    }
    $link = @('/NOLOGO', '/MACHINE:X64', '/SUBSYSTEM:CONSOLE', '/INCREMENTAL:NO', '/OPT:REF',
        '/OUT:audio_bank_check.exe', 'audio_bank_check.obj') + $objects +
        @("`"$build/Release/yr_modern_core.lib`"") + $dependencies.Libraries
    [IO.File]::WriteAllLines($response, $link, [Text.Encoding]::Unicode)
    & link.exe "@$response"
    if ($LASTEXITCODE) { throw 'Audio bank fixture link failed.' }
    foreach ($path in $paths) {
        $options = @($path)
        if ($Benchmark) { $options += '--bench' }
        Invoke-X64RegressionFixture "$out/audio_bank_check.exe" $dependencies.RuntimeDirectory $options
        if ($LASTEXITCODE) { throw "Audio bank fixture failed for $path ($LASTEXITCODE)." }
    }
} finally {
    Remove-Item -LiteralPath $response -ErrorAction SilentlyContinue
    Pop-Location
}
