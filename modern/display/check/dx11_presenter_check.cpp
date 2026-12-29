// SPDX-License-Identifier: GPL-3.0-or-later
#include "../dx11_frame_renderer.h"
#include "../device_recovery.h"
#include "../dx11_sprite_raster.h"
#include "../window_viewport.h"
#include "../../spotlight_brighten.h"
#include "../../game/vector_font.h"
#include <dxgi1_6.h>

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <limits>
#include <span>
#include <vector>

#if !defined(_M_X64) && !defined(__x86_64__)
#error Use an x64 compiler for this check.
#endif

namespace YR::Display {
void Set_Raster_Span_Check(void (*observe)(UINT) noexcept) noexcept;
void Set_Batch_Buffer_Check(HRESULT (*allocate)(UINT) noexcept) noexcept;
void Set_Scene_Upload_Check(void (*observer)(bool alpha, unsigned bytes) noexcept) noexcept;
}

namespace {

using Microsoft::WRL::ComPtr;
using namespace YR::Display;

int Fail(const char* message, HRESULT result = E_FAIL)
{
    std::fprintf(stderr, "%s (0x%08lX)\n", message, static_cast<unsigned long>(result));
    return 1;
}

int CompareDraw(Dx11FrameRenderer& renderer, ID3D11Device& device, ID3D11DeviceContext& context,
    UINT width, UINT height, const std::uint32_t* expected, ID3D11ShaderResourceView* scene = nullptr,
    const BattlePresentation& layout = {}, SIZE sceneSize = {}, const BattleHudView* delayed = nullptr)
{
    D3D11_TEXTURE2D_DESC desc{};
    desc.Width = width;
    desc.Height = height;
    desc.MipLevels = desc.ArraySize = desc.SampleDesc.Count = 1;
    desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    desc.BindFlags = D3D11_BIND_RENDER_TARGET;

    ComPtr<ID3D11Texture2D> rendered;
    HRESULT result = device.CreateTexture2D(&desc, nullptr, rendered.GetAddressOf());
    if (FAILED(result)) return Fail("Create render texture", result);
    ComPtr<ID3D11RenderTargetView> view;
    result = device.CreateRenderTargetView(rendered.Get(), nullptr, view.GetAddressOf());
    if (FAILED(result)) return Fail("Create render target view", result);
    const bool drawn = scene ? renderer.Draw_Sprite_Scene(context, *view.Get(), width, height, *scene,
                                    sceneSize.cx ? sceneSize.cx : layout.source.cx ? layout.source.cx : width,
                                    sceneSize.cy ? sceneSize.cy : layout.source.cy ? layout.source.cy : height, layout)
                             : renderer.Draw(context, *view.Get(), width, height, layout);
    if (!drawn) return Fail("Draw retained RGB565 frame");
    const auto hud = delayed ? *delayed : BattleHudView::Current();
    if (hud.mask && FAILED(renderer.Draw_Battle_Hud(device, context, *view.Get(), width, height, hud)))
        return Fail("Draw battle HUD");

    desc.BindFlags = 0;
    desc.Usage = D3D11_USAGE_STAGING;
    desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    ComPtr<ID3D11Texture2D> staged;
    result = device.CreateTexture2D(&desc, nullptr, staged.GetAddressOf());
    if (FAILED(result)) return Fail("Create staging texture", result);
    context.OMSetRenderTargets(0, nullptr, nullptr);
    context.CopyResource(staged.Get(), rendered.Get());
    D3D11_MAPPED_SUBRESOURCE mapped{};
    result = context.Map(staged.Get(), 0, D3D11_MAP_READ, 0, &mapped);
    if (FAILED(result)) return Fail("Map rendered pixels", result);
    bool matched = true;
    for (UINT y = 0; y < height; ++y) {
        const auto* actual = reinterpret_cast<const std::uint32_t*>(
            static_cast<const std::byte*>(mapped.pData) + std::size_t(y) * mapped.RowPitch);
        for (UINT x = 0; x < width; ++x) {
            const auto pixel = expected[y * width + x];
            if (pixel != actual[x]) {
                std::fprintf(stderr, "Mismatch at (%u,%u): expected %08X, observed %08X\n",
                    x, y, pixel, actual[x]);
                matched = false;
            }
        }
    }
    context.Unmap(staged.Get(), 0);
    return matched ? 0 : 1;
}

int Check_Read_Only_Depth(Dx11FrameRenderer& renderer, ID3D11Device& device, ID3D11DeviceContext& context)
{
    constexpr unsigned depth = 300u << 16;
    constexpr std::array pixels{depth | 0x001fu, depth | 0xffffu, depth | 0xffffu, depth | 0x001fu, depth};
    constexpr std::array<unsigned, pixels.size()> alpha{};
    constexpr std::array rows{
        SpriteRasterRow{0, 1, SpriteRasterRow::FlatDepth, 100},
        SpriteRasterRow{1, 1, SpriteRasterRow::FlatDepth, 200},
        SpriteRasterRow{0, 1, SpriteRasterRow::FlatDepth, 250},
        SpriteRasterRow{1, 1, SpriteRasterRow::FlatDepth, 300},
    };
    constexpr std::array bytes{0x0201u};
    std::array<unsigned, 512> tables{};
    tables[257] = 0xf800;
    tables[258] = 0x07e0;

    constexpr std::array commands{
        SpriteRasterCommand{0, 0, 1, 1, 0, 0, 256, 0, 0, SceneRasterMode::LitSprite, 0},
        SpriteRasterCommand{0, 0, 1, 1, 1, 0, 256, 0, 0},
        SpriteRasterCommand{1, 0, 1, 1, 0, 0, 0, 0, 0x7bef, SceneRasterMode::ShadowSprite, 0},
        SpriteRasterCommand{1, 0, 1, 1, 2, 0, 256, 0, 0},
        SpriteRasterCommand{2, 0, 1, 1, 0, 0, 0, 0, 0x7bef, SceneRasterMode::ShadowSprite, 0},
        SpriteRasterCommand{2, 0, 1, 1, 3, 0, 256, 0, 0},
        SpriteRasterCommand{3, 0, 1, 1, 3, 0, 256, 0, 0, SceneRasterMode::LitSprite, 0},
        SpriteRasterCommand{4, 0, 1, 1, 0, 0, 256, 0, 0},
        SpriteRasterCommand{4, 0, 1, 1, 1, 0, 256, 0, 0, SceneRasterMode::LitSprite, 0},
    };

    Dx11SpriteRaster raster;
    const SpriteRasterInput input{static_cast<unsigned>(pixels.size()), 1, pixels, alpha, commands, rows, bytes, tables};
    auto* output = raster.Render(device, context, input);
    if (!output) return Fail("Render depth-tested foreground sprites");
    constexpr std::array<std::uint32_t, pixels.size()> expected{0xff00ff00, 0xffff0000, 0xff7b7d7b,
        0xff0000ff, 0xffff0000};
    return CompareDraw(renderer, device, context, input.width, input.height, expected.data(), output);
}

int Compare_Spotlight_Scene(ID3D11Device& device, ID3D11DeviceContext& context,
    ID3D11ShaderResourceView* view, const SpriteRasterInput& input, std::span<const unsigned> expected)
{
    if (!view) return Fail("Render spotlight scene");

    ComPtr<ID3D11Resource> resource;
    view->GetResource(resource.GetAddressOf());
    ComPtr<ID3D11Buffer> buffer;
    HRESULT result = resource.As(&buffer);
    if (FAILED(result)) return Fail("Get packed scene buffer", result);

    D3D11_BUFFER_DESC desc{};
    buffer->GetDesc(&desc);
    if (desc.ByteWidth < expected.size_bytes()) return Fail("Packed scene buffer is too small");
    desc.Usage = D3D11_USAGE_STAGING;
    desc.BindFlags = 0;
    desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    desc.MiscFlags = 0;
    desc.StructureByteStride = 0;
    ComPtr<ID3D11Buffer> staging;
    result = device.CreateBuffer(&desc, nullptr, staging.GetAddressOf());
    if (FAILED(result)) return Fail("Create spotlight diagnostic buffer", result);
    context.CopyResource(staging.Get(), buffer.Get());

    D3D11_MAPPED_SUBRESOURCE mapped{};
    result = context.Map(staging.Get(), 0, D3D11_MAP_READ, 0, &mapped);
    if (FAILED(result)) return Fail("Read back spotlight diagnostic pixels", result);
    const auto* actual = static_cast<const unsigned*>(mapped.pData);
    bool matched = true;
    for (unsigned i = 0; i < expected.size(); ++i) {
        if (expected[i] != actual[i]) {
            std::fprintf(stderr, "Spotlight mismatch at (%u,%u): expected %08X, observed %08X\n",
                i % input.width, i / input.width, expected[i], actual[i]);
            matched = false;
        }
    }
    context.Unmap(staging.Get(), 0);
    return matched ? 0 : 1;
}

int Check_Spotlight(ID3D11Device& device, ID3D11DeviceContext& context)
{
    constexpr int width = 20;
    constexpr int height = 4;
    constexpr int left = 2;
    constexpr int top = 1;
    constexpr int visibleWidth = 17;
    constexpr int visibleHeight = 2;
    constexpr int maskPitch = 21;
    constexpr unsigned firstMask = maskPitch + 1;
    constexpr unsigned farDepth = 300;
    constexpr unsigned nearDepth = 100;
    const auto pixel = [](int x, int y) { return y * width + x; };

    // Clip one row and one column from the source origin. The bright padding
    // exposes reads outside the visible rows and the span crosses a thread boundary.
    std::array<unsigned char, maskPitch * (visibleHeight + 2)> mask;
    mask.fill(255);
    constexpr unsigned char maskRows[visibleHeight][visibleWidth]{
        {0, 255, 127, 255, 0, 0, 255, 1, 255, 0, 128, 64, 253, 255, 32, 32, 255},
        {1, 0, 128, 2, 255, 0, 240, 0, 64, 255, 3, 100, 0, 31, 254, 63, 17},
    };
    for (int row = 0; row < visibleHeight; ++row) {
        std::memcpy(mask.data() + firstMask + row * maskPitch, maskRows[row], visibleWidth);
    }
    constexpr unsigned unitByte = static_cast<unsigned>(mask.size());
    std::array<unsigned, unitByte / sizeof(unsigned) + 1> bytes{};
    std::memcpy(bytes.data(), mask.data(), mask.size());
    bytes.back() = 1;

    std::array<unsigned short, width * height> colors;
    colors.fill(0x6b70);
    colors[pixel(8, 1)] = 0xc619;
    colors[pixel(10, 1)] = 0;
    std::array<unsigned, width * height> pixels;
    for (int i = 0; i < width * height; ++i) {
        pixels[i] = (farDepth << 16) | colors[i];
    }

    constexpr SpriteRasterCommand spotlight{left, top, visibleWidth, visibleHeight,
        0, 0, 0, 0, 0, SceneRasterMode::Spotlight, 0};
    constexpr std::array rows{
        SpriteRasterRow{firstMask, visibleWidth, SpriteRasterRow::FlatDepth},
        SpriteRasterRow{firstMask + maskPitch, visibleWidth, SpriteRasterRow::FlatDepth},
        SpriteRasterRow{unitByte, 1, SpriteRasterRow::FlatDepth, nearDepth},
        SpriteRasterRow{unitByte, 1, SpriteRasterRow::FlatDepth, farDepth},
        SpriteRasterRow{0, 0, SpriteRasterRow::FlatDepth},
    };

    auto* clippedMask = mask.data() + firstMask;
    Brighten_Color_565(clippedMask, colors.data() + pixel(left, top),
        maskPitch, width * sizeof(colors[0]), visibleWidth, visibleHeight);
    std::array<unsigned, width * height> expected;
    for (int i = 0; i < width * height; ++i) {
        expected[i] = (farDepth << 16) | colors[i];
    }

    Dx11SpriteRaster raster;
    const SpriteRasterInput lightOnly{width, height, pixels, {}, std::span(&spotlight, 1), rows, bytes, {}};
    if (Compare_Spotlight_Scene(device, context, raster.Render(device, context, lightOnly),
            lightOnly, expected)) return 1;

    // Compare every Ares switch combination against the original expanded RGB calculation.
    for (unsigned flags = 0; flags < 16; ++flags) {
        auto colored = spotlight;
        colored.tint = flags;
        auto reference = pixels;
        for (int y = 0; y < visibleHeight; ++y) {
            for (int x = 0; x < visibleWidth; ++x) {
                auto& p = reference[pixel(left + x, top + y)];
                const int amount = maskRows[y][x];
                const auto channel = [&](int shift, int padding, int disable) {
                    const int input = ((p >> shift) << padding) & 255;
                    const int factor = (flags & 1) ? 256 - amount : (flags & disable) ? 256 : 256 + amount;
                    const int scaled = (input * factor) >> 8;
                    return (((scaled > 255) ? 255 : scaled) >> padding) << shift;
                };
                const unsigned rgb = channel(11, 3, 2) | channel(5, 2, 4) | channel(0, 3, 8);
                if (Spotlight565(p, amount, flags) != rgb) return Fail("Spotlight CPU replay");
                p = (p & 0xffff0000u) | rgb;
            }
        }
        const SpriteRasterInput scene{width, height, pixels, {}, std::span(&colored, 1), rows, bytes, {}};
        if (Compare_Spotlight_Scene(device, context, raster.Render(device, context, scene),
                scene, reference)) return 1;
    }
    std::array<unsigned char, 256 * 128> boundsMask{};
    boundsMask[255] = boundsMask[127 * 256] = 255;
    if (MeasureSpotlight(boundsMask.data(), 256).width) return Fail("Spotlight mask padding");
    boundsMask[3 * 256 + 23] = boundsMask[126 * 256 + 254] = 1;
    const auto cropped = MeasureSpotlight(boundsMask.data(), 256);
    if (cropped.x != 23 || cropped.y != 3 || cropped.width != 232 || cropped.height != 124)
        return Fail("Spotlight mask borders");

    // Before the light, a unit contributes its visible color. After the light,
    // a near unit replaces the color while a unit at the original depth is occluded.
    constexpr std::array commands{
        SpriteRasterCommand{3, 1, 1, 1, 2, 0, 256, 0, 0},
        spotlight,
        SpriteRasterCommand{4, 1, 1, 1, 2, 0, 256, 0, 0},
        SpriteRasterCommand{5, 1, 1, 1, 3, 0, 256, 0, 0},
        SpriteRasterCommand{6, 1, 1, 1, 2, 0, 256, 0, 0},
        SpriteRasterCommand{7, 1, 1, 1, 3, 0, 256, 0, 0},
    };
    std::array<unsigned, width * height> alpha{};
    alpha[pixel(4, 1)] = alpha[pixel(6, 1)] = 17;
    std::array<unsigned, 768> tables{};
    tables[17] = 256;
    constexpr unsigned short plainUnit = 0x39e7;
    constexpr unsigned short shadedUnit = 0x7bef;
    tables[257] = plainUnit;
    tables[513] = shadedUnit;

    auto illuminatedUnit = plainUnit;
    Brighten_Color_565(clippedMask + 1, &illuminatedUnit, maskPitch, sizeof(illuminatedUnit), 1, 1);
    expected[pixel(3, 1)] = (nearDepth << 16) | illuminatedUnit;
    expected[pixel(4, 1)] = (nearDepth << 16) | shadedUnit;
    expected[pixel(6, 1)] = (nearDepth << 16) | shadedUnit;
    const SpriteRasterInput mixed{width, height, pixels, alpha, commands, rows, bytes, tables};
    if (Compare_Spotlight_Scene(device, context, raster.Render(device, context, mixed),
            mixed, expected)) return 1;

    // A spark needs neither a mask nor a palette. On either side of the
    // thread boundary it must retain the original Z and respect draw order.
    constexpr std::array points{
        SpriteRasterCommand{15, 1, 1, 1, 4, 0, 0, 20, 0xc8b874, SceneRasterMode::Spark, 0},
        spotlight,
        SpriteRasterCommand{16, 1, 1, 1, 4, 0, 0, 20, 0xc8b874, SceneRasterMode::Spark, 0},
    };
    alpha[pixel(15, 1)] = 127;
    alpha[pixel(16, 1)] = 126;
    for (int i = 0; i < width * height; ++i) expected[i] = (farDepth << 16) | colors[i];
    unsigned short beforeLight = 0xcdce;
    Brighten_Color_565(clippedMask + 15 - left, &beforeLight, maskPitch, sizeof(beforeLight), 1, 1);
    expected[pixel(15, 1)] = (farDepth << 16) | beforeLight;
    expected[pixel(16, 1)] = (farDepth << 16) | 0xc5ae;
    const SpriteRasterInput litPoints{width, height, pixels, alpha, points, rows, bytes, {}};
    if (Compare_Spotlight_Scene(device, context, raster.Render(device, context, litPoints),
            litPoints, expected)) return 1;

    std::puts("Spotlight RGB565, clipped mask rows, depth and ordered units passed.");
    return 0;
}

std::array<std::size_t, 2> sceneUploadBytes{};
std::array<unsigned, 2> sceneUploadCalls{};

void Count_Scene_Upload(bool alpha, unsigned bytes) noexcept
{
    sceneUploadBytes[alpha] += bytes;
    ++sceneUploadCalls[alpha];
}

int Compare_Scene_Increment(ID3D11Device& device, ID3D11DeviceContext& context,
    ID3D11ShaderResourceView& view, const SpriteRasterInput& input, std::span<const unsigned> expected)
{
    ComPtr<ID3D11Resource> resource;
    view.GetResource(resource.GetAddressOf());
    ComPtr<ID3D11Buffer> buffer;
    HRESULT result = resource.As(&buffer);
    if (FAILED(result)) return Fail("Get packed incremental scene buffer", result);

    D3D11_BUFFER_DESC desc{};
    buffer->GetDesc(&desc);
    if (desc.ByteWidth < expected.size_bytes()) return Fail("Packed incremental scene buffer is too small");
    desc.Usage = D3D11_USAGE_STAGING;
    desc.BindFlags = 0;
    desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    desc.MiscFlags = 0;
    desc.StructureByteStride = 0;
    ComPtr<ID3D11Buffer> staging;
    result = device.CreateBuffer(&desc, nullptr, staging.GetAddressOf());
    if (FAILED(result)) return Fail("Create incremental scene diagnostic buffer", result);
    context.CopyResource(staging.Get(), buffer.Get());

    D3D11_MAPPED_SUBRESOURCE mapped{};
    result = context.Map(staging.Get(), 0, D3D11_MAP_READ, 0, &mapped);
    if (FAILED(result)) return Fail("Read back incremental scene pixels", result);
    const auto* actual = static_cast<const unsigned*>(mapped.pData);
    int code = 0;
    for (unsigned i = 0; i < expected.size(); ++i) {
        if (actual[i] == expected[i]) continue;
        std::fprintf(stderr, "Incremental scene mismatch at (%u,%u): expected %08X, observed %08X\n",
            i % input.width, i / input.width, expected[i], actual[i]);
        code = 1;
        break;
    }
    context.Unmap(staging.Get(), 0);
    return code;
}

int Check_Raster_Spans(ID3D11Device& device, ID3D11DeviceContext& context)
{
    // Odd viewport, unaligned origins, and a snapshot dependency between two
    // direct-access batches. The last pass starts outside the first GPU group.
    constexpr unsigned w = 291, h = 29;
    constexpr auto flat = SpriteRasterRow::FlatDepth;
    std::vector<unsigned short> base(w * h, 0x1111);
    std::vector<unsigned> expected(w * h);
    std::array<unsigned, 512> palette{};
    palette[257] = 0xf800;
    palette[258] = 0x07e0;
    palette[259] = 0x001f;
    std::array<unsigned, 256> bytes{};
    bytes.fill(0x01010101);
    std::fill_n(bytes.begin() + 80, 32, 0x02020202);
    std::fill_n(bytes.begin() + 128, 64, 0x03030303);
    std::array<SpriteRasterRow, 5 * h> rows{};
    for (unsigned y = 0; y < h; ++y) {
        rows[y] = {0, w, flat, 220};
        rows[h + y] = {320, 93, flat, 70};
        rows[2 * h + y] = {512, 171, flat, 50, 0, 3};
        rows[3 * h + y] = {512, 157, flat, 120};
        rows[4 * h + y] = {0, w, flat, 90};
    }
    using M = SceneRasterMode;
    const std::array commands{
        SpriteRasterCommand{0, 0, w, h, 0, 0, 256, 220, 0, M::IndexedSprite, 0},
        SpriteRasterCommand{61, 3, 93, 21, h, 0, 256, 70, 0, M::LitSprite, 1},
        SpriteRasterCommand{37, 5, 171, 17, 2 * h, 0, 256, 50, 0x7bef, M::Warp50, 0},
        SpriteRasterCommand{134, 11, 157, 18, 3 * h, 0, 256, 120, 0, M::IndexedSprite, 0},
        SpriteRasterCommand{0, 0, w, h, 4 * h, 0, 256, 90, 0, M::LitSprite, 1},
    };
    NativeScenePlanes planes{};
    planes.color = base.data();
    planes.pitch = w * sizeof(unsigned short);
    planes.changes.revision = 1;
    SpriteRasterInput input{w, h, {}, {}, std::span(commands).first(4), rows, bytes, palette, {}, planes};
    Dx11SpriteRaster raster;
    const auto green = [](unsigned x, unsigned y) { return x >= 61 && x < 154 && y >= 3 && y < 24; };
    for (unsigned y = 0; y < h; ++y) {
        for (unsigned x = 0; x < w; ++x) {
            const bool occluded = green(x, y);
            unsigned color = occluded ? 0x07e0 : 0xf800;
            if (x >= 37 && x < 208 && y >= 5 && y < 22)
                color = (green(x + 3, y) ? 0x03e0 : 0x7800) + 0x000f;
            if (x >= 134 && y >= 11 && !occluded) color = 0x001f;
            expected[y * w + x] = ((occluded ? 70u : 65535u) << 16) | color;
        }
    }
    static unsigned spans;
    spans = 0;
    Set_Raster_Span_Check([](UINT pixels) noexcept { spans = (spans << 8) | pixels; });
    auto* view = raster.Render(device, context, input);
    Set_Raster_Span_Check(nullptr);
    if (!view || spans != 0x041004 || Compare_Scene_Increment(device, context, *view, input, expected))
        return Fail("Fine/coarse/fine dispatch, overlapping colors and depth");

    // Reuse the same device, buffers and native base. A wide RLE-only frame
    // must revert to the original span and overwrite the previous depth.
    input.commands = std::span(commands).last(1);
    std::fill(expected.begin(), expected.end(), (90u << 16) | 0xf800);
    spans = 0;
    Set_Raster_Span_Check([](UINT pixels) noexcept { spans = pixels; });
    view = raster.Render(device, context, input);
    Set_Raster_Span_Check(nullptr);
    if (!view || spans != 16 || Compare_Scene_Increment(device, context, *view, input, expected))
        return Fail("Wide RLE after a mixed frame");
    return 0;
}

int Check_Native_Scene_Planes(ID3D11Device& device, ID3D11DeviceContext& context)
{
    constexpr unsigned width = 19, height = 11, stride = 22;
    constexpr unsigned first = width + 15, last = width * height - 1;
    constexpr auto pack = [](unsigned z, unsigned rgb) { return (z << 16) | rgb; };
    std::array<unsigned short, stride * height> color;
    color.fill(0xdead); // Padding must never appear in the scene, even in untouched bins.
    std::array<unsigned short, width * height> depth{}, alpha{};
    std::array<unsigned, width * height> pixels{}, packedAlpha{};
    for (unsigned i = 0; i < pixels.size(); ++i) {
        const auto rgb = static_cast<unsigned short>(0x8461 + 37 * i);
        color[i / width * stride + i % width] = rgb;
        depth[i] = static_cast<unsigned short>(i == first + 1 ? 100 : 0xf000 + i);
        alpha[i] = i == first + 2 || i == last ? 17 : 0;
        pixels[i] = pack(depth[i], rgb);
        packedAlpha[i] = alpha[i];
    }

    // Two overlapping sprites straddle x=16. The first writes Z, the second is farther away.
    // The last pixel samples a second palette row without changing its original depth.
    constexpr std::array commands{
        SpriteRasterCommand{15, 1, 3, 1, 0, 0, 256, 0, 0},
        SpriteRasterCommand{15, 1, 3, 1, 1, 0, 256, 0, 0},
        SpriteRasterCommand{18, 10, 1, 1, 2, 0, 256, 0, 0, SceneRasterMode::LitSprite, 0},
    };
    constexpr std::array rows{
        SpriteRasterRow{0, 3, SpriteRasterRow::FlatDepth, 100},
        SpriteRasterRow{3, 3, SpriteRasterRow::FlatDepth, 200},
        SpriteRasterRow{3, 1, SpriteRasterRow::FlatDepth, 200},
    };
    constexpr std::array bytes{0x02010101u, 0x00000202u};
    std::array<unsigned, 768> tables{};
    tables[17] = 256;
    tables[257] = 0xf800;
    tables[258] = 0x07e0;
    tables[513] = 0x001f;
    tables[514] = 0xffe0;
    const SpriteRasterInput packed{width, height, pixels, packedAlpha, commands, rows, bytes, tables};
    SpriteRasterInput native{width, height, {}, {}, commands, rows, bytes, tables};
    native.planes = {color.data(), stride * sizeof(unsigned short), depth, alpha};
    auto original = pixels;
    original[first] = pack(100, 0xf800);
    original[first + 2] = pack(100, 0x001f);
    original[last] = pack(depth[last], 0xffe0);

    Dx11SpriteRaster raster;
    const auto check = [&](const SpriteRasterInput& input, const auto& expected, const char* stage) {
        auto* view = raster.Render(device, context, input);
        if (!view || Compare_Scene_Increment(device, context, *view, input, expected)) return Fail(stage);
        return 0;
    };
    if (check(native, original, "Initial padded native planes")
        || check(packed, original, "Switch from native to packed")
        || check(native, original, "Switch back to native")) return 1;

    auto changed = original;
    // No command touches the lower-left 16x8 bin.
    color[9 * stride + 5] = 0x1234;
    changed[9 * width + 5] = pack(depth[9 * width + 5], 0x1234);
    if (check(native, changed, "Native background color changed")) return 1;
    depth[first] = 99;
    depth[first + 1] = 300;
    changed[first] = pack(99, color[stride + 15]);
    changed[first + 1] = pack(100, 0xf800);
    if (check(native, changed, "Native depth changed under overlapping sprites")) return 1;
    alpha[first + 2] = 0;
    changed[first + 2] = pack(100, 0xf800);
    if (check(native, changed, "Native alpha changed")
        || check(packed, original, "Restore unchanged packed data after native changes")
        || check(native, changed, "Restore changed native data")) return 1;

    auto invalid = native;
    invalid.pixels = pixels;
    if (raster.Render(device, context, invalid)) return Fail("Reject mixed packed and native color");
    invalid = native;
    invalid.alpha = packedAlpha;
    if (raster.Render(device, context, invalid)) return Fail("Reject mixed packed and native alpha");
    invalid = native;
    invalid.planes.color = nullptr;
    if (raster.Render(device, context, invalid)) return Fail("Reject missing native color");
    invalid = native;
    invalid.planes.pitch = width * sizeof(unsigned short) - 1;
    if (raster.Render(device, context, invalid)) return Fail("Reject short native pitch");
    invalid = native;
    invalid.planes.depth = native.planes.depth.first(last);
    if (raster.Render(device, context, invalid)) return Fail("Reject short native depth");
    invalid = native;
    invalid.planes.alpha = native.planes.alpha.first(last);
    if (raster.Render(device, context, invalid)) return Fail("Reject short native alpha");
    if (check(native, changed, "Recover native scene after invalid inputs")) return 1;
    std::puts("Native RGB565, depth and alpha match packed rendering across updates and input switches.");
    return 0;
}

int Check_Scene_Increment(ID3D11Device& device, ID3D11DeviceContext& context, bool warp)
{
    constexpr unsigned width = 128;
    constexpr unsigned height = 96;
    constexpr unsigned primary = 5 * width + 3;
    constexpr unsigned secondary = 79 * width + 105;
    constexpr auto packed = [](unsigned depth, unsigned color) { return (depth << 16) | color; };
    constexpr std::size_t planeBytes = width * height * sizeof(unsigned);
    std::array<unsigned, width * height> pixels;
    for (unsigned i = 0; i < pixels.size(); ++i) {
        pixels[i] = packed(300 + i % 64, 0x0020 + (i * 37) % 0xffdf);
    }
    std::array<unsigned, pixels.size()> alpha{};
    std::array commands{
        SpriteRasterCommand{3, 5, 1, 1, 0, 0, 256, 0, 0},
        SpriteRasterCommand{105, 79, 1, 1, 2, 0, 256, 0, 0},
    };
    constexpr SpriteRasterCommand light{3, 5, 1, 1, 3, 0, 0, 0, 0, SceneRasterMode::Spotlight, 0};
    constexpr std::array rows{
        SpriteRasterRow{0, 1, SpriteRasterRow::FlatDepth, 100},
        SpriteRasterRow{1, 1, SpriteRasterRow::FlatDepth, 200},
        SpriteRasterRow{0, 1, SpriteRasterRow::FlatDepth, 150},
        SpriteRasterRow{2, 1, SpriteRasterRow::FlatDepth},
    };
    constexpr std::array bytes{0x0201u};
    std::array<unsigned, 768> tables{};
    tables[17] = 256;
    tables[257] = 0xf800;
    tables[258] = 0x07e0;
    tables[514] = 0x001f;

    Dx11SpriteRaster raster;
    SpriteRasterInput input{width, height, pixels, alpha, commands, rows, bytes, tables};
    auto expected = pixels;
    auto render = [&](const char* stage, ID3D11Device& owner, ID3D11DeviceContext& immediate) {
        sceneUploadBytes = {};
        sceneUploadCalls = {};
        Set_Scene_Upload_Check(Count_Scene_Upload);
        auto* view = raster.Render(owner, immediate, input);
        Set_Scene_Upload_Check(nullptr);
        std::printf("Scene increment %s: base %zu bytes (%u calls), alpha %zu bytes (%u calls)\n", stage,
            sceneUploadBytes[0], sceneUploadCalls[0], sceneUploadBytes[1], sceneUploadCalls[1]);
        if (!view) return Fail("Render incremental scene");
        return Compare_Scene_Increment(owner, immediate, *view, input, expected);
    };
    auto check = [&](const char* stage, std::size_t baseBytes, std::size_t alphaBytes) {
        if (render(stage, device, context)) return 1;
        if (sceneUploadBytes != std::array{baseBytes, alphaBytes}) return Fail("Unexpected scene upload size");
        return 0;
    };

    expected[primary] = packed(100, 0xf800);
    expected[secondary] = packed(150, 0xf800);
    if (check("initial", planeBytes, planeBytes) || check("unchanged", 0, 0)) return 1;

    // Reject only the spare capacity for the first growth, then both attempts
    // for the next one. The smaller valid scene must survive the failed resize.
    std::array<unsigned, 770> grown{};
    std::copy(tables.begin(), tables.end(), grown.begin());
    static unsigned attempts;
    attempts = 0;
    Set_Batch_Buffer_Check([](UINT bytes) noexcept -> HRESULT {
        ++attempts;
        return bytes > 769 * sizeof(unsigned) ? E_OUTOFMEMORY : S_OK;
    });
    input.tables = std::span(grown).first(769);
    if (check("exact-size retry", 0, 0) || attempts != 2) return Fail("Retry without spare capacity");
    input.tables = grown;
    if (raster.Render(device, context, input) || attempts != 4) return Fail("Reject exhausted table allocation");
    Set_Batch_Buffer_Check(nullptr);
    input.tables = tables;
    if (check("after resource exhaustion", 0, 0)) return 1;
    input.tables = grown;
    if (check("memory available again", 0, 0)) return 1;
    input.tables = tables;

    // Remove the second sprite and let a farther sprite replace the nearer first one.
    input.commands = std::span(commands).first(1);
    commands[0].firstRow = 1;
    expected[primary] = packed(200, 0x07e0);
    expected[secondary] = pixels[secondary];
    if (check("removed and replaced commands", 0, 0)) return 1;

    constexpr unsigned dirtyRows = 32;
    for (unsigned y = 16; y < 16 + dirtyRows; ++y) {
        for (unsigned x = 20; x < 23; ++x) {
            const unsigned i = y * width + x;
            pixels[i] ^= 0x07e0;
        }
    }
    pixels[primary] = packed(50, pixels[primary] & 0xffffu);
    expected = pixels;
    if (render("local color and depth changes", device, context)) return 1;
    if (!sceneUploadBytes[0] || sceneUploadBytes[0] > planeBytes / 2 || sceneUploadBytes[1]
        || sceneUploadCalls[0] >= dirtyRows) return Fail("Local base changes should use grouped partial uploads");

    pixels[primary] = packed(350, pixels[primary] & 0xffffu);
    expected[primary] = packed(200, 0x07e0);
    if (check("depth only", sizeof(unsigned), 0)) return 1;

    alpha[primary] = 17;
    expected[primary] = packed(200, 0x001f);
    if (check("alpha only", 0, sizeof(unsigned))) return 1;

    // A zero-mask spotlight exercises a valid scene with no alpha input.
    input.commands = std::span(&light, 1);
    input.alpha = {};
    expected = pixels;
    if (check("alpha absent", 0, 0)) return 1;

    input.commands = std::span(commands).first(1);
    input.alpha = alpha;
    expected[primary] = packed(200, 0x001f);
    if (check("alpha reappears", 0, planeBytes)) return 1;

    // Keep the area fixed so the old buffers can be reused even though the layout has changed.
    input.width = height;
    input.height = width;
    expected = pixels;
    expected[5 * input.width + 3] = packed(200, 0x07e0);
    if (check("dimensions changed", planeBytes, planeBytes)) return 1;

    const auto validPixels = input.pixels;
    input.pixels = validPixels.first(validPixels.size() - 1);
    sceneUploadBytes = {};
    sceneUploadCalls = {};
    Set_Scene_Upload_Check(Count_Scene_Upload);
    auto* rejected = raster.Render(device, context, input);
    Set_Scene_Upload_Check(nullptr);
    if (rejected || sceneUploadCalls[0] || sceneUploadCalls[1]) return Fail("Reject incomplete scene without uploading");
    input.pixels = validPixels;
    if (check("recovery after invalid input", 0, 0)) return 1;

    ComPtr<ID3D11Device> otherDevice;
    ComPtr<ID3D11DeviceContext> otherContext;
    const HRESULT result = D3D11CreateDevice(nullptr, warp ? D3D_DRIVER_TYPE_WARP : D3D_DRIVER_TYPE_HARDWARE,
        nullptr, D3D11_CREATE_DEVICE_SINGLETHREADED, nullptr, 0, D3D11_SDK_VERSION,
        otherDevice.GetAddressOf(), nullptr, otherContext.GetAddressOf());
    if (FAILED(result)) return Fail("Create replacement scene device", result);
    if (render("device replacement", *otherDevice.Get(), *otherContext.Get())) return 1;
    if (sceneUploadBytes != std::array{planeBytes, planeBytes}) return Fail("Rebuild both scene planes on device change");
    if (!warp) {
        ComPtr<ID3D11Device> software;
        ComPtr<ID3D11DeviceContext> softwareContext;
        const auto created = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr,
            D3D11_CREATE_DEVICE_SINGLETHREADED, nullptr, 0, D3D11_SDK_VERSION, &software, nullptr, &softwareContext);
        if (FAILED(created) || render("temporary WARP", *software.Get(), *softwareContext.Get()) ||
            FAILED(Dx11Presenter::Probe_Hardware()) || render("restored hardware", device, context) ||
            sceneUploadBytes != std::array{planeBytes, planeBytes}) return Fail("Restore hardware after WARP");
    }

    std::puts("Incremental scene RGB565 and depth comparisons passed.");
    return 0;
}

int CheckSpritePresentation(Dx11Presenter& presenter, Rgb565FrameView input)
{
    constexpr std::array<unsigned, 6> pixels{0xfffff800, 0xffff07e0, 0xffff001f,
        0xffff0000, 0xffff7bef, 0xffffffff};
    constexpr std::array<unsigned, 6> alpha{};
    constexpr std::array commands{SpriteRasterCommand{1, 1, 1, 1, 0, 0, 256, 5, 0}};
    constexpr std::array rows{SpriteRasterRow{0, 1, 1}};
    constexpr std::array bytes{1u};
    std::array<unsigned, 512> tables{};
    tables[257] = 0x07e0;
    const SpriteRasterInput scene{3, 2, pixels, alpha, commands, rows, bytes, tables};

    // Only a valid request that depends on an unavailable previous output
    // can be retried with the retained overlay expanded into commands.
    constexpr std::array<unsigned short, 6> base{};
    constexpr std::array identity{SpriteRasterCommand::Base_Update(0, 0, 0)};
    SpriteRasterInput retained{3, 2, {}, {}, identity, rows, {}, {}};
    retained.planes = {base.data(), 6, {}, {}, {2, 1}};
    retained.planes.keepColor = {1, 1, 3, 2};
    if (presenter.Submit_Sprite_Scene(retained) != Dx11Presenter::MissingSpriteOutput)
        return Fail("Unrecognized missing retained output");
    retained.commands = {};
    const auto invalid = presenter.Submit_Sprite_Scene(retained);
    if (!FAILED(invalid) || invalid == Dx11Presenter::MissingSpriteOutput)
        return Fail("Invalid input requested a retained overlay retry");

    HRESULT result = presenter.Submit_Sprite_Scene(scene);
    if (FAILED(result) || result == S_FALSE) return Fail("Submit a GPU-resident scene", result);
    result = presenter.Redraw();
    if (FAILED(result) || result == S_FALSE) return Fail("Redraw a GPU-resident scene", result);

    if (presenter.Resize(0, 0) != S_FALSE || presenter.Redraw() != S_FALSE) {
        return Fail("Suspend a GPU-resident scene");
    }
    result = presenter.Resize(224, 160);
    if (FAILED(result)) return Fail("Restore a GPU-resident scene", result);
    result = presenter.Redraw();
    if (FAILED(result) || result == S_FALSE) return Fail("Redraw a retained GPU-resident scene", result);

    result = presenter.Submit(input);
    if (FAILED(result) || result == S_FALSE) return Fail("Switch back to a software frame", result);
    result = presenter.Redraw();
    if (FAILED(result) || result == S_FALSE) return Fail("Redraw after switching to a software frame", result);
    std::puts("GPU-resident scene retention, suspension, and software-frame switching passed.");
    return 0;
}

int CheckAdapter(ID3D11Device& device, Dx11Driver driver, GpuPreference preference)
{
    ComPtr<IDXGIDevice> dxgi;
    ComPtr<IDXGIAdapter> adapter;
    ComPtr<IDXGIAdapter1> actual;
    DXGI_ADAPTER_DESC1 desc{};
    if (FAILED(device.QueryInterface(IID_PPV_ARGS(&dxgi))) || FAILED(dxgi->GetAdapter(&adapter))
        || FAILED(adapter.As(&actual)) || FAILED(actual->GetDesc1(&desc))) return Fail("Query presentation adapter");
    const bool warp = driver == Dx11Driver::WarpOnly;
    const bool lowPower = preference == GpuPreference::MinimumPower;
    std::printf("DX11 %s: %ls [%04X:%04X]\n", warp ? "warp" : lowPower ? "power-saving" : "high-performance",
        desc.Description, desc.VendorId, desc.DeviceId);
    if (warp != bool(desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE)) return Fail("Wrong driver type");
    ComPtr<IDXGIFactory6> factory;
    if (!warp && SUCCEEDED(actual->GetParent(IID_PPV_ARGS(&factory)))) {
        ComPtr<IDXGIAdapter1> preferred;
        const auto order = lowPower ? DXGI_GPU_PREFERENCE_MINIMUM_POWER : DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE;
        DXGI_ADAPTER_DESC1 expected{};
        if (SUCCEEDED(factory->EnumAdapterByGpuPreference(0, order, IID_PPV_ARGS(&preferred)))
            && SUCCEEDED(preferred->GetDesc1(&expected))
            && !(expected.Flags & (DXGI_ADAPTER_FLAG_SOFTWARE | DXGI_ADAPTER_FLAG_REMOTE))
            && (desc.AdapterLuid.HighPart != expected.AdapterLuid.HighPart
                || desc.AdapterLuid.LowPart != expected.AdapterLuid.LowPart)) return Fail("Unexpected DXGI adapter LUID");
    }
    return 0;
}

int CheckWindowPresenter(Dx11Driver driver, Rgb565FrameView input)
{
    const HINSTANCE instance = GetModuleHandleW(nullptr);
    WNDCLASSW info{};
    info.lpfnWndProc = DefWindowProcW;
    info.hInstance = instance;
    info.lpszClassName = L"YR_DX11_Check";
    if (!RegisterClassW(&info)) return Fail("Register test window");
    const HWND window = CreateWindowW(info.lpszClassName, L"YR DX11 check", WS_OVERLAPPEDWINDOW,
        0, 0, 256, 192, nullptr, nullptr, instance, nullptr);
    if (!window) return Fail("Create test window");

    const int code = [&] {
        Dx11Presenter presenter;
        if (presenter.Initialize(nullptr, driver) != E_INVALIDARG) return Fail("Reject invalid HWND");
        HRESULT result = presenter.Initialize(window, driver);
        if (FAILED(result)) return Fail("Create flip-model swap chain", result);
        if (presenter.Redraw() != S_FALSE) return Fail("Redraw without a frame");

        ID3D11Device* device = nullptr;
        ID3D11DeviceContext* context = nullptr;
        if (!presenter.Get_Device(device, context) || CheckAdapter(*device, driver, GpuPreference::HighPerformance)) return 1;
        if (device->GetFeatureLevel() >= D3D_FEATURE_LEVEL_11_0 && CheckSpritePresentation(presenter, input)) return 1;

        result = presenter.Submit(input);
        if (FAILED(result)) return Fail("Submit to HWND", result);
        if (presenter.Resize(0, 0) != S_FALSE || presenter.Redraw() != S_FALSE) {
            return Fail("Suspend presentation at zero client size");
        }
        if (presenter.Submit(input) != S_FALSE) return Fail("Accept frame while suspended");

        for (const UINT width : {128u, 224u, 320u}) {
            result = presenter.Resize(width, 160);
            if (FAILED(result)) return Fail("Resize swap chain", result);
            result = presenter.Redraw();
            if (FAILED(result) || result == S_FALSE) return Fail("Redraw retained frame", result);
        }

        presenter.Reset();
        if (presenter.Submit(input) != E_UNEXPECTED) return Fail("Reject submit after reset");
        result = presenter.Initialize(window, driver, GpuPreference::MinimumPower);
        if (FAILED(result)) return Fail("Reinitialize on the same HWND", result);
        if (!presenter.Get_Device(device, context) || CheckAdapter(*device, driver, GpuPreference::MinimumPower)) return 1;
        result = presenter.Submit(input);
        if (FAILED(result)) return Fail("Present after reinitializing", result);
        return 0;
    }();

    DestroyWindow(window);
    UnregisterClassW(info.lpszClassName, instance);
    return code;
}

// Start on an unaligned address and use an odd pitch. The padding is nonzero.
alignas(std::uint16_t) constexpr std::array<std::uint8_t, 19> PaddedRgb565Input{
    0xff, 0x00, 0xf8, 0xe0, 0x07, 0x1f, 0x00, 0x55, 0xaa, 0xff,
    0x00, 0x00, 0xef, 0x7b, 0xff, 0xff, 0x55, 0xaa, 0xff,
};

int CheckAllRgb565(Dx11FrameRenderer& renderer, ID3D11Device& device, ID3D11DeviceContext& context)
{
    constexpr UINT width = 256;
    constexpr UINT height = 256;
    std::vector<std::uint16_t> source(width * height);
    std::vector<std::uint32_t> expected(source.size());
    for (std::uint32_t color = 0; color < source.size(); ++color) {
        source[color] = static_cast<std::uint16_t>(color);
        const auto red = color / 2048;
        const auto green = color / 32 % 64;
        const auto blue = color % 32;
        expected[color] = 0xff000000u | ((red * 8 + red / 4) << 16)
            | ((green * 4 + green / 16) << 8) | (blue * 8 + blue / 4);
    }

    constexpr UINT full = width * height;
    const Rgb565FrameView input{source.data(), width, height, width * sizeof(source[0])};
    const auto check = [&](FrameDamage dirty, UINT pixels) {
        UINT actual{};
        return SUCCEEDED(renderer.Upload(device, context, input, dirty, &actual)) && actual == pixels
            && !CompareDraw(renderer, device, context, width, height, expected.data());
    };
    PendingFrameDamage pending;
    if (!check(pending.Take(), full)) return Fail("Upload all RGB565 colors");

    // The gap spans almost the entire frame. Deliberately leave an
    // unreported change there until the unknown-damage submission.
    std::swap(source.front(), source.back());
    std::swap(expected.front(), expected.back());
    source[full / 2] = 0xffff;
    pending.Add({0, 0, 1, 1});
    pending.Add({255, 255, 256, 256});
    pending.Add({0, 0, 2, 1});
    const auto corners = pending.Take();
    if (!corners.second || !check(corners, 3) || !check(pending.Take(), 0))
        return Fail("Sparse corners, third write and retained redraw");
    pending.Merge(corners);
    pending.Invalidate();
    pending.Merge(corners);
    expected[full / 2] = 0xffffffff;
    if (!check(pending.Take(), full)) return Fail("Unknown damage lost during split writes");
    source[full / 2] = 0;
    expected[full / 2] = 0xff000000;
    pending.Add({0, 0, 1, 1});
    pending.Add({255, 255, 257, 256});
    if (!check(pending.Take(), full)) return Fail("Out-of-bounds second rectangle");
    renderer.Invalidate_Base();
    if (!check(corners, full)) return Fail("Rebuild before split upload");
    std::fill(source.begin(), source.end(), 0);
    std::fill(expected.begin(), expected.end(), 0xff000000);
    const auto black = FrameDamage::Black(width, height);
    if (!check(black, 0) || !check(FrameDamage::Unchanged_Copy(), 0))
        return Fail("GPU black clear and redraw");
    source.back() = 0x001f;
    expected.back() = 0xff0000ff;
    const auto last = FrameDamage::Region({255, 255, 256, 256});
    if (!check(last, 1)) return Fail("Retain clear outside new region");
    if (!check(black.With(last), full) || !check(last.With(black), full)
        || !check(FrameDamage::Black(width - 1, height), full))
        return Fail("Conflicting or mismatched clear must restore pixels");
    pending.Invalidate();
    pending.Merge(black);
    if (!check(pending.Take(), full)) return Fail("Clear must not mask unknown damage");
    renderer.Invalidate_Base();
    if (!check(black, full)) return Fail("Invalid base must not trust clear");
    std::puts("RGB565 corner updates 3/65536 pixels, redraw 0, unknown, invalid and rebuilt 65536 each.");
    return 0;
}

int CheckLargePitch(Dx11FrameRenderer& renderer, ID3D11Device& device, ID3D11DeviceContext& context)
{
    constexpr std::size_t pitch = std::size_t{1} << 32;
    constexpr std::uint16_t top = 0xf800;
    constexpr std::uint16_t bottom = 0x001f;
    // Reserve the address range and commit only the pages containing the two rows.
    auto* source = static_cast<std::byte*>(VirtualAlloc(nullptr, pitch + sizeof(bottom), MEM_RESERVE, PAGE_NOACCESS));
    if (!source) return Fail("Reserve address space for a large RGB565 pitch", HRESULT_FROM_WIN32(GetLastError()));
    if (!VirtualAlloc(source, sizeof(top), MEM_COMMIT, PAGE_READWRITE)
        || !VirtualAlloc(source + pitch, sizeof(bottom), MEM_COMMIT, PAGE_READWRITE)) {
        const DWORD error = GetLastError();
        VirtualFree(source, 0, MEM_RELEASE);
        return Fail("Commit RGB565 rows", HRESULT_FROM_WIN32(error));
    }
    std::memcpy(source, &top, sizeof(top));
    std::memcpy(source + pitch, &bottom, sizeof(bottom));
    const HRESULT result = renderer.Upload(device, context, {source, 1, 2, pitch});
    VirtualFree(source, 0, MEM_RELEASE);
    if (FAILED(result)) return Fail("Upload RGB565 with pitch wider than UINT", result);

    constexpr std::array<std::uint32_t, 2> expected{0xffff0000, 0xff0000ff};
    return CompareDraw(renderer, device, context, 1, 2, expected.data());
}

int CheckBattlePresentation(Dx11FrameRenderer& renderer, ID3D11Device& device, ID3D11DeviceContext& context)
{
    using namespace WindowPresentation;
    // A partly padded canvas, a wider battlefield, both sidebar positions,
    // and a client whose aspect differs from the physical HUD.
    constexpr SIZE logical{17, 11}, client{31, 24};
    const RECT viewport = Fit_Viewport(client, logical);
    constexpr unsigned short key = 0xf81f;
    for (const LONG left : {0L, 4L}) for (const SIZE world : {SIZE{7, 5}, SIZE{23, 17}}) {
        const SIZE source{4 + (std::max)(13L, world.cx), 2 + (std::max)(9L, world.cy)};
        const RECT dest{left, 0, left + 13, 9};
        const BattlePresentation layout{source, logical, {left, 0, left + world.cx, world.cy}, dest};
        Set_Battle_Presentation(layout);
        if (!battlePresentation.Matches(source.cx, source.cy) || battlePresentation.Matches(source.cx + 1, source.cy))
            return Fail("Battle source dimensions");
        std::vector<unsigned short> pixels(source.cx * source.cy);
        std::vector<unsigned> packed(pixels.size());
        for (unsigned i = 0; i < pixels.size(); ++i) {
            pixels[i] = static_cast<unsigned short>(i * 191u);
            packed[i] = (32767u << 16) | pixels[i];
        }
        if (FAILED(renderer.Upload(device, context, {pixels.data(), UINT(source.cx), UINT(source.cy),
            source.cx * sizeof(unsigned short)}))) return Fail("Upload battle source");
        ComPtr<ID3D11ShaderResourceView> scene;
        if (device.GetFeatureLevel() >= D3D_FEATURE_LEVEL_11_0) {
            D3D11_BUFFER_DESC desc{};
            desc.ByteWidth = UINT(packed.size() * sizeof(unsigned));
            desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
            desc.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
            desc.StructureByteStride = sizeof(unsigned);
            D3D11_SUBRESOURCE_DATA data{packed.data()};
            ComPtr<ID3D11Buffer> buffer;
            if (FAILED(device.CreateBuffer(&desc, &data, buffer.GetAddressOf())) ||
                FAILED(device.CreateShaderResourceView(buffer.Get(), nullptr, scene.GetAddressOf())))
                return Fail("Create packed battle source");
        }
        std::array<unsigned short, 8> lower{0xf800, key, 0x07e0, 0, key, 0x001f, 0xf800, 0};
        const std::array<unsigned short, 4> upper{0xffff, key, key, 0xffff};
        Set_Battle_Hud(lower.data(), 8, {11, 8, 14, 10}, 0);
        Set_Battle_Hud(upper.data(), 4, {12, 8, 14, 10}, 3);
        // A compact top-right panel must leave the pixels just below it intact,
        // including on retained redraw and after returning to the normal HUD.
        const std::array<unsigned short, 4> radar{0xf800, 0x07e0, 0x001f, 0xffff};
        Set_Battle_Hud(radar.data(), 4, {15, 0, 17, 2}, BattleHud::RadarSlot);
        Set_Battle_Hud(radar.data(), 4, {15, 3, 17, 5}, BattleHud::DrawerSlot);
        std::array<unsigned, client.cx * client.cy> expected{};
        for (unsigned phase = 0; phase < 12; ++phase) {
            battlePresentation.drawerWidth = phase < 2 ? 2 - phase : 0;
            battlePresentation.radarLift = phase == 1 ? 1 : 0;
            if (phase == 1) {
                lower[0] = 0x001f;
                Set_Battle_Hud(lower.data(), 8, {11, 8, 14, 10});
                Set_Battle_Hud(upper.data(), 1, {12, 8, 14, 10}, 3); // invalid pitch removes a layer
            }
            if (phase == 2) {
                Clear_Battle_Hud();
                battlePresentation.outside = {2, 3};
            }
            if (phase == 3) battlePresentation.crop = {2, 1, world.cx - 1, world.cy - 1};
            if (phase >= 4) {
                battlePresentation.panelWidth = 2;
                battlePresentation.shift = phase >= 6 ? 0 : phase - 3;
                Set_Battle_Hud(radar.data(), 4, {15, 0, 17, 2}, BattleHud::RadarSlot);
            }
            if (phase == 7) battlePresentation.image = {2,0,10,9};
            if (phase == 8) battlePresentation.image = {0,1,13,7};
            if (phase == 9 && !Set_Battle_Shake(source, dest, {2, -1})) return Fail("Positive shake");
            if (phase == 10 && !Set_Battle_Shake(source, dest, {-1, 2})) return Fail("Negative shake");
            if (phase == 11) Clear_Battle_Shake();
            for (LONG y = 0; y < client.cy; ++y) for (LONG x = 0; x < client.cx; ++x) {
                auto& pixel = expected[y * client.cx + x];
                const auto hit = Map_Viewport_Point(viewport, logical, {x, y});
                if (!hit.inside) { pixel = 0xff000000; continue; }
                const auto p = hit.logical;
                POINT src = p;
                if (PtInRect(&dest, p)) {
                    src = Map_Viewport_Point(dest, world, p).logical;
                    if (phase >= 3) {
                        POINT moved{p.x + LONG(battlePresentation.shift), p.y};
                        if (moved.x >= dest.right) {
                            if (p.x >= 15 && p.y < 2)
                                pixel = p.y ? (p.x == 15 ? 0xff0000ff : 0xffffffff)
                                            : (p.x == 15 ? 0xffff0000 : 0xff00ff00);
                            else pixel = 0xff10141d;
                            continue;
                        }
                        auto target = dest;
                        if (phase >= 7) {
                            target = battlePresentation.image;
                            OffsetRect(&target, left, 0);
                            const bool within = PtInRect(&target, moved);
                            if (phase == 9) { moved.x -= 2; moved.y++; }
                            if (phase == 10) { moved.x++; moved.y -= 2; }
                            if (!within || !PtInRect(&target, moved)) {
                                pixel = p.x >= 15 && p.y < 2 ?
                                    (p.y ? (p.x == 15 ? 0xff0000ff : 0xffffffff)
                                         : (p.x == 15 ? 0xffff0000 : 0xff00ff00)) : 0xff000000;
                                continue;
                            }
                        }
                        src = Map_Viewport_Point(target, {world.cx - 3, world.cy - 2}, moved).logical;
                        src.x += 2;
                        src.y++;
                    }
                    if (phase >= 2 && !(phase >= 4 && p.x >= 15 && p.y < 2) &&
                        (src.x < 1 || src.x >= world.cx - 1 || src.y < 1 || src.y >= world.cy - 2)) {
                        pixel = 0xff000000;
                        continue;
                    }
                    src.x += left;
                } else if (p.x >= dest.right) src.x += source.cx - logical.cx;
                else if (p.x >= left) src.y += world.cy - 9;
                unsigned c = pixels[src.y * source.cx + src.x];
                const int radarY = p.y + int(battlePresentation.radarLift);
                if ((phase < 2 || phase >= 4) && p.x >= 15 && radarY < 2) c = radar[radarY * 2 + p.x - 15];
                if (phase < 2 && p.x >= 15 + LONG(phase) && p.y >= 3 && p.y < 5)
                    c = radar[(p.y - 3) * 2 + p.x - 15 - phase];
                if (phase < 2 && p.x >= 11 && p.x < 14 && p.y >= 8 && p.y < 10) {
                    const auto under = lower[(p.y - 8) * 4 + p.x - 11];
                    if (under != key) c = under;
                    if (!phase && p.x >= 12 && upper[(p.y - 8) * 2 + p.x - 12] != key) c = 0xffff;
                }
                const unsigned r = c >> 11, g = (c >> 5) & 63u, b = c & 31u;
                pixel = 0xff000000 | ((r * 8 + r / 4) << 16) | ((g * 4 + g / 16) << 8) | (b * 8 + b / 4);
            }
            if (CompareDraw(renderer, device, context, client.cx, client.cy, expected.data(), nullptr, battlePresentation)
                || (scene && CompareDraw(renderer, device, context, client.cx, client.cy, expected.data(),
                    scene.Get(), battlePresentation))) return Fail("Battle viewport, HUD, or input mismatch");
        }
        Set_Battle_Hud(lower.data(), 8, {11, 8, 14, 10});
        auto invalid = layout;
        invalid.crop = {0, 1, world.cx + 1, world.cy};
        Set_Battle_Presentation(invalid);
        if (battlePresentation.Matches(source.cx, source.cy)) return Fail("Out-of-bounds zoom crop");
        Set_Battle_Presentation();
        if (battleHud.mask || battlePresentation.Matches(source.cx, source.cy)) return Fail("Clear battle layout");
    }
    // An unzoomed game has no published camera layout. Only the 2x2 world
    // moves, including on a retained redraw. A menu reset cancels the shift.
    constexpr unsigned short native[]{0xf800,0x07e0,0xffff, 0x001f,0xffff,0xf800, 0x07e0,0x001f,0xffff};
    constexpr unsigned k = 0xff000000, r = 0xffff0000, g = 0xff00ff00, b = 0xff0000ff, w = 0xffffffff;
    constexpr unsigned shifted[]{k,b,w, k,k,r, g,b,w};
    constexpr unsigned rest[]{r,g,w, b,w,r, g,b,w};
    if (FAILED(renderer.Upload(device, context, {native, 3, 3, 6})) ||
        Set_Battle_Shake({3,3}, {0,0,4,2}, {1,-1}) ||
        !Set_Battle_Shake({3,3}, {0,0,2,2}, {1,-1}) || battlePresentation.source.cx ||
        CompareDraw(renderer, device, context, 3, 3, shifted, nullptr, Frame_Layout()) ||
        CompareDraw(renderer, device, context, 3, 3, shifted, nullptr, Frame_Layout()))
        return Fail("Native shake or retained redraw");
    Set_Battle_Presentation();
    if (CompareDraw(renderer, device, context, 3, 3, rest, nullptr, Frame_Layout()))
        return Fail("Shake persisted across menu reset");

    // At 50%, four world texels contribute equally. Neither the sidebar
    // nor the command bar may be filtered or sampled by the battlefield.
    const unsigned short samples[]{0x1000, 0x0080, 0xf800, 0x0002, 0, 0x001f, 0xffff, 0, 0};
    BattlePresentation reduced{{3, 3}, {2, 2}, {0, 0, 2, 2}, {0, 0, 1, 1}};
    reduced.smoothDownscale = true;
    const uint32_t filtered[]{0xff040404, 0xffff0000, 0xffffffff, 0xff0000ff};
    if (FAILED(renderer.Upload(device, context, {samples, 3, 3, 6})) ||
        CompareDraw(renderer, device, context, 2, 2, filtered, nullptr, reduced))
        return Fail("Battlefield-only downsampling");
    std::puts("Battle zoom, sidebar, bar, keyed HUD and mouse sampling passed.");
    return 0;
}

int CheckDelayedHud(Dx11FrameRenderer& renderer, ID3D11Device& device, ID3D11DeviceContext& context)
{
    constexpr auto slot = BattleHud::SubtitleSlot;
    constexpr unsigned short background[8]{};
    unsigned short text[6]{0xffff, 0x001f, 0xdead, 0xf800, 0x07e0, 0xdead};
    Set_Battle_Presentation({{4, 2}, {4, 2}, {0,0,4,2}, {0,0,4,2}});
    Set_Battle_Hud(text, 6, {1,0,3,2}, slot);
    battlePresentation.drawerWidth = 2;
    battlePresentation.radarLift = 1;
    BattleHudFrame frame;
    if (!frame.Capture(BattleHudView::Current()) || frame.CopiedBytes() != 8 ||
        frame.View().layers[slot].pitch != 4 || frame.View().layers[slot].data == text)
        return Fail("Copy only active HUD rectangles");
    battleHud.layers[slot].opacity = 450;
    if (!frame.Capture(BattleHudView::Current()) || frame.CopiedBytes() ||
        frame.View().layers[slot].opacity != 450) return Fail("Update HUD opacity without copying text");
    battleHud.layers[slot].opacity = 1000;
    if (!frame.Capture(BattleHudView::Current()) || frame.CopiedBytes()) return Fail("Reuse subtitle image");
    Set_Battle_Presentation();
    std::fill_n(text, 6, 0xf81f);
    constexpr std::uint32_t b = 0xff000000;
    constexpr std::uint32_t expected[]{b, 0xffffffff, 0xff0000ff, b, b, 0xffff0000, 0xff00ff00, b};
    if (frame.View().drawerWidth != 2 || frame.View().radarLift != 1 ||
        FAILED(renderer.Upload(device, context, {background, 4, 2, 8})) ||
        CompareDraw(renderer, device, context, 4, 2, expected, nullptr, {}, {}, &frame.View()))
        return Fail("Draw HUD after producer clears layout and pixels");
    BattleHud over{};
    over.mask = 1u << slot;
    over.layers[slot] = {text, 8192, {0,0,4096,2049}, 17};
    if (frame.Capture({over.layers, over.mask, {4096,2049}}) || frame.View().mask)
        return Fail("Decline oversized HUD before reading pixels");
    if (!frame.Capture(BattleHudView::Current()) || frame.View().mask || frame.CopiedBytes())
        return Fail("Retire hidden HUD");
    std::puts("PASS HUD snapshot: padded rows, delayed pixels, opacity, crop, budget and reset.");
    return 0;
}

int CheckTooltipBackdrop(Dx11FrameRenderer& renderer, ID3D11Device& device, ID3D11DeviceContext& context)
{
    if (CheckDelayedHud(renderer, device, context)) return 1;
    constexpr unsigned short key = 0xf81f;
    constexpr unsigned short scene[]{0xf800, 0, 0, 0, 0, 0, 0xf800};
    constexpr unsigned short white[]{0xffff};
    constexpr unsigned short tip[]{0x001f, key, key, key, key};
    constexpr auto slot = BattleHud::TooltipSlot;
    constexpr std::uint32_t red = 0xffff0000, black = 0xff000000, blue = 0xff0000ff;
    Set_Battle_Presentation();
    battleHud.native = {7,1};
    if (FAILED(renderer.Upload(device, context, {scene, 7, 1, 14}))) return Fail("Upload native HUD test");
    Set_Battle_Hud(white, 2, {3,0,4,1}, BattleHud::LightingSlot);
    Set_Battle_Hud(tip, 2, {1,0,2,1}, BattleHud::PerformanceSlot, 50);
    const std::uint32_t native[]{red, blue, black, 0xffffffff, black, black, red};
    if (battlePresentation.source.cx || !battleHud.MatchesNative(7,1) || battleHud.MatchesNative(6,1) ||
        CompareDraw(renderer, device, context, 7, 1, native)) return Fail("Native diagnostic overlays");
    Set_Battle_Hud(white, 2, {5,0,6,1}, BattleHud::SidebarBalanceSlot);
    const std::uint32_t sidebar[]{red, blue, black, 0xffffffff, black, 0xffffffff, red};
    if (CompareDraw(renderer, device, context, 7, 1, sidebar)) return Fail("Native sidebar balance");
    Set_Battle_Hud(tip, 10, {1,0,6,1}, slot, 100);
    const std::uint32_t nativeTip[]{red, blue, black, black, black, black, red};
    if (battlePresentation.source.cx || !(battleHud.mask & (1u << slot)) ||
        CompareDraw(renderer, device, context, 7, 1, nativeTip)) return Fail("Native tooltip above world and HUD");
    battleHud.mask = 0;
    const std::uint32_t clean[]{red, black, black, black, black, black, red};
    if (CompareDraw(renderer, device, context, 7, 1, clean)) return Fail("Hide overlays without repainting terrain");
    Set_Battle_Presentation({{7,1}, {7,1}, {0,0,7,1}, {0,0,7,1}});
    if (FAILED(renderer.Upload(device, context, {scene, 7, 1, 14}))) return Fail("Upload tooltip test");
    Set_Battle_Hud(tip, 2, {3,0,4,1}, BattleHud::RadarSlot);
    Set_Battle_Hud(white, 2, {3,0,4,1}, BattleHud::SidebarBalanceSlot);
    const std::uint32_t radarBalance[]{red, black, black, 0xffffffff, black, black, red};
    if (CompareDraw(renderer, device, context, 7, 1, radarBalance)) return Fail("Balance above radar");
    battleHud.mask = 0;
    Set_Battle_Hud(white, 2, {3,0,4,1}, 2);
    Set_Battle_Hud(tip, 10, {1,0,6,1}, slot);
    auto& layer = battleHud.layers[slot];
    // The impulse comes from an earlier HUD layer. The blue text stays sharp,
    // and the two red end caps are never sampled or changed.
    layer.backdropBlur = 5.0f / 3;
    const std::uint32_t filtered[]{red, blue, 0xff303030, 0xff404040, 0xff303030, 0xff202020, red};
    if (CompareDraw(renderer, device, context, 7, 1, filtered)) return Fail("Blur local tooltip");
    layer.backdropBlur *= 7.0f / 11;
    const std::uint32_t scaled[]{
        black, black, black, black, black, black, black, black, black, black, black,
        red, red, blue, 0xff202020, 0xff303030, 0xff404040, 0xff303030, 0xff202020, 0xff0c0c0c, red, red,
        black, black, black, black, black, black, black, black, black, black, black};
    if (CompareDraw(renderer, device, context, 11, 3, scaled)) return Fail("Scale tooltip clip");
    layer.backdropBlur = 0;
    const std::uint32_t unfiltered[]{red, blue, black, 0xffffffff, black, black, red};
    if (CompareDraw(renderer, device, context, 7, 1, unfiltered)) return Fail("Disable tooltip blur");
    layer.backdropOpacity = 100;
    layer.backdropRGB = 0x123456;
    constexpr std::uint32_t tint = 0xff123456;
    const std::uint32_t tinted[]{red, blue, tint, tint, tint, tint, red};
    if (CompareDraw(renderer, device, context, 7, 1, tinted)) return Fail("Opaque tooltip tint");

    // Replay a retained #FF3333 tooltip after its original storage is gone.
    // The two edge samples must have equal blue and green, never key magenta.
    constexpr unsigned short ink = 0xf986;
    unsigned short glyph[10];
    std::fill_n(glyph, 10, key);
    constexpr unsigned char coverage[]{0,85,170,255,0};
    YR::Text::TooltipGlyphScope::Write(glyph, glyph+5, coverage, 5, ink);
    if (glyph[0]!=key || glyph[1]!=ink || glyph[6]!=85 || glyph[7]!=170 || glyph[8]!=255)
        return Fail("Keep glyph coverage separate from the transparency key");
    Set_Battle_Hud(glyph, sizeof glyph, {1,0,6,1}, slot, 100);
    layer.glyphCoverage = true;
    layer.inkRGB = 0xff3333;
    layer.border565 = ink;
    BattleHudFrame saved;
    if (!saved.Capture(BattleHudView::Current()) || saved.View().layers[slot].pitch!=sizeof glyph)
        return Fail("Capture both tooltip planes");
    std::fill_n(glyph, 10, key);
    const std::uint32_t antiAliased[]{red,black,0xff551111,0xffaa2222,0xffff3333,black,red};
    if (CompareDraw(renderer, device, context, 7, 1, antiAliased, nullptr, {}, {}, &saved.View()))
        return Fail("Antialiased tooltip color on black");
    layer.backdropOpacity = 0;
    const std::uint32_t transparent[]{red,black,0xff551111,0xffff7777,0xffff3333,black,red};
    if (CompareDraw(renderer, device, context, 7, 1, transparent))
        return Fail("Glyph coverage over an earlier white HUD layer");
    constexpr unsigned char half[]{128};
    YR::Text::TooltipGlyphScope::Write(glyph,glyph+5,half,1,ink);
    YR::Text::TooltipGlyphScope::Write(glyph,glyph+5,half,1,ink);
    if (glyph[0]!=ink || glyph[5]!=192) return Fail("Bold glyph overlaps retain their ink");
    Set_Battle_Hud(nullptr, 0, {}, slot);
    Set_Battle_Hud(tip, 10, {1,0,6,1}, slot - 1);
    battleHud.layers[slot - 1].backdropBlur = 64;
    if (CompareDraw(renderer, device, context, 7, 1, unfiltered)) return Fail("Ignore other HUD blur");
    Set_Battle_Presentation({{1,7}, {1,7}, {0,0,1,7}, {0,0,1,7}});
    if (FAILED(renderer.Upload(device, context, {scene, 1, 7, 2}))) return Fail("Vertical tooltip upload");
    Set_Battle_Hud(white, 2, {0,3,1,4}, 2);
    Set_Battle_Hud(tip, 2, {0,1,1,6}, slot);
    layer.backdropBlur = 5.0f / 3;
    if (CompareDraw(renderer, device, context, 1, 7, filtered)) return Fail("Vertical tooltip blur");
    constexpr unsigned short full[]{key, 0x001f, key, key, key, key, key};
    Set_Battle_Hud(full, 2, {0,0,1,7}, slot);
    layer.backdropBlur = 64;
    if (CompareDraw(renderer, device, context, 1, 7, unfiltered)) return Fail("No full-frame backdrop");
    Set_Battle_Presentation({{5,5},{5,5},{0,0,5,5},{0,0,5,5}});
    const unsigned short empty[25]{};
    const unsigned short rounded[]{key,key,key,key,key,key,key,key,key,key,key,key,0x001f,key,key,
        key,key,key,key,key,key,key,key,key,key};
    if (FAILED(renderer.Upload(device,context,{empty,5,5,10}))) return Fail("Upload rounded tooltip");
    Set_Battle_Hud(rounded,10,{0,0,5,5},slot,100);
    layer.cornerRadius = 2;
    layer.border565 = 0xf800;
    layer.backdropRGB = 0x123456;
    constexpr std::uint32_t expected[]{
        black,red,red,red,black, red,tint,tint,tint,red, red,tint,blue,tint,red,
        red,tint,tint,tint,red, black,red,red,red,black};
    if (CompareDraw(renderer,device,context,5,5,expected)) return Fail("Tooltip corner and border");
    layer.opacity = layer.backdropOpacity = 0;
    constexpr std::uint32_t hidden[25]{
        black,black,black,black,black,black,black,black,black,black,black,black,black,
        black,black,black,black,black,black,black,black,black,black,black,black};
    if (CompareDraw(renderer,device,context,5,5,hidden)) return Fail("Fade complete tooltip");
    Set_Battle_Presentation();
    std::puts("Tooltip backdrop clipping, tint, foreground and retained redraw passed.");
    return 0;
}

int CheckNativeLoading(Dx11FrameRenderer& renderer, ID3D11Device& device, ID3D11DeviceContext& context)
{
    constexpr SIZE source{3,2};
    constexpr std::array<unsigned short,6> colors{0xf800,0x07e0,0x001f,0,0x7bef,0xffff};
    constexpr std::array<unsigned,6> rgba{0xffff0000,0xff00ff00,0xff0000ff,0xff000000,0xff7b7d7b,0xffffffff};
    if (FAILED(renderer.Upload(device,context,{colors.data(),3,2,6}))) return Fail("Upload native loading reference");
    std::array<unsigned,6> packed{};
    for (size_t i=0;i<packed.size();++i) packed[i]=(32767u<<16)|colors[i];
    D3D11_BUFFER_DESC desc{};
    desc.ByteWidth=sizeof(packed);
    desc.BindFlags=D3D11_BIND_SHADER_RESOURCE;
    desc.MiscFlags=D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
    desc.StructureByteStride=sizeof(unsigned);
    D3D11_SUBRESOURCE_DATA data{packed.data()};
    ComPtr<ID3D11Buffer> buffer;
    ComPtr<ID3D11ShaderResourceView> scene;
    if (device.GetFeatureLevel() >= D3D_FEATURE_LEVEL_11_0 &&
        (FAILED(device.CreateBuffer(&desc,&data,buffer.GetAddressOf())) ||
         FAILED(device.CreateShaderResourceView(buffer.Get(),nullptr,scene.GetAddressOf()))))
        return Fail("Create native loading scene");
    for (const bool allow : {false,true,false}) for (const SIZE client : {SIZE{8,6},SIZE{9,7},SIZE{2,1}}) {
        renderer.Allow_Upscale(allow);
        const auto viewport=WindowPresentation::Fit_Viewport(client,source,allow);
        std::vector<unsigned> expected(client.cx*client.cy,0xff000000);
        for (LONG y=0;y<client.cy;++y) for (LONG x=0;x<client.cx;++x) {
            const auto p=WindowPresentation::Map_Viewport_Point(viewport,source,{x,y});
            if (p.inside) expected[y*client.cx+x]=rgba[p.logical.y*source.cx+p.logical.x];
        }
        if (CompareDraw(renderer,device,context,client.cx,client.cy,expected.data()) ||
            (scene && CompareDraw(renderer,device,context,client.cx,client.cy,expected.data(),scene.Get(),{},source)))
            return Fail("Native loading software/scene pixels, resize and upscale policy restore");
    }
    renderer.Allow_Upscale(true);
    return 0;
}

int CheckFramePixels(Dx11FrameRenderer& renderer, ID3D11Device& device, ID3D11DeviceContext& context)
{
    if (CheckNativeLoading(renderer,device,context)) return 1;
    if (CheckBattlePresentation(renderer, device, context)) return 1;
    if (CheckTooltipBackdrop(renderer, device, context)) return 1;
    constexpr std::uint32_t black = 0xff000000;
    constexpr std::uint32_t red = 0xffff0000;
    constexpr std::uint32_t green = 0xff00ff00;
    constexpr std::uint32_t blue = 0xff0000ff;
    constexpr std::uint32_t gray = 0xff7b7d7b;
    constexpr std::uint32_t white = 0xffffffff;
    constexpr std::array expected{red, green, blue, black, gray, white};
    constexpr std::array letterboxed{
        black, red,   red,   green, green, blue,  blue,  black,
        black, red,   red,   green, green, blue,  blue,  black,
        black, black, black, gray,  gray,  white, white, black,
        black, black, black, gray,  gray,  white, white, black,
    };
    constexpr std::array resized{
        black, black, black, black, black, black, black,
        red,   red,   green, green, green, blue,  blue,
        red,   red,   green, green, green, blue,  blue,
        black, black, gray,  gray,  gray,  white, white,
        black, black, gray,  gray,  gray,  white, white,
        black, black, black, black, black, black, black,
    };
    alignas(std::uint16_t) auto source = PaddedRgb565Input;
    const Rgb565FrameView view{source.data() + 1, 3, 2, 9};

    HRESULT result = renderer.Upload(device, context, view);
    if (FAILED(result)) return Fail("Upload RGB565 with padded pitch", result);
    source.fill(0);
    if (CompareDraw(renderer, device, context, 3, 2, expected.data())) return 1;
    if (renderer.Upload(device, context, {source.data(), 3, 2, 5}) != E_INVALIDARG
        || renderer.Upload(device, context,
            {source.data(), 3, 3, (std::numeric_limits<std::size_t>::max)()}) != E_INVALIDARG) {
        return Fail("Reject invalid input dimensions and pitch");
    }
    if (CompareDraw(renderer, device, context, 8, 4, letterboxed.data())
        || CompareDraw(renderer, device, context, 7, 6, resized.data())) return 1;

    PendingFrameDamage dirty;
    if (dirty.Take().edges != UINT64_MAX || dirty.Take().edges) return Fail("Initial damage");
    dirty.Add({2, 0, 3, 1});
    dirty.Add({0, 1, 1, 2});
    if (dirty.Take().edges != FrameDamage::Region({0, 0, 3, 2}).edges) return Fail("Merge dirty pixels");
    dirty.Add({1, 1, 2, 2});
    dirty.Invalidate();
    dirty.Add({0, 0, 1, 1});
    if (dirty.Take().edges != UINT64_MAX) return Fail("Unknown damage must dominate known spans");
    if (FAILED(renderer.Upload(device, context, view, dirty.Take())) ||
        CompareDraw(renderer, device, context, 3, 2, expected.data())) return Fail("Clean repaint uploaded RGB565");
    // The borrowed source was cleared. A partial upload must preserve all other GPU pixels.
    dirty.Add({1, 1, 2, 2});
    auto changed = expected;
    changed[4] = black;
    if (FAILED(renderer.Upload(device, context, view, dirty.Take())) ||
        CompareDraw(renderer, device, context, 3, 2, changed.data())) return Fail("Padded partial update");
    auto other = source;
    const Rgb565FrameView next{other.data() + 1, 3, 2, 9};
    std::array<std::uint32_t, 6> clear;
    clear.fill(black);
    if (FAILED(renderer.Upload(device, context, next, dirty.Take())) ||
        CompareDraw(renderer, device, context, 3, 2, clear.data())) return Fail("Same-size replacement");
    // An unchanged copy is relative to its own primary. It cannot certify
    // that a different primary matches the retained texture.
    source = PaddedRgb565Input;
    const auto switchSource = [&](Rgb565FrameView frame, UINT wanted, const auto& reference) {
        UINT pixels = UINT_MAX;
        return renderer.Upload(device, context, frame, FrameDamage::Unchanged_Copy(), &pixels) == S_OK
            && pixels == wanted && !CompareDraw(renderer, device, context, 3, 2, reference.data());
    };
    if (!switchSource(view, 6, expected) || !switchSource(view, 0, expected)
        || !switchSource(next, 6, clear) || !switchSource(next, 0, clear))
        return Fail("One upload per new primary despite repeated copy notifications");
    other = PaddedRgb565Input;
    dirty.Add({0, 0, 4, 2});
    if (FAILED(renderer.Upload(device, context, next, dirty.Take())) ||
        CompareDraw(renderer, device, context, 3, 2, expected.data())) return Fail("Invalid damage must upload all");
    renderer.Invalidate_Base();
    other.fill(0);
    if (FAILED(renderer.Upload(device, context, next, dirty.Take())) ||
        CompareDraw(renderer, device, context, 3, 2, clear.data())) return Fail("Scene-to-software refresh");

    source = PaddedRgb565Input;
    constexpr std::uint16_t replacement = 0xffff;
    std::memcpy(source.data() + 1, &replacement, sizeof(replacement));
    auto updated = expected;
    updated[0] = white;
    result = renderer.Upload(device, context, view);
    if (FAILED(result)) return Fail("Replace an RGB565 frame without changing its dimensions", result);
    if (CompareDraw(renderer, device, context, 3, 2, updated.data())
        || CheckAllRgb565(renderer, device, context)
        || CheckLargePitch(renderer, device, context)) return 1;

    std::printf("All 65536 RGB565 colors, padded rows, retained redraw, point sampling and letterboxing passed "
        "(feature level 0x%04X).\n", static_cast<unsigned>(device.GetFeatureLevel()));
    return 0;
}

int CheckMinimumFeatureLevel(D3D_DRIVER_TYPE driver)
{
    constexpr D3D_FEATURE_LEVEL level = D3D_FEATURE_LEVEL_10_0;
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> context;
    HRESULT result = D3D11CreateDevice(nullptr, driver, nullptr, D3D11_CREATE_DEVICE_SINGLETHREADED,
        &level, 1, D3D11_SDK_VERSION, device.GetAddressOf(), nullptr, context.GetAddressOf());
    if (FAILED(result)) return Fail("Create feature level 10_0 device", result);
    Dx11FrameRenderer renderer;
    result = renderer.Initialize(*device.Get());
    if (FAILED(result)) return Fail("Initialize feature level 10_0 frame renderer", result);
    return CheckFramePixels(renderer, *device.Get(), *context.Get());
}

int CheckRecovery()
{
    HardwareRetry probe;
    probe.Schedule(100, true);
    if (probe.Due(15099) || !probe.Due(15100)) return Fail("Early hardware probe");
    probe.Schedule(15100, true);
    if (probe.Due(45099) || !probe.Due(45100)) return Fail("Hardware retry backoff");
    probe.Schedule(45100, false);
    if (probe.Due(200000)) return Fail("Unexpected probe after hardware recovery");
    if (Device_Lost(E_OUTOFMEMORY) || Device_Lost(E_INVALIDARG) || Device_Lost(S_FALSE) ||
        !Device_Lost(DXGI_ERROR_DEVICE_REMOVED) || !Device_Lost(DXGI_ERROR_DEVICE_RESET) ||
        !Device_Lost(DXGI_ERROR_DEVICE_HUNG) || !Device_Lost(DXGI_ERROR_DRIVER_INTERNAL_ERROR))
        return Fail("Unexpected recovery classification");
    DisplayRecovery retry;
    if (retry.Due(10)) return Fail("Healthy presenter requested a rebuild");
    retry.Defer(10, true);
    if (retry.Due(259) || !retry.Due(260) || !retry.rebuild) return Fail("Missing device retry");
    retry.Defer(260, true);
    if (retry.Due(759) || !retry.Due(760) || !retry.rebuild) return Fail("Device retry backoff");
    retry.Restored();
    retry.Defer(1000, false);
    if (retry.rebuild || !retry.Due(1250)) return Fail("Frame-only recovery");
    retry.Restored();
    return retry.Due(5000) || retry.rebuild ? Fail("Stale recovery state") : 0;
}

} // namespace

int main(int argc, char** argv)
{
    const bool offscreen = argc == 3 && !std::strcmp(argv[2], "--offscreen");
    if ((!offscreen && argc != 2) || (std::strcmp(argv[1], "warp") && std::strcmp(argv[1], "hardware"))) return 2;
    const bool warp = !std::strcmp(argv[1], "warp");
    if (CheckRecovery()) return 1;
    const D3D_DRIVER_TYPE driver = warp ? D3D_DRIVER_TYPE_WARP : D3D_DRIVER_TYPE_HARDWARE;
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> context;
    HRESULT result = D3D11CreateDevice(nullptr, driver, nullptr, D3D11_CREATE_DEVICE_SINGLETHREADED,
        nullptr, 0, D3D11_SDK_VERSION, device.GetAddressOf(), nullptr, context.GetAddressOf());
    if (!warp && FAILED(result)) {
        std::printf("Hardware D3D11 device unavailable (0x%08lX).\n", static_cast<unsigned long>(result));
        return 77;
    }
    if (FAILED(result)) return Fail("Create WARP device", result);

    Dx11FrameRenderer renderer;
    result = renderer.Initialize(*device.Get());
    if (FAILED(result)) return Fail("Initialize frame renderer", result);
    if (device->GetFeatureLevel() >= D3D_FEATURE_LEVEL_11_0 &&
        (Check_Read_Only_Depth(renderer, *device.Get(), *context.Get())
            || Check_Raster_Spans(*device.Get(), *context.Get())
            || Check_Spotlight(*device.Get(), *context.Get())
            || Check_Native_Scene_Planes(*device.Get(), *context.Get())
            || Check_Scene_Increment(*device.Get(), *context.Get(), warp))) return 1;
    if (CheckFramePixels(renderer, *device.Get(), *context.Get())
        || (device->GetFeatureLevel() > D3D_FEATURE_LEVEL_10_0 && CheckMinimumFeatureLevel(driver))) return 1;

    if (offscreen) return 0;
    const Rgb565FrameView windowInput{PaddedRgb565Input.data() + 1, 3, 2, 9};
    return CheckWindowPresenter(warp ? Dx11Driver::WarpOnly : Dx11Driver::HardwareOnly, windowInput);
}
