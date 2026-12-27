// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "rgb888_scene_test.h"
#include "../bloom_settings.h"
#include <DirectXPackedVector.h>
#include <cmath>
#include <algorithm>
#include <vector>

namespace YR::Display::SceneProbe888 {
namespace EffectProbeDetail {
// Independent channel arithmetic. Alpha belongs to the resolved scene, so
// all palette entries here are opaque and no coverage is applied twice.
inline unsigned Blend(unsigned source, unsigned background, unsigned n)
{
    unsigned result = 0xff000000u;
    for (unsigned shift : {0u, 8u, 16u})
        result |= (((((source >> shift) & 255u) * (4 - n) + ((background >> shift) & 255u) * n + 2) / 4) << shift);
    return result;
}
inline unsigned Shadow(unsigned source, unsigned alpha)
{
    unsigned result = source & 0xff000000u;
    for (unsigned shift : {0u, 8u, 16u})
        result |= (((((source >> shift) & 255u) * (256 - alpha) + 128) / 256) << shift);
    return result;
}

struct Fixture {
    static constexpr unsigned Background = 0xff102808u;
    Image pixels{}, alpha{}, high{};
    std::array<BGRA8, 512> palette{};
    std::array<unsigned short, 512> packed{};
    CapturedTables tables;
    std::vector<SpriteRasterCommand> commands;
    std::vector<SpriteRasterRow> rows;
    std::vector<unsigned> bytes;
    unsigned byteCount{};
    unsigned paletteOffset{};

    Fixture()
    {
        pixels.fill((100u << 16) | Sample::BaseColor);
        high.fill(BGRA8::Pack(RGB8::Display565(Sample::BaseColor)).word);
        std::array<unsigned short, 256> shades{};
        for (unsigned i = 128; i < 256; ++i) shades[i] = 256;
        tables.AddShades(shades);
        for (unsigned row = 0; row < 2; ++row) {
            palette[row * 256 + 0] = {0xff000000u};
            palette[row * 256 + 1] = {Background};
            palette[row * 256 + 2] = {0xff112909u};
            palette[row * 256 + 3] = {0xff102808u};
            palette[row * 256 + 4] = {row ? 0xff213911u : 0xfffb49c7u};
            palette[row * 256 + 5] = {0xff000000u};
            palette[row * 256 + 6] = {0xff132b0bu};
        }
        for (unsigned i = 0; i < palette.size(); ++i) packed[i] = palette[i].Color().LegacyPixel<5, 6, 5>();
        paletteOffset = tables.AddPalette(packed, palette);
        commands.reserve(128);
        rows.reserve(128);
        bytes.reserve(32);
    }
    unsigned Byte(unsigned value)
    {
        const auto offset = byteCount++;
        if (offset / 4 == bytes.size()) bytes.push_back(0);
        bytes[offset / 4] |= value << ((offset % 4) * 8);
        return offset;
    }
    unsigned Pos(unsigned x, unsigned y) const { return y * Sample::Width + x; }
    unsigned Ink(unsigned index, unsigned pos, bool shade) const
    {
        return palette[(shade && alpha[pos] >= 128 ? 256 : 0) + index].word;
    }
    void Add(unsigned x, unsigned y, unsigned index, SceneRasterMode mode, unsigned tint, int depth, unsigned shade,
             bool write = false)
    {
        const unsigned first = unsigned(rows.size());
        const auto offset = Byte(index);
        SpriteRasterRow row{offset, 1, SpriteRasterRow::FlatDepth, depth};
        if (mode == SceneRasterMode::ShadowSprite || Is_Blend(mode)) row.pixelCount = 1;
        rows.push_back(row);
        commands.push_back({int(x), int(y), 1, 1, first, shade, paletteOffset, depth, tint, mode, unsigned(write)});
    }
    void Base(unsigned x, unsigned y, unsigned index = 1, int depth = 50)
    {
        Add(x, y, index, SceneRasterMode::IndexedSprite, 0, depth, 0, true);
        high[Pos(x, y)] = Ink(index, Pos(x, y), true);
    }
    void BlendAt(unsigned x, unsigned y, unsigned index, unsigned n, bool shaded, int depth = 25)
    {
        Add(x, y, index, SceneRasterMode(unsigned(SceneRasterMode::Blend25) + n - 1), n == 2 ? 0x7befu : 0x39e7u,
            depth, shaded ? 0u : SpriteRasterCommand::NoShade);
        if (index && depth < 50) high[Pos(x, y)] = Blend(Ink(index, Pos(x, y), shaded), high[Pos(x, y)], n);
    }
    void Sun(unsigned x, unsigned y, unsigned opacity, unsigned coverage = 255, int depth = 25)
    {
        Add(x, y, coverage, SceneRasterMode::ShadowSprite, opacity << 16, depth, 0);
    }
    SpriteRasterInput Input() const
    {
        return {Sample::Width, Sample::Height, pixels, alpha, commands, rows, bytes, tables.Legacy()};
    }
    void Blends()
    {
        for (unsigned n = 1; n <= 3; ++n) {
            for (bool shaded : {false, true}) {
                const unsigned y = shaded ? 4 : 2;
                for (unsigned c = 0; c < 3; ++c) {
                    const unsigned x = 2 + (n - 1) * 4 + c;
                    alpha[Pos(x, y)] = 128; // Row 1 for lit, row 0 for NoShade.
                    Base(x, y);
                    BlendAt(x, y, c == 0 ? 4 : c == 1 ? 1 : 6, n, shaded);
                }
            }
        }
        Base(2, 6);
        BlendAt(2, 6, 4, 2, true, 60); // Occluded by nearer base Z.
        Base(4, 6);
        BlendAt(4, 6, 0, 1, false); // Transparent raw index.
    }
    void Shadows()
    {
        Base(2, 9, 2);
        Add(2, 9, 255, SceneRasterMode::ShadowSprite, 0x7bef, 25, 0);
        high[Pos(2, 9)] = Shadow(0xff112909u, 128);

        Base(4, 9, 2);
        Sun(4, 9, 64);
        Sun(4, 9, 192);
        Sun(4, 9, 128);
        Sun(4, 9, 192);
        Base(6, 9, 2);
        Sun(6, 9, 192);
        Sun(6, 9, 64);
        high[Pos(4, 9)] = high[Pos(6, 9)] = Shadow(0xff112909u, 192);

        Base(8, 9, 2);
        Sun(8, 9, 192, 128);
        Sun(8, 9, 256, 128);
        const unsigned coverageAlpha = (256u * 128 + 127) / 255;
        high[Pos(8, 9)] = Shadow(0xff112909u, coverageAlpha);
        Base(10, 9, 2);
        Sun(10, 9, 256, 255, 60); // Rejected shadow must not affect state/color.
        Sun(10, 9, 64);
        high[Pos(10, 9)] = Shadow(0xff112909u, 64);
        Base(12, 9, 2);
        Sun(12, 9, 192); // Repaint the original receiver with a nearer opaque sprite.
        Base(12, 9, 4, 40);
        Sun(12, 9, 64, 255, 20);
        high[Pos(12, 9)] = Shadow(Ink(4, Pos(12, 9), true), 64);
        Base(14, 9, 2);
        Sun(14, 9, 256, 0); // Zero coverage is a no-op.
        Base(16, 9, 5);
        Sun(16, 9, 128);
        Sun(16, 9, 256); // Visible black is valid original color.
        high[Pos(16, 9)] = 0xff000000u;
        Base(18, 9, 2);
        Sun(18, 9, 256, 1); // One coverage step rounds to opacity one.
        high[Pos(18, 9)] = Shadow(0xff112909u, 1);
    }
};
} // namespace EffectProbeDetail

// Two different neutral colors can share the very same packed input.
// Confirm the final linear RGBA16F mask sees the distinctions as well.
inline bool CheckEmission888(ID3D11Device& device, ID3D11DeviceContext& ctx, Dx11SpriteRaster& raster)
{
    using namespace EffectProbeDetail;
    struct Restore {
        BloomSettings settings = Get_Bloom_Settings();
        ~Restore() { Set_Bloom_Settings(settings); }
    } restore;
    Set_Bloom_Settings(BloomSettings{true});
    Fixture f;
    std::array<BGRA8, 256> neutral{};
    neutral[1] = {0xff112909u};
    neutral[2] = {0xff102808u};
    std::array<unsigned short, 256> compatible{};
    compatible[1] = compatible[2] = f.packed[1];
    const unsigned emission = f.tables.Add(compatible, SceneColors888::Role::Emission, neutral);
    for (unsigned x = 1; x <= 4; ++x) {
        f.alpha[f.Pos(x, 1)] = 127;
        f.Base(x, 1, 1 + (x - 1) % 2);
        f.commands.back().emission = 1;
        if (x > 2) f.commands.back().emissionPaletteOffset = emission;
    }
    const auto scene = f.Input();
    RasterFailure why{};
    ColorOutput888 out{f.tables, f.tables.Colors().size_bytes() + sizeof(Image)};
    if (!raster.Render_Checked(device, ctx, scene, why, &out) || out.status != ColorStatus888::Ready ||
        !raster.Emission_View())
        return false;
    Image actual{};
    if (!Read(device, ctx, out.view, actual) || !Equal(actual, f.high, "emission independent of base")) return false;
    ComPtr<ID3D11Resource> resource;
    raster.Emission_View()->GetResource(&resource);
    ComPtr<ID3D11Buffer> buffer, stage;
    if (FAILED(resource.As(&buffer))) return false;
    D3D11_BUFFER_DESC desc{};
    buffer->GetDesc(&desc);
    if (desc.StructureByteStride != 8 || desc.ByteWidth < Sample::Count * 8) return false;
    desc.Usage = D3D11_USAGE_STAGING;
    desc.BindFlags = desc.MiscFlags = desc.StructureByteStride = 0;
    desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    if (FAILED(device.CreateBuffer(&desc, nullptr, &stage))) return false;
    ctx.CopyResource(stage.Get(), buffer.Get());
    D3D11_MAPPED_SUBRESOURCE data{};
    if (FAILED(ctx.Map(stage.Get(), 0, D3D11_MAP_READ, 0, &data))) return false;
    const auto* values = static_cast<const DirectX::PackedVector::HALF*>(data.pData);
    bool valid = true;
    for (unsigned x = 1; x <= 4; ++x) {
        const unsigned color = (x == 1 || x == 4) ? 0x102808u : 0x112909u;
        for (unsigned k = 0; k < 3; ++k) {
            const double srgb = ((color >> (16 - k * 8)) & 255u) / 255.;
            const double linear = srgb <= 0.04045 ? srgb / 12.92 : std::pow((srgb + 0.055) / 1.055, 2.4);
            const float measured = DirectX::PackedVector::XMConvertHalfToFloat(values[f.Pos(x, 1) * 4 + k]);
            if (!std::isfinite(measured) || std::abs(measured - linear) > 0.00003) {
                std::fprintf(stderr, "emission x=%u ch=%u expected=%.6f actual=%.6f\n", x, k, linear, measured);
                valid = false;
            }
        }
    }
    ctx.Unmap(stage.Get(), 0);
    if (!valid) return false;

    // A neutral table can have reserved space in the stream without any
    // captured source colors. Its 565 fallback must remain usable. A later
    // draw that does not reference the empty table can still run in 888.
    const auto missing = f.tables.Add(compatible, SceneColors888::Role::Emission, {});
    auto& lamp = f.commands.back();
    lamp.emissionPaletteOffset = missing | SpriteRasterCommand::BuildingEmission;
    ColorOutput888 retry{f.tables, f.tables.Colors().size_bytes() + sizeof(Image)};
    if (!raster.Render_Checked(device, ctx, f.Input(), why, &retry) || retry.view ||
        retry.status != ColorStatus888::MissingTable)
        return false;
    lamp.emissionPaletteOffset = emission | SpriteRasterCommand::BuildingEmission;
    return raster.Render_Checked(device, ctx, f.Input(), why, &retry) && retry.view &&
        retry.status == ColorStatus888::Ready;
}

inline bool CheckEffects(ID3D11Device& device, ID3D11DeviceContext& ctx)
{
    using namespace EffectProbeDetail;
    const auto require = [](bool ok, const char* what) {
        if (!ok) std::fprintf(stderr, "RGB888 effects: %s\n", what);
        return ok;
    };
    Fixture sample;
    sample.Blends();
    // One raster survives every submission, including the first optional sun
    // allocation and budget failures. Source-shader FXC work is not repeated.
    Dx11SpriteRaster raster;
    RasterFailure failure{};
    const std::size_t basic = sample.tables.Colors().size_bytes() + sizeof(Image);
    ColorOutput888 output{sample.tables, basic};
    Image expectedPacked{}, actual{};
    const auto compare = [&](ColorStatus888 status) {
        const auto input = sample.Input();
        auto* baseline = raster.Render(device, ctx, input);
        if (!Read(device, ctx, baseline, expectedPacked)) return false;
        auto* view = raster.Render_Checked(device, ctx, input, failure, &output);
        if (!require(view && failure == RasterFailure::None && output.status == status, "render/status") ||
            !Read(device, ctx, view, actual) || !Equal(actual, expectedPacked, "effects legacy 565/Z"))
            return false;
        if (status != ColorStatus888::Ready) return require(!output.view, "fallback exposed stale RGB888 output");
        return Read(device, ctx, output.view, actual) && Equal(actual, sample.high, "effects independent BGRA8");
    };
    if (!compare(ColorStatus888::Ready)) return false;
    // Same colors remain exact for every blend weight. Colors differing only
    // in low bits of one shared 565 value remain distinguishable here.
    for (unsigned n = 1; n <= 3; ++n) {
        for (unsigned y : {2u, 4u}) {
            const unsigned x = 2 + (n - 1) * 4;
            if (!require(actual[sample.Pos(x + 1, y)] == Fixture::Background &&
                             actual[sample.Pos(x + 2, y)] != Fixture::Background,
                         "same color / low-bit discrimination"))
                return false;
        }
    }
    if (!require(actual[sample.Pos(2, 2)] != actual[sample.Pos(2, 4)], "shade table was ignored")) return false;

    // A sun receiver stores one additional BGRA8 original per pixel; max
    // opacity/generation reuse the existing packed shadow state. First request
    // must include this extra plane even when basic table/color buffers exist.
    sample.Shadows();
    if (!compare(ColorStatus888::Budget)) return false;
    output.byteBudget = basic + sizeof(Image);
    if (!compare(ColorStatus888::Ready) || !compare(ColorStatus888::Ready)) return false;
    if (!require(actual[sample.Pos(4, 9)] == 0xff040a02u && actual[sample.Pos(4, 9)] == actual[sample.Pos(6, 9)] &&
                     actual[sample.Pos(2, 9)] == 0xff091505u,
                 "fixed half/max-shadow expectations"))
        return false;
    output.byteBudget = basic;
    if (!compare(ColorStatus888::Budget)) return false;
    output.byteBudget = basic + sizeof(Image);
    if (!compare(ColorStatus888::Ready)) return false;
    if (!require(CheckEmission888(device, ctx, raster), "linear RGB888 and neutral emission")) return false;
    std::puts("PASS production RGB888 linear bloom, neutral palette, raw blends 25/50/75 with/without shade, same "
              "color, low bits; shadow max, repaint, Z and first-sun budget fallback");
    return true;
}
} // namespace YR::Display::SceneProbe888
