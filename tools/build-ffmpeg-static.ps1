# SPDX-License-Identifier: GPL-3.0-or-later
# Builds the CPU-only Bink and Ogg subset with the same x64 MSVC CRT as gamemd.
[CmdletBinding()]
param(
    [string]$ArchiveDirectory = "$PSScriptRoot/../build/ffmpeg-inputs",
    [string]$Destination = "$PSScriptRoot/../reference/ffmpeg-static",
    [ValidateRange(1,64)][int]$Jobs = 4,
    [switch]$Offline
)
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'
$repo = (Resolve-Path -LiteralPath "$PSScriptRoot/..").Path
$archiveDir = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($ArchiveDirectory)
$output = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Destination)
$stage = Join-Path $repo ("build/ffmpeg-build-" + [Guid]::NewGuid().ToString('N').Substring(0,8))
$tar = Join-Path $env:SystemRoot 'System32/tar.exe'
$git = Split-Path (Split-Path (Get-Command git.exe).Source)
$bash = Join-Path $git 'usr/bin/bash.exe'
if (!(Test-Path -LiteralPath $bash)) {
    $bash = Join-Path $env:ProgramFiles 'Git/usr/bin/bash.exe'
}
if (!(Test-Path -LiteralPath $bash)) { throw 'Install Git for Windows (with Bash) first.' }
if (!(Test-Path -LiteralPath $tar)) { throw 'Windows tar.exe with XZ and Zstd support is required.' }
if ((Test-Path -LiteralPath $output) -and !(Test-Path -LiteralPath "$output/yr-static.txt") -and
    (Get-ChildItem -Force -LiteralPath $output | Select-Object -First 1)) {
    throw "Refusing to overwrite a non-static SDK: $output"
}

function Get-VerifiedMediaInput([string]$Url, [string]$Hash) {
    $path = Join-Path $archiveDir ([IO.Path]::GetFileName($Url))
    if (!(Test-Path -LiteralPath $path -PathType Leaf)) {
        if ($Offline) { throw "Missing offline input: $path" }
        $tmp = "$path.$([Guid]::NewGuid().ToString('N')).part"
        try {
            Invoke-WebRequest -Uri $Url -UseBasicParsing -OutFile $tmp
            if ((Get-FileHash -LiteralPath $tmp -Algorithm SHA256).Hash -ne $Hash) { throw "Bad download: $Url" }
            Move-Item -LiteralPath $tmp -Destination $path
        } finally {
            if (Test-Path -LiteralPath $tmp) { Remove-Item -LiteralPath $tmp }
        }
    }
    if ((Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash -ne $Hash) {
        throw "SHA-256 mismatch: $path"
    }
    return $path
}
function Expand-MediaInput([string]$Path, [string[]]$Members) {
    & $tar -xf $Path -C $stage @Members
    if ($LASTEXITCODE) { throw "Cannot extract $Path" }
}

New-Item -ItemType Directory -Path $archiveDir -Force | Out-Null
$sourceUrl = 'https://ffmpeg.org/releases/ffmpeg-8.1.4.tar.xz'
$sourceHash = '8155BDAF6640BFCEC206D543A152832D1737A225EB64EDF7D9E4F912F0F04BAC'
$source = Get-VerifiedMediaInput $sourceUrl $sourceHash
$make = Get-VerifiedMediaInput 'https://repo.msys2.org/msys/x86_64/make-4.4.1-3-x86_64.pkg.tar.zst' 'AF0BDBA17F06FE037F0194069ADAA31A8FE45F1A11381501896AEA1FAE37BD5D'
$nasm = Get-VerifiedMediaInput 'https://www.nasm.us/pub/nasm/releasebuilds/2.16.03/win64/nasm-2.16.03-win64.zip' '3EE4782247BCB874378D02F7EAB4E294A84D3D15F3F6EE2DE2F47A46AA7226E6'

$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio/Installer/vswhere.exe'
$vs = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (!$vs) { throw 'Install the Visual Studio x64 C++ toolchain first.' }
New-Item -ItemType Directory -Path $stage | Out-Null
Expand-MediaInput $source
Expand-MediaInput $make 'usr/bin/make.exe'
Expand-MediaInput $nasm 'nasm-2.16.03/nasm.exe'
# Git checkouts may use CRLF. Pass an LF-only copy to Bash.
$recipe = [IO.File]::ReadAllText("$PSScriptRoot/build-ffmpeg-static.sh").Replace([string][char]13,'')
[IO.File]::WriteAllText("$stage/build-ffmpeg-static.sh",$recipe)
$oldPath = $env:Path
Push-Location "$stage/ffmpeg-8.1.4"
try {
    & "$vs/Common7/Tools/Launch-VsDevShell.ps1" -Arch amd64 -HostArch amd64 -SkipAutomaticLocation -NoLogo | Out-Null
    $env:Path = "$stage\usr\bin;$stage\nasm-2.16.03;$(Split-Path $bash);$env:Path"
    & $bash --noprofile --norc ../build-ffmpeg-static.sh $Jobs
    if ($LASTEXITCODE) { throw "FFmpeg build failed, see $stage/ffmpeg-8.1.4/ffbuild/config.log" }
} finally {
    Pop-Location
    $env:Path = $oldPath
}
$sdk = "$stage/ffmpeg-static"
foreach ($lib in 'avcodec','avformat','avutil','swscale','swresample') {
    if (!(Test-Path -LiteralPath "$sdk/lib/$lib.lib" -PathType Leaf)) { throw "Missing static $lib.lib" }
}
New-Item -ItemType Directory -Path $output -Force | Out-Null
foreach ($entry in 'include','lib','LICENSE.txt') {
    Copy-Item -LiteralPath "$sdk/$entry" -Destination $output -Recurse -Force
}
Copy-Item -LiteralPath "$stage/build-ffmpeg-static.sh" -Destination $output -Force
@('FFmpeg 8.1.4 (unmodified, LGPL 2.1 or later)',"Source: $sourceUrl","Source SHA256: $sourceHash",
  'Rebuild: tools/build-ffmpeg-static.ps1, then configure CMake with -DFFmpeg_ROOT=<SDK> and build yr_game_x64.',
  'The accompanying build-ffmpeg-static.sh is the exact configure and make recipe.') |
    Set-Content -LiteralPath "$output/yr-static.txt" -Encoding Ascii
Write-Host "Static FFmpeg SDK ready: $output"
