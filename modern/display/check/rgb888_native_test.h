// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "rgb888_scene_test.h"
#include <vector>

namespace YR::Display::SceneProbe888 {

// Production native-plane submissions only: the cold reference uses a separate
// raster and an unconditional full upload of the same authoritative CPU planes.
// Loops here construct/compare the bounded 32x16 fixture, never a game frame.
inline bool CheckNative(ID3D11Device& device, ID3D11DeviceContext& ctx)
{
#define NATIVE888_REQUIRE(x)                                                                                         \
    do {                                                                                                             \
        if (!(x)) {                                                                                                  \
            std::fprintf(stderr, "RGB888 native line %d: %s\n", __LINE__, #x);                                       \
            return false;                                                                                            \
        }                                                                                                            \
    } while (false)

    std::array<unsigned short, 256> shades{};
    for (unsigned i = 96; i < 192; ++i) shades[i] = 256;
    std::array<unsigned short, 512> ground{}, sprites{};
    std::array<BGRA8, 512> terrain{}, objects{};
    constexpr std::array colors{RGB8{0, 0, 0}, RGB8{16, 40, 8}, RGB8{17, 41, 9}, RGB8{230, 20, 70}, RGB8{49, 66, 95}};
    for (unsigned row = 0; row < 2; ++row) {
        for (unsigned i = 0; i < 256; ++i) {
            auto rgb = i < colors.size() ? colors[i] : RGB8{};
            // Different second row makes alpha-only damage observable.
            if (row && i) {
                rgb.r /= 2;
                rgb.g /= 2;
                rgb.b /= 2;
            }
            terrain[row * 256 + i] = BGRA8::Pack(rgb);
            objects[row * 256 + i] = BGRA8::Pack(rgb, i ? 255 : 0);
            ground[row * 256 + i] = sprites[row * 256 + i] = rgb.LegacyPixel<5, 6, 5>();
        }
    }
    CapturedTables tables;
    const unsigned shadeOffset = tables.AddShades(shades);
    const unsigned groundOffset = tables.AddPalette(ground, terrain);
    const unsigned spriteOffset = tables.AddPalette(sprites, objects);
    Sample sample(shadeOffset, groundOffset, spriteOffset);
    sample.commands[0].tint = SpriteRasterCommand::Tile_Material(5);

    constexpr unsigned Stride = Sample::Width + 3;
    std::array<unsigned short, Stride * Sample::Height> color;
    std::array<unsigned short, Sample::Count> depth{}, alpha{};
    color.fill(0xdead); // Padding must never become a logical scene pixel.
    for (unsigned y = 0; y < Sample::Height; ++y) {
        for (unsigned x = 0; x < Sample::Width; ++x) {
            const unsigned i = y * Sample::Width + x;
            color[y * Stride + x] = static_cast<unsigned short>((i * 37u) ^ Sample::BaseColor);
            depth[i] = Sample::BaseZ;
            alpha[i] = static_cast<unsigned short>(sample.alpha[i]);
        }
    }
    const auto inputFor = [&](NativeSceneChanges changes) {
        auto input = sample.Input(tables.Legacy());
        input.pixels = {};
        input.alpha = {};
        input.planes = {color.data(), Stride * sizeof(unsigned short), depth, alpha, changes};
        return input;
    };

    Image authored565{}, authored888{};
    for (unsigned i = 0; i < Sample::Count; ++i) {
        const auto word = color[i / Sample::Width * Stride + i % Sample::Width];
        authored565[i] = (unsigned(depth[i]) << 16) | word;
        authored888[i] = BGRA8::Pack(RGB8::Display565(word)).word;
    }
    for (const auto marker : Sample::markers) {
        if (marker.palette == Sample::Palette::Base) continue;
        const auto i = marker.y * Sample::Width + marker.x;
        const unsigned key = shades[alpha[i]] + marker.index;
        const bool tile = marker.palette == Sample::Palette::Ground;
        authored565[i] = (marker.depth << 16) | (tile ? ground : sprites)[key];
        authored888[i] = (tile ? terrain : objects)[key].word;
    }

    Dx11SpriteRaster retained, cold;
    constexpr std::size_t budget = 1280 * sizeof(BGRA8) + sizeof(Image);
    Image last565{}, last888{};
    const auto render = [&](Dx11SpriteRaster& raster, const SpriteRasterInput& input, Image& packed, Image& precise,
                            ColorStatus888 status) {
        RasterFailure failure{};
        ColorOutput888 output{tables, budget};
        auto* view = raster.Render_Checked(device, ctx, input, failure, &output);
        if (!view || failure != RasterFailure::None || output.status != status) {
            std::fprintf(stderr, "native raster failure=%u status=%u expected=%u\n", unsigned(failure),
                         unsigned(output.status), unsigned(status));
            return false;
        }
        NATIVE888_REQUIRE(Read(device, ctx, view, packed));
        if (status == ColorStatus888::Ready)
            NATIVE888_REQUIRE(Read(device, ctx, output.view, precise));
        else
            NATIVE888_REQUIRE(!output.view && output.uploadedBytes == 0);
        return true;
    };
    const auto compare = [&](NativeSceneChanges changes, const char* stage, bool authored = false) {
        auto incremental = inputFor(changes);
        if (!render(retained, incremental, last565, last888, ColorStatus888::Ready)) {
            std::fprintf(stderr, "native stage: %s\n", stage);
            return false;
        }
        Image full565{}, full888{};
        // Do not replay the scroll on a cold object: CPU planes already contain
        // the final scene. previousRevision=0 explicitly abandons GPU reuse.
        const auto full = inputFor(NativeSceneChanges{});
        NATIVE888_REQUIRE(render(cold, full, full565, full888, ColorStatus888::Ready));
        NATIVE888_REQUIRE(Equal(last565, full565, stage) && Equal(last888, full888, stage));
        if (authored)
            NATIVE888_REQUIRE(Equal(last565, authored565, "native authored RGB565/Z") &&
                              Equal(last888, authored888, "native authored BGRA8"));
        return true;
    };

    NATIVE888_REQUIRE(compare({1}, "initial native full upload", true));
    NATIVE888_REQUIRE(compare({2, 1}, "stationary native reuse", true));

    // Retain immutable shade/ground rows while publishing a new actor row
    // which changes only the low blue bit. The 565 table remains identical.
    {
        const auto submit = [&](std::uint64_t stream, std::size_t uploaded, unsigned actor) {
            auto input = inputFor({});
            input.planes.terrain.id = stream;
            input.planes.terrain.tables = spriteOffset;
            RasterFailure why{};
            ColorOutput888 detail{tables, budget};
            Image packed{}, precise{};
            auto* result = cold.Render_Checked(device, ctx, input, why, &detail);
            NATIVE888_REQUIRE(result && detail.status == ColorStatus888::Ready && detail.uploadedBytes == uploaded);
            NATIVE888_REQUIRE(Read(device, ctx, result, packed) && Equal(packed, authored565, "retained legacy"));
            NATIVE888_REQUIRE(Read(device, ctx, detail.view, precise));
            const auto at = 2 * Sample::Width + 12;
            NATIVE888_REQUIRE(precise[at] == actor &&
                              precise[2 * Sample::Width + 4] == authored888[2 * Sample::Width + 4]);
            return true;
        };
        const auto retint = [&] {
            objects[1].word ^= 1u;
            tables.Reset();
            tables.AddShades(shades);
            tables.AddPalette(ground, terrain);
            tables.AddPalette(sprites, objects);
        };
        const auto entire = tables.Colors().size_bytes();
        // Cold already holds the exact revision. Bind it to the new stream.
        NATIVE888_REQUIRE(submit(90, 0, objects[1].word));
        retint();
        NATIVE888_REQUIRE(submit(90, sizeof(objects), objects[1].word));
        NATIVE888_REQUIRE(submit(90, 0, objects[1].word));
        retint();
        NATIVE888_REQUIRE(submit(91, entire, objects[1].word));
    }
    // The retained sidebar may lie outside the tactical viewport. Its
    // pixels have only 565 provenance and can coexist with authored colors.
    {
        auto side = inputFor({3, 2});
        side.planes.world = {0, 0, 30, Sample::Height};
        side.planes.keepColor = {30, 0, 32, Sample::Height};
        Image packed{}, precise{};
        NATIVE888_REQUIRE(render(retained, side, packed, precise, ColorStatus888::Ready));
        NATIVE888_REQUIRE(Equal(packed, last565, "retained sidebar packed"));
        NATIVE888_REQUIRE(Equal(precise, last888, "retained sidebar full color"));
    }
    {
        auto lit = inputFor({});
        lit.planes.world = {0, 0, Sample::Width, Sample::Height};
        std::vector<SpriteRasterCommand> draws(lit.commands.begin(), lit.commands.end());
        draws[0].tint = SpriteRasterCommand::Tile_Material(7);
        draws[2].Set_Water_Line(3);
        lit.water.enabled = true;
        lit.water.reflection = 0.4f;
        lit.water.surface.relief = 0.5f;
        // Center a red light on a single known low-bit TMP sample at Z=52.
        constexpr unsigned center = 4u | (2u << 16);
        constexpr unsigned index = 2 * Sample::Width + 4;
        draws.push_back({4, 2, 1, 1, 3, center, center, 54, 0xff0000, SceneRasterMode::LocalLight, 0});
        draws.back().emission = 1.f;
        lit.commands = draws;
        Image packed{}, high{}, reference{};
        NATIVE888_REQUIRE(Read(device, ctx, cold.Render(device, ctx, lit), reference));
        NATIVE888_REQUIRE(render(cold, lit, packed, high, ColorStatus888::Ready));
        NATIVE888_REQUIRE(cold.Has_Waves() && cold.Water_View() && cold.Reflection_View());
        NATIVE888_REQUIRE(Equal(packed, reference, "water and light preserve 565/Z"));
        auto wanted = authored888;
        const double r = ((wanted[index] >> 16) & 255u) / 255.;
        const unsigned red = unsigned(255 * (r + (1 - r) * (0.12 + 0.88 * r) / 1.55) + 0.5);
        wanted[index] = (wanted[index] & 0xff00ffffu) | (red << 16);
        NATIVE888_REQUIRE(Equal(wanted, high, "local light over RGB888 water"));
    }
    NATIVE888_REQUIRE(compare({2}, "restore native predecessor for incremental changes", true));
    NativeSceneChanges patch{3, 2};
    ScenePlanePatches colorPatches, depthPatches, alphaPatches;
    colorPatches.SetSize(Sample::Width, Sample::Height);
    depthPatches.SetSize(Sample::Width, Sample::Height);
    alphaPatches.SetSize(Sample::Width, Sample::Height);
    color[0] = 0xf81f;
    color[(Sample::Height - 1) * Stride + Sample::Width - 1] = 0x07e0;
    colorPatches.Add(patch.color, {0, 0, 1, 1});
    colorPatches.Add(patch.color, {Sample::Width - 1, Sample::Height - 1, Sample::Width, Sample::Height});
    depth[5 * Sample::Width + 13] = 20; // Removes a previously visible indexed pixel.
    depthPatches.Add(patch.depth, {13, 5, 14, 6});
    alpha[5 * Sample::Width + 14] = 0; // Selects row zero instead of row one.
    alphaPatches.Add(patch.alpha, {14, 5, 15, 6});
    NATIVE888_REQUIRE(compare(patch, "sparse color/depth/alpha patches"));
    NATIVE888_REQUIRE(last888[0] == BGRA8::Pack(RGB8::Display565(0xf81f)).word);
    NATIVE888_REQUIRE(last888.back() == BGRA8::Pack(RGB8::Display565(0x07e0)).word);
    const unsigned occluded = 5 * Sample::Width + 13;
    NATIVE888_REQUIRE(last565[occluded] == ((20u << 16) | color[5 * Stride + 13]));
    NATIVE888_REQUIRE(last888[occluded] == BGRA8::Pack(RGB8::Display565(color[5 * Stride + 13])).word);
    NATIVE888_REQUIRE(last888[5 * Sample::Width + 14] == objects[2].word);
    NATIVE888_REQUIRE(compare({4, 3}, "stationary after sparse damage"));

    const auto scrollCPU = [&](ScenePlaneScroll move) {
        const auto oldColor = color;
        const auto oldDepth = depth;
        const auto oldAlpha = alpha;
        for (unsigned y = move.source.top; y < move.source.bottom; ++y) {
            for (unsigned x = move.source.left; x < move.source.right; ++x) {
                const unsigned dx = move.x + x - move.source.left, dy = move.y + y - move.source.top;
                if (move.planes & ScenePlaneScroll::Color) color[dy * Stride + dx] = oldColor[y * Stride + x];
                if (move.planes & ScenePlaneScroll::Depth)
                    depth[dy * Sample::Width + dx] = oldDepth[y * Sample::Width + x];
                if (move.planes & ScenePlaneScroll::Alpha)
                    alpha[dy * Sample::Width + dx] = oldAlpha[y * Sample::Width + x];
            }
        }
    };
    NativeSceneChanges pan{5, 4};
    pan.scroll = {{0, 0, Sample::Width - 1, Sample::Height - 1}, 1, 1, ScenePlaneScroll::All};
    scrollCPU(pan.scroll);
    NATIVE888_REQUIRE(compare(pan, "overlapping scroll of all native planes"));
    NATIVE888_REQUIRE(compare(pan, "same scroll revision submitted twice"));
    NativeSceneChanges reverse{6, 5, {2, 1, 3, 2}};
    reverse.scroll = {{1, 1, Sample::Width, Sample::Height}, 0, 0, ScenePlaneScroll::All};
    scrollCPU(reverse.scroll);
    color[Stride + 2] = 0x1234; // CPU damage applies after the GPU scroll.
    NATIVE888_REQUIRE(compare(reverse, "reverse scroll followed by color patch"));

    NativeSceneChanges missed{8, 7}; // Revision 7 was never rendered.
    missed.scroll = pan.scroll;
    scrollCPU(missed.scroll);
    NATIVE888_REQUIRE(compare(missed, "missed predecessor forces full CPU rebuild"));
    NATIVE888_REQUIRE(compare({9}, "explicit full redraw without reuse"));

    // Valid legacy keepColor, outside every authored command. RGB888 must
    // decline the entire batch and must not expose its preceding Ready view.
    auto kept = inputFor({10, 9});
    kept.planes.keepColor = {30, 14, 32, 16};
    const auto beforeKeep = last565;
    Image fallback{}, ignored{};
    NATIVE888_REQUIRE(render(retained, kept, fallback, ignored, ColorStatus888::UnsupportedBatch));
    NATIVE888_REQUIRE(Equal(fallback, beforeKeep, "keepColor legacy whole-batch fallback"));
    NATIVE888_REQUIRE(compare({11, 10}, "native RGB888 recovery after keepColor fallback"));

    std::puts("PASS native RGB888: authored 565 expansion and TMP/SHP/VXL, stationary, sparse damage, "
              "scroll/repeat/reverse, missed revision, full redraw and keepColor fallback");
    return true;
#undef NATIVE888_REQUIRE
}

} // namespace YR::Display::SceneProbe888
