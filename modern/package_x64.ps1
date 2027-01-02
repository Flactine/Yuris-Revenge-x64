#Requires -Version 5.1
# SPDX-License-Identifier: GPL-3.0-or-later
[CmdletBinding()]
param(
    [string]$ExecutablePath,
    [ValidatePattern('\A[A-Za-z0-9][A-Za-z0-9._-]{0,63}\z')][string]$Version,
    [string]$OutputDirectory,
    [string]$FFmpegRoot
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

if ($PSVersionTable.PSEdition -eq 'Desktop') {
    Add-Type -AssemblyName System.IO.Compression, System.IO.Compression.FileSystem
}

function Get-LocalPath([string]$Path) {
    $provider = $null
    $drive = $null
    $resolved = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath(
        $Path, [ref]$provider, [ref]$drive)
    if ($provider.Name -ne 'FileSystem' -or $resolved.StartsWith('\\') -or
        [IO.DriveInfo]::new([IO.Path]::GetPathRoot($resolved)).DriveType -eq [IO.DriveType]::Network) {
        throw 'Use a local filesystem path.'
    }
    return $resolved
}

function Find-ImageSection($Sections, [long]$Rva, [long]$Length) {
    foreach ($section in $Sections) {
        if ($Rva -ge $section.Start -and $Rva + $Length -le $section.End) {
            return $section
        }
    }
    throw "Import data outside the image sections at RVA $Rva."
}

function Assert-X64Image([IO.FileStream]$Stream, [Collections.IDictionary]$Runtime, [switch]$Dll, [switch]$StaticMedia) {
    $reader = [IO.BinaryReader]::new($Stream, [Text.Encoding]::ASCII, $true)
    try {
        if ($Stream.Length -lt 64 -or $reader.ReadUInt16() -ne 0x5a4d) {
            throw 'Input has no valid DOS header.'
        }
        $Stream.Position = 0x3c
        $peOffset = [long]$reader.ReadUInt32()
        if ($peOffset -lt 64 -or $peOffset -gt $Stream.Length - 24) {
            throw 'Input has an invalid PE header offset.'
        }
        $Stream.Position = $peOffset
        if ($reader.ReadUInt32() -ne 0x4550 -or $reader.ReadUInt16() -ne 0x8664) {
            throw "Input must be an AMD64 PE image: $($Stream.Name)"
        }
        $sections = $reader.ReadUInt16()
        $Stream.Position = $peOffset + 20
        $optionalSize = $reader.ReadUInt16()
        $flags = $reader.ReadUInt16()
        # PE32+ has 112 fixed optional-header bytes, before data directories.
        $isDll = ($flags -band 0x2000) -ne 0
        if ($optionalSize -lt 112 -or $sections -eq 0 -or
            $peOffset + 24 + $optionalSize + 40 * $sections -gt $Stream.Length -or
            $reader.ReadUInt16() -ne 0x20b -or ($flags -band 0x0002) -eq 0 -or $isDll -ne $Dll.IsPresent) {
            throw "Wrong PE32+ image type or invalid headers: $($Stream.Name)"
        }

        # Read the PE32+ import directory from the same open file that goes
        # into the ZIP. Offline packaging needs no VS tools or DLL loading.
        $optional = $peOffset + 24
        $Stream.Position = $optional + 108
        $directoryCount = $reader.ReadUInt32()
        if ($optionalSize -lt 128 -or $directoryCount -lt 2) {
            throw "Missing import directory: $($Stream.Name)"
        }
        $Stream.Position = $optional + 120
        $importRva = $reader.ReadUInt32()
        $importSize = $reader.ReadUInt32()
        if (!$importRva -or $importSize -lt 20) { throw "Invalid import directory: $($Stream.Name)" }
        $regions = for ($i = 0; $i -lt $sections; $i++) {
            $Stream.Position = $optional + $optionalSize + $i * 40 + 12
            $start = [long]$reader.ReadUInt32()
            $size = [long]$reader.ReadUInt32()
            $offset = [long]$reader.ReadUInt32()
            if ($offset + $size -gt $Stream.Length) { throw "Truncated section: $($Stream.Name)" }
            if ($size) { @{ Start = $start; End = $start + $size; Bias = $offset - $start } }
        }
        # Both ordinary imports and MSVC delay imports must match the
        # selected SDK. Delay descriptors use RVAs and are 32 bytes each.
        $directories = @(@{ Rva=$importRva; Size=$importSize; Step=20; Name=12 })
        if ($directoryCount -ge 14 -and $optionalSize -ge 224) {
            $Stream.Position = $optional + 216
            $delayRva = $reader.ReadUInt32()
            $delaySize = $reader.ReadUInt32()
            if ($delayRva -or $delaySize) {
                if (!$delayRva -or $delaySize -lt 32) { throw "Invalid delay imports: $($Stream.Name)" }
                $directories += @{ Rva=$delayRva; Size=$delaySize; Step=32; Name=4 }
            }
        }
        $hasFFmpeg = $false
        foreach ($entry in $directories) {
            $region = Find-ImageSection $regions $entry.Rva $entry.Size
            $directory = $region.Bias + $entry.Rva
            $terminated = $false
            for ($pos = 0L; $pos + $entry.Step -le $entry.Size; $pos += $entry.Step) {
                $Stream.Position = $directory + $pos
                if ($entry.Step -eq 32 -and $reader.ReadUInt32() -notin 0, 1) {
                    throw "Unsupported delay descriptor: $($Stream.Name)"
                }
                $Stream.Position = $directory + $pos + $entry.Name
                $nameRva = $reader.ReadUInt32()
                if (!$nameRva) { $terminated = $true; break }
                # Import names normally share a section. Reuse that mapping.
                if ($nameRva -lt $region.Start -or $nameRva -ge $region.End) {
                    $region = Find-ImageSection $regions $nameRva 1
                }
                $Stream.Position = $region.Bias + $nameRva
                $bytes = $reader.ReadBytes([Math]::Min(260L, $region.End - $nameRva))
                $end = [Array]::IndexOf($bytes, [byte]0)
                if ($end -le 0) { throw "Invalid import name: $($Stream.Name)" }
                $name = [Text.Encoding]::ASCII.GetString($bytes, 0, $end)
                if ($name -match '^(?:lib)?(avcodec|avformat|avutil|swresample|swscale|avfilter|avdevice|postproc)(?:-\d+)?\.dll$') {
                    if ($StaticMedia) { throw "Static game unexpectedly requires $name." }
                    $hasFFmpeg = $true
                    if (!$Runtime.Contains($name)) {
                        throw "$([IO.Path]::GetFileName($Stream.Name)) requires $name, missing from the selected FFmpeg runtime."
                    }
                }
            }
            if (!$terminated) { throw "Unterminated import directory: $($Stream.Name)" }
        }
        if (!$Dll -and !$StaticMedia -and !$hasFFmpeg) { throw 'Game has no FFmpeg imports. Rebuild with FFmpeg_ROOT set.' }
    } finally {
        $reader.Dispose()
    }
}

function Add-CheckedEntry([IO.Compression.ZipArchive]$Archive, [string]$Name, [IO.Stream]$Source) {
    $Source.Position = 0
    $hash = (Get-FileHash -InputStream $Source -Algorithm SHA256).Hash
    $Source.Position = 0
    $entry = $Archive.CreateEntry($Name, [IO.Compression.CompressionLevel]::Optimal)
    $entry.LastWriteTime = [DateTimeOffset]::new(2000, 1, 1, 0, 0, 0, [TimeSpan]::Zero)
    $destination = $entry.Open()
    try {
        $Source.CopyTo($destination)
    } finally {
        $destination.Dispose()
    }
    return @{ Hash = $hash; Length = $Source.Length }
}

function Assert-Archive([string]$Path, [hashtable]$Expected) {
    $archive = [IO.Compression.ZipFile]::OpenRead($Path)
    try {
        if ($archive.Entries.Count -ne $Expected.Count) {
            throw 'The archive does not contain exactly the expected files.'
        }
        $names = [Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
        foreach ($entry in $archive.Entries) {
            $name = $entry.FullName
            if ($name -cnotin $Expected.Keys -or !$names.Add($name)) {
                throw "Unexpected or duplicate archive entry: $name"
            }
            $content = $entry.Open()
            try {
                $hash = (Get-FileHash -InputStream $content -Algorithm SHA256).Hash
                if ($entry.Length -ne $Expected[$name].Length -or $hash -cne $Expected[$name].Hash) {
                    throw "Archive contents do not match the input: $name"
                }
            } finally {
                $content.Dispose()
            }
        }
    } finally {
        $archive.Dispose()
    }
}

$repo = Split-Path -Parent $PSScriptRoot
if (!$ExecutablePath) {
    $gameBuild = Join-Path $repo 'build/v145-x64/modern/game'
    $candidates = foreach ($configuration in 'Release', 'RelWithDebInfo') {
        $candidate = Join-Path $gameBuild "$configuration/gamemd_x64.exe"
        if (Test-Path -LiteralPath $candidate -PathType Leaf) {
            Get-Item -LiteralPath $candidate
        }
    }
    $latest = $candidates | Sort-Object LastWriteTimeUtc -Descending | Select-Object -First 1
    if (!$latest) {
        throw 'Build the v145-x64 game target in Release or RelWithDebInfo first, or provide -ExecutablePath.'
    }
    $ExecutablePath = $latest.FullName
}
if (!$OutputDirectory) {
    $OutputDirectory = Join-Path $repo 'build/offline-package'
}

$exe = Get-LocalPath $ExecutablePath
if ([IO.Path]::GetFileName($exe) -ne 'gamemd_x64.exe') {
    throw 'Select the already-built gamemd_x64.exe.'
}
$receipt = "$exe.verified.sha256"
if (![IO.File]::Exists($receipt)) {
    throw "Missing game verification record. Rebuild yr_game_x64 or copy the matching $receipt."
}
$verifiedHash = [IO.File]::ReadAllText($receipt).Trim()
$output = Get-LocalPath $OutputDirectory
$buildDate = [IO.File]::GetLastWriteTime($exe).ToString('yyyy-MM-dd', [Globalization.CultureInfo]::InvariantCulture)
if (!$Version) {
    $Version = $buildDate
}

if (!$FFmpegRoot) {
    # The CMake layout is <build>/modern/game/<configuration>/gamemd_x64.exe.
    $cache = Join-Path ([IO.Path]::GetDirectoryName($exe)) '../../../CMakeCache.txt'
    if (Test-Path -LiteralPath $cache -PathType Leaf) {
        $sdkSetting = Select-String -LiteralPath $cache -Pattern '^FFmpeg_ROOT:[^=]+=(.*)$' | Select-Object -First 1
        if ($sdkSetting) {
            $FFmpegRoot = $sdkSetting.Matches[0].Groups[1].Value
        }
    }
}
if (!$FFmpegRoot) {
    throw 'Configure FFmpeg_ROOT and rebuild to package native Bink, or specify the matching SDK with -FFmpegRoot.'
}

$sdk = Get-LocalPath $FFmpegRoot
$runtime = [ordered]@{}
$staticMedia = Test-Path -LiteralPath "$sdk/yr-static.txt" -PathType Leaf
if ($staticMedia) {
    # An executable built without codecs also imports zero FFmpeg DLLs.
    # Require the hash-bound record produced by the static game target.
    $mediaReceipt = "$exe.ffmpeg-static.sha256"
    if (![IO.File]::Exists($mediaReceipt) -or [IO.File]::ReadAllText($mediaReceipt).Trim() -ne $verifiedHash) {
        throw 'Missing or mismatched static FFmpeg verification record. Rebuild yr_game_x64 with the static SDK.'
    }
    $copyFiles = 'gamemd_x64.exe'
    $mediaNote = 'Bink video and Ogg audio are built into the game. See ffmpeg/BUILD.txt for the source and rebuild instructions.'
} else {
    $bin = Join-Path $sdk 'bin'
    foreach ($component in 'avcodec', 'avformat', 'avutil', 'swresample', 'swscale') {
        $dlls = @(Get-ChildItem -LiteralPath $bin -Filter "$component-*.dll" -File)
        if ($dlls.Count -ne 1) {
            throw "Expected exactly one $component runtime DLL in $bin."
        }
        $runtime[$dlls[0].Name] = $dlls[0]
    }
    $copyFiles = 'gamemd_x64.exe and the FFmpeg DLLs'
    $mediaNote = 'Keep the bundled AMD64 FFmpeg DLLs alongside gamemd_x64.exe for Bink playback.'
}
$ffmpegLicense = Join-Path $sdk 'LICENSE.txt'
$sdkName = Split-Path -Leaf $sdk

$readme = @"
Yuris Revenge x64 offline test package
Build date: $buildDate
Build label: $Version
FFmpeg SDK: $sdkName

1. Unzip the package with Extract All.
2. Copy gamemd_x64.pdb and $copyFiles into a separate local test copy of
   your legally installed Yuri's Revenge game directory.
3. Open that test directory in File Explorer and double-click gamemd_x64.exe.

Optional Simplified Chinese lighting HUD (Home): copy zh-CN/stringtable98.llf
into the game directory. If occupied, use another free stringtable00.llf to
stringtable99.llf slot. Missing labels use built-in English.

$mediaNote
See FFmpeg-LICENSE.txt for the license included with the FFmpeg SDK.
"@
$readmeBytes = [Text.Encoding]::UTF8.GetBytes(($readme -replace '\r?\n', "`r`n") + "`r`n")

$source = [IO.File]::OpenRead($exe)
$binaries = [ordered]@{}
$temporary = $null
try {
    Assert-X64Image $source $runtime -StaticMedia:$staticMedia
    foreach ($dll in $runtime.Values) {
        $binary = [IO.File]::OpenRead($dll.FullName)
        $binaries[$dll.Name] = $binary
        Assert-X64Image $binary $runtime -Dll
        $info = $dll.VersionInfo
        if (($info.OriginalFilename -and $info.OriginalFilename -ne $dll.Name) -or
            ($info.FileMajorPart -and !$dll.Name.EndsWith("-$($info.FileMajorPart).dll", [StringComparison]::OrdinalIgnoreCase))) {
            throw "FFmpeg version metadata does not match $($dll.Name)."
        }
    }
    [IO.Directory]::CreateDirectory($output) | Out-Null
    $candidate = Join-Path $output ('.ra2-x64-' + [guid]::NewGuid().ToString('N') + '.tmp')
    $stream = [IO.File]::Open($candidate, [IO.FileMode]::CreateNew)
    $temporary = $candidate
    $expected = @{}
    try {
        $archive = [IO.Compression.ZipArchive]::new($stream, [IO.Compression.ZipArchiveMode]::Create, $true)
        try {
            $expected['gamemd_x64.exe'] = Add-CheckedEntry $archive 'gamemd_x64.exe' $source
            if ($expected['gamemd_x64.exe'].Hash -ne $verifiedHash) {
                throw 'Game image changed after verification. Rebuild yr_game_x64 before packaging.'
            }
            $symbols = [IO.Path]::ChangeExtension($exe, '.pdb')
            $buildRecord = "$exe.build.txt"
            if (![IO.File]::Exists($symbols) -or ![IO.File]::Exists($buildRecord)) {
                throw 'Missing matching PDB or build record. Rebuild yr_game_x64 with the crash index enabled.'
            }
            $record = [IO.File]::OpenRead($buildRecord)
            $reader = [IO.StreamReader]::new($record)
            try {
                $metadata = $reader.ReadToEnd()
                if ($metadata -cnotmatch '\ACommit=([a-f0-9]{40})\r?\nImage=([A-F0-9]{64})\r?\nPDB=([A-F0-9]{64})\r?\n?\z' -or
                    $Matches[2] -cne $verifiedHash) {
                    throw 'Uncommitted build or mismatched image record. Build a clean checkout.'
                }
                $revision = $Matches[1]
                $requiredHash = $Matches[3]
                $record.Position = 0
                $expected['build.txt'] = Add-CheckedEntry $archive 'build.txt' $record
            } finally { $reader.Dispose() }
            $pdb = [IO.File]::OpenRead($symbols)
            try {
                $expected['gamemd_x64.pdb'] = Add-CheckedEntry $archive 'gamemd_x64.pdb' $pdb
                if ($expected['gamemd_x64.pdb'].Hash -cne $requiredHash) { throw 'Mismatched game PDB.' }
            } finally { $pdb.Dispose() }
            foreach ($name in $binaries.Keys) {
                $expected[$name] = Add-CheckedEntry $archive $name $binaries[$name]
            }
            $license = [IO.File]::OpenRead($ffmpegLicense)
            try {
                $expected['FFmpeg-LICENSE.txt'] = Add-CheckedEntry $archive 'FFmpeg-LICENSE.txt' $license
            } finally {
                $license.Dispose()
            }
            $notices = [ordered]@{ 'LICENSE' = "$repo/LICENSE"; 'COPYING.md' = "$repo/COPYING.md" }
            if ($staticMedia) {
                $notices['ffmpeg/BUILD.txt'] = "$sdk/yr-static.txt"
                $notices['ffmpeg/build-ffmpeg-static.sh'] = "$sdk/build-ffmpeg-static.sh"
                $notices['ffmpeg/build-ffmpeg-static.ps1'] = "$repo/tools/build-ffmpeg-static.ps1"
            }
            foreach ($notice in $notices.Keys) {
                $license = [IO.File]::OpenRead($notices[$notice])
                try {
                    $expected[$notice] = Add-CheckedEntry $archive $notice $license
                } finally {
                    $license.Dispose()
                }
            }
            $translation = [IO.File]::OpenRead((Join-Path $PSScriptRoot 'translations/stringtable98.llf'))
            try {
                $expected['zh-CN/stringtable98.llf'] = Add-CheckedEntry $archive 'zh-CN/stringtable98.llf' $translation
            } finally {
                $translation.Dispose()
            }
            $instructions = [IO.MemoryStream]::new($readmeBytes)
            try {
                $expected['README.txt'] = Add-CheckedEntry $archive 'README.txt' $instructions
            } finally {
                $instructions.Dispose()
            }
        } finally {
            $archive.Dispose()
        }
    } finally {
        $stream.Dispose()
    }

    Assert-Archive $temporary $expected
    # Publish the verified ZIP without replacing an earlier package of the same date.
    for ($index = 1; ; $index++) {
        $suffix = if ($index -eq 1) { '' } else { " ($index)" }
        $archivePath = Join-Path $output "Yuris Revenge x64 $buildDate$suffix.zip"
        try {
            [IO.File]::Move($temporary, $archivePath)
            $temporary = $null
            break
        } catch [IO.IOException] {
            if (![IO.File]::Exists($archivePath)) { throw }
        }
    }
    [pscustomobject]@{
        Archive = $archivePath
        Executable = $exe
        BuildDate = $buildDate
        Version = $Version
        SourceCommit = $revision
        SymbolsSHA256 = $requiredHash
        ExecutableSHA256 = $expected['gamemd_x64.exe'].Hash
        StaticMedia = $staticMedia
    }
} finally {
    foreach ($binary in $binaries.Values) { $binary.Dispose() }
    $source.Dispose()
    if ($temporary) {
        [IO.File]::Delete($temporary)
    }
}
