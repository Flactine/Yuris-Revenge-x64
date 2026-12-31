// SPDX-License-Identifier: GPL-3.0-or-later
// Run check_battlefield_anim.ps1 -Fixture overlay_sprite_check with an x64 Release build.
#define INCLUDE_COM
#include "always.h"
#include "geometry.h"
#include "_convert.h"
#include "_map.h"
#include "_rect.h"
#include "_rules.h"
#include "_tactica.h"
#include "cell.h"
#include "display.h"
#include "dsurface.h"
#include "globals.h"
#include "isotype.h"
#include "lightcon.h"
#include "msanim.h"
#include "rules.h"
#include "tactical.h"
#include "overtype.h"

#include "abuffer.h"
#include "zbuffer.h"
#include "_surface.h"
#include "game/gpu_sprite_test.h"
#include "game/terrain_camera.h"
#include <d3d11.h>
#include <wrl/client.h>
#include <array>
#include <cstdio>
#include <cstring>
#include <memory>

extern Rect TacticalDimensions;

namespace {
using namespace YR::Display;
using Microsoft::WRL::ComPtr;

constexpr int Width = 32, Height = 24;
constexpr unsigned short Background = 0x39e7;
const Rect SceneRect(0, 0, Width, Height);
using Pixels = std::array<unsigned, Width * Height>;

struct ColorSetup : DSurface {
    static void Set_RGB565()
    {
        RedRight = 11;
        RedLeft = 3;
        GreenRight = 5;
        GreenLeft = 2;
        BlueRight = 0;
        BlueLeft = 3;
        PrimaryColorMode = COLORMODE_565;
        HalfbrightMask = 0x7bef;
        QuarterbrightMask = 0x39e7;
        EighthbrightMask = 0x18e3;
    }
};

// The two SHP frames share the RLE rows. Offset the shadow so it only partly overlaps the body.
struct OverlayShape {
    SHPFile file{};
    SHPFrame shadow{};
    std::array<std::array<unsigned char, 8>, 3> rows;

    unsigned char raw[3][6]{{1,0,0,1,1,1},{1,0,0,1,1,1},{1,0,0,1,1,1}};

    OverlayShape()
    {
        file.Width = 9;
        file.Height = 3;
        file.Count = 2;
        auto& body = file.Frames[0];
        body.Width = 6;
        body.Height = file.Height;
        body.Flags = 3;
        body.Offset = static_cast<int>(reinterpret_cast<const char*>(rows.data()) -
            reinterpret_cast<const char*>(&file));
        rows.fill({8, 0, 1, 0, 2, 1, 1, 1});
        shadow = body;
        shadow.Left = 3;
    }
};

bool Copy(Surface* dest, Surface* source)
{
    SpriteCopyScope copy(dest, SceneRect, source, SceneRect);
    if (!dest->Blit_From(SceneRect, *source, SceneRect)) return false;
    copy.Commit();
    return true;
}

bool Compare_GPU(ID3D11Device& device, ID3D11DeviceContext& context, const Pixels& cpu)
{
    Dx11SpriteRaster raster;
    SpriteLockScope lock(VisibleSurface);
    const auto* pixels = VisibleSurface->Lock();
    if (!pixels) return false;
    const SpriteRasterInput input{Width, Height, {}, {}, published.commands,
        published.rows, published.bytes, published.tables, {},
        {pixels, static_cast<std::size_t>(VisibleSurface->Stride()), published.depth, published.alpha}};
    auto* scene = raster.Render(device, context, input);
    VisibleSurface->Unlock();
    if (!scene) return false;
    // Read back only this off-screen fixture's output to compare all RGB565 and Z values.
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
    const bool equal = !std::memcmp(cpu.data(), mapped.pData, sizeof(cpu));
    context.Unmap(staging.Get(), 0);
    if (!equal) std::fprintf(stderr, "GPU RGB565/Z differs from the software draw.\n");
    return equal;
}

bool Read_Composite(Pixels& frame)
{
    const auto* pixels = static_cast<const unsigned short*>(CompositeSurface->Lock());
    if (!pixels) return false;
    for (int y = 0; y < Height; ++y) {
        for (int x = 0; x < Width; ++x) {
            const auto z = *reinterpret_cast<const unsigned short*>(DepthBuffer->Get_Buffer_Offset({x, y}));
            frame[y * Width + x] = (static_cast<unsigned>(z) << 16) | pixels[y * (CompositeSurface->Stride() / 2) + x];
        }
    }
    CompositeSurface->Unlock();
    return true;
}

enum class Pass { Full, Dirty, Pan };
enum class LayerToCheck { Overlay, CliffShadow };

bool Run(ID3D11Device& device, ID3D11DeviceContext& context, Tactical& tactical, Pass pass, LayerToCheck layer)
{
    const bool cliff = layer == LayerToCheck::CliffShadow;
    const bool dirty = pass == Pass::Dirty;
    const bool pan = pass == Pass::Pan;
    const int bodyX = pan ? 0 : dirty ? 14 : 12;
    const int bodyY = dirty ? 10 : 9;
    const Rect strip = pan ? Rect(0, 0, 7, Height) : RECT_NONE;
    // A full pass supersedes dirty clips. Submitting them twice produces
    // additional body/shadow commands even when the final Z test hides it.
    if ((dirty || (!cliff && pass == Pass::Full)) &&
        !Tactical::DirtyAreas.Add(DirtyAreaStruct(Rect(14, 10, 6, 2), false))) return false;
    if (pan) {
        tactical.TacPixelX += 14;
        DepthBuffer->Pan(-14, 0, 0xffff);
        AlphaBuffer->Pan(-14, 0, 127);
    }

    Pixels cpu{};
    for (int attempt = 0; attempt < 3; ++attempt) {
        Clear_Batch();
        published.commands.clear();
        TileSurface->Fill_Rect(SceneRect, Background);
        DepthBuffer->Fill(0xffff);
        AlphaBuffer->Fill(127);
        AlphaBuffer->Set(AlphaBuffer->Get_Buffer_Offset({16, 10}), 1, 255);
        LogicalSurface = TileSurface;
        batch.frameActive = attempt != 0;
        const auto render = [&] {
            if (cliff) tactical.Render_Tile_Shadows(strip, RECT_NONE, pass == Pass::Full);
            else tactical.Render_Overlays(strip, RECT_NONE, pass == Pass::Full);
        };
        render();
        // A second redraw with no intervening Z clear must not darken the shadow twice.
        if (pass == Pass::Full) render();
        const auto draws = (pass == Pass::Full ? 2u : 1u) * (cliff ? 1u : 2u);
        if (batch.pending.size() != (attempt ? draws : 0u)) {
            std::fprintf(stderr, "%s pass %d queued %zu draws on attempt %d.\n",
                cliff ? "Cliff" : "Overlay", static_cast<int>(pass), batch.pending.size(), attempt);
            return false;
        }
        if (attempt) {
            const auto& body = batch.pending[0].command;
            const auto& shadow = batch.pending[cliff ? 0 : 1].command;
            if ((!cliff && body.mode != SceneRasterMode::LitSprite) || shadow.mode != SceneRasterMode::ShadowSprite ||
                !body.depthWrite || !shadow.depthWrite || body.x != bodyX || body.y != bodyY ||
                (pass != Pass::Full && batch.rows[body.firstRow].leadSkip != 2)) {
                std::fprintf(stderr, "Unexpected overlay command order, depth or clipping at (%d,%d).\n", body.x, body.y);
                return false;
            }
        }
        LogicalSurface = CompositeSurface;
        if (!Copy(LogicalSurface, TileSurface)) return false;
        if (attempt == 1) {
            if (!Copy(VisibleSurface, LogicalSurface) || published.commands.size() != draws ||
                published.foreground != 0 || !Compare_GPU(device, context, cpu)) return false;
            continue;
        }
        Pixels frame{};
        if (!Read_Composite(frame)) return false; // Lock forces replay on the last attempt.
        if (attempt == 0) cpu = frame;
        else if (cpu != frame) return false;
    }
    Tactical::DirtyAreas.Clear();
    const int row = 10 * Width;
    const int overlap = row + (pan ? 1 : 15);
    const unsigned shaded = (Background >> 1) & 0x7bef;
    const int shadePixel = cliff ? overlap : overlap + 3;
    if ((cpu[overlap] & 0xffffu) == Background || (cpu[overlap] >> 16) == 0xffffu ||
        (cpu[shadePixel] & 0xffffu) != shaded || (cpu[shadePixel] >> 16) == 0xffffu) {
        std::fprintf(stderr, "Expected color and shadow coverage at %08X, %08X.\n", cpu[overlap], cpu[shadePixel]);
        return false;
    }
    if (dirty && ((cpu[row + 12] & 0xffffu) != Background || (cpu[9 * Width + 15] & 0xffffu) != Background))
        return false;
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
    if (FAILED(D3D11CreateDevice(nullptr, warp ? D3D_DRIVER_TYPE_WARP : D3D_DRIVER_TYPE_HARDWARE, nullptr, 0,
            nullptr, 0, D3D11_SDK_VERSION, device.GetAddressOf(), nullptr, context.GetAddressOf()))
        || device->GetFeatureLevel() < D3D_FEATURE_LEVEL_11_0) return warp ? 1 : 77;

    Map.MapClass::One_Time();
    ColorSetup::Set_RGB565();
    RulesClass rules;
    Rule = &rules;
    Tactical tactical;
    TacticalRect = TacticalDimensions = SceneRect;
    std::unique_ptr<DSurface> tile(DSurface::Create_Memory_Surface(Width, Height));
    std::unique_ptr<DSurface> composite(DSurface::Create_Memory_Surface(Width, Height));
    std::unique_ptr<DSurface> visible(DSurface::Create_Memory_Surface(Width, Height));
    if (!tile || !composite || !visible) return 1;
    TileSurface = tile.get();
    CompositeSurface = composite.get();
    VisibleSurface = visible.get();
    ZBuffer depth(SceneRect);
    ABuffer alpha(SceneRect);
    DepthBuffer = &depth;
    AlphaBuffer = &alpha;
    PaletteClass palette(RGBClass(0, 0, 0));
    palette[1] = RGBClass(220, 70, 30);
    LightConvertClass drawer(palette, palette, *tile);
    OverlayShape shape;
    OverlayTypeClass overlay("COVER");
    overlay.ImageData = &shape.file;
    CellClass cell;
    const Cell location(8, 8);
    const int slot = location.X + location.Y * MAP_CELL_H;
    Map.PlayRect = Rect(0, 0, 8, 8);
    Map.Array[slot] = &cell;
    cell.Set_CellID(location);
    cell.Overlay = overlay.HeapID;
    cell.OverlayData = 0;
    cell.Drawer = &drawer;
    cell.TileBrightness = 1000;
    const Rect rect = cell.Overlay_Render_Rect();
    tactical.TacPixelX = rect.X - 12;
    tactical.TacPixelY = rect.Y - 9;

    // A single whole-cell vertex serves both body and shadow. Changing
    // terrain height and the deck flag cannot reuse the preceding bounds.
    const auto site = TerrainSample::At(tactical, location,
        YR::ECS::TerrainBand::Point::From(location.X, location.Y));
    const auto* whole = site.Bounds(tactical, cell);
    if (!whole) return 1;
    const auto oldDeck = cell.IsBridgeDeck;
    const auto oldHeight = cell.Height;
    for (bool deck : {false, true}) {
        cell.IsBridgeDeck = deck;
        cell.Height = deck ? 2 : 0;
        if (cell.Overlay_Render_Rect_At(whole) != cell.Overlay_Render_Rect() ||
            cell.Overlay_Shadow_Render_Rect_At(whole) != cell.Overlay_Shadow_Render_Rect()) return 1;
    }
    cell.IsBridgeDeck = oldDeck;
    cell.Height = oldHeight;

    const auto check = [&](LayerToCheck layer) {
        return Run(*device.Get(), *context.Get(), tactical, Pass::Full, layer)
            && Run(*device.Get(), *context.Get(), tactical, Pass::Dirty, layer)
            && Run(*device.Get(), *context.Get(), tactical, Pass::Pan, layer);
    };
    const bool compressed = check(LayerToCheck::Overlay);
    // A raw shadow must remain queued with the RLE body, including when
    // clipped. Test without clearing Z between equal-depth redraws.
    const auto original = shape.shadow;
    shape.shadow.Flags = 0;
    shape.shadow.Offset = static_cast<int>(reinterpret_cast<const char*>(shape.raw) -
        reinterpret_cast<const char*>(&shape.file));
    tactical.TacPixelX = rect.X - 12;
    const bool overlays = compressed && check(LayerToCheck::Overlay);
    shape.shadow = original;

    // Register only the clear tile and the cliff under test. Art index 20 casts frame 1 at (30, 30).
    IsometricTileTypeClass clear(ISOTILE_CLEAR, 0, 0, "CLEAR");
    IsometricTileTypeClass cliff(static_cast<IsometricTileType>(20), 0, 0, "CLIFF");
    IsometricTileTypeClass::ClearTile = static_cast<IsometricTileType>(IsometricTileTypes.ID(&clear));
    IsometricTileTypeClass::ShadowCasterTiles[0] = ISOTILE_CLEAR;
    IsometricTileTypeClass::CellShadowShapes = &shape.file;
    cliff.IsShadowCaster = true;
    cell.ITType = static_cast<IsometricTileType>(IsometricTileTypes.ID(&cliff));
    cell.SubTile = 0;
    cell.Height = 4;
    TileDrawers.Add(&drawer);
    // Match the overlay's projected bounds to exercise the same dirty rectangle and pan strip.
    tactical.TacPixelX = rect.X - 12 + 30;
    tactical.TacPixelY = rect.Y - 9 - 30;
    const bool ok = overlays && check(LayerToCheck::CliffShadow);
    TileDrawers.Delete(&drawer);
    IsometricTileTypeClass::CellShadowShapes = nullptr;
    batch.frameActive = false;
    Clear_Batch();
    published.commands.clear();
    Tactical::DirtyAreas.Clear();
    Map.Array[slot] = nullptr;
    cell.Drawer = nullptr;
    overlay.ImageData = nullptr;
    LogicalSurface = TileSurface = VisibleSurface = CompositeSurface = nullptr;
    DepthBuffer = nullptr;
    AlphaBuffer = nullptr;
    if (!ok) return 1;
    std::printf("PASS: Overlays and cliff shadows, equal Z, dirty clipping, scrolling and replay match CPU RGB565/Z on %s.\n", argv[1]);
    return 0;
}
