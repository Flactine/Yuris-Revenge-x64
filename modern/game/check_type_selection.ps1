# SPDX-License-Identifier: GPL-3.0-or-later
# Run from an x64 Visual Studio developer shell after building yr_game_x64 (Release).
param(
    [Parameter(Mandatory)][string]$BuildDirectory,
    [Parameter(Mandatory)][string]$OutputDirectory,
    [string]$CommandObject
)
$ErrorActionPreference = 'Stop'
$build = (Resolve-Path -LiteralPath $BuildDirectory).Path
$output = [IO.Path]::GetFullPath($OutputDirectory)
$null = New-Item -ItemType Directory -Force -Path $output
if (!(Test-Path -LiteralPath (Join-Path $build 'modern/game/Release/gamemd_x64.exe'))) {
    throw 'Build the full x64 game in Release first.'
}

$projectFile = Join-Path $build 'modern/game/yr_game_x64.vcxproj'
$project = if (Test-Path -LiteralPath $projectFile) { Get-Content -LiteralPath $projectFile -Raw }
$runtime = if ($project -match '<RuntimeLibrary>MultiThreaded</RuntimeLibrary>') { '/MT' } else { '/MD' }
$fixture = Join-Path $output 'type_selection_check.obj'
& cl.exe /nologo /c /std:c++20 /O2 /EHsc $runtime /DNDEBUG /DWIN32 /DYR_MODERN_BUILD /DYR_X64_DX11 /Zc:strictStrings- `
    "/I$build/legacy-headers" "/I$PSScriptRoot/.." "/Fo$fixture" (Join-Path $PSScriptRoot 'type_selection_check.cpp')
if ($LASTEXITCODE) { throw 'Type selection fixture compilation failed.' }

. (Join-Path $PSScriptRoot 'x64_regression_dependencies.ps1')
$objects = @(Get-X64GameObjects $build)
$existing = @($objects | Where-Object Name -In 'uicmnds.obj', 'uicmnds.cpp.obj')
if ($existing.Count -ne 1) { throw 'Expected one uicmnds object in the Release build.' }
if ($CommandObject) { $CommandObject = (Resolve-Path -LiteralPath $CommandObject).Path }
$inputs = foreach ($object in $objects) {
    $path = if ($CommandObject -and $object.FullName -eq $existing[0].FullName) { $CommandObject } else { $object.FullName }
    '"' + $path + '"'
}
$dependencies = Get-X64RegressionDependencies $build
$exe = Join-Path $output 'type_selection_check.exe'
$response = Join-Path $output 'link.rsp'
$linkArgs = @('/NOLOGO', '/MACHINE:X64', '/SUBSYSTEM:CONSOLE', '/INCREMENTAL:NO',
    ('/OUT:"' + $exe + '"'), ('"' + $fixture + '"')) + $inputs + @('"' + "$build/Release/yr_modern_core.lib" + '"') + $dependencies.Libraries
[IO.File]::WriteAllLines($response, $linkArgs, [Text.Encoding]::Unicode)
& link.exe "@$response"
if ($LASTEXITCODE) { throw 'Type selection fixture link failed.' }

$first = Invoke-X64RegressionFixture $exe $dependencies.RuntimeDirectory
if ($LASTEXITCODE) { $first; throw 'Type selection fixture failed on the first run.' }
$second = Invoke-X64RegressionFixture $exe $dependencies.RuntimeDirectory
if ($LASTEXITCODE) { $second; throw 'Type selection fixture failed on the second run.' }
if (($first -join "`n") -cne ($second -join "`n")) { throw 'Type selection runs produced different output.' }
$first
'PASS: identical output from two independent runs'
