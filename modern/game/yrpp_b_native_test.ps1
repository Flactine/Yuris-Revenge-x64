# SPDX-License-Identifier: GPL-3.0-or-later
# Run after configuring and building the standalone Release x64 engine.
param([string]$BuildDir="$PSScriptRoot/../../build/yrpp-sdk/parallel/B/build/game")
$ErrorActionPreference='Stop'
$build=(Resolve-Path $BuildDir).Path
$root=(Resolve-Path "$PSScriptRoot/../..").Path
$out="$build/yrpp-b-native"
New-Item -ItemType Directory -Force -Path $out | Out-Null
$game=$PSScriptRoot
$ext="$game/extensions"
. "$game/x64_regression_dependencies.ps1"
$deps=Get-X64RegressionDependencies $build Release
$objects=Get-X64GameObjects $build Release
if ($objects.Count -lt 100) {throw 'Build yr_game_x64 Release before running this fixture'}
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
    $flags=@('/nologo','/O2','/MD','/EHsc','/DNDEBUG','/std:c++20','/utf-8','/W3')
    New-Item -ItemType Directory -Force sdk | Out-Null
    Copy-Item "$ext/factory_bars.h","$ext/yrpp_b2_pipeline.h","$ext/extension.h","$ext/yrpp_b_api.h","$ext/techno_ref_api.h","$ext/simulation_api.h","$ext/scenario_commands_api.h","$ext/yrpp_a_api.h","$ext/yrpp_a_actions_api.h","$ext/yrpp_a_refs_api.h","$ext/attach_effect.h","$ext/ini_keys.h" sdk
    Copy-Item "$ext/observation_policy.h","$ext/experience_growth.h","$ext/production_gate.h" sdk
    Copy-Item "$ext/queue_policy.h","$ext/phase3_rules_api.h","$ext/weather_config.h","$ext/phobos_rule_views.h","$ext/shield_policy.h","$ext/placing_api.h","$ext/ai_conditions_api.h","$ext/companion_ui.h","$ext/selected_display_api.h","$ext/techno_policy_api.h","$ext/yrpp_building.h" sdk
    & cl.exe @flags /DYR_B_PROBE_REFS /Isdk /LD "$game/yrpp_b_native_peer.cpp" /Fe:b_native_peer.dll
    if ($LASTEXITCODE) {throw 'native peer compile'}
    $imports=& dumpbin.exe /nologo /imports b_native_peer.dll
    if ($LASTEXITCODE -or $imports -match '^\s*(peer[12]|phobos|kaleidoscope|gamemd_x64)\.(dll|exe)\s*$') {throw 'peer import'}
    & cl.exe @flags /c /Zc:strictStrings- /DWIN32 /DYR_MODERN_BUILD /DYR_X64_DX11 /DNO_BLOWFISH_DLL /D_CRT_SECURE_NO_WARNINGS /D_CRT_NONSTDC_NO_WARNINGS /wd4267 "/I$build/legacy-headers" "/I$root/modern" "/I$ext" "$game/yrpp_b_native_check.cpp"
    if ($LASTEXITCODE) {throw 'native fixture compile'}
    # The large native matrix constructs many test types in one stack frame.
    $rsp=@('/NOLOGO /SUBSYSTEM:CONSOLE /STACK:8388608 /OUT:yrpp_b_native_check.exe','yrpp_b_native_check.obj',('"'+$build+'/Release/yr_modern_core.lib"'))
    $rsp+=$objects | ForEach-Object { '"'+$_.FullName+'"' }
    $rsp+=$deps.Libraries
    [IO.File]::WriteAllLines("$out/yrpp_b_native.rsp",[string[]]$rsp,[Text.Encoding]::Unicode)
    & link.exe '@yrpp_b_native.rsp'
    if ($LASTEXITCODE) {throw 'native fixture link'}
    $savedPrefix=$env:YR_B1_TEST_PREFIX
    try {
        foreach ($prefix in @('registered','advertised','shield-type','shield-effects','shield-matches','shield-named',$null)) {
            $env:YR_B1_TEST_PREFIX=$prefix
            Invoke-X64RegressionFixture "$out/yrpp_b_native_check.exe" $deps.RuntimeDirectory @("$out/b_native_peer.dll")
            if ($LASTEXITCODE) {throw "native fixture $prefix failed ($LASTEXITCODE)"}
        }
    } finally { $env:YR_B1_TEST_PREFIX=$savedPrefix }
} finally { Pop-Location }
