// SPDX-License-Identifier: GPL-3.0-or-later
// Run check_battlefield_anim.ps1 -Fixture primitive_line_check. No window or game data.
#define INCLUDE_COM
#include "always.h"
#include "geometry.h"
#include "msanim.h"
#include "dsurface.h"
#include "game/gpu_shroud.h"
#include "simd/planes.h"
#include "display/dx11_effect_line.h"
#include "display/gpu_surface_trace.h"
#include "display/dx11_presenter.h"
#include "abuffer.h"
#include "zbuffer.h"
#include "_surface.h"
#include "game/gpu_sprite_test.h"
#include "game/gpu_effect_line.h"
#include "game/extensions/cone_raster.h"
#include "game/extensions/aurora_arc.h"
#include "tactical.h"
#include <d3d11.h>
#include <wrl/client.h>
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <memory>
#include <utility>
#include <vector>

namespace {
using namespace YR::Display;
using Microsoft::WRL::ComPtr;

constexpr int Width = 288, Height = 144;
constexpr unsigned short Background = 0x39e7, Ink = 0xf81f, Z = 0x1234;
const Rect Area(0, 0, Width, Height);
using Pixels = std::array<unsigned short, Width * Height>;

bool Check(bool ok, const char* what)
{
    if (!ok) std::fprintf(stderr, "%s\n", what);
    return ok;
}

bool Read(Surface& source, Pixels& out)
{
    const auto* pixels = static_cast<const unsigned short*>(source.Lock());
    if (!pixels) return false;
    for (int y = 0; y < Height; ++y)
        std::copy_n(pixels + y * (source.Stride() / 2), Width, out.data() + y * Width);
    source.Unlock();
    return true;
}

bool Render(ID3D11Device& device, ID3D11DeviceContext& context, Surface& visible, const Pixels& expected,
    const Pixels* expectedAlpha = nullptr, int top = 0, const Pixels* expectedDepth = nullptr)
{
    SpriteLockScope inspect(&visible);
    const auto* pixels = visible.Lock();
    if (!pixels) return false;
    Dx11SpriteRaster raster;
    auto* mask = published.shroud.Source();
    const SpriteRasterInput input{Width, Height, {}, {}, published.commands, published.rows,
        published.bytes, published.tables, {},
        {pixels, static_cast<std::size_t>(visible.Stride()), published.depth,
            mask ? std::span<const unsigned short>{} : published.alpha, {}, mask}};
    if (input.commands.front().mode == SceneRasterMode::MaskedLine) {
        auto bad = input;
        auto command = input.commands.front();
        auto slope = input.rows[command.firstRow];
        command.firstRow = 0;
        bad.commands = {&command, 1};
        bad.rows = {&slope, 1};
        command.depthWrite = 1;
        bool rejected = !raster.Render(device, context, bad);
        command.depthWrite = 0;
        slope.pixelCount = 0;
        if (!Check(rejected && !raster.Render(device, context, bad), "accepted invalid masked line")) {
            visible.Unlock();
            return false;
        }
    }
    auto* view = raster.Render(device, context, input);
    visible.Unlock();
    if (!Check(view != nullptr, "DX11 rejected the primitive commands")) return false;

    // Only the off-screen regression test reads the GPU buffer back.
    ComPtr<ID3D11Resource> resource;
    view->GetResource(resource.GetAddressOf());
    ComPtr<ID3D11Buffer> buffer, staging;
    if (FAILED(resource.As(&buffer))) return false;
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
        const auto pixel = static_cast<const unsigned*>(mapped.pData)[i];
        const unsigned depth = expectedDepth ? (*expectedDepth)[i] : i / Width < top ? 0xffff : Z;
        const unsigned alpha = published.alpha.empty() ? 127u : published.alpha[i];
        if (pixel == (depth << 16 | expected[i]) && (mask || alpha ==
            (expectedAlpha ? (*expectedAlpha)[i] : 0))) continue;
        std::fprintf(stderr, "bad RGB565/Z/alpha at %zu,%zu: %08x vs %04x/%04x\n",
            i % Width, i / Width, pixel, expected[i], depth);
        for (const auto& cmd : input.commands) {
            if (!Bounds(cmd).Is_Point_Within({int(i % Width), int(i / Width)})) continue;
            const auto& data = input.rows[cmd.firstRow];
            std::fprintf(stderr, "mode %u (%d,%d) %dx%d tint=%04x params=%u/%u/%d row=%u/%u\n",
                unsigned(cmd.mode), cmd.x, cmd.y, cmd.width, cmd.height, cmd.tint,
                cmd.shadeOffset, cmd.paletteOffset, cmd.baseZ, data.firstColumn, data.pixelCount);
        }
        ok = false;
        break;
    }
    context.Unmap(staging.Get(), 0);
    return ok;
}

bool Draw_Dashes(Surface& target)
{
    bool pattern[16] = {true, true, false, true, false, true, true, true, false, false, false, true};
    int phase = target.Draw_Dashed_Line({0, 138}, {287, 138}, Ink, pattern, 0);
    if (phase != 16) return false;
    phase = target.Draw_Dashed_Line({287, 139}, {0, 139}, 0xf800, pattern, phase);
    if (phase != -1) return false;
    phase = target.Draw_Dashed_Line({205, 138}, {205, 1}, 0x07e0, pattern, phase);
    phase = target.Draw_Dashed_Line({205, 1}, {270, 134}, 0xffe0, pattern, phase);
    target.Draw_Dashed_Line({270, 134}, {8, 44}, 0xaaaa, pattern, phase);
    std::fill_n(pattern, 16, false);
    return target.Draw_Dashed_Line({0, 10}, {255, 10}, 0, pattern, 3) == 3;
}

bool Draw(Surface& target)
{
    const Rect window(7, 5, 260, 100);
    return !target.Draw_Line(window, {-8, -1}, {320, -1}, 1)
        && !target.Draw_Line({-7, 1, 2, 9}, {0, 0}, {1, 8}, 1)
        && target.Draw_Rect(window, {-30, -80, 5, 5}, Ink)
        && target.Draw_Line({0, 0}, {Width - 1, 0}, -1)
        && target.Draw_Line({Width - 1, Height - 1}, {Width - 1, 0}, 0x12345)
        && target.Draw_Line(window, {-10, -10}, {0, 0}, Ink)
        && target.Draw_Line({1, 1}, {5, 3}, 0x07e0)
        && target.Draw_Line({19, 130}, {78, 3}, 0x001f)
        && target.Draw_Line({181, 128}, {117, 0}, 0xffe0)
        && target.Draw_Line({270, 9}, {13, 136}, Ink)
        && target.Draw_Line(window, {-13, 4}, {299, 80}, 0xaaaa)
        && target.Draw_Line({-3, 8, 63, 150}, {-16, 190}, {50, -6}, 0xf800)
        && target.Draw_Line({0, 141}, {280, 142}, 0xffff)
        && target.Draw_Line({286, 143}, {287, 0}, 0x07e0)
        && target.Fill_Rect({10, 9, 31, 40}, 0)
        && target.Draw_Rect(window, {-1, 6, 88, 64}, 0x7bef)
        && target.Draw_Rect({11, 12, 19, 21}, 0xffe0)
        && target.Draw_Rect({180, 7, 1, 40}, 0x7fff)
        && target.Draw_Line({32, 33}, {115, 116}, 0x001f)
        && target.Draw_Line({32, 33}, {32, 33}, Ink)
        && Draw_Dashes(target)
        && target.Draw_Ellipse({144, 72}, 117, 58, Area, Ink)
        && target.Draw_Ellipse({64, 53}, 15, 48, window, 0xf800)
        && target.Draw_Ellipse({-7, 123}, 86, 43, Area, 0x7bef)
        && target.Draw_Ellipse({170, 64}, 0, 51, Area, 0xcccc)
        && target.Draw_Ellipse({170, 64}, 80, 0, Area, 0xeeee)
        && target.Draw_Ellipse({1020, 77}, 1015, 1015, Area, 0x2222)
        && target.Draw_Ellipse({43, 32}, 0, 0, Area, 0xbbbb);
}

bool Compare_Frame(ID3D11Device& device, ID3D11DeviceContext& context, Surface& target, Surface& visible)
{
    DSurface::RedRight = 11;
    DSurface::GreenRight = 5;
    DSurface::BlueRight = 0;
    DSurface::RedLeft = DSurface::BlueLeft = 3;
    DSurface::GreenLeft = 2;
    const auto blend = [&]() {
        return target.Fill_Rect_Trans({-2, 101, 40, 7}, RGBClass(233, 145, 53), 25) &&
            target.Fill_Rect_Trans({10, 105, 120, 8}, RGBClass(0, 0, 0), 60) &&
            target.Fill_Rect_Trans({13, 104, 14, 3}, RGBClass(0, 255, 255), 0) &&
            target.Fill_Rect_Trans({270, 122, 25, 20}, RGBClass(255, 255, 255), 101);
    };
    Pixels expected, actual, blank;
    blank.fill(Background);
    if (!target.Fill_Rect(Area, Background) || !Draw(target) || !blend() || !Read(target, expected)) return false;
    if (!Check(expected[0] == 0xffff && expected[Width - 1] == 0x2345 && expected.back() == 0x2345 &&
        expected[Width + 2] == 0x07e0 && expected[2 * Width + 3] == 0x07e0 &&
        expected[3 * Width + 5] == Background && expected[5 * Width + 7] == Ink &&
        expected[33 * Width + 32] == Ink, "software reference endpoint/clip mismatch")) return false;
    target.Fill_Rect(Area, Background);
    batch.frameActive = true;
    // Simulate the non-borrowing outer foreground lock, including nested fills.
    {
        SpriteLockScope borrow(&target);
        if (!target.Lock()) return false;
    }
    {
        PrimitiveBatchScope primitives(&target);
        if (!Draw(target)) return false;
        const auto before = batch.pending.size();
        if (!blend() || batch.pending.size() != before + 4 || batch.pending.back().command.shadeOffset != 256)
            return false;
    }
    target.Unlock();
    const auto count = batch.pending.size();
    if (!Check(count > 80 && count < 160 && batch.bytes.empty(), "unexpected command count")) return false;
    for (const auto& draw : batch.pending) {
        const auto& cmd = draw.command;
        if (!Check(!cmd.depthWrite && !draw.target.depth && !draw.target.alpha &&
            (cmd.mode == SceneRasterMode::Solid || cmd.mode == SceneRasterMode::ParametricLine ||
             cmd.mode == SceneRasterMode::MidpointEllipse), "invalid primitive bounds/depth")) return false;
    }
    {
        SpriteLockScope inspect(&target);
        if (!Read(target, actual) || !Check(actual == blank, "deferred primitive wrote the CPU base")) return false;
        SpriteCopyScope copy(&visible, Area, &target, Area);
        if (!copy.Copy_Visible_Base()) return false;
        copy.Commit();
    }
    if (!Check(published.commands.size() == count && published.fallback.empty(),
            "publication lost commands or preallocated a recovery frame")
        || !Render(device, context, visible, expected)) return false;
    {
        SpriteLockScope inspect(&visible);
        const auto* pixels = visible.Lock();
        if (!pixels) return false;
        Rgb565FrameView frame{pixels, Width, Height, static_cast<std::size_t>(visible.Stride())};
        Dx11Presenter unavailable;
        long result = S_OK;
        const bool fallback = !Try_Present_Sprites(unavailable, frame, true, result) && FAILED(result) &&
            frame.pixels == pixels && published.fallback.empty() && published.commands.empty() &&
            visible.Is_Locked() && !std::memcmp(pixels, expected.data(), sizeof(expected));
        visible.Unlock();
        if (!Check(fallback, "failed presentation did not reuse the borrowed view")) return false;
    }
    if (!Read(visible, actual) || !Check(actual == expected, "published replay mismatch")) return false;
    Flush_Sprite_Batch();
    if (!Read(target, actual) || !Check(actual == expected, "pending replay mismatch")) return false;
    Clear_Batch();
    return true;
}

bool Check_Access(Surface& target)
{
    if (!target.Draw_Line({0, 0}, {287, 143}, Ink) || !Check(batch.pending.size() == 9,
        "long diagonal did not use nine blocks")) return false;
    auto* alpha = AlphaBuffer;
    AlphaBuffer = nullptr;
    const bool ok = target.Draw_Line({0, 142}, {18, 142}, 0) && batch.pending.size() == 9 &&
        target.Draw_Line({3, 1}, {12, 1}, 0) && batch.pending.size() == 8;
    AlphaBuffer = alpha;
    if (!Check(ok, "software fallback replayed unrelated blocks")) return false;
    auto* held = static_cast<unsigned short*>(target.Lock());
    if (!held) return false;
    const bool immediate = batch.pending.empty() && held[Width + 3] == 0 &&
        target.Draw_Line({0, 0}, {10, 10}, 0xffe0) && held[0] == 0xffe0 &&
        target.Draw_Masked_Line({0, 0}, {10, 10}, 0x07e0, true) && held[0] == 0x07e0 && batch.pending.empty();
    {
        PrimitiveBatchScope primitives(&target);
        if (!target.Lock()) return false;
        if (!Check(target.Draw_Rect({0, 0, 2, 2}, Ink) && held[0] == Ink && batch.pending.empty(),
            "nested borrowed pointer did not see the rectangle")) return false;
        bool pattern[16] = {true};
        if (!Check(target.Draw_Masked_Dashed_Line({0, 0}, {0, 0}, 0, pattern, 0, true) == 1 &&
            !held[0] && batch.pending.empty(), "nested borrowed pointer missed a masked dash")) return false;
        target.Unlock();
    }
    target.Unlock();
    return Check(immediate && !PrimitiveBatchScope::Covers(&target), "ordinary lock deferred a line");
}

bool Check_Replay_Selection(DSurface& target, DSurface& visible)
{
    Clear_Batch();
    batch.frameActive = false;
    if (!target.Fill_Rect(Area, Background)) return false;
    batch.frameActive = true;
    if (!target.Fill_Rect({5, 2, 3, 1}, 1) || !target.Fill_Rect({7, 2, 3, 1}, 2) ||
        !target.Fill_Rect({9, 2, 3, 1}, 3) || !target.Fill_Rect({16, 2, 1, 1}, 4)) return false;
    // Only the last span straddles the copy. Its chained predecessors must replay.
    const Rect crop(10, 0, 10, 4);
    {
        SpriteCopyScope copy(&visible, crop, &target, crop);
        if (!Check(batch.pending.size() == 1 && copy.Copy_Visible_Base(), "partial copy missed dependencies"))
            return false;
        copy.Commit();
    }
    if (published.commands.size() != 1 || visible.Get_Pixel({10, 2}) != 3 ||
        published.commands.size() != 1 || target.Get_Pixel({5, 2}) != 1 || target.Get_Pixel({7, 2}) != 2)
        return false;
    {
        SpriteCopyScope copy(&visible, Area, &target, Area);
        if (!Check(published.commands.size() == 1 && batch.pending.size() == 1 && copy.Copy_Visible_Base(),
                "full replacement replayed the old or new scene")) return false;
        copy.Commit();
    }
    if (visible.Get_Pixel({16, 2}) != 4 || !published.commands.empty()) return false;
    return target.Get_Pixel({16, 2}) == 4 && batch.pending.empty();
}

bool Check_Local_Blit(DSurface& target)
{
    Clear_Batch();
    batch.frameActive = false;
    if (!target.Fill_Rect(Area, Background)) return false;
    batch.frameActive = true;
    SurfaceWork measured;
    struct EndMeasurement { ~EndMeasurement() { surfaceWork = nullptr; } } cleanup;
    surfaceWork = &measured;
    if (!target.Fill_Rect({256, 100, 4, 4}, Ink) || !target.Fill_Rect({8, 6, 4, 2}, Ink)
        || !target.Fill_Rect({10, 6, 1, 1}, 0) || !target.Fill_Rect({6, 6, 1, 1}, Z)
        || batch.pending.size() != 4) return false;
    // Clipping the left four destination pixels skips the first two source pixels.
    // The overlapping transparent stretch needs the pre-write source, including zero.
    if (!Check(target.Blit_From({9, 6, 8, 4}, {-4, 0, 12, 4}, target, Area, {6, 6, 6, 2}, true)
            && batch.pending.size() == 2, "stretch replayed unrelated commands")) return false;
    if (!Check(target.Get_Pixel({9, 6}) == Ink && target.Get_Pixel_Clip({10, 6}, Area) == Ink
            && target.Get_Pixel({13, 6}) == Background && target.Get_Pixel({16, 6}) == Ink
            && target.Put_Pixel({15, 7}, Z) && target.Put_Pixel_Clip({16, 7}, Z, Area)
            && batch.pending.size() == 2, "point access lost the pending batch or changed the sampling phase")) return false;
    {
        SpriteLockScope inspect(&target);
        if (target.Get_Pixel({6, 6}) != Background || batch.pending.size() != 2) return false;
    }
    if (!target.Blit_From({90, 70, 1, 1}, target, {6, 6, 1, 1}) ||
        target.Get_Pixel({90, 70}) != Z || batch.pending.size() != 1) return false;
    auto* held = static_cast<unsigned short*>(target.Lock());
    if (!held) return false;
    const bool ok = batch.pending.empty() && held[100 * Width + 256] == Ink &&
        target.Fill_Rect({15, 7, 2, 1}, Ink) && held[7 * Width + 16] == Ink && batch.pending.empty();
    target.Unlock();
    measured.Report();
    return Check(ok, "ordinary lock or nested fill failed to materialize") &&
        Check(measured.scale.calls == 1 && measured.scale.pixels == 32 &&
            measured.blit.calls == 1 && measured.blit.pixels == 1 && measured.lock.calls == 1 &&
            measured.fill.calls == 1 && measured.fill.pixels == 2, "unexpected software path count");
}

bool Draw_Masked(Surface& target)
{
    bool pattern[16] = {true, true, false, true, false, true, false, false, true, false, true, true, true};
    int phase = target.Draw_Masked_Dashed_Line({0, 6}, {287, 6}, Ink, pattern, 0, false);
    if (phase != 16) return false;
    phase = target.Draw_Masked_Dashed_Line({287, 7}, {0, 7}, 0xf800, pattern, phase, true);
    if (phase != -1) return false;
    // Selected paths carry phase into the next segment, including across a reversal.
    phase = target.Draw_Masked_Dashed_Line({205, 138}, {205, 8}, 0x07e0, pattern, phase, true);
    phase = target.Draw_Masked_Dashed_Line({205, 8}, {270, 134}, 0xffe0, pattern, phase, false);
    phase = target.Draw_Masked_Dashed_Line({270, 134}, {8, 44}, 0xaaaa, pattern, phase, true);
    target.Draw_Masked_Dashed_Line({8, 44}, {4, 137}, 0x3333, pattern, phase, false);
    std::fill_n(pattern, 16, false);
    return target.Draw_Masked_Dashed_Line({0, 10}, {255, 10}, 0, pattern, 3, true) == 3
        && !target.Draw_Masked_Line({-4, 5}, {-1, 10}, Ink, true)
        && target.Draw_Masked_Line({-10, 12}, {300, 85}, 0x12345, true)
        && target.Draw_Masked_Line({287, 143}, {287, 4}, 0x07e0, false)
        && target.Draw_Masked_Line({57, 119}, {33, 71}, 0xffe0, true)
        && target.Draw_Masked_Line({121, 131}, {183, 7}, 0x001f, false)
        && target.Draw_Masked_Line({180, 92}, {215, 127}, 0xabcd, true)
        && target.Draw_Masked_Line({0, 5}, {12, 4}, Ink, false)
        && target.Draw_Masked_Line({0, 4}, {0, 4}, 0xffff, true)
        && target.Draw_Masked_Line({15, 139}, {275, 139}, Ink, true)
        && target.Draw_Masked_Line({15, 139}, {275, 139}, 0x001f, false);
}

bool Compare_Masked(ID3D11Device& device, ID3D11DeviceContext& context, Surface& target, Surface& visible)
{
    constexpr int top = 4;
    const Rect view(0, top, Width, Height - top);
    struct {
        SHPFile shape{};
        unsigned char pixels[Width * (Height - top)]{};
    } mask;
    mask.shape.Count = 1;
    auto& frame = mask.shape.Frames[0];
    frame.Width = mask.shape.Width = Width;
    frame.Height = mask.shape.Height = Height - top;
    frame.Offset = static_cast<int>(reinterpret_cast<char*>(mask.pixels) - reinterpret_cast<char*>(&mask));
    constexpr unsigned char values[] = {0, 1, 0, 255, 0xfe, 0, 64, 0};
    for (int y = 0; y < view.Height; ++y)
        for (int x = 0; x < Width; ++x) mask.pixels[y * Width + x] = values[(x + 3 * y) & 7];

    Pixels expected, actual, alpha, blank;
    blank.fill(Background);
    alpha.fill(127);
    ABuffer ring(view);
    auto* saved = AlphaBuffer;
    AlphaBuffer = &ring;
    ring.Pan(-5, -1, 127);
    const auto compare = [&](bool deferred) {
        Clear_Batch();
        batch.frameActive = false;
        if (!target.Fill_Rect(Area, Background) || !ring.Fill(127)) return false;
        const auto stamp = [&] { Raster::DrawShroudFrame(ring, mask.shape, 0, view.Top_Left(), view, top); };
        stamp();
        if (!deferred) *reinterpret_cast<unsigned short*>(ring.Get_Buffer_Offset({17, 139 - top})) = 0xffff;
        if (!Draw_Masked(target) || !Read(target, expected) || expected[top * Width] != 0xffff) return false;
        for (int y = top; y < Height; ++y) {
            auto* row = reinterpret_cast<unsigned short*>(ring.Get_Buffer_Offset({0, y - top}));
            for (int x = 0; x < Width; ++x) alpha[y * Width + x] = *Blit_Wrap_A_Buffer(row + x);
        }
        if (!target.Fill_Rect(Area, Background)) return false;
        batch.frameActive = true;
        if (deferred) {
            if (!ring.Fill(127)) return false;
            auto capture = Capture_Shroud(&ring, view);
            if (!capture) return false;
            stamp();
        }
        {
            SpriteLockScope borrow(&target);
            if (!target.Lock()) return false;
        }
        {
            PrimitiveBatchScope primitives(&target);
            if (!Draw_Masked(target)) return false;
        }
        target.Unlock();
        const auto count = batch.pending.size();
        if (!Check(count > 15 && batch.rows.size() == 15 && batch.bytes.empty() && batch.tables.empty(),
            "masked lines need one slope per nonempty line and no pixel masks")) return false;
        for (const auto& draw : batch.pending) {
            if (!Check(draw.command.mode == SceneRasterMode::MaskedLine && !draw.command.depthWrite &&
                !draw.target.depth && !draw.target.alpha, "masked line borrowed scene planes or used a different mode")) return false;
        }
        {
            SpriteLockScope inspect(&target);
            if (!Read(target, actual) || !Check(actual == blank, "masked lines modified CPU base")) return false;
            SpriteCopyScope copy(&visible, Area, &target, Area);
            if (!copy.Copy_Visible_Base()) return false;
            copy.Commit();
        }
        if (!Check(published.commands.size() == count && bool(published.shroud.Source()) == deferred,
                "masked line publication lost commands or deferred shroud")
            || !Render(device, context, visible, expected, &alpha, top)) return false;
        if (deferred && !Check(Shroud_Deferred() &&
            *reinterpret_cast<unsigned short*>(Shroud_Offset(ring, {0, 0}, 1, 1, true)) == 127,
            "drawing the line materialized the shroud")) return false;
        if (deferred) {
            Dx11Presenter unavailable;
            Rgb565FrameView fallback{blank.data(), Width, Height, Width * sizeof(unsigned short)};
            long result = S_OK;
            if (!Check(!Try_Present_Sprites(unavailable, fallback, true, result) && FAILED(result) &&
                fallback.pixels == published.fallback.data() && published.commands.empty() &&
                !std::memcmp(fallback.pixels, expected.data(), sizeof(expected)), "masked presentation fallback mismatch"))
                return false;
        }
        if (!Read(visible, actual) || !Check(actual == expected, "published masked replay mismatch")) return false;
        Flush_Sprite_Batch();
        return Read(target, actual) && Check(actual == expected, "pending masked replay mismatch");
    };
    const bool ok = compare(false) && compare(true);
    Clear_Batch();
    Shroud_Reset(ring, false);
    AlphaBuffer = saved;
    return ok;
}

bool Check_Effects(DSurface& target)
{
    DSurface::RedRight = 11;
    DSurface::RedLeft = DSurface::BlueLeft = 3;
    DSurface::GreenRight = 5;
    DSurface::GreenLeft = 2;
    DSurface::BlueRight = 0;
    struct {
        SHPFile shape{};
        unsigned char pixels[8]{};
    } mask;
    mask.shape.Count = 1;
    auto& frame = mask.shape.Frames[0];
    frame.Width = mask.shape.Width = 8;
    frame.Height = mask.shape.Height = 1;
    frame.Offset = static_cast<int>(reinterpret_cast<char*>(mask.pixels) - reinterpret_cast<char*>(&mask));
    const auto draw = [&]() {
        bool dash[16] = {true, true, false, true};
        RGBClass red(240, 32, 48), green(8, 240, 0);
        Point2D a(16, 44), b(36, 33);
        float step = 0.125f, position = 0.0f;
        return target.Draw_Line({256, 110}, {285, 110}, 0xffe0)
            && target.Draw_Line({4, 8}, {32, 8}, 0)
            && target.Draw_Masked_Line({5, 8}, {30, 8}, Ink, false)
            && target.Draw_Masked_Dashed_Line({12, 8}, {19, 8}, 0xf800, dash, 0, true) == 8
            && target.Draw_Depth_Glow_Line(Area, {3, 28}, {36, 22}, 48, 0, 2, true)
            && target.Draw_Depth_Shaded_Line(Area, {6, 8}, {28, 8}, Ink, 3, 54, true)
            && target.DrawRGBMultiplyingLine(Area, {10, 11}, {14, 36}, green, 0.8f, 0, 1)
            && target.Draw_Trail_Line(Area, a, b, red, 90, 12, 6)
            && target.Draw_Ping_Pong_Gradient_Line(Area, {2, 6}, {33, 5}, red, green, step, position)
            // The AA clip origin is (1,1). Both neighboring pixels must be replayed first.
            && target.Draw_Line({41, 12}, {58, 12}, 0)
            && target.Draw_Depth_Antialiased_Line(Area, {40, 10}, {57, 10}, red, 0, 1, false, true, true, true, 0.5f)
            && target.Draw_Line({62, 8}, {62, 28}, Ink)
            && target.Draw_Depth_Antialiased_Line(Area, {60, 26}, {60, 7}, green, 0, 1, false, true, true, true, 0.5f);
    };
    Pixels expected, actual;
    for (bool defer : {false, true}) {
        Clear_Batch();
        batch.frameActive = false;
        if (!target.Fill_Rect(Area, Background) || !DepthBuffer->Fill(0xffff) || !AlphaBuffer->Fill(127)) return false;
        batch.frameActive = defer;
        {
            auto capture = Capture_Shroud(AlphaBuffer, Area, defer);
            if (bool(capture) != defer) return false;
            Raster::DrawShroudFrame(*AlphaBuffer, mask.shape, 0, {12, 8}, Area, 0);
            Raster::DrawShroudFrame(*AlphaBuffer, mask.shape, 0, {256, 110}, Area, 0);
        }
        if (!Check(draw(), "line effect failed")) return false;
        if (defer) {
            SpriteAccessScope nearRead(&target, Rect(0, 0, 70, 50));
            const auto* farAlpha = reinterpret_cast<const unsigned short*>(
                Shroud_Offset(*AlphaBuffer, {256, 110}, 1, 1, true));
            if (!Check(batch.pending.size() == 1 && batch.pending[0].command.x == 256 &&
                Shroud_Deferred() && farAlpha && *farAlpha == 127,
                "effect replayed distant commands or shroud tiles")) return false;
        }
        if (!Read(target, defer ? actual : expected)) return false;
        Shroud_Flush(*AlphaBuffer);
    }
    return Check(expected == actual && actual[8 * Width + 12] == 0xf800 && actual[8 * Width + 14] == 0,
        "masked or depth effect differs from immediate rendering");
}

template<class DrawEffects>
bool Compare_Depth_Lines(ID3D11Device& device, ID3D11DeviceContext& context,
    DSurface& target, Surface& visible, SceneRasterMode mode, DrawEffects draw, bool mixed = false,
    unsigned short background = Background, bool partialReplay = false)
{
    Pixels expected, actual, depth, alpha, blank;
    blank.fill(background);
    const auto reset = [&] {
        Clear_Batch();
        batch.frameActive = false;
        if (!target.Fill_Rect(Area, background) || !DepthBuffer->Fill(0xffff) || !AlphaBuffer->Fill(127)) return false;
        for (int y = 0; y < Height; ++y) {
            auto* a = reinterpret_cast<unsigned short*>(AlphaBuffer->Get_Buffer_Offset({0, y}));
            auto* z = reinterpret_cast<unsigned short*>(DepthBuffer->Get_Buffer_Offset({0, y}));
            for (int x = 0; x < Width; ++x) {
                constexpr unsigned short samples[] = {0, 1, 63, 127, 128, 190, 255, 0};
                alpha[y * Width + x] = *Blit_Wrap_A_Buffer(a + x) = samples[(x + x / 11 + 5 * y) & 7];
                *Blit_Wrap_Z_Buffer(z + x) = x % 7 ? 65535 : (x % 3 ? 0 : DepthBuffer->Get_Scroll() - y);
            }
        }
        return true;
    };
    const auto readDepth = [&](Pixels& out) {
        for (int y = 0; y < Height; ++y) {
            auto* z = reinterpret_cast<unsigned short*>(DepthBuffer->Get_Buffer_Offset({0, y}));
            for (int x = 0; x < Width; ++x) out[y * Width + x] = *Blit_Wrap_Z_Buffer(z + x);
        }
    };
    if (!reset() || !draw() || !Read(target, expected) || !Check(expected != blank, "empty line reference")) return false;
    readDepth(depth);
    if (!reset()) return false;
    batch.frameActive = true;
    {
        SpriteLockScope borrow(&target);
        if (!target.Lock()) return false;
    }
    {
        PrimitiveBatchScope primitives(&target);
        if (!Check(draw(), "depth line submission failed")) return false;
    }
    target.Unlock();
    if (!Check(!batch.pending.empty() && batch.bytes.empty() && batch.tables.empty(), "missing line parameters"))
        return false;
    bool found = false;
    for (const auto& p : batch.pending) {
        if (p.command.mode == mode && p.target.depth) found = true;
        else if (!Check(mixed && (p.command.mode == SceneRasterMode::Solid || Is_Depth_Line(p.command.mode)),
            "unexpected depth line command")) return false;
    }
    if (!Check(found, "missing expected depth mode")) return false;
    {
        SpriteLockScope inspect(&target);
        if (!Read(target, actual) || !Check(actual == blank, "line changed the CPU base")) return false;
        SpriteCopyScope copy(&visible, Area, &target, Area);
        if (!copy.Copy_Visible_Base()) return false;
        copy.Commit();
    }
    if (!Check(!published.commands.empty(), "depth line not published") ||
        !Render(device, context, visible, expected, &alpha, 0, &depth) ||
        !Read(visible, actual) || !Check(actual == expected, "published depth line mismatch")) return false;
    if (partialReplay) {
        // Materialize a narrow intersecting region before the remaining blocks.
        // The final full read checks that replay order, color and Z survive it.
        const auto pending = batch.pending.size();
        SpriteAccessScope first(&target, Rect(19, 11, 13, 19));
        if (!Check(batch.pending.size() < pending, "partial beam access did not replay a block")) return false;
    }
    Flush_Sprite_Batch();
    if (!Read(target, actual) || !Check(actual == expected, "pending depth line mismatch")) return false;
    readDepth(actual);
    return Check(actual == depth, "pending line Z mismatch");
}

// Independent legacy arithmetic pins the zero-fill contract even when CPU and
// GPU share the same erroneous conversion. Exercise every word in each layout.
bool Check_Effect_Color_Layouts()
{
    struct Layout { int rl, rr, gl, gr, bl, br; };
    const Layout saved{DSurface::RedLeft, DSurface::RedRight, DSurface::GreenLeft,
        DSurface::GreenRight, DSurface::BlueLeft, DSurface::BlueRight};
    const auto set = [](Layout v) {
        DSurface::RedLeft = v.rl; DSurface::RedRight = v.rr;
        DSurface::GreenLeft = v.gl; DSurface::GreenRight = v.gr;
        DSurface::BlueLeft = v.bl; DSurface::BlueRight = v.br;
    };
    bool ok = true;
    for (const Layout v : {Layout{3,11,2,5,3,0}, Layout{3,10,3,5,3,0},
        Layout{3,11,3,6,2,0}, Layout{2,10,3,5,3,0}}) {
        set(v);
        const bool is565 = Effect_Line_Is565();
        for (unsigned word = 0; word < 65536; ++word) {
            const auto rgb = Expand_Effect_Line_Color(static_cast<unsigned short>(word), is565);
            if (rgb.Get_Red() != ((word >> v.rr << v.rl) & 255u) ||
                rgb.Get_Green() != ((word >> v.gr << v.gl) & 255u) ||
                rgb.Get_Blue() != ((word >> v.br << v.bl) & 255u)) {
                std::fprintf(stderr, "effect expansion mismatch at %04x layout %d/%d/%d\n",
                    word, v.rr, v.gr, v.br);
                ok = false;
                break;
            }
        }
        if (!ok) break;
        // Trail/shaded alpha can exceed full brightness. Check packing before
        // truncation, including carries into neighboring packed channels.
        for (int red = 0; red <= 508; ++red) {
            const int green = 508 - red, blue = (red * 3) % 509;
            const auto expected = static_cast<unsigned short>(((red >> v.rl) << v.rr) |
                ((green >> v.gl) << v.gr) | ((blue >> v.bl) << v.br));
            if (Pack_Effect_Line_Color(red, green, blue, is565) != expected) {
                std::fprintf(stderr, "effect pack mismatch at %d/%d/%d\n", red, green, blue);
                ok = false;
                break;
            }
        }
        if (!ok) break;
    }
    set(saved);
    return ok;
}

bool Check_Dark_Beams(ID3D11Device& device, ID3D11DeviceContext& context,
    DSurface& target, Surface& visible)
{
    // Include one-bit dark channels, visible black and bright backgrounds.
    // Alpha values above 127 also pin the trail's legacy overflowing pack.
    for (unsigned short background : {0x0000, 0x0020, 0x0841, 0xffff}) {
        if (!Compare_Depth_Lines(device, context, target, visible, SceneRasterMode::Laser, [&] {
            RGBClass ink(255, 249, 247);
            Point2D trailStart(12,24), trailEnd(275,117);
            Draw_Laser(target, Area, {8,20}, {279,113}, -23, 41, 4, 0x112909, 0x102808, .53f);
            Draw_Laser(target, Area, {279,113}, {8,20}, 41, -23, 1, 0, 0x081004, .25f);
            return target.Draw_Depth_Glow_Line(Area, {8,20}, {279,113}, 127, -23, 41, true)
                && target.Draw_Trail_Line(Area, trailStart, trailEnd, ink, 149, -12, 23)
                && target.Draw_Depth_Shaded_Line(Area, {14,26}, {277,119}, 0xffff, -32, 19, false)
                && target.Draw_Depth_Antialiased_Line(Area, {18,28}, {270,121}, ink,
                    -23, 41, true, true, false, true, .625f)
                && target.DrawRGBMultiplyingLine(Area, {22,30}, {268,123}, RGBClass(17,41,9),
                    .71f, -12, 23);
        }, true, background, true)) return false;
    }
    std::puts("PASS dark/bright beam overlap, zero-fill color, alpha overflow and partial Z replay");
    return true;
}

// Actual arc geometry, color, overlap, shroud, depth and immediate/GPU
// replay. Repeating a presentation or panning must not reroll the shapes.
bool Check_Aurora(ID3D11Device& device, ID3D11DeviceContext& context, DSurface& target, Surface& visible)
{
    namespace Arc=GameExtensions::Beams::Aurora;
    YR_WeaponBehaviorV1 a{};
    a.duration=45; a.generations=4; a.ribbons=3; a.jitter_interval=2;
    a.intensity=.28; a.sharpness=.9; a.spread=.35; a.decay=.45;
    a.start_intensity=1.; a.thickness=3; a.z_adjust=-7;
    a.intensity_rgb=0xa0ffd2; a.ribbon2_rgb=0x40a0ff; a.ribbon3_rgb=0xff9060; a.end_rgb=0xb478ff;
    const Arc::Point from{2048,2048,0},to{3096,1000,138};
    const Arc::Scale scale{30./256.,15./256.,fastmath::sin(RAD_60)*(60./CELL_LEPTON_DIAG)};
    if (!Check(Arc::Valid(a,from,to) && !Arc::Valid(a,from,{2055,2048,0}),"arc minimum length")) return false;
    Arc::State state(a,42);
    if (!Check(state.Prepare() && state.segments==96,"arc segment count")) return false;
    int floors=0,projected=0;
    const auto floor=[&](int x,int) { ++floors; return (x&255)*104/256; };
    const auto project=[&](Arc::Vertex& v) {
        ++projected;
        const auto p=v.world;
        const auto iso=Tactical::Rectangular_To_Isometric(Point2D(p.X,p.Y));
        const int z=Tactical::Z_Lepton_To_Pixel(p.Z);
        v.x=iso.X/256; v.y=iso.Y/256-z; v.depth=-z-2;
    };
    const auto draw=[&] {
        int layers=0,submitted=0;
        bool valid=true;
        Arc::VisitStrokes(a,2,[&](Arc::Stroke s) {
            const auto* path=state.Shape(s,from,to,scale,floor,project);
            valid&=s.birth==(layers ? 0 : 2) && std::abs(s.intensity-(layers ? 1.f/3 : 43.f/45))<1.e-5f;
            ++layers;
            state.Draw(path,s,-17,105,Width,Height,a.z_adjust,[](Arc::Point p){return p.X>2900;},
                [&](int x,int y,int ex,int ey,int za,int zb,int width,unsigned rgb,float brightness) {
                    ++submitted;
                    Draw_Laser(target,Area,{x,y},{ex,ey},za,zb,width,rgb,0,brightness);
                });
        });
        return valid && layers==2 && submitted>0 && submitted<576 && floors==570 && projected==582;
    };
    if (!Compare_Depth_Lines(device,context,target,visible,SceneRasterMode::Laser,draw)) return false;
    int count=0;
    Arc::VisitStrokes(a,3,[&](Arc::Stroke s) {
        const auto* shape=state.Shape(s,from,to,scale,floor,project);
        state.Draw(shape,s,-21,107,Width,Height,0,[](Arc::Point){return false;},
            [&](int,int,int,int,int,int,int,unsigned,float){ ++count; });
    });
    Arc::VisitStrokes(a,45,[&](Arc::Stroke){ count=-1; });
    return Check(count>0 && projected==582 && floors==570,"arc reuse, overlap or expiry");
}

bool Check_Laser(ID3D11Device& device, ID3D11DeviceContext& context, DSurface& target, Surface& visible)
{
    Clear_Batch();
    batch.frameActive = false;
    if (!target.Fill_Rect(Area, Background) || !DepthBuffer->Fill(0xffff) || !AlphaBuffer->Fill(127)) return false;
    Draw_Laser(target, Area, {8,36}, {230,36}, 0, 0, 15, 0, 0x9020ff, 1.f);
    Draw_Laser(target, Area, {270,130}, {270,4}, 0, 0, 6, 0x400008, 0, 1.f);
    Draw_Laser(target, Area, {8,95}, {230,95}, 0, 0, 1, 0, 0, .5f);
    Draw_Laser(target, {6,112,72,10}, {-10,5}, {180,5}, 0, 0, INT_MAX, 0x00ff00, 0, 1.f);
    Pixels p;
    if (!Read(target,p)) return false;
    const auto at = [&](int x, int y) { return p[y*Width+x]; };
    const auto green = [&](int x, int y) { return (at(x,y) >> 5) & 63; };
    if (!Check(at(112,36) == 0 && at(112,35) != 0 && at(112,35) == at(112,37) &&
        at(112,21) != Background && at(112,21) == at(112,51) && at(112,12) == Background,
        "black laser must fade to its rim symmetrically")) return false;
    if (!Check(at(270,80) == 0x4001 && green(270,80) < green(268,80) &&
        green(268,80) < green(265,80) && green(265,80) < green(264,80) &&
        at(265,80) == at(275,80) && at(264,80) == Background &&
        at(32,95) == 0x18e3 && at(32,96) == Background && at(6,112) == 0x07e0 &&
        at(77,121) == 0x07e0 && at(78,121) == Background, "laser width, fade, rim or clip")) return false;
    // A caller that still holds the surface must see every strip of a
    // multi-strip laser, including the middle, before it unlocks.
    if (!target.Fill_Rect(Area, Background)) return false;
    batch.frameActive = true;
    const auto* row = static_cast<const unsigned short*>(target.Lock({0, 36}));
    if (!row) return false;
    Draw_Laser(target, Area, {8,36}, {230,36}, 0, 0, 15, 0, 0x9020ff, 1.f);
    const bool immediate = batch.pending.empty() && row[24] == at(24,36) &&
        row[112] == at(112,36) && row[216] == at(216,36);
    target.Unlock();
    batch.frameActive = false;
    if (!Check(immediate, "deferred laser behind a borrowed surface")) return false;
    return Compare_Depth_Lines(device, context, target, visible, SceneRasterMode::Laser, [&] {
        Draw_Laser(target, Area, {-150,1}, {370,130}, -45, 82, 6, 0, 0x7720ff, .88f);
        Draw_Laser(target, Area, {260,27}, {5,114}, 22, -17, 1, 0xff0000, 0, 1.f);
        Draw_Laser(target, {5,3,240,128}, {127,160}, {95,-21}, 11, -29, 32, 0x280010, 0x509933, .63f);
        Draw_Laser(target, Area, {31,5}, {31,140}, 0, 0, 0, 0, 0, 1.f);
        Draw_Laser(target, Area, {115,92}, {117,89}, -22, -27, 36, 0xc80a0a, 0, .5f);
        return true;
    });
}

bool Check_Glow(ID3D11Device& device, ID3D11DeviceContext& context, DSurface& target, Surface& visible)
{
    return Compare_Depth_Lines(device, context, target, visible, SceneRasterMode::DepthGlowLine, [&] {
        return target.Draw_Depth_Glow_Line(Area, {8, 8}, {281, 98}, 63, 0, 17, true)
            && target.Draw_Depth_Glow_Line(Area, {281, 98}, {8, 8}, 94, 17, 0, false)
            && target.Draw_Depth_Glow_Line({5, 3, 220, 118}, {-8, 128}, {77, -15}, 127, 5, -40, false)
            && target.Draw_Depth_Glow_Line(Area, {77, 100}, {192, 14}, 51, 37, -211, true)
            && target.Draw_Depth_Glow_Line(Area, {110, 35}, {111, 35}, 80, 0, 24, false)
            && target.Draw_Depth_Glow_Line(Area, {76, 35}, {76, 35}, 111, 2, 12, true)
            && target.Draw_Depth_Glow_Line(Area, {76, 78}, {76, 9}, 111, 13, 82, true);
    });
}

bool Check_Shaded(ID3D11Device& device, ID3D11DeviceContext& context, DSurface& target, Surface& visible)
{
    return Compare_Depth_Lines(device, context, target, visible, SceneRasterMode::DepthShadedLine, [&] {
        return target.Draw_Depth_Shaded_Line(Area, {3, 15}, {255, 15}, 0x1ffff, 0, 0, true)
            && target.Draw_Depth_Shaded_Line(Area, {255, 15}, {3, 15}, 0, 0, 0, true)
            && target.Draw_Depth_Shaded_Line({7, 6, 249, 120}, {-4, 85}, {240, -7}, 0x83f1, 40, -15, true)
            && target.Draw_Depth_Shaded_Line(Area, {160, 11}, {126, 139}, 0x5678, -140, 55, true)
            && target.Draw_Depth_Shaded_Line(Area, {170, 110}, {193, 2}, 0x1234, 60, 0, false)
            && target.Draw_Depth_Shaded_Line(Area, {181, 10}, {181, 138}, Ink, -32766, -32642, true)
            && target.Draw_Depth_Shaded_Line(Area, {81, 97}, {158, 20}, 0x4efb, -13, -160, true);
    });
}

bool Check_Antialias(ID3D11Device& device, ID3D11DeviceContext& context, DSurface& target, Surface& visible)
{
    RGBClass ink(253, 190, 67), blue(15, 90, 255);
    return Compare_Depth_Lines(device, context, target, visible, SceneRasterMode::DepthAntialiasLine, [&] {
        const Rect clip(7, 6, 240, 125);
        return !target.Draw_Depth_Antialiased_Line(Area, {3, 3}, {3, 3}, ink, 0, 0, true, true, true, true, 0.5f)
            && target.Draw_Depth_Antialiased_Line(Area, {7, 2}, {260, 129}, ink, 0, 57, true, true, true, true, 0.7f)
            && target.Draw_Depth_Antialiased_Line(clip, {258, 10}, {-8, 119}, blue, -17, 23, false, true, false, true, 0.625f)
            && target.Draw_Depth_Antialiased_Line(Area, {3, 115}, {254, 15}, blue, 45, -410, true, false, true, true, 0.1f)
            && target.Draw_Depth_Antialiased_Line(Area, {39, 3}, {41, 140}, ink, -202, 23, false, true, false, false, 0.85f)
            && target.Draw_Depth_Antialiased_Line(Area, {14, 130}, {89, 10}, ink, -10, 35, true, true, false, true, 1.0f)
            && target.Draw_Depth_Antialiased_Line(Area, {15, 9}, {136, 130}, blue, 30, 42, true, true, true, true, 0.45f)
            && target.Draw_Depth_Antialiased_Line(Area, {72, 9}, {72, 128}, ink, -38, -38, false, true, true, true, 0.5f)
            && target.Draw_Depth_Antialiased_Line(Area, {2, 69}, {230, 69}, ink, -56, -88, false, false, false, false, 0.0f);
    });
}

bool Check_Left_Antialias(ID3D11Device& device, ID3D11DeviceContext& context, DSurface& target, Surface& visible)
{
    ABuffer left(Rect(168, 0, Width, Height));
    auto* saved = std::exchange(AlphaBuffer, &left);
    left.Pan(-19, -3, 127);
    RGBClass ink(253, 73, 155);
    const Rect view(168, 3, 111, 134);
    const bool ok = Compare_Depth_Lines(device, context, target, visible, SceneRasterMode::DepthAntialiasLine, [&] {
        return target.Draw_Line({178, 36}, {268, 36}, 0x7fe0)
            && target.Draw_Depth_Antialiased_Line(view, {-4, 32}, {103, 32}, ink, 40, -1, true, true, false, true, 0.7f)
            && target.Draw_Depth_Shaded_Line(view, {70, 100}, {87, 5}, 0x1bdf, 2, 20, true)
            && target.Draw_Depth_Antialiased_Line(view, {27, 123}, {55, 7}, ink, -17, 24, true, true, true, false, 0.1f)
            && target.Draw_Depth_Glow_Line(view, {12, 97}, {72, 3}, 79, -45, -3, false);
    }, true);
    Flush_Sprite_Batch();
    Shroud_Reset(left, false);
    AlphaBuffer = saved;
    return ok;
}

bool Check_Trail(ID3D11Device& device, ID3D11DeviceContext& context, DSurface& target, Surface& visible)
{
    RGBClass ink(255, 169, 79);
    const auto trail = [&](Point2D a, Point2D b, int fade, int za, int zb) {
        return target.Draw_Trail_Line({3, 4, 271, 133}, a, b, ink, fade, za, zb);
    };
    return Compare_Depth_Lines(device, context, target, visible, SceneRasterMode::TrailLine, [&] {
        return !trail({8, 8}, {10, 10}, 7, 0, 0)
            && trail({-8, 5}, {279, 120}, 255, -2, 7)
            && trail({279, 120}, {-8, 5}, 8, 7, -2)
            && trail({15, 108}, {143, 20}, 149, -300, 37)
            && trail({103, 116}, {103, 2}, 71, -8, -53)
            && trail({11, 70}, {17, 103}, 256, -74, -201)
            && trail({68, 4}, {15, 127}, 153, -54, -32);
    });
}

bool Check_Cone(ID3D11Device& device, ID3D11DeviceContext& context, DSurface& target, Surface& visible)
{
    const auto draw = [&](bool depth) {
        GameExtensions::Environment::RasterCone(target, Area, Rect(62, 16, 154, 104),
            {50, 4}, {188, 94}, -48, -2, 320, RGBClass(155, 210, 255), 2560, 2560,
            depth, [](int x, int) { return x >= 10; });
        return true;
    };
    Clear_Batch();
    batch.frameActive = false;
    Pixels pixels;
    if (!target.Fill_Rect(Area, Background) || !draw(false) || !Read(target, pixels)) return false;
    if (!Check(pixels[94 * Width + 204] != Background && pixels[104 * Width + 164] == Background &&
        pixels[94 * Width + 216] == Background && pixels[49 * Width + 119] != Background &&
        pixels[12 * Width + 62] == Background, "cone software footprint, visibility or clipping")) return false;
    if (!Compare_Depth_Lines(device, context, target, visible, SceneRasterMode::RgbMultiplyingLine,
        [&] { return draw(true); })) return false;
    std::puts("PASS 14.3 cone software clip and visibility, RGB565/Z GPU and replay");
    return true;
}

bool Check_Multiply(ID3D11Device& device, ID3D11DeviceContext& context, DSurface& target, Surface& visible)
{
    RGBClass one(253, 40, 19), two(253, 251, 22), three(255, 220, 247);
    return Compare_Depth_Lines(device, context, target, visible, SceneRasterMode::RgbMultiplyingLine, [&] {
        return !target.DrawRGBMultiplyingLine(Area, {3, 16}, {123, 16}, one, 0.01f, 0, 0)
            && target.DrawRGBMultiplyingLine(Area, {3, 16}, {275, 16}, one, 1.0f, 0, 0)
            && target.DrawRGBMultiplyingLine(Area, {273, 67}, {6, 40}, two, 0.9f, 3, 5)
            && target.DrawRGBMultiplyingLine(Area, {47, 89}, {132, 29}, three, 0.65f, -38, 273)
            && target.DrawRGBMultiplyingLine(Area, {91, 132}, {91, 9}, one, 1.15f, 40, -15)
            && target.DrawRGBMultiplyingLine({7, 6, 240, 120}, {167, 140}, {108, -5}, two, 0.71f, -30, 17);
    });
}

bool Check_Gradient(ID3D11Device& device, ID3D11DeviceContext& context, DSurface& target, Surface& visible)
{
    RGBClass from(236, 12, 251), to(4, 254, 7);
    float expectedStep = 0, expectedPosition = 0;
    const auto draw = [&] {
        float rate = 0.075f, p = 0.3125f;
        const Rect clip(4, 4, 259, 128);
        const auto edge = [&](Point2D a, Point2D b) {
            return target.Draw_Ping_Pong_Gradient_Line(clip, a, b, from, to, rate, p);
        };
        if (!edge({-9, 12}, {239, 91}) || !edge({239, 91}, {254, 8}) ||
            !edge({254, 8}, {0, 124}) || !edge({0, 124}, {-9, 12}) || !edge({4, 4}, {4, 4})) return false;
        if (batch.frameActive) {
            if (!Check(rate == expectedStep && p == expectedPosition, "gradient phase changed")) return false;
        } else {
            expectedStep = rate;
            expectedPosition = p;
        }
        rate = -0.125f;
        p = 1.0f;
        return edge({258, 92}, {0, 92}) && edge({5, 1}, {5, 127}) && edge({91, 99}, {91, 11});
    };
    Pixels expected, actual, blank;
    blank.fill(Background);
    Clear_Batch();
    batch.frameActive = false;
    if (!target.Fill_Rect(Area, Background) || !DepthBuffer->Fill(Z) || !AlphaBuffer->Fill(0) ||
        !draw() || !Read(target, expected) || !target.Fill_Rect(Area, Background)) return false;
    batch.frameActive = true;
    if (!draw() || !Check(batch.rows.size() == 8 && batch.bytes.empty(), "gradient submitted pixel data")) return false;
    {
        SpriteLockScope inspect(&target);
        if (!Read(target, actual) || !Check(actual == blank, "gradient changed CPU base")) return false;
        SpriteCopyScope copy(&visible, Area, &target, Area);
        if (!copy.Copy_Visible_Base()) return false;
        copy.Commit();
    }
    if (!Render(device, context, visible, expected) || !Read(visible, actual) ||
        !Check(actual == expected, "published gradient mismatch")) return false;
    Flush_Sprite_Batch();
    return Read(target, actual) && Check(actual == expected, "pending gradient mismatch");
}

// Pack disjoint, padded regions into one off-screen dispatch. Each primitive
// gets its own software reference and initial pixels, including dashed gaps.
// The exhaustive sweep exercises actual SM5 output as well as CPU replay.
struct GpuSweep {
    static constexpr int Size = 1024;
    ID3D11Device& device;
    ID3D11DeviceContext& context;
    Dx11SpriteRaster raster;
    ComPtr<ID3D11Buffer> staging;
    std::vector<unsigned> base = std::vector<unsigned>(Size * Size);
    std::vector<unsigned> expected = base, alpha = base;
    std::vector<SpriteRasterCommand> commands;
    std::vector<SpriteRasterRow> rows;
    int x = 0, y = 0, band = 0;

    bool Flush()
    {
        if (commands.empty()) return true;
        const SpriteRasterInput input{Size, Size, base, alpha, commands, rows, {}, {}};
        auto* result = raster.Render(device, context, input);
        if (!Check(result != nullptr, "sweep render rejected")) return false;
        ComPtr<ID3D11Resource> resource;
        result->GetResource(&resource);
        if (!staging) {
            D3D11_BUFFER_DESC desc{};
            ComPtr<ID3D11Buffer> buffer;
            if (FAILED(resource.As(&buffer))) return false;
            buffer->GetDesc(&desc);
            desc.Usage = D3D11_USAGE_STAGING;
            desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
            desc.BindFlags = desc.MiscFlags = desc.StructureByteStride = 0;
            if (FAILED(device.CreateBuffer(&desc, nullptr, &staging))) return false;
        }
        context.CopyResource(staging.Get(), resource.Get());
        D3D11_MAPPED_SUBRESOURCE mapped{};
        if (FAILED(context.Map(staging.Get(), 0, D3D11_MAP_READ, 0, &mapped))) return false;
        const auto* actual = static_cast<const unsigned*>(mapped.pData);
        const auto mismatch = std::mismatch(expected.begin(), expected.end(), actual);
        const bool ok = mismatch.first == expected.end();
        if (!ok) {
            const auto i = mismatch.first - expected.begin();
            std::fprintf(stderr, "GPU sweep mismatch at %d,%d: %08x vs %08x\n",
                int(i % Size), int(i / Size), actual[i], expected[i]);
        }
        context.Unmap(staging.Get(), 0);
        commands.clear();
        rows.clear();
        x = y = band = 0;
        expected = base;
        return ok;
    }

    bool Add(const Rect& area, const Pixels& after, const Pixels* before = nullptr)
    {
        if (x + area.Width > Size) {
            x = 0;
            y += band;
            band = 0;
        }
        if (y + area.Height > Size && !Flush()) return false;
        for (const auto& draw : batch.pending) {
            auto c = draw.command;
            if (!Check(Contains(area, Bounds(c)), "sweep bounds escaped")) return false;
            c.x += x - area.X;
            c.y += y - area.Y;
            rows.push_back(batch.rows[c.firstRow]);
            c.firstRow = unsigned(rows.size() - 1);
            commands.push_back(c);
        }
        for (int j = 0; j < area.Height; ++j) {
            for (int i = 0; i < area.Width; ++i) {
                const int source = (j + area.Y) * Width + i + area.X;
                const int dest = (j + y) * Size + i + x;
                base[dest] = (unsigned(Z) << 16) | (before ? (*before)[source] : Background);
                expected[dest] = (unsigned(Z) << 16) | after[source];
            }
        }
        band = (std::max)(band, area.Height);
        x += area.Width;
        return true;
    }
};

bool Check_Ellipses(Surface& target, Surface& reference, GpuSweep& gpu)
{
    Pixels expected, actual;
    for (int rx = 1; rx <= 69; ++rx) {
        for (int ry = 1; ry <= 69; ++ry) {
            Clear_Batch();
            batch.frameActive = false;
            target.Fill_Rect(Area, Background);
            reference.Fill_Rect(Area, Background);
            const Rect clip = (rx + ry) & 1 ? Area : Rect(5, 4, Width - 13, Height - 11);
            const Point2D center(rx % 3 ? 98 : 15, ry % 3 ? 72 : 133);
            if (!reference.Draw_Ellipse(center, rx, ry, clip, Ink) || !Read(reference, expected)) return false;
            batch.frameActive = true;
            const Rect tile = Intersect(Area, Rect(center.X - rx - 1, center.Y - ry - 1, 2 * rx + 3, 2 * ry + 3));
            if (!target.Draw_Ellipse(center, rx, ry, clip, Ink) || batch.pending.empty() ||
                batch.pending.size() > 24 || !batch.bytes.empty() || batch.rows.size() != 1 ||
                !gpu.Add(tile, expected) || !Read(target, actual) || actual != expected) {
                std::fprintf(stderr, "ellipse mismatch at rx=%d ry=%d\n", rx, ry);
                return false;
            }
        }
    }
    return true;
}

bool Check_Panned_Alpha(Surface& target)
{
    // The first row of the line crosses the physical end five columns in.
    // Its step to the preceding row then crosses the start of the ring.
    AlphaBuffer->Pan(-5, -1, 127);
    bool pattern[16];
    std::fill_n(pattern, 16, true);
    for (bool zero : {false, true}) {
        if (!AlphaBuffer->Fill(zero ? 0 : 127)) return false;
        for (bool dashed : {false, true}) {
            Clear_Batch();
            batch.frameActive = false;
            target.Fill_Rect(Area, Background);
            batch.frameActive = true;
            if (dashed) {
                if (target.Draw_Masked_Dashed_Line({0, 1}, {12, 0}, Ink, pattern, 0, zero) != 12) return false;
            } else if (!target.Draw_Masked_Line({0, 1}, {12, 0}, Ink, zero)) return false;
            Pixels pixels;
            if (!Read(target, pixels)) return false;
            for (int x = 0; x < 12; ++x) {
                if (!Check(pixels[(x < 7 ? Width : 0) + x] == Ink, "panned alpha wrap lost a pixel")) return false;
            }
        }
    }
    return true;
}

bool Check_Masked_Copies(Surface& target, Surface& other)
{
    Clear_Batch();
    batch.frameActive = false;
    if (!target.Fill_Rect(Area, Background) || !other.Fill_Rect(Area, Background) || !AlphaBuffer->Fill(0)) return false;
    *reinterpret_cast<unsigned short*>(AlphaBuffer->Get_Buffer_Offset({7, 9})) = 1;
    batch.frameActive = true;
    if (!target.Draw_Masked_Line({0, 9}, {35, 9}, Ink, true) ||
        !target.Draw_Masked_Line({160, 79}, {255, 93}, 0xffff, true) || batch.pending.size() != 4) return false;
    const Rect source(0, 8, 36, 3), shifted(81, 24, 36, 3);
    const auto copy = [&](const Rect& dest) {
        SpriteCopyScope pass(&other, dest, &target, source);
        if (!other.Blit_From(dest, target, source)) return false;
        pass.Commit();
        return true;
    };
    // Intermediate shifted copies cannot use alpha at the new coordinates.
    // Same-position copies can stay deferred until the destination is read.
    Pixels pixels;
    if (!copy(shifted) || batch.pending.size() != 3 || !Read(other, pixels) ||
        !Check(pixels[25 * Width + 87] == Ink && pixels[25 * Width + 88] == Background,
            "shifted copy did not use source alpha")) return false;
    if (!target.Draw_Masked_Line({0, 9}, {35, 9}, 0xf800, false) ||
        !copy(source) || batch.pending.size() != 4 || !Read(other, pixels) ||
        !Check(batch.pending.size() == 3 && pixels[9 * Width + 6] == Ink && pixels[9 * Width + 7] == 0xf800,
            "masked copy replay lost color or replayed a distant block")) return false;
    // The diagonal ends at x=254. Accessing the omitted endpoint must keep all blocks pending.
    {
        SpriteAccessScope endpoint(&target, Rect(255, 93, 1, 1));
        if (batch.pending.size() != 3) return false;
    }
    {
        SpriteAccessScope start(&target, Rect(160, 79, 1, 1));
        if (batch.pending.size() != 2) return false;
    }
    Flush_Sprite_Batch();
    return true;
}

bool Sweep(Surface& target, Surface& reference, GpuSweep& gpu)
{
    // Cover all slopes through two block boundaries, including ties, both signs
    // and reversed endpoints. The non-composite surface runs the original loops.
    Pixels expected, actual;
    bool pattern[16] = {true, false, true, true, false, false, true, false, true, true, false, true};
    if (!AlphaBuffer->Fill(0)) return false;
    for (int dx = 0; dx <= 66; ++dx) {
        for (int dy = -66; dy <= 66; ++dy) {
            const Point2D a(1, 67), b(1 + dx, 67 + dy);
            const Rect tile(0, (std::min)(a.Y, b.Y) - 1, dx + 3, std::abs(dy) + 3);
            const auto& start = dy & 1 ? b : a;
            const auto& end = dy & 1 ? a : b;
            Clear_Batch();
            batch.frameActive = false;
            target.Fill_Rect(Area, Background);
            reference.Fill_Rect(Area, Background);
            if (!reference.Draw_Line(start, end, Ink) || !Read(reference, expected)) return false;
            batch.frameActive = true;
            if (!target.Draw_Line(start, end, Ink) || batch.pending.empty() || batch.pending.size() > 3 ||
                batch.rows.size() != 1 || !batch.bytes.empty() ||
                ((!dx || !dy) && (batch.pending.size() != 1 || !batch.bytes.empty())) ||
                !gpu.Add(tile, expected) || !Read(target, actual) || actual != expected || !batch.pending.empty()) {
                std::fprintf(stderr, "replay mismatch at dx=%d dy=%d\n", dx, dy);
                return false;
            }
            const int phase = (dx + dy) & 15;
            const int next = reference.Draw_Dashed_Line(end, start, 0, pattern, phase);
            if (target.Draw_Dashed_Line(end, start, 0, pattern, phase) != next || !batch.bytes.empty() ||
                !Read(reference, expected) || !gpu.Add(tile, expected, &actual) ||
                !Read(target, actual) || expected != actual) {
                std::fprintf(stderr, "dash mask or phase mismatch at dx=%d dy=%d\n", dx, dy);
                return false;
            }
            Clear_Batch();
            if (!reference.Draw_Masked_Line(start, end, 0x07e0, true) ||
                !target.Draw_Masked_Line(start, end, 0x07e0, true) || batch.pending.empty() ||
                batch.pending.size() > 3 || batch.rows.size() != 1 || !batch.bytes.empty() ||
                !Read(reference, expected) || !gpu.Add(tile, expected, &actual) ||
                !Read(target, actual) || expected != actual) {
                std::fprintf(stderr, "masked solid mismatch at dx=%d dy=%d\n", dx, dy);
                return false;
            }
            const int masked = reference.Draw_Masked_Dashed_Line(end, start, Ink, pattern, next, true);
            if (target.Draw_Masked_Dashed_Line(end, start, Ink, pattern, next, true) != masked ||
                !Read(reference, expected) || !gpu.Add(tile, expected, &actual) ||
                !Read(target, actual) || expected != actual) {
                std::fprintf(stderr, "masked dash or phase mismatch at dx=%d dy=%d\n", dx, dy);
                return false;
            }
        }
    }
    return true;
}

bool Run(ID3D11Device& device, ID3D11DeviceContext& context)
{
    std::unique_ptr<DSurface> target(DSurface::Create_Memory_Surface(Width, Height));
    std::unique_ptr<DSurface> visible(DSurface::Create_Memory_Surface(Width, Height));
    std::unique_ptr<DSurface> reference(DSurface::Create_Memory_Surface(Width, Height));
    if (!target || !visible || !reference) return false;
    ZBuffer depth(Area);
    ABuffer alpha(Area);
    depth.Fill(Z);
    alpha.Fill(0);
    DepthBuffer = &depth;
    AlphaBuffer = &alpha;
    LogicalSurface = CompositeSurface = target.get();
    VisibleSurface = visible.get();
    GpuSweep gpu{device, context};
    const bool ok = Check_Effect_Color_Layouts() && Compare_Frame(device, context, *target, *visible) &&
        Check_Access(*target) &&
        Check_Local_Blit(*target) && Check_Replay_Selection(*target, *visible) &&
        Compare_Masked(device, context, *target, *visible) &&
        Check_Effects(*target) && Check_Laser(device, context, *target, *visible) &&
        Check_Aurora(device, context, *target, *visible) &&
        Check_Dark_Beams(device, context, *target, *visible) &&
        Check_Glow(device, context, *target, *visible) &&
        Check_Shaded(device, context, *target, *visible) && Check_Antialias(device, context, *target, *visible) &&
        Check_Left_Antialias(device, context, *target, *visible) &&
        Check_Trail(device, context, *target, *visible) && Check_Multiply(device, context, *target, *visible) &&
        Check_Cone(device, context, *target, *visible) &&
        Check_Gradient(device, context, *target, *visible) &&
        Check_Panned_Alpha(*target) && Check_Masked_Copies(*target, *reference) &&
        Sweep(*target, *reference, gpu) && Check_Ellipses(*target, *reference, gpu) && gpu.Flush();
    batch.frameActive = false;
    Clear_Batch();
    Forget_Sprite_Surface(visible.get());
    Shroud_Reset(alpha, false);
    LogicalSurface = CompositeSurface = nullptr;
    VisibleSurface = nullptr;
    DepthBuffer = nullptr;
    AlphaBuffer = nullptr;
    return ok;
}
} // namespace

int main(int argc, char** argv)
{
    if (argc != 2 || (std::strcmp(argv[1], "warp") && std::strcmp(argv[1], "hardware"))) return 2;
    const bool warp = !std::strcmp(argv[1], "warp");
    YR::Simd::Initialize("Auto");
    SetEnvironmentVariableA("YR_X64_GPU_SPRITES", "1");
    SetEnvironmentVariableA("YR_X64_GPU_TERRAIN", "1");
    SetEnvironmentVariableA("YR_X64_GPU_SHROUD", "1");
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> context;
    if (FAILED(D3D11CreateDevice(nullptr, warp ? D3D_DRIVER_TYPE_WARP : D3D_DRIVER_TYPE_HARDWARE,
        nullptr, 0, nullptr, 0, D3D11_SDK_VERSION, device.GetAddressOf(), nullptr, context.GetAddressOf()))
        || device->GetFeatureLevel() < D3D_FEATURE_LEVEL_11_0) return warp ? 1 : 77;
    if (!Run(*device.Get(), *context.Get())) return 1;
    std::printf("PASS %s: lines, rectangles, RGB565/Z, shroud, replay, locks, copies, effects, "
        "GPU and replay for 8911 masked and unmasked solid/dashed slopes and 4761 ellipses.\n", argv[1]);
    return 0;
}
