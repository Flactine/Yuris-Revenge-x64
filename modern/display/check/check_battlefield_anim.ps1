# SPDX-License-Identifier: GPL-3.0-or-later
# Run from an x64 Visual Studio developer shell with a Release game build of this baseline.
param(
    [Parameter(Mandatory)][string]$BuildDirectory,
    [Parameter(Mandatory)][string]$OutputDirectory,
    # An object snapshot can use link metadata from an equivalent x64 configuration.
    [string]$LinkMetadataDirectory = $BuildDirectory,
    # Require the bytecode object from a matching Release build instead of compiling HLSL per device.
    [switch]$UseGameShaders,
    [ValidateSet('battlefield_anim_check', 'terrain_sprite_check', 'game_cursor_check', 'airborne_sprite_check',
        'overlay_sprite_check', 'glyph_mask_check', 'indexed_sprite_check', 'fogged_sprite_check',
        'large_map_check', 'game_shroud_check', 'primitive_line_check', 'rgb888_palette_check', 'dx11_scene_planes_check')]
    [string]$Fixture = 'battlefield_anim_check',
    [switch]$WorldFrameOnly,
    [switch]$ScaledShapeOnly,
    [switch]$ActorEffectsOnly
)

$ErrorActionPreference = 'Stop'
if ($ScaledShapeOnly -or $ActorEffectsOnly) {
    if ($Fixture -ne 'battlefield_anim_check' -or $WorldFrameOnly -or ($ScaledShapeOnly -and $ActorEffectsOnly)) {
        throw 'Choose a single targeted check for battlefield_anim_check.'
    }
    $UseGameShaders = $true
}
if ($WorldFrameOnly -and $Fixture -ne 'dx11_scene_planes_check') {
    throw '-WorldFrameOnly requires the game-linked dx11_scene_planes_check fixture.'
}
$build = (Resolve-Path -LiteralPath $BuildDirectory).Path
$repo = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '../../..')).Path
$output = (New-Item -ItemType Directory -Force -Path $OutputDirectory).FullName
if (!(Test-Path -LiteralPath "$build/modern/game/Release/gamemd_x64.exe")) {
    throw 'Supply a linked Release x64 game build.'
}

$flags = @('/nologo', '/c', '/std:c++20', '/O2', '/EHsc', '/MD', '/DNDEBUG', '/DWIN32',
    '/DYR_MODERN_BUILD', '/DYR_X64_DX11', '/DNO_BLOWFISH_DLL', '/D_CRT_SECURE_NO_WARNINGS',
    '/D_CRT_NONSTDC_NO_WARNINGS', '/Zc:strictStrings-',
    "/I$output", "/I$build/legacy-headers", "/I$build/legacy-headers/vqalib", "/I$repo/modern")
if ($UseGameShaders) { $flags += '/DYR_PRECOMPILED_RASTER' }
# A donor build may predate the x64 palette accessors.
Copy-Item -LiteralPath "$repo/include/rlerle.h" -Destination "$output/rlerle.h"
$fixtureObject = Join-Path $output "$Fixture.obj"
$tactical = Join-Path $output 'tactical.obj'
$blit = Join-Path $output 'blit.obj'
$replaced = @('tactical.obj', 'blit.obj')
$extra = @()
# Always replace the donor queue with one separately compiled production object.
$updated = @('modern/game/gpu_sprite_batch', 'modern/display/dx11_sprite_raster')
if ($Fixture -eq 'rgb888_palette_check') {
    # Diagnostic layout shaders run offscreen only, never in the game image.
    $updated += 'modern/display/check/rgb888_layout_probe'
}
if ($Fixture -in 'indexed_sprite_check', 'rgb888_palette_check') { $flags += '/DYR_SPRITE_OFFSCREEN_CHECK' }
if ($Fixture -eq 'battlefield_anim_check') {
    $updated += 'src/building'
}
if ($Fixture -eq 'dx11_scene_planes_check') {
    $updated += 'modern/game/gpu_shroud', 'modern/display/dx11_presenter'
}
if ($Fixture -eq 'game_shroud_check') {
    # The offscreen build measures bytes uploaded to the actual mask atlas.
    $flags += '/DYR_DX11_SHROUD_CHECK'
    $updated += 'modern/game/gpu_shroud', 'modern/display/dx11_shroud_mask'
}
& cl.exe @flags "/Fo$fixtureObject" (Join-Path $PSScriptRoot "$Fixture.cpp")
if ($LASTEXITCODE) { throw "$Fixture compilation failed." }
if ($ScaledShapeOnly -or $ActorEffectsOnly) {
    # Focused draw check uses the matching Release objects, including draw.obj.
    $updated = @()
    $replaced = @()
} else {
    & cl.exe @flags "/Fo$tactical" "$repo/src/tactical.cpp"
    if ($LASTEXITCODE) { throw 'Production tactical compilation failed.' }
    & cl.exe @flags "/Fo$blit" "$repo/src/blit.cpp"
    if ($LASTEXITCODE) { throw 'Production blit compilation failed.' }
    $extra += @('"' + $tactical + '"', '"' + $blit + '"')
}

if ($Fixture -eq 'primitive_line_check') {
    $updated += 'src/dsurface', 'src/xsurface', 'modern/display/dx11_presenter',
        'modern/display/dx11_frame_renderer', 'modern/display/game_display'
}
foreach ($source in $updated) {
    $name = [IO.Path]::GetFileName($source) + '.obj'
    $object = Join-Path $output $name
    $sourceFlags = $flags
    if ($Fixture -eq 'dx11_scene_planes_check' -and $source -eq 'modern/game/gpu_sprite_batch') {
        # The fixture owns the fault switch. Keep the queue on the game code path.
        $sourceFlags += '/DYR_DX11_REPLAY_CHECK'
    } elseif ($Fixture -eq 'dx11_scene_planes_check' -and $source -eq 'modern/display/dx11_sprite_raster') {
        # Only the raster object needs standalone upload and allocation hooks.
        $sourceFlags = ($flags -ne '/DYR_MODERN_BUILD') + @('/DWIN32_LEAN_AND_MEAN', '/DNOMINMAX')
    }
    & cl.exe @sourceFlags "/Fo$object" "$repo/$source.cpp"
    if ($LASTEXITCODE) { throw "$source compilation failed." }
    $replaced += $name
    $extra += '"' + $object + '"'
}

# Link each local object once, excluding its counterpart from the donor build.
. (Join-Path $repo 'modern/game/x64_regression_dependencies.ps1')
$objects = Get-X64GameObjects $build
$inputs = foreach ($object in $objects) {
    if ($object.Name -notin $replaced) {
        '"' + $object.FullName + '"'
    }
}
$dependencies = Get-X64RegressionDependencies (Resolve-Path -LiteralPath $LinkMetadataDirectory).Path
$exe = Join-Path $output "$Fixture.exe"
$response = Join-Path $output 'link.rsp'
$arguments = @('/NOLOGO', '/MACHINE:X64', '/SUBSYSTEM:CONSOLE', '/INCREMENTAL:NO',
    ('/OUT:"' + $exe + '"'), ('"' + $fixtureObject + '"')) +
    $extra + $inputs + @('"' + "$build/Release/yr_modern_core.lib" + '"') + $dependencies.Libraries
# Source-shader fixtures call D3DCompile. The precompiled game no longer imports it.
if (!$UseGameShaders -or $Fixture -eq 'rgb888_palette_check') { $arguments += 'd3dcompiler.lib' }
[IO.File]::WriteAllLines($response, $arguments, [Text.Encoding]::Unicode)
& link.exe "@$response"
if ($LASTEXITCODE) { throw "$Fixture link failed." }
$cases = if ($Fixture -eq 'large_map_check') { '400', '600', '200', '256' } else { 'warp', 'hardware' }
foreach ($device in $cases) {
    if ($Fixture -eq 'dx11_scene_planes_check') { Write-Host "Running game scene publication on $device" }
    $options = @($device)
    if ($WorldFrameOnly) { $options += '--world-frame' }
    if ($ScaledShapeOnly) { $options += '--scaled-shape' }
    if ($ActorEffectsOnly) { $options += '--actor-effects' }
    Invoke-X64RegressionFixture $exe $dependencies.RuntimeDirectory $options
    if ($device -eq 'hardware' -and $LASTEXITCODE -eq 77) { continue }
    if ($LASTEXITCODE) { throw "$Fixture failed on $device (exit $LASTEXITCODE)." }
}
