# SPDX-License-Identifier: GPL-3.0-or-later
# Run in x64 Visual Studio Developer PowerShell after a Release yr_game_x64 build.
param(
    [Parameter(Mandatory)][string]$BuildDirectory,
    [Parameter(Mandatory)][string]$OutputDirectory
)
$ErrorActionPreference = 'Stop'
$build = (Resolve-Path -LiteralPath $BuildDirectory).Path
$null = New-Item -ItemType Directory -Path $OutputDirectory -Force
$output = (Resolve-Path -LiteralPath $OutputDirectory).Path
. (Join-Path $PSScriptRoot '../../game/x64_regression_dependencies.ps1')
$objects = @(Get-X64GameObjects $build)
if (!($objects.Name -contains 'dsurface.obj')) { throw 'Build yr_game_x64 in Release first.' }
$fixtureObject = Join-Path $output 'memory_surface_check.obj'
& cl.exe /nologo /c /std:c++20 /O2 /EHsc /MD /DNDEBUG /DWIN32 /DYR_MODERN_BUILD /Zc:strictStrings- "/I$build/legacy-headers" "/Fo$fixtureObject" (Join-Path $PSScriptRoot 'memory_surface_check.cpp')
if ($LASTEXITCODE) { throw 'Memory surface check compilation failed.' }

$fixture = Join-Path $output 'memory_surface_check.exe'
$response = Join-Path $output 'link.rsp'
$dependencies = Get-X64RegressionDependencies $build
$core = Join-Path $build 'Release/yr_modern_core.lib'
$inputs = $objects | ForEach-Object { '"' + $_.FullName + '"' }
$argsForLink = @('/NOLOGO', '/MACHINE:X64', '/SUBSYSTEM:CONSOLE', '/INCREMENTAL:NO',
    ('/OUT:"' + $fixture + '"'), ('"' + $fixtureObject + '"')) + $inputs + @('"' + $core + '"') + $dependencies.Libraries
[IO.File]::WriteAllLines($response, $argsForLink, [Text.Encoding]::Unicode)
& link.exe "@$response"
if ($LASTEXITCODE) { throw 'Memory surface check link failed.' }
Invoke-X64RegressionFixture $fixture $dependencies.RuntimeDirectory
if ($LASTEXITCODE) { throw 'Memory surface check failed.' }
