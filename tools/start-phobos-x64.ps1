# Launch a single process with the native DLL. Never change machine/user settings.
[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)][string]$GameDir,
    [string]$BuildDir = 'build/v145-x64',
    [string]$PluginPath,
    [string[]]$CompanionPaths = @(),
    [switch]$CheckOnly
)
$ErrorActionPreference = 'Stop'
if (![IO.Path]::IsPathRooted($BuildDir)) { $BuildDir = Join-Path (Split-Path $PSScriptRoot -Parent) $BuildDir }
$build = (Resolve-Path -LiteralPath $BuildDir).Path
$assets = (Resolve-Path -LiteralPath $GameDir).Path
if (![IO.Directory]::Exists($assets)) { throw 'GameDir must be a directory containing the game data.' }
$release = Join-Path $build 'modern/game/Release'
$exe = (Resolve-Path -LiteralPath (Join-Path $release 'gamemd_x64.exe')).Path
if (!$PluginPath) { $PluginPath = Join-Path $release 'Phobos-x64.dll' }
$dll = (Resolve-Path -LiteralPath $PluginPath).Path
$start = New-Object System.Diagnostics.ProcessStartInfo
$start.FileName = $exe
$start.WorkingDirectory = $assets
$start.UseShellExecute = $false
$start.EnvironmentVariables['YR_X64_EXTENSION'] = $dll
$companions = foreach ($file in $CompanionPaths) {
    $path = (Resolve-Path -LiteralPath $file).Path
    if ($path.Contains(';') -or [IO.Path]::GetExtension($path) -ne '.dll' -or ![IO.File]::Exists($path)) {
        throw "Invalid companion DLL path $path"
    }
    $path
}
$start.EnvironmentVariables.Remove('YR_X64_EXTENSIONS')
if ($companions) { $start.EnvironmentVariables['YR_X64_EXTENSIONS'] = $companions -join ';' }
$start.EnvironmentVariables['YR_X64_GAME_DIR'] = $assets
$start.EnvironmentVariables['YR_X64_STARTUP_TRACE'] = Join-Path $release 'phobos-startup.log'
$root = Select-String -LiteralPath (Join-Path $build 'CMakeCache.txt') -Pattern '^FFmpeg_ROOT:PATH=(.+)$' | Select-Object -First 1
if ($root -and !$root.Matches[0].Groups[1].Value.EndsWith('-NOTFOUND')) {
    $bin = Join-Path $root.Matches[0].Groups[1].Value 'bin'
    if (Test-Path -LiteralPath $bin -PathType Container) { $start.EnvironmentVariables['PATH'] = "$bin;$env:PATH" }
}
if ($CheckOnly) {
    [pscustomobject]@{Executable=$exe; Extension=$dll; Companions=$companions; GameDir=$assets; Trace=$start.EnvironmentVariables['YR_X64_STARTUP_TRACE']}
    return
}
[void][System.Diagnostics.Process]::Start($start)
