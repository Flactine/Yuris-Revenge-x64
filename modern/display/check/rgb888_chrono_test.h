// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "rgb888_scene_test.h"
#include <bit>
#include <cmath>

namespace YR::Display::SceneProbe888 {
inline bool CheckChrono888(ID3D11Device& device, ID3D11DeviceContext& ctx)
{
#define CHRONO888_REQUIRE(x)                                                                                         \
    do {                                                                                                             \
        if (!(x)) {                                                                                                  \
            std::fprintf(stderr, "RGB888 chrono line %d: %s\n", __LINE__, #x);                                       \
            return false;                                                                                            \
        }                                                                                                            \
    } while (false)
    constexpr unsigned w = Sample::Width, h = Sample::Height, active = h - 4;
    constexpr std::size_t plane = sizeof(Image);
    std::array<float, 10240> sine;
    for (unsigned i = 0; i < sine.size(); ++i) sine[i] = float(std::sin(i * (3.14159265358979323846 / 4096.0)));
    Image base{}, alpha{}, original{};
    base.fill(0x99ab7110u);
    alpha.fill(127);
    // Each compatible word identifies one source location. Every original
    // color contains detail below 565 precision, including the reserved rows.
    std::array<SpriteRasterRow, h> rows{};
    std::array<unsigned, Sample::Count * 3 / 2> raw{};
    for (unsigned y = 0; y < h; ++y) {
        const unsigned start = y * w * 3 / 2;
        rows[y] = {4 * start, 2 * w, SpriteRasterRow::FlatDepth, 0, 0, 2 * w};
        for (unsigned x = 0; x < w; ++x) {
            const unsigned at = y * w + x;
            const auto tag = at + 1;
            raw[start + x / 2] |= tag << (16 * (x % 2));
            original[at] = raw[start + w / 2 + x] =
                0xff000000u | ((1 + (at % 7)) << 16) | (((tag >> 5) * 4 + 3) << 8) | ((tag & 31) * 8 + 5);
        }
    }
    std::array<SpriteRasterCommand, 1> image{
        SpriteRasterCommand{0, 0, int(w), int(h), 0, 0, 0, -1, 0, SceneRasterMode::HudImage, 0}};
    const SpriteRasterInput snapshot{w, h, base, alpha, image, rows, raw, {}};
    SceneColors888 tables;
    CHRONO888_REQUIRE(tables.BindBase({}));
    ColorOutput888 out{tables, plane};
    RasterFailure failure{};
    Image expected{}, packed{}, high{};
    ComPtr<ID3D11ShaderResourceView> frozen, frozenColors;
    {
        Dx11SpriteRaster cut;
        frozen = cut.Render_Checked(device, ctx, snapshot, failure, &out);
        frozenColors = out.view;
        CHRONO888_REQUIRE(frozen && frozenColors && out.status == ColorStatus888::Ready && !out.uploadedBytes);
        CHRONO888_REQUIRE(Read(device, ctx, out.view, high) && high == original);
        CHRONO888_REQUIRE(Read(device, ctx, frozen.Get(), packed));
        for (unsigned i = 0; i < packed.size(); ++i) CHRONO888_REQUIRE(packed[i] == (0x99ab0000u | unsigned(i + 1)));
    }
    // The SRVs must outlive the temporary raster and every input upload.
    raw.fill(0);
    std::array<SpriteRasterCommand, 1> transition{
        SpriteRasterCommand{0, 1, int(w), int(active), 0, 0, 0, 0, 0, SceneRasterMode::Chrono, 0}};
    const std::array<SpriteRasterRow, 1> dummy{};
    SpriteRasterInput input{w, h, base, alpha, transition, dummy, {}, {}};
    input.chrono = {frozen.Get(), sine, w, h, frozenColors.Get()};
    Dx11SpriteRaster compatible, raster;
    auto& cmd = transition.front();
    const auto overlay = [](unsigned color, unsigned amount) {
        unsigned result = 0xff000000u;
        for (unsigned shift : {0u, 8u, 16u})
            result |= ((((color >> shift) & 255u) * (256u - amount) + 255u * amount + 128u) >> 8) << shift;
        return result;
    };
    const auto outside = BGRA8::Pack(RGB8::Display565(0x7110u)).word;
    out.byteBudget = 2 * plane;
    for (unsigned chop : {0u, 1u})
        for (float factor : {0.0f, 0.032f, 0.53f}) {
            cmd.paletteOffset = chop;
            cmd.shadeOffset = std::bit_cast<unsigned>(factor);
            cmd.tint = 0;
            Image mapping;
            // The existing independent CPU reference checks the rotation itself.
            // Here the actual packed sample ID proves both paths share coordinates.
            CHRONO888_REQUIRE(Read(device, ctx, compatible.Render(device, ctx, input), mapping));
            for (unsigned amount : {0u, 77u, 255u}) {
                cmd.tint = amount;
                CHRONO888_REQUIRE(Read(device, ctx, compatible.Render(device, ctx, input), expected));
                CHRONO888_REQUIRE(
                    Read(device, ctx, raster.Render_Checked(device, ctx, input, failure, &out), packed));
                CHRONO888_REQUIRE(failure == RasterFailure::None && expected == packed &&
                                  out.status == ColorStatus888::Ready);
                CHRONO888_REQUIRE(Read(device, ctx, out.view, high));
                for (unsigned i = 0; i < high.size(); ++i) {
                    unsigned target = outside;
                    if (i >= w && i < w * (active + 1)) {
                        const unsigned at = (mapping[i] & 65535u) - 1u;
                        CHRONO888_REQUIRE(at < w * active);
                        target = overlay(original[at], amount);
                        if (!factor) CHRONO888_REQUIRE(at == i - w);
                    }
                    CHRONO888_REQUIRE(high[i] == target);
                }
            }
        }
    // Failed optional inputs must leave the compatible image and Z intact.
    const auto checkFallback = [&](ID3D11ShaderResourceView* source, std::size_t budget, ColorStatus888 reason) {
        out.byteBudget = budget;
        input.chrono.rgb888 = source;
        auto* result = raster.Render_Checked(device, ctx, input, failure, &out);
        return result && !out.view && out.status == reason && failure == RasterFailure::None &&
               Read(device, ctx, result, packed) && packed == expected;
    };
    ComPtr<ID3D11ShaderResourceView> previous = out.view;
    CHRONO888_REQUIRE(checkFallback(previous.Get(), 2 * plane, ColorStatus888::MissingTable));
    CHRONO888_REQUIRE(checkFallback(nullptr, 2 * plane, ColorStatus888::MissingTable));
    CHRONO888_REQUIRE(checkFallback(frozen.Get(), 2 * plane, ColorStatus888::MissingTable));
    ComPtr<ID3D11Resource> resource;
    frozenColors->GetResource(&resource);
    D3D11_SHADER_RESOURCE_VIEW_DESC desc{};
    frozenColors->GetDesc(&desc);
    desc.Buffer.NumElements = Sample::Count - 1;
    ComPtr<ID3D11ShaderResourceView> shortView;
    CHRONO888_REQUIRE(SUCCEEDED(device.CreateShaderResourceView(resource.Get(), &desc, &shortView)));
    CHRONO888_REQUIRE(checkFallback(shortView.Get(), 2 * plane, ColorStatus888::MissingTable));
    CHRONO888_REQUIRE(checkFallback(frozenColors.Get(), 2 * plane - 1, ColorStatus888::Budget));
    out.byteBudget = 2 * plane;
    CHRONO888_REQUIRE(raster.Render_Checked(device, ctx, input, failure, &out) && out.view);
    ID3D11ShaderResourceView* lingering = nullptr;
    ctx.CSGetShaderResources(19, 1, &lingering);
    CHRONO888_REQUIRE(!lingering);
    // The additional PCX span must be wholly in bounds, aligned, after the
    // packed data. Corruption cannot let the shader read the following row.
    rows.back().firstColumn = 2 * w + 4;
    CHRONO888_REQUIRE(!raster.Render_Checked(device, ctx, snapshot, failure, &out) &&
                      failure == RasterFailure::InvalidInput);
    rows.back().firstColumn = 2 * w - 4;
    CHRONO888_REQUIRE(!raster.Render_Checked(device, ctx, snapshot, failure, &out) &&
                      failure == RasterFailure::InvalidInput);
    std::puts("PASS RGB888 frozen scene: direct BGRA rows, rotation/chop, fade, reserved rows, source lifetime, "
              "alias and budget rejection");
#undef CHRONO888_REQUIRE
    return true;
}
} // namespace YR::Display::SceneProbe888
