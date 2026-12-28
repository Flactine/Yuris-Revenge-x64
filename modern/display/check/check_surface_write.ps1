# SPDX-License-Identifier: GPL-3.0-or-later
# Use an x64 developer shell and a matching Release DX11 build.
param(
    [Parameter(Mandatory)][string]$BuildDirectory,
    [Parameter(Mandatory)][string]$OutputDirectory,
    [switch]$UseGameShaders,
    [ValidateSet('surface_write_check', 'alpha_surface_check', 'menu_scene_check', 'present_queue_check')][string]$Fixture = 'surface_write_check'
)

$ErrorActionPreference = 'Stop'
$build = (Resolve-Path -LiteralPath $BuildDirectory).Path
$repo = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '../../..')).Path
$out = (New-Item -ItemType Directory -Force -Path $OutputDirectory).FullName
. (Join-Path $repo 'modern/game/x64_regression_dependencies.ps1')
$dependencies = Get-X64RegressionDependencies $build
$flags = @('/nologo', '/c', '/std:c++20', '/O2', '/EHsc', '/MD', '/DNDEBUG', '/DWIN32',
    '/DYR_MODERN_BUILD', '/DYR_X64_DX11', '/DNO_BLOWFISH_DLL', '/D_CRT_SECURE_NO_WARNINGS',
    '/D_CRT_NONSTDC_NO_WARNINGS', '/Zc:strictStrings-',
    "/I$build/legacy-headers", "/I$build/legacy-headers/vqalib", "/I$repo/modern")
Push-Location -LiteralPath $out
try {
    # Keep fault hooks confined to the fixture that owns them.
    $sources = @("$PSScriptRoot/$Fixture.cpp")
    $exclude = @()
    if ($Fixture -eq 'present_queue_check' -or $UseGameShaders) {
        $flags += '/DYR_PRECOMPILED_RASTER'
    }
    if ($Fixture -eq 'present_queue_check') {
        $exclude = 'game_display.obj', 'dx11_presenter.obj'
    } else {
        $sources += "$repo/modern/game/gpu_sprite_batch.cpp", "$repo/src/xsurface.cpp", "$repo/src/dsurface.cpp",
            "$repo/src/abuffer.cpp", "$repo/src/blit.cpp", "$repo/modern/display/dx11_sprite_raster.cpp"
    }
    if ($Fixture -eq 'menu_scene_check') {
        $sources += "$repo/src/gscreen.cpp"
        $exclude += 'game_display.obj'
    }
    if ($Fixture -eq 'alpha_surface_check') {
        $flags += '/DYR_SPRITE_OFFSCREEN_CHECK'
    } elseif ($Fixture -eq 'surface_write_check') {
        $flags += '/DYR_DX11_PUBLICATION_CHECK'
    }
    & cl.exe @flags @sources
    if ($LASTEXITCODE) { throw 'Surface write compilation failed.' }
    $local = $sources | ForEach-Object { [IO.Path]::GetFileNameWithoutExtension($_) + '.obj' }
    $inputs = foreach ($object in Get-X64GameObjects $build) {
        if ($object.Name -notin $exclude -and $object.Name -notin $local) { '"' + $object.FullName + '"' }
    }
    $argsList = @('/NOLOGO', '/MACHINE:X64', '/SUBSYSTEM:CONSOLE', '/INCREMENTAL:NO',
        "/OUT:$Fixture.exe") + $local + $inputs +
        @('"' + "$build/Release/yr_modern_core.lib" + '"') + $dependencies.Libraries
    # Source-shader fixtures compile their own HLSL. Shipping binaries and
    # checks using the embedded raster bytecode do not import D3DCompile.
    if (!$UseGameShaders -and $Fixture -ne 'present_queue_check') { $argsList += 'd3dcompiler.lib' }
    [IO.File]::WriteAllLines("$out/surface_write.rsp", $argsList, [Text.Encoding]::Unicode)
    & link.exe '@surface_write.rsp'
    if ($LASTEXITCODE) { throw 'Surface write link failed.' }
    $devices = 'hardware', 'warp'
    if ($Fixture -eq 'present_queue_check') { $devices += 'power-saving' }
    foreach ($device in $devices) {
        Invoke-X64RegressionFixture "$out/$Fixture.exe" $dependencies.RuntimeDirectory @($device)
        if ($LASTEXITCODE) { throw "Surface write failed on $device (exit $LASTEXITCODE)." }
    }
} finally {
    Pop-Location
}
