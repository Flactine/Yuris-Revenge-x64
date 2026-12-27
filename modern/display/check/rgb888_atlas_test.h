// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "rgb888_scene_test.h"
#include <vector>

namespace YR::Display::SceneProbe888 {

// Cross the production layer-window boundary without allocating 129 output
// slots. One oversized composite is explicitly allowed to stream via scratch;
// NextProjections must put the following raw projection in a different range.
inline bool CheckAtlas(ID3D11Device& device, ID3D11DeviceContext& ctx)
{
#define ATLAS888_REQUIRE(x)                                                                                          \
    do {                                                                                                             \
        if (!(x)) {                                                                                                  \
            std::fprintf(stderr, "RGB888 atlas line %d: %s\n", __LINE__, #x);                                        \
            return false;                                                                                            \
        }                                                                                                            \
    } while (false)

    CapturedTables tables;
    std::array<unsigned short, 256> shades{}, packed{};
    std::array<BGRA8, 256> palette{};
    palette.fill(BGRA8::Pack({0, 0, 0}));
    palette[1] = {0xff102808};
    palette[2] = {0xff112909};
    palette[3] = {0xffed237b};
    palette[4] = {0xff132b0b};
    for (unsigned i = 0; i < palette.size(); ++i) packed[i] = palette[i].Color().LegacyPixel<5, 6, 5>();
    ATLAS888_REQUIRE(packed[1] == packed[2] && packed[2] == packed[4]);
    const auto shade = tables.AddShades(shades);
    const auto colors = tables.AddPalette(packed, palette);
    Sample sample(shade, colors, colors);

    // A genuine two-voxel column, projected to (8,9) and (9,9).
    // Little-endian begin=0/end=6; skip/count, two color/normal pairs, count.
    std::array<std::uint8_t, 15> earlyBytes{0, 0, 0, 0, 6, 0, 0, 0, 0, 2, 1, 0, 2, 0, 2};
    auto layer = sample.Voxel_Input();
    layer.bytes = earlyBytes;
    layer.zCount = 2;
    layer.stepZ = 0x0100; // One horizontal pixel per voxel, in 8.8 coordinates.

    // 3 * 43 = 129 layers: just beyond the 128-layer production window.
    // Layers share the tiny immutable column, so no large model allocations.
    static_assert(Dx11VoxelRaster::MaxLayers == 128 && Dx11VoxelRaster::MaxParts == 3);
    constexpr unsigned LayersPerPart = Dx11VoxelRaster::MaxLayers / 3 + 1;
    std::array<VoxelLayerTransform, LayersPerPart - 1> transforms;
    transforms.fill(VoxelLayerTransform::From(layer));
    std::array<VoxelProjectionPart, 3> parts{};
    for (auto& part : parts) {
        part.layer = layer;
        part.sourceX = part.destX = 8;
        part.sourceY = part.destY = 9;
        part.width = 2;
        part.height = 1;
        ATLAS888_REQUIRE(part.extra.Assign(transforms));
    }
    std::array<std::uint8_t, 256> translation{};
    for (unsigned i = 0; i < translation.size(); ++i) translation[i] = static_cast<std::uint8_t>(i);
    std::array<VoxelProjectionInput, 2> projections{};
    projections[0].parts = parts;
    projections[0].indexTranslation = translation;
    auto lateBytes = sample.voxelBytes;
    lateBytes[10] = 3;
    projections[1] = sample.Voxel_Input();
    projections[1].bytes = lateBytes;
    unsigned layerCount{};
    ATLAS888_REQUIRE(Is_Valid_Voxel_Projection(projections[0], &layerCount) && layerCount == 129);
    ATLAS888_REQUIRE(Is_Valid_Voxel_Projection(projections[1]));

    // CPU projection is also checked before using it to describe coverage.
    // The late zero at (9,9) must not erase the early index 2 scene pixel.
    std::array<std::uint8_t, Dx11VoxelRaster::Pixels> projected{};
    Replay_Voxel_Projection(projections[0], projected);
    ATLAS888_REQUIRE(projected[9 * 256 + 8] == 1 && projected[9 * 256 + 9] == 2);
    Replay_Voxel_Projection(projections[1], projected);
    ATLAS888_REQUIRE(projected[9 * 256 + 8] == 3 && projected[9 * 256 + 9] == 0);

    Image alpha{}, expected{}, packedExpected{};
    alpha.fill(127);
    expected.fill(palette[4].word);
    packedExpected.fill((Sample::BaseZ << 16) | packed[4]);
    std::array<unsigned, Sample::Width / 4> bytes;
    bytes.fill(0x04040404u);
    std::vector<SpriteRasterRow> rows;
    for (unsigned y = 0; y < Sample::Height; ++y)
        rows.push_back({0, Sample::Width, SpriteRasterRow::FlatDepth, 50, 0, 0, Sample::Width});
    const unsigned voxelRow = unsigned(rows.size());
    rows.push_back({0, 0, SpriteRasterRow::FlatDepth, 20});
    std::vector<SpriteRasterCommand> commands{
        {0, 0, int(Sample::Width), int(Sample::Height), 0, shade, colors, 50, 0, SceneRasterMode::Terrain, 0}};
    const auto add = [&](unsigned x, unsigned slot) {
        SpriteRasterCommand command{int(x), 5, 2, 1, voxelRow, shade, colors, 20, 0, SceneRasterMode::Voxel, 0};
        command.Bind_Voxel(slot, 8, 9);
        commands.push_back(command);
    };
    const auto pixel = [&](unsigned x, unsigned index) {
        expected[5 * Sample::Width + x] = palette[index].word;
        packedExpected[5 * Sample::Width + x] = (Sample::BaseZ << 16) | packed[index];
    };
    Dx11SpriteRaster raster;
    const auto verify = [&](const char* stage) {
        const SpriteRasterInput input{Sample::Width, Sample::Height, sample.pixels,   alpha,      commands,
                                      rows,          bytes,          tables.Legacy(), projections};
        Image baseline{}, compatible{}, high{};
        ATLAS888_REQUIRE(Read(device, ctx, raster.Render(device, ctx, input), baseline));
        ATLAS888_REQUIRE(Equal(baseline, packedExpected, "atlas independent 565/Z"));
        RasterFailure why{};
        ColorOutput888 output{tables, tables.Colors().size_bytes() + sizeof(Image)};
        auto* view = raster.Render_Checked(device, ctx, input, why, &output);
        if (!view || why != RasterFailure::None || output.status != ColorStatus888::Ready) {
            std::fprintf(stderr, "atlas %s failure=%u status=%u\n", stage, unsigned(why), unsigned(output.status));
            return false;
        }
        ATLAS888_REQUIRE(Read(device, ctx, view, compatible) && Equal(compatible, baseline, "atlas original raster"));
        ATLAS888_REQUIRE(Read(device, ctx, output.view, high) && Equal(high, expected, stage));
        return true;
    };

    add(4, 0);
    pixel(4, 1);
    pixel(5, 2);
    ATLAS888_REQUIRE(verify("early range RGB888 low bits"));
    add(4, 1);
    pixel(4, 3);
    ATLAS888_REQUIRE(verify("late range covers first texel, preserves early transparent hole"));
    add(10, 0); // Returning to slot zero forces another production range change.
    pixel(10, 1);
    pixel(11, 2);
    ATLAS888_REQUIRE(verify("return to early atlas without resetting later scene colors"));
    ATLAS888_REQUIRE(verify("repeat complete cross-atlas scene"));

    std::puts("PASS RGB888 projection windows: 129-layer streamed composite + raw dot, late overwrite/hole, "
              "early-slot revisit and original 565/Z; one output slot plus three scratch planes");
    return true;
#undef ATLAS888_REQUIRE
}

} // namespace YR::Display::SceneProbe888
