# SPDX-License-Identifier: GPL-3.0-or-later
# Explicit opt-in acceptance fixture. Links only this build's production objects.
param([Parameter(Mandatory)][string]$BuildDir,
      [Parameter(Mandatory)][string]$EffectDll,
      [ValidateSet('all','core','explosion','scene')][string]$Suite='all')
$ErrorActionPreference='Stop'
$build=(Resolve-Path -LiteralPath $BuildDir).Path
$ph=(Resolve-Path -LiteralPath $EffectDll).Path
$game=$PSScriptRoot
$root=(Resolve-Path "$game/../..").Path
. "$game/x64_regression_dependencies.ps1"
$deps=Get-X64RegressionDependencies $build Release
$objects=Get-X64GameObjects $build Release
if ($objects.Count -lt 100) {throw 'Build yr_game_x64 Release first'}
$vswhere=Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio/Installer/vswhere.exe'
$vs=& $vswhere -utf8 -latest -version '[18.0,19.0)' -products '*' -property installationPath
if (!$vs) {throw 'VS 2026 required'}
$settings=& cmd.exe /d /c "chcp 65001 >nul && call `"$vs\VC\Auxiliary\Build\vcvars64.bat`" >nul && set"
if ($LASTEXITCODE) {throw 'vcvars64 failed'}
foreach ($line in $settings) {
    if ($line -match '^(Path|Include|Lib|LibPath|VCToolsVersion)=(.*)$') {
        [Environment]::SetEnvironmentVariable($Matches[1],$Matches[2],'Process')
    }
}
if ($env:VCToolsVersion -notlike '14.5*') {throw 'v145 required'}
$out=Join-Path $build 'ae-combat'
New-Item -ItemType Directory -Force -Path $out | Out-Null
$primary=$env:YR_X64_EXTENSION
$other=$env:YR_X64_EXTENSIONS
$autoload=$env:YR_X64_AUTOLOAD
$savedTemp=$env:TEMP
$savedTmp=$env:TMP
Push-Location $out
try {
    $env:TEMP=[IO.Directory]::CreateDirectory((Join-Path $out 'tmp')).FullName
    $env:TMP=$env:TEMP
    & cl.exe /nologo /O2 /MD /EHsc /DNDEBUG /std:c++20 /utf-8 /W3 /c /Zc:strictStrings- /DWIN32 /DYR_MODERN_BUILD /DYR_X64_DX11 /DNO_BLOWFISH_DLL /D_CRT_SECURE_NO_WARNINGS /D_CRT_NONSTDC_NO_WARNINGS /wd4267 "/I$build/legacy-headers" "/I$root/modern" "/I$game/extensions" "$game/ae_combat_check.cpp"
    if ($LASTEXITCODE) {throw 'AE combat fixture compile'}
    $rsp=@('/NOLOGO /SUBSYSTEM:CONSOLE /OUT:ae_combat_check.exe','ae_combat_check.obj',('"'+$build+'/Release/yr_modern_core.lib"'))
    $rsp+=$objects | ForEach-Object { '"'+$_.FullName+'"' }
    $rsp+=$deps.Libraries
    [IO.File]::WriteAllLines("$out/ae-combat.rsp",[string[]]$rsp,[Text.Encoding]::Unicode)
    & link.exe '@ae-combat.rsp'
    if ($LASTEXITCODE) {throw 'AE combat fixture link'}
    # Test the independently built provider alone, without directory discovery.
    $env:YR_X64_AUTOLOAD='0'
    $env:YR_X64_EXTENSION=$ph
    $env:YR_X64_EXTENSIONS=$null
    $fixtureArgs=if ($Suite -eq 'all') {@()} else {@("--$Suite")}
    Invoke-X64RegressionFixture "$out/ae_combat_check.exe" $deps.RuntimeDirectory $fixtureArgs
    if ($LASTEXITCODE) {throw "AE combat fixture failed ($LASTEXITCODE)"}
} finally {
    $env:YR_X64_EXTENSION=$primary
    $env:YR_X64_EXTENSIONS=$other
    $env:YR_X64_AUTOLOAD=$autoload
    $env:TEMP=$savedTemp
    $env:TMP=$savedTmp
    Pop-Location
}
