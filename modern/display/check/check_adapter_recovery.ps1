# SPDX-License-Identifier: GPL-3.0-or-later
# Run in an x64 Visual Studio developer shell with matching Release game objects.
param(
    [Parameter(Mandatory)][string]$BuildDirectory,
    [Parameter(Mandatory)][string]$OutputDirectory,
    [switch]$UseGameShaders
)

$ErrorActionPreference = 'Stop'
$build = (Resolve-Path -LiteralPath $BuildDirectory).Path
$repo = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '../../..')).Path
$out = (New-Item -ItemType Directory -Force -Path $OutputDirectory).FullName
. (Join-Path $repo 'modern/game/x64_regression_dependencies.ps1')
$dependencies = Get-X64RegressionDependencies $build

$flags = @('/nologo', '/c', '/std:c++20', '/O2', '/EHsc', '/MD', '/DNDEBUG', '/DWIN32',
    '/DYR_MODERN_BUILD', '/DYR_X64_DX11', '/DYR_DX11_SHROUD_CHECK', '/DNO_BLOWFISH_DLL',
    '/D_CRT_SECURE_NO_WARNINGS', '/D_CRT_NONSTDC_NO_WARNINGS', '/Zc:strictStrings-',
    "/I$build/legacy-headers", "/I$build/legacy-headers/vqalib", "/I$repo/modern")

if ($UseGameShaders) { $flags += '/DYR_PRECOMPILED_RASTER' }
Push-Location -LiteralPath $out
try {
    # The fixture compiles the presenter, display recovery and scene queue in its
    # own translation unit. Only the mask object needs the upload counter.
    & cl.exe @flags "$repo/modern/game/gpu_sprite_batch.cpp" "$PSScriptRoot/adapter_recovery_check.cpp" "$PSScriptRoot/../dx11_shroud_mask.cpp" "$PSScriptRoot/../dx11_sprite_raster.cpp"
    if ($LASTEXITCODE) { throw 'Adapter recovery compilation failed.' }
    $replaced = 'game_display.obj', 'dx11_presenter.obj', 'gpu_sprite_batch.obj', 'dx11_shroud_mask.obj', 'dx11_sprite_raster.obj'
    $objects = Get-X64GameObjects $build
    $inputs = foreach ($object in $objects) {
        if ($object.Name -notin $replaced) { '"' + $object.FullName + '"' }
    }
    $arguments = @('/NOLOGO', '/MACHINE:X64', '/SUBSYSTEM:CONSOLE', '/INCREMENTAL:NO',
        '/OUT:adapter_recovery_check.exe', 'adapter_recovery_check.obj', 'gpu_sprite_batch.obj', 'dx11_shroud_mask.obj', 'dx11_sprite_raster.obj') +
        $inputs + @('"' + "$build/Release/yr_modern_core.lib" + '"') + $dependencies.Libraries
    if (!$UseGameShaders) { $arguments += 'd3dcompiler.lib' }
    $response = Join-Path $out 'adapter_recovery_link.rsp'
    [IO.File]::WriteAllLines($response, $arguments, [Text.Encoding]::Unicode)
    & link.exe "@$response"
    if ($LASTEXITCODE) { throw 'Adapter recovery link failed.' }

    Invoke-X64RegressionFixture "$out/adapter_recovery_check.exe" $dependencies.RuntimeDirectory @('--cpu-display')
    if ($LASTEXITCODE) { throw "CPU startup fallback failed (exit $LASTEXITCODE)." }

    # D3D12 devices are per-process singletons for a given adapter. Each
    # removal gets its own process, separate from the original DX11 suite.
    $points = @('--remove-redraw', '--remove-present')
    if ($env:YR_X64_SEALED_FRAME -eq '1') { $points += '--remove-raster' }
    foreach ($preference in 'high-performance', 'power-saving') {
        foreach ($point in $points) {
            Invoke-X64RegressionFixture "$out/adapter_recovery_check.exe" $dependencies.RuntimeDirectory @($point, $preference)
            if ($LASTEXITCODE -eq 77) {
                Write-Host "SKIP $point $preference (local adapter or D3D11On12 device removal unavailable)"
                continue
            }
            if ($LASTEXITCODE) { throw "$point $preference failed (exit $LASTEXITCODE)." }
        }
    }

    # A single process must carry its published scene through every transition.
    Invoke-X64RegressionFixture "$out/adapter_recovery_check.exe" $dependencies.RuntimeDirectory @()
    if ($LASTEXITCODE -eq 77) { Write-Host 'SKIP dual-adapter recovery (distinct local DXGI preferences required)'; return }
    if ($LASTEXITCODE) { throw "Adapter recovery failed (exit $LASTEXITCODE)." }
} finally {
    Pop-Location
}
