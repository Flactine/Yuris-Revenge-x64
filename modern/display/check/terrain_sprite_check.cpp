// SPDX-License-Identifier: GPL-3.0-or-later
// Run check_battlefield_anim.ps1 -Fixture terrain_sprite_check with an x64 Release build.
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
#include "lightcon.h"
#include "msanim.h"
#include "rules.h"
#include "tactical.h"
#include "terrain.h"
#include "unit.h"
#include "scenario.h"
#include "game/ecs/ground_roles.h"

#include "abuffer.h"
#include "zbuffer.h"
#include "_surface.h"
#include "game/gpu_sprite_test.h"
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
struct Tree {
    SHPFile file{};
    SHPFrame shadow{};
    std::array<std::array<unsigned char, 8>, 3> rows;
    TerrainTypeClass type{"TREE"};
    TerrainClass object;

    Tree()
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
        type.ImageData = &file;
        object.Class = &type;
        object.PositionCoord = Coord(0, 0, 0);
        object.Height = 0;
        object.IsActive = object.IsDown = true;
        object.IsInLimbo = false;
        object.Strength = 10;
    }

    ~Tree() { type.ImageData = nullptr; }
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

bool Draw(Tactical& tactical, bool animated, bool capture, bool clipped)
{
    Clear_Batch();
    published.commands.clear();
    TileSurface->Fill_Rect(SceneRect, Background);
    DepthBuffer->Fill(0xffff);
    AlphaBuffer->Fill(127);
    DepthBuffer->Set(DepthBuffer->Get_Buffer_Offset({15, 10}), 1, 1);
    AlphaBuffer->Set(AlphaBuffer->Get_Buffer_Offset({16, 10}), 1, 255);

    // Open only the frame gate for an off-screen fixture, retaining both real tactical passes.
    batch.frameActive = capture;
    LogicalSurface = TileSurface;
    // A second, disjoint clip exercises the reverse batched walk as well.
    tactical.Render_Terrain(Rect(15, 0, Width - 15, Height), clipped ? Rect(0, 0, 1, 1) : RECT_NONE, !clipped);
    if (batch.pending.size() != (capture && !animated ? 2u : 0u)) {
        std::fprintf(stderr, "Static pass queued %zu draws.\n", batch.pending.size());
        return false;
    }
    LogicalSurface = CompositeSurface;
    if (!Copy(LogicalSurface, TileSurface)) return false;
    tactical.Draw_Objects(true);
    if (!capture) return batch.pending.empty();
    if (batch.pending.size() != 2 || !Copy(VisibleSurface, LogicalSurface) || published.commands.size() != 2) {
        std::fprintf(stderr, "Expected a body and shadow after layer copy, pending=%zu published=%zu.\n",
            batch.pending.size(), published.commands.size());
        return false;
    }
    const auto& body = published.commands[0];
    const auto& shadow = published.commands[1];
    if (body.mode != SceneRasterMode::LitSprite || shadow.mode != SceneRasterMode::ShadowSprite ||
        body.depthWrite != !animated || shadow.depthWrite != !animated ||
        published.foreground != (animated ? 2u : 0u) || (clipped && body.x != 15)) {
        std::fprintf(stderr, "Unexpected layer, order, depth write or clip origin.\n");
        return false;
    }
    return true;
}
} // namespace

int main(int argc, char** argv)
{
    if (argc != 2 || (std::strcmp(argv[1], "warp") && std::strcmp(argv[1], "hardware"))) return 2;
    const bool warp = !std::strcmp(argv[1], "warp");
    SetEnvironmentVariableA("YR_X64_GPU_SPRITES", "1");
    SetEnvironmentVariableA("YR_X64_ECS_WORKERS", "0");
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> context;
    if (FAILED(D3D11CreateDevice(nullptr, warp ? D3D_DRIVER_TYPE_WARP : D3D_DRIVER_TYPE_HARDWARE, nullptr, 0,
            nullptr, 0, D3D11_SDK_VERSION, device.GetAddressOf(), nullptr, context.GetAddressOf()))
        || device->GetFeatureLevel() < D3D_FEATURE_LEVEL_11_0) return warp ? 1 : 77;

    // The off-screen unit uses the live scenario RNG during construction.
    static ScenarioClass scenario;
    Scen = &scenario;
    Map.MapClass::One_Time();
    ColorSetup::Set_RGB565();
    RulesClass rules;
    Rule = &rules;
    Tactical tactical;
    TacticalRect = TacticalDimensions = SceneRect;
    tactical.TacPixelX = -16;
    tactical.TacPixelY = -10;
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
    Tree tree;
    auto& cell = Map[tree.object.Get_Cell()];
    cell.Drawer = &drawer;
    cell.TileBrightness = 1000;
    DrawShapeShadows = true;
    auto& layer = DisplayClass::Layer[LAYER_GROUND];
    UnitClass distant;
    distant.PositionCoord = Coord(30000, 30000, 0);
    distant.Layer = LAYER_GROUND;
    for (int i = 0; i < 129; ++i)
        if (!layer.Submit(i == 64 ? static_cast<ObjectClass*>(&tree.object) : &distant, false)) return 1;

    const auto check = [&](bool animated, bool clipped) {
        tree.type.IsAnimated = animated;
        Pixels cpu{}, replay{};
        if (!Draw(tactical, animated, false, clipped) || !Read_Composite(cpu)) return false;
        const auto& roles = YR::ECS::groundRoles;
        if (!roles || roles->Terrain(layer.Count() - 1) != 64 || roles->Terrain(63) != -1 ||
            roles->Building(0) != layer.Count()) {
            std::fprintf(stderr, "Wrong live terrain role in a mixed layer.\n");
            return false;
        }
        if (cpu[10 * Width + 15] != (1u << 16 | Background) ||
            (cpu[10 * Width + 16] & 0xffff) == Background || (cpu[10 * Width + 20] & 0xffff) == Background) {
            std::fprintf(stderr, "Expected occlusion, a lit body and a shadow on the software path.\n");
            return false;
        }
        if (!Draw(tactical, animated, true, clipped) || !Compare_GPU(*device.Get(), *context.Get(), cpu)) return false;
        // A later unsupported draw can request the CPU surface and force replay of the queued sprites.
        if (!Read_Composite(replay) || !batch.pending.empty() || replay != cpu) {
            std::fprintf(stderr, "Composite lock failed to replay the queued terrain in order.\n");
            return false;
        }
        return true;
    };
    const bool ok = check(false, false) && check(true, false) && check(false, true);
    batch.frameActive = false;
    Clear_Batch();
    published.commands.clear();
    layer.Clear();
    distant.Layer = LAYER_NONE;
    YR::ECS::ClearGroundRoles();
    cell.Drawer = nullptr;
    LogicalSurface = TileSurface = VisibleSurface = CompositeSurface = nullptr;
    DepthBuffer = nullptr;
    AlphaBuffer = nullptr;
    if (!ok) return 1;
    std::printf("PASS: static, animated and clipped terrain SHP bodies and shadows match CPU RGB565/Z on %s.\n", argv[1]);
    return 0;
}
