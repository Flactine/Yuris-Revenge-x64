// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "abuffer.h"
#include "bsurface.h"
#include "msanim.h"
#include "../dx11_shroud_mask.h"

#include <wrl/client.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>

#ifdef YR_DX11_SHROUD_CHECK
namespace YR::Display { extern unsigned shroudCompiles; }
#endif

namespace {

using Microsoft::WRL::ComPtr;
using YR::Display::Dx11ShroudMask;

constexpr int Width = 37, Height = 35, Top = 23;
constexpr unsigned short Initial = 0x1234, CpuSentinel = 0xBEEF;
const Rect Bounds(0, Top, Width, Height);

struct Shape : SHPStruct {
    Rect bounds{-2, 1, 7, 6};
    mutable std::array<unsigned char, 42> pixels{
        0xFE, 0, 255, 127, 3, 128, 9,
        10, 11, 12, 13, 14, 15, 16,
        20, 21, 22, 23, 24, 25, 26,
        30, 31, 32, 33, 34, 35, 36,
        40, 41, 42, 43, 44, 45, 46,
        50, 51, 52, 53, 54, 55, 56,
    };
    bool present = true;
    int frame = 5;
};

int Ring_Offset(ABuffer& alpha)
{
    const auto start = alpha.Wrap_Overflow(alpha.Get_Buffer_End());
    return static_cast<int>((alpha.Get_Buffer_Offset({0, 0}) - start) / sizeof(unsigned short));
}

bool Match(ID3D11DeviceContext& context, ID3D11Texture2D& staging, const Dx11ShroudMask& mask,
    ABuffer& reference, ABuffer& routed, int iteration)
{
    if (!mask.View() || mask.Ring_Offset() != Ring_Offset(reference)) {
        std::fprintf(stderr, "missing view or mismatched ring origin after case %d\n", iteration);
        return false;
    }
    ComPtr<ID3D11Resource> source;
    mask.View()->GetResource(source.GetAddressOf());
    context.CopyResource(&staging, source.Get());
    D3D11_MAPPED_SUBRESOURCE map{};
    const auto hr = context.Map(&staging, 0, D3D11_MAP_READ, 0, &map);
    if (FAILED(hr)) {
        std::fprintf(stderr, "reading test staging texture failed with %08lx\n", hr);
        return false;
    }
    const auto* expected = reinterpret_cast<const unsigned short*>(reference.Wrap_Overflow(reference.Get_Buffer_End()));
    const auto* routedPixels = reinterpret_cast<const unsigned short*>(routed.Wrap_Overflow(routed.Get_Buffer_End()));
    bool same = true;
    for (int y = 0; y < Height && same; ++y) {
        const auto* row = reinterpret_cast<const unsigned*>(static_cast<const char*>(map.pData) + y * map.RowPitch);
        for (int x = 0; x < Width; ++x) {
            const auto index = y * Width + x;
            if (routedPixels[index] != CpuSentinel || row[x] != expected[index]) {
                std::fprintf(stderr, "case %d physical (%d,%d) GPU=%u CPU=%u routed CPU=%u\n",
                    iteration, x, y, row[x], expected[index], routedPixels[index]);
                same = false;
                break;
            }
        }
    }
    context.Unmap(&staging, 0);
    return same;
}

bool Check(ID3D11Device& device, ID3D11DeviceContext& context)
{
    ABuffer reference(Bounds), routed(Bounds);
    routed.Fill(CpuSentinel);
    reference.Fill(Initial);
    reference.Pan(-2, -1, Initial);

    D3D11_TEXTURE2D_DESC desc{};
    desc.Width = Width;
    desc.Height = Height;
    desc.MipLevels = desc.ArraySize = 1;
    desc.Format = DXGI_FORMAT_R32_UINT;
    desc.SampleDesc.Count = 1;
    desc.Usage = D3D11_USAGE_STAGING;
    desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    ComPtr<ID3D11Texture2D> staging;
    if (FAILED(device.CreateTexture2D(&desc, nullptr, staging.GetAddressOf()))) return false;

    Dx11ShroudMask mask;
    const auto init = mask.Initialize(device, context, Width, Height, Initial, Ring_Offset(reference));
    if (FAILED(init)) {
        std::fprintf(stderr, "initializing shroud mask failed with %08lx\n", init);
        return false;
    }

    Shape shroud, fog;
    shroud.frame = 46;
    fog.pixels[0] = 20;
    fog.pixels[1] = 127;
    fog.pixels[2] = 0xFE;

    const auto draws = [&](ABuffer& alpha, Point2D origin, const Rect& clip) {
        Raster::DrawShroudFrame(alpha, shroud, 46, origin, clip, Top);
        Raster::DrawFogFrame(alpha, fog, 5, origin, clip, Top);
        Raster::DrawFogFrame(alpha, fog, 5, origin + Point2D(1, 0), clip, Top);
        Raster::DrawShroudFrame(alpha, fog, 5, origin + Point2D(1, 1), clip, Top, Raster::ShroudAsset::Fog);
    };

    draws(reference, {2, Top - 1}, Bounds);
    {
        const Raster::ShroudMaskScope scope(routed, mask);
        draws(routed, {2, Top - 1}, Bounds);
    }
    if (mask.View() || FAILED(mask.Apply()) || !Match(context, *staging.Get(), mask, reference, routed, -1)) return false;

    // A 37x35 ring crosses both a physical row and a 16x16 job boundary.
    // Check both scroll directions, wrap, and updates before and after scroll in one dispatch.
    std::uint32_t random = 72431;
    const auto next = [&](int range) {
        random = random * 1664525u + 1013904223u;
        return static_cast<int>((random >> 16) % range);
    };
    for (int i = 0; i < 256; ++i) {
        const int x = next(Width * 2 + 3) - Width - 1;
        const int y = next(Height * 2 + 3) - Height - 1;
        const auto value = static_cast<unsigned short>(next(65536));
        const Rect dirty(next(Width - 9), next(Height - 8), 9, 8);
        const Rect clip = dirty + Point2D(0, Top);
        const Point2D origin(clip.X + next(7) - 1, clip.Y + next(6) - 1);
        shroud.present = i % 7 != 0;

        draws(reference, {2, Top - 1}, Bounds);
        reference.Pan(x, y, value);
        Raster::ClearShroudRect(reference, dirty);
        draws(reference, origin, clip);
        // Vary the diamond origin independently of the physical ring split.
        // Include the actual 0xfe byte: in a light it contributes brightness.
        const Point2D tile(next(54), next(25));
        for (int row = 0; row < 6; ++row) {
            const int radius = 30 - 2 * std::abs(tile.Y + row - 15);
            for (int col = 0; col < 7; ++col) {
                if (tile.X + col < 30 - radius || tile.X + col >= 30 + radius) continue;
                auto& alpha = *reinterpret_cast<unsigned short*>(
                    reference.Get_Buffer_Offset({dirty.X + col, dirty.Y + row}));
                alpha = static_cast<unsigned short>((std::min)(255, alpha * shroud.pixels[7 * row + col] / 127));
            }
        }
        {
            const Raster::ShroudMaskScope scope(routed, mask);
            draws(routed, {2, Top - 1}, Bounds);
            mask.Pan(x, y, value);
            Raster::ClearShroudRect(routed, dirty);
            draws(routed, origin, clip);
            mask.Stamp({{dirty.X, dirty.Y, 7, 6}, {0, 0}, 7, shroud.pixels,
                Raster::ShroudAsset::Shroud, 0, Raster::ShroudOp::TileLight, tile});
        }
        if (FAILED(mask.Apply()) || !Match(context, *staging.Get(), mask, reference, routed, i)) return false;
    }

    // A failed batch remains invalid until rebuilt. With no scope, the same
    // callers still write software alpha, including after a prior GPU scope.
    mask.Clear_Rect({0, 0, 1, 1});
    mask.Clear_Rect({-1, 0, 1, 1});
    if (mask.Apply() != E_INVALIDARG || mask.View()) return false;
    reference.Fill(127);
    if (FAILED(mask.Initialize(device, context, Width, Height, 127, Ring_Offset(reference)))) return false;
    if (FAILED(mask.Apply()) || !Match(context, *staging.Get(), mask, reference, routed, 256)) return false;
    Raster::ClearShroudRect(routed, {0, 0, 1, 1});
    return *reinterpret_cast<const unsigned short*>(routed.Get_Buffer_Offset({0, 0})) == 127;
}

bool Check_Dispatch_Rows(ID3D11Device& device, ID3D11DeviceContext& context)
{
    Dx11ShroudMask mask;
    if (FAILED(mask.Initialize(device, context, 513, 514, Initial))) return false;
    mask.Clear_Rect({0, 0, 513, 513}); // 33 by 33 tiles, more than one dispatch row.
    if (FAILED(mask.Apply()) || !mask.View()) return false;

    D3D11_TEXTURE2D_DESC desc{};
    desc.Width = 1;
    desc.Height = 2;
    desc.MipLevels = desc.ArraySize = 1;
    desc.Format = DXGI_FORMAT_R32_UINT;
    desc.SampleDesc.Count = 1;
    desc.Usage = D3D11_USAGE_STAGING;
    desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    ComPtr<ID3D11Texture2D> staging;
    if (FAILED(device.CreateTexture2D(&desc, nullptr, staging.GetAddressOf()))) return false;

    ComPtr<ID3D11Resource> source;
    mask.View()->GetResource(source.GetAddressOf());
    const D3D11_BOX box{512, 512, 0, 513, 514, 1};
    context.CopySubresourceRegion(staging.Get(), 0, 0, 0, 0, source.Get(), 0, &box);
    D3D11_MAPPED_SUBRESOURCE map{};
    if (FAILED(context.Map(staging.Get(), 0, D3D11_MAP_READ, 0, &map))) return false;
    const auto* bytes = static_cast<const char*>(map.pData);
    const bool same = *reinterpret_cast<const unsigned*>(bytes) == 127 &&
        *reinterpret_cast<const unsigned*>(bytes + map.RowPitch) == Initial;
    context.Unmap(staging.Get(), 0);
    if (!same) std::fprintf(stderr, "second dispatch row or dirty boundary mismatch\n");
    return same;
}

} // namespace

SHPStruct::~SHPStruct() = default;

Rect SHPStruct::GetFrameBounds(int frame) const
{
    const auto& shape = static_cast<const Shape&>(*this);
    return frame == shape.frame ? shape.bounds : RECT_NONE;
}

unsigned char* SHPStruct::GetPixels(int frame) const
{
    const auto& shape = static_cast<const Shape&>(*this);
    return frame == shape.frame && shape.present ? shape.pixels.data() : nullptr;
}

int main(int argc, char** argv)
{
    const bool hardware = argc == 2 && std::strcmp(argv[1], "hardware") == 0;
    const auto driver = hardware ? D3D_DRIVER_TYPE_HARDWARE : D3D_DRIVER_TYPE_WARP;
    constexpr D3D_FEATURE_LEVEL level = D3D_FEATURE_LEVEL_11_0;
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> context;
    const HRESULT hr = D3D11CreateDevice(nullptr, driver, nullptr, 0, &level, 1, D3D11_SDK_VERSION,
        device.GetAddressOf(), nullptr, context.GetAddressOf());
    if (FAILED(hr)) {
        std::fprintf(stderr, "creating %s device failed with %08lx\n", hardware ? "hardware" : "WARP", hr);
        return hardware ? 77 : 1;
    }
    if (!Check(*device.Get(), *context.Get()) || !Check_Dispatch_Rows(*device.Get(), *context.Get())) return 1;
#ifdef YR_DX11_SHROUD_CHECK
    if (YR::Display::shroudCompiles != 1) {
        std::fprintf(stderr, "Expected one shroud compilation across mask replacements, got %u\n", YR::Display::shroudCompiles);
        return 1;
    }
#endif
    return 0;
}
