// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "rgb888_scene_test.h"
#include "../dx11_scene_effects.h"
#include <algorithm>
#include <vector>

namespace YR::Display::SceneProbe888 {

inline bool CheckWarp(ID3D11Device& device, ID3D11DeviceContext& ctx)
{
#define WARP888_REQUIRE(x)                                                                                           \
    do {                                                                                                             \
        if (!(x)) {                                                                                                  \
            std::fprintf(stderr, "RGB888 warp line %d: %s\n", __LINE__, #x);                                         \
            return false;                                                                                            \
        }                                                                                                            \
    } while (false)

    CapturedTables tables;
    std::array<unsigned short, 256> shades{};
    for (unsigned i = 128; i < 256; ++i) shades[i] = 256;
    std::array<unsigned short, 512> ground{}, sprite{};
    std::array<BGRA8, 512> world{}, art{};
    constexpr std::array darkColors{0xff102808u, 0xff112909u, 0xff122a0au, 0xff132b0bu};
    for (unsigned row = 0; row < 2; ++row) {
        for (unsigned i = 0; i < 256; ++i) {
            world[row * 256 + i] = {i >= 1 && i <= 4 ? darkColors[i - 1] : 0xff000000u};
            art[row * 256 + i] = {i == 4 ? (row ? 0xff39215fu : 0xff7b35a1u) : 0xff000000u};
            ground[row * 256 + i] = world[row * 256 + i].Color().LegacyPixel<5, 6, 5>();
            sprite[row * 256 + i] = art[row * 256 + i].Color().LegacyPixel<5, 6, 5>();
        }
    }
    const unsigned shade = tables.AddShades(shades);
    const unsigned worldPalette = tables.AddPalette(ground, world);
    const unsigned spritePalette = tables.AddPalette(sprite, art);
    Image pixels{}, alpha{}, expected{};
    pixels.fill((100u << 16) | Sample::BaseColor);
    alpha.fill(128); // Lit warp uses row one; Unlit must still use row zero.
    std::vector<SpriteRasterCommand> commands;
    std::vector<SpriteRasterRow> rows;
    std::vector<unsigned> bytes;
    unsigned byteCount{};
    const auto put = [&](unsigned value) {
        const unsigned offset = byteCount++;
        if (offset / 4 == bytes.size()) bytes.push_back(0);
        bytes[offset / 4] |= (value & 255u) << ((offset % 4) * 8);
        return offset;
    };
    const auto blob = [&](const void* data, std::size_t size) {
        while (byteCount % 4) put(0);
        const unsigned start = byteCount;
        const auto* raw = static_cast<const unsigned char*>(data);
        for (std::size_t i = 0; i < size; ++i) put(raw[i]);
        return start;
    };
    const auto pos = [](unsigned x, unsigned y) { return y * Sample::Width + x; };
    const auto mix = [](unsigned source, unsigned background, unsigned n) {
        unsigned result = 0xff000000u;
        for (unsigned shift : {0u, 8u, 16u})
            result |=
                (((((source >> shift) & 255u) * (4 - n) + ((background >> shift) & 255u) * n + 2) / 4) << shift);
        return result;
    };

    // The same 565 word deliberately represents all four world colors. The
    // spatial pattern makes a bad displacement visible only in RGB888.
    for (unsigned y = 0; y < Sample::Height; ++y) {
        const unsigned offset = byteCount;
        for (unsigned x = 0; x < Sample::Width; ++x) {
            const unsigned index = 1 + (x + y) % 4;
            put(index);
            expected[pos(x, y)] = world[index].word;
        }
        rows.push_back({offset, Sample::Width, SpriteRasterRow::FlatDepth, 50, 0, 0, Sample::Width});
    }
    commands.push_back(
        {0, 0, int(Sample::Width), int(Sample::Height), 0, shade, worldPalette, 50, 0, SceneRasterMode::Terrain, 0});
    WARP888_REQUIRE(ground[1] == ground[2] && ground[2] == ground[3] && ground[3] == ground[4]);

    unsigned snapshotPixels{};
    for (unsigned n = 1; n <= 3; ++n) {
        for (bool unlit : {false, true}) {
            const unsigned x = 2, y = unlit ? 5 + n : 1 + n;
            const unsigned offset = byteCount;
            for (unsigned value : {4u, 0u, 1u, 4u, 4u, 4u}) put(value);
            const unsigned first = unsigned(rows.size());
            // firstColumn is the warp read phase, not a ZShape crop.
            rows.push_back({offset, 6, SpriteRasterRow::FlatDepth, 20, 0, 2, 0});
            const auto mode =
                SceneRasterMode(unsigned(unlit ? SceneRasterMode::Warp25Unlit : SceneRasterMode::Warp25) + n - 1);
            commands.push_back({int(x), int(y), 5, 1, first, unlit ? SpriteRasterCommand::NoShade : shade,
                                spritePalette, 20, n == 2 ? 0x7befu : 0x39e7u, mode, 0});
            snapshotPixels = (std::max)(snapshotPixels, 5u);
            // One lit and one unlit equal-Z sample are rejected.
            pixels[pos(x + 3, y)] = (20u << 16) | Sample::BaseColor;
            const auto before = expected;
            for (unsigned col : {0u, 2u, 3u, 4u}) {
                if (col == 3) continue;
                expected[pos(x + col, y)] = mix(art[(unlit ? 0 : 256) + 4].word, before[pos(x + col + 2, y)], n);
            }
        }
    }

    Dx11SpriteRaster raster;
    Image baseline{}, actual{};
    const auto verify = [&](const char* stage, bool shortBudget = false) {
        const SpriteRasterInput input{Sample::Width, Sample::Height, pixels, alpha,
                                      commands,      rows,           bytes,  tables.Legacy()};
        WARP888_REQUIRE(Read(device, ctx, raster.Render(device, ctx, input), baseline));
        for (unsigned i = 0; i < Sample::Count; ++i) WARP888_REQUIRE((baseline[i] >> 16) == (pixels[i] >> 16));
        RasterFailure failure{};
        const std::size_t required = tables.Colors().size_bytes() + sizeof(Image) + 4 * snapshotPixels;
        ColorOutput888 output{tables, required - unsigned(shortBudget)};
        auto* view = raster.Render_Checked(device, ctx, input, failure, &output);
        const auto wanted = shortBudget ? ColorStatus888::Budget : ColorStatus888::Ready;
        if (!view || failure != RasterFailure::None || output.status != wanted) {
            std::fprintf(stderr, "warp %s failure=%u status=%u expected=%u budget=%zu\n", stage, unsigned(failure),
                         unsigned(output.status), unsigned(wanted), output.byteBudget);
            return false;
        }
        WARP888_REQUIRE(Read(device, ctx, view, actual) && Equal(actual, baseline, "warp original 565/Z"));
        if (shortBudget)
            WARP888_REQUIRE(!output.view && output.uploadedBytes == 0);
        else
            WARP888_REQUIRE(Read(device, ctx, output.view, actual) && Equal(actual, expected, stage));
        return true;
    };
    WARP888_REQUIRE(verify("non-ordered warp 25/50/75 lit/unlit, phase, holes and Z"));

    // Radial event wave, with neutral color coefficients and constant sine=2:
    // the authored result is exactly one-pixel displacement, including clamp.
    WaveParameters wave{0, 0, 1, 0, {}, {}, -1};
    const unsigned waveData = blob(&wave, sizeof(wave));
    std::array<short, WaveRadii> sine;
    sine.fill(2);
    // WaveParameters has word size, so this append remains adjacent/aligned.
    blob(sine.data(), sizeof(sine));
    const unsigned waveRows = unsigned(rows.size());
    for (unsigned y = 0; y < 4; ++y)
        rows.push_back({0, 0, SpriteRasterRow::FlatDepth, 0, 0, y == 3 ? 0u : 1u, y == 3 ? 7u : 5u});
    commands.push_back({12, 2, 7, 4, waveRows, waveData, 0, 60, 0, SceneRasterMode::Wave, 0});
    snapshotPixels = 7 * 4;
    pixels[pos(13, 2)] = (60u << 16) | Sample::BaseColor;
    const auto beforeWave = expected;
    for (unsigned y = 0; y < 4; ++y) {
        const unsigned first = y == 3 ? 0 : 1, end = y == 3 ? 7 : 6;
        for (unsigned x = first; x < end; ++x) {
            if ((pixels[pos(12 + x, 2 + y)] >> 16) <= 60 - y) continue;
            expected[pos(12 + x, 2 + y)] = beforeWave[pos(12 + (std::min)(x + 1, 6u), 2 + y)];
        }
    }
    WARP888_REQUIRE(verify("event Wave neutral displacement, clipping, clamp and equal Z"));

    // Mirrored ion-blast mask. The depth address intentionally starts at
    // command X, whereas the written region starts at firstColumn=1.
    std::array<std::uint8_t, 64> mask{};
    mask[0] = 4;
    mask[1] = 15;
    mask[2] = 34; // +2, +4, +6 (last rejected by bounds).
    mask[8] = 4;
    mask[2 * 8 + 3] = 4;
    const unsigned rippleData = blob(mask.data(), mask.size());
    const unsigned rippleRow = unsigned(rows.size());
    rows.push_back({0, 0, SpriteRasterRow::FlatDepth, 0, 3, 1, 5});
    commands.push_back(
        {12, 9, 6, 5, rippleRow, rippleData, (8u << 16) | 8u, 40, (128u << 16) | 256u, SceneRasterMode::Ripple, 0});
    snapshotPixels = 6 * 5;
    pixels[pos(12, 9)] = (40u << 16) | Sample::BaseColor;
    const auto beforeRipple = expected;
    for (unsigned y = 0; y < 3; ++y) {
        for (unsigned col = 0; col < 5; ++col) {
            const auto key = mask[y * 8 + col];
            const unsigned delta = key == 4 ? 2 : key == 15 ? 4 : key == 34 ? 6 : 0;
            if (!delta || y + delta >= 5 || (pixels[pos(12 + col, 9 + y)] >> 16) <= 40 - y) continue;
            expected[pos(13 + col, 9 + y)] = beforeRipple[pos(13 + col, 9 + y + delta)];
        }
    }
    WARP888_REQUIRE(verify("event Ripple future-row sampling, mask, clipping and logical depth"));
    WARP888_REQUIRE(verify("snapshot budget one byte short after ready", true));
    WARP888_REQUIRE(verify("snapshot budget recovery and complete repeat"));
    std::puts("PASS RGB888 non-ordered Warp25/50/75 lit/unlit, Wave/Ripple event snapshots, low bits, "
              "holes/Z and exact snapshot-budget fallback");
    return true;
#undef WARP888_REQUIRE
}

} // namespace YR::Display::SceneProbe888
