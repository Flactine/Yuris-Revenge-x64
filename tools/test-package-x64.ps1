#Requires -Version 5.1
# SPDX-License-Identifier: GPL-3.0-or-later
# Positive and negative package checks for both static and shared FFmpeg.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$ExecutablePath,
    [Parameter(Mandatory)][string]$FFmpegRoot
)
$ErrorActionPreference = 'Stop'
& "$PSScriptRoot/test-game-dpi.ps1" -ExecutablePath $ExecutablePath
$repo = Split-Path -Parent $PSScriptRoot
$package = Join-Path $repo 'modern/package_x64.ps1'
$scratch = Join-Path $repo ('build/package check ' + [guid]::NewGuid().ToString('N'))
$bin = Join-Path $scratch 'bin'
$output = Join-Path $scratch 'output'

# Check the optional language pack at packaging time, not on every game start.
$labels = @{}
foreach ($source in 'src/gscreen.cpp','modern/display/lighting_controls.h') {
    $text = [IO.File]::ReadAllText((Join-Path $repo $source))
    foreach ($match in [regex]::Matches($text, '"(YRHUD:[A-Za-z0-9]+)"')) {
        $labels[$match.Groups[1].Value] = $true
    }
}
$llf = Join-Path $repo 'modern/translations/stringtable98.llf'
foreach ($line in [IO.File]::ReadAllLines($llf, [Text.UTF8Encoding]::new($false,$true))) {
    # The shared overlay also contains hotkey translations checked by test_hotkey_translation.py.
    if ($line -notmatch '^YRHUD:') { continue }
    if ($line -notmatch '^(YRHUD:[A-Za-z0-9]+): [^#\s]' -or !$labels.ContainsKey($Matches[1])) {
        throw "Invalid, duplicate or unknown HUD translation: $line"
    }
    $labels.Remove($Matches[1])
}
if ($labels.Count) { throw "Missing HUD translations: $($labels.Keys -join ', ')" }

function Assert-PackageRejected([string]$Expected, [string]$Image = $ExecutablePath) {
    try {
        & $package -ExecutablePath $Image -FFmpegRoot $scratch -OutputDirectory $output | Out-Null
    } catch {
        if (!$_.Exception.Message.Contains($Expected)) { throw }
        if ((Test-Path -LiteralPath $output) -and (Get-ChildItem -LiteralPath $output -Force)) {
            throw "Invalid input left package files in $output."
        }
        Write-Output "PASS rejected mismatch: $Expected"
        return
    }
    throw "Packaging unexpectedly accepted a mismatch: $Expected"
}

$null = New-Item -ItemType Directory -Path $bin
try {
    Copy-Item -LiteralPath (Join-Path $FFmpegRoot 'LICENSE.txt') -Destination $scratch
    $copy = Join-Path $scratch 'gamemd_x64.exe'
    Copy-Item -LiteralPath $ExecutablePath -Destination $copy
    Assert-PackageRejected 'Missing game verification record' $copy
    Copy-Item -LiteralPath "$ExecutablePath.verified.sha256" -Destination "$copy.verified.sha256"
    if (Test-Path -LiteralPath "$FFmpegRoot/yr-static.txt") {
        Copy-Item -LiteralPath "$FFmpegRoot/yr-static.txt","$FFmpegRoot/build-ffmpeg-static.sh" -Destination $scratch
        Assert-PackageRejected 'Missing or mismatched static FFmpeg' $copy
        [IO.File]::WriteAllText("$copy.ffmpeg-static.sha256", ('0' * 64))
        Assert-PackageRejected 'Missing or mismatched static FFmpeg' $copy
        Copy-Item -LiteralPath "$ExecutablePath.ffmpeg-static.sha256" -Destination "$copy.ffmpeg-static.sha256" -Force
        Assert-PackageRejected 'Missing matching PDB' $copy
        $pdb = Join-Path $scratch 'gamemd_x64.pdb'
        Copy-Item -LiteralPath "$ExecutablePath.build.txt" -Destination "$copy.build.txt"
        [IO.File]::WriteAllText($pdb, 'not the matching symbols')
        Assert-PackageRejected 'Mismatched game PDB' $copy
        [IO.File]::AppendAllText($copy, 'changed')
        Assert-PackageRejected 'Game image changed after verification' $copy
        $result = & $package -ExecutablePath $ExecutablePath -FFmpegRoot $scratch -OutputDirectory $output
        $zip = [IO.Compression.ZipFile]::OpenRead($result.Archive)
        try {
            if (!$result.StaticMedia -or ($zip.Entries | Where-Object FullName -like '*.dll')) {
                throw 'Static archive unexpectedly contains runtime DLLs.'
            }
            foreach ($name in 'gamemd_x64.exe','gamemd_x64.pdb','build.txt','FFmpeg-LICENSE.txt','ffmpeg/BUILD.txt',
                'ffmpeg/build-ffmpeg-static.sh','ffmpeg/build-ffmpeg-static.ps1','zh-CN/stringtable98.llf') {
                if (!$zip.GetEntry($name)) { throw "Missing package entry: $name" }
            }
        } finally { $zip.Dispose() }
        Write-Output 'PASS static package with codecs, license, source manifest, rebuild scripts and no DLLs'
        return
    }
    # Keep the real DLL bytes, including their PE headers, in an isolated SDK.
    foreach ($component in 'avcodec', 'avformat', 'avutil', 'swresample', 'swscale') {
        $dll = @(Get-ChildItem -LiteralPath (Join-Path $FFmpegRoot 'bin') -Filter "$component-*.dll" -File)
        if ($dll.Count -ne 1) { throw "Expected one $component DLL for the test." }
        Copy-Item -LiteralPath $dll[0].FullName -Destination $bin
    }
    [IO.File]::AppendAllText($copy, 'changed')
    Assert-PackageRejected 'Game image changed after verification' $copy
    foreach ($component in 'avcodec', 'swresample') {
        $file = Get-ChildItem -LiteralPath $bin -Filter "$component-*.dll" -File
        $wrong = Join-Path $bin "$component-0.dll"
        [IO.File]::Move($file.FullName, $wrong)
        Assert-PackageRejected "requires $($file.Name),"
        [IO.File]::Move($wrong, $file.FullName)
    }
    $scale = Get-ChildItem -LiteralPath $bin -Filter 'swscale-*.dll' -File
    $util = Get-ChildItem -LiteralPath $bin -Filter 'avutil-*.dll' -File
    Copy-Item -LiteralPath $util.FullName -Destination $scale.FullName -Force
    Assert-PackageRejected "metadata does not match $($scale.Name)"
} finally {
    $resolved = (Resolve-Path -LiteralPath $scratch).Path
    if ($resolved -ne $scratch -or (Split-Path -Parent $resolved) -ne (Join-Path $repo 'build')) {
        throw "Unexpected package test directory: $resolved"
    }
    Remove-Item -LiteralPath $resolved -Force -Recurse
}
