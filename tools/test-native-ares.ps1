# Native Ares regressions against the full game's compiled entry points.
# Compatible with Windows PowerShell 5.1. No game or game assets are launched.
[CmdletBinding()]
param(
    [string]$BuildDir = 'build/v145-x64',
    [ValidateSet('Debug', 'Release', 'RelWithDebInfo')]
    [string]$Configuration = 'RelWithDebInfo',
    [switch]$SkipBuild,
    [ValidateSet('all', 'original', 'production', 'building', 'ai', 'phobos', 'yrpp', 'official', 'modules', 'submarine', 'battle', 'ordnance', 'joint', 'module-replay', 'replay-bar', 'ecs', 'assets')]
    [string]$Suite = 'all',
    [ValidateSet('Off', 'Time', 'Allocations')]
    [string]$SyncPerf = 'Off',
    [string]$ModuleDll,
    [string]$BattleDll,
    [string]$PhobosUI,
    [string]$PhobosDll,
    [string]$KaleidoscopeDll
)
$ErrorActionPreference = 'Stop'
if ($SyncPerf -ne 'Off' -and $Suite -ne 'production') { throw 'Use -Suite production with -SyncPerf.' }
$repoRoot = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
if (-not [IO.Path]::IsPathRooted($BuildDir)) { $BuildDir = Join-Path $repoRoot $BuildDir }
$BuildDir = (Resolve-Path -LiteralPath $BuildDir).Path
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio/Installer/vswhere.exe'
if (-not (Test-Path -LiteralPath $vswhere)) { throw 'Visual Studio Installer/vswhere.exe is required.' }
$encoding = [Console]::OutputEncoding
try {
    [Console]::OutputEncoding = New-Object Text.UTF8Encoding($false)
    $vsRoot = & $vswhere -utf8 -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
} finally { [Console]::OutputEncoding = $encoding }
if (-not $vsRoot) { throw 'No Visual Studio C++ toolset was found.' }
$msbuild = Join-Path $vsRoot 'MSBuild/Current/Bin/amd64/MSBuild.exe'
if (!(Test-Path -LiteralPath $msbuild -PathType Leaf)) { throw "Missing MSBuild: $msbuild" }
$cmake = Join-Path $vsRoot 'Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin/cmake.exe'
# FileTracker skips dependencies beneath TEMP. Some callers set TEMP to the
# entire build workspace. Isolate compiler scratch files in a leaf instead,
# restoring the caller's environment before running the actual tests.
function Invoke-TrackedBuild([string]$Program, [string[]]$Options) {
    $savedTemp = $env:TEMP
    $savedTmp = $env:TMP
    try {
        $env:TEMP = [IO.Directory]::CreateDirectory((Join-Path $BuildDir 'native-ares-check/tmp')).FullName
        $env:TMP = $env:TEMP
        & $Program @Options
    } finally {
        $env:TEMP = $savedTemp
        $env:TMP = $savedTmp
    }
}
function Invoke-GameBuild([string]$Name) {
    $options = @('--build', $BuildDir, '--config', $Configuration, '--target', $Name)
    if (Select-String -LiteralPath (Join-Path $BuildDir 'CMakeCache.txt') -Pattern '^CMAKE_GENERATOR:INTERNAL=Visual Studio') {
        $options += '--', '/m:1', '/nr:false'
    } else {
        $options += '--parallel', '6'
    }
    Invoke-TrackedBuild $cmake $options
}
if (-not $SkipBuild) {
    Invoke-GameBuild yr_game_x64
    if ($LASTEXITCODE -ne 0) { throw 'Native game build failed.' }
}
. (Join-Path $repoRoot 'modern/game/x64_regression_dependencies.ps1')
$dependencies = Get-X64RegressionDependencies $BuildDir $Configuration
$gameObjects = @(Get-X64GameObjects $BuildDir $Configuration)
if ($gameObjects.Count -lt 100) { throw 'Full native game objects were not found. Build yr_game_x64 first.' }
$core = Join-Path $BuildDir "$Configuration/yr_modern_core.lib"
if (-not (Test-Path -LiteralPath $core)) { throw "Missing $core" }
$outputDir = Join-Path $BuildDir 'native-ares-check'
# Preserve the existing Release executable path. Different tool flags must
# not share intermediates, tracking logs or executables.
if ($Configuration -ne 'Release') { $outputDir = Join-Path $outputDir $Configuration }
$jobs = 6
$runtimeXml = ''
$cache = Join-Path $BuildDir 'CMakeCache.txt'
if (Test-Path -LiteralPath $cache) {
    $entry = Select-String -LiteralPath $cache -Pattern '^YR_X64_COMPILE_JOBS:STRING=([0-9]+)$'
    if ($entry) { $jobs = [int]$entry.Matches[0].Groups[1].Value }
    # The fixture links the actual game objects. Match an explicitly set CRT
    # (notably the standalone /MT release) and keep MSBuild defaults otherwise.
    $crt = Select-String -LiteralPath $cache -Pattern '^CMAKE_MSVC_RUNTIME_LIBRARY:[^=]+=(MultiThreaded(?:Debug)?(?:DLL)?)$'
    if ($crt) {
        $runtime = $crt.Matches[0].Groups[1].Value
        $runtimeXml = "<ItemDefinitionGroup><ClCompile><RuntimeLibrary>$runtime</RuntimeLibrary></ClCompile></ItemDefinitionGroup>"
    }
}
$perfDefine = 0
if ($SyncPerf -ne 'Off') {
    $outputDir = Join-Path $outputDir "sync-$SyncPerf"
    $perfDefine = if ($SyncPerf -eq 'Time') { 1 } else { 2 }
}
[IO.Directory]::CreateDirectory($outputDir) | Out-Null
$fixtureArgs = @()
if ($Suite -eq 'module-replay') { $fixtureArgs = @('--module-replay') }
if ($Suite -eq 'replay-bar') { $fixtureArgs = @('--replay-bar') }
if ($Suite -eq 'joint') {
    if (!$ModuleDll -or !$BattleDll) { throw 'Supply both -ModuleDll and -BattleDll for the joint SDK fixture.' }
    $fixtureArgs = @((Resolve-Path -LiteralPath $ModuleDll).Path,(Resolve-Path -LiteralPath $BattleDll).Path)
}
if ($Suite -in 'modules','battle') {
    if (!$ModuleDll) { throw 'Supply the matching SDK fixture DLL with -ModuleDll.' }
    $fixtureArgs = @((Resolve-Path -LiteralPath $ModuleDll).Path)
    if ($Suite -eq 'modules' -and $PhobosDll -and $KaleidoscopeDll) {
        $fixtureArgs += @((Resolve-Path -LiteralPath $PhobosDll).Path,(Resolve-Path -LiteralPath $KaleidoscopeDll).Path)
    }
}
if ($Suite -eq 'submarine') {
    if (!$PhobosDll -or !$KaleidoscopeDll) { throw 'Supply both independent release DLLs.' }
    $fixtureArgs = @('--sea-only',(Resolve-Path -LiteralPath $PhobosDll).Path,(Resolve-Path -LiteralPath $KaleidoscopeDll).Path)
}
if ($Suite -eq 'ordnance') {
    if (!$PhobosDll) { throw 'Supply the release DLL with -PhobosDll.' }
    $fixtureArgs = @('--ordnance',(Resolve-Path -LiteralPath $PhobosDll).Path)
}
if ($Suite -eq 'official') {
    if (!$PhobosDll -or !$KaleidoscopeDll) { throw 'Supply both independent release DLLs.' }
    $fixtureArgs = @('--phase6',(Resolve-Path -LiteralPath $PhobosDll).Path,(Resolve-Path -LiteralPath $KaleidoscopeDll).Path)
}
if ($Suite -eq 'yrpp') {
    if (!$PhobosDll -or !$KaleidoscopeDll) { throw 'Supply both independently built YRPP_S1_PROBE DLLs.' }
    $fixtureArgs = @('--yrpp-s1', (Resolve-Path -LiteralPath $PhobosDll).Path, (Resolve-Path -LiteralPath $KaleidoscopeDll).Path)
}
if ($Suite -eq 'phobos') {
    if (!$SkipBuild -and !$PhobosDll) {
        Invoke-GameBuild yr_phobos
        if ($LASTEXITCODE -ne 0) { throw 'Native Phobos build failed.' }
    }
    if (!$PhobosDll) { $PhobosDll = Join-Path $BuildDir "modern/game/$Configuration/Phobos-x64.dll" }
    $fixtureArgs += (Resolve-Path -LiteralPath $PhobosDll).Path
    if ($PhobosUI) { $fixtureArgs += (Resolve-Path -LiteralPath $PhobosUI).Path }
}
$fixtures = switch ($Suite) {
    'module-replay' { 'native_ares_production_check' }
    'replay-bar' { 'native_ares_production_check' }
    'modules' { 'yrpp_a_native_check' }
    'submarine' { 'yrpp_a_native_check' }
    'battle' { 'yrpp_b_native_check' }
    'ordnance' { 'yrpp_b_native_check' }
    'joint' { 'yrpp_a_joint_check' }
    'ecs' { 'ecs_check' }
    'assets' { 'battle_assets_check' }
    'official' { 'phobos_extension_check' }
    'yrpp' { 'phobos_extension_check' }
    'phobos' { 'phobos_extension_check' }
    'original' { 'native_ares_check' }
    'production' { 'native_ares_production_check' }
    'building' { 'native_ares_building_check' }
    'ai' { 'ai_team_selection_check' }
    default { 'native_ares_check'; 'native_ares_production_check'; 'native_ares_building_check'; 'ai_team_selection_check'; 'ecs_check'; 'battle_assets_check' }
}
# One tracked CL input per header. Compile only, never link these objects.
# MSBuild uses the actual transitive includes and command line for each
# translation unit. Keep the manifest stable on a repeat invocation.
function Invoke-NativeFixtureBuild([string]$Name, [string]$InputXml, [string]$Target) {
    $project = Join-Path $PSScriptRoot 'native-ares-fixture.vcxproj'
    $inputs = Join-Path $outputDir "$Name.inputs.props"
    $xml = "<Project xmlns=`"http://schemas.microsoft.com/developer/msbuild/2003`">$runtimeXml$InputXml</Project>"
    if (![IO.File]::Exists($inputs) -or [IO.File]::ReadAllText($inputs) -cne $xml) {
        [IO.File]::WriteAllText($inputs, $xml, [Text.UTF8Encoding]::new($true))
    }
    Invoke-TrackedBuild $msbuild @(
        $project, '/nologo', '/m:1', '/nr:false', '/v:minimal', "/t:$Target", '/p:Platform=x64',
        "/p:Configuration=$Configuration", "/p:YrBuild=$BuildDir", "/p:YrOutput=$outputDir",
        "/p:YrInputs=$inputs", "/p:YrFixture=$Name", "/p:YrPerf=$perfDefine"
    )
    if ($LASTEXITCODE -ne 0) { throw "Native Ares fixture $Name build failed (exit $LASTEXITCODE)." }
}

if ('native_ares_production_check' -in $fixtures -and $SyncPerf -eq 'Off') {
    $gameDir = Join-Path $repoRoot 'modern/game'
    $publicHeaders = @(Get-ChildItem -LiteralPath $gameDir -File -Filter 'common_*.h')
    $engineHeaders = @(Get-ChildItem -LiteralPath $gameDir -File -Filter 'engine_*.h')
    $saveHeaders = @(Get-ChildItem -LiteralPath (Join-Path $repoRoot 'modern/persistence') -File -Filter '*.h')
    if (!$publicHeaders -or !$engineHeaders -or !$saveHeaders) { throw 'Missing common, engine or persistence headers.' }
    $leaks = Select-String -LiteralPath $publicHeaders.FullName -Pattern '^\s*#\s*include\s*[<"](?:game/)?engine_'
    if ($leaks) { throw "Engine-only include in a public header: $leaks" }
    $items = foreach ($header in ($publicHeaders + $engineHeaders + $saveHeaders)) {
        $file = [Security.SecurityElement]::Escape($header.FullName)
        "<ClCompile Include=`"$file`" />"
    }
    $xml = @"
<ItemDefinitionGroup>
  <ClCompile>
    <CompileAs>CompileAsCpp</CompileAs>
    <MultiProcessorCompilation>true</MultiProcessorCompilation>
    <ProcessorNumber>$jobs</ProcessorNumber>
  </ClCompile>
</ItemDefinitionGroup>
<ItemGroup>$($items -join [Environment]::NewLine)</ItemGroup>
"@
    Invoke-NativeFixtureBuild 'standalone-headers' $xml 'ClCompile'
}

# The ordered object and library list is the linker's input. Changing a
# runtime DLL never invalidates the harness, but it is loaded on every run.
$paths = @($core) + $gameObjects.FullName + @($dependencies.Libraries | ForEach-Object { $_.Trim('"') })
$libs = [Security.SecurityElement]::Escape(($paths -join ';'))
foreach ($fixture in $fixtures) {
    $testExe = Join-Path $outputDir "$fixture.exe"
    $source = [Security.SecurityElement]::Escape((Join-Path $repoRoot "modern/game/$fixture.cpp"))
    $xml = @"
<ItemDefinitionGroup><Link><AdditionalDependencies>$libs</AdditionalDependencies></Link></ItemDefinitionGroup>
<ItemGroup><ClCompile Include="$source" /></ItemGroup>
"@
    Invoke-NativeFixtureBuild $fixture $xml 'Build'
    $runArgs = $fixtureArgs
    if ($fixture -in 'native_ares_production_check', 'battle_assets_check' -and $Suite -notin 'module-replay', 'replay-bar' -and $dependencies.RuntimeDirectory) {
        $runArgs = @('--ogg-fixture', (Join-Path $repoRoot 'modern/audio/ogg_stream_fixture.ogg'))
    }
    $result = Invoke-X64RegressionFixture $testExe $dependencies.RuntimeDirectory $runArgs
    $result
    if ($LASTEXITCODE -ne 0) { throw "Native Ares fixture $fixture failed ($LASTEXITCODE)." }
    if ($Suite -eq 'ordnance' -and $KaleidoscopeDll) {
        $kaleidoscope = (Resolve-Path -LiteralPath $KaleidoscopeDll).Path
        foreach ($reverse in $false,$true) {
            $both = @('--ordnance',$fixtureArgs[1],$kaleidoscope)
            if ($reverse) { $both[1],$both[2] = $both[2],$both[1] }
            Invoke-X64RegressionFixture $testExe $dependencies.RuntimeDirectory $both
            if ($LASTEXITCODE -ne 0) { throw "Ordnance fixture failed (reverse=$reverse, exit $LASTEXITCODE)." }
        }
    }
    if ($Suite -eq 'submarine') {
        foreach ($order in '--sea-pk','--sea-kp') {
            $both = @($order,$fixtureArgs[1],$fixtureArgs[2])
            Invoke-X64RegressionFixture $testExe $dependencies.RuntimeDirectory $both
            if ($LASTEXITCODE -ne 0) { throw "Submarine fixture $order failed ($LASTEXITCODE)." }
        }
    }
    if ($fixture -eq 'ai_team_selection_check') {
        $repeat = Invoke-X64RegressionFixture $testExe $dependencies.RuntimeDirectory
        if ($LASTEXITCODE -ne 0 -or ($result -join "`n") -cne ($repeat -join "`n")) {
            throw 'Two AI selection runs with the same seed must agree.'
        }
    }
}
