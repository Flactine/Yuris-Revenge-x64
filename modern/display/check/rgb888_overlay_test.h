// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "rgb888_scene_test.h"
#include "../dx11_radar.h"
#include <bit>
#include <vector>

namespace YR::Display::SceneProbe888 {

// Native HUD commands over a deliberately non-565 world. Expected arithmetic
// is independent of the high shader; the unchanged production raster supplies
// the packed 565/Z reference. All scans are bounded standalone fixture work.
inline bool CheckOverlays(ID3D11Device& device, ID3D11DeviceContext& ctx)
{
#define OVERLAY888_REQUIRE(x)                                                                                        \
    do {                                                                                                             \
        if (!(x)) {                                                                                                  \
            std::fprintf(stderr, "RGB888 overlay line %d: %s\n", __LINE__, #x);                                      \
            return false;                                                                                            \
        }                                                                                                            \
    } while (false)

    CapturedTables tables;
    std::array<unsigned short, 256> shades{}, packed{};
    std::array<BGRA8, 256> palette{};
    palette.fill(BGRA8::Pack({0, 0, 0}));
    palette[1] = {0xff102808};
    palette[2] = {0xff112909}; // Same 565 word, different retained low bits.
    palette[3] = {0xffed237b};
    palette[4] = {0xff31425f};
    for (unsigned i = 0; i < palette.size(); ++i) packed[i] = palette[i].Color().LegacyPixel<5, 6, 5>();
    const auto shadeOffset = tables.AddShades(shades);
    const auto paletteOffset = tables.AddPalette(packed, palette);
    Image pixels{}, alpha{}, expected{};
    pixels.fill((100u << 16) | Sample::BaseColor);
    alpha.fill(127);
    std::vector<SpriteRasterCommand> commands;
    std::vector<SpriteRasterRow> rows;
    std::vector<unsigned> bytes;
    unsigned byteCount = 0;
    const auto append = [&](std::initializer_list<unsigned> values) {
        const unsigned start = byteCount;
        for (unsigned value : values) {
            if (byteCount / 4 == bytes.size()) bytes.push_back(0);
            bytes[byteCount / 4] |= (value & 255u) << ((byteCount % 4) * 8);
            ++byteCount;
        }
        return start;
    };
    const auto byte = [&](unsigned value) { return append({value}); };
    const auto pos = [](unsigned x, unsigned y) { return y * Sample::Width + x; };
    const auto display = [](unsigned color) {
        return BGRA8::Pack(RGB8::Display565(static_cast<unsigned short>(color))).word;
    };
    const auto blend = [](unsigned foreground, unsigned background, unsigned weight, unsigned divisor) {
        unsigned result = 0xff000000u;
        for (unsigned shift : {0u, 8u, 16u}) {
            const unsigned f = (foreground >> shift) & 255u, b = (background >> shift) & 255u;
            result |= ((f * weight + b * (divisor - weight) + divisor / 2) / divisor) << shift;
        }
        return result;
    };

    // Real TMP followed by transparent indexed coverage: every logical pixel
    // has one of the two low-bit colors, so every untouched hole is checked.
    const unsigned tile = byte(1);
    for (unsigned x = 1; x < Sample::Width; ++x) byte(1);
    const unsigned indices = byte(0);
    for (unsigned x = 1; x < Sample::Width; ++x) byte(x & 1u ? 2 : 0);
    for (unsigned y = 0; y < Sample::Height; ++y)
        rows.push_back({tile, Sample::Width, SpriteRasterRow::FlatDepth, 50, 0, 0, Sample::Width});
    for (unsigned y = 0; y < Sample::Height; ++y)
        rows.push_back({indices, Sample::Width, SpriteRasterRow::FlatDepth, 40});
    commands.push_back({0, 0, int(Sample::Width), int(Sample::Height), 0, shadeOffset, paletteOffset, 50, 0,
                        SceneRasterMode::Terrain, 0});
    commands.push_back({0, 0, int(Sample::Width), int(Sample::Height), Sample::Height, shadeOffset, paletteOffset, 40,
                        0, SceneRasterMode::IndexedSprite, 0});
    for (unsigned i = 0; i < Sample::Count; ++i) expected[i] = palette[i % Sample::Width & 1u ? 2 : 1].word;

    const auto add = [&](unsigned x, unsigned y, unsigned width, SceneRasterMode mode, unsigned tint, unsigned shade,
                         SpriteRasterRow row =
                             SpriteRasterRow{0, 0, SpriteRasterRow::FlatDepth}) -> SpriteRasterCommand& {
        const auto first = unsigned(rows.size());
        rows.push_back(row);
        commands.push_back({int(x), int(y), int(width), 1, first, shade, 0, 0, tint, mode, 0});
        return commands.back();
    };
    Dx11SpriteRaster raster;
    RadarMap radar;
    constexpr unsigned radarX = 17, radarY = 12;
    const auto verify = [&](const char* stage) {
        SpriteRasterInput input{Sample::Width, Sample::Height, pixels, alpha, commands, rows, bytes, tables.Legacy()};
        if (radar.terrain) input.radar = &radar;
        Image baseline{}, compatible{}, high{};
        OVERLAY888_REQUIRE(Read(device, ctx, raster.Render(device, ctx, input), baseline));
        if (input.radar) {
            for (unsigned i = 0; i < radar.dots->width; ++i)
                OVERLAY888_REQUIRE((baseline[pos(radarX + i, radarY)] & 65535u) == radar.Resolve(i));
        }
        RasterFailure failure{};
        ColorOutput888 output{tables, tables.Colors().size_bytes() + sizeof(Image)};
        auto* view = raster.Render_Checked(device, ctx, input, failure, &output);
        if (!view || failure != RasterFailure::None || output.status != ColorStatus888::Ready) {
            std::fprintf(stderr, "overlay %s failure=%u status=%u\n", stage, unsigned(failure),
                         unsigned(output.status));
            return false;
        }
        OVERLAY888_REQUIRE(Read(device, ctx, view, compatible) &&
                           Equal(compatible, baseline, "overlay original 565/Z"));
        OVERLAY888_REQUIRE(Read(device, ctx, output.view, high) && Equal(high, expected, stage));
        return true;
    };
    OVERLAY888_REQUIRE(verify("low-bit TMP/indexed world"));

    constexpr unsigned Ink = 0xe92d;
    add(2, 2, 1, SceneRasterMode::Solid, Ink, 0);
    expected[pos(2, 2)] = display(Ink);
    for (unsigned i = 0; i < 3; ++i) {
        const unsigned weight = i == 0 ? 0 : i == 1 ? 127 : 255;
        add(4 + i, 2, 1, SceneRasterMode::Solid, Ink, weight + 1);
        expected[pos(4 + i, 2)] = blend(display(Ink), expected[pos(4 + i, 2)], weight, 255);
    }
    for (unsigned i = 0; i < 3; ++i) {
        const unsigned keep = i == 0 ? 0 : i == 1 ? 128 : 255;
        add(2 + i, 3, 1, SceneRasterMode::HudShade, keep, 0);
        expected[pos(2 + i, 3)] = blend(0xff000000u, expected[pos(2 + i, 3)], 255 - keep, 255);
    }
    OVERLAY888_REQUIRE(verify("solid coverage endpoints and HUD shade"));

    const auto image = append({Ink & 255u, Ink >> 8, 0, 0, 0x1f, 0, 0, 0, 0xe0, 7, 0, 0});
    add(2, 4, 6, SceneRasterMode::HudImage, 1, 0, {image, 12, SpriteRasterRow::FlatDepth});
    expected[pos(2, 4)] = display(Ink);
    expected[pos(4, 4)] = display(0x001f);
    expected[pos(6, 4)] = display(0x07e0);
    const auto opaqueBlack = append({0, 0, Ink & 255u, Ink >> 8});
    add(10, 4, 2, SceneRasterMode::HudImage, 0, 0, {opaqueBlack, 4, SpriteRasterRow::FlatDepth});
    expected[pos(10, 4)] = display(0);
    expected[pos(11, 4)] = display(Ink);
    OVERLAY888_REQUIRE(verify("HUD image zero holes and visible black"));

    const auto coverage = append({0, 1, 127, 128, 254, 255});
    add(2, 5, 6, SceneRasterMode::GlyphAlpha, Ink, 0, {coverage, 6, SpriteRasterRow::FlatDepth});
    constexpr std::array coverages{0u, 1u, 127u, 128u, 254u, 255u};
    for (unsigned i = 0; i < coverages.size(); ++i)
        expected[pos(2 + i, 5)] = blend(display(Ink), expected[pos(2 + i, 5)], coverages[i], 255);
    const auto mask = append({0x16, 0x80});
    add(2, 6, 6, SceneRasterMode::GlyphMask, Ink, 0, {mask, 2, SpriteRasterRow::FlatDepth, 0, 3});
    for (unsigned i : {0u, 2u, 3u, 5u}) expected[pos(2 + i, 6)] = display(Ink);
    OVERLAY888_REQUIRE(verify("grayscale glyph and clipped MSB mask crossing byte"));

    // Same-565 colors must keep their independent low bits. Transparent
    // pixels expose the exact preceding world, including non-565 colors.
    while (byteCount & 3u) byte(0);
    const auto tileStart = byteCount;
    constexpr std::array overlay{0x00ffffffu, 0x01fcd392u, 0x7feb4cafu, 0x8057e611u,
        0xfe132b0bu, 0xff000000u, 0xff102808u, 0xff112909u};
    for (unsigned i = 0; i < overlay.size(); ++i) {
        const auto word = overlay[i];
        for (unsigned shift : {0u, 8u, 16u, 24u}) byte(word >> shift);
        auto& under = expected[pos(i + 2, 5)];
        under = blend(word, under, word >> 24, 255);
    }
    add(2, 5, unsigned(overlay.size()), SceneRasterMode::ExtensionArgb, 0, 0,
        {tileStart, unsigned(overlay.size()) * 4, SpriteRasterRow::FlatDepth});
    OVERLAY888_REQUIRE(verify("extension ARGB over glyphs, zero alpha, black and low bits"));

    const auto hudRaw = append({0, 1, 2, 0, 3, 4});
    auto& hud = add(2, 7, 6, SceneRasterMode::IndexedSprite, 0, SpriteRasterCommand::NoShade,
                    {hudRaw, 6, SpriteRasterRow::FlatDepth, -1});
    hud.baseZ = -1;
    hud.paletteOffset = paletteOffset;
    // A retained sidebar appends its palette after publication. The new
    // offset has an explicit displayed-565 fallback when no source RGB exists.
    const auto barOffset = unsigned(tables.legacy.size());
    tables.legacy.insert(tables.legacy.end(), packed.begin(), packed.end());
    OVERLAY888_REQUIRE(!tables.Matches(tables.Legacy()));
    tables.AppendHud(tables.Legacy(), barOffset);
    OVERLAY888_REQUIRE(tables.Matches(tables.Legacy()) && tables.Colors().size() == tables.Legacy().size() &&
                       tables.Covers(SpriteRasterCommand::NoShade, barOffset));
    const auto hudRle = append({0, 3, 1, 2, 0, 1, 3, 4});
    auto& art = add(2, 8, 6, SceneRasterMode::LitSprite, 0, SpriteRasterCommand::NoShade,
                    {hudRle, 8, SpriteRasterRow::FlatDepth, -1, 2});
    art.baseZ = -1;
    art.paletteOffset = barOffset;
    constexpr std::array hudIndices{0u, 1u, 2u, 0u, 3u, 4u};
    for (unsigned y : {7u, 8u})
        for (unsigned x = 0; x < hudIndices.size(); ++x)
            if (hudIndices[x]) expected[pos(2 + x, y)] = y == 7 ? palette[hudIndices[x]].word : display(packed[hudIndices[x]]);
    OVERLAY888_REQUIRE(verify("source HUD indexed and legacy-fallback clipped RLE palettes"));

    // A clipped horizontal parametric line with a dash mask, not a rectangle.
    add(20, 10, 8, SceneRasterMode::ParametricLine, Ink, 0x55, {0, 0, SpriteRasterRow::FlatDepth, 0, 0, 0, 1});
    for (unsigned x = 0; x < 8; x += 2) expected[pos(20 + x, 10)] = display(Ink);
    OVERLAY888_REQUIRE(verify("colored dashed line preserves holes"));

    constexpr unsigned Spark = 0x112b09;
    constexpr std::array sparkAlpha{0u, 64u, 126u, 127u, 255u};
    for (unsigned i = 0; i < sparkAlpha.size(); ++i) {
        alpha[pos(2 + i, 11)] = sparkAlpha[i];
        add(2 + i, 11, 1, SceneRasterMode::Spark, Spark, 0);
        if (!sparkAlpha[i]) continue;
        unsigned rgb = 0xff000000u;
        for (unsigned shift : {0u, 8u, 16u}) {
            unsigned c = (Spark >> shift) & 255u;
            if (sparkAlpha[i] < 127) c = (c * sparkAlpha[i]) >> 7;
            rgb |= c << shift;
        }
        expected[pos(2 + i, 11)] = rgb;
    }
    auto& blocked = add(8, 11, 1, SceneRasterMode::Spark, Spark, 0);
    blocked.baseZ = 100; // Equal Z must preserve the low-bit world.
    OVERLAY888_REQUIRE(verify("RGB888 spark lighting, zero alpha and equal Z"));

    // IsValid currently accepts WhiteBlend tint only through 255, even though
    // its arithmetic denominator is 256. Do not invent a valid 256 endpoint.
    for (unsigned i = 0; i < 3; ++i) {
        const unsigned weight = i == 0 ? 0 : i == 1 ? 128 : 255;
        add(2 + i, 12, 1, SceneRasterMode::WhiteBlend, weight, 0);
        expected[pos(2 + i, 12)] = blend(0xffffffffu, expected[pos(2 + i, 12)], weight, 256);
    }
    OVERLAY888_REQUIRE(verify("white fade preserves RGB888 low bits"));
    // A light-only CPU replay must not overpaint later edits, even if the
    // legacy values of the edited pixel and the source happen to coincide.
    auto& replay = add(2, 13, 2, SceneRasterMode::IndexedSprite, 0, shadeOffset,
                       {append({2, 3}), 2, SpriteRasterRow::FlatDepth, 40});
    replay.paletteOffset = paletteOffset;
    replay.voxelX = SpriteRasterCommand::MaterializedLight;
    OVERLAY888_REQUIRE(verify("materialized light leaves matching and edited colors alone"));

    // Spotlight channel masks are independent. Dimming takes precedence.
    const auto masks = append({0, 64, 128, 255});
    for (unsigned y : {14u, 15u}) {
        const bool dim = y == 15u;
        add(2, y, 4, SceneRasterMode::Spotlight, dim ? 15u : 4u, 0, {masks, 4, SpriteRasterRow::FlatDepth});
        constexpr std::array weights{0u, 64u, 128u, 255u};
        for (unsigned x = 0; x < weights.size(); ++x) {
            const auto base = expected[pos(2 + x, y)];
            const unsigned factor = dim ? 256u - weights[x] : 256u + weights[x];
            unsigned value = 0xff000000u;
            for (unsigned shift : {0u, 8u, 16u}) {
                unsigned c = (base >> shift) & 255u;
                if (dim || shift != 8u) c = (std::min)(255u, (c * factor) / 256u);
                value |= c << shift;
            }
            expected[pos(2 + x, y)] = value;
        }
    }
    OVERLAY888_REQUIRE(verify("spotlight channel masks and dimming"));
    // First render the radar via 565, then reuse its filtered ground in 888.
    // A one-cell update with no 565 difference must change only that sample.
    auto ground = std::make_shared<RadarLayer>();
    auto dots = std::make_shared<RadarLayer>();
    ground->width = ground->right = 7;
    ground->height = ground->bottom = 1;
    ground->revision = 1;
    ground->stepX = ground->stepY = ground->inverseArea = 1.0f;
    ground->stride = 6;
    *dots = *ground;
    dots->stride = 1;
    dots->words = {RadarMap::Ground,           RadarMap::Ground,           RadarMap::Fog,      RadarMap::Black,
                   RadarMap::House | 0x112909, RadarMap::Flash | 0x112909, RadarMap::Ink | Ink};
    ground->words.resize(ground->width * ground->stride);
    for (unsigned i = 0; i < ground->width; ++i) {
        ground->words[i * 6 + 4] = 0x10001; // One raw RGB triple in little-endian memory.
        ground->words[i * 6 + 5] = i ? 0x092911 : 0x082810;
    }
    radar = {ground, dots};
    add(radarX, radarY, ground->width, SceneRasterMode::Radar, 0, 0);
    const std::array radarColors{0xff102808u, 0xff112909u, 0xff081404u, 0xff000000u,
                                 0xff112909u, 0xffeed6f6u, display(Ink)};
    for (unsigned i = 0; i < radarColors.size(); ++i) expected[pos(radarX + i, radarY)] = radarColors[i];
    OVERLAY888_REQUIRE(verify("radar ground, fog, black, house, flash and legacy ink"));
    ground->previous = ground->revision++;
    ground->right = 1;
    ground->words[5] = 0x092911;
    expected[pos(radarX, radarY)] = 0xff112909u;
    OVERLAY888_REQUIRE(verify("radar partial update without 565 changes"));

    // The alarm endpoints share one 565 word. Keep the actual RGB gradient.
    const auto wave = static_cast<unsigned>(bytes.size() * sizeof(unsigned));
    for (const auto phase : {0.0f, 0.5f, 1.0f}) bytes.push_back(std::bit_cast<unsigned>(phase));
    auto& alarm = add(16, 13, 3, SceneRasterMode::RadarAlarm, 0, 0x102808u, {wave, 12, SpriteRasterRow::FlatDepth});
    alarm.paletteOffset = 0x132b0bu;
    expected[pos(16, 13)] = 0xff102808u;
    expected[pos(17, 13)] = 0xff112909u;
    expected[pos(18, 13)] = 0xff132b0bu;
    OVERLAY888_REQUIRE(verify("radar alarm gradient"));
    OVERLAY888_REQUIRE(verify("repeat complete mixed world/UI batch"));
    std::puts("PASS RGB888 mixed world/UI: solid, HUD shade/image/art, clipped glyphs, dashed line, spark, white "
              "fade and radar");
    return true;
#undef OVERLAY888_REQUIRE
}

} // namespace YR::Display::SceneProbe888
