#Requires -Version 5.1
# SPDX-License-Identifier: GPL-3.0-or-later
param(
    [Parameter(Mandatory)][string]$ExecutablePath,
    [Parameter(Mandatory)][string]$ShaderTool
)
$ErrorActionPreference = 'Stop'
$exe = (Resolve-Path -LiteralPath $ExecutablePath).Path
$receipt = "$exe.verified.sha256"
# Hold a read lock so verification and hashing always cover the same bytes.
$stream = [IO.File]::OpenRead($exe)
try {
    if (Test-Path -LiteralPath $receipt) { Remove-Item -LiteralPath $receipt }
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
    [IO.File]::WriteAllText($receipt, $hash, [Text.Encoding]::ASCII)
    Write-Output "Verified game image SHA256 $hash"
} finally {
    $stream.Dispose()
}
