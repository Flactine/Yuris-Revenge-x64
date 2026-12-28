// SPDX-License-Identifier: GPL-3.0-or-later
#include "../dx11_sprite_raster.h"
#include "../rle_blend.h"

#include <d3d11.h>
#include <wrl/client.h>

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>

#include "always.h"
#include "abuffer.h"
#include "alphalighting.h"
#include "blit.h"
#include "bsurface.h"
#include "rlerle.h"
#include "zbuffer.h"

ABuffer* AlphaBuffer;
AlphaLightingRemapInitClass AlphaLightingRemapInit;

namespace {

using Microsoft::WRL::ComPtr;
using namespace YR::Display;

constexpr int SurfaceWidth = 32;
constexpr int ViewLeft = 3;
constexpr int SpriteWidth = 28;
constexpr int ShapeLeft = 1;
constexpr int BodyZ = 12000;
constexpr int ShadowZ = 11988;
constexpr int Brightness = 2000;
constexpr unsigned short Background = 0xffff;
constexpr unsigned short ShadowMask = 0x7bef;
constexpr unsigned short QuarterMask = 0x39e7;
constexpr unsigned short Tint = 0x8000;

struct DrawCase {
    const char* name;
    int leadSkip;
    bool wrap;
    bool writeDepth;
    SceneRasterMode mode = SceneRasterMode::LitSprite;
};

bool Compare_Readback(ID3D11Device& device, ID3D11DeviceContext& context, ID3D11ShaderResourceView& scene,
    const DrawCase& test, const std::array<unsigned, SurfaceWidth>& expected)
{
    ComPtr<ID3D11Resource> resource;
    scene.GetResource(resource.GetAddressOf());
    ComPtr<ID3D11Buffer> buffer;
    if (FAILED(resource.As(&buffer))) return false;

    D3D11_BUFFER_DESC description{};
    buffer->GetDesc(&description);
    description.Usage = D3D11_USAGE_STAGING;
    description.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    description.BindFlags = description.MiscFlags = description.StructureByteStride = 0;
    ComPtr<ID3D11Buffer> staging;
    if (FAILED(device.CreateBuffer(&description, nullptr, staging.GetAddressOf()))) return false;
    context.CopyResource(staging.Get(), buffer.Get());

    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (FAILED(context.Map(staging.Get(), 0, D3D11_MAP_READ, 0, &mapped))) return false;
    const auto* actual = static_cast<const unsigned*>(mapped.pData);
    bool matched = true;
    for (unsigned x = 0; x < expected.size(); ++x) {
        if (actual[x] != expected[x]) {
            std::fprintf(stderr, "%s x=%u: expected Z/RGB565 %08X, got %08X\n",
                test.name, x, expected[x], actual[x]);
            matched = false;
        }
    }
    context.Unmap(staging.Get(), 0);
    return matched;
}

bool Check_Clipped_Sprite(ID3D11Device& device, ID3D11DeviceContext& context, Dx11SpriteRaster& raster, const DrawCase& test)
{
    // Literals at x=0..1, 7..9, 13..18, 21..27 with transparent runs between them.
    alignas(unsigned short) std::array<unsigned char, 26> encoded{
        26, 0, 1, 2, 0, 5, 3, 4, 5, 0, 3, 6, 7, 8, 9, 10, 11, 0, 2, 12, 13, 14, 15, 16, 17, 18};
    std::array<signed char, SpriteWidth + ShapeLeft> shape{
        127, -27, 41, -59, 23, -83, 12, -24, 60, 61, -46, 74, -13, 37, -92, 55,
        7, -34, 45, -2, 26, -30, 51, -17, 42, -65, 10, -37, 67};
    std::array<unsigned short, SurfaceWidth> colors;
    colors.fill(Background);

    const Rect bounds(0, 0, SurfaceWidth, 1);
    ABuffer alpha(bounds);
    ZBuffer depth(bounds);
    if (test.wrap) {
        // The leading transparent remainder crosses each ring's end before the first literal.
        alpha.Pan(-ViewLeft - 2, 0, 0);
        depth.Pan(-ViewLeft - 1, 0, 0);
    }

    std::array<unsigned, SurfaceWidth> sceneColors{};
    std::array<unsigned, SurfaceWidth> sceneAlpha{};
    for (int x = 0; x < SurfaceWidth; ++x) {
        const auto z = static_cast<unsigned short>(BodyZ + ((x - ViewLeft) * 29 + 161) % 150 - 60);
        const auto a = static_cast<unsigned short>(x % 2 ? 0 : 255);
        depth.Set(depth.Get_Buffer_Offset({x, 0}), 1, z);
        alpha.Set(alpha.Get_Buffer_Offset({x, 0}), 1, a);
        sceneColors[x] = (static_cast<unsigned>(z) << 16) | colors[x];
        sceneAlpha[x] = a;
    }

    std::array<unsigned short, 512> palette;
    for (unsigned i = 0; i < palette.size(); ++i) palette[i] = static_cast<unsigned short>(0x0410 + i);
    RLEBlitTransDarkenZRead<unsigned short> shadow(ShadowMask);
    RLEBlitTransXlatAlphaZRead<unsigned short> read(palette.data(), 2);
    RLEBlitTransXlatAlphaZReadWrite<unsigned short> write(palette.data(), 2);
    RLEBlitTransLucent25AlphaZRead<unsigned short> read25(palette.data(), 2, QuarterMask);
    RLEBlitTransLucent25AlphaZReadWrite<unsigned short> write25(palette.data(), 2, QuarterMask);
    RLEBlitTransLucent50AlphaZRead<unsigned short> read50(palette.data(), 2, ShadowMask);
    RLEBlitTransLucent50AlphaZReadWrite<unsigned short> write50(palette.data(), 2, ShadowMask);
    RLEBlitTransLucent75AlphaZRead<unsigned short> read75(palette.data(), 2, QuarterMask);
    RLEBlitTransLucent75AlphaZReadWrite<unsigned short> write75(palette.data(), 2, QuarterMask);
    const auto choose = [&](const RLEBlitter& reader, const RLEBlitter& writer) -> const RLEBlitter& {
        return test.writeDepth ? writer : reader;
    };
    const RLEBlitter& body = test.mode == SceneRasterMode::Blend25 ? choose(read25, write25)
        : test.mode == SceneRasterMode::Blend50 ? choose(read50, write50)
        : test.mode == SceneRasterMode::Blend75 ? choose(read75, write75) : choose(read, write);
    const unsigned mask = !Is_Blend(test.mode) ? Tint :
        RleBlendMask(test.mode == SceneRasterMode::Blend50 ? ShadowMask : QuarterMask);

    BSurface source(SpriteWidth, 1, 1, encoded.data());
    BSurface zShape(static_cast<int>(shape.size()), 1, 1, shape.data());
    BSurface target(SurfaceWidth, 1, 2, colors.data());
    const Rect view(ViewLeft, 0, SpriteWidth, 1);
    const Rect dest(-test.leadSkip, 0, SpriteWidth, 1);
    const Rect sourceArea(0, 0, SpriteWidth, 1);
    const int rowZ = depth.Get_Scroll_Delta(0);
    AlphaBuffer = &alpha;
    DepthBuffer = &depth;
    const bool drawn = RLE_Blit(target, view, dest, source, sourceArea, sourceArea,
        shadow, ShadowZ - rowZ, ZGRAD_GROUND, Brightness, 0, &zShape, {ShapeLeft, 0})
        && RLE_Blit(target, view, dest, source, sourceArea, sourceArea,
            body, BodyZ - rowZ, ZGRAD_GROUND, Brightness, 0, &zShape, {ShapeLeft, 0}, Tint);
    DepthBuffer = nullptr;
    AlphaBuffer = nullptr;
    if (!drawn || std::ranges::all_of(colors, [](auto color) { return color == Background; })) return false;

    std::array<unsigned, SurfaceWidth> expected{};
    for (int x = 0; x < SurfaceWidth; ++x) {
        const auto z = *reinterpret_cast<const unsigned short*>(depth.Get_Buffer_Offset({x, 0}));
        expected[x] = (static_cast<unsigned>(z) << 16) | colors[x];
    }

    AlphaLightingRemapClass lighting(2);
    std::array<unsigned, 256 + palette.size()> tables{};
    std::copy_n(lighting.Get_Table(Brightness), 256, tables.begin());
    std::copy(palette.begin(), palette.end(), tables.begin() + 256);

    constexpr unsigned EncodedSize = encoded.size() - 2;
    constexpr unsigned DepthOffset = (EncodedSize + 3u) & ~3u;
    const int width = SpriteWidth - test.leadSkip;
    std::array<unsigned, (DepthOffset + SpriteWidth + 3u) / 4u> bytes{};
    auto* packed = reinterpret_cast<unsigned char*>(bytes.data());
    std::memcpy(packed, encoded.data() + 2, EncodedSize);
    std::memcpy(packed + DepthOffset, shape.data() + ShapeLeft + test.leadSkip, width);

    const std::array rows{SpriteRasterRow{0, EncodedSize, DepthOffset, 0, test.leadSkip}};
    const std::array commands{
        SpriteRasterCommand{ViewLeft, 0, width, 1, 0, 0, 0, ShadowZ, ShadowMask, SceneRasterMode::ShadowSprite, 0},
        SpriteRasterCommand{ViewLeft, 0, width, 1, 0, 0, 256, BodyZ, mask, test.mode, test.writeDepth ? 1u : 0u},
    };
    const SpriteRasterInput input{SurfaceWidth, 1, sceneColors, sceneAlpha, commands, rows, bytes, tables};
    auto* output = raster.Render(device, context, input);
    return output && Compare_Readback(device, context, *output, test, expected);
}

} // namespace

int main(int argc, char** argv)
{
    if (argc != 2 || (std::strcmp(argv[1], "warp") && std::strcmp(argv[1], "hardware"))) return 2;
    const bool warp = !std::strcmp(argv[1], "warp");
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> context;
    const HRESULT result = D3D11CreateDevice(nullptr, warp ? D3D_DRIVER_TYPE_WARP : D3D_DRIVER_TYPE_HARDWARE,
        nullptr, D3D11_CREATE_DEVICE_SINGLETHREADED, nullptr, 0, D3D11_SDK_VERSION,
        device.GetAddressOf(), nullptr, context.GetAddressOf());
    if (FAILED(result) || device->GetFeatureLevel() < D3D_FEATURE_LEVEL_11_0) {
        std::printf("%s D3D11 compute device unavailable (0x%08lX).\n", argv[1], static_cast<unsigned long>(result));
        return warp ? 1 : 77;
    }

    constexpr std::array tests{
        DrawCase{"clip inside a transparent run", 4, false, true},
        DrawCase{"clip inside a solid run", 8, false, false},
        DrawCase{"leading transparent remainder wraps A/Z rings", 4, true, true},
        DrawCase{"one visible pixel at the right end", 27, false, true},
        DrawCase{"25% translucent, signed shape, Z read", 8, false, false, SceneRasterMode::Blend25},
        DrawCase{"25% translucent, A/Z wrap, Z write", 4, true, true, SceneRasterMode::Blend25},
        DrawCase{"50% translucent, A/Z wrap, Z read", 4, true, false, SceneRasterMode::Blend50},
        DrawCase{"50% translucent, signed shape, Z write", 8, false, true, SceneRasterMode::Blend50},
        DrawCase{"75% translucent, signed shape, Z read", 8, false, false, SceneRasterMode::Blend75},
        DrawCase{"75% translucent, A/Z wrap, Z write", 4, true, true, SceneRasterMode::Blend75},
    };
    Dx11SpriteRaster raster;
    for (bool rounded : {false, true}) {
        fixTransparencyBlitters = rounded;
        for (const auto& test : tests) {
            if (!rounded && !Is_Blend(test.mode)) continue;
            if (!Check_Clipped_Sprite(*device.Get(), *context.Get(), raster, test)) {
                std::fprintf(stderr, "Clipped sprite comparison failed: %s rounded=%d\n", test.name, rounded);
                return 1;
            }
            std::printf("Clipped sprite matches production RLE_Blit: %s rounded=%d\n", test.name, rounded);
        }
    }
    return 0;
}
