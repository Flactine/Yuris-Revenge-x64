# SPDX-License-Identifier: GPL-3.0-or-later
$ErrorActionPreference='Stop'
$root=(Resolve-Path "$PSScriptRoot/../..").Path
$out=Join-Path $root 'build/yrpp-sdk/parallel/B/build'
New-Item -ItemType Directory -Force $out | Out-Null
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
Push-Location $out
try {
    $game=$PSScriptRoot
    $ext="$game/extensions"
    $flags=@('/nologo','/O2','/MD','/EHsc','/std:c++20','/utf-8','/W3')
    New-Item -ItemType Directory -Force sdk | Out-Null
    Copy-Item "$ext/extension.h","$ext/yrpp_b_api.h","$ext/techno_ref_api.h","$ext/simulation_api.h","$ext/scenario_commands_api.h" sdk
    foreach ($key in 1,2) {
        & cl.exe @flags /Isdk /LD "/DYR_PEER_KEY=$key" "$game/yrpp_b_peer.cpp" "/Fe:peer$key.dll"
        if ($LASTEXITCODE) {throw 'peer build'}
        $imports=& dumpbin.exe /nologo /imports "peer$key.dll"
        if ($LASTEXITCODE -or $imports -match '^\s*(peer[12]|phobos|kaleidoscope)\.dll\s*$') {throw 'peer import'}
    }
    & cl.exe @flags /DNOMINMAX "$game/yrpp_b_test.cpp" "$ext/yrpp_b.cpp" "$ext/extension_host.cpp" /Fe:yrpp_b_test.exe
    if ($LASTEXITCODE) {throw 'host build'}
    & .\yrpp_b_test.exe "$out\peer1.dll" "$out\peer2.dll"
    if ($LASTEXITCODE) {throw 'service regression'}
} finally { Pop-Location }
