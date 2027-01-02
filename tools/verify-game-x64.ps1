#Requires -Version 5.1
# SPDX-License-Identifier: GPL-3.0-or-later
param(
    [Parameter(Mandatory)][string]$ExecutablePath,
    [Parameter(Mandatory)][string]$ShaderTool,
    [string]$RevisionFile,
    [string]$Symbols,
    [ValidateSet('ON','OFF')][string]$Indexed = 'OFF',
    [ValidateSet('ON','OFF')][string]$StaticMedia = 'OFF'
)
$ErrorActionPreference = 'Stop'
$exe = (Resolve-Path -LiteralPath $ExecutablePath).Path
$receipt = "$exe.verified.sha256"
# Hold a read lock so verification and hashing always cover the same bytes.
$stream = [IO.File]::OpenRead($exe)
try {
    if (Test-Path -LiteralPath $receipt) { Remove-Item -LiteralPath $receipt }
    $staticReceipt = "$exe.ffmpeg-static.sha256"
    if (Test-Path -LiteralPath $staticReceipt) { Remove-Item -LiteralPath $staticReceipt }
    $buildRecord = "$exe.build.txt"
    if (Test-Path -LiteralPath $buildRecord) { Remove-Item -LiteralPath $buildRecord }
    & "$PSScriptRoot/test-game-dpi.ps1" -ExecutablePath $exe
    & $ShaderTool --verify $exe
    if ($LASTEXITCODE) { throw "Game shader verification failed: $exe" }
    # MSBuild may inherit PowerShell 7's module paths when starting 5.1.
    $sha = [Security.Cryptography.SHA256]::Create()
    try {
        $hash = [BitConverter]::ToString($sha.ComputeHash($stream)).Replace('-', '')
    } finally {
        $sha.Dispose()
    }
    # No imports alone cannot distinguish a static build from one without codecs.
    if ($StaticMedia -eq 'ON') {
        [IO.File]::WriteAllText($staticReceipt, $hash, [Text.Encoding]::ASCII)
    }
    if ($Indexed -eq 'ON') {
        # DIA already validated the exact GUID and age before adding the index.
        # Bind both files to their post-link bytes for packaging on another PC.
        $revision = [IO.File]::ReadAllText($RevisionFile).Split('"')[1]
        $pdb = [IO.File]::OpenRead($Symbols)
        try {
            $pdbSha = [Security.Cryptography.SHA256]::Create()
            try {
                $symbolHash = [BitConverter]::ToString($pdbSha.ComputeHash($pdb)).Replace('-', '')
            } finally { $pdbSha.Dispose() }
        } finally { $pdb.Dispose() }
        [IO.File]::WriteAllLines($buildRecord, [string[]]@(
            "Commit=$revision", "Image=$hash", "PDB=$symbolHash"), [Text.Encoding]::ASCII)
    }
    [IO.File]::WriteAllText($receipt, $hash, [Text.Encoding]::ASCII)
    Write-Output "Verified game image SHA256 $hash"
} finally {
    $stream.Dispose()
}
