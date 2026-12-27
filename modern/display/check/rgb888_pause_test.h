// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "rgb888_scene_test.h"
#include <vector>

namespace YR::Display::SceneProbe888 {

// Production raster coverage for the two CPU pages used during pause resume.
// No window, global DSurface swap, or synthetic high-color page is required.
inline bool CheckPause(ID3D11Device& device, ID3D11DeviceContext& ctx)
{
#define PAUSE888_REQUIRE(x)                                                                                           \
    do {                                                                                                             \
        if (!(x)) {                                                                                                  \
            std::fprintf(stderr, "RGB888 pause line %d: %s\n", __LINE__, #x);                                       \
            return false;                                                                                            \
        }                                                                                                            \
    } while (false)

    CapturedTables tables;
    std::array<unsigned short, 256> shades{}, packed{};
    std::array<BGRA8, 256> palette{};
    palette.fill(BGRA8::Pack({0, 0, 0}));
    palette[1] = {0xff102808};
    palette[2] = {0xff112909};
    palette[3] = {0xff132b0b}; // Retained high-color bar, same 565 as menu/world.
    palette[4] = {0xffed237b}; // A visible new legacy-only bar.
    for (unsigned i = 0; i < palette.size(); ++i) packed[i] = palette[i].Color().LegacyPixel<5, 6, 5>();
    const unsigned shade = tables.AddShades(shades);
    const unsigned colors = tables.AddPalette(packed, palette);
    PAUSE888_REQUIRE(packed[1] == packed[2] && packed[2] == packed[3]);
    const auto display = [](unsigned short value) { return BGRA8::Pack(RGB8::Display565(value)).word; };
    const auto contains = [](ScenePlaneRect r, unsigned x, unsigned y) {
        return x >= r.left && x < r.right && y >= r.top && y < r.bottom;
    };

    const auto orientation = [&](bool leftBar) {
        constexpr unsigned BarWidth = 8, WorldWidth = Sample::Width - BarWidth, Stride = Sample::Width + 3;
        const unsigned barX = leftBar ? 0 : WorldWidth, worldX = leftBar ? BarWidth : 0;
        std::array<unsigned short, Stride * Sample::Height> base;
        std::array<unsigned short, Sample::Count> page{}, depth{}, alpha{};
        base.fill(0xdead);
        page.fill(packed[1]);
        depth.fill(Sample::BaseZ);
        alpha.fill(127);
        for (unsigned y = 0; y < Sample::Height; ++y)
            for (unsigned x = 0; x < Sample::Width; ++x) base[y * Stride + x] = packed[1];
        // The menu is tightly packed and uses absolute scene coordinates.
        // This asymmetric footer catches using pauseArea as a source origin.
        page[(Sample::Height - 1) * Sample::Width + worldX + 2] = 0x07e0;
        Image previousPacked{}, previousHigh{};
        bool previousHighValid = false;
        Dx11SpriteRaster legacy, high;
        enum class Keep { None, Bar, World };
        const ScenePlaneRect bar{barX, 0, barX + BarWidth, Sample::Height};
        const auto stage = [&](std::uint64_t revision, std::uint64_t previous, unsigned restored,
                               Keep keep, unsigned barIndex, ColorStatus888 wanted,
                               bool requestHigh = true, bool dirty = true) {
            std::array<unsigned, Sample::Width / 2> words{};
            // First row is an alternating world span; second row is bar art.
            for (unsigned x = 0; x < Sample::Width; ++x) {
                words[x / 4] |= (1u + (x & 1u)) << ((x % 4) * 8);
                words[Sample::Width / 4 + x / 4] |= barIndex << ((x % 4) * 8);
            }
            std::vector<SpriteRasterRow> rows;
            std::vector<SpriteRasterCommand> commands;
            const ScenePlaneRect world{worldX, 0, worldX + WorldWidth, restored};
            const ScenePlaneRect remaining{worldX, restored, worldX + WorldWidth, Sample::Height};
            // For an unsupported world retention case, leave this column out
            // of every command so the input remains valid for legacy rendering.
            const unsigned cut = keep == Keep::World ? 1 : 0;
            for (unsigned y = 0; y < restored; ++y)
                rows.push_back({cut, WorldWidth - cut, SpriteRasterRow::FlatDepth, 50, 0, 0, WorldWidth - cut});
            commands.push_back({int(worldX + cut), 0, int(WorldWidth - cut), int(restored), 0,
                                shade, colors, 50, 0, SceneRasterMode::Terrain, 0});
            if (keep != Keep::Bar) {
                const auto first = unsigned(rows.size());
                for (unsigned y = 0; y < Sample::Height; ++y)
                    rows.push_back({Sample::Width, BarWidth, SpriteRasterRow::FlatDepth, 50, 0, 0, BarWidth});
                commands.push_back({int(barX), 0, int(BarWidth), int(Sample::Height), first,
                                    shade, colors, 50, 0, SceneRasterMode::Terrain, 0});
            }
            NativeSceneChanges change{revision, previous};
            if (dirty) change.color = {0, 0, Sample::Width, Sample::Height};
            SpriteRasterInput input{Sample::Width, Sample::Height, {}, {}, commands, rows, words, tables.Legacy()};
            input.planes = {base.data(), Stride * sizeof(unsigned short), depth, alpha, change};
            input.planes.world = world;
            if (restored < Sample::Height) {
                input.planes.pausePixels = page.data();
                input.planes.pauseArea = remaining;
            }
            if (keep == Keep::Bar) input.planes.keepColor = bar;
            if (keep == Keep::World) input.planes.keepColor = {worldX, 0, worldX + 1, restored};

            Image expectedPacked{}, expectedHigh{};
            for (unsigned y = 0; y < Sample::Height; ++y) {
                for (unsigned x = 0; x < Sample::Width; ++x) {
                    const unsigned p = y * Sample::Width + x;
                    const auto value = restored < Sample::Height && contains(remaining, x, y)
                        ? page[p] : base[y * Stride + x];
                    expectedPacked[p] = (Sample::BaseZ << 16) | value;
                    expectedHigh[p] = display(value);
                    if (contains(world, x, y) && x >= worldX + cut) {
                        const unsigned index = 1 + ((x - worldX) & 1u);
                        expectedPacked[p] = (Sample::BaseZ << 16) | packed[index];
                        expectedHigh[p] = palette[index].word;
                    }
                    if (keep != Keep::Bar && contains(bar, x, y)) {
                        expectedPacked[p] = (Sample::BaseZ << 16) | packed[barIndex];
                        expectedHigh[p] = palette[barIndex].word;
                    }
                    if (contains(input.planes.keepColor, x, y)) {
                        expectedPacked[p] = previousPacked[p];
                        expectedHigh[p] = previousHighValid ? previousHigh[p]
                            : display(static_cast<unsigned short>(previousPacked[p]));
                    }
                }
            }
            Image read{};
            RasterFailure failure{};
            PAUSE888_REQUIRE(Read(device, ctx, legacy.Render_Checked(device, ctx, input, failure), read));
            PAUSE888_REQUIRE(failure == RasterFailure::None && Equal(read, expectedPacked, "pause independent legacy/Z"));
            constexpr std::size_t budget = 512 * sizeof(BGRA8) + sizeof(Image);
            ColorOutput888 output{tables, budget - unsigned(wanted == ColorStatus888::Budget)};
            auto* view = high.Render_Checked(device, ctx, input, failure, requestHigh ? &output : nullptr);
            if (!view || failure != RasterFailure::None || (requestHigh && output.status != wanted)) {
                std::fprintf(stderr, "pause side=%s revision=%llu restored=%u failure=%u status=%u/%u\n",
                             leftBar ? "left" : "right", static_cast<unsigned long long>(revision), restored,
                             unsigned(failure), unsigned(output.status), unsigned(wanted));
                return false;
            }
            PAUSE888_REQUIRE(Read(device, ctx, view, read) && Equal(read, expectedPacked, "pause compatible output"));
            if (requestHigh && wanted == ColorStatus888::Ready) {
                PAUSE888_REQUIRE(Read(device, ctx, output.view, read) && Equal(read, expectedHigh, "pause independent BGRA8"));
                previousHigh = expectedHigh;
                previousHighValid = true;
            } else {
                PAUSE888_REQUIRE(!output.view);
                if (requestHigh) PAUSE888_REQUIRE(output.uploadedBytes == 0);
                previousHighValid = false;
            }
            previousPacked = expectedPacked;
            return true;
        };

        PAUSE888_REQUIRE(stage(1, 0, 4, Keep::None, 3, ColorStatus888::Ready));
        PAUSE888_REQUIRE(stage(2, 1, 4, Keep::Bar, 3, ColorStatus888::Ready, true, false));
        PAUSE888_REQUIRE(stage(3, 2, 8, Keep::Bar, 3, ColorStatus888::Ready));
        PAUSE888_REQUIRE(stage(4, 3, 8, Keep::Bar, 3, ColorStatus888::Ready, true, false));
        PAUSE888_REQUIRE(stage(5, 4, 12, Keep::Bar, 3, ColorStatus888::Ready));
        PAUSE888_REQUIRE(stage(6, 5, 16, Keep::Bar, 3, ColorStatus888::Ready));

        // A 565-only submission changes the compatible bar but leaves any old
        // RGB888 allocation physically alive. It must cease to be valid history.
        PAUSE888_REQUIRE(stage(7, 6, 16, Keep::None, 4, ColorStatus888::Pending, false));
        PAUSE888_REQUIRE(stage(8, 7, 16, Keep::Bar, 4, ColorStatus888::Ready));
        PAUSE888_REQUIRE(stage(9, 8, 16, Keep::None, 3, ColorStatus888::Budget));
        PAUSE888_REQUIRE(stage(10, 9, 16, Keep::Bar, 3, ColorStatus888::Ready));
        PAUSE888_REQUIRE(stage(11, 10, 16, Keep::World, 4, ColorStatus888::UnsupportedBatch));
        PAUSE888_REQUIRE(stage(12, 11, 16, Keep::Bar, 4, ColorStatus888::Ready));

        // Missing compatible history is stronger than RGB888 invalidation:
        // legacy itself cannot honor keepColor. Rebuild the bar after failure.
        auto missing = Sample(shade, colors, colors);
        std::array<SpriteRasterCommand, 1> safeCommand{missing.commands[0]};
        safeCommand[0].x = int(worldX);
        auto input = missing.Input(tables.Legacy());
        input.commands = safeCommand;
        input.pixels = {}; input.alpha = {};
        input.planes = {base.data(), Stride * sizeof(unsigned short), depth, alpha, {14, 13}};
        input.planes.world = {worldX, 0, worldX + WorldWidth, Sample::Height};
        input.planes.keepColor = bar;
        RasterFailure why{};
        ColorOutput888 output{tables, tables.Colors().size_bytes() + sizeof(Image)};
        PAUSE888_REQUIRE(!high.Render_Checked(device, ctx, input, why, &output));
        PAUSE888_REQUIRE(why == RasterFailure::MissingOutput && output.status == ColorStatus888::RenderFailed && !output.view);
        Dx11SpriteRaster cold;
        PAUSE888_REQUIRE(!cold.Render_Checked(device, ctx, input, why, &output));
        PAUSE888_REQUIRE(why == RasterFailure::MissingOutput && !output.view);
        PAUSE888_REQUIRE(stage(15, 0, 16, Keep::None, 3, ColorStatus888::Ready));
        return true;
    };
    PAUSE888_REQUIRE(orientation(false));
    PAUSE888_REQUIRE(orientation(true));
    std::puts("PASS RGB888 pause: packed menu + high world, same-565 seams, progressive resume, left/right retained "
              "high bars, 565-only/budget/unsupported invalidation and missing-history rebuild");
    return true;
#undef PAUSE888_REQUIRE
}

} // namespace YR::Display::SceneProbe888
