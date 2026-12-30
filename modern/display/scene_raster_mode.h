// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Shared by the CPU capture plan, replay and DX11 raster. Values match the shaders.
namespace YR::Display {
enum class SceneRasterMode : unsigned {
    LitSprite = 0,
    ShadowSprite = 1,
    Terrain = 2,
    TerrainDepth = 3,
    Spotlight = 4,
    Voxel = 5,
    TerrainExtra = 6,
    TerrainExtraDepth = 7,
    Blend25 = 8,
    Blend50 = 9,
    Blend75 = 10,
    Spark = 11, // One RGB888 point in tint, read-only scene depth.
    GlyphMask = 12, // MSB-first text mask with RGB565 ink in tint.
    IndexedSprite = 13, // Raw 8-bit indices, zero transparent, lit and depth-tested.
    Solid = 14, // RGB565 rectangle or point; all rows share one empty descriptor.
    Warp25 = 15,
    Warp50 = 16,
    Warp75 = 17,
    Warp25Unlit = 18,
    Warp50Unlit = 19,
    Warp75Unlit = 20,
    Laser = 0x308,
    PingPongGradient = 0x307,
    RgbMultiplyingLine = 0x306,
    TrailLine = 0x305,
    DepthAntialiasLine = 0x304,
    DepthShadedLine = 0x303,
    DepthGlowLine = 0x302,
    MidpointEllipse = 0x301, // One clipped quadrant block. Relative center in baseZ/shadeOffset.
    ParametricLine = 0x300, // Ordinary XSurface lines share the integer slope and dash representation.
    MaskedLine = 21, // RGB565 line gated by zero/nonzero scene alpha, no Z test or write.
    HudImage = 22, // Direct RGB565 rows. Tint 1 skips zero pixels (observer art).
    HudShade = 23, // Owner-draw black backdrop. Tint = 255 - alpha, one empty row.
    GlyphAlpha = 24, // 8-bit grayscale coverage, RGB565 ink in tint.
    ExtensionArgb = 25, // Copied straight-alpha 0xAARRGGBB rows. No depth or palette.
    Wave = 0x400, // Ordered scene samples, read-only depth.
    Ripple = 0x401, // Mirrored ion-blast displacement mask.
    Chrono = 0x402, // Rotation samples a frozen scene, never the prior transition frame.
    Radar = 0x403, // Retained terrain and visibility/house data, no scene depth access.
    RadarAlarm = 0x404, // One clipped gradient edge, endpoints in shadeOffset/paletteOffset.
    WhiteBlend = 0x405, // In-place channel-wise fade toward white.
    WaterWake = 0x406, // Local water slope only. No color, depth or sprite rows.
    LocalLight = 0x407, // Binned point or segment. No rows, palette or Z writes.
};

constexpr bool Is_Transition(SceneRasterMode mode)
{
    return mode == SceneRasterMode::Chrono || mode == SceneRasterMode::WhiteBlend;
}

constexpr bool Is_Blend(SceneRasterMode mode)
{
    return mode >= SceneRasterMode::Blend25 && mode <= SceneRasterMode::Blend75;
}

constexpr bool Is_Warp(SceneRasterMode mode)
{
    return mode >= SceneRasterMode::Warp25 && mode <= SceneRasterMode::Warp75Unlit;
}

constexpr bool Is_Unlit_Warp(SceneRasterMode mode)
{
    return mode >= SceneRasterMode::Warp25Unlit && mode <= SceneRasterMode::Warp75Unlit;
}

constexpr bool Is_Terrain_Extra(SceneRasterMode mode)
{
    return mode == SceneRasterMode::TerrainExtra || mode == SceneRasterMode::TerrainExtraDepth;
}

constexpr bool Has_Terrain_Depth(SceneRasterMode mode)
{
    return mode == SceneRasterMode::TerrainDepth || mode == SceneRasterMode::TerrainExtraDepth;
}

constexpr bool Is_Terrain(SceneRasterMode mode)
{
    return mode == SceneRasterMode::Terrain || mode == SceneRasterMode::TerrainDepth || Is_Terrain_Extra(mode);
}

} // namespace YR::Display
