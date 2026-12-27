// SPDX-License-Identifier: GPL-3.0-or-later
#include "../dx11_cursor.h"
#include "../dx11_frame_renderer.h"

#include <array>
#include <cstdio>
#include <limits>
#include <vector>

static_assert(sizeof(void*) == 8);

namespace {
using Microsoft::WRL::ComPtr;
using namespace YR::Display;

constexpr unsigned short Background = 0x634d;

unsigned Color(unsigned short value)
{
    const unsigned r = value >> 11, g = value >> 5 & 63, b = value & 31;
    return 0xff000000u | ((r * 8 + r / 4) << 16) | ((g * 4 + g / 16) << 8) | (b * 8 + b / 4);
}

bool Check(ID3D11Device& device, ID3D11DeviceContext& context, Dx11FrameRenderer& renderer,
    Dx11Cursor& cursor, SIZE client, SIZE logical, CursorView image, bool scene, bool allowUpscale = true)
{
    renderer.Allow_Upscale(allowUpscale);
    D3D11_TEXTURE2D_DESC desc{};
    desc.Width = client.cx;
    desc.Height = client.cy;
    desc.ArraySize = desc.MipLevels = desc.SampleDesc.Count = 1;
    desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    desc.BindFlags = D3D11_BIND_RENDER_TARGET;
    ComPtr<ID3D11Texture2D> output, staging;
    ComPtr<ID3D11RenderTargetView> target;
    if (FAILED(device.CreateTexture2D(&desc, nullptr, output.GetAddressOf())) ||
        FAILED(device.CreateRenderTargetView(output.Get(), nullptr, target.GetAddressOf()))) return false;

    const auto width = static_cast<UINT>(logical.cx);
    const auto height = static_cast<UINT>(logical.cy);
    if (scene) {
        std::vector<unsigned> pixels(width * height, 0x12340000u | Background);
        D3D11_BUFFER_DESC buffer{};
        buffer.ByteWidth = width * height * sizeof(unsigned);
        buffer.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        buffer.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
        buffer.StructureByteStride = sizeof(unsigned);
        D3D11_SUBRESOURCE_DATA data{pixels.data()};
        ComPtr<ID3D11Buffer> packed;
        ComPtr<ID3D11ShaderResourceView> view;
        if (FAILED(device.CreateBuffer(&buffer, &data, packed.GetAddressOf())) ||
            FAILED(device.CreateShaderResourceView(packed.Get(), nullptr, view.GetAddressOf())) ||
            !renderer.Draw_Sprite_Scene(context, *target.Get(), desc.Width, desc.Height, *view.Get(), width, height))
            return false;
    } else {
        std::vector<unsigned short> pixels(width * height, Background);
        if (FAILED(renderer.Upload(device, context, {pixels.data(), width, height, width * sizeof(unsigned short)})) ||
            !renderer.Draw(context, *target.Get(), desc.Width, desc.Height)) return false;
    }

    const HRESULT result = cursor.Draw(context, *target.Get(), client, logical, image, allowUpscale);
    if (result != S_OK) {
        std::fprintf(stderr, "Draw failed (0x%08lX)\n", static_cast<unsigned long>(result));
        return false;
    }
    const auto viewport = WindowPresentation::Fit_Viewport(client, logical, allowUpscale);
    UINT count = 1;
    D3D11_VIEWPORT active{};
    context.RSGetViewports(&count, &active);
    if (count != 1 || active.TopLeftX != viewport.left || active.TopLeftY != viewport.top ||
        active.Width != viewport.right - viewport.left || active.Height != viewport.bottom - viewport.top) return false;

    // Inspect every output pixel in this test, including bars and the area outside the cursor.
    desc.Usage = D3D11_USAGE_STAGING;
    desc.BindFlags = 0;
    desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    if (FAILED(device.CreateTexture2D(&desc, nullptr, staging.GetAddressOf()))) return false;
    context.OMSetRenderTargets(0, nullptr, nullptr);
    context.CopyResource(staging.Get(), output.Get());
    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (FAILED(context.Map(staging.Get(), 0, D3D11_MAP_READ, 0, &mapped))) return false;
    bool matched = true;
    for (LONG y = 0; y < client.cy && matched; ++y) {
        const auto* row = reinterpret_cast<const unsigned*>(static_cast<const std::byte*>(mapped.pData) + y * mapped.RowPitch);
        for (LONG x = 0; x < client.cx; ++x) {
            const auto point = WindowPresentation::Map_Viewport_Point(viewport, logical, {x, y});
            unsigned expected = point.inside ? Color(Background) : Color(0);
            const auto u = std::int64_t(point.logical.x) - image.x, v = std::int64_t(point.logical.y) - image.y;
            if (point.inside && u >= 0 && v >= 0 && u < image.width && v < image.height) {
                const unsigned index = image.indices[v * image.width + u];
                if (index) expected = image.colors.size() == 256 ?
                    (image.colors[index].word | 0xff000000u) : Color(image.palette[index]);
            }
            if (row[x] != expected) {
                std::fprintf(stderr, "%ldx%ld (%ld,%ld): expected %08X, got %08X\n",
                    client.cx, client.cy, x, y, expected, row[x]);
                matched = false;
                break;
            }
        }
    }
    context.Unmap(staging.Get(), 0);
    return matched;
}

int Run(D3D_DRIVER_TYPE driver, bool force10)
{
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> context;
    const D3D_FEATURE_LEVEL level = D3D_FEATURE_LEVEL_10_0;
    if (FAILED(D3D11CreateDevice(nullptr, driver, nullptr, 0, force10 ? &level : nullptr, force10 ? 1 : 0,
            D3D11_SDK_VERSION, device.GetAddressOf(), nullptr, context.GetAddressOf())))
        return driver == D3D_DRIVER_TYPE_HARDWARE && !force10 ? 77 : 1;
    Dx11FrameRenderer renderer;
    Dx11Cursor cursor;
    if (FAILED(renderer.Initialize(*device.Get())) || FAILED(cursor.Initialize(*device.Get()))) return 1;
    std::array<unsigned short, 256> palette{};
    std::array<unsigned char, 256> indices{};
    for (unsigned i = 0; i < palette.size(); ++i) {
        indices[i] = static_cast<unsigned char>(i);
        palette[i] = static_cast<unsigned short>(0xabcd + i * 1319u);
    }
    const auto check = [&](SIZE client, SIZE logical, CursorView image, bool scene = false, bool allowUpscale = true) {
        return Check(*device.Get(), *context.Get(), renderer, cursor, client, logical, image, scene, allowUpscale);
    };
    const SIZE size{32, 24};
    CursorView image{2, 3, 5, 3, indices.data(), palette.data()};
    if (!check(size, size, image) || !check({65, 75}, size, image)) return 1;
    if (!check({1920,1080},{800,600},image,false,false) ||
        !check({1921,1081},{800,600},image,false,false) ||
        !check({13,9},size,image,false,false) || !check({65,75},size,image)) return 1;
    if (device->GetFeatureLevel() >= D3D_FEATURE_LEVEL_11_0 &&
        !check({1920,1080},{800,600},image,true,false)) return 1;
    // The input pointers remain stable while the animation and palette both change.
    indices[0] = 255;
    indices[1] = 0;
    palette[2] = 0;
    if (!check(size, size, image) || !check(size, size, {})) return 1;
    indices[0] = 0;
    indices[1] = 1;
    image.width = image.height = 16;
    if (!check(size, size, image) || !check({1001, 620}, {800, 600}, image)) return 1;
    // Exercise every palette slot, including transparent index 0, visible
    // black, matching packed words and an in-place low-bit-only mutation.
    std::array<BGRA8, 256> colors;
    for (unsigned i = 0; i < colors.size(); ++i) colors[i].word = 0xff000000u | (i * 65413u);
    colors[0].word = 0xffff00ffu;
    colors[1].word = 0xff102808u;
    colors[2].word = 0xff112909u;
    colors[3].word = 0xff000000u;
    palette[1] = palette[2] = colors[1].Color().LegacyPixel<5, 6, 5>();
    image.colors = colors;
    if (!check(size,size,image) || !check({97,73},size,image)) return 1;
    colors[1].word = 0xff132a0bu;
    if (!check(size,size,image)) return 1;
    image.colors = image.colors.first(255);
    if (!check(size,size,image)) return 1;
    image.colors = colors;
    if (FAILED(cursor.Initialize(*device.Get())) || !check(size,size,image)) return 1;
    image.x = -7;
    image.y = -4;
    if (!check({93, 48}, size, image) || !check({13, 9}, size, image)) return 1;
    image.x = 29;
    image.y = 20;
    if (!check({64, 71}, size, image)) return 1;
    if (device->GetFeatureLevel() >= D3D_FEATURE_LEVEL_11_0 && !check({93, 50}, size, image, true)) return 1;
    image.x = (std::numeric_limits<int>::max)();
    if (!check(size, size, image)) return 1;
    // Exactly half a logical pixel is sampled at this scale. The first texel is skipped.
    image = {0, 0, 1, 1, indices.data() + 1, palette.data()};
    if (!check({16, 12}, size, image)) return 1;
    image.x = image.y = 1;
    if (!check({16, 12}, size, image)) return 1;
    std::printf("PASS: cursor FL %04X, 565/BGRA8 palettes, scaling, clipping, animation and hidden state\n",
        static_cast<unsigned>(device->GetFeatureLevel()));
    return 0;
}
} // namespace

int main(int argc, char** argv)
{
    if (argc != 2 || (std::strcmp(argv[1], "warp") && std::strcmp(argv[1], "hardware"))) return 2;
    const auto driver = !std::strcmp(argv[1], "warp") ? D3D_DRIVER_TYPE_WARP : D3D_DRIVER_TYPE_HARDWARE;
    const int result = Run(driver, false);
    return result ? result : Run(driver, true);
}
