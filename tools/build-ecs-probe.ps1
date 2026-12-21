# SPDX-License-Identifier: GPL-3.0-or-later
# Link a private diagnostic executable. Do not replace the game or its objects.
[CmdletBinding()]
param([string]$BuildDir = 'build/v145-x64', [switch]$SkipBuild,
    [ValidateSet('shield','effects','candidate','baseline','threat','threat-baseline','threat-previous','threat-packed','threat-sse2','threat-simd','path','path-baseline','railgun','railgun-packed','railgun-baseline')][string]$Experiment = 'shield',
    [string]$SimdCore,
    [switch]$TraceTargets, [switch]$TracePaths, [switch]$TraceRailgun)
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
if (![IO.Path]::IsPathRooted($BuildDir)) { $BuildDir = Join-Path $root $BuildDir }
$BuildDir = (Resolve-Path -LiteralPath $BuildDir).Path
. (Join-Path $root 'modern/game/x64_regression_dependencies.ps1')
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio/Installer/vswhere.exe'
$vs = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (!$vs) { throw 'Missing x64 C++ build tools' }
$dev = Join-Path $vs 'Common7/Tools/VsDevCmd.bat'
if (!$SkipBuild) {
    $cmake = Join-Path $vs 'Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin/cmake.exe'
    & $cmake --build $BuildDir --config Release --target yr_game_x64 --parallel 5
    if ($LASTEXITCODE) { throw 'Release build failed' }
}
$deps = Get-X64RegressionDependencies $BuildDir Release
$objects = @(Get-X64GameObjects $BuildDir Release)
$source = 'src/techno.cpp'
$stem = 'effects_game'
$define = ''
if ($TraceRailgun -and $Experiment -notlike 'railgun*') { throw 'TraceRailgun requires a railgun experiment' }
if ($TracePaths -and $Experiment -notlike 'path*') { throw 'TracePaths requires a path experiment' }
if ($TraceTargets -and $Experiment -notlike 'threat*') { throw 'TraceTargets requires a threat experiment' }
if ($Experiment -eq 'shield') {
    $source = 'modern/game/extensions/rules_session.cpp'
    $stem = 'ecs_probe'
    $define = '/DYR_ECS_SHIELD_PROBE'
} elseif ($Experiment -eq 'effects') {
    $stem = 'effects_probe'
    $define = '/DYR_ECS_EFFECT_PROBE'
} elseif ($Experiment -eq 'baseline') {
    $stem = 'effects_baseline'
    $define = '/DYR_ECS_EFFECT_BASELINE'
} elseif ($Experiment -like 'railgun*') {
    $source = 'src/partsys.cpp'
    $stem = $Experiment
    if ($Experiment -eq 'railgun') { $define = '/DYR_ECS_RAILGUN_BATCH=1' }
    if ($Experiment -eq 'railgun-packed') { $define = '/DYR_ECS_RAILGUN_BATCH=0' }
    if ($TraceRailgun) {
        $stem += '-trace'
        $define += ' /DYR_ECS_RAILGUN_TRACE'
    }
} elseif ($Experiment -like 'path*') {
    $source = 'src/astar.cpp'
    $stem = $Experiment
    if ($Experiment -eq 'path-baseline') { $define = '/DYR_ECS_PATH_BASELINE' }
    if ($TracePaths) {
        $stem += '-trace'
        $define += ' /DYR_ECS_PATH_TRACE'
    }
} elseif ($Experiment -like 'threat*') {
    $stem = $Experiment
    if ($Experiment -eq 'threat-baseline') { $define = '/DYR_ECS_THREAT_BASELINE' }
    if ($Experiment -eq 'threat-previous') { $define = '/DYR_ECS_THREAT_PREVIOUS' }
    if ($Experiment -in 'threat-packed','threat-sse2','threat-simd') {
        $define = '/DYR_ECS_THREAT_BATCH'
        if ($Experiment -eq 'threat-packed') { $define += ' /DYR_ECS_THREAT_PACKED' }
        if ($Experiment -eq 'threat-simd') {
            if (!(Test-Path "$root/modern/simd/dispatch.h")) { throw 'SIMD dispatch unavailable. Use threat-sse2.' }
            $define += ' /DYR_ECS_THREAT_DISPATCH'
        }
    }
    if ($TraceTargets) {
        $stem += '-trace'
        $define += ' /DYR_ECS_THREAT_TRACE'
    }
}
$objectName = [IO.Path]::GetFileNameWithoutExtension($source) + '.obj'
if (@($objects | Where-Object Name -eq $objectName).Count -ne 1) { throw "Expected one $objectName" }
$dir = Join-Path $BuildDir 'ecs-probe'
[IO.Directory]::CreateDirectory($dir) | Out-Null
$flags = "/nologo /c /std:c++20 /EHsc /MD /O2 /DNDEBUG /Zc:strictStrings- /DWIN32 /DYR_MODERN_BUILD /DYR_X64_DX11 /DNO_BLOWFISH_DLL $define /D_CRT_SECURE_NO_WARNINGS /D_CRT_NONSTDC_NO_WARNINGS"
if ($deps.RuntimeDirectory) { $flags += ' /DYR_HAVE_AUDIO_OGG' }
$compile = @($flags, "/I""$BuildDir/legacy-headers"" /I""$root/modern""",
    "/Fo""$dir/$stem.obj"" ""$root/$source""")
# The game RC contains the dialogs, but MSBuild embeds the DPI policy separately.
$link = @('/NOLOGO /SUBSYSTEM:WINDOWS /INCREMENTAL:NO /OPT:REF /OPT:ICF',
    "/MANIFEST:EMBED /MANIFESTINPUT:""$root/modern/game/window_pixels.manifest""",
    "/OUT:""$dir/$stem.exe"" ""$dir/$stem.obj"" ""$BuildDir/Release/yr_modern_core.lib""",
    """$BuildDir/modern/game/yr_game_x64.dir/Release/gamemd.res""")
$link += $objects | Where-Object Name -ne $objectName | ForEach-Object { '"' + $_.FullName + '"' }
$link += $deps.Libraries
if ($SimdCore) {
    if ($Experiment -ne 'threat-simd') { throw 'SimdCore is only for threat-simd' }
    $link += '"' + (Resolve-Path -LiteralPath $SimdCore).Path + '"'
}
[IO.File]::WriteAllLines("$dir/compile.rsp", [string[]]$compile, [Text.Encoding]::Unicode)
[IO.File]::WriteAllLines("$dir/link.rsp", [string[]]$link, [Text.Encoding]::Unicode)
[IO.File]::WriteAllLines("$dir/build.cmd", @(
    '@echo off', 'call "%~1" -no_logo -arch=x64 -host_arch=x64',
    'if errorlevel 1 exit /b %errorlevel%', 'cl @"%~dp0compile.rsp"',
    'if errorlevel 1 exit /b %errorlevel%', 'link @"%~dp0link.rsp"', 'exit /b %errorlevel%'
), [Text.Encoding]::ASCII)
& "$dir/build.cmd" $dev
if ($LASTEXITCODE) { throw 'ECS probe build failed' }
& "$PSScriptRoot/test-game-dpi.ps1" -ExecutablePath "$dir/$stem.exe"
Write-Output "$dir/$stem.exe"
