// SPDX-License-Identifier: GPL-3.0-or-later
// Run check_battlefield_anim.ps1 -Fixture indexed_sprite_check with an x64 Release build.
#define INCLUDE_COM
#include "always.h"
#include "geometry.h"
#include "blit.h"
#include "bsurface.h"
#include "dsurface.h"
#include "blitblit.h"
#include "rlerle.h"
#include "abuffer.h"
#include "zbuffer.h"
#include "_surface.h"
#include "game/gpu_sprite_batch.h"
#include "display/dx11_sprite_raster.h"
#include <d3d11.h>
#include <wrl/client.h>
#include <array>
#include <cstdio>
#include <cstring>
#include <memory>

namespace {
using namespace YR::Display;
using Microsoft::WRL::ComPtr;

constexpr int Width = 16, Height = 8;
constexpr unsigned short Background = 0x39e7;
const Rect Area(0, 0, Width, Height);
const Rect Plane(0, 3, Width, 4);
using Pixels = std::array<unsigned, Width * Height>;

bool Check(bool ok, const char* message)
{
    if (!ok) std::fprintf(stderr, "%s\n", message);
    return ok;
}

bool Render(ID3D11Device& device, ID3D11DeviceContext& context, Surface& visible, const Pixels& expected,
    const OffscreenSpriteFrame& frame)
{
    SpriteLockScope lock(&visible);
    const auto* pixels = visible.Lock();
    if (!pixels) return false;
    Dx11SpriteRaster raster;
    const auto input = frame.Borrow_Scene(pixels, visible.Stride());
    auto* scene = input.width == Width && input.height == Height && input.commands.size() == 2
        ? raster.Render(device, context, input) : nullptr;
    visible.Unlock();
    if (!scene) return false;

    // Staging belongs only to the off-screen result check.
    ComPtr<ID3D11Resource> result;
    scene->GetResource(result.GetAddressOf());
    ComPtr<ID3D11Buffer> buffer, staging;
    if (FAILED(result.As(&buffer))) return false;
    D3D11_BUFFER_DESC desc{};
    buffer->GetDesc(&desc);
    desc.Usage = D3D11_USAGE_STAGING;
    desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    desc.BindFlags = desc.MiscFlags = desc.StructureByteStride = 0;
    if (FAILED(device.CreateBuffer(&desc, nullptr, staging.GetAddressOf()))) return false;
    context.CopyResource(staging.Get(), buffer.Get());
    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (FAILED(context.Map(staging.Get(), 0, D3D11_MAP_READ, 0, &mapped))) return false;
    bool ok = true;
    for (std::size_t i = 0; i < expected.size(); ++i) {
        const auto value = static_cast<const unsigned*>(mapped.pData)[i];
        if (value == expected[i]) continue;
        std::fprintf(stderr, "pixel %zu,%zu expected Z/RGB565 %08x, got %08x\n",
            i % Width, i / Width, expected[i], value);
        ok = false;
        break;
    }
    context.Unmap(staging.Get(), 0);
    return ok;
}

bool Read(Surface& surface, Pixels& out)
{
    const auto* pixels = static_cast<const unsigned short*>(surface.Lock());
    if (!pixels) return false;
    for (int y = 0; y < Height; ++y) {
        for (int x = 0; x < Width; ++x) {
            unsigned depth = 0xffff;
            if (y >= Plane.Y && y < Plane.Y + Plane.Height) {
                depth = *reinterpret_cast<const unsigned short*>(DepthBuffer->Get_Buffer_Offset({x, y - Plane.Y}));
            }
            out[y * Width + x] = depth << 16 | pixels[y * (surface.Stride() / 2) + x];
        }
    }
    surface.Unlock();
    return true;
}

bool Run(ID3D11Device& device, ID3D11DeviceContext& context, ZGradientType gradient, unsigned short tint,
    bool write = false)
{
    std::unique_ptr<DSurface> target(DSurface::Create_Memory_Surface(Width, Height));
    std::unique_ptr<DSurface> visible(DSurface::Create_Memory_Surface(Width, Height));
    if (!target || !visible) return false;
    ZBuffer depth(Plane);
    ABuffer alpha(Plane);
    // The first visible scanline crosses each ring end in a different column.
    depth.Pan(-5, 0, 0xffff);
    alpha.Pan(-7, 0, 127);
    depth.Set_Scroll(100);
    alpha.Fill(127);
    alpha.Set(alpha.Get_Buffer_Offset({3, 0}), 1, 0);
    const unsigned short firstZ = gradient == ZGRAD_GROUND ? 50 : 44;
    const auto resetDepth = [&] {
        depth.Fill(0xffff);
        depth.Set(depth.Get_Buffer_Offset({6, 0}), 1, firstZ);
        depth.Set(depth.Get_Buffer_Offset({7, 0}), 1, firstZ - 1);
        depth.Set(depth.Get_Buffer_Offset({8, 0}), 1, firstZ + 1);
        depth.Set(depth.Get_Buffer_Offset({3, 1}), 1, gradient == ZGRAD_GROUND ? 50 : 45);
    };
    resetDepth();
    DepthBuffer = &depth;
    AlphaBuffer = &alpha;
    LogicalSurface = CompositeSurface = target.get();
    VisibleSurface = visible.get();

    std::array<unsigned short, 512> palette;
    for (unsigned i = 0; i < palette.size(); ++i) palette[i] = static_cast<unsigned short>(0x0400 + i);
    BlitTransXlatAlphaZRead<unsigned short> lit(palette.data(), 2);
    BlitTransXlatAlphaZReadWrite<unsigned short> writer(palette.data(), 2);
    const Blitter& body = write ? static_cast<const Blitter&>(writer) : lit;
    std::array<unsigned char, 13 * 6> indices;
    constexpr unsigned char rows[4][9]{
        {1, 1, 0, 2, 2, 3, 1, 255, 3},
        {3, 0, 3, 0, 4, 0, 5, 0, 6},
        {255, 9, 8, 7, 6, 5, 4, 3, 2},
        {0, 10, 20, 30, 40, 50, 60, 70, 80}
    };
    const bool packed = write && gradient == ZGRAD_90DEG;
    const int pitch = packed ? 9 : 13;
    BSurface source(pitch, 6, 1, indices.data());
    const auto draw = [&] {
        // Left clipped by destination, top by source. The surviving rectangle
        // copies nine pixels from (2,1) or packed (0,1) into (3,3).
        indices.fill(0xfd);
        for (int y = 0; y < 4; ++y) std::memcpy(indices.data() + pitch * (y + 1) + (packed ? 0 : 2), rows[y], 9);
        if (!Bit_Blit(*target, Rect(3, 2, 9, 5), Rect(-2, -1, 12, 6),
            source, packed ? Rect(0, 1, 9, 5) : Rect(1, 1, 10, 5),
            Rect(packed ? -2 : -1, -2, 12, 6), body, -50, gradient, 2000, tint)) return false;
        // Reuse the same source immediately. The middle index overwrites the
        // preceding draw while its transparent neighbors preserve that draw.
        indices.fill(0);
        indices[pitch * 4 + 4] = 240;
        return Bit_Blit(*target, Rect(4, 6, 3, 1), source, Rect(3, 4, 3, 1), lit, -50, gradient, 2000);
    };

    Pixels blank{}, expected{}, actual{};
    target->Fill_Rect(Area, Background);
    if (!Read(*target, blank) || !draw() || !Read(*target, expected)) return false;
    const auto color = [&](int x, int y) { return expected[Width * y + x] & 0xffffu; };
    if (write) {
        if (!Check(color(3, 3) == 0x0401u && (expected[3 * Width + 3] >> 16) == firstZ
            && expected[3 * Width + 5] == blank[3 * Width + 5] && color(6, 3) == Background
            && color(7, 3) == Background && (expected[3 * Width + 8] >> 16) == firstZ,
            "CPU reference did not exercise untinted depth writes")) return false;
    } else if (!Check(color(3, 3) == (0x0401u | tint) && color(4, 3) == (0x0501u | tint)
        && color(5, 3) == Background && color(6, 3) == Background && color(7, 3) == Background
        && color(8, 3) == (0x0503u | tint) && color(10, 3) == (0x05ffu | tint)
        && color(3, 4) == (gradient == ZGRAD_GROUND ? (0x0503u | tint) : Background)
        && color(4, 6) == (0x050au | tint) && color(5, 6) == 0x05f0u
        && color(6, 6) == (0x051eu | tint) && color(11, 6) == (0x0550u | tint) && color(12, 6) == Background,
        "CPU reference did not exercise clipping, light, transparency and strict Z")) return false;

    resetDepth();
    target->Fill_Rect(Area, Background);
    {
        OffscreenSpriteFrame frame;
        {
            SpriteBatchScope scope(target.get());
            if (!draw()) return false;
        }
        indices.fill(0);
        palette.fill(0xdead);
        if (!Check(frame.Pending_Count() == 2, "overlapping indexed images were not deferred")) return false;
        const auto& command = frame.Pending_Command(0);
        if (!Check(command.mode == SceneRasterMode::IndexedSprite && command.depthWrite == unsigned(write)
            && command.tint == (write ? 0 : tint) && command.x == 3 && command.y == 3 && command.width == 9 && command.height == 4,
            "wrong indexed command geometry or material")) return false;
        // The clipped raw source and palette were already reused above. A
        // sample of the original transparent index must not paint the SHP,
        // even when the rest of the command can write depth.
        if (!Check(target->Get_Pixel({5, 3}) == Background && frame.Pending_Count() == 2,
            "transparent index caused a CPU replay before GPU publication")) return false;
        {
            SpriteLockScope inspect(target.get());
            if (!Read(*target, actual) || !Check(actual == blank, "CPU painted the deferred sprite")) return false;
            SpriteCopyScope copy(visible.get(), Area, target.get(), Area);
            if (!visible->Blit_From(Area, *target, Area)) return false;
            copy.Commit();
        }
        if (!Check(Render(device, context, *visible, expected, frame), "GPU mismatch")
            || !Read(*visible, actual)) return false;
        // Published depth belongs to the scene. The live Z ring is still deferred.
        for (unsigned i = 0; i < expected.size(); ++i)
            if (!Check(((expected[i] & 0xffff) | (blank[i] & 0xffff0000u)) == actual[i],
                "published color mismatch or early depth write")) return false;
        Flush_Sprite_Batch();
        if (!Read(*target, actual) || !Check(expected == actual, "pending replay mismatch")) return false;
    }

    // Select the later overlapping draw in between two independent draws.
    // Its predecessor must be replayed as well, leaving both ends in order.
    resetDepth();
    target->Fill_Rect(Area, Background);
    for (unsigned i = 0; i < palette.size(); ++i) palette[i] = static_cast<unsigned short>(0x0400 + i);
    const auto edge = [&](int x) {
        indices.fill(1);
        return Bit_Blit(*target, Rect(x, 3, 1, 1), source, Rect(2, 1, 1, 1), lit, -50, gradient, 2000);
    };
    {
        OffscreenSpriteFrame frame;
        {
            SpriteBatchScope scope(target.get());
            if (!edge(13) || !draw() || !edge(0)) return false;
        }
        if (!Check(frame.Pending_Count() == 4, "expected four deferred draws") || !frame.Replay_Pending(2)) return false;
        if (!Check(frame.Pending_Count() == 2 && frame.Pending_Command(0).x == 13
            && frame.Pending_Command(1).x == 0, "partial replay changed surviving order")) return false;
        {
            SpriteLockScope inspect(target.get());
            if (!Read(*target, actual) || !Check(expected == actual, "partial replay lost a predecessor")) return false;
        }
        if (!Flush_Before_Surface_Access(target.get()) || frame.Pending_Count() || !Read(*target, actual)) return false;
        if (!Check((actual[3 * Width + 13] & 0xffff) == 0x0501 && (actual[3 * Width] & 0xffff) == 0x0501,
            "whole-surface replay lost an edge")) return false;
    }
    if (write && gradient == ZGRAD_90DEG) {
        // Clip one row from both ends. Heights 2, 3 and 4 straddle the
        // bottom-anchored gradient's three-row phase boundary.
        constexpr unsigned short rowDepths[3][4]{{48, 48}, {48, 48, 48}, {44, 45, 45, 45}};
        // RLE keeps the original bottom. Check no gradient, upright, then
        // upright with an independent zero-valued depth plane.
        constexpr unsigned short rleDepths[3][4]{{50, 50}, {44, 45, 45}, {46, 46, 46, 46}};
        unsigned char rowsRle[6][3]{{3,0,1}, {3,0,1}, {3,0,1}, {3,0,1}, {3,0,1}, {3,0,1}};
        signed char zeros[6]{};
        BSurface compressed(1, 6, 1, rowsRle), plane(1, 6, 1, zeros);
        RLEBlitTransXlatAlphaZReadWrite<unsigned short> encoded(palette.data(), 2);
        for (int height = 2; height <= 4; ++height) {
            const Rect full(0, 0, 1, height + 2), dest(0, -1, 1, height + 2);
            const auto clipped = [&] {
                indices.fill(1);
                return Bit_Blit(*target, Rect(1, 3, 1, height), dest, source, source.Get_Rect(),
                    full, writer, -50, ZGRAD_90DEG, 2000)
                    && RLE_Blit(*target, Rect(13, 3, 1, height), dest, compressed, full, full, encoded,
                        -50, height == 2 ? ZGRAD_NONE : ZGRAD_90DEG, 2000, 0, height == 4 ? &plane : nullptr);
            };
            resetDepth();
            target->Fill_Rect(Area, Background);
            if (!clipped() || !Read(*target, expected)) return false;
            for (int row = 0; row < height; ++row)
                if (!Check((expected[(3 + row) * Width + 1] >> 16) == rowDepths[height - 2][row],
                    "90DEG clipped row has wrong independent depth") ||
                    !Check((expected[(3 + row) * Width + 13] >> 16) == rleDepths[height - 2][row],
                    "RLE clipped row has wrong independent depth")) return false;
            if (!Check((expected[2 * Width + 1] & 0xffff) == Background
                && (expected[(3 + height) * Width + 1] & 0xffff) == Background,
                "90DEG painted a top or bottom clipped row")) return false;

            resetDepth();
            target->Fill_Rect(Area, Background);
            OffscreenSpriteFrame frame;
            {
                SpriteBatchScope scope(target.get());
                if (!clipped()) return false;
            }
            if (!Check(frame.Pending_Count() == 2 && frame.Pending_Command(0).y == 3
                && frame.Pending_Command(0).height == height, "wrong doubly clipped indexed geometry")) return false;
            {
                SpriteLockScope inspect(target.get());
                SpriteCopyScope copy(visible.get(), Area, target.get(), Area);
                if (!visible->Blit_From(Area, *target, Area)) return false;
                copy.Commit();
            }
            if (!Check(Render(device, context, *visible, expected, frame), "clipped 90DEG GPU mismatch")) return false;
            Flush_Sprite_Batch();
            if (!Read(*target, actual) || !Check(expected == actual, "clipped 90DEG replay mismatch")) return false;
        }
    }
    LogicalSurface = CompositeSurface = nullptr;
    VisibleSurface = nullptr;
    DepthBuffer = nullptr;
    AlphaBuffer = nullptr;
    return true;
}
} // namespace

int main(int argc, char** argv)
{
    if (argc != 2 || (std::strcmp(argv[1], "warp") && std::strcmp(argv[1], "hardware"))) return 2;
    const bool warp = !std::strcmp(argv[1], "warp");
    SetEnvironmentVariableA("YR_X64_GPU_SPRITES", "1");
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> context;
    if (FAILED(D3D11CreateDevice(nullptr, warp ? D3D_DRIVER_TYPE_WARP : D3D_DRIVER_TYPE_HARDWARE,
            nullptr, 0, nullptr, 0, D3D11_SDK_VERSION, device.GetAddressOf(), nullptr, context.GetAddressOf()))
        || device->GetFeatureLevel() < D3D_FEATURE_LEVEL_11_0) return warp ? 1 : 77;
    if (!Run(*device.Get(), *context.Get(), ZGRAD_GROUND, 0x8000)
        || !Run(*device.Get(), *context.Get(), ZGRAD_90DEG, 0)
        || !Run(*device.Get(), *context.Get(), ZGRAD_GROUND, 0x8000, true)
        || !Run(*device.Get(), *context.Get(), ZGRAD_90DEG, 0x8000, true)) return 1;
    std::printf("PASS %s: indexed Bit_Blit, clipping, Z/alpha wrap, source reuse and replay.\n", argv[1]);
    return 0;
}
