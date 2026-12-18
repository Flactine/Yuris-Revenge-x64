# SPDX-License-Identifier: GPL-3.0-or-later
# From an x64 VS developer shell, after building yr_game_x64 in this tree.
param(
    [Parameter(Mandatory)][string]$BuildDirectory,
    [ValidateSet('Release', 'RelWithDebInfo')][string]$Configuration = 'Release',
    [switch]$Bench
)
$ErrorActionPreference = 'Stop'
$build = (Resolve-Path -LiteralPath $BuildDirectory).Path
$dir = Join-Path $build "cpu15-check/$Configuration"
$null = New-Item -ItemType Directory -Force -Path $dir
. (Join-Path $PSScriptRoot 'x64_regression_dependencies.ps1')
$deps = Get-X64RegressionDependencies $build $Configuration
$objects = @(Get-X64GameObjects $build $Configuration)
$fixture = Join-Path $dir 'cpu15_check.obj'
$exe = Join-Path $dir 'cpu15_check.exe'
$inline = if ($Configuration -eq 'Release') { '/Ob2' } else { '/Ob1' }
$flags = @('/nologo','/std:c++20','/O2',$inline,'/EHsc','/MD','/Zc:strictStrings-',
    '/DNDEBUG','/DWIN32','/DYR_MODERN_BUILD','/DYR_X64_DX11','/DNO_BLOWFISH_DLL',
    "/I$build/legacy-headers","/I$PSScriptRoot/..","/Fo$fixture")
& cl.exe @flags /c (Join-Path $PSScriptRoot 'cpu15_check.cpp')
if ($LASTEXITCODE) { throw 'CPU-15 fixture compilation failed.' }
$response = Join-Path $dir 'link.rsp'
$inputs = foreach ($obj in $objects) { '"' + $obj.FullName + '"' }
$link = @('/NOLOGO','/INCREMENTAL:NO','/SUBSYSTEM:CONSOLE',('/OUT:"' + $exe + '"'),
    ('"' + $fixture + '"'),('"' + "$build/$Configuration/yr_modern_core.lib" + '"')) + $inputs + $deps.Libraries
[IO.File]::WriteAllLines($response, $link, [Text.Encoding]::Unicode)
& link.exe "@$response"
if ($LASTEXITCODE) { throw 'CPU-15 fixture link failed.' }
$options = @(if ($Bench) { '--bench' })
Invoke-X64RegressionFixture $exe $deps.RuntimeDirectory $options
if ($LASTEXITCODE) { throw "CPU-15 fixture failed ($LASTEXITCODE)." }
