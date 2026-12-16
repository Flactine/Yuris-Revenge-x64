# Native Ares regressions against the full game's compiled entry points.
# Compatible with Windows PowerShell 5.1. No game or game assets are launched.
[CmdletBinding()]
param(
    [string]$BuildDir = 'build/v145-x64',
    [ValidateSet('Debug', 'Release', 'RelWithDebInfo')]
    [string]$Configuration = 'RelWithDebInfo',
    [switch]$SkipBuild,
    [ValidateSet('all', 'original', 'production', 'building', 'ai', 'phobos')]
    [string]$Suite = 'all',
    [ValidateSet('Off', 'Time', 'Allocations')]
    [string]$SyncPerf = 'Off',
    [string]$PhobosUI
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
$devCmd = Join-Path $vsRoot 'Common7/Tools/VsDevCmd.bat'
if (-not (Test-Path -LiteralPath $devCmd -PathType Leaf)) { throw "Missing Visual Studio environment script: $devCmd" }
$cmake = Join-Path $vsRoot 'Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin/cmake.exe'
if (-not $SkipBuild) {
    & $cmake --build $BuildDir --config $Configuration --target yr_game_x64 --parallel
    if ($LASTEXITCODE -ne 0) { throw 'Native game build failed.' }
}
. (Join-Path $repoRoot 'modern/game/x64_regression_dependencies.ps1')
$dependencies = Get-X64RegressionDependencies $BuildDir $Configuration
$objectsDir = Join-Path $BuildDir "modern/game/yr_game_x64.dir/$Configuration"
$gameObjects = @(Get-ChildItem -LiteralPath $objectsDir -Recurse -Filter '*.obj' | Sort-Object FullName)
if ($gameObjects.Count -lt 100) { throw 'Full native game objects were not found. Build yr_game_x64 first.' }
$core = Join-Path $BuildDir "$Configuration/yr_modern_core.lib"
if (-not (Test-Path -LiteralPath $core)) { throw "Missing $core" }
$outputDir = Join-Path $BuildDir 'native-ares-check'
$perfDefine = ''
if ($SyncPerf -ne 'Off') {
    $outputDir = Join-Path $outputDir "sync-$SyncPerf"
    $perfDefine = if ($SyncPerf -eq 'Time') { '/DYR_COMMON_SYNC_PERF=1' } else { '/DYR_COMMON_SYNC_PERF=2' }
}
[IO.Directory]::CreateDirectory($outputDir) | Out-Null
$fixtureArgs = @()
if ($Suite -eq 'phobos') {
    if (!$SkipBuild) {
        & $cmake --build $BuildDir --config $Configuration --target yr_phobos
        if ($LASTEXITCODE -ne 0) { throw 'Native Phobos build failed.' }
    }
    $fixtureArgs += (Resolve-Path -LiteralPath (Join-Path $BuildDir "modern/game/$Configuration/Phobos-x64.dll")).Path
    if ($PhobosUI) { $fixtureArgs += (Resolve-Path -LiteralPath $PhobosUI).Path }
}
$fixtures = switch ($Suite) {
    'phobos' { 'phobos_extension_check' }
    'original' { 'native_ares_check' }
    'production' { 'native_ares_production_check' }
    'building' { 'native_ares_building_check' }
    'ai' { 'ai_team_selection_check' }
    default { 'native_ares_check'; 'native_ares_production_check'; 'native_ares_building_check'; 'ai_team_selection_check' }
}
foreach ($fixture in $fixtures) {
    $testSource = Join-Path $repoRoot "modern/game/$fixture.cpp"
    $testObject = Join-Path $outputDir "$fixture.obj"
    $testExe = Join-Path $outputDir "$fixture.exe"
    $responseFile = Join-Path $outputDir "$fixture.rsp"
    $batchFile = Join-Path $outputDir "run_$fixture.cmd"
    $headers = Join-Path $BuildDir 'legacy-headers'
    $modern = Join-Path $repoRoot 'modern'
    $response = @('/NOLOGO /DEBUG /SUBSYSTEM:CONSOLE', "/OUT:`"$testExe`"", "`"$testObject`"", "`"$core`"")
    $response += $gameObjects | ForEach-Object { '"' + $_.FullName + '"' }
    $response += $dependencies.Libraries
    [IO.File]::WriteAllLines($responseFile, [string[]]$response, [Text.Encoding]::Unicode)
    # Pass the VS path via the Unicode command line, outside the batch file's code page.
    $compileFlags = "/nologo /EHsc /MD /std:c++20 /Zc:strictStrings- /DNDEBUG /DWIN32 /DYR_MODERN_BUILD /DYR_X64_DX11 /DNO_BLOWFISH_DLL $perfDefine /I`"$headers`" /I`"$modern`""
    $batch = @(
        '@echo off',
        'call "%~1" -no_logo -arch=x64 -host_arch=x64',
        'if errorlevel 1 exit /b %errorlevel%'
        # Each header gets a separate translation unit without fixture includes.
        # Discover the headers once per regression run. A public header must
        # never pull in engine-only transactions to satisfy an include order.
        if ($fixture -eq 'native_ares_production_check' -and $SyncPerf -eq 'Off') {
            $gameDir = Join-Path $modern 'game'
            $publicHeaders = @(Get-ChildItem -LiteralPath $gameDir -File -Filter 'common_*.h')
            $engineHeaders = @(Get-ChildItem -LiteralPath $gameDir -File -Filter 'engine_*.h')
            $saveHeaders = @(Get-ChildItem -LiteralPath (Join-Path $modern 'persistence') -File -Filter '*.h')
            if (!$publicHeaders -or !$engineHeaders -or !$saveHeaders) { throw 'Missing common, engine or persistence headers.' }
            $leaks = Select-String -LiteralPath $publicHeaders.FullName -Pattern '^\s*#\s*include\s*[<"](?:game/)?engine_'
            if ($leaks) { throw "Engine-only include in a public header: $leaks" }
            $sources = (($publicHeaders + $engineHeaders + $saveHeaders) | ForEach-Object { '"' + $_.FullName + '"' }) -join ' '
            "cl $compileFlags /Zs /TP $sources"
            'if errorlevel 1 exit /b %errorlevel%'
        }
        "cl $compileFlags /c /O2 /Fo`"$testObject`" `"$testSource`"",
        'if errorlevel 1 exit /b %errorlevel%',
        "link @`"$responseFile`"",
        'exit /b %errorlevel%'
    )
    [IO.File]::WriteAllLines($batchFile, [string[]]$batch, [Text.Encoding]::Default)
    # Keep the two paths separate. Nested cmd /s /c quoting breaks when
    # PowerShell quotes a path containing spaces, such as Program Files.
    & $batchFile $devCmd
    if ($LASTEXITCODE -ne 0) { throw "Native Ares fixture $fixture build failed (exit $LASTEXITCODE)." }
    $result = Invoke-X64RegressionFixture $testExe $dependencies.RuntimeDirectory $fixtureArgs
    $result
    if ($LASTEXITCODE -ne 0) { throw "Native Ares fixture $fixture failed ($LASTEXITCODE)." }
    if ($fixture -eq 'ai_team_selection_check') {
        $repeat = Invoke-X64RegressionFixture $testExe $dependencies.RuntimeDirectory
        if ($LASTEXITCODE -ne 0 -or ($result -join "`n") -cne ($repeat -join "`n")) {
            throw 'Two AI selection runs with the same seed must agree.'
        }
    }
}
