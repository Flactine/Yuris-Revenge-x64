// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "rgb888_scene_test.h"
#include "game/gpu_sidebar_hud.h"
#include "palette_bank.h"
#include <array>
#include <cstdio>
#include <span>
#include <vector>

namespace YR::Display::SceneProbe888 {
// Capture from real bank provenance through the production immutable sidebar
// and radar owners, then destroy all sources before GPU publication/replay.
inline bool CheckHudPalettes(ID3D11Device& device, ID3D11DeviceContext& ctx)
{
#define HUD888_REQUIRE(x)                                                                                            \
    do {                                                                                                             \
        if (!(x)) {                                                                                                  \
            std::fprintf(stderr, "RGB888 HUD line %d: %s\n", __LINE__, #x);                                          \
            return false;                                                                                            \
        }                                                                                                            \
    } while (false)
    // The palette fixture calls this before installing its long-lived bank.
    HUD888_REQUIRE(PaletteBank888::Active() == nullptr);
    SidebarHudShapes sidebar, detached;
    RadarPanel oldRadar, newRadar;
    {
        PaletteBank888 bank(64 * 1024);
        PaletteClass art(RGBClass(0, 0, 0));
        art[1] = RGBClass(16, 40, 8);
        art[2] = RGBClass(17, 41, 9);
        std::array<unsigned short, 256> legacy{};
        for (unsigned i = 0; i < legacy.size(); ++i)
            legacy[i] = RGB8{std::uint8_t(art[i].Get_Red()), std::uint8_t(art[i].Get_Green()),
                             std::uint8_t(art[i].Get_Blue())}
                            .LegacyPixel<5, 6, 5>();
        bank.Register(legacy.data(), 1, art, false);
        std::array<unsigned char, 4> raw{0, 1, 2, 3};
        // Header length seven, then a transparent pixel and three literals.
        std::array<unsigned char, 7> rle{7, 0, 0, 1, 1, 2, 3};
        HudShapeDraw draw{{2, 2, 4, 1}, raw.data(), legacy.data(), 4, 0, 0, SceneRasterMode::IndexedSprite, 0};
        HUD888_REQUIRE(sidebar.Append(draw));
        draw.dest.Y = 4;
        draw.pixels = rle.data();
        draw.sourceStride = 0;
        draw.mode = SceneRasterMode::LitSprite;
        HUD888_REQUIRE(sidebar.Append(draw) && sidebar.tables.size() == 256);
        draw.dest.Y = 6;
        draw.pixels = raw.data();
        draw.sourceStride = 4;
        draw.mode = SceneRasterMode::Blend50;
        draw.tint = 0x7bef;
        HUD888_REQUIRE(sidebar.Append(draw) && sidebar.tables.size() == 256);
        draw.dest = {10, 2, 4, 1};
        draw.mode = SceneRasterMode::IndexedSprite;
        draw.tint = 0;
        HUD888_REQUIRE(oldRadar.Append_Shape(draw));
        oldRadar.frame = 0;
        newRadar = oldRadar;
        HUD888_REQUIRE(oldRadar.Same_Animation(newRadar));

        // Same legacy address and every legacy word unchanged: only source
        // RGB revision differs. A retained packet must keep its previous row.
        HUD888_REQUIRE(sidebar.palette888.Matches_Row(0, legacy.data()));
        const std::array replacement{RGBClass(17, 41, 9)};
        bank.PatchFlat(legacy.data(), 1, replacement);
        HUD888_REQUIRE(!sidebar.palette888.Matches_Row(0, legacy.data()));
        newRadar.Clear();
        newRadar.frame = 0;
        HUD888_REQUIRE(newRadar.Append_Shape(draw) && !oldRadar.Same_Animation(newRadar));
        HUD888_REQUIRE(oldRadar.palettes == newRadar.palettes);
        detached = sidebar;
        draw.dest = {2, 8, 4, 1};
        HUD888_REQUIRE(detached.Append(draw) && detached.tables.size() == 512 && sidebar.tables.size() == 256);
        draw.dest.Y = 9;
        HUD888_REQUIRE(detached.Append(draw) && detached.tables.size() == 512);
        HUD888_REQUIRE(sidebar.palette888.pixels[1].word == 0xff102808u &&
                       detached.palette888.pixels[257].word == 0xff112909u);
        bank.Forget(legacy.data());
        draw.dest.Y = 11;
        HUD888_REQUIRE(detached.Append(draw) && detached.tables.size() == 768);
        HUD888_REQUIRE(detached.palette888.pixels[513].word == 0xff102808u);
        // Raw/RLE bytes are owned; even overwriting these borrowed sources
        // cannot affect the snapshots or their high precision palettes.
        raw.fill(0);
        rle.fill(0);
        legacy.fill(0);
    }
    std::vector<SpriteRasterCommand> commands;
    std::vector<SpriteRasterRow> rows;
    std::vector<unsigned> bytes, tables;
    SceneColors888 high;
    HUD888_REQUIRE(high.BindBase(tables) && high.Matches(tables));
    detached.Publish({0, 0}, commands, rows, bytes, tables, &high);
    oldRadar.Publish({0, 0}, commands, rows, bytes, tables, &high);
    newRadar.Publish({0, 2}, commands, rows, bytes, tables, &high);
    HUD888_REQUIRE(high.Matches(tables) && high.Colors().size() == tables.size());
    for (const auto& command : commands)
        HUD888_REQUIRE(high.Covers(SpriteRasterCommand::NoShade, command.paletteOffset));

    Image pixels{}, alpha{}, expected{};
    pixels.fill((100u << 16) | Sample::BaseColor);
    alpha.fill(127);
    const auto base = BGRA8::Pack(RGB8::Display565(Sample::BaseColor)).word;
    expected.fill(base);
    const auto paint = [&](unsigned x, unsigned y, bool changed, bool fallback, bool blend = false) {
        for (unsigned i = 1; i < 4; ++i) {
            unsigned ink = i == 3 ? 0xff000000u : (i == 2 || changed) ? 0xff112909u : 0xff102808u;
            if (fallback && i < 3) ink = 0xff102808u;
            auto& out = expected[y * Sample::Width + x + i];
            if (!blend)
                out = ink;
            else {
                unsigned mixed = 0xff000000u;
                for (unsigned shift : {0u, 8u, 16u})
                    mixed |= (((((ink >> shift) & 255u) + ((out >> shift) & 255u)) + 1) / 2) << shift;
                out = mixed;
            }
        }
    };
    paint(2, 2, false, false);
    paint(2, 4, false, false);
    paint(2, 6, false, false, true);
    paint(2, 8, true, false);
    paint(2, 9, true, false);
    paint(2, 11, false, true);
    paint(10, 2, false, false);
    paint(10, 4, true, false);
    const SpriteRasterInput input{Sample::Width, Sample::Height, pixels, alpha, commands, rows, bytes, tables};
    Dx11SpriteRaster raster;
    Image packed{}, read{};
    HUD888_REQUIRE(Read(device, ctx, raster.Render(device, ctx, input), packed));
    RasterFailure failure{};
    ColorOutput888 output{high, high.Colors().size_bytes() + sizeof(Image)};
    auto* view = raster.Render_Checked(device, ctx, input, failure, &output);
    HUD888_REQUIRE(view && failure == RasterFailure::None && output.status == ColorStatus888::Ready);
    HUD888_REQUIRE(Read(device, ctx, view, read) && Equal(read, packed, "HUD old packed RGB565/Z"));
    HUD888_REQUIRE(Read(device, ctx, output.view, read) &&
                   Equal(read, expected, "HUD original palettes and retained fallback"));
    output.byteBudget = high.Colors().size_bytes() + sizeof(Image) - 1;
    view = raster.Render_Checked(device, ctx, input, failure, &output);
    HUD888_REQUIRE(view && output.status == ColorStatus888::Budget && !output.view);
    HUD888_REQUIRE(Read(device, ctx, view, read) && Equal(read, packed, "HUD budget legacy fallback"));

    // Empty provenance must never silently authorize nonempty unknown tables.
    const std::array<unsigned, 256> unknown{};
    HUD888_REQUIRE(!high.BindBase(unknown));
    SceneColors888 baseOnly;
    HUD888_REQUIRE(baseOnly.BindBase({}) && baseOnly.Matches({}) && baseOnly.Colors().empty());
    std::vector<unsigned> legacyOnly(256, 0xffffu);
    SceneColors888 fallback;
    HUD888_REQUIRE(fallback.BindBase(std::span<const unsigned>(legacyOnly).first(0)));
    fallback.AppendHud(legacyOnly, 0);
    HUD888_REQUIRE(fallback.Matches(legacyOnly) && fallback.Covers(SpriteRasterCommand::NoShade, 0) &&
                   fallback.Colors()[1].word == 0xffffffffu);
    const std::array<BGRA8, 1> incomplete{{{0xff112909u}}};
    fallback.AppendHud(legacyOnly, 256, incomplete);
    HUD888_REQUIRE(!fallback.Matches(legacyOnly));
    std::puts("PASS RGB888 HUD raw/RLE/blend, low-bit identity, radar animation, COW/unload, visible black and "
              "budget fallback");
    return true;
#undef HUD888_REQUIRE
}
} // namespace YR::Display::SceneProbe888
