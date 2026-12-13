# SPDX-License-Identifier: GPL-3.0-or-later
# Run from an x64 v145 developer shell. No installed game is started or changed.
param(
    [Parameter(Mandatory)][string]$BuildDirectory,
    [Parameter(Mandatory)][string]$CoreDirectory,
    [Parameter(Mandatory)][string]$OutputDirectory
)
$ErrorActionPreference = 'Stop'
$repo = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..')).Path
$build = (Resolve-Path -LiteralPath $BuildDirectory).Path
$core = (Resolve-Path -LiteralPath $CoreDirectory).Path
$output = (New-Item -ItemType Directory -Force -Path $OutputDirectory).FullName
$headers = Join-Path $core 'legacy-headers'
$coreLibrary = Join-Path $core 'Release/yr_modern_core.lib'
if (!(Test-Path -LiteralPath $coreLibrary)) { throw 'Build the current Release yr_modern_core first.' }
$flags = @('/nologo', '/c', '/std:c++20', '/O2', '/Z7', '/EHsc', '/MD', '/DNDEBUG', '/DWIN32',
    '/DYR_MODERN_BUILD', '/DYR_X64_DX11', '/DNO_BLOWFISH_DLL', '/D_CRT_SECURE_NO_WARNINGS',
    '/D_CRT_NONSTDC_NO_WARNINGS', '/Zc:strictStrings-', '/utf-8',
    "/I$headers", "/I$headers/vqalib", "/I$repo/modern")
foreach ($entry in @(@('facing', 'src/facing.cpp'), @('startup', 'src/startup.cpp'),
    @('exception_report_game_check', 'modern/game/exception_report_game_check.cpp'))) {
    & cl.exe @flags "/Fo$output/$($entry[0]).obj" "$repo/$($entry[1])"
    if ($LASTEXITCODE) { throw "$($entry[0]) compilation failed." }
}
$objects = Get-ChildItem -LiteralPath "$build/modern/game/yr_game_x64.dir/Release" -Recurse -File -Filter '*.obj'
if ($objects.Count -lt 100) { throw 'Supply a matching compiled Release x64 game snapshot.' }
$inputs = $objects | Where-Object Name -notin 'facing.obj', 'startup.obj' | ForEach-Object { '"' + $_.FullName + '"' }
. "$repo/modern/game/x64_regression_dependencies.ps1"
$dependencies = Get-X64RegressionDependencies $build
$exe = Join-Path $output 'exception_report_game_check.exe'
$arguments = @('/NOLOGO', '/MACHINE:X64', '/SUBSYSTEM:CONSOLE', '/INCREMENTAL:NO', '/DEBUG',
    ('/OUT:"' + $exe + '"'), ('"' + "$output/exception_report_game_check.obj" + '"'),
    ('"' + "$output/facing.obj" + '"'), ('"' + "$output/startup.obj" + '"'),
    ('"' + $coreLibrary + '"')) + $inputs + $dependencies.Libraries
$response = Join-Path $output 'exception-report.rsp'
[IO.File]::WriteAllLines($response, $arguments, [Text.Encoding]::Unicode)
& link.exe "@$response"
if ($LASTEXITCODE) { throw 'Production reporter fixture link failed.' }
Push-Location -LiteralPath $output
try {
    Invoke-X64RegressionFixture $exe $dependencies.RuntimeDirectory
    if ($LASTEXITCODE) { throw 'Production reporter fixture failed.' }
} finally { Pop-Location }
