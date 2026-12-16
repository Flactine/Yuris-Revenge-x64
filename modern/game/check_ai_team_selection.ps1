# SPDX-License-Identifier: GPL-3.0-or-later
# Run from an x64 Visual Studio developer shell after building yr_game_x64 (Release).
param(
    [Parameter(Mandatory)][string]$BuildDirectory,
    [Parameter(Mandatory)][string]$OutputDirectory,
    [string]$TeamObject
)
$ErrorActionPreference = 'Stop'
$build = (Resolve-Path -LiteralPath $BuildDirectory).Path
$output = [IO.Path]::GetFullPath($OutputDirectory)
$null = New-Item -ItemType Directory -Force -Path $output
if (!(Test-Path -LiteralPath (Join-Path $build 'modern/game/Release/gamemd_x64.exe'))) {
    throw 'Build the full x64 game in Release first.'
}

$fixture = Join-Path $output 'ai_team_selection_check.obj'
& cl.exe /nologo /c /std:c++20 /O2 /EHsc /MD /DNDEBUG /DWIN32 /DYR_MODERN_BUILD /Zc:strictStrings- `
    "/I$build/legacy-headers" "/I$PSScriptRoot/.." "/Fo$fixture" (Join-Path $PSScriptRoot 'ai_team_selection_check.cpp')
if ($LASTEXITCODE) { throw 'AI selection fixture compilation failed.' }

$objects = @(Get-ChildItem -LiteralPath (Join-Path $build 'modern/game/yr_game_x64.dir/Release') -Recurse -File -Filter '*.obj')
$existing = @($objects | Where-Object Name -In 'teamtype.obj', 'teamtype.cpp.obj')
if ($existing.Count -ne 1) { throw 'Expected one teamtype object in the Release build.' }
if ($TeamObject) { $TeamObject = (Resolve-Path -LiteralPath $TeamObject).Path }
$inputs = foreach ($object in $objects) {
    $path = if ($TeamObject -and $object.FullName -eq $existing[0].FullName) { $TeamObject } else { $object.FullName }
    '"' + $path + '"'
}
. (Join-Path $PSScriptRoot 'x64_regression_dependencies.ps1')
$dependencies = Get-X64RegressionDependencies $build
$exe = Join-Path $output 'ai_team_selection_check.exe'
$response = Join-Path $output 'link.rsp'
$linkArgs = @('/NOLOGO', '/MACHINE:X64', '/SUBSYSTEM:CONSOLE', '/INCREMENTAL:NO',
    ('/OUT:"' + $exe + '"'), ('"' + $fixture + '"')) + $inputs + @('"' + "$build/Release/yr_modern_core.lib" + '"') + $dependencies.Libraries
[IO.File]::WriteAllLines($response, $linkArgs, [Text.Encoding]::Unicode)
& link.exe "@$response"
if ($LASTEXITCODE) { throw 'AI selection fixture link failed.' }

$first = Invoke-X64RegressionFixture $exe $dependencies.RuntimeDirectory
if ($LASTEXITCODE) { throw 'AI selection fixture failed on the first run.' }
$second = Invoke-X64RegressionFixture $exe $dependencies.RuntimeDirectory
if ($LASTEXITCODE) { throw 'AI selection fixture failed on the second run.' }
if (($first -join "`n") -cne ($second -join "`n")) { throw 'Same-seed runs produced different output.' }
$first
'PASS: identical output from two independent runs'
