# SPDX-License-Identifier: GPL-3.0-or-later
# Run from an x64 Visual Studio developer shell with a linked Release x64 baseline.
param(
    [Parameter(Mandatory)][string]$BuildDirectory,
    [Parameter(Mandatory)][string]$OutputDirectory,
    [switch]$UseGameShaders
)

$ErrorActionPreference = 'Stop'
$build = (Resolve-Path -LiteralPath $BuildDirectory).Path
$repo = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '../../..')).Path
$output = (New-Item -ItemType Directory -Force -Path $OutputDirectory).FullName
$headerDir = (New-Item -ItemType Directory -Path (Join-Path $output ([IO.Path]::GetRandomFileName()))).FullName
$flags = @('/nologo', '/c', '/std:c++20', '/O2', '/EHsc', '/MD', '/DNDEBUG', '/DWIN32',
    '/DYR_MODERN_BUILD', '/DYR_X64_DX11', '/DNO_BLOWFISH_DLL', '/D_CRT_SECURE_NO_WARNINGS',
    '/D_CRT_NONSTDC_NO_WARNINGS', '/Zc:strictStrings-', "/I$headerDir",
    "/I$build/legacy-headers", "/I$build/legacy-headers/vqalib", "/I$repo/modern")
$sources = "$repo/modern/game/gpu_sprite_batch.cpp", "$PSScriptRoot/rle_warp_check.cpp", "$repo/src/blit.cpp"
if ($UseGameShaders) {
    # A matching Release build already contains the raster and embedded DXBC.
    $flags += '/DYR_PRECOMPILED_RASTER'
} else {
    $sources += "$repo/modern/display/dx11_sprite_raster.cpp", "$repo/modern/display/dx11_voxel_raster.cpp"
}
$replaced = @()
$inputs = @()
try {
    # Override just the Warp declarations when reusing an older generated include tree.
    Copy-Item -LiteralPath "$repo/include/rlerle.h" -Destination $headerDir
    foreach ($source in $sources) {
        $name = [IO.Path]::GetFileNameWithoutExtension($source) + '.obj'
        $object = Join-Path $output $name
        & cl.exe @flags "/Fo$object" $source
        if ($LASTEXITCODE) { throw "$name compilation failed." }
        $replaced += $name
        $inputs += '"' + $object + '"'
    }
} finally {
    Remove-Item -LiteralPath (Join-Path $headerDir 'rlerle.h') -ErrorAction SilentlyContinue
    Remove-Item -LiteralPath $headerDir
}

. (Join-Path $repo 'modern/game/x64_regression_dependencies.ps1')
$inputs += foreach ($object in (Get-X64GameObjects $build)) {
    if ($object.Name -notin $replaced) { '"' + $object.FullName + '"' }
}
$dependencies = Get-X64RegressionDependencies $build
$exe = Join-Path $output 'rle_warp_check.exe'
$response = Join-Path $output ([IO.Path]::GetRandomFileName() + '.rsp')
$arguments = @('/NOLOGO', '/MACHINE:X64', '/SUBSYSTEM:CONSOLE', '/INCREMENTAL:NO', ('/OUT:"' + $exe + '"')) +
    $inputs + @('"' + "$build/Release/yr_modern_core.lib" + '"') + $dependencies.Libraries
[IO.File]::WriteAllLines($response, $arguments, [Text.Encoding]::Unicode)
try {
    & link.exe "@$response"
    if ($LASTEXITCODE) { throw 'RLE Warp fixture link failed.' }
} finally {
    Remove-Item -LiteralPath $response
}
foreach ($device in 'warp', 'hardware') {
    Invoke-X64RegressionFixture $exe $dependencies.RuntimeDirectory @($device)
    if ($device -eq 'hardware' -and $LASTEXITCODE -eq 77) {
        Write-Output 'D3D11 hardware test skipped because a feature-level 11 device was unavailable.'
    } elseif ($LASTEXITCODE) {
        throw "RLE Warp failed on $device (exit $LASTEXITCODE)."
    }
}
