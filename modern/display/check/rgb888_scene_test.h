// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "rgb888_scene_sample.h"
#include "rgb888_frame_test.h"
#include "../scene_color.h"
#include <d3d11.h>
#include <wrl/client.h>
#include <cstdio>
#include <cstring>

namespace YR::Display {
#ifndef YR_MODERN_BUILD
void Set_Batch_Buffer_Check(HRESULT (*allocate)(UINT) noexcept) noexcept;
#endif

// Run with both a synthetic palette and the game converters. No test window,
// frame capture or dependence on the player's art directory.
namespace SceneProbe888 {
using Microsoft::WRL::ComPtr;
using Sample = Rgb888SceneSample;
using Image = std::array<unsigned, Sample::Count>;

// Test-only owner, parallel to the actual terrain queue's storage.
struct CapturedTables : SceneColors888 {
    std::vector<unsigned> legacy;
    void Reset()
    {
        legacy.clear();
        SceneColors888::Reset();
    }
    std::span<const unsigned> Legacy() const { return legacy; }
    unsigned AddShades(std::span<const unsigned short, 256> shades) { return Add(shades, Role::Shades, {}); }
    unsigned AddPalette(std::span<const unsigned short> packed, std::span<const BGRA8> high)
    {
        return Add(packed, Role::Palette, high);
    }
    unsigned Add(std::span<const unsigned short> packed, Role role, std::span<const BGRA8> high)
    {
        const auto offset = unsigned(legacy.size());
        legacy.insert(legacy.end(), packed.begin(), packed.end());
        Capture(legacy, offset, role, high);
        return offset;
    }
};

#define SCENE_REQUIRE(x)                                                                                             \
    do {                                                                                                             \
        if (!(x)) {                                                                                                  \
            std::fprintf(stderr, "RGB888 scene line %d: %s\n", __LINE__, #x);                                        \
            return false;                                                                                            \
        }                                                                                                            \
    } while (false)

inline bool Read(ID3D11Device& device, ID3D11DeviceContext& ctx, ID3D11ShaderResourceView* view, Image& output)
{
    SCENE_REQUIRE(view);
    ComPtr<ID3D11Resource> src;
    ComPtr<ID3D11Buffer> buffer, staging;
    view->GetResource(&src);
    SCENE_REQUIRE(SUCCEEDED(src.As(&buffer)));
    D3D11_BUFFER_DESC d{};
    buffer->GetDesc(&d);
    SCENE_REQUIRE(d.ByteWidth >= sizeof(output) && d.StructureByteStride == sizeof(unsigned));
    d.Usage = D3D11_USAGE_STAGING;
    d.BindFlags = d.MiscFlags = d.StructureByteStride = 0;
    d.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    SCENE_REQUIRE(SUCCEEDED(device.CreateBuffer(&d, nullptr, &staging)));
    ctx.CopyResource(staging.Get(), buffer.Get());
    D3D11_MAPPED_SUBRESOURCE mapped{};
    SCENE_REQUIRE(SUCCEEDED(ctx.Map(staging.Get(), 0, D3D11_MAP_READ, 0, &mapped)));
    std::memcpy(output.data(), mapped.pData, sizeof(output));
    ctx.Unmap(staging.Get(), 0);
    return true;
}

inline bool Equal(const Image& read, const Image& expected, const char* format)
{
    for (unsigned i = 0; i < Sample::Count; ++i) {
        if (read[i] != expected[i]) {
            std::fprintf(stderr, "%s (%u,%u) got %08x expected %08x\n", format, i % Sample::Width, i / Sample::Width,
                         read[i], expected[i]);
            return false;
        }
    }
    return true;
}

inline bool Check(ID3D11Device& device, ID3D11DeviceContext& ctx, std::span<const unsigned short> ground,
                  std::span<const BGRA8> original, std::span<const unsigned short> sprites,
                  std::span<const BGRA8> objects)
{
    SCENE_REQUIRE(ground.size() == 512 && original.size() == 512 && sprites.size() == 512 && objects.size() == 512);
    std::array<unsigned short, 256> shades{};
    for (unsigned i = 96; i < 192; ++i) shades[i] = 256;
    std::array<BGRA8, 512> colors{};
    std::memcpy(colors.data(), original.data(), sizeof(colors));
    CapturedTables tables;
    Sample sample(0, 256, 768);
    const auto populate = [&](bool missing) {
        tables.Reset();
        tables.AddShades(shades);
        tables.AddPalette(ground, colors);
        tables.AddPalette(sprites, missing ? std::span<const BGRA8>{} : objects);
        return sample.Input(tables.Legacy());
    };
    auto input = populate(false);
    Image legacy = sample.pixels, precise;
    precise.fill(BGRA8::Pack(RGB8::Display565(Sample::BaseColor)).word);
    for (auto marker : Sample::markers) {
        const auto pos = marker.y * Sample::Width + marker.x;
        if (marker.palette == Sample::Palette::Base) continue;
        const unsigned key = shades[sample.alpha[pos]] + marker.index;
        const bool terrain = marker.palette == Sample::Palette::Ground;
        legacy[pos] = (marker.depth << 16) | (terrain ? ground : sprites)[key];
        precise[pos] = (terrain ? original : objects)[key].word;
    }
    constexpr std::size_t transfer = 1280 * sizeof(BGRA8);
    constexpr std::size_t total = transfer + sizeof(Image);
    SCENE_REQUIRE(tables.Colors().size_bytes() == transfer && !tables.Covers(256, 768) && !tables.Covers(0, 512));
    Dx11SpriteRaster raster;
    RasterFailure why{};
    ColorOutput888 out{tables, total};
    Image read{};
    const auto compare = [&](ID3D11Device& d, ID3D11DeviceContext& c, ColorStatus888 status, std::size_t uploaded) {
        const auto view = raster.Render_Checked(d, c, input, why, &out);
        if (!view || why != RasterFailure::None || out.status != status || out.uploadedBytes != uploaded) {
            std::fprintf(stderr, "Raster error %u, status %u/%u upload %zu/%zu\n", unsigned(why),
                         unsigned(out.status), unsigned(status), out.uploadedBytes, uploaded);
            return false;
        }
        SCENE_REQUIRE(Read(d, c, view, read) && Equal(read, legacy, "RGB565/Z"));
        if (status == ColorStatus888::Ready) {
            SCENE_REQUIRE(Read(d, c, out.view, read) && Equal(read, precise, "BGRA8"));
        } else
            SCENE_REQUIRE(!out.view);
        return true;
    };
    const auto baseline = raster.Render_Checked(device, ctx, input, why);
    if (!baseline) std::fprintf(stderr, "Legacy raster failed %u\n", unsigned(why));
    SCENE_REQUIRE(Read(device, ctx, baseline, read) && Equal(read, legacy, "original"));
    SCENE_REQUIRE(compare(device, ctx, ColorStatus888::Ready, transfer));
    SCENE_REQUIRE(compare(device, ctx, ColorStatus888::Ready, 0));
    std::array<BGRA8, Sample::Count> displayed{};
    std::memcpy(displayed.data(), precise.data(), sizeof(precise));
    SCENE_REQUIRE(FrameProbe888::CheckScene(device, ctx, *out.view, Sample::Width, Sample::Height, displayed));

    // Same addresses and 565 words, one different low bit in the source.
    colors[1].word ^= 1u;
    precise[2 * Sample::Width + 3] ^= 1u;
    input = populate(false);
    SCENE_REQUIRE(compare(device, ctx, ColorStatus888::Ready, transfer));
    out.byteBudget = total - 1;
    SCENE_REQUIRE(compare(device, ctx, ColorStatus888::Budget, 0));
    out.byteBudget = total;
#ifndef YR_MODERN_BUILD
    Set_Batch_Buffer_Check([](UINT bytes) noexcept -> HRESULT { return bytes == transfer ? E_OUTOFMEMORY : S_OK; });
    const bool refused = compare(device, ctx, ColorStatus888::Allocation, 0);
    Set_Batch_Buffer_Check(nullptr);
    SCENE_REQUIRE(refused);
#endif
    SCENE_REQUIRE(compare(device, ctx, ColorStatus888::Ready, transfer));
    input = populate(true);
    SCENE_REQUIRE(compare(device, ctx, ColorStatus888::MissingTable, 0));
    input = populate(false);
    const auto untinted = legacy;
    const auto source = precise;
    sample.commands.back().tint = 0x8000;
    sample.commands.back().Set_Water_Line(2);
    precise[3 * Sample::Width + 23] |= 0xff840000u; // 5-bit red mask 16 -> 132.
    SCENE_REQUIRE(Read(device, ctx, raster.Render(device, ctx, input), legacy));
    SCENE_REQUIRE(compare(device, ctx, ColorStatus888::Ready, transfer));
    sample.commands.back().tint = 0;
    legacy = untinted;
    precise = source;
    SCENE_REQUIRE(compare(device, ctx, ColorStatus888::Ready, 0));

    // A failed render must not expose the preceding view. Recreate the GPU
    // resources with precisely the same CPU table revision on a new device.
    ComPtr<ID3D11Device> other;
    ComPtr<ID3D11DeviceContext> immediate;
    SCENE_REQUIRE(
        SUCCEEDED(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, D3D11_CREATE_DEVICE_SINGLETHREADED,
                                    nullptr, 0, D3D11_SDK_VERSION, &other, nullptr, &immediate)));
    SCENE_REQUIRE(!raster.Render_Checked(device, *immediate.Get(), input, why, &out));
    SCENE_REQUIRE(why == RasterFailure::ContextMismatch && out.status == ColorStatus888::RenderFailed && !out.view);
    SCENE_REQUIRE(compare(*other.Get(), *immediate.Get(), ColorStatus888::Ready, transfer));
    SCENE_REQUIRE(compare(device, ctx, ColorStatus888::Ready, transfer));
    std::printf("PASS production indexed TMP/SHP/VXL: %u pixels, %zu table bytes, 565 fallback and device change\n",
                Sample::Count, transfer);
    return true;
}
#undef SCENE_REQUIRE
} // namespace SceneProbe888
} // namespace YR::Display
