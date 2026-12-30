// SPDX-License-Identifier: GPL-3.0-or-later
#define INCLUDE_COM
#include "always.h"
#include "_convert.h"
#include "ccfile.h"
#include "cd.h"
#include "draw.h"
#include "geometry.h"
#include "ini.h"
#include "mixfile.h"
#include "palette.h"
#include "pk.h"
#include "ramfile.h"
#include "radar.h"
#include "bsurface.h"
#include "shapebtn.h"
#include "shapeset.h"
#include "lightcon.h"
#include "_rect.h"
#include "bitfont.h"
#include "cctooltip.h"
#include "dialog.h"
#include "goptions.h"
#include "scheme.h"
#include "tactical.h"
#include "building.h"
#include "builtype.h"
#include "game/water_animation.h"
#include "display/dx11_frame_renderer.h"
#include "house.h"
#include "scheme.h"
#include "map.h"
#include "cell.h"
#include "game/gpu_hud_shape.h"
#include "game/cameo_statistics.h"

#include <DirectXPackedVector.h>
#include <d3d11.h>
#include <wrl/client.h>

#include <array>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "game/gpu_sprite_test.h"
#include "palette_bank.h"

extern const char Keys[];
extern RGBClass DAT_00B0FA1C;
extern unsigned short ODRComponentMask, ODGComponentMask, ODBComponentMask;
void __fastcall ODFillRectTrans(Rect*, Surface*, unsigned short, int);

namespace {
using namespace YR::Display;
using Microsoft::WRL::ComPtr;

constexpr int Width = 34, Height = 15, SideWidth = 13;
constexpr unsigned short World = 0x21c9, Sidebar = 0x7b6b;
using Pixels = std::array<unsigned, Width * Height>;

struct ColorSetup : DSurface {
    static void Set_RGB565()
    {
        PrimaryColorMode = COLORMODE_565;
        RedRight = 11;
        RedLeft = 3;
        GreenRight = 5;
        GreenLeft = 2;
        BlueRight = 0;
        BlueLeft = 3;
        HalfbrightMask = 0x7bef;
        QuarterbrightMask = 0x39e7;
    }
};

struct Shape {
    SHPFile file{};
    std::array<unsigned char, 30> data{};

    explicit Shape(bool rle)
    {
        file.Width = 10;
        file.Height = 6;
        file.Count = 1;
        auto& frame = file.Frames[0];
        frame.Left = 1;
        frame.Top = 1;
        frame.Width = 6;
        frame.Height = 4;
        frame.Flags = rle ? 3 : 1;
        frame.Offset = static_cast<int>(reinterpret_cast<const char*>(data.data()) -
            reinterpret_cast<const char*>(&file));
        if (rle) {
            // Row 1 and 3 end in three literals after the three transparent pixels.
            data = {8, 0, 3, 0, 2, 1, 2, 3, 7, 0, 0, 3, 1, 2, 3,
                8, 0, 2, 2, 2, 0, 2, 1, 7, 0, 0, 3, 3, 2, 1};
        } else {
            data = {1, 0, 3, 2, 0, 1, 0, 2, 0, 2, 1, 0, 2, 3, 1, 0, 1, 2, 3, 1, 0, 0, 2, 3};
        }
    }

    const ShapeSet* Get() const { return reinterpret_cast<const ShapeSet*>(&file); }
};

struct Packet {
    std::vector<SpriteRasterCommand> commands;
    std::vector<SpriteRasterRow> rows;
    std::vector<unsigned> bytes;
    std::array<unsigned, 3 * 256> tables{};

    bool Add(HudShapeDraw draw, int copyX, unsigned paletteOffset)
    {
        const auto firstRow = static_cast<unsigned>(rows.size());
        const auto store = [&](const unsigned char* source, unsigned size) {
            const auto offset = static_cast<unsigned>(bytes.size() * sizeof(unsigned));
            bytes.resize(bytes.size() + (size + 3) / 4);
            std::memcpy(reinterpret_cast<unsigned char*>(bytes.data()) + offset, source, size);
            return offset;
        };
        if (!Append_Hud_Shape_Rows(draw, store, [&](auto row) { rows.push_back(row); })) return false;
        if (draw.palette) std::copy_n(draw.palette, 256, tables.begin() + paletteOffset);
        draw.dest.X += copyX;
        commands.push_back(Hud_Shape_Command(draw, firstRow, 0, paletteOffset));
        return true;
    }
};

bool Copy_Side(DSurface& visible, const DSurface& sidebar, int x)
{
    const Rect dest(x, 0, SideWidth, Height);
    return visible.Fill(World) && visible.Blit_From(dest, sidebar, sidebar.Get_Rect(), false, false);
}

bool Read(DSurface& surface, std::span<unsigned> out)
{
    const unsigned width = surface.Get_Width(), height = surface.Get_Height();
    if (out.size() != width * height) return false;
    const auto* pixels = static_cast<const unsigned short*>(surface.Lock());
    if (!pixels) return false;
    for (unsigned y = 0; y < height; ++y) {
        for (unsigned x = 0; x < width; ++x) {
            // Include zero and nontrivial scene depths in the shader comparison.
            const unsigned z = ((y + x) % 7) * 9137u;
            out[y * width + x] = (z << 16) | pixels[y * (surface.Stride() / 2) + x];
        }
    }
    surface.Unlock();
    return true;
}

bool Compare(ID3D11Device& device, ID3D11DeviceContext& context, Dx11SpriteRaster& raster,
    const SpriteRasterInput& input, std::span<const unsigned> expected, ColorOutput888* colors = nullptr)
{
    RasterFailure why{};
    auto* output = raster.Render_Checked(device, context, input, why, colors);
    if (!output) return false;
    if (colors) {
        if (colors->status != ColorStatus888::Ready || !colors->view) {
            std::fprintf(stderr, "Missing RGB888 output: status=%u mode=%u\n",
                unsigned(colors->status), colors->rejectedMode);
            return false;
        }
        output = colors->view;
    }

    // Only the test reads back rendered pixels.
    ComPtr<ID3D11Resource> resource;
    ComPtr<ID3D11Buffer> source, staging;
    output->GetResource(resource.GetAddressOf());
    if (FAILED(resource.As(&source))) return false;
    D3D11_BUFFER_DESC desc{};
    source->GetDesc(&desc);
    desc.Usage = D3D11_USAGE_STAGING;
    desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    desc.BindFlags = desc.MiscFlags = desc.StructureByteStride = 0;
    if (FAILED(device.CreateBuffer(&desc, nullptr, staging.GetAddressOf()))) return false;
    context.CopyResource(staging.Get(), source.Get());
    D3D11_MAPPED_SUBRESOURCE map{};
    if (FAILED(context.Map(staging.Get(), 0, D3D11_MAP_READ, 0, &map))) return false;
    const auto* actual = static_cast<const unsigned*>(map.pData);
    bool ok = true;
    for (unsigned i = 0; i < expected.size(); ++i) {
        if (actual[i] == expected[i]) continue;
        std::fprintf(stderr, "pixel %u,%u expected %08x, got %08x\n",
            i % input.width, i / input.width, expected[i], actual[i]);
        ok = false;
        break;
    }
    context.Unmap(staging.Get(), 0);
    return ok;
}

bool Check_Publication(ID3D11Device& device, ID3D11DeviceContext& context, Dx11SpriteRaster& raster,
    ConvertClass& ui, DSurface& sidebar, DSurface& visible, int sideX, bool refreshSidebar = false)
{
    const Rect worldBounds(0, 0, Width - SideWidth, Height);
    const Rect sideRect(sideX, 0, SideWidth, Height);
    const Rect worldRect(sideX ? 0 : SideWidth, 0, worldBounds.Width, Height);
    std::unique_ptr<DSurface> world(DSurface::Create_Memory_Surface(worldBounds.Width, Height));
    std::unique_ptr<DSurface> reference(DSurface::Create_Memory_Surface(SideWidth, Height));
    if (!world || !reference || !world->Fill(World) || !reference->Fill(Sidebar) || !sidebar.Fill(Sidebar)) return false;
    Shape raw(false), rle(true);
    const Rect bounds = sidebar.Get_Rect();
    const Point2D first(0, 4), second(1, 5);
    Draw_Shape(*reference, ui, raw.Get(), 0, first, bounds);
    Draw_Shape(*reference, ui, rle.Get(), 0, second, bounds);
    Pixels expected{};
    if (!Copy_Side(visible, *reference, sideX) || !Read(visible, expected) || !visible.Fill(World)) return false;

    ZBuffer depth(worldBounds);
    ABuffer alpha(worldBounds);
    depth.Fill(0x1234);
    alpha.Fill(73);
    DepthBuffer = &depth;
    AlphaBuffer = &alpha;
    SidebarSurface = &sidebar;
    VisibleSurface = &visible;
    CompositeSurface = world.get();
    batch.frameActive = true;

    const Rect marker(3, 4, 2, 2);
    const auto publishWorld = [&]() {
        // Exercise HUD row offsets after nonempty tactical data.
        const unsigned char mask[] = {0xc0, 0xc0};
        if (!Try_Queue_Glyph(*world, marker.X, marker.Y, 2, 2, mask, 1, 0, 0xf81f)) return false;
        SpriteCopyScope copy(&visible, worldRect, world.get(), worldBounds);
        if (!visible.Blit_From(worldRect, *world, worldBounds, false, true)) return false;
        copy.Commit();
        Clear_Batch();
        return true;
    };
    const auto compare = [&]() {
        SpriteLockScope lock(&visible);
        const auto* pixels = visible.Lock();
        if (!pixels) return false;
        Pixels exact = expected;
        for (int y = 0; y < Height; ++y) {
            for (int x = 0; x < Width; ++x) {
                const auto i = static_cast<std::size_t>(y * Width + x);
                const unsigned z = published.depth.empty() ? 0xffffu : published.depth[i];
                exact[i] = (exact[i] & 65535u) | (z << 16);
                if (marker.Is_Point_Within({x - worldRect.X, y})) exact[i] = (exact[i] & 0xffff0000u) | 0xf81f;
            }
        }
        const SpriteRasterInput input{Width, Height, {}, {}, published.commands, published.rows,
            published.bytes, published.tables, {},
            {pixels, static_cast<std::size_t>(visible.Stride()), published.depth, published.alpha}};
        const bool ok = Compare(device, context, raster, input, exact);
        visible.Unlock();
        return ok;
    };

    {
        SidebarPanelScope bar(SidebarPanelScope::CommandBar);
        Draw_Shape(*world, ui, rle.Get(), 0, {-2, -2}, worldBounds);
        if (batch.pending.size() != 1 || batch.pending.front().command.depthWrite ||
            batch.pending.front().command.baseZ != -1) return false;
        Flush_Sprite_Batch();
        if (!world->Fill(World)) return false;
        Flush_Sprite_Batch();
        Clear_Batch();
    }
    Begin_Sidebar_Pips(sidebar);
    const bool captured = Try_Queue_Sidebar_Pip(sidebar, ui, raw.Get(), 0, first, bounds) &&
        Try_Queue_Sidebar_Pip(sidebar, ui, rle.Get(), 0, second, bounds);
    const bool mapped = captured && Blit_Sidebar_Hud(visible, sideRect, sidebar, bounds) && sidebarCopy.pending;
    bool ok = mapped && publishWorld() && published.commands.size() == 3 && !sidebarCopy.pending && compare();
    if (!ok) std::fprintf(stderr, "First publish: captured=%d, mapped=%d, count=%zu, pending=%d\n",
        captured, mapped, published.commands.size(), sidebarCopy.pending);

    if (refreshSidebar) {
        // Publish the world once. Subsequent sidebar patches must preserve
        // its glyph without another tactical copy or queue submission.
        std::unique_ptr<DSurface> baseline(DSurface::Create_Memory_Surface(Width, Height));
        const Rect credit(0, 0, SideWidth, 2);
        const auto updateExpected = [&]() {
            return baseline && Copy_Side(*baseline, *reference, sideX) && Read(*baseline, expected);
        };
        const auto patch = [&](unsigned short color) {
            {
                SidebarPanelScope panel(SidebarPanelScope::Credits);
                if (!reference->Fill_Rect(bounds, credit, color) ||
                    !sidebar.Fill_Rect(bounds, credit, color)) return false;
            }
            return updateExpected() &&
                Blit_Sidebar_Hud(visible, credit + sideRect.Top_Left(), sidebar, credit) &&
                sidebarCopy.pending && SpriteDetail::Refresh_Published_Sidebar() &&
                !sidebarCopy.pending && published.hudStart == 1 &&
                published.commands.size() == 4 && compare();
        };
        ok = ok && patch(0x1234);
        const auto rows = published.rows.size(), bytes = published.bytes.size(), tables = published.tables.size();
        ok = ok && patch(0x5678) && published.rows.size() == rows &&
            published.bytes.size() == bytes && published.tables.size() == tables &&
            patch(0x4321) && published.rows.size() == rows &&
            published.bytes.size() == bytes && published.tables.size() == tables;
        if (ok) {
            // This overlay is non-idempotent: replaying a stale HUD suffix
            // after the CPU read would darken it a second time.
            Rect shade(2, 0, 4, 2);
            ODRComponentMask = 0xf800;
            ODGComponentMask = 0x07e0;
            ODBComponentMask = 0x001f;
            ODFillRectTrans(&shade, reference.get(), 0, 0xaf);
            {
                SidebarPanelScope panel(SidebarPanelScope::Cameo(0));
                ok = Try_Queue_Cameo_Backdrop(sidebar, shade);
            }
            ok = ok && updateExpected() &&
                Blit_Sidebar_Hud(visible, credit + sideRect.Top_Left(), sidebar, credit) &&
                sidebarCopy.pending && SpriteDetail::Refresh_Published_Sidebar() &&
                !sidebarCopy.pending && published.commands.size() == 5 && compare() &&
                visible.Get_Pixel(shade.Top_Left() + sideRect.Top_Left()) == reference->Get_Pixel(shade.Top_Left()) &&
                !sidebarCopy.pass && published.commands.size() == 1 && compare() &&
                !SpriteDetail::Refresh_Published_Sidebar() && published.commands.size() == 1 && compare();
        }
        Hide_Sidebar_Hud();
        batch.frameActive = false;
        Clear_Batch();
        Forget_Sprite_Surface(&visible);
        CompositeSurface = nullptr;
        SidebarSurface = nullptr;
        VisibleSurface = nullptr;
        DepthBuffer = nullptr;
        AlphaBuffer = nullptr;
        if (!ok) std::fprintf(stderr, "Sidebar-only refresh, storage bounds or single CPU replay failed (x=%d).\n", sideX);
        return ok;
    }

    // A credit-only update and another tactical frame must preserve the power meter.
    const Rect credit(0, 0, SideWidth, 2);
    const bool retained = ok && Blit_Sidebar_Hud(visible, credit + sideRect.Top_Left(), sidebar, credit) &&
        publishWorld() && published.commands.size() == 3 && compare();
    if (ok && !retained) std::fprintf(stderr, "Credit-only copy lost the retained power meter.\n");
    ok = retained;

    // A clipped copy crossing the first pip requires software source replay. The
    // corresponding placement is replayed before that partial visible replacement.
    const Point2D firstPixel(1, 5);
    const Rect partial(firstPixel.X, firstPixel.Y, 1, 1);
    const bool partialCopy = ok && Blit_Sidebar_Hud(visible, partial + sideRect.Top_Left(), sidebar, partial);
    const bool noDeferred = !sidebarPips && !sidebarCopy.pass;
    const auto sourceColor = sidebar.Get_Pixel(firstPixel);
    const auto destColor = visible.Get_Pixel(firstPixel + sideRect.Top_Left());
    const bool replayed = partialCopy && noDeferred && sourceColor == ui.Convert_Pixel(1) &&
        destColor == ui.Convert_Pixel(1);
    if (ok && !replayed) std::fprintf(stderr, "Partial copy=%d, no deferred=%d, source=%04x, dest=%04x, expected=%04x.\n",
        partialCopy, noDeferred, sourceColor, destColor, ui.Convert_Pixel(1));
    ok = replayed;
    // Resolving a partial HUD replacement cannot require replaying the
    // independent world glyph. The visible HUD must now be in the base.
    if (ok && (published.commands.size() != 1 || !compare())) {
        std::fprintf(stderr, "Sidebar replacement consumed or damaged the tactical scene.\n");
        ok = false;
    }

    // A visible CPU read after publication must apply a non-idempotent
    // overlay exactly once, including the source replay on hide.
    if (ok) {
        SidebarPanelScope panel(SidebarPanelScope::Cameo(0));
        Rect shade(2, 3, 4, 3);
        ODRComponentMask = 0xf800;
        ODGComponentMask = 0x07e0;
        ODBComponentMask = 0x001f;
        ODFillRectTrans(&shade, reference.get(), 0, 0xaf);
        const auto value = reference->Get_Pixel(shade.Top_Left());
        ok = Try_Queue_Cameo_Backdrop(sidebar, shade) &&
            Blit_Sidebar_Hud(visible, sideRect, sidebar, bounds) && publishWorld() &&
            published.commands.size() == 2 && visible.Get_Pixel(shade.Top_Left() + sideRect.Top_Left()) == value &&
            !sidebarCopy.pass;
        Hide_Sidebar_Hud();
        ok = ok && sidebar.Get_Pixel(shade.Top_Left()) == value;
        if (!ok) std::fprintf(stderr, "Visible shade replay mismatch.\n");
    }
    // Losing the frame after the sidebar copy must finish the software destination.
    Begin_Sidebar_Pips(sidebar);
    ok = ok && Try_Queue_Sidebar_Pip(sidebar, ui, rle.Get(), 0, second, bounds) &&
        Blit_Sidebar_Hud(visible, sideRect, sidebar, bounds) && sidebarCopy.pending;
    Hide_Sidebar_Hud();
    ok = ok && !sidebarPips && !sidebarCopy.pass;

    // Run the production radar copy against the legacy blit + Draw_Rect pair.
    const Rect map(1, 2, 11, 6), frame(0, 1, 13, 8), view(1, 2, 5, 4), moved(7, 4, 5, 4);
    const Rect patch(3, 2, 2, 2);
    constexpr unsigned short ink = 0xffe0, ground = 0x1d2a, change = 0xc65b;
    std::unique_ptr<DSurface> radar(DSurface::Create_Memory_Surface(map.Width, map.Height));
    std::unique_ptr<DSurface> baseline(DSurface::Create_Memory_Surface(Width, Height));
    const Point2D pipAt(1, 9);
    const auto radarUpdate = [&](const Rect& next, const Rect& dirty, const Rect& copy, unsigned edges) {
        if (dirty.Is_Valid() && !reference->Blit_From(dirty, *radar, dirty - map.Top_Left())) return false;
        reference->Draw_Rect(next, ink);
        reference->Draw_Rect(frame, ink);
        if (!Copy_Side(*baseline, *reference, sideX) || !Read(*baseline, expected) ||
            !Try_Draw_Sidebar_Radar(sidebar, *radar, map, dirty, next, ink) ||
            !Blit_Sidebar_Hud(visible, copy + sideRect.Top_Left(), sidebar, copy) ||
            !sidebarCopy.pending || !publishWorld() || sidebarCopy.pending ||
            published.commands.size() != 2 + edges || published.rows.size() != 7 ||
            !compare()) return false;
        // Both CPU bases must still contain the map, not a prepainted border.
        SpriteLockScope lock(&sidebar, &visible);
        return sidebar.Get_Pixel(next.Top_Left()) == ground &&
            visible.Get_Pixel(next.Top_Left() + sideRect.Top_Left()) == ground;
    };
    ok = ok && radar && baseline && radar->Fill(ground) && reference->Fill(Sidebar) && sidebar.Fill(Sidebar);
    if (ok) {
        Draw_Shape(*reference, ui, raw.Get(), 0, pipAt, bounds);
        ok = Try_Queue_Sidebar_Pip(sidebar, ui, raw.Get(), 0, pipAt, bounds) &&
            radarUpdate(view, map, bounds, 4) &&
            radar->Fill_Rect(radar->Get_Rect(), patch - map.Top_Left(), change) &&
            radarUpdate(view, patch, patch, 4) &&
            radarUpdate(moved, view, map, 4) && publishWorld() && compare() &&
            radarUpdate(Rect(7, 4, 1, 4), moved, map, 3) &&
            radarUpdate(Rect(7, 4, 1, 1), moved, map, 1) &&
            radarUpdate(view, map, map, 4);
        if (!ok) std::fprintf(stderr, "Radar GPU publication, partial update or movement failed.\n");
    }
    if (ok) {
        // A later software touch must preserve the whole old view before overwriting one pixel.
        const Point2D corner = view.Top_Left();
        ok = sidebar.Put_Pixel(corner, change) && !sidebarPips &&
            sidebar.Get_Pixel(view.Bottom_Right()) == ink &&
            visible.Get_Pixel(corner + sideRect.Top_Left()) == ink && !sidebarCopy.pass &&
            sidebar.Get_Pixel(corner) == change &&
            !Try_Draw_Sidebar_Radar(sidebar, *radar, map, map, Rect(0, 0, 4, 4), ink) &&
            !Try_Draw_Sidebar_Radar(sidebar, *radar, map, map, Rect(1, 2, 0, 4), ink) &&
            Try_Draw_Sidebar_Radar(sidebar, *radar, map, map, moved, ink) &&
            Blit_Sidebar_Hud(visible, sideRect, sidebar, bounds) && sidebarCopy.pending;
        Hide_Sidebar_Hud();
        ok = ok && !sidebarPips && !sidebarCopy.pass && visible.Get_Pixel(corner + sideRect.Top_Left()) == ground &&
            sidebar.Get_Pixel(moved.Top_Left()) == ink && visible.Get_Pixel(moved.Bottom_Right() + sideRect.Top_Left()) == ink;
        if (!ok) std::fprintf(stderr, "Radar software access, rejected bounds or hide failed.\n");
    }

    if (ok) {
        // Event gradients are drawn on the radar source before the view and
        // can outlive the first world publication, even after a source read.
        auto* previousRadar = std::exchange(Map.RadarSurface, radar.get());
        const auto event = [&](DSurface& surface) {
            float rate = 0.213f, phase = 0.0f;
            const RGBClass from(240, 46, 202), to(0, 251, 5);
            return surface.Draw_Ping_Pong_Gradient_Line(surface.Get_Rect(), {0, 1}, {10, 4},
                       from, to, rate, phase) &&
                surface.Draw_Ping_Pong_Gradient_Line(surface.Get_Rect(), {10, 4}, {3, 0},
                       from, to, rate, phase);
        };
        std::unique_ptr<DSurface> software(DSurface::Create_Memory_Surface(map.Width, map.Height));
        const auto point = Point2D(0, 1);
        ok = software && software->Fill(ground) && event(*software) &&
            radar->Fill(ground) && event(*radar) && radarSource.lines && radarSource.lines->rows.size() == 2 &&
            reference->Fill(Sidebar) && reference->Blit_From(map, *software, software->Get_Rect()) &&
            reference->Draw_Rect(moved, ink) && reference->Draw_Rect(frame, ink) &&
            sidebar.Fill(Sidebar) && Copy_Side(*baseline, *reference, sideX) && Read(*baseline, expected) &&
            Try_Draw_Sidebar_Radar(sidebar, *radar, map, map, moved, ink) &&
            sidebarPips && sidebarPips->gradients && Blit_Sidebar_Hud(visible, sideRect, sidebar, bounds) &&
            publishWorld() && published.commands.size() == 7 && compare();
        if (ok) {
            SpriteLockScope inspect(radar.get(), &sidebar);
            ok = radar->Get_Pixel(point) == ground && sidebar.Get_Pixel(map.Top_Left() + point) == ground;
        }
        ok = ok && radar->Get_Pixel(point) == software->Get_Pixel(point) && !radarSource.lines &&
            publishWorld() && compare() && radar->Fill(ground) && event(*radar) &&
            Try_Draw_Sidebar_Radar(sidebar, *radar, map, patch, moved, ink) &&
            !radarSource.lines && !sidebarPips->gradients &&
            sidebar.Get_Pixel(map.Top_Left() + point) == software->Get_Pixel(point);
        Hide_Sidebar_Hud();
        Map.RadarSurface = previousRadar;
        if (!ok) std::fprintf(stderr, "Radar event gradient copy, partial replacement or replay failed.\n");
    }

    // Changing sides puts the new sidebar over the old tactical copy. Preserve
    // the old layer until that region is replaced, then publish the new split.
    Begin_Sidebar_Pips(sidebar);
    const int movedX = sideX ? 0 : Width - SideWidth;
    const Rect movedSide(movedX, 0, SideWidth, Height);
    const Rect movedWorld(movedX ? 0 : SideWidth, 0, worldBounds.Width, Height);
    const Point2D oldPixel = moved.Top_Left() + sideRect.Top_Left();
    const Point2D newPixel = moved.Top_Left() + movedSide.Top_Left();
    if (ok) {
        ok = Try_Queue_Sidebar_Pip(sidebar, ui, raw.Get(), 0, pipAt, bounds) &&
            Try_Draw_Sidebar_Radar(sidebar, *radar, map, map, moved, ink) &&
            Blit_Sidebar_Hud(visible, sideRect, sidebar, bounds) && publishWorld() &&
            Blit_Sidebar_Hud(visible, movedSide, sidebar, bounds);
        if (ok) {
            SpriteCopyScope copy(&visible, movedWorld, world.get(), worldBounds);
            ok = visible.Blit_From(movedWorld, *world, worldBounds, false, true);
            if (ok) copy.Commit();
        }
        ok = ok && !sidebarCopy.pass && visible.Get_Pixel(oldPixel) == World &&
            visible.Get_Pixel(newPixel) == ink &&
            visible.Get_Pixel(pipAt + Point2D(1, 1) + movedSide.Top_Left()) == ui.Convert_Pixel(1);
        if (!ok) std::fprintf(stderr, "Switching sidebar sides left a stale placement.\n");
    }

    batch.frameActive = false;
    Clear_Batch();
    Forget_Sprite_Surface(&visible);
    CompositeSurface = nullptr;
    SidebarSurface = nullptr;
    VisibleSurface = nullptr;
    DepthBuffer = nullptr;
    AlphaBuffer = nullptr;
    if (!ok) std::fprintf(stderr, "Sidebar publication or fallback failed (x=%d).\n", sideX);
    return ok;
}

// Stock repair/sell art may omit flash frames. Always exercise all five states.
struct ButtonShape {
    SHPStruct header{};
    std::array<SHPFrame, 5> frames{};
    unsigned char data[5][4] = {{1,0,2,3}, {2,1,3,1}, {3,1,0,1}, {3,3,2,2}, {3,2,2,1}};

    ButtonShape()
    {
        header.Width = header.Height = 2;
        header.Count = 5;
        for (unsigned i = 0; i < frames.size(); ++i) {
            frames[i].Width = frames[i].Height = 2;
            frames[i].Flags = 1;
            frames[i].Offset = static_cast<int>(data[i] - reinterpret_cast<unsigned char*>(this));
        }
    }
};

bool Check_Input_Buttons(ID3D11Device& device, ID3D11DeviceContext& context, Dx11SpriteRaster& raster,
    PaletteClass& palette)
{
    struct Peer : GadgetClass {
        Peer() : GadgetClass(0, 0, 1, 1, 0) {}
        int draws = 0;
        int Draw_Me(int) override { return ++draws; }
    } peer;
    constexpr int w = 16, h = 12;
    const Rect bounds(0, 0, w, h);
    DSurface side(w, h), reference(w, h), visible(w, h);
    ConvertClass ui(palette, palette, side, 1, false);
    ZBuffer depth(bounds);
    ABuffer alpha(bounds);
    DepthBuffer = &depth;
    AlphaBuffer = &alpha;
    VisibleSurface = &visible;
    SidebarDrawer = &ui;
    ButtonShape art;
    ShapeButtonClass button;
    button.Set_Shape(reinterpret_cast<const ShapeSet*>(&art.header));
    button.DrawOnSidebar = true;
    button.ShapeDrawer = &ui;
    button.DrawOffset = {-100, 0};
    button.Make_Peer(peer);
    std::vector<unsigned> expected(w * h), base(w * h), before(w * h), light(w * h, 127);
    const auto draw = [&](int x, int y, bool pressed) {
        button.Set_Position(100 + x, y);
        button.IsPressed = pressed;
        button.IsDrawn = false;
        button.Flag_To_Redraw();
        const int calls = peer.draws;
        return button.Draw_Me(false) && button.IsDrawn && !button.Is_To_Redraw() &&
            !button.Draw_Me(false) && peer.draws == calls + 2;
    };
    const auto row = [&] { return draw(2, 3, true) && draw(4, 3, false) && draw(2, 3, false); };
    // The second state has a transparent pixel over the first state.
    // Preserve it even with a clipped control in a different row.
    const auto paint = [&] { return row() && draw(-1, 9, false); };
    const auto check = [&]() {
        SidebarSurface = &reference;
        SidebarInputScope disabled(false);
        if (sidebarInput || !reference.Fill(Sidebar) || !paint() || sidebarPips ||
            !Read(reference, expected)) return false;
        SidebarSurface = &side;
        if (!side.Fill(Sidebar) || !visible.Fill(Sidebar)) return false;
        {
            SpriteLockScope inspect(&visible);
            if (!Read(visible, before)) return false;
        }
        {
            // The fixture owns a standalone device, not the game presenter.
            SidebarInputScope input(true);
            if (sidebarInput) return false;
            sidebarInput = &input;
            if (!paint() || !sidebarPips || !sidebarPips->panels) return false;
            batch.frameActive = true;
            if (!Blit_Sidebar_Hud(visible, bounds, side, bounds) || !sidebarCopy.pending || sidebarInput) return false;
            batch.frameActive = false;
        }
        std::vector<SpriteRasterCommand> commands;
        std::vector<SpriteRasterRow> rows;
        std::vector<unsigned> bytes, tables;
        sidebarCopy.pass->Publish({0, 0}, commands, rows, bytes, tables);
        {
            SpriteLockScope inspect(&visible);
            if (!Read(visible, base) || base != before) return false;
        }
        if (commands.size() != 4 || !Compare(device, context, raster,
            {w, h, base, light, commands, rows, bytes, tables}, expected)) return false;
        Hide_Sidebar_Hud();
        if (!Read(visible, base) || base != expected) return false;
        if (!side.Fill(Sidebar)) return false;
        {
            SidebarInputScope input(false);
            sidebarInput = &input;
            if (!paint() || !sidebarPips) return false;
            Release_Sprite_Device();
            SpriteLockScope inspect(&side);
            if (sidebarInput || sidebarPips || !Read(side, base) || base != expected) return false;
        }
        // An input scope without a successful blit restores the source.
        if (!side.Fill(Sidebar)) return false;
        {
            SidebarInputScope input(false);
            sidebarInput = &input;
            if (!paint() || !sidebarPips) return false;
        }
        {
            SpriteLockScope inspect(&side);
            if (sidebarPips || !Read(side, base) || base != expected) return false;
        }
        if (!side.Fill(Sidebar)) return false;
        {
            SidebarInputScope input(false);
            sidebarInput = &input;
            if (!paint() || !sidebarPips || !Read(side, base) || sidebarPips || base != expected) return false;
        }
        // A raw address can still be used after Unlock.
        if (!side.Fill(Sidebar)) return false;
        {
            SidebarInputScope input(false);
            sidebarInput = &input;
            if (!paint() || sidebarPips || !Read(side, base) || base != expected) return false;
        }
        return true;
    };
    const bool ok = check();
    batch.frameActive = false;
    Hide_Sidebar_Hud();
    SidebarDrawer = nullptr;
    SidebarSurface = nullptr;
    VisibleSurface = nullptr;
    DepthBuffer = nullptr;
    AlphaBuffer = nullptr;
    if (ok) std::puts("PASS initial buttons: peer, clipping, transparency, untouched base, early read, old pointer and recovery.");
    else std::fprintf(stderr, "Initial sidebar button capture or replay failed.\n");
    return ok;
}

bool Check_Commands(ID3D11Device& device, ID3D11DeviceContext& context, Dx11SpriteRaster& raster,
    PaletteClass& palette, const ShapeSet* repairArt, const ShapeSet* sellArt)
{
    constexpr unsigned w = 168, h = 224;
    const Rect bounds(0, 0, w, h), area(16, 49, 140, 108), view(42, 70, 29, 39);
    std::unique_ptr<DSurface> sidebar(DSurface::Create_Memory_Surface(w, h));
    std::unique_ptr<DSurface> visible(DSurface::Create_Memory_Surface(w, h));
    std::unique_ptr<DSurface> reference(DSurface::Create_Memory_Surface(w, h));
    std::unique_ptr<DSurface> radar(DSurface::Create_Memory_Surface(area.Width, area.Height));
    if (!sidebar || !reference || !visible || !radar || !radar->Fill(0x3256)) return false;
    ConvertClass ui(palette, palette, *sidebar, 1, false);
    ShapeButtonClass repair, sell;
    repair.Set_Shape(repairArt);
    sell.Set_Shape(sellArt);
    const int count = (std::min)(repairArt->Get_Count(), sellArt->Get_Count());
    ZBuffer depth(bounds);
    ABuffer alpha(bounds);
    DepthBuffer = &depth;
    AlphaBuffer = &alpha;
    SidebarDrawer = &ui;
    VisibleSurface = visible.get();
    batch.frameActive = true;
    std::vector<unsigned> base(w * h), expected(w * h), light(w * h, 127);

    const auto check = [&](int frame, int sideX) {
        const auto setup = [&](ShapeButtonClass& b, int x) {
            b.Set_Position(sideX + x, 166);
            b.DrawOffset = Point2D(-sideX, 0);
            b.DrawOnSidebar = true;
            b.ShapeDrawer = &ui;
            b.ReflectButtonState = frame != -1;
            b.IsPressed = frame == -1;
            b.IsToFlash = frame >= 3;
            b.IsOn = frame == 1 || frame == 4;
            if (frame == 2) b.Disable();
            else b.Enable();
        };
        setup(repair, 20);
        setup(sell, 84);
        SidebarSurface = reference.get();
        if (!reference->Fill(Sidebar) || !reference->Blit_From(area, *radar, radar->Get_Rect())) return false;
        reference->Draw_Rect(view, 0xffef);
        reference->Draw_Rect(Rect(15, 48, 142, 110), 0xffef);
        if (!repair.Draw_Me(true) || !sell.Draw_Me(true) || !Read(*reference, expected)) return false;
        SidebarSurface = sidebar.get();
        if (!sidebar->Fill(Sidebar) || !Try_Draw_Sidebar_Radar(*sidebar, *radar, area, area, view, 0xffef)) return false;
        repair.IsDrawn = sell.IsDrawn = false;
        repair.Flag_To_Redraw();
        sell.Flag_To_Redraw();
        Draw_Sidebar_Commands(repair, sell);
        if (!repair.IsDrawn || !sell.IsDrawn || repair.Is_To_Redraw() || sell.Is_To_Redraw() ||
            !Blit_Sidebar_Hud(*visible, bounds, *sidebar, bounds) || !sidebarCopy.pending) return false;
        // Redrawing the same pair while a visible copy is pending must not
        // accumulate old commands or consume the radar view.
        Draw_Sidebar_Commands(repair, sell);
        if (!sidebarPips || !sidebarPips->shapes || sidebarPips->shapes->commands.size() != 2 ||
            sidebarPips->view != view || sidebarPips->shapes == sidebarCopy.pass->shapes) return false;
        std::vector<SpriteRasterCommand> commands;
        std::vector<SpriteRasterRow> rows;
        std::vector<unsigned> bytes, tables;
        sidebarCopy.pass->Publish(sidebarCopy.shift, commands, rows, bytes, tables);
        {
            SpriteLockScope lock(visible.get());
            if (!Read(*visible, base) || visible->Get_Pixel(view.Top_Left()) != 0x3256) return false;
            // The CPU copy underneath both buttons must be untouched.
            for (unsigned i = 166 * w; i < base.size(); ++i)
                if ((base[i] & 0xffff) != Sidebar) return false;
        }
        if (commands.size() != 6 || !Compare(device, context, raster,
                {w, h, base, light, commands, rows, bytes, tables}, expected)) return false;
        Hide_Sidebar_Hud();
        return !sidebarPips && !sidebarCopy.pass && Read(*sidebar, base) && base == expected &&
            Read(*visible, base) && base == expected;
    };
    bool ok = count >= 2;
    for (const int sideX : {0, 632}) {
        for (int frame = -1; ok && frame < (std::min)(count, 5); ++frame) {
            ok = check(frame, sideX);
            if (!ok) std::fprintf(stderr, "Command buttons failed (side X %d, state %d).\n", sideX, frame);
        }
    }
    Hide_Sidebar_Hud();
    batch.frameActive = false;
    // Without an active tactical frame the same entry point paints immediately.
    if (ok) {
        SidebarSurface = reference.get();
        ok = reference->Fill(Sidebar) && repair.Draw_Me(true) && sell.Draw_Me(true) && Read(*reference, expected);
        SidebarSurface = sidebar.get();
        ok = ok && sidebar->Fill(Sidebar);
        Draw_Sidebar_Commands(repair, sell);
        ok = ok && !sidebarPips && Read(*sidebar, base) && base == expected;
    }
    SidebarSurface = nullptr;
    SidebarDrawer = nullptr;
    Forget_Sprite_Surface(visible.get());
    VisibleSurface = nullptr;
    DepthBuffer = nullptr;
    AlphaBuffer = nullptr;
    return ok;
}

bool Check_Panels(ID3D11Device& device, ID3D11DeviceContext& context, Dx11SpriteRaster& raster,
    PaletteClass& palette, const std::array<const ShapeSet*, 6>& art)
{
    constexpr unsigned w = 168, h = 512;
    const Rect bounds(0, 0, w, h);
    std::unique_ptr<DSurface> side(DSurface::Create_Memory_Surface(w, h));
    std::unique_ptr<DSurface> visible(DSurface::Create_Memory_Surface(w, h));
    std::unique_ptr<DSurface> ref(DSurface::Create_Memory_Surface(w, h));
    std::unique_ptr<DSurface> image(DSurface::Create_Memory_Surface(19, 11));
    if (!side || !visible || !ref || !image || !side->Fill(Sidebar) || !ref->Fill(Sidebar) ||
        !image->Fill(0xf81f) || !image->Fill_Rect(image->Get_Rect(), {2, 1, 3, 7}, 0)) return false;
    ZBuffer depth(bounds);
    ABuffer alpha(bounds);
    DepthBuffer = &depth;
    AlphaBuffer = &alpha;
    SidebarSurface = side.get();
    VisibleSurface = visible.get();
    batch.frameActive = true;
    PaletteClass different(RGBClass(63, 208, 240));
    ConvertClass ui(palette, palette, *side, 1, false), other(different, different, *side, 1, false);
    Shape custom(true);
    using Panel = SidebarPanelScope;
    const auto paint = [&](Surface& target) {
        const auto shape = [&](unsigned i, int x, int y) {
            Draw_Shape(target, ui, art[i], 0, {x, y}, bounds, SHAPE_WIN_REL);
        };
        { Panel p(Panel::Credits); shape(0, 0, 0); }
        { Panel p(Panel::Head); shape(1, 0, 16); }
        { Panel p(Panel::Body); shape(2, 0, 242); shape(2, 0, 292); shape(3, 0, 342); }
        { Panel p(Panel::Tabs); shape(4, 16, 198); }
        Panel observer(Panel::Observer);
        shape(5, 23, 372);
        Draw_Shape(target, other, custom.Get(), 0, {38, 381}, bounds);
        const Rect dest(39, 382, 19, 11);
        if (&target == side.get()) {
            if (!Try_Queue_Panel_Image(target, *image, dest, true)) return false;
            const unsigned char glyph[] = {0x50, 0x20};
            SpriteLockScope borrow(&target);
            if (!target.Lock()) return false;
            const bool queued = Try_Queue_Glyph(target, 41, 384, 3, 2, glyph, 1, 1, 0xffe0);
            target.Unlock();
            return queued;
        }
        return target.Blit_From(dest, *image, image->Get_Rect(), true, true) &&
            target.Put_Pixel({41, 384}, 0xffe0) && target.Put_Pixel({43, 384}, 0xffe0) &&
            target.Put_Pixel({42, 385}, 0xffe0);
    };
    std::vector<unsigned> base(w*h), expected(w*h);
    const auto submit = [&](std::size_t count) {
        if (!Blit_Sidebar_Hud(*visible, bounds, *side, bounds) || !sidebarCopy.pending ||
            !Read(*ref, expected)) return false;
        std::vector<SpriteRasterCommand> commands;
        std::vector<SpriteRasterRow> rows;
        std::vector<unsigned> bytes, tables;
        sidebarCopy.pass->Publish({0, 0}, commands, rows, bytes, tables);
        SpriteLockScope suppress(visible.get());
        if (!Read(*visible, base) || commands.size() != count) {
            std::fprintf(stderr, "Expected %zu queued panel commands, got %zu.\n", count, commands.size());
            return false;
        }
        return Compare(device, context, raster, {w, h, base, {}, commands, rows, bytes, tables}, expected);
    };
    bool ok = paint(*ref) && paint(*side) && image->Fill(0) && submit(10);
    if (ok) {
        Panel p(Panel::Credits);
        Draw_Shape(*side, ui, art[0], 0, {0, 0}, bounds);
        const Rect top(0, 0, w, art[0]->Get_Height());
        ok = Blit_Sidebar_Hud(*visible, top, *side, top) && sidebarCopy.pending &&
            sidebarPips && sidebarPips->panels == sidebarCopy.pass->panels;
        if (!ok) std::fprintf(stderr, "Partial credits refresh lost retained panels.\n");
    }
    if (ok) {
        // The map touches only the head. Keep the body, tabs, observer and
        // credits on the GPU. The previous visible snapshot remains immutable.
        const Rect patch(5, 25, 138, 105);
        ok = side->Fill_Rect(bounds, patch, World) && ref->Fill_Rect(bounds, patch, World) &&
            sidebarPips && sidebarPips->panels != sidebarCopy.pass->panels && submit(9);
    }
    Hide_Sidebar_Hud();
    ok = ok && Read(*side, base) && base == expected && Read(*visible, base) && base == expected;
    batch.frameActive = false;
    Forget_Sprite_Surface(visible.get());
    VisibleSurface = SidebarSurface = nullptr;
    DepthBuffer = nullptr;
    AlphaBuffer = nullptr;
    if (ok) std::printf("PASS panel art, tabs, observer palette, PCX color key, glyph, map patch and recovery.\n");
    return ok;
}

bool Check_Cameos(ID3D11Device& device, ID3D11DeviceContext& context, Dx11SpriteRaster& raster,
    PaletteClass& palette, const ShapeSet* dark, const ShapeSet* clock)
{
    constexpr unsigned w = 140, h = 64;
    const Rect bounds(0, 0, w, h), slot(8, 5, 60, 48), other(70, 5, 60, 48);
    const Point2D at = slot.Top_Left();
    std::unique_ptr<DSurface> side(DSurface::Create_Memory_Surface(w, h));
    std::unique_ptr<DSurface> ref(DSurface::Create_Memory_Surface(w, h));
    std::unique_ptr<DSurface> visible(DSurface::Create_Memory_Surface(w, h));
    std::unique_ptr<DSurface> pcx(DSurface::Create_Memory_Surface(60, 48));
    if (!side || !ref || !visible || !pcx || !ref->Fill(Sidebar) || !side->Fill(Sidebar) ||
        !pcx->Fill(0xdef7) || !pcx->Put_Pixel({2, 3}, 0)) return false;
    ZBuffer depth(bounds);
    ABuffer alpha(bounds);
    DepthBuffer = &depth;
    AlphaBuffer = &alpha;
    SidebarSurface = side.get();
    VisibleSurface = visible.get();
    batch.frameActive = true;
    ODRComponentMask = 0xf800;
    ODGComponentMask = 0x07e0;
    ODBComponentMask = 0x001f;
    ConvertClass ui(palette, palette, *side, 1, false);
    Shape raw(false);
    std::vector<unsigned> base(w*h), expected(w*h);
    const auto label = [&](Surface& target, int x) {
        Rect box(x, 6, 12, 9);
        const unsigned char digit[] = {0xe0, 0x20, 0xe0, 0x80, 0xe0};
        if (&target == side.get()) {
            return Try_Queue_Cameo_Backdrop(target, box) &&
                Try_Queue_Glyph(target, x + 3, 8, 3, 5, digit, 1, 0, 0xfee0);
        }
        ODFillRectTrans(&box, &target, 0, 0xaf);
        for (int y = 0; y < 5; ++y) for (int i = 0; i < 3; ++i)
            if (digit[y] & (128 >> i)) target.Put_Pixel({x + 3 + i, 8 + y}, 0xfee0);
        return true;
    };
    const auto paint = [&](Surface& target, int frame) {
        SidebarPanelScope panel(SidebarPanelScope::Cameo(0));
        if (&target == side.get()) {
            if (!Try_Queue_Panel_Image(target, *pcx, slot, false)) return false;
        } else if (!target.Blit_From(slot, *pcx, pcx->Get_Rect(), false, true)) return false;
        target.Draw_Rect(bounds, slot, 0x1234);
        Draw_Shape(target, ui, dark, 0, at, bounds, SHAPE_DARKEN);
        Draw_Shape(target, ui, dark, 0, at, bounds, SHAPE_TRANSLUCENT50);
        if (!label(target, 55)) return false;
        Draw_Shape(target, ui, clock, frame, at, bounds, SHAPE_TRANSLUCENT50);
        return label(target, 12);
    };
    bool ok = clock->Get_Count() > 1;
    {
        SidebarPanelScope panel(SidebarPanelScope::Cameo(1));
        Draw_Shape(*side, ui, raw.Get(), 0, other.Top_Left(), bounds);
        Draw_Shape(*ref, ui, raw.Get(), 0, other.Top_Left(), bounds);
    }
    for (int frame = 1; ok && frame < clock->Get_Count(); ++frame) {
        const Rect update = frame == 1 ? bounds : slot;
        ok = paint(*ref, frame) && paint(*side, frame) &&
            Blit_Sidebar_Hud(*visible, update, *side, update) && sidebarCopy.pending && Read(*ref, expected);
        if (!ok) break;
        std::vector<SpriteRasterCommand> commands;
        std::vector<SpriteRasterRow> rows;
        std::vector<unsigned> bytes, tables;
        sidebarCopy.pass->Publish({0, 0}, commands, rows, bytes, tables);
        SpriteLockScope suppress(visible.get());
        ok = Read(*visible, base) && (base[5*w+8] & 0xffff) == Sidebar &&
            commands.size() >= 12 && commands.size() <= 13 && commands[1].mode == SceneRasterMode::HudImage &&
            commands[2].mode == SceneRasterMode::Solid && commands[2].shadeOffset == 0 &&
            commands[6].mode == SceneRasterMode::ShadowSprite && commands[7].mode == SceneRasterMode::Blend50 &&
            commands[8].mode == SceneRasterMode::HudShade && commands[9].mode == SceneRasterMode::GlyphMask &&
            Compare(device, context, raster, {w, h, base, {}, commands, rows, bytes, tables}, expected);
        if (!ok) std::fprintf(stderr, "Frame %d, %zu commands.\n", frame, commands.size());
    }
    Hide_Sidebar_Hud();
    ok = ok && Read(*side, base) && base == expected && Read(*visible, base) && base == expected;
    batch.frameActive = false;
    Forget_Sprite_Surface(visible.get());
    VisibleSurface = SidebarSurface = nullptr;
    DepthBuffer = nullptr;
    AlphaBuffer = nullptr;
    if (ok) std::printf("PASS %d clock frames, hover, opaque PCX, darken, flash, label shade, digit, slot refresh and recovery.\n",
        clock->Get_Count() - 1);
    else std::fprintf(stderr, "Production ordering or fallback failed.\n");
    return ok;
}

bool Check_Tactical_Art(ID3D11Device& device, ID3D11DeviceContext& context, Dx11SpriteRaster& raster,
    PaletteClass& palette, const ShapeSet* place)
{
    constexpr unsigned w = 150, h = 82;
    const Rect bounds(0, 0, w, h), clip(3, 12, w - 6, h - 14);
    std::unique_ptr<DSurface> target(DSurface::Create_Memory_Surface(w, h));
    std::unique_ptr<DSurface> ref(DSurface::Create_Memory_Surface(w, h));
    std::unique_ptr<DSurface> visible(DSurface::Create_Memory_Surface(w, h));
    if (!target || !ref || !visible || !target->Fill(World) || !ref->Fill(World)) return false;
    ConvertClass colors(palette, palette, *target, 1, false);
    ZBuffer depth({0, 12, w, h - 12});
    ABuffer alpha({0, 12, w, h - 12});
    DepthBuffer = &depth;
    AlphaBuffer = &alpha;
    depth.Fill(0);
    alpha.Fill(127);
    CompositeSurface = target.get();
    VisibleSurface = visible.get();
    Shape raw(false), rle(true);
    auto* table = static_cast<unsigned short*>(const_cast<void*>(colors.Get_Translate_Table()));
    const auto paint = [&](Surface& dest) {
        Draw_Shape(dest, colors, raw.Get(), 0, {1, 0}, bounds);
        for (int pass = 0; pass < 2; ++pass) {
            const int flags = SHAPE_WIN_REL | SHAPE_CENTER | (pass ? SHAPE_ZERO_ALPHA : SHAPE_NONZERO_ALPHA);
            Draw_Shape(dest, colors, place, pass, {4 + 12 * pass, 6}, clip, ShapeFlags_Type(flags), nullptr, -17);
            Draw_Shape(dest, colors, place, 0, {64, 38}, clip, ShapeFlags_Type(flags | SHAPE_TRANSLUCENT75));
            Draw_Shape(dest, colors, raw.Get(), 0, {48, 40}, clip, ShapeFlags_Type(flags | SHAPE_TRANSLUCENT75));
            Draw_Shape(dest, colors, rle.Get(), 0, {51, 41}, clip, ShapeFlags_Type(flags | SHAPE_TRANSLUCENT75));
            const auto old = table[1];
            table[1] = pass ? 0xf800 : 0x07e0;
            Draw_Shape(dest, colors, rle.Get(), 0, {102 + 10 * pass, 55}, clip,
                ShapeFlags_Type(SHAPE_WIN_REL | SHAPE_CENTER));
            table[1] = old;
        }
    };
    std::vector<unsigned> base(w*h), expected(w*h), replay(w*h);
    paint(*ref);
    bool ok = Read(*ref, expected);
    batch.frameActive = true;
    {
        SpriteLockScope lock(target.get());
        if (!target->Lock()) return false;
        PrimitiveBatchScope primitives(target.get());
        SidebarPanelScope active(SidebarPanelScope::TacticalMarker);
        paint(*target);
        target->Unlock();
    }
    ok = ok && batch.pending.size() == 11;
    if (ok) {
        SpriteCopyScope copy(visible.get(), bounds, target.get(), bounds);
        ok = visible->Blit_From(bounds, *target, bounds, false, true);
        if (ok) copy.Commit();
    }
    if (ok) {
        SpriteLockScope borrow(visible.get());
        ok = Read(*visible, base) && published.commands.size() == 11;
        for (unsigned i = 0; i < expected.size(); ++i) {
            const auto z = (published.depth.empty() ? 0xffffu : published.depth[i]) << 16;
            ok = ok && (base[i] & 0xffffu) == World;
            base[i] = World | z;
            expected[i] = (expected[i] & 0xffffu) | z;
        }
        // No alpha input at all: unlit placement art and the top bar must
        // not sample the ring, even with zero depth or above its top edge.
        ok = ok && Compare(device, context, raster, {w, h, base, {}, published.commands, published.rows,
            published.bytes, published.tables}, expected);
    }
    Flush_Sprite_Batch();
    ok = ok && Read(*target, replay);
    for (unsigned i = 0; ok && i < expected.size(); ++i)
        ok = (replay[i] & 0xffffu) == (expected[i] & 0xffffu);
    if (!ok) std::fprintf(stderr, "Tactical art mismatch, published %zu commands.\n", published.commands.size());
    else std::printf("PASS two PLACE.SHP passes, clipped 75%% walls, raw/RLE, waypoint colors, top bar and replay.\n");
    batch.frameActive = false;
    Clear_Batch();
    Forget_Sprite_Surface(visible.get());
    CompositeSurface = nullptr;
    VisibleSurface = nullptr;
    DepthBuffer = nullptr;
    AlphaBuffer = nullptr;
    return ok;
}

// Some side archives reserve frame 0 of POWERP.SHP as a blank.
// Retention needs a real pip. Keep the red and white flash frames unchanged.
int Meter_Pip_Frame(const ShapeSet* power)
{
    const auto& first = reinterpret_cast<const SHPFile*>(power)->Frames[0];
    return first.Width == 0 && first.Height == 0 ? 1 : 0;
}

bool Check_Retained_Commands(ID3D11Device& device, ID3D11DeviceContext& context, Dx11SpriteRaster& raster,
    PaletteClass& palette, const ShapeSet* power, const ShapeSet* repairArt, std::vector<unsigned char> sellFile)
{
    constexpr int w = 168, h = 224;
    const Rect bounds(0, 0, w, h);
    const Point2D left(20, 166), pip(5, 208);
    if (sellFile.size() < sizeof(SHPFile)) return false;
    const auto* sellArt = reinterpret_cast<const ShapeSet*>(sellFile.data());
    const auto& sellFrame = reinterpret_cast<const SHPFile*>(sellArt)->Frames[0];
    // Retail and bundled side archives use two different uncompressed buttons.
    const bool supported = (sellFrame.Width == 64 && sellFrame.Height == 31) ||
        (sellFrame.Width == 52 && sellFrame.Height == 32);
    if (!supported || sellFrame.Offset < 0 ||
        std::size_t(sellFrame.Offset) + sellFrame.Width * sellFrame.Height > sellFile.size() ||
        reinterpret_cast<const SHPStruct*>(sellArt)->HasCompression(0)) {
        std::fprintf(stderr, "Unexpected SELL.SHP fixture: frame 0 is %dx%d, offset %d, file size %zu, compressed %d.\n",
            int(sellFrame.Width), int(sellFrame.Height), int(sellFrame.Offset), sellFile.size(),
            int(reinterpret_cast<const SHPStruct*>(sellArt)->HasCompression(0)));
        return false;
    }
    // Editing a transparent border would not exercise the hole transition.
    auto* start = sellFile.data() + sellFrame.Offset;
    const auto end = start + sellFrame.Width * sellFrame.Height;
    auto* ink = std::find_if(start, end, [](unsigned char value) { return value != 0; });
    if (ink == end) return false;
    auto& first = *ink;
    const auto original = first;
    enum Change { Same, Hole, Press, Move, NewHole, Palette, Cancel, Access, Reenter, Overlap, Borrow };
    struct Peer : ShapeButtonClass {
        ShapeButtonClass *a, *b;
        Change change;
        int calls = 0;
        unsigned observed = 0;
        int Draw_Me(int) override
        {
            if (++calls != 1) return true;
            if (change == Cancel) b->Set_Shape(nullptr);
            if (change == Access) {
                observed = SidebarSurface->Get_Pixel({20, 166});
                SidebarSurface->Put_Pixel({20, 166}, 0x1234);
            }
            if (change == Reenter) {
                a->IsOn = b->IsOn = true;
                Draw_Sidebar_Commands(*a, *b);
                a->IsOn = b->IsOn = false;
            }
            return true;
        }
    };
    DSurface side(w, h), visible(w, h), ref(w, h);
    ZBuffer depth(bounds);
    ABuffer alpha(bounds);
    PaletteClass tinted(RGBClass(128, 16, 248));
    ConvertClass ui(palette, palette, side, 1, false), other(tinted, tinted, side, 1, false);
    std::vector<unsigned> base(w*h), expected(w*h);
    SidebarSurface = &side;
    VisibleSurface = &visible;
    DepthBuffer = &depth;
    AlphaBuffer = &alpha;
    batch.frameActive = true;
    const auto check = [&](Change change) {
        first = change == Hole ? 0 : original;
        if (!ref.Fill(Sidebar) || !side.Fill(Sidebar) || !visible.Fill(World)) return false;
        Point2D right(change == Overlap ? 60 : 84, 166);
        ShapeButtonClass repair, sell;
        SidebarDrawer = &ui;
        const auto setup = [&](ShapeButtonClass& button, const ShapeSet* art, Point2D at) {
            button.Set_Shape(art);
            button.Set_Position(at.X, at.Y);
            button.DrawOnSidebar = button.ReflectButtonState = true;
            button.IsOn = false;
            button.ShapeDrawer = &ui;
        };
        setup(repair, repairArt, left);
        setup(sell, sellArt, right);
        const SidebarPipRun run[] = {{Meter_Pip_Frame(power), 1}};
        Draw_Sidebar_Pips(power, pip, 3, bounds, run);
        Draw_Sidebar_Commands(repair, sell);
        Draw_Shape(ref, ui, power, run[0].frame, pip, bounds, SHAPE_WIN_REL);
        Draw_Shape(ref, ui, repairArt, 0, left, bounds);
        Draw_Shape(ref, ui, sellArt, 0, right, bounds);
        if (!Blit_Sidebar_Hud(visible, bounds, side, bounds) || !sidebarCopy.pass || !sidebarCopy.pass->shapes)
            return false;
        const auto prior = sidebarCopy.pass->shapes->buttonArt;
        Draw_Sidebar_Pips(power, pip, 3, bounds, run);
        if (!prior || !sidebarPips || !sidebarPips->shapes || sidebarPips->shapes->buttonArt != prior) return false;
        if (change == Borrow) {
            auto* escaped = static_cast<unsigned short*>(side.Lock());
            if (!escaped || !side.Unlock()) return false;
            Draw_Sidebar_Pips(power, pip, 3, bounds, run);
            Draw_Sidebar_Commands(repair, sell);
            auto& pixel = escaped[left.Y * (side.Stride()/2) + left.X];
            pixel = ref.Get_Pixel(left) ^ 0xffff;
            Draw_Sidebar_Commands(repair, sell);
            return pixel == ref.Get_Pixel(left);
        }
        Peer peer;
        peer.change = change;
        peer.a = &repair;
        peer.b = &sell;
        sell.Make_Peer(peer);
        if (change == Move) {
            right.X = 111;
            sell.Set_Position(right.X, right.Y);
        }
        if (change == NewHole) first = 0;
        if (change == Press) sell.IsOn = true;
        if (change == Palette) SidebarDrawer = repair.ShapeDrawer = sell.ShapeDrawer = &other;
        repair.Flag_To_Redraw();
        sell.Flag_To_Redraw();
        repair.IsDrawn = sell.IsDrawn = false;
        Draw_Sidebar_Commands(repair, sell);
        if (peer.calls != (change == Reenter ? 2 : 1) || !repair.IsDrawn || !sell.IsDrawn ||
            repair.Is_To_Redraw() || sell.Is_To_Redraw() || !sidebarCopy.pass ||
            sidebarCopy.pass->shapes->buttonArt != prior) return false;
        Draw_Shape(ref, *SidebarDrawer, repairArt, 0, left, bounds);
        if (change == Access && (peer.observed != ref.Get_Pixel(left) || !ref.Put_Pixel(left, 0x1234))) return false;
        if (change == Reenter) {
            Draw_Shape(ref, ui, repairArt, 1, left, bounds);
            Draw_Shape(ref, ui, sellArt, 1, right, bounds);
        }
        if (change != Cancel) Draw_Shape(ref, *SidebarDrawer, sellArt, change == Press, right, bounds);
        SurfaceWork work;
        surfaceWork = &work;
        const bool copied = Blit_Sidebar_Hud(visible, bounds, side, bounds);
        surfaceWork = nullptr;
        if (!copied || !sidebarCopy.pending || !sidebarCopy.pass || !Read(ref, expected)) return false;
        if (change == Same || change == Hole) {
            if (work.visibleCopy.pixels || !sidebarCopy.pass->shapes || sidebarCopy.pass->shapes->buttonArt != prior) {
                std::fprintf(stderr, "Unchanged command pair compared %zu pixels.\n", work.visibleCopy.pixels);
                return false;
            }
        } else if (!work.visibleCopy.pixels) return false;
        std::vector<SpriteRasterCommand> commands;
        std::vector<SpriteRasterRow> rows;
        std::vector<unsigned> bytes, tables;
        sidebarCopy.pass->Publish({0, 0}, commands, rows, bytes, tables);
        {
            SpriteLockScope guard(&visible);
            if (!Read(visible, base) ||
                !Compare(device, context, raster, {w, h, base, {}, commands, rows, bytes, tables}, expected)) return false;
        }
        Hide_Sidebar_Hud();
        return Read(side, base) && base == expected && Read(visible, base) && base == expected;
    };
    bool ok = true;
    for (Change change : {Same, Hole, Press, Move, NewHole, Palette, Cancel, Access, Reenter, Overlap, Borrow}) {
        ok = check(change);
        Hide_Sidebar_Hud();
        Forget_Sprite_Surface(&visible);
        Forget_Sprite_Surface(&side);
        if (!ok) {
            std::fprintf(stderr, "Command pair case %d failed.\n", int(change));
            break;
        }
    }
    batch.frameActive = false;
    SidebarDrawer = nullptr;
    VisibleSurface = SidebarSurface = nullptr;
    DepthBuffer = nullptr;
    AlphaBuffer = nullptr;
    if (ok) std::puts("PASS retained repair/sell: zero comparisons, edits, press, holes, palette, peer, overlap, borrow.");
    return ok;
}

bool Check_Power_Meter(ID3D11Device& device, ID3D11DeviceContext& context,
    Dx11SpriteRaster& raster, PaletteClass& palette, const ShapeSet* power, const ShapeSet* button)
{
    constexpr int w = 168, h = 1080, count = 267, step = 3;
    const Point2D start(5, 227), last(start.X, start.Y + step * (count - 1));
    const Rect bounds(0, 0, w, h), body(0, start.Y, w, last.Y + 2 - start.Y);
    DSurface side(w, h), visible(w, h), ref(w, h);
    ZBuffer depth(bounds);
    ABuffer alpha(bounds);
    ConvertClass ui(palette, palette, side, 1, false);
    if (!side.Fill(Sidebar) || !ref.Fill(Sidebar) || !ref.Fill_Rect(bounds, body, World)) return false;
    SidebarSurface = &side;
    VisibleSurface = &visible;
    SidebarDrawer = &ui;
    DepthBuffer = &depth;
    AlphaBuffer = &alpha;
    batch.frameActive = true;
    bool ok;
    {
        SidebarPanelScope panel(SidebarPanelScope::Body);
        ok = side.Fill_Rect(bounds, body, World) && sidebarPips && sidebarPips->panels;
    }
    std::vector<unsigned> expected(w*h), base(w*h);
    const auto submit = [&] {
        if (!Read(ref, expected) || !Blit_Sidebar_Hud(visible, bounds, side, bounds) ||
            !sidebarCopy.pending || !sidebarCopy.pass) return false;
        std::vector<SpriteRasterCommand> commands;
        std::vector<SpriteRasterRow> rows;
        std::vector<unsigned> bytes, tables;
        sidebarCopy.pass->Publish({0, 0}, commands, rows, bytes, tables);
        SpriteLockScope guard(&visible);
        return Read(visible, base) &&
            Compare(device, context, raster, {w, h, base, {}, commands, rows, bytes, tables}, expected);
    };
    const auto refresh = [&](const ShapeSet* art, Point2D at, const Rect& clip, std::span<const SidebarPipRun> runs) {
        Draw_Sidebar_Pips(art, at, step, clip, runs);
        for (const auto& run : runs)
            for (int i = 0; i < run.count; ++i, at.Y += step)
                Draw_Shape(ref, ui, art, run.frame, at, clip, SHAPE_WIN_REL);
    };
    const auto unchanged = [&] {
        SpriteLockScope guard(&side);
        return Read(side, base) && std::all_of(base.begin() + start.Y * w, base.end(),
            [](unsigned p) { return (p & 65535u) == Sidebar; });
    };
    const int steady = Meter_Pip_Frame(power);
    int buttonFrame = 0;
    for (int flash : {3, 4, 3, 3}) {
        if (!ok) break;
        const auto prior = sidebarCopy.pass ? sidebarCopy.pass->shapes : nullptr;
        const auto priorButton = prior ? prior->buttonArt : nullptr;
        const SidebarPipRun runs[] = {{steady, count - 1}, {flash, 1}};
        refresh(power, start, bounds, runs);
        if (!prior || flash == 3) {
            Begin_Sidebar_Commands(side);
            ok = Try_Queue_Sidebar_Button(side, ui, button, buttonFrame, {18, 175}, bounds);
            Draw_Shape(ref, ui, button, buttonFrame, {18, 175}, bounds);
            buttonFrame ^= 1;
        }
        ok = ok && sidebarPips && sidebarPips->panels && sidebarPips->shapes &&
            sidebarPips->shapes->commands.size() == count && unchanged() &&
            (!prior || (sidebarCopy.pass->shapes == prior && prior != sidebarPips->shapes &&
                prior->buttonArt == priorButton && priorButton &&
                (priorButton == sidebarPips->shapes->buttonArt) == (flash == 4) &&
                sidebarCopy.pass->panels == sidebarPips->panels)) && submit();
        if (!ok) std::fprintf(stderr, "Power frame %d: button=%d panel=%d commands=%zu base clean=%d prior=%d.\n",
            flash, buttonFrame, sidebarPips && sidebarPips->panels,
            sidebarPips && sidebarPips->shapes ? sidebarPips->shapes->commands.size() : 0,
            unchanged(), !!priorButton);
    }
    if (ok) {
        // Late rejection cannot publish a successful prefix or damage the source.
        const auto prior = sidebarPips->shapes;
        const SidebarPipRun invalid[] = {{steady, count - 1}, {-1, 1}};
        ok = !Try_Replace_Sidebar_Pips(side, ui, power, start, step, bounds, invalid) &&
            sidebarPips && sidebarPips->shapes == prior && unchanged();
        const SidebarPipRun shorter[] = {{steady, count - 1}};
        refresh(power, start, bounds, shorter);
        ok = ok && !unchanged() && submit();
    }
    Hide_Sidebar_Hud();
    ok = ok && Read(visible, base) && base == expected;
    Shape raw(false), rle(true);
    const SidebarPipRun single[] = {{0, 1}};
    const Point2D at(3, 8);
    if (ok) {
        refresh(raw.Get(), at, bounds, single);
        const auto prior = sidebarPips->shapes;
        raw.data[0] = 0; // old opaque pixel must survive even with identical rectangles
        ok = !Try_Replace_Sidebar_Pips(side, ui, raw.Get(), at, step, bounds, single) &&
            !Try_Replace_Sidebar_Pips(side, ui, rle.Get(), at, step, bounds, single) &&
            !Try_Replace_Sidebar_Pips(side, ui, raw.Get(), at, step, {0, 0, w - 1, h}, single) &&
            sidebarPips->shapes == prior;
        refresh(raw.Get(), at, bounds, single);
        ok = ok && submit();
        Begin_Sidebar_Commands(side);
        refresh(raw.Get(), at, bounds, single);
        ok = ok && Try_Queue_Sidebar_Button(side, ui, raw.Get(), 0, at, bounds);
        Draw_Shape(ref, ui, raw.Get(), 0, at, bounds);
        ok = ok && !Try_Replace_Sidebar_Pips(side, ui, raw.Get(), at, step, bounds, single);
        refresh(raw.Get(), at, bounds, single);
        ok = ok && submit();
    }
    Hide_Sidebar_Hud();
    if (ok) {
        auto* held = static_cast<unsigned short*>(side.Lock());
        ok = held && side.Unlock();
        const SidebarPipRun red[] = {{3, 1}}, white[] = {{4, 1}};
        refresh(power, last, bounds, red);
        const auto color = ref.Get_Pixel(last);
        refresh(power, last, bounds, white);
        ok = ok && held[last.Y * (side.Stride() / 2) + last.X] == color && submit();
    }
    Hide_Sidebar_Hud();
    ok = ok && Read(side, base) && base == expected && Read(visible, base) && base == expected;
    batch.frameActive = false;
    Forget_Sprite_Surface(&visible);
    VisibleSurface = SidebarSurface = nullptr;
    SidebarDrawer = nullptr;
    DepthBuffer = nullptr;
    AlphaBuffer = nullptr;
    if (ok) std::printf("PASS power meter: 267 pips, retained panel, flash, holes, shorter, buttons, borrow and replay.\n");
    else std::fprintf(stderr, "Power meter replacement or recovery failed.\n");
    return ok;
}

// Capture the full composite, including water hidden by the deck. Command
// metadata alone cannot tell whether a reflection survives the final fade.
bool Check_Yard_Water(ID3D11Device& device, ID3D11DeviceContext& context,
    Dx11SpriteRaster& raster, int corner)
{
    constexpr unsigned w = 320, h = 384;
    auto rows = batch.rows;
    auto tables = batch.tables;
    auto bytes = batch.bytes;
    const unsigned shade = unsigned(tables.size());
    tables.resize(shade + 512);
    tables[shade + 257] = 0x18ec;
    const auto start = unsigned(bytes.size()) * 4;
    bytes.insert(bytes.end(), w/4, 0x01010101u);
    std::vector<SpriteRasterCommand> commands{{0,0,int(w),int(h),unsigned(rows.size()),shade,
        shade+256,10,SpriteRasterCommand::Tile_Material(9),SceneRasterMode::Terrain,0}};
    rows.insert(rows.end(), h, {start, w, SpriteRasterRow::FlatDepth, 10, 0, 0, w});
    for (const auto& pending : batch.pending) commands.push_back(pending.command);
    std::vector<unsigned> base(w*h, 0xffff0000u), alpha(w*h, 127);
    SpriteRasterInput input{w, h, base, alpha, commands, rows, bytes, tables};
    Dx11FrameRenderer renderer;
    if (FAILED(renderer.Initialize(device))) return false;
    D3D11_TEXTURE2D_DESC desc{};
    desc.Width = w; desc.Height = h;
    desc.MipLevels = desc.ArraySize = desc.SampleDesc.Count = 1;
    desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    desc.BindFlags = D3D11_BIND_RENDER_TARGET;
    ComPtr<ID3D11Texture2D> output, staging;
    ComPtr<ID3D11RenderTargetView> view;
    if (FAILED(device.CreateTexture2D(&desc, nullptr, &output)) ||
        FAILED(device.CreateRenderTargetView(output.Get(), nullptr, &view))) return false;
    desc.BindFlags = 0;
    desc.Usage = D3D11_USAGE_STAGING;
    desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    if (FAILED(device.CreateTexture2D(&desc, nullptr, &staging))) return false;
    auto capture = [&](float strength, std::vector<unsigned>& pixels) {
        input.water = {0,0,1,1,strength,true};
        auto* scene = raster.Render(device, context, input);
        if (!scene || !raster.Water_View() || bool(raster.Reflection_View()) != (strength > 0) ||
            !renderer.Draw_Sprite_Scene(context, *view.Get(), w, h, *scene, w, h, {}, nullptr,
                {0,0,w,h}, 0, nullptr, 1, 0, nullptr, raster.Water_View(), input.water, raster.Reflection_View())) return false;
        context.OMSetRenderTargets(0, nullptr, nullptr);
        context.CopyResource(staging.Get(), output.Get());
        D3D11_MAPPED_SUBRESOURCE mapped{};
        if (FAILED(context.Map(staging.Get(), 0, D3D11_MAP_READ, 0, &mapped))) return false;
        pixels.resize(w*h);
        for (unsigned y = 0; y < h; ++y)
            std::memcpy(pixels.data()+y*w, static_cast<const char*>(mapped.pData)+y*mapped.RowPitch,w*4);
        context.Unmap(staging.Get(), 0);
        return true;
    };
    std::vector<unsigned> off, on;
    if (!capture(0, off) || !capture(0.55f, on)) return false;
    // Count pixels with a visible change in any RGB channel, grouped
    // into 20 px bands below each column's contact with the water.
    unsigned counts[7]{}, rightDeck = 0;
    for (int x = 90; x < 230; ++x) {
        const int edge = corner - std::abs(2*(x-160)+1)/4;
        for (int d = 0; d < 140; ++d) {
            const auto i = (edge+1+d)*w+x;
            int delta = 0;
            for (int s : {0,8,16})
                delta = (std::max)(delta,std::abs(int(on[i]>>s & 255u)-int(off[i]>>s & 255u)));
            if (delta >= 8) {
                ++counts[d/20];
                // NGYARD_A repaints this part of the right deck. Using
                // only the crane axis leaves the water below it empty.
                if (x >= 185 && x < 220 && d < 16) ++rightDeck;
            }
        }
    }
    std::printf("yard visible pixels: %u %u %u %u %u %u %u, right deck %u\n",
        counts[0], counts[1], counts[2], counts[3], counts[4], counts[5], counts[6], rightDeck);
    // Allow palette and GPU variation, but require a legible middle
    // (at least 10% of the 60-79 px band) and a fully faded tail.
    return rightDeck > 140 && counts[0] > 280 && counts[2] > 280 && counts[3] > 280 && counts[6] == 0;
}

bool Check_Mix_Commands(ID3D11Device& device, ID3D11DeviceContext& context,
    Dx11SpriteRaster& raster, const std::string& dir)
{
    CD::Override_Swap(true);
    RAMFileClass keys(const_cast<char*>(Keys), static_cast<int>(std::strlen(Keys)));
    INIClass ini;
    ini.Load(keys);
    const auto key = ini.Get_PKey(true);
    MixFileClass md((dir + "/RA2MD.MIX").c_str(), &key), base((dir + "/RA2.MIX").c_str(), &key);
    MixFileClass sideMD("SIDEC01MD.MIX", &key), side("SIDEC01.MIX", &key);
    MixFileClass localmd("LOCALMD.MIX", &key), local("LOCAL.MIX", &key);
    MixFileClass cachemd("CACHEMD.MIX", &key), cache("CACHE.MIX", &key);
    MixFileClass cameomd("CAMEOMD.MIX", &key), cameo("CAMEO.MIX", &key);
    MixFileClass conqmd("CONQMD.MIX", &key), conquer("CONQUER.MIX", &key);
    MixFileClass genermd("GENERMD.MIX", &key), generic("GENERIC.MIX", &key);
    MixFileClass isogenmd("ISOGENMD.MIX", &key), isogen("ISOGEN.MIX", &key);
    MixFileClass temperate("TEMPERAT.MIX", &key), tem("TEM.MIX", &key);
    MixFileClass isotemmd("ISOTEMMD.MIX", &key), isotemp("ISOTEMP.MIX", &key);
    const auto load = [](const char* name) {
        CCFileClass file(name);
        std::vector<unsigned char> data;
        if (file.Is_Available() && file.Size() > 0) {
            const int size = file.Size();
            data.resize(size);
            if (file.Read(data.data(), size) != size) data.clear();
        }
        if (data.empty()) std::fprintf(stderr, "Unable to load %s.\n", name);
        return data;
    };
    const auto animationPalette = load("ANIM.PAL");
    const auto buildingPalette = load("UNITTEM.PAL");
    if (animationPalette.size() != 768 || buildingPalette.size() != 768) return false;
    const auto checkAnimations = [&]() {
        constexpr unsigned w = 320, h = 240;
        const Rect bounds(0, 0, w, h);
        DSurface target(w, h), visible(w, h), mask(w, h);
        ZBuffer depth(bounds); ABuffer alpha(bounds);
        PaletteClass source(RGBClass(0, 0, 0)), silhouette(RGBClass(252, 252, 252));
        PaletteClass buildingSource(RGBClass(0, 0, 0));
        for (unsigned i = 0; i < 256; ++i) {
            source[i] = RGBClass(animationPalette[i*3] << 2, animationPalette[i*3+1] << 2, animationPalette[i*3+2] << 2);
            buildingSource[i] = RGBClass(buildingPalette[i*3] << 2, buildingPalette[i*3+1] << 2, buildingPalette[i*3+2] << 2);
        }
        source[0] = RGBClass(252, 0, 252);
        buildingSource[0] = RGBClass(252, 0, 252);
        silhouette[0] = RGBClass(0, 0, 0);
        ConvertClass colors(source, source, target, 53, false), outline(silhouette, silhouette, mask, 1, false);
        LightConvertClass tinted(source, source, target, 400, 600, 800, false, nullptr, 53);
        LightConvertClass bodyColors(buildingSource, buildingSource, target, 1000, 1000, 1000, false, nullptr, 53);
        LightConvertClass bodyTinted(buildingSource, buildingSource, target, 400, 600, 800, false, nullptr, 53);
        // Zeroed NoInit fixtures do not register with a running scenario.
        // Their normal destructors require that scenario and are not called.
        auto* building = new (new unsigned char[sizeof(BuildingClass)]{}) BuildingClass(NoInitClass());
        auto* buildingType = new (new unsigned char[sizeof(BuildingTypeClass)]{}) BuildingTypeClass(NoInitClass());
        auto* house = new (new unsigned char[sizeof(HouseClass)]{}) HouseClass(NoInitClass());
        auto* scheme = new ColorScheme;
        scheme->Converter = &bodyTinted;
        DynamicVectorClass<ColorScheme*> palettes;
        palettes.Add(scheme);
        buildingType->Palette = &palettes;
        building->Class = buildingType;
        building->House = house;
        const auto oldPlayer = PlayerPtr;
        const auto oldLogical = LogicalSurface;
        const bool oldMapped = InvalidCell.IsMapped, oldShadows = DrawShapeShadows;
        PlayerPtr = house; LogicalSurface = &target; InvalidCell.IsMapped = true; DrawShapeShadows = false;
        CompositeSurface = &target; VisibleSurface = &visible;
        DepthBuffer = &depth; AlphaBuffer = &alpha;
        Set_Bloom_Settings({true});
        const auto run = [&]() {
            std::vector<unsigned> base(w*h, 0xffff0000u), lighting(w*h, 127), contour(w*h);
            // Independently decode one real frame with a reversible index
            // palette on the old software surface. The subsequent GPU draw
            // uses the actual PAL, including visible black and transparent 0.
            const auto checkSource = [&](const char* name, const ShapeSet* shape, PaletteClass& art, int frame) {
                Clear_Batch();
                batch.frameActive = false;
                PaletteClass ids(RGBClass(0, 0, 0));
                for (unsigned i = 1; i < 256; ++i) ids[i] = RGBClass(i & 0xf8u, 0, (i & 7u) << 3);
                ConvertClass idDrawer(ids, ids, mask, 1, false);
                // Bright cyan distinguishes holes from every 6-bit source
                // color, even an explicitly drawn black palette entry.
                constexpr unsigned paper = 0x07ffu;
                if (!mask.Fill(0) || !target.Fill(paper)) return false;
                Draw_Shape(mask, idDrawer, shape, frame, {160,120}, bounds, ShapeFlags_Type(SHAPE_WIN_REL | SHAPE_CENTER));
                if (!Read(mask, contour)) return false;

                // Test-only scan. Every pixel is needed to check holes, crop
                // and palette lookup without trusting the GPU's RLE decoder.
                unsigned visibleCount = 0, lowBits = 0;
                for (auto& pixel : contour) {
                    const auto index = ((pixel >> 8) & 0xf8u) | (pixel & 7u);
                    pixel = index ? 0xff000000u : 0xff00ffffu;
                    if (!index) continue;
                    const auto& rgb = art[index];
                    pixel |= (rgb.Get_Red() << 16) | (rgb.Get_Green() << 8) | rgb.Get_Blue();
                    ++visibleCount;
                    lowBits += (pixel & 0x070307u) != 0;
                }
                if (!visibleCount || !lowBits) return false;
                PaletteBank888 bank(4 * 1024 * 1024);
                ConvertClass real(art, art, target, 1, false);
                depth.Fill(65535);
                alpha.Fill(127);
                batch.frameActive = true;
                {
                    SpriteLockScope lock(&target);
                    SpriteBatchScope capture(&target);
                    Draw_Shape(target, real, shape, frame, {160,120}, bounds,
                        ShapeFlags_Type(SHAPE_WIN_REL | SHAPE_CENTER | SHAPE_ALPHA | SHAPE_ZGRAD),
                        nullptr, -20, ZGRAD_90DEG, 1000);
                }
                std::vector<SpriteRasterCommand> commands;
                for (const auto& p : batch.pending) commands.push_back(p.command);
                const std::vector<unsigned> background(w * h, 0xffff0000u | paper);
                const SpriteRasterInput input{w, h, background, lighting, commands, batch.rows, batch.bytes, batch.tables};
                ColorOutput888 high{batch.indexed, 4 * 1024 * 1024};
                const bool ok = !commands.empty() && Compare(device, context, raster, input, contour, &high);
                Clear_Batch();
                batch.frameActive = false;
                if (ok) std::printf("PASS RGB888 %s frame %d: %u visible, %u with source low bits.\n",
                    name, frame, visibleCount, lowBits);
                else std::fprintf(stderr, "RGB888 source mismatch %s, %zu commands.\n", name, commands.size());
                return ok;
            };
            // Use the yard body's real lower bound for both the base and its
            // separately cropped crane. The wake must retain its own phase.
            const char* bodyName = CCFileClass("NTYARD.SHP").Is_Available() ? "NTYARD.SHP" : "NGYARD.SHP";
            const auto bodyArt = load(bodyName);
            if (bodyArt.empty() || !checkSource(bodyName,
                reinterpret_cast<const ShapeSet*>(bodyArt.data()), buildingSource, 0)) return false;
            buildingType->Size = BSIZE_44;
            buildingType->ZHeight = 10;
            buildingType->Naval = true;
            buildingType->ImageData = bodyArt.data();
            const auto yardProfile = Building_Profile(*buildingType).At(160, 120);
            // FileSystem::LoadFile returns SHPReference for .SHP even when
            // as_shape is false. Animation binding can precede the first draw.
            SHPReference reference(bodyName);
            buildingType->ImageData = &reference;
            const auto beforeDraw = Building_Profile(*buildingType).At(160, 120);
            reference.Load();
            const auto afterDraw = Building_Profile(*buildingType).At(160, 120);
            buildingType->ImageData = nullptr;
            buildingType->Naval = false;
            if (!reference.Loaded || beforeDraw.y != yardProfile.y || afterDraw.y != yardProfile.y ||
                yardProfile.x != 160 || yardProfile.y <= 120 || yardProfile.y >= 239 || yardProfile.wall != 150) {
                std::fprintf(stderr, "FAIL yard waterline raw %d, reference %d, loaded %d\n",
                    yardProfile.y, beforeDraw.y, afterDraw.y);
                return false;
            }
            // Compare against actual deck pixels away from the protruding
            // pilings. A reference matching the raw frame alone is insufficient.
            if (!mask.Fill(0)) return false;
            Draw_Shape(mask, outline, reinterpret_cast<const ShapeSet*>(&reference), 0, {160, 120}, bounds,
                ShapeFlags_Type(SHAPE_WIN_REL | SHAPE_CENTER));
            if (!Read(mask, contour)) return false;
            int maxGap = 0;
            for (int dx : {-42, -28, 28, 42}) {
                const int edge = afterDraw.y - std::abs(2 * dx + 1) / 4;
                int deck = h - 1;
                while (deck >= 0 && !(contour[deck * w + afterDraw.x + dx] & 65535u)) --deck;
                if (deck < 0 || std::abs(edge - deck) > 2) {
                    std::fprintf(stderr, "FAIL yard column %d: expected deck %d, waterline %d\n", dx, deck, edge);
                    return false;
                }
                maxGap = (std::max)(maxGap, 2 * (edge - deck));
            }
            std::printf("PASS yard corner %d,%d, wall %d, sampled gap <= %d px\n",
                yardProfile.x, yardProfile.y, yardProfile.wall, maxGap);
            const auto craneProfile = Attachment_Profile(beforeDraw.At(-160, -120)).At(160, 120);
            if (craneProfile.y != yardProfile.y || craneProfile.upperInset != 30 ||
                craneProfile.left != yardProfile.left || craneProfile.right != yardProfile.right) return false;
            const auto checkWaterArt = [&](const char* name, bool wake) {
                const auto data = load(name);
                if (data.empty()) return false;
                const auto* shape = reinterpret_cast<const ShapeSet*>(data.data());
                Clear_Batch(); batch.frameActive = false;
                if (!target.Fill(0) || shape->Get_Count() < 1) return false;
                depth.Fill(65535); alpha.Fill(127); batch.frameActive = true;
                {
                    SpriteLockScope lock(&target);
                    SpriteBatchScope capture(&target);
                    WaterReflectionScope mirror(wake ? WaterProfile{} : craneProfile);
                    WaterWakeScope ripple(wake ? 85 : -1);
                    Draw_Shape(target, colors, shape, wake ? shape->Get_Count()/3 : 0, {160, 120}, bounds,
                        ShapeFlags_Type(SHAPE_WIN_REL | SHAPE_CENTER | SHAPE_ALPHA | SHAPE_ZGRAD |
                            (wake ? SHAPE_TRANSLUCENT50 : 0)), nullptr, -20, ZGRAD_90DEG, 1000);
                }
                if (batch.pending.empty()) return false;
                const auto& cmd = batch.pending.front().command;
                if (wake ? (!cmd.Has_Wake() || !Is_Blend(cmd.mode) || cmd.Wake_Area(0,0,w,h).tint != 85) :
                    (!(cmd.tint & 0x80000000u) || cmd.y + int((cmd.tint >> 16) & 32767u) != craneProfile.y ||
                        ((cmd.voxelY >> 24) & 15u) != 10 || (cmd.voxelY >> 28) * 2 != 30 ||
                        (cmd.voxelY & 4095u) != (unsigned(160 - cmd.x) & 4095u))) return false;
                std::printf("PASS water capture %s, %dx%d\n", name, cmd.width, cmd.height);
                return true;
            };
            if (!checkWaterArt("WAKE1.SHP", true)) return false;
            const char* yard = CCFileClass("NTYARD_A.SHP").Is_Available() ? "NTYARD_A.SHP" : "NGYARD_A.SHP";
            if (CCFileClass(yard).Is_Available() && !checkWaterArt(yard, false)) return false;
            if (CCFileClass(yard).Is_Available()) {
                const auto crane = load(yard);
                if (crane.empty()) return false;
                Clear_Batch();
                batch.frameActive = false;
                if (!target.Fill(0)) return false;
                depth.Fill(65535); alpha.Fill(127); batch.frameActive = true;
                {
                    SpriteLockScope lock(&target);
                    SpriteBatchScope capture(&target);
                    auto draw = [&](const void* art, WaterProfile profile) {
                        WaterReflectionScope mirror(profile);
                        Draw_Shape(target, bodyColors, static_cast<const ShapeSet*>(art), 0, {160,120}, bounds,
                            ShapeFlags_Type(SHAPE_WIN_REL | SHAPE_CENTER | SHAPE_ALPHA | SHAPE_ZGRAD),
                            nullptr, -20, ZGRAD_90DEG, 1000);
                    };
                    draw(&reference, afterDraw);
                    draw(crane.data(), craneProfile);
                }
                if (batch.pending.size() < 2 || !Check_Yard_Water(device, context, raster, afterDraw.y))
                    return false;
            }
            const char* construction = CCFileClass("GTCNST.SHP").Is_Available() ? "GTCNST.SHP" : "GGCNST.SHP";
            const char* power = CCFileClass("NTPOWR.SHP").Is_Available() ? "NTPOWR.SHP" : "NGPOWR.SHP";
            for (const char* name : {"FIRE01.SHP", "FIRE02.SHP", "FIRE03.SHP", "S_BANG24.SHP", "S_CLSN30.SHP", "S_TUMU30.SHP", construction, power}) {
                const auto data = load(name);
                if (data.empty()) return false;
                const auto* shape = reinterpret_cast<const ShapeSet*>(data.data());
                const bool body = name[0] == 'G' || name[0] == 'N';
                const int frames = (std::min)(8, body ? shape->Get_Count() / 2 : shape->Get_Count());
                if (frames <= 0) return false;
                // Check both building bodies and a developed flame/explosion,
                // not just the few seed pixels of the first animation frame.
                if ((body || !std::strcmp(name, "FIRE01.SHP") || !std::strcmp(name, "S_BANG24.SHP")) &&
                    !checkSource(name, shape, body ? buildingSource : source, body ? 0 : frames - 1))
                    return false;
                for (unsigned kind = 0; kind < (name[0] == 'S' ? 3u : 1u); ++kind) {
                const float strength = body ? Building_Bloom_Emission(true, true) :
                    Animation_Bloom_Emission(-1, kind == 2, true, kind != 0);
                unsigned luminous = 0;
                for (int frame = 0; frame < frames; ++frame) {
                    if (!mask.Fill(0)) return false;
                    Draw_Shape(mask, outline, shape, frame, {160, 120}, bounds, ShapeFlags_Type(SHAPE_WIN_REL | SHAPE_CENTER));
                    if (!Read(mask, contour)) return false;
                    double prior = -1;
                    for (int brightness : {500, 1000}) {
                        Clear_Batch(); batch.frameActive = false;
                        if (!target.Fill(0)) return false;
                        depth.Fill(65535); alpha.Fill(127);
                        batch.frameActive = true;
                        const auto drawFrame = [&]() {
                            SpriteLockScope lock(&target);
                            SpriteBatchScope capture(&target);
                            PrimitiveBatchScope primitives(&target);
                            BloomEmissionScope emission(body ? Animation_Bloom_Emission(-1, true) : strength);
                            WaterReflectionScope mirror(body ? 160 : -1);
                            ConvertClass& converter = body ? (brightness == 500 ? bodyTinted : bodyColors) :
                                (brightness == 500 ? tinted : colors);
                            if (body) {
                                scheme->Converter = brightness == 500 ? &bodyTinted : &bodyColors;
                                building->Techno_Draw_Object(shape, frame, {160, 120}, bounds, DIR_N, 256,
                                    -20, ZGRAD_90DEG, false, brightness);
                            } else {
                                Draw_Shape(target, converter, shape, frame, {160, 120}, bounds,
                                    ShapeFlags_Type(SHAPE_WIN_REL | SHAPE_CENTER | SHAPE_ALPHA | SHAPE_ZGRAD),
                                    nullptr, -20, ZGRAD_90DEG, brightness);
                            }
                        };
                        drawFrame();
                        if (body && frame == 0 && brightness == 1000) {
                            auto* oldTile = TileSurface;
                            auto* oldComposite = CompositeSurface;
                            TileSurface = &target;
                            CompositeSurface = &visible;
                            const bool materialized = Flush_Before_Surface_Access(&target);
                            const bool recovered = !batch.bloomBackgroundLost && batch.pending.size() == 1 &&
                                batch.pending.front().command.Light_Only();
                            const bool reread = Flush_Before_Surface_Access(&target);
                            TileSurface = oldTile;
                            CompositeSurface = oldComposite;
                            if (!materialized || !recovered || !reread || batch.pending.size() != 1 || !Read(target, base)) {
                                std::fprintf(stderr, "FAIL: materialized building light missing: %s\n", name);
                                return false;
                            }
                            // Feed the actual software result to the same GPU energy and
                            // silhouette checks as an untouched draw, before any redraw.
                            for (unsigned y = 0; y < h; ++y) for (unsigned x = 0; x < w; ++x) {
                                const auto z = *reinterpret_cast<unsigned short*>(depth.Get_Buffer_Offset({int(x), int(y)}));
                                base[y*w+x] = (unsigned(z) << 16) | (base[y*w+x] & 65535u);
                            }
                        }
                        if (batch.pending.empty()) { std::fprintf(stderr, "FAIL: animation not captured %s frame %d\n", name, frame); return false; }
                        const auto& first = batch.pending.front().command;
                        if (body && (!(first.tint & 0x80000000u) || first.y + int((first.tint >> 16) & 32767u) != 160)) {
                            std::fprintf(stderr, "FAIL: clipped reflection axis %s frame %d\n", name, frame);
                            return false;
                        }
                        std::vector<SpriteRasterCommand> commands;
                        for (const auto& pending : batch.pending) {
                            if (pending.command.emission != strength || pending.command.emissionPaletteOffset == SpriteRasterCommand::NoShade) {
                                std::fprintf(stderr, "FAIL: source selection %s frame %d: %.1f expected %.1f\n",
                                    name, frame, pending.command.emission, strength); return false;
                            }
                            commands.push_back(pending.command);
                        }
                        SpriteRasterInput input{w, h, base, lighting, commands, batch.rows, batch.bytes, batch.tables};
                        input.water = {0, 0, 1, 1, 0.55f, true};
                        // This isolated animation has no water tiles, even if its body has a mirror axis.
                        if (!raster.Render(device, context, input) || !raster.Emission_View() ||
                            raster.Water_View() || raster.Reflection_View()) return false;
                        ComPtr<ID3D11Resource> resource; raster.Emission_View()->GetResource(&resource);
                        ComPtr<ID3D11Buffer> buffer, staging;
                        if (FAILED(resource.As(&buffer))) return false;
                        D3D11_BUFFER_DESC desc{}; buffer->GetDesc(&desc);
                        desc.Usage = D3D11_USAGE_STAGING; desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
                        if (desc.StructureByteStride != 8) return false;
                        desc.BindFlags = desc.MiscFlags = desc.StructureByteStride = 0;
                        if (FAILED(device.CreateBuffer(&desc, nullptr, &staging))) return false;
                        context.CopyResource(staging.Get(), buffer.Get());
                        D3D11_MAPPED_SUBRESOURCE mapped{};
                        if (FAILED(context.Map(staging.Get(), 0, D3D11_MAP_READ, 0, &mapped))) return false;
                        const auto* values = static_cast<const DirectX::PackedVector::HALF*>(mapped.pData);
                        const auto channel = [&](unsigned i) { return DirectX::PackedVector::XMConvertHalfToFloat(values[i]); };
                        double energy = 0; bool transparent = true;
                        const auto bloom = Get_Bloom_Settings();
                        for (unsigned i = 0; i < w*h; ++i) {
                            const float peak = (std::max)({channel(i*4), channel(i*4+1), channel(i*4+2)});
                            if (!(contour[i] & 65535u) && peak != 0) transparent = false;
                            const float soft = std::clamp(peak - bloom.threshold + bloom.knee, 0.0f, 2 * bloom.knee);
                            energy += (std::max)(soft * soft / (std::max)(4 * bloom.knee, 0.00001f), peak - bloom.threshold);
                        }
                        context.Unmap(staging.Get(), 0);
                        if (!transparent || (prior >= 0 && std::abs(energy - prior) > 0.001 * (std::max)(1.0, prior))) {
                            std::fprintf(stderr, "FAIL: animation contour/ambient dependence %s frame %d %.3f/%.3f\n", name, frame, prior, energy); return false;
                        }
                        prior = energy;
                        if (body && frame == 0 && brightness == 1000) {
                            std::fill(base.begin(), base.end(), 0xffff0000u);
                            auto* oldTile = TileSurface;
                            auto* oldComposite = CompositeSurface;
                            TileSurface = &target;
                            CompositeSurface = &visible;
                            batch.terrain.Save(batch, &target, &visible, bounds);
                            const bool reuse = !Begin_Terrain_Frame(bounds, false) && batch.pending.size() == 1 &&
                                batch.pending.front().command.Light_Only();
                            // An emission without a recoverable building palette
                            // must still invalidate this otherwise valid prefix.
                            Clear_Batch();
                            drawFrame();
                            if (batch.pending.size() != 1) return false;
                            batch.pending.front().command.emissionPaletteOffset &= ~SpriteRasterCommand::BuildingEmission;
                            if (!Flush_Before_Surface_Access(&target) || !batch.bloomBackgroundLost) return false;
                            batch.terrain.Save(batch, &target, &visible, bounds);
                            const bool full = Begin_Terrain_Frame(bounds, false);
                            const bool consumed = !batch.bloomBackgroundLost;
                            depth.Fill(65535); alpha.Fill(127);
                            drawFrame();
                            batch.terrain.Save(batch, &target, &visible, bounds);
                            const bool retained = !Begin_Terrain_Frame(bounds, false);
                            TileSurface = oldTile;
                            CompositeSurface = oldComposite;
                            if (!reuse || !full || !consumed || !retained || batch.pending.empty() || batch.pending.front().command.Light_Only()) {
                                std::fprintf(stderr, "FAIL: building materialization recovery: %s\n", name);
                                return false;
                            }
                            const auto excluded = [&]() {
                                Clear_Batch(); batch.frameActive = true;
                                SpriteLockScope lock(&target);
                                SpriteBatchScope capture(&target);
                                PrimitiveBatchScope primitives(&target);
                                BloomEmissionScope parent(Animation_Bloom_Emission(-1, true));
                                building->Techno_Draw_Object(shape, frame, {160, 120}, bounds, DIR_N, 256,
                                    -20, ZGRAD_90DEG, false, brightness);
                                return batch.pending.size() == 1 && batch.pending[0].command.emission == 0;
                            };
                            InvalidCell.IsMapped = false;
                            const bool shroud = excluded();
                            InvalidCell.IsMapped = true;
                            buildingType->BibShape = const_cast<ShapeSet*>(shape);
                            const bool bib = excluded();
                            buildingType->BibShape = nullptr;
                            auto settings = Get_Bloom_Settings(); settings.building = 0; Set_Bloom_Settings(settings);
                            const bool disabled = excluded();
                            settings.building = 1; Set_Bloom_Settings(settings);
                            if (!shroud || !bib || !disabled) {
                                std::fprintf(stderr, "FAIL: building exclusions %s: shroud %d, bib %d, disabled %d\n",
                                    name, shroud, bib, disabled); return false;
                            }
                        }
                    }
                    if (prior > 0) ++luminous;
                }
                if (!luminous) { std::fprintf(stderr, "FAIL: no above-threshold energy from %s\n", name); return false; }
                std::printf("PASS original %s %s, source %.1f: %u/%d luminous frames, nominal palette, ambient invariance, transparent zero.\n",
                    body ? "building" : "animation", name, strength, luminous, frames);
                }
            }
            return true;
        };
        const bool ok = run();
        PlayerPtr = oldPlayer; LogicalSurface = oldLogical; InvalidCell.IsMapped = oldMapped; DrawShapeShadows = oldShadows;
        Set_Bloom_Settings({false}); batch.frameActive = false; Clear_Batch();
        Forget_Sprite_Surface(&target); Forget_Sprite_Surface(&visible);
        CompositeSurface = nullptr; VisibleSurface = nullptr;
        DepthBuffer = nullptr; AlphaBuffer = nullptr;
        return ok;
    };
    if (!checkAnimations()) return false;
    const auto pal = load("SIDEBAR.PAL"), repair = load("REPAIR.SHP"), sell = load("SELL.SHP");
    const auto power = load("POWERP.SHP");
    if (power.empty()) return false;
    if (pal.size() != 768 || repair.empty() || sell.empty()) {
        std::fprintf(stderr, "Sidebar fixture bytes: palette %zu, repair %zu, sell %zu.\n", pal.size(), repair.size(), sell.size());
        return false;
    }
    PaletteClass ui;
    for (int i = 0; i < 256; ++i)
        ui[i] = RGBClass(pal[3*i] << 2, pal[3*i+1] << 2, pal[3*i+2] << 2);
    const auto* a = reinterpret_cast<const ShapeSet*>(repair.data());
    const auto* b = reinterpret_cast<const ShapeSet*>(sell.data());
    if (!Check_Retained_Commands(device, context, raster, ui, reinterpret_cast<const ShapeSet*>(power.data()), a, sell) ||
        !Check_Power_Meter(device, context, raster, ui, reinterpret_cast<const ShapeSet*>(power.data()), a) ||
        !Check_Commands(device, context, raster, ui, a, b)) return false;
    const std::array names{"CREDITS.SHP", "SIDE1.SHP", "SIDE2.SHP", "SIDE3.SHP", "TAB00.SHP", "OBSALLI.SHP"};
    std::array<std::vector<unsigned char>, names.size()> art;
    std::array<const ShapeSet*, names.size()> shapes;
    for (unsigned i = 0; i < names.size(); ++i) {
        art[i] = load(names[i]);
        if (art[i].empty()) return false;
        shapes[i] = reinterpret_cast<const ShapeSet*>(art[i].data());
    }
    if (!Check_Panels(device, context, raster, ui, shapes)) return false;
    const auto place = load("PLACE.SHP");
    if (place.empty() || !Check_Tactical_Art(device, context, raster, ui,
        reinterpret_cast<const ShapeSet*>(place.data()))) return false;
    const auto clock = load("GCLOCK2.SHP");
    const auto dark = CCFileClass("DARKEN.SHP").Is_Available() ? load("DARKEN.SHP") : std::vector<unsigned char>{};
    Shape mask(true);
    std::printf("Darken mask: %s\n", dark.empty() ? "synthetic RLE" : "DARKEN.SHP");
    if (clock.empty() || !Check_Cameos(device, context, raster, ui,
        dark.empty() ? mask.Get() : reinterpret_cast<const ShapeSet*>(dark.data()),
        reinterpret_cast<const ShapeSet*>(clock.data()))) return false;
    std::printf("PASS original REPAIR.SHP (%dx%d, %d frames), SELL.SHP (%dx%d, %d frames), SIDEBAR.PAL.\n",
        a->Get_Width(), a->Get_Height(), a->Get_Count(), b->Get_Width(), b->Get_Height(), b->Get_Count());
    return true;
}

#include "radar_map_check.inc"
#include "radar_panel_check.inc"

struct OverlayFont : BitFont {
    unsigned short symbols[128]{};
    unsigned char masks[2][6]{{3, 0xe0, 0x20, 0xe0, 0x80, 0xe0}, {2, 0, 0, 0, 0, 0}};
    InternalData data{3, 1, 5, 6, 2, 6, symbols, reinterpret_cast<char*>(masks), 2};

    OverlayFont() : BitFont("fixture-no-font.fnt")
    {
        std::fill_n(symbols, 128, 1);
        symbols[' '] = 2;
        InternalPTR = &data;
        field_18 = data.Stride;
        field_1C = data.Lines;
        Make_Missing_Char();
    }
    ~OverlayFont() override { InternalPTR = nullptr; }
};

struct OverlayTip : CCToolTip {
    OverlayTip() : CCToolTip(nullptr) { UseSidebarSurface = true; }
};

bool Check_Overlay_Text(ID3D11Device& device, ID3D11DeviceContext& context, Dx11SpriteRaster& raster)
{
    constexpr int w = 112, h = 64;
    const Rect bounds(0, 0, w, h);
    std::unique_ptr<DSurface> target(DSurface::Create_Memory_Surface(w, h));
    std::unique_ptr<DSurface> side(DSurface::Create_Memory_Surface(w, h));
    std::unique_ptr<DSurface> visible(DSurface::Create_Memory_Surface(2*w, h));
    if (!target || !side || !visible) return false;
    ZBuffer depth(bounds);
    ABuffer alpha(bounds);
    depth.Fill(0x1234);
    alpha.Fill(127);
    DepthBuffer = &depth;
    AlphaBuffer = &alpha;
    CompositeSurface = target.get();
    SidebarSurface = side.get();
    VisibleSurface = visible.get();
    TacticalRect = bounds;
    OverlayTip tip;
    OverlayFont font;
    BitText text;
    ColorScheme scheme;
    scheme.HSV = HSVClass(18, 200, 255);
    BitFont::Instance = &font;
    BitText::Instance = &text;
    DAT_00B0FA1C = RGBClass(240, 150, 70);
    std::vector<unsigned> base(2*w*h), expected(2*w*h), actual(2*w*h);
    bool ok = true;
    for (const bool right : {false, true}) {
        Options.IsSidebarOnRight = right;
        SidebarRect = Rect(right ? w : 0, 0, w, h);
        const Rect world(right ? 0 : w, 0, w, h);
        const int countX = right ? 64 : 0;
        const auto paint = [&]() {
            Tactical::DrawTimer(0, &scheme, 125, L"Time", nullptr, nullptr);
            Tactical::DrawTimer(1, &scheme, 3682, L"Time", nullptr, nullptr);
            const Point2D p(50, 8);
            Simple_Text_Print_Wide(L"+25", target.get(), &bounds, &p, 0xf800u, 0, TextPrintType(0x149), 1);
            ToolTipText msg{{world.X + 10, 11}, 24, 10, L"X2"};
            tip.Draw(&msg);
            msg.Pos = {SidebarRect.X + 13, 7};
            tip.Draw(&msg);
            tip.Draw(&msg);
            SidebarPanelScope panel(SidebarPanelScope::Cameo(0));
            GameExtensions::Battle::Cameo::DrawBuildingCount(side.get(), bounds, countX, 36, right ? 23 : 7, 0xffe0);
            GameExtensions::Battle::Cameo::DrawBuildingCount(side.get(), bounds, 24, 36, 0, 0xffe0);
        };
        if (!target->Fill(World) || !side->Fill(Sidebar)) return false;
        paint();
        int width = 0;
        font.GetTextDimension(right ? L"23" : L"7", &width, nullptr, w);
        if (side->Get_Pixel({right ? countX - 1 : 0, 36}) != 0 ||
            side->Get_Pixel({countX, 37}) != 0xffe0 || side->Get_Pixel({countX + width, 36}) != 0 ||
            side->Get_Pixel({countX + width + 1, 36}) != Sidebar || side->Get_Pixel({24, 36}) != Sidebar) {
            std::fprintf(stderr, "Building count lost its black background, anchor, width or zero suppression.\n");
            return false;
        }
        if (!visible->Blit_From(world, *target, bounds) || !visible->Blit_From(SidebarRect, *side, bounds) ||
            !Read(*visible, expected) || !target->Fill(World) || !side->Fill(Sidebar)) return false;
        batch.frameActive = true;
        paint();
        if (!sidebarPips || !sidebarPips->panels || batch.pending.size() < 20 ||
            !Blit_Sidebar_Hud(*visible, SidebarRect, *side, bounds) || !sidebarCopy.pending) return false;
        {
            SpriteCopyScope copy(visible.get(), world, target.get(), bounds);
            if (!visible->Blit_From(world, *target, bounds, false, true)) return false;
            copy.Commit();
        }
        {
            SpriteLockScope suppress(visible.get());
            // Seven tooltip draws plus one opaque backdrop and one or two digits.
            ok = Read(*visible, base) && published.commands.size() == published.hudStart + (right ? 10 : 9);
            for (unsigned i = 0; i < expected.size(); ++i) {
                const unsigned z = (published.depth.empty() ? 0xffffu : published.depth[i]) << 16;
                ok = ok && ((base[i] & 65535u) == (int(i % (2*w)) / w == world.X / w ? World : Sidebar));
                base[i] = (base[i] & 65535u) | z;
                expected[i] = (expected[i] & 65535u) | z;
            }
            ok = ok && Compare(device, context, raster, {2*w, h, base, {}, published.commands, published.rows,
                published.bytes, published.tables}, expected);
        }
        if (!ok) std::fprintf(stderr, "Tooltip mismatch: %zu scene draws, %zu HUD draws.\n",
            published.hudStart, published.commands.size() - published.hudStart);
        Hide_Sidebar_Hud();
        ok = ok && Read(*visible, actual);
        for (unsigned i = 0; ok && i < expected.size(); ++i)
            ok = (actual[i] & 65535u) == (expected[i] & 65535u);
        batch.frameActive = false;
        Clear_Batch();
        Forget_Sprite_Surface(visible.get());
        if (!ok) break;
    }
    // A caller holding a raw sidebar pointer must observe the glyph at
    // return, even while a panel scope is active.
    if (ok) {
        SidebarPanelScope credits(SidebarPanelScope::Credits);
        if (!side->Fill(Sidebar)) return false;
        batch.frameActive = true;
        const auto* held = static_cast<const unsigned short*>(side->Lock());
        if (!held) return false;
        font.Bounds = {};
        font.SetColor(0x07e0);
        text.PrintChar(&font, side.get(), '2', 1, 1);
        ok = !sidebarPips && held[side->Stride()/2 + 1] == 0x07e0;
        side->Unlock();
        Hide_Sidebar_Hud();
        batch.frameActive = false;
        if (!ok) std::fprintf(stderr, "Delayed glyph under an external sidebar lock.\n");
    }
    BitFont::Instance = nullptr;
    BitText::Instance = nullptr;
    VisibleSurface = SidebarSurface = CompositeSurface = nullptr;
    DepthBuffer = nullptr;
    AlphaBuffer = nullptr;
    if (ok) std::printf("PASS DrawTimer, floating text, map/left/right sidebar tips and building count backgrounds.\n");
    return ok;
}

bool Check_Range_Rays(ID3D11Device& device, ID3D11DeviceContext& context, Dx11SpriteRaster& raster)
{
    constexpr int w = 192, h = 108, top = 8;
    const Rect bounds(0, 0, w, h), clip(0, top, w, h - top);
    std::unique_ptr<DSurface> side(DSurface::Create_Memory_Surface(w, h));
    std::unique_ptr<DSurface> ref(DSurface::Create_Memory_Surface(w, h));
    std::unique_ptr<DSurface> visible(DSurface::Create_Memory_Surface(w, h));
    if (!side || !ref || !visible) return false;
    ZBuffer depth(clip);
    ABuffer alpha(clip);
    DepthBuffer = &depth;
    AlphaBuffer = &alpha;
    CompositeSurface = side.get();
    VisibleSurface = visible.get();
    depth.Pan(13, -27, 0xffff);
    alpha.Pan(-7, 14, 127);
    depth.Set_Scroll(2400);
    std::vector<unsigned> base(w*h), expected(w*h), replay(w*h);
    const unsigned short coverage[]{0, 1, 127, 255, 83, 178};
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            if (y >= top) {
                const Point2D p(x, y - top);
                *reinterpret_cast<unsigned short*>(alpha.Get_Buffer_Offset(p)) = coverage[(x + 3*y) % 6];
                *reinterpret_cast<unsigned short*>(depth.Get_Buffer_Offset(p)) =
                    static_cast<unsigned short>(1900 - y + ((x + y) % 5) - 1);
            }
            side->Put_Pixel({x, y}, (x * 1751 + y * 601) & 65535);
        }
    }
    const Point2D ends[]{{178, 48}, {109, 7}, {135, 88}, {176, 67}, {176, 28}, {46, 92},
        {95, 5}, {95, 92}, {-11, 10}, {211, 89}, {140, 3}, {94, 48}};
    const auto paint = [&](Surface& target, bool mixed) {
        RGBClass ink(249, 54, 131);
        if (mixed) {
            target.Draw_Ellipse({95, 56}, 88, 44, clip, 0x7e00);
            target.Draw_Ellipse({95, 56}, 87, 43, clip, 0x7e00);
        }
        for (auto end : ends) {
            for (float gain : {.05f, .2f, .4f, 1.f})
                if (!target.Draw_Depth_Antialiased_Line(clip, {95, 48}, end, ink, -500, -500,
                    false, true, true, true, gain)) return false;
        }
        return !mixed || target.Fill_Rect({91, 52, 10, 4}, 0x1111);
    };
    bool ok = true;
    for (bool mixed : {false, true}) {
        ok = ref->Blit_From(bounds, *side, bounds) && Read(*side, base) && paint(*ref, mixed) && Read(*ref, expected);
        batch.frameActive = true;
        {
            SpriteLockScope borrow(side.get());
            if (!side->Lock()) return false;
            PrimitiveBatchScope foreground(side.get());
            ok = ok && paint(*side, mixed);
            side->Unlock();
        }
        unsigned rays = 0;
        // Constant-depth rays use the same two-sample rasterizer as other AA lines.
        for (const auto& op : batch.pending) {
            const auto& c = op.command;
            if (c.mode == SceneRasterMode::DepthAntialiasLine && !c.depthWrite &&
                (c.paletteOffset >> 1) == 7 && batch.rows[c.firstRow].baseZ == 0) ++rays;
        }
        if (!ok || rays != 4*std::size(ends)) {
            std::fprintf(stderr, "Queued %u range rays, mixed=%d.\n", rays, mixed);
            return false;
        }
        {
            SpriteCopyScope copy(visible.get(), bounds, side.get(), bounds);
            if (!visible->Blit_From(bounds, *side, bounds, false, true)) return false;
            copy.Commit();
        }
        {
            SpriteLockScope borrow(visible.get());
            if (!Read(*visible, replay) || base != replay) return false;
            const auto* data = visible->Lock();
            if (!data) return false;
            SpriteRasterInput input{w, h, {}, {}, published.commands, published.rows, published.bytes,
                published.tables, {}, {data, static_cast<std::size_t>(visible->Stride()), published.depth, published.alpha}};
            for (unsigned i = 0; i < expected.size(); ++i)
                expected[i] = (expected[i] & 65535u) | ((published.depth.empty() ? 0xffffu : published.depth[i]) << 16);
            ok = Compare(device, context, raster, input, expected);
            if (!mixed) {
                auto invalid = published.commands.front();
                ++invalid.width;
                input.commands = {&invalid, 1};
                ok = ok && !raster.Render(device, context, input);
            }
            visible->Unlock();
        }
        Flush_Sprite_Batch();
        for (DSurface* surface : {side.get(), visible.get()}) {
            ok = ok && Read(*surface, replay);
            for (unsigned i = 0; ok && i < replay.size(); ++i)
                ok = (replay[i] & 65535u) == (expected[i] & 65535u);
        }
        batch.frameActive = false;
        Clear_Batch();
        Forget_Sprite_Surface(visible.get());
        if (!ok) break;
    }
    VisibleSurface = CompositeSurface = nullptr;
    DepthBuffer = nullptr;
    AlphaBuffer = nullptr;
    if (ok) std::printf("PASS paired range rings, 96 rays, panned depth/alpha, overlap, clipping and replay.\n");
    else std::fprintf(stderr, "Range ray comparison failed.\n");
    return ok;
}

bool Check_Credit_Glyphs(ID3D11Device& device, ID3D11DeviceContext& context, Dx11SpriteRaster& raster,
    PaletteClass& palette)
{
    constexpr int w = 168, h = 64;
    const Rect bounds(0, 0, w, h);
    DSurface side(w, h), visible(w, h), reference(w, h);
    ZBuffer depth(bounds);
    ABuffer alpha(bounds);
    if (!side.Fill(Sidebar) || !reference.Fill(Sidebar) || !visible.Fill(World)) return false;
    ConvertClass ui(palette, palette, side, 1, false);
    struct Strip {
        SHPFile file{};
        std::array<unsigned char, 168 * 32> pixels{};
        Strip(short height, unsigned char index)
        {
            auto& frame = file.Frames[0];
            file.Count = 1;
            file.Width = frame.Width = 168;
            file.Height = frame.Height = height;
            frame.Offset = sizeof(file);
            pixels.fill(index);
        }
        const ShapeSet* Get() const { return reinterpret_cast<const ShapeSet*>(&file); }
    } credits(16, 1), header(32, 2);
    unsigned char glyph[49]{5};
    glyph[1 + 12 * 3] = 0xf8;
    glyph[1 + 13 * 3] = 0x38; // Ink immediately above the header.
    OverlayFont font;
    font.data = {20, 3, 16, 17, 1, sizeof(glyph), font.symbols, reinterpret_cast<char*>(glyph), 1};
    font.field_18 = font.data.Stride;
    font.field_1C = font.data.Lines;
    font.SetClipMode(true);
    font.SetColor(0xffe0);
    BitText text;
    DepthBuffer = &depth;
    AlphaBuffer = &alpha;
    SidebarSurface = &side;
    VisibleSurface = &visible;
    batch.frameActive = true;
    std::vector<unsigned> base(w*h), expected(w*h);
    using Panel = SidebarPanelScope;
    const auto frame = [&](Panel::Part part, int clip, int y, unsigned char penultimate,
                           unsigned char last, bool redrawHeader, unsigned compared) {
        glyph[1 + 14 * 3] = penultimate;
        glyph[1 + 15 * 3] = last;
        const auto paint = [&](Surface& target) {
            Panel panel(part);
            // TabClass and CreditClass both draw the same backing SHP.
            Draw_Shape(target, ui, credits.Get(), 0, {0, 0}, bounds);
            Draw_Shape(target, ui, credits.Get(), 0, {0, 0}, bounds);
            font.Bounds = {72 + clip, 0, w - 1, h - 1};
            text.Print(&font, &target, clip ? L"0" : L"0000", 72, y, 0, 0);
        };
        paint(reference);
        paint(side);
        if (redrawHeader) {
            Draw_Shape(reference, ui, header.Get(), 0, {0, 16}, bounds);
            if (!Queue_Radar_Part(side, ui, header.Get(), 0, {0, 16}, true)) return false;
        }
        SurfaceWork work;
        surfaceWork = &work;
        const bool copied = Blit_Sidebar_Hud(visible, bounds, side, bounds);
        surfaceWork = nullptr;
        if (!copied || !sidebarCopy.pending || !sidebarCopy.pass || work.blit.calls ||
            work.visibleCopy.pixels != compared) {
            std::fprintf(stderr, "Credit panel %u y=%d tail=%02x%02x compared %zu, expected %u.\n",
                unsigned(part), y, penultimate, last, work.visibleCopy.pixels, compared);
            return false;
        }
        std::vector<SpriteRasterCommand> commands;
        std::vector<SpriteRasterRow> rows;
        std::vector<unsigned> bytes, tables;
        sidebarCopy.pass->Publish({0, 0}, commands, rows, bytes, tables);
        SpriteLockScope suppress(&visible);
        return Read(reference, expected) && Read(visible, base) &&
            Compare(device, context, raster, {w, h, base, {}, commands, rows, bytes, tables}, expected);
    };
    bool ok = frame(Panel::Credits, 0, 2, 0, 0, true, w*h) &&
        frame(Panel::Credits, 0, 2, 0, 0, false, 0) &&
        frame(Panel::Credits, 2, 2, 0x80, 0x01, false, 0) && // clipped/padding bits
        frame(Panel::Credits, 2, 2, 0x20, 0, false, w*48) &&
        frame(Panel::Credits, 0, 1, 0, 0, true, 0) &&
        frame(Panel::Credits, 0, 1, 0, 0, false, 0) &&
        frame(Panel::Credits, 0, 2, 0, 0x08, false, w*48) &&
        frame(Panel::Credits, 0, 2, 0, 0, true, 0) &&
        frame(Panel::Credits, 0, 3, 0, 0, false, w*48) && // taller overflow
        frame(Panel::Credits, 0, 2, 0, 0, true, 0) &&
        frame(Panel::Observer, 0, 2, 0, 0, false, w*48);
    glyph[0] = 9;
    glyph[1 + 15 * 3 + 1] = 0x80; // A custom digit with ink in its second byte.
    ok = ok && frame(Panel::Credits, 0, 2, 0, 0, true, 0) &&
        frame(Panel::Credits, 0, 2, 0, 0, false, w*48);
    Hide_Sidebar_Hud();
    const bool replay = ok && Read(visible, base) && base == expected && Read(side, base) && base == expected;
    batch.frameActive = false;
    Clear_Batch();
    VisibleSurface = SidebarSurface = nullptr;
    DepthBuffer = nullptr;
    AlphaBuffer = nullptr;
    if (replay) std::puts("PASS credits: blank tails compare 0, ink and non-credit glyphs retain 168x48 replay.");
    return replay;
}

bool Check_Sidebar_Base(ID3D11Device& device, ID3D11DeviceContext& context)
{
    constexpr int width = 800, height = 600, side = 168;
    const Rect bounds(0, 0, side, height), scene(0, 0, width - side, height);
    DSurface pixels(side, height), visible(width, height), world(scene.Width, height);
    ZBuffer depth(scene);
    ABuffer alpha(scene);
    if (!pixels.Fill(Sidebar) || !visible.Fill(World) || !world.Fill(World) ||
        !depth.Fill(0xffff) || !alpha.Fill(127)) return false;
    DepthBuffer = &depth;
    AlphaBuffer = &alpha;
    SidebarSurface = &pixels;
    VisibleSurface = &visible;
    CompositeSurface = &world;
    batch.frameActive = true;
    const Rect panel(4, 6, 29, 8);
    const auto paint = [&](unsigned short color) {
        SidebarPanelScope scope(SidebarPanelScope::Credits);
        return pixels.Fill_Rect(bounds, panel, color) && sidebarPips && sidebarPips->panels;
    };
    constexpr unsigned full = side * height;
    const Point2D a(1, 1), b(side - 1, height - 1);
    unsigned short first = Sidebar, last = Sidebar, art = 0x1234;
    std::vector<unsigned> expected(width * height);
    std::optional<Dx11SpriteRaster> raster(std::in_place);
    unsigned revision = 0;
    const auto frame = [&](int left, unsigned compared, bool reset = false, int changes = -1) {
        const Rect to(left, 0, side, height), play(left ? 0 : side, 0, scene.Width, height);
        SurfaceWork work;
        surfaceWork = &work;
        const bool copied = Blit_Sidebar_Hud(visible, to, pixels, bounds);
        surfaceWork = nullptr;
        if (!copied || !sidebarCopy.pending || work.blit.calls || work.visibleCopy.pixels != compared) {
            std::fprintf(stderr, "Sidebar x=%d compared %zu (expected %u), ordinary blit %zu.\n",
                left, work.visibleCopy.pixels, compared, work.blit.pixels);
            return false;
        }
        if (changes >= 0) {
            // Replace_Span records exactly the written spans for these
            // isolated edits, independently of the comparison counter.
            const auto& edits = published.changes.color;
            unsigned written = 0;
            if (!edits.patches || !edits.patches->SubmitSparse(edits, [&](ScenePlaneRect r) { written += r.Area(); }))
                written = edits.Area();
            if (written != unsigned(changes)) return false;
        }
        if (!Try_Queue_Fill(world, {38, 41, 1, 1}, 0xffe0)) return false;
        {
            SpriteCopyScope copy(&visible, play, &world, scene);
            if (!copy.Copy_Visible_Base()) return false;
            copy.Commit();
        }
        Clear_Batch();
        if (sidebarCopy.pending || published.commands.size() != 2) return false;
        std::fill(expected.begin(), expected.end(), 0xffff0000u | World);
        for (int y = 0; y < height; ++y) std::fill_n(expected.data() + y * width + left, side, 0xffff0000u | Sidebar);
        for (int y = panel.Y; y < panel.Y + panel.Height; ++y)
            std::fill_n(expected.data() + y * width + left + panel.X, panel.Width, 0xffff0000u | art);
        expected[41 * width + play.X + 38] = 0xffffffe0u;
        expected[a.Y * width + left + a.X] = 0xffff0000u | first;
        expected[b.Y * width + left + b.X] = 0xffff0000u | last;
        if (reset) {
            Release_Sprite_Device();
            raster.emplace();
        }
        published.changes.revision = ++revision;
        SpriteLockScope inspect(&visible);
        const auto* data = static_cast<const unsigned short*>(visible.Lock());
        if (!data) return false;
        const bool ok = data[panel.Y * width + left + panel.X] == Sidebar && Compare(device, context, *raster,
            {width, height, {}, {}, published.commands, published.rows, published.bytes, published.tables, {},
             {data, std::size_t(visible.Stride()), published.depth, published.alpha, published.changes}}, expected);
        visible.Unlock();
        published.changes = {0, revision};
        published.uploaded = true;
        return ok;
    };
    const auto run = [&]() {
        constexpr int right = width - side;
        if (!paint(art) || !frame(right, full) || !frame(right, 0, false, 0)) return false;
        art = 0x5678;
        if (!paint(art) || !frame(right, 0, true, 0)) return false;
        first = 0xf800;
        last = 0x001f;
        if (!pixels.Put_Pixel(a, first) || !pixels.Put_Pixel(b, last) || !frame(right, 2, false, 2)) return false;
        if (!pixels.Put_Pixel(a, first) || !frame(right, 1, false, 0)) return false;
        if (!visible.Put_Pixel({right + a.X, a.Y}, 0x5555) || !frame(right, 1)) return false;
        // Moving over the old world must preserve its published picture
        // until the new tactical copy replaces the other side.
        if (!Blit_Sidebar_Hud(visible, bounds, pixels, bounds) ||
            visible.Get_Pixel(panel.Top_Left()) != art ||
            visible.Get_Pixel({right + panel.X, panel.Y}) != art) return false;
        if (!pixels.Fill_Rect(bounds, panel, Sidebar) || !paint(art) || !frame(0, full) || !frame(0, 0)) return false;
        // Revoke the old placement even if destruction cannot lock the
        // published scene. A replacement may reuse the same address.
        const auto blocked = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        if (!blocked) return false;
        const auto previous = std::exchange(DAT_00B78168, blocked);
        Forget_Sprite_Surface(&visible);
        DAT_00B78168 = previous;
        CloseHandle(blocked);
        if (published.surface.load() || !frame(0, full)) return false;
        if (visible.Get_Pixel(panel.Top_Left()) != art || sidebarCopy.pass || !frame(0, full)) return false;
        // A raw source pointer remains writable even after a subsequent
        // successful copy. Verify real backing writes outside the HUD art.
        auto* escaped = static_cast<unsigned short*>(pixels.Lock(a));
        if (!escaped || !pixels.Unlock() || !pixels.Fill_Rect(bounds, panel, Sidebar) ||
            !paint(art) || !frame(0, full)) return false;
        *escaped = first = 0x4567;
        if (!frame(0, full) || visible.Get_Pixel(a) != first) return false;
        Hide_Sidebar_Hud();
        if (pixels.Get_Pixel(panel.Top_Left()) != art || visible.Get_Pixel(panel.Top_Left()) != art) return false;
        return true;
    };
    const bool ok = run();
    Hide_Sidebar_Hud();
    batch.frameActive = false;
    Clear_Batch();
    VisibleSurface = SidebarSurface = CompositeSurface = nullptr;
    DepthBuffer = nullptr;
    AlphaBuffer = nullptr;
    if (ok) std::puts("PASS 168x600 sidebar base: clean 0, two corners 2, visible edit 1, move, reset and replay.");
    return ok;
}

bool Run(ID3D11Device& device, ID3D11DeviceContext& context, const char* mix)
{
    ColorSetup::Set_RGB565();
    if (!Check_Sidebar_Base(device, context)) return false;
    std::unique_ptr<DSurface> sidebar(DSurface::Create_Memory_Surface(SideWidth, Height));
    std::unique_ptr<DSurface> visible(DSurface::Create_Memory_Surface(Width, Height));
    if (!sidebar || !visible) return false;
    PaletteClass uiPalette(RGBClass(0, 0, 0));
    uiPalette[1] = RGBClass(248, 32, 120);
    uiPalette[2] = RGBClass(0, 250, 40);
    uiPalette[3] = RGBClass(144, 88, 255);
    PaletteClass clockPalette(uiPalette);
    clockPalette[1] = RGBClass(240, 255, 128);
    ConvertClass ui(uiPalette, uiPalette, *sidebar);
    ConvertClass clocks(clockPalette, clockPalette, *sidebar);
    Dx11SpriteRaster raster;

    if (!Check_Credit_Glyphs(device, context, raster, uiPalette) ||
        !Check_Radar_Map(device, context, raster, 269, 233, 0) ||
        !Check_Radar_Map(device, context, raster, 82, 47, 96)) return false;

    for (const int copyX : {0, Width - SideWidth}) {
        Shape raw(false), rle(true);
        Packet packet;
        SidebarHudPass retained;
        Pixels base{}, expected{};
        if (!sidebar->Fill(Sidebar) || !Copy_Side(*visible, *sidebar, copyX) || !Read(*visible, base)) return false;

        const auto layer = [&](const Shape& shape, ConvertClass& convert, unsigned palette,
            Point2D at, const Rect& clip, ShapeFlags_Type flags) {
            const auto draw = Describe_Hud_Shape(*sidebar, convert, shape.Get(), 0, at, clip, flags);
            if (!draw || !packet.Add(*draw, copyX, palette) || !retained.Append(*draw, false)) return false;
            Draw_Shape(*sidebar, convert, shape.Get(), 0, at, clip, flags);
            return true;
        };
        const auto bounds = sidebar->Get_Rect();
        const Rect clippedWindow(3, 4, 7, 4);
        if (!layer(raw, ui, 256, {0, 1}, bounds, SHAPE_NORMAL) ||
            !layer(rle, ui, 256, {-2, -2}, clippedWindow, SHAPE_WIN_REL) ||
            !layer(rle, ui, 256, {0, 3}, bounds, SHAPE_DARKEN) ||
            !layer(rle, clocks, 512, {0, 2}, bounds, SHAPE_TRANSLUCENT50) ||
            !layer(raw, ui, 256, {-2, -1}, clippedWindow, SHAPE_DARKEN) ||
            !layer(raw, ui, 256, {0, 1}, bounds, SHAPE_TRANSLUCENT50) ||
            !layer(raw, ui, 256, {9, 12}, bounds, SHAPE_CENTER)) return false;

        if (Describe_Hud_Shape(*sidebar, ui, rle.Get(), 0, {0, 1}, bounds, SHAPE_ALPHA) ||
            Describe_Hud_Shape(*sidebar, ui, rle.Get(), 1, {0, 1}, bounds, SHAPE_NORMAL) ||
            Describe_Hud_Shape(*sidebar, ui, rle.Get(), 0, {0, Height}, bounds, SHAPE_NORMAL)) return false;

        raw.data.fill(0);
        rle.data.fill(0);
        Pixels alpha{};
        for (unsigned i = 0; i < alpha.size(); ++i) alpha[i] = i & 255;
        const SpriteRasterInput input{Width, Height, base, alpha, packet.commands, packet.rows,
            packet.bytes, packet.tables};
        if (!Copy_Side(*visible, *sidebar, copyX) || !Read(*visible, expected) || expected == base ||
            !Compare(device, context, raster, input, expected)) return false;

        // Replay the owned snapshot after the source SHPs have been cleared.
        // Check both sidebar placements, clipped RLE, raw holes and blends.
        Pixels replayed{};
        if (!sidebar->Fill(Sidebar) || !Copy_Side(*visible, *sidebar, copyX) ||
            !Replay_Sidebar_Hud(retained, *visible, {copyX, 0}) ||
            !Read(*visible, replayed) || replayed != expected) {
            std::fprintf(stderr, "Sidebar palette replay mismatch at x=%d.\n", copyX);
            return false;
        }
        if (!Check_Publication(device, context, raster, ui, *sidebar, *visible, copyX) ||
            !Check_Publication(device, context, raster, ui, *sidebar, *visible, copyX, true)) return false;
    }
    ButtonShape buttons;
    const auto* art = reinterpret_cast<const ShapeSet*>(&buttons.header);
    return Check_Range_Rays(device, context, raster) && Check_Overlay_Text(device, context, raster) &&
        Check_Input_Buttons(device, context, raster, uiPalette) &&
        Check_Commands(device, context, raster, uiPalette, art, art) &&
        (!mix || (Check_Mix_Commands(device, context, raster, mix) &&
            Check_Radar_Panels(device, context, raster, mix)));
}
} // namespace

int main(int argc, char** argv)
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    if ((argc != 2 && argc != 3) || (std::strcmp(argv[1], "warp") && std::strcmp(argv[1], "hardware"))) return 2;
    auto** cells = new CellClass*[512 * 512]{};
    Map.Array.Resize(512 * 512, cells);
    const bool warp = std::strcmp(argv[1], "warp") == 0;
    SetEnvironmentVariableA("YR_X64_GPU_SPRITES", "1");
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> context;
    if (FAILED(D3D11CreateDevice(nullptr, warp ? D3D_DRIVER_TYPE_WARP : D3D_DRIVER_TYPE_HARDWARE,
            nullptr, 0, nullptr, 0, D3D11_SDK_VERSION, device.GetAddressOf(), nullptr, context.GetAddressOf())) ||
        device->GetFeatureLevel() < D3D_FEATURE_LEVEL_11_0) return warp ? 1 : 77;
    if (!Run(*device.Get(), *context.Get(), argc == 3 ? argv[2] : nullptr)) {
        std::fprintf(stderr, "Sidebar HUD comparison failed on %s.\n", argv[1]);
        return 1;
    }
    std::printf("PASS %s HUD SHP, buttons, radar gradients and view: RGB565 and depth, layering, movement, retained and partial copies, hide and side change.\n", argv[1]);
    return 0;
}
