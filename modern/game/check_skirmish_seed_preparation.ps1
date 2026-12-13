# SPDX-License-Identifier: GPL-3.0-or-later
# Run from an x64 Visual Studio developer shell with Release yr_game_x64 objects.
param(
    [Parameter(Mandatory)][string]$BuildDirectory,
    [Parameter(Mandatory)][string]$OutputDirectory,
    [string]$ObjectOverlay
)

$ErrorActionPreference = 'Stop'
$build = (Resolve-Path -LiteralPath $BuildDirectory).Path
$output = [IO.Path]::GetFullPath($OutputDirectory)
$null = New-Item -ItemType Directory -Force -Path $output

$core = Join-Path $build 'Release/yr_modern_core.lib'
if (!(Test-Path -LiteralPath $core)) { throw 'Build the full x64 game in Release first.' }

$fixture = Join-Path $output 'skirmish_seed_preparation_check.obj'
& cl.exe /nologo /c /std:c++20 /O2 /EHsc /MD /DNDEBUG /DWIN32 /DYR_MODERN_BUILD /Zc:strictStrings- `
    "/I$build/legacy-headers" "/I$PSScriptRoot/.." "/Fo$fixture" (Join-Path $PSScriptRoot 'skirmish_seed_preparation_check.cpp')
if ($LASTEXITCODE) { throw 'Skirmish seed regression compilation failed.' }

$objects = Get-ChildItem -LiteralPath (Join-Path $build 'modern/game/yr_game_x64.dir/Release') -Recurse -File -Filter '*.obj'
$inputs = foreach ($object in $objects) {
    $path = $object.FullName
    if ($ObjectOverlay -and $object.Name -in 'init.obj', 'skirmish.obj') {
        $path = (Resolve-Path -LiteralPath (Join-Path $ObjectOverlay $object.Name)).Path
    }
    '"' + $path + '"'
}

. (Join-Path $PSScriptRoot 'x64_regression_dependencies.ps1')
$dependencies = Get-X64RegressionDependencies $build
$exe = Join-Path $output 'skirmish_seed_preparation_check.exe'
$response = Join-Path $output 'link.rsp'
$linkArgs = @('/NOLOGO', '/MACHINE:X64', '/SUBSYSTEM:CONSOLE', '/INCREMENTAL:NO',
    ('/OUT:"' + $exe + '"'), ('"' + $fixture + '"')) + $inputs + @('"' + $core + '"') + $dependencies.Libraries
[IO.File]::WriteAllLines($response, $linkArgs, [Text.Encoding]::Unicode)
& link.exe "@$response"
if ($LASTEXITCODE) { throw 'Skirmish seed regression link failed.' }

$prepared = foreach ($trial in 'fresh', 'reopen') {
    $result = @(Invoke-X64RegressionFixture $exe $dependencies.RuntimeDirectory @($trial) | Where-Object { $_ -like 'PREPARED *' })
    if ($LASTEXITCODE -or $result.Count -ne 1) { throw "Skirmish seed regression failed ($trial)." }
    $result[0]
}
if ($prepared[0] -cne $prepared[1]) { throw 'Prepared slots changed after cancelling and reopening.' }
Write-Output $prepared[0]
Write-Output 'PASS: independent seeded preparation and cancellation/reopen'
