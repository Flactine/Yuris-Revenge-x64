// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "rgb888_scene_test.h"
#include "../dx11_effect_line.h"
#include <algorithm>
#include <bit>
#include <cmath>
#include <vector>

namespace YR::Display::SceneProbe888 {

inline bool CheckBeams(ID3D11Device& device, ID3D11DeviceContext& ctx)
{
#define BEAM888_REQUIRE(x)                                                                                           \
    do {                                                                                                             \
        if (!(x)) {                                                                                                  \
            std::fprintf(stderr, "RGB888 beam line %d: %s\n", __LINE__, #x);                                         \
            return false;                                                                                            \
        }                                                                                                            \
    } while (false)
    CapturedTables tables;
    std::array<unsigned short, 256> shades{}, packedPalette{};
    std::array<BGRA8, 256> palette{};
    palette[1] = {0xff102808u};
    palette[2] = {0xff112909u};
    for (unsigned i = 0; i < palette.size(); ++i) packedPalette[i] = palette[i].Color().LegacyPixel<5, 6, 5>();
    const unsigned shade = tables.AddShades(shades), colors = tables.AddPalette(packedPalette, palette);
    Image pixels{}, alpha{}, expected{};
    pixels.fill((100u << 16) | Sample::BaseColor);
    alpha.fill(127);
    std::vector<SpriteRasterCommand> commands;
    std::vector<SpriteRasterRow> rows;
    // Checkerboard low bits distinguish both horizontal and vertical AA
    // receivers while all these authored colors still share one 565 value.
    std::vector<unsigned> bytes(Sample::Count / 4);
    for (unsigned i = 0; i < Sample::Count; ++i) {
        const unsigned index = ((i % Sample::Width + i / Sample::Width) & 1u) ? 2u : 1u;
        bytes[i / 4] |= index << ((i % 4) * 8);
    }
    for (unsigned y = 0; y < Sample::Height; ++y)
        rows.push_back({y * Sample::Width, Sample::Width, SpriteRasterRow::FlatDepth, 50, 0, 0, Sample::Width});
    commands.push_back(
        {0, 0, int(Sample::Width), int(Sample::Height), 0, shade, colors, 50, 0, SceneRasterMode::Terrain, 0});
    for (unsigned i = 0; i < Sample::Count; ++i)
        expected[i] = palette[(i % Sample::Width + i / Sample::Width) & 1u ? 2 : 1].word;
    const auto pos = [](unsigned x, unsigned y) { return y * Sample::Width + x; };
    const auto map = [&](unsigned before, const auto& channel) {
        unsigned color = 0xff000000u;
        for (unsigned shift : {0u, 8u, 16u})
            color |= unsigned(std::clamp(channel(int((before >> shift) & 255u), shift), 0, 255)) << shift;
        return color;
    };
    const auto line = [&](unsigned x, unsigned y, SceneRasterMode mode, unsigned tint, unsigned parameter, unsigned v,
                          int depth = 25, bool write = false) {
        // Four strict horizontal Bresenham steps. Descriptor stores d=dx=4,
        // dy=dz=0, first=0, past=4. No omitted endpoint is part of this tile.
        const unsigned first = unsigned(rows.size());
        rows.push_back({0, 0, parameter, 0, 4, 4, 0});
        commands.push_back({int(x), int(y), 4, 1, first, 4u << 16, 0, depth, tint, mode, unsigned(write)});
        for (unsigned i = 0; i < 4; ++i) alpha[pos(x + i, y)] = i == 0 ? v : i == 1 ? 64 : i == 2 ? 127 : 255;
    };
    const auto laser = [&](unsigned x, unsigned y, int depth) {
        const unsigned first = unsigned(rows.size());
        // Horizontal Q13 tangent; a three-row cross section owns core plus
        // both half-covered rim rows. End caps have full coverage at x=0..3.
        rows.push_back({0, 1, 0x030509, 8192, 0, 48, 0});
        commands.push_back({int(x), int(y), 4, 3, first, 1, 128, depth, 0x112b09, SceneRasterMode::Laser, 0});
        for (unsigned dy = 0; dy < 3; ++dy)
            for (unsigned i = 0; i < 4; ++i)
                alpha[pos(x + i, y + dy)] = i == 0 ? 0 : i == 1 ? 64 : i == 2 ? 127 : 255;
    };
    Dx11SpriteRaster raster; // Reused through every production shader check.
    const auto verify = [&](const char* stage) {
        const SpriteRasterInput input{Sample::Width, Sample::Height, pixels, alpha,
                                      commands,      rows,           bytes,  tables.Legacy()};
        Image baseline{}, compatible{}, high{};
        BEAM888_REQUIRE(Read(device, ctx, raster.Render(device, ctx, input), baseline));
        RasterFailure failure{};
        ColorOutput888 output{tables, tables.Colors().size_bytes() + sizeof(Image)};
        auto* view = raster.Render_Checked(device, ctx, input, failure, &output);
        if (!view || failure != RasterFailure::None || output.status != ColorStatus888::Ready) {
            std::fprintf(stderr, "beam %s failure=%u status=%u\n", stage, unsigned(failure), unsigned(output.status));
            return false;
        }
        BEAM888_REQUIRE(Read(device, ctx, view, compatible) && Equal(compatible, baseline, "beam original 565/Z"));
        BEAM888_REQUIRE(Read(device, ctx, output.view, high) && Equal(high, expected, stage));
        return true;
    };
    BEAM888_REQUIRE(verify("beam low-bit background"));

    laser(2, 1, 25);
    for (unsigned dy = 0; dy < 3; ++dy) {
        for (unsigned i = 0; i < 4; ++i) {
            const unsigned at = pos(2 + i, 1 + dy), v = (std::min)(127u, alpha[at]);
            const unsigned opacity = (128u * v * 256 + 16256) / 32512;
            const unsigned core = dy == 1 ? 256 : 0, coverage = dy == 1 ? 256 : 128;
            const unsigned weight = (coverage * opacity + 128) / 256, k = (core * opacity + 128) / 256;
            expected[at] = map(expected[at], [&](int old, unsigned shift) {
                const unsigned inner = (0x112b09u >> shift) & 255u, outer = (0x030509u >> shift) & 255u;
                return int((unsigned(old) * (256 - weight) + inner * k + outer * (weight - k) + 128) / 256);
            });
        }
    }
    laser(10, 1, 102); // Every row has Z >= 100: even the rim must stay untouched.
    BEAM888_REQUIRE(verify("laser RGB core/rim, shroud and blocked depth"));

    line(2, 5, SceneRasterMode::DepthGlowLine, 63, 0, 127, 25, true);
    for (unsigned i = 0; i < 4; ++i)
        expected[pos(2 + i, 5)] =
            map(expected[pos(2 + i, 5)], [](int old, unsigned) { return old + (old * 63 + 128) / 256; });
    line(2, 5, SceneRasterMode::DepthGlowLine, 63, 0, 127, 25); // Equal newly written depth rejects a repeated hit.
    line(10, 5, SceneRasterMode::DepthGlowLine, 63, 0, 127, 100);
    BEAM888_REQUIRE(verify("glow retains low bits and exact/equal Z"));

    constexpr unsigned ShadedInk = 0xfbef;
    line(2, 7, SceneRasterMode::DepthShadedLine, ShadedInk, 0, 0, 25, true);
    const auto zeroInk = RGB8::Expand565(ShadedInk);
    const unsigned ink = (unsigned(zeroInk.r) << 16) | (unsigned(zeroInk.g) << 8) | zeroInk.b;
    for (unsigned i = 1; i < 4; ++i) {
        const unsigned v = alpha[pos(2 + i, 7)];
        expected[pos(2 + i, 7)] = map(0, [&](int, unsigned shift) {
            const unsigned c = (ink >> shift) & 255u;
            return int(v == 127 ? c : (c * v + 64) / 128);
        });
    }
    line(10, 7, SceneRasterMode::DepthShadedLine, ShadedInk, 0, 127, 100);
    BEAM888_REQUIRE(verify("packed shaded ink uses beam zero-fill, alpha endpoints and saturation"));

    constexpr unsigned TrailInk = 0x132b0b, Fade = 149;
    line(2, 9, SceneRasterMode::TrailLine, TrailInk, Fade, 0);
    for (unsigned i = 1; i < 4; ++i) {
        const unsigned at = pos(2 + i, 9), v = alpha[at];
        expected[at] = map(expected[at], [&](int old, unsigned shift) {
            const unsigned inkChannel = (TrailInk >> shift) & 255u;
            return int(((unsigned(old) * (256 - Fade) + inkChannel * Fade) * v + 16384) / 32768);
        });
    }
    line(10, 9, SceneRasterMode::TrailLine, TrailInk, Fade, 127, 100);
    BEAM888_REQUIRE(verify("trail single rounding over high precision receiver"));

    line(2, 11, SceneRasterMode::RgbMultiplyingLine, (300u << 16) | 10u, 5, 127);
    for (unsigned i = 0; i < 4; ++i) {
        const auto at = pos(2 + i, 11);
        const auto rgb = BGRA8{expected[at]}.Color();
        const int r = rgb.r + (300 * 127 + 64) / 128, g = rgb.g + (10 * 127 + 64) / 128,
                  b = rgb.b + (5 * 127 + 64) / 128;
        const int full = int(r >= 255) + int(g >= 255) + int(b >= 255);
        const int excess = (std::max)(0, r - 255) + (std::max)(0, g - 255) + (std::max)(0, b - 255);
        const int spill = full == 1 ? excess / 2 : excess;
        expected[at] = map(0, [&](int, unsigned shift) { return (shift == 16 ? r : shift == 8 ? g : b) + spill; });
    }
    line(10, 11, SceneRasterMode::RgbMultiplyingLine, (300u << 16) | 10u, 5, 127, 100);
    BEAM888_REQUIRE(verify("RGB multiplication channel spill and row-first alpha"));

    line(2, 13, SceneRasterMode::TrailLine, 0xfffeff, 256, 255);
    for (unsigned i = 0; i < 4; ++i) {
        const unsigned v = alpha[pos(2 + i, 13)];
        expected[pos(2 + i, 13)] =
            map(0, [&](int, unsigned shift) { return int((((0xfffeffu >> shift) & 255u) * v + 64) / 128); });
    }
    BEAM888_REQUIRE(verify("trail full source, overbright saturation and repeated batch"));
    BEAM888_REQUIRE(verify("repeat all five beam modes"));

    Image aaDepth{};
    aaDepth.fill(100); // AA occupies previously untouched columns 20..29.
    const auto aaColor = [&](unsigned before, unsigned weight, unsigned mask, unsigned cov) {
        const int k = int(weight / 2); // Intensity 0.5, independently of shader mantissa decoding.
        const auto gradient = [](int index) {
            const int t = index - 128;
            return 128 + ((t * t * t) >> 14);
        };
        return map(before, [&](int old, unsigned shift) {
            const unsigned enabled = shift == 16 ? 8u : shift == 8 ? 4u : 2u;
            if (!(mask & enabled)) return old;
            const int ink = (0xe92b7du >> shift) & 255u;
            return (int(cov) * (ink * gradient(k) + old * gradient(256 - k)) + 16384) >> 15;
        });
    };
    const auto antialias = [&](unsigned left, unsigned top, unsigned dx, unsigned dy, int dz, unsigned depth,
                               unsigned mask, bool up = false) {
        const bool steep = dx <= dy;
        const unsigned d = (std::max)(dx, dy), first = unsigned(rows.size());
        const unsigned w = dx + 1 + unsigned(steep), h = dy + 1 + unsigned(!steep);
        rows.push_back({0, 0, 0, dz, int(d), dx, dy});
        commands.push_back({int(left), int(top), int(w), int(h), first, std::bit_cast<unsigned>(.5f),
                            mask | unsigned(up), int(depth), 0xe92b7d, SceneRasterMode::DepthAntialiasLine, 1});
        const unsigned absZ = unsigned(std::abs(dz));
        const bool doubled = !steep && absZ > d;
        const unsigned grad = 256 * (std::min)(dx, dy) / d;
        const unsigned count = doubled ? (d + 1) / 2 : d;
        // Visit each authored pair in order. The packed Z address advances
        // once even when shallow Z-major colors advance twice.
        for (unsigned i = 0; i < count; ++i) {
            const unsigned t = i * grad, minor = t ? (t - 1) / 256 : 0;
            const unsigned x = steep ? minor : i, y = steep ? i : minor;
            const unsigned row = up ? h - 1 - y : y;
            const unsigned offset = pos(left + x, top + row);
            const int delta = int((i * (std::min)(d, absZ) + (d - 1) / 2) / d);
            const auto z =
                static_cast<unsigned short>(int(depth) + (up ? int(y) : -int(y)) + (dz < 0 ? -delta : delta));
            if (z >= aaDepth[offset]) continue;
            const unsigned cov = alpha[offset];
            if (!cov) continue;
            const unsigned px = doubled ? 2 * i : x;
            const unsigned primary = pos(left + px, top + row);
            const unsigned neighbor = pos(left + px + unsigned(steep), top + row + (steep ? 0 : up ? -1 : 1));
            const unsigned a = expected[primary], b = expected[neighbor], weight = t - minor * 256;
            const unsigned ca = aaColor(steep ? a : b, 256 - weight, mask, cov);
            const unsigned cb = aaColor(steep ? b : a, weight, mask, cov);
            expected[primary] = ca;
            expected[neighbor] = cb;
            aaDepth[offset] = z;
        }
    };
    const auto untouchedPrimary = expected[pos(20, 2)], untouchedNeighbor = expected[pos(21, 2)];
    antialias(20, 1, 2, 4, 0, 25, 10); // Steep pair, R/B on and G off.
    BEAM888_REQUIRE(expected[pos(20, 2)] != untouchedPrimary && expected[pos(21, 2)] != untouchedNeighbor);
    BEAM888_REQUIRE((expected[pos(20, 2)] & 0xff00u) == (untouchedPrimary & 0xff00u) &&
                    (expected[pos(21, 2)] & 0xff00u) == (untouchedNeighbor & 0xff00u));
    antialias(26, 1, 2, 4, 0, 104, 14); // All samples blocked, including the second color.
    BEAM888_REQUIRE(verify("AA keeps both pixels, channel switches and blocked Z"));
    antialias(26, 6, 2, 4, -2, 25, 12, true); // Upward R/G pair leaves authored blue intact.
    BEAM888_REQUIRE(verify("upward AA pairs and channel preservation"));
    antialias(20, 9, 6, 2, 8, 25, 14); // Z-major colors/Z addresses intentionally interleave.
    antialias(20, 9, 6, 2, 8, 25, 14); // Equal Z at every tested address must reject the repeat.
    BEAM888_REQUIRE(verify("AA shallow Z-major ordering and repeated equal-Z rejection"));
    std::puts("PASS production RGB888 beams and paired AA: low-bit receiver, alpha, channels, spill, Z-major "
              "ordering and original packed compatibility");
    return true;
#undef BEAM888_REQUIRE
}
} // namespace YR::Display::SceneProbe888
