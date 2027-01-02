# SPDX-License-Identifier: GPL-3.0-or-later
# Use an x64 developer shell and a matching Release DX11 build.
param(
    [Parameter(Mandatory)][string]$BuildDirectory,
    [Parameter(Mandatory)][string]$OutputDirectory,
    [switch]$UseGameShaders,
    [switch]$TransitionsOnly,
    [switch]$ObserverViewOnly,
    [switch]$CrossTickOnly,
    [switch]$ViewportOnly,
    [switch]$SamplesOnly,
    [ValidateSet('surface_write_check', 'alpha_surface_check', 'menu_scene_check', 'present_queue_check')][string]$Fixture = 'surface_write_check'
)

$ErrorActionPreference = 'Stop'
if ($SamplesOnly) {
    if ($Fixture -ne 'present_queue_check' -or $TransitionsOnly -or $ObserverViewOnly -or $CrossTickOnly -or $ViewportOnly) {
        throw '-SamplesOnly requires present_queue_check and cannot be combined with another selection.'
    }
    $UseGameShaders = $true
}
if ($ViewportOnly) {
    if ($Fixture -ne 'present_queue_check' -or $TransitionsOnly -or $ObserverViewOnly -or $CrossTickOnly) {
        throw '-ViewportOnly requires present_queue_check and cannot be combined with another selection.'
    }
    $UseGameShaders = $true
}
if ($CrossTickOnly) {
    if ($Fixture -ne 'present_queue_check' -or $TransitionsOnly -or $ObserverViewOnly) {
        throw '-CrossTickOnly requires present_queue_check and cannot be combined with another selection.'
    }
    $UseGameShaders = $true
}
if ($ObserverViewOnly) {
    if ($Fixture -ne 'present_queue_check') { throw '-ObserverViewOnly requires present_queue_check.' }
    $TransitionsOnly = $true
}
if ($TransitionsOnly -and $Fixture -notin 'present_queue_check', 'menu_scene_check') {
    throw '-TransitionsOnly requires the presentation or menu fixture.'
}
if ($TransitionsOnly) { $UseGameShaders = $true }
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
        if ($SamplesOnly) {
            $flags += '/DYR_CHECK_SAMPLES'
            $sources += "$PSScriptRoot/render_sample_tick.cpp"
            $exclude += 'mainloop.obj'
        }
        if ($CrossTickOnly) {
            & cl.exe /nologo /LD /std:c++20 /O2 /MD /EHsc "/I$repo/modern" "$PSScriptRoot/frame_observer_probe.cpp" /Fe:frame_observer_probe.dll /link /INCREMENTAL:NO
            if ($LASTEXITCODE) { throw 'Frame observer DLL compilation failed.' }
            $flags += '/DYR_CHECK_CROSS_TICK'
            $sources += "$PSScriptRoot/battle_tick_check.cpp"
            $exclude += 'mainloop.obj'
        }
        if ($ViewportOnly) {
            $flags += '/DYR_CHECK_VIEWPORT'
            $sources += "$PSScriptRoot/viewport_camera_check.cpp"
            $exclude += 'battlefield_camera.obj'
        }
        if ($ObserverViewOnly) {
            $flags += '/DYR_CHECK_OBSERVER_VIEW'
            $sources += "$PSScriptRoot/observer_view_check.cpp"
            $exclude += 'extension_ui.obj'
        }
    } elseif (!$TransitionsOnly) {
        $sources += "$repo/modern/game/gpu_sprite_batch.cpp", "$repo/src/xsurface.cpp", "$repo/src/dsurface.cpp",
            "$repo/src/abuffer.cpp", "$repo/src/blit.cpp", "$repo/modern/display/dx11_sprite_raster.cpp"
    }
    if ($Fixture -eq 'menu_scene_check') {
        # Transition checks link the matching Release producer, window
        # surfaces and actual shipping shaders. Only the test entry differs.
        if (!$TransitionsOnly) { $sources += "$repo/src/gscreen.cpp" }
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
    if ($Fixture -eq 'present_queue_check' -and !$TransitionsOnly -and !$CrossTickOnly -and !$ViewportOnly -and !$SamplesOnly) { $devices += 'power-saving' }
    if ($ViewportOnly) {
        # Only this isolated process creates a disposable D3D11-on-12 device.
        Invoke-X64RegressionFixture "$out/$Fixture.exe" $dependencies.RuntimeDirectory @('hardware', '--viewport-device')
        if ($LASTEXITCODE -eq 77) { Write-Warning '11-on-12 unavailable. Running both DX11 viewport checks.' }
        elseif ($LASTEXITCODE) { throw "Viewport device handoff failed (exit $LASTEXITCODE)." }
    }
    foreach ($device in $devices) {
        $options = @($device)
        if ($SamplesOnly) { $options += '--samples' }
        if ($ViewportOnly) { $options += '--viewport' }
        if ($CrossTickOnly) { $options += '--cross-tick' }
        if ($TransitionsOnly -and $Fixture -eq 'present_queue_check') { $options += '--transitions' }
        Invoke-X64RegressionFixture "$out/$Fixture.exe" $dependencies.RuntimeDirectory $options
        if ($LASTEXITCODE) { throw "Surface write failed on $device (exit $LASTEXITCODE)." }
    }
} finally {
    Pop-Location
}
