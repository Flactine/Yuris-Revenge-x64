# SPDX-License-Identifier: GPL-3.0-or-later
# Run from an x64 v145 developer shell with matching Release DX11 objects.
param(
    [Parameter(Mandatory)][string]$BuildDirectory,
    [Parameter(Mandatory)][string]$OutputDirectory
)
$ErrorActionPreference = 'Stop'
$repo = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '../../..')).Path
$build = (Resolve-Path -LiteralPath $BuildDirectory).Path
$output = (New-Item -ItemType Directory -Force -Path $OutputDirectory).FullName
. (Join-Path $repo 'modern/game/x64_regression_dependencies.ps1')
$dependencies = Get-X64RegressionDependencies $build
Push-Location -LiteralPath $output
try {
    $flags = @('/nologo', '/c', '/std:c++20', '/O2', '/EHsc', '/MD', '/DNDEBUG', '/DWIN32',
        '/DYR_MODERN_BUILD', '/DYR_X64_DX11', '/DNO_BLOWFISH_DLL', '/D_CRT_SECURE_NO_WARNINGS',
        '/D_CRT_NONSTDC_NO_WARNINGS', '/Zc:strictStrings-', "/I$build/legacy-headers",
        "/I$build/legacy-headers/vqalib", "/I$repo/modern", "/I$repo/src/resources")
    & cl.exe @flags "$PSScriptRoot/ownrdraw_combo_check.cpp"
    if ($LASTEXITCODE) { throw 'Combo fixture compilation failed.' }
    $inputs = foreach ($file in Get-ChildItem -LiteralPath "$build/modern/game/yr_game_x64.dir/Release" -Recurse -File -Filter '*.obj') {
        if ($file.Name -ne 'ownrdraw.obj') { '"' + $file.FullName + '"' }
    }
    $arguments = @('/NOLOGO', '/MACHINE:X64', '/SUBSYSTEM:CONSOLE', '/INCREMENTAL:NO',
        '/OUT:ownrdraw_combo_check.exe', 'ownrdraw_combo_check.obj') + $inputs +
        @('"' + "$build/Release/yr_modern_core.lib" + '"') + $dependencies.Libraries
    [IO.File]::WriteAllLines("$output/combo.rsp", $arguments, [Text.Encoding]::Unicode)
    & link.exe '@combo.rsp'
    if ($LASTEXITCODE) { throw 'Combo fixture link failed.' }
    Invoke-X64RegressionFixture "$output/ownrdraw_combo_check.exe" $dependencies.RuntimeDirectory @()
    if ($LASTEXITCODE) { throw "Combo fixture failed ($LASTEXITCODE)." }
} finally {
    Pop-Location
}
