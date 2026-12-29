// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "rgb888_scene_test.h"

namespace YR::Display {
void Set_Raster_Span_Check(void (*observe)(UINT) noexcept) noexcept;
void Set_Terrain_History_Check(void (*check)(unsigned, unsigned, unsigned) noexcept) noexcept;

namespace SceneProbe888 {
inline bool CheckFastPaths(ID3D11Device& device, ID3D11DeviceContext& ctx)
{
#define FAST_REQUIRE(x)                                                                                              \
    do {                                                                                                             \
        if (!(x)) {                                                                                                  \
            std::fprintf(stderr, "RGB888 fast line %d: %s\n", __LINE__, #x);                                         \
            return false;                                                                                            \
        }                                                                                                            \
    } while (false)
    constexpr int W = Sample::Width, H = Sample::Height;
    std::array<unsigned short, 256> shades{}, packed{};
    std::array<BGRA8, 256> rgb{};
    for (unsigned i = 0; i < 256; ++i) rgb[i] = BGRA8::Pack({0, 0, 0});
    const auto update = [&](unsigned i, RGB8 color) {
        packed[i] = color.LegacyPixel<5, 6, 5>();
        rgb[i] = BGRA8::Pack(color);
    };
    update(1, {16, 40, 8});
    update(2, {17, 41, 9});
    update(3, {89, 155, 15});
    CapturedTables tables;
    const auto retint = [&] {
        tables.Reset();
        tables.AddShades(shades);
        tables.AddPalette(packed, rgb);
    };
    retint();
    std::array<unsigned short, Sample::Count> base{}, depth{}, alpha{};
    depth.fill(250);
    alpha.fill(127);
    std::array<SpriteRasterCommand, 69> commands{};
    for (int i = 0; i < 4; ++i) commands[i] = {i * 8, 0, 8, H, 0, 0, 256, 100, 0, SceneRasterMode::TerrainDepth, 1};
    commands[4] = {0, 0, 8, H, H, 0, 256, 50, 0, SceneRasterMode::TerrainDepth, 1};
    for (unsigned i = 5; i < commands.size(); ++i)
        commands[i] = {0, 0, W, H, 2 * H, SpriteRasterCommand::NoShade, 256, -1, 0, SceneRasterMode::IndexedSprite,
                       0};
    std::array<SpriteRasterRow, 3 * H> rows{};
    for (int y = 0; y < H; ++y) {
        rows[y] = {0, 8, 8, 0, 0, 0, 8};
        rows[H + y] = {16, 8, 8, 0, 0, 0, 8};
        rows[2 * H + y] = {24, W, SpriteRasterRow::FlatDepth, -1};
    }
    std::array<unsigned, 14> data{0x01010101, 0x01010101, 0, 0, 0x02020202, 0x02020202};
    data[6] = 0x03000300;
    SpriteRasterInput input{W, H, {}, {}, std::span(commands).first(4), rows, data, tables.Legacy()};
    input.planes = {base.data(), W * 2, depth, alpha, {1}};
    auto& stream = input.planes.terrain;
    stream = {1, 2 * H, 6, unsigned(input.tables.size()), 4, 1};
    Dx11SpriteRaster raster;
    static unsigned mode, dirty, path;
    Set_Terrain_History_Check([](unsigned value, unsigned blocks, unsigned) noexcept {
        mode = value;
        dirty = blocks;
    });
    Set_Raster_Span_Check([](UINT value) noexcept { path |= 1u << value; });
    struct End {
        ~End()
        {
            Set_Raster_Span_Check(nullptr);
            Set_Terrain_History_Check(nullptr);
        }
    } end;
    const auto draw = [&](unsigned expectedMode, bool hud, bool high = true) {
        mode = dirty = ~0u;
        path = 0;
        ColorOutput888 out{tables, high ? ColorOutput888::DefaultBudget : 0u};
        RasterFailure failure{};
        auto* view = raster.Render_Checked(device, ctx, input, failure, &out);
        if (!view || mode != expectedMode || (out.status == ColorStatus888::Ready) != high) {
            std::fprintf(stderr, "view=%p mode=%u wanted=%u status=%u raster=%u path=%x\n", static_cast<void*>(view),
                         mode, expectedMode, unsigned(out.status), unsigned(failure), path);
            return false;
        }
        FAST_REQUIRE((path & (1u << 2)) && bool(path & (1u << 5)) == hud);
        FAST_REQUIRE(dirty == (expectedMode == 3 ? 1u : 0u));
        Image packedImage{}, highImage{}, expected565{}, expected888{};
        for (unsigned i = 0; i < Sample::Count; ++i) {
            const unsigned x = i % W;
            const bool overlay = hud && (x == 1 || x == 3);
            const bool added = stream.commands == 5 && x < 8;
            const bool native = depth[i] < 50;
            unsigned offset = overlay ? 3u : added ? 2u : 1u;
            const unsigned z = native ? depth[i] : added ? 50u : 100u;
            expected565[i] = (z << 16) | (native && !overlay ? base[i] : packed[offset]);
            expected888[i] = native && !overlay ? BGRA8::Pack(RGB8::Display565(base[i])).word : rgb[offset].word;
        }
        FAST_REQUIRE(Read(device, ctx, view, packedImage) &&
                     Equal(packedImage, expected565, "terrain history Z/565"));
        FAST_REQUIRE(high ? Read(device, ctx, out.view, highImage) &&
                                Equal(highImage, expected888, "terrain history high")
                          : !out.view);
        return true;
    };
    FAST_REQUIRE(draw(0, false) && draw(1, false) && draw(2, false));
    // Same legacy prefix after a camera reset, different low bits at slot 1.
    update(1, {18, 42, 10});
    retint();
    input.tables = tables.Legacy();
    stream.id = stream.commandId = 2;
    FAST_REQUIRE(draw(2, false));
    depth[0] = 10;
    input.planes.changes = {2};
    FAST_REQUIRE(draw(2, false));
    // Keep the depth and visibility keys intact. Only pixel zero is
    // uncovered, while pixel one must still use the retinted high palette.
    base[0] = 0xf81f;
    base[1] = 0x07e0;
    input.planes.changes = {3};
    FAST_REQUIRE(draw(2, false));
    input.commands = std::span(commands).first(5);
    stream.commands = 5;
    FAST_REQUIRE(draw(3, false) && draw(2, false));
    input.commands = commands;
    FAST_REQUIRE(draw(2, true) && draw(2, true));
    // A failed extra allocation still runs the planned 565 prefix and HUD,
    // and cannot reinterpret an old 12-byte history as an 8-byte history.
    FAST_REQUIRE(draw(0, true, false) && draw(1, true, false) && draw(2, true, false) && draw(2, true));
    // Remove the terrain prefix and submit a single direct span over the full scene.
    base[0] = base[1] = 0;
    input.planes.changes = {4};
    input.commands = std::span(commands).last(1);
    stream = {};
    path = 0;
    ColorOutput888 out{tables, ColorOutput888::DefaultBudget};
    RasterFailure failure{};
    auto* view = raster.Render_Checked(device, ctx, input, failure, &out);
    FAST_REQUIRE(view && out.view && (path & (1u << 4)));
    Image image{};
    FAST_REQUIRE(Read(device, ctx, out.view, image));
    for (unsigned i = 0; i < Sample::Count; ++i)
        FAST_REQUIRE(image[i] == (i % W == 1 || i % W == 3 ? rgb[3].word : 0xff000000u));
    std::puts("PASS RGB888 fast terrain, low-bit retint, Z, dirty append, HUD, fine spans and 565 history isolation");

    // Insert harmless black separators at the untouched origin to force
    // ordinary painter order in the reference. All pixels of both outputs
    // must agree, including depth hidden by non-writing layers.
    for (int y = 0; y < H; ++y) {
        rows[y] = {24, W, SpriteRasterRow::FlatDepth, 30};
        rows[H + y] = {24, W, SpriteRasterRow::FlatDepth, 30, 0, 0, W};
        rows[2 * H + y] = {0, 0, SpriteRasterRow::FlatDepth, 20};
    }
    update(4, {0x43, 0xd1, 0x73});
    retint();
    input.tables = tables.Legacy();
    Sample sample(0, 256, 256);
    auto dot = sample.Voxel_Input();
    input.voxels = {&dot, 1};
    const SpriteRasterCommand separator{0, 0, 1, 1, 2 * H, 0, 0, 0, 0, SceneRasterMode::Solid, 0};
    const SpriteRasterCommand sprite{0, 0, W, H, 0, 0, 256, 30, 0, SceneRasterMode::IndexedSprite, 0};
    SpriteRasterCommand body{0, 0, W, H, 2 * H, 0, 256, 20, 0, SceneRasterMode::Voxel, 0};
    body.Bind_Voxel(0, 0, 0);
    auto shadow = body;
    shadow.mode = SceneRasterMode::ShadowSprite;
    shadow.tint = (100u << 16) | 0x7befu;
    shadow.Bind_Voxel(0, 1, 0);
    const auto compare = [&](unsigned kind) {
        std::vector<SpriteRasterCommand> separated, dense;
        for (unsigned i = 0; i < 128; ++i) {
            auto cmd = sprite;
            if (kind == 1 || (kind == 3 && i != 11)) {
                cmd = i % 3 == 0 ? shadow : body;
                if (cmd.mode == SceneRasterMode::Voxel && i % 2) cmd.tint = 0x001f;
            } else if (kind == 6) {
                cmd.firstRow = H;
                cmd.mode = SceneRasterMode(unsigned(SceneRasterMode::Blend25) + i % 3);
                cmd.tint = i % 3 == 1 ? 0x7befu : 0x39e7u;
            } else if (i == 20) {
                cmd.depthWrite = 1;
            }
            separated.push_back(cmd);
            separated.push_back(separator);
            dense.push_back(cmd);
        }
        const auto render = [&](std::span<const SpriteRasterCommand> draws, Image& words, Image& full) {
            input.commands = draws;
            path = 0;
            ColorOutput888 detail{tables, ColorOutput888::DefaultBudget};
            auto* packedView = raster.Render_Checked(device, ctx, input, failure, &detail);
            if (!packedView || !detail.view)
                std::fprintf(stderr, "dense kind=%u raster=%u color=%u mode=%u\n", kind, unsigned(failure),
                             unsigned(detail.status), detail.rejectedMode);
            FAST_REQUIRE(packedView && detail.view && detail.status == ColorStatus888::Ready);
            return Read(device, ctx, packedView, words) && Read(device, ctx, detail.view, full);
        };
        Image reference{}, fullReference{}, optimized{}, fullOptimized{};
        FAST_REQUIRE(render(separated, reference, fullReference));
        FAST_REQUIRE(!(path & (1u << kind)));
        FAST_REQUIRE(render(dense, optimized, fullOptimized));
        if (!(path & (1u << kind))) {
            std::fprintf(stderr, "missing specialized pass %u, observed %x\n", kind, path);
            return false;
        }
        FAST_REQUIRE(fullReference[(kind == 1 || kind == 3) ? 9 * W + 8 : 1] != 0xff000000u);
        return Equal(optimized, reference, "dense Z/565") && Equal(fullOptimized, fullReference, "dense RGB888");
    };
    FAST_REQUIRE(compare(0) && compare(6) && compare(1) && compare(3));
    std::puts("PASS RGB888 dense indexed, blended, projected with shadows and interleaved draws vs ordinary spans");
    // Two nearly identical colors share one fallback index and RGB565
    // value, followed by a remapped sample and an occluded sample.
    {
        update(45, {255, 255, 255});
        update(16, {11, 213, 39});
        retint();
        SpriteRasterCommand cmd{0, 0, 4, 1, 0, 0, 256, 25, 0, SceneRasterMode::IndexedSprite, 1};
        cmd.lightOffset = 4;
        cmd.lightStride = SpriteRasterCommand::RgbPlane | (45u << 20) | (255u << 12) | 16u;
        SpriteRasterRow row{0, 4, SpriteRasterRow::FlatDepth, 25};
        std::array<unsigned, 5> raw{0x01100101, 0x01642838, 0x01652839, 0x10ffffff, 0x01cccccc};
        SpriteRasterInput probe{W, H, {}, {}, {&cmd, 1}, {&row, 1}, raw, tables.Legacy()};
        base.fill(0);
        depth.fill(250);
        depth[3] = 10;
        alpha.fill(127);
        probe.planes = {base.data(), W * 2, depth, alpha, {1}};
        Dx11SpriteRaster pass;
        for (bool high : {true, false}) {
            ColorOutput888 out{tables, high ? ColorOutput888::DefaultBudget : 0u};
            RasterFailure failure{};
            auto* view = pass.Render_Checked(device, ctx, probe, failure, &out);
            Image words{}, full{};
            FAST_REQUIRE(view && Read(device, ctx, view, words));
            for (unsigned i=0; i<3; ++i) {
                const unsigned idx = i==2 ? 16 : 1;
                const auto* bytes = reinterpret_cast<const unsigned char*>(raw.data());
                const auto expected = cmd.Apply_Light(packed[cmd.Light_Index(idx)], bytes+cmd.Light_Byte(i,0), idx);
                FAST_REQUIRE(words[i] == ((25u << 16) | expected));
            }
            FAST_REQUIRE(words[3] == (10u << 16));
            if (high) {
                FAST_REQUIRE(out.view && Read(device, ctx, out.view, full));
                FAST_REQUIRE(full[0] == 0xff642838 && full[1] == 0xff652839);
                FAST_REQUIRE(full[2] == rgb[16].word && full[3] == 0xff000000);
            }
        }
        std::puts("PASS RGB companion shading, team palette and Z in both scene formats");
        std::array<unsigned,9> lamps{raw[0], raw[1], 0x107f0000, raw[2], 0x1000ff00,
                                    raw[3], 0, raw[4], 0x10ffffff};
        cmd.lightStride=SpriteRasterCommand::RgbPlane|SpriteRasterCommand::RgbEmission|
                        (45u<<20)|(255u<<12)|32u;
        cmd.emission=1;
        FAST_REQUIRE(cmd.Light_Bytes()==32 && cmd.Light_Byte(2,0)==20);
        alpha[1]=0;
        SpriteRasterInput litProbe{W,H,{},{},{&cmd,1},{&row,1},lamps,tables.Legacy()};
        litProbe.planes={base.data(),W*2,depth,alpha,{2}};
        litProbe.water.daylight=0x7fa4bc;
        Dx11SpriteRaster lampPass;
        for (bool high : {true,false}) {
            ColorOutput888 out{tables, high ? ColorOutput888::DefaultBudget : 0u};
            RasterFailure failure{};
            auto* view=lampPass.Render_Checked(device,ctx,litProbe,failure,&out);
            Image words{},full{};
            FAST_REQUIRE(view && Read(device,ctx,view,words));
            const auto* bytes=reinterpret_cast<const unsigned char*>(lamps.data());
            for (unsigned i=0;i<3;++i) {
                const unsigned idx=i==2 ? 16 : 1;
                const auto expected=cmd.Apply_Light(packed[cmd.Light_Index(idx)],bytes+cmd.Light_Byte(i,0),
                                                    idx,alpha[i]!=0,litProbe.water.daylight);
                FAST_REQUIRE(words[i]==((25u<<16)|expected));
            }
            FAST_REQUIRE(words[3]==(10u<<16));
            if (high) {
                FAST_REQUIRE(out.view && Read(device,ctx,out.view,full));
                FAST_REQUIRE(full[0]==0xffff2838 && full[1]==0xff652839);
                FAST_REQUIRE(full[2]==rgb[16].word && full[3]==0xff000000);
            }
        }
        std::puts("PASS RGB emission, fog gate, owner and Z with CPU replay parity");
    }
    return true;
#undef FAST_REQUIRE
}
} // namespace SceneProbe888
} // namespace YR::Display
