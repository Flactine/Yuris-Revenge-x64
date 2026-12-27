// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "rgb888_scene_test.h"
#include <vector>

namespace YR::Display::SceneProbe888 {
namespace OrderedProbeDetail {
// No view is stored in the owner. Rebuild spans after each vector append.
struct Case {
    Image pixels{}, alpha{}, packed{}, high{};
    std::vector<SpriteRasterCommand> commands;
    std::vector<SpriteRasterRow> rows;
    std::vector<unsigned> bytes;
    unsigned used{};
    Case()
    {
        pixels.fill((100u << 16) | Sample::BaseColor);
        packed = pixels;
        alpha.fill(127);
        high.fill(BGRA8::Pack(RGB8::Display565(Sample::BaseColor)).word);
    }
    void Seed(unsigned x, unsigned y, unsigned color, unsigned z = 100)
    {
        const unsigned p = y * Sample::Width + x;
        pixels[p] = packed[p] = (z << 16) | color;
        high[p] = BGRA8::Pack(RGB8::Display565(static_cast<unsigned short>(color))).word;
    }
    unsigned Put(std::initializer_list<unsigned> values)
    {
        const unsigned first = used;
        for (unsigned value : values) {
            if (used / 4 == bytes.size()) bytes.push_back(0);
            bytes[used / 4] |= (value & 255u) << ((used % 4) * 8);
            ++used;
        }
        return first;
    }
    unsigned Word(unsigned value)
    {
        return Put({value & 255u, (value >> 8) & 255u, (value >> 16) & 255u, value >> 24});
    }
    unsigned Align() { while (used % 4) Put({0}); return used / 4; }
};
} // namespace OrderedProbeDetail

inline bool CheckOrdered(ID3D11Device& device, ID3D11DeviceContext& ctx)
{
#define ORDERED888_REQUIRE(x)                                                                                         \
    do {                                                                                                             \
        if (!(x)) {                                                                                                  \
            std::fprintf(stderr, "RGB888 ordered line %d: %s\n", __LINE__, #x);                                     \
            return false;                                                                                            \
        }                                                                                                            \
    } while (false)
    using OrderedProbeDetail::Case;
    CapturedTables tables;
    std::array<unsigned short, 256> shades{};
    for (unsigned i = 128; i < 256; ++i) shades[i] = 256;
    std::array<unsigned short, 512> packed{};
    std::array<BGRA8, 512> palette{};
    palette.fill(BGRA8::Pack({0, 0, 0}));
    for (unsigned row = 0; row < 2; ++row) {
        palette[row * 256 + 1] = {row ? 0xff026323u : 0xff006121u};
        palette[row * 256 + 2] = {0xff016222u};
        palette[row * 256 + 3] = {0xff008111u};
        palette[row * 256 + 4] = {0xff7b35a1u};
    }
    for (unsigned i = 0; i < palette.size(); ++i) packed[i] = palette[i].Color().LegacyPixel<5, 6, 5>();
    ORDERED888_REQUIRE(packed[1] == 0x0304 && packed[2] == 0x0304 && packed[3] == 0x0402);
    const unsigned shade = tables.AddShades(shades), colors = tables.AddPalette(packed, palette);
    const auto expect = [&](Case& c, unsigned x, unsigned y, unsigned index, unsigned z = 100) {
        const unsigned p = y * Sample::Width + x;
        const unsigned key = shades[c.alpha[p]] + index;
        c.packed[p] = (z << 16) | packed[key];
        c.high[p] = palette[key].word;
    };
    const auto command = [&](unsigned x, unsigned y, unsigned width, unsigned first, unsigned write = 0) {
        SpriteRasterCommand cmd{int(x), int(y), int(width), 1, first, shade, colors, 10, 0,
                                SceneRasterMode::LitSprite, write};
        cmd.Bind_Ordered_RLE(2 * width, 0);
        return cmd;
    };
    Dx11SpriteRaster raster;
    const auto verify = [&](const Case& c, const char* stage) {
        const SpriteRasterInput input{Sample::Width, Sample::Height, c.pixels, c.alpha,
                                       c.commands, c.rows, c.bytes, tables.Legacy()};
        Image legacy{}, read{};
        ORDERED888_REQUIRE(Read(device, ctx, raster.Render(device, ctx, input), legacy));
        ORDERED888_REQUIRE(Equal(legacy, c.packed, "ordered independent 565/Z"));
        RasterFailure why{};
        // This check concentrates on byte ordering, not exact scratch budgets.
        // Bounded allowance includes hidden crop slots and any warp snapshot.
        ColorOutput888 output{tables, tables.Colors().size_bytes() + 4 * sizeof(Image)};
        auto* view = raster.Render_Checked(device, ctx, input, why, &output);
        if (!view || why != RasterFailure::None || output.status != ColorStatus888::Ready) {
            std::fprintf(stderr, "ordered %s failure=%u status=%u\n", stage, unsigned(why), unsigned(output.status));
            return false;
        }
        ORDERED888_REQUIRE(Read(device, ctx, view, read) && Equal(read, legacy, "ordered original raster"));
        ORDERED888_REQUIRE(Read(device, ctx, output.view, read) && Equal(read, c.high, stage));
        return true;
    };

    Case ordinary;
    const auto tokens = ordinary.Put({1, 2, 0, 1, 4});
    ordinary.rows.push_back({tokens, 5, SpriteRasterRow::FlatDepth, 10});
    ordinary.rows.back().Bind_Live_Bytes(256); // Outside the destination: saved bytes.
    ordinary.commands.push_back(command(2, 2, 4, 0));
    ordinary.alpha[2 * Sample::Width + 2] = 128;
    expect(ordinary, 2, 2, 1); expect(ordinary, 3, 2, 2); expect(ordinary, 5, 2, 4);
    ORDERED888_REQUIRE(ordinary.packed[2 * Sample::Width + 2] == ordinary.packed[2 * Sample::Width + 3]);
    ORDERED888_REQUIRE(ordinary.high[2 * Sample::Width + 2] != ordinary.high[2 * Sample::Width + 3]);
    ORDERED888_REQUIRE(verify(ordinary, "ordered shade, transparency and same-565 distinct originals"));

    Case tokenAlias;
    tokenAlias.Seed(2, 4, 0x0201);
    const auto aliasSaved = tokenAlias.Put({1, 2});
    tokenAlias.rows.push_back({aliasSaved, 2, SpriteRasterRow::FlatDepth, 10});
    tokenAlias.rows.back().Bind_Live_Bytes(0);
    tokenAlias.commands.push_back(command(2, 4, 2, 0));
    // First token 1 stores 0x0304 into the same pixel. The next token is
    // therefore 3, not its captured 2, and not a byte of 0xff006121.
    expect(tokenAlias, 2, 4, 1); expect(tokenAlias, 3, 4, 3);
    ORDERED888_REQUIRE(verify(tokenAlias, "565 live token changes after prior color write"));

    Case depthAlias;
    depthAlias.Seed(8, 4, 0x0080, 200);
    const auto depthToken = depthAlias.Put({1});
    const auto depthSaved = depthAlias.Put({0});
    depthAlias.rows.push_back({depthToken, 1, depthSaved, 10});
    depthAlias.rows.back().Bind_Live_Bytes(256);
    auto z = command(8, 4, 1, 0, 1);
    z.Bind_Ordered_RLE(2, SpriteRasterCommand::AliasOrigin);
    depthAlias.commands.push_back(z);
    // Test reads signed old byte 0x80: 10+128<200. Store re-reads the new
    // 565 low byte 4, so Z=6. BGRA blue is 33 and must never become that Z.
    expect(depthAlias, 8, 4, 1, 6);
    ORDERED888_REQUIRE(verify(depthAlias, "565 signed Z test and post-store alias reload"));

    Case crop;
    const unsigned header = crop.Align();
    crop.Word(6); crop.Word(3); crop.Word(1); crop.Word(1); // pitch,width,left,top
    for (unsigned i = 0; i < 5; ++i) { crop.Word((100u << 16) | 0x0201); crop.Word(127); }
    const auto topSaved = crop.Put({1, 2});
    const auto keptSaved = crop.Put({1, 2});
    crop.rows.push_back({topSaved, 2, SpriteRasterRow::FlatDepth, 10});
    crop.rows.back().Bind_Live_Bytes(0);
    crop.rows.push_back({keptSaved, 2, SpriteRasterRow::FlatDepth, 10});
    crop.rows.back().Bind_Live_Bytes(2);
    auto clipped = command(20, 4, 1, 0);
    clipped.Bind_Crop(header);
    crop.commands.push_back(clipped);
    // Hidden top row writes 0x0304 then 0x0402. Row one subsequently reads
    // the hidden second pixel's bytes 2,4: its visible x=1 receives index 4.
    expect(crop, 20, 4, 4);
    ORDERED888_REQUIRE(verify(crop, "cropped hidden row/columns preserve legacy alias dependencies"));

    Case warp;
    warp.Seed(2, 10, 0x0401);
    warp.Seed(3, 10, 0x1234);
    const auto warpSaved = warp.Put({1, 4});
    warp.rows.push_back({warpSaved, 2, SpriteRasterRow::FlatDepth, 10});
    warp.rows.back().Bind_Live_Bytes(0);
    auto live = command(2, 10, 2, 0);
    live.mode = SceneRasterMode::Warp50;
    live.tint = 0x7bef;
    warp.commands.push_back(live);
    const auto half565 = [](unsigned source, unsigned background) {
        return ((source >> 1) & 0x7befu) + ((background >> 1) & 0x7befu);
    };
    const auto half888 = [](unsigned source, unsigned background) {
        unsigned result = 0xff000000u;
        for (unsigned shift : {0u, 8u, 16u})
            result |= (((((source >> shift) & 255u) + ((background >> shift) & 255u) + 1) / 2) << shift);
        return result;
    };
    const unsigned first = 10 * Sample::Width + 2;
    const unsigned first565 = half565(packed[1], 0x0401);
    ORDERED888_REQUIRE((first565 >> 8) == 3);
    warp.packed[first] = (100u << 16) | first565;
    warp.packed[first + 1] = (100u << 16) | half565(packed[3], 0x1234);
    warp.high[first] = half888(palette[1].word, warp.high[first]);
    warp.high[first + 1] = half888(palette[3].word, warp.high[first + 1]);
    ORDERED888_REQUIRE(verify(warp, "ordered live warp uses newly blended 565 token and full-color source"));
    ORDERED888_REQUIRE(verify(warp, "repeat ordered aliases after hidden crop"));
    std::puts("PASS RGB888 ordered RLE: shade, low bits, live 565 token/Z reload, hidden crop and live warp");
    return true;
#undef ORDERED888_REQUIRE
}

} // namespace YR::Display::SceneProbe888
