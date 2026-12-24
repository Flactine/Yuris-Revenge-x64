# SPDX-License-Identifier: GPL-3.0-or-later
# Explicit opt-in. Use only the object manifest from the same game build.
param([Parameter(Mandatory)][string]$BuildDir,
      [Parameter(Mandatory)][string]$ObservationDll,
      [Parameter(Mandatory)][string]$EffectDll)
$ErrorActionPreference='Stop'
$build=(Resolve-Path -LiteralPath $BuildDir).Path
$ka=(Resolve-Path -LiteralPath $ObservationDll).Path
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
$out=Join-Path $build 'unified-ae'
New-Item -ItemType Directory -Force -Path $out | Out-Null
$primary=$env:YR_X64_EXTENSION
$other=$env:YR_X64_EXTENSIONS
$previousShort=$env:AE_SHORT_K
Push-Location $out
try {
    & cl.exe /nologo /O2 /MD /EHsc /DNDEBUG /std:c++20 /utf-8 /W3 /c /Zc:strictStrings- /DWIN32 /DYR_MODERN_BUILD /DYR_X64_DX11 /DNO_BLOWFISH_DLL /D_CRT_SECURE_NO_WARNINGS /D_CRT_NONSTDC_NO_WARNINGS /wd4267 "/I$build/legacy-headers" "/I$root/modern" "/I$game/extensions" "$game/unified_ae_check.cpp"
    if ($LASTEXITCODE) {throw 'AE fixture compile'}
    $rsp=@('/NOLOGO /SUBSYSTEM:CONSOLE /OUT:unified_ae_check.exe','unified_ae_check.obj',('"'+$build+'/Release/yr_modern_core.lib"'))
    $rsp+=$objects | ForEach-Object { '"'+$_.FullName+'"' }
    $rsp+=$deps.Libraries
    [IO.File]::WriteAllLines("$out/ae.rsp",[string[]]$rsp,[Text.Encoding]::Unicode)
    & link.exe '@ae.rsp'
    if ($LASTEXITCODE) {throw 'AE fixture link'}
    foreach ($pair in @(@($ka,$ph),@($ph,$ka))) {
        $imports=& dumpbin.exe /nologo /imports $pair[0]
        if ($LASTEXITCODE -or ($imports -match ('^\s*'+[regex]::Escape([IO.Path]::GetFileName($pair[1]))+'\s*$'))) {
            throw 'Unexpected peer import'
        }
    }
    & cl.exe /nologo /LD /O2 /MD /EHsc /std:c++20 /utf-8 /DAE_SHORT_PEER /D_CRT_SECURE_NO_WARNINGS "/I$game/extensions" "$game/unified_ae_check.cpp" "$game/extensions/extension_sample.cpp" /Fe:short.dll
    if ($LASTEXITCODE) {throw 'Short AE peer compile'}
    $peer=(Resolve-Path -LiteralPath ./short.dll).Path
    $env:YR_X64_EXTENSION=$null
    foreach ($case in 'k','p','kp','pk','ks','ps') {
        $env:AE_SHORT_K=if ($case -eq 'ps') {'1'} else {$null}
        $env:YR_X64_EXTENSIONS=@{k=$ka;p=$ph;kp="$ka;$ph";pk="$ph;$ka";ks="$ka;$peer";ps="$ph;$peer"}[$case]
        Write-Output "AE $case"
        Invoke-X64RegressionFixture "$out/unified_ae_check.exe" $deps.RuntimeDirectory @($case)
        if ($LASTEXITCODE) {throw "AE fixture $case failed ($LASTEXITCODE)"}
    }
} finally {
    $env:AE_SHORT_K=$previousShort
    $env:YR_X64_EXTENSION=$primary
    $env:YR_X64_EXTENSIONS=$other
    Pop-Location
}
