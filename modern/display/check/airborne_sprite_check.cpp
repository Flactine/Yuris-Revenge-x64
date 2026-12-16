// SPDX-License-Identifier: GPL-3.0-or-later
// Off-screen Tactical SHP test. Only the renderer runs, with synthetic RLE pixels.
#define INCLUDE_COM
#include "always.h"
#include "geometry.h"
#include "_convert.h"
#include "_map.h"
#include "_rect.h"
#include "_rules.h"
#include "_tactica.h"
#include "bullet.h"
#include "bullettype.h"
#include "convert.h"
#include "display.h"
#include "dsurface.h"
#include "globals.h"
#include "msanim.h"
#include "rules.h"
#include "scenario.h"
#include "tactical.h"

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

struct Shape {
    SHPFile file{};
    std::array<std::array<unsigned char, 8>, 3> rows;

    Shape()
    {
        file.Count = 1;
        auto& frame = file.Frames[0];
        frame.Width = file.Width = 6;
        frame.Height = file.Height = 3;
        frame.Flags = 3;
        frame.Offset = static_cast<int>(reinterpret_cast<const char*>(rows.data()) -
            reinterpret_cast<const char*>(&file));
        rows.fill({8, 0, 1, 0, 2, 1, 1, 1});
    }
};

bool Compare_GPU(ID3D11Device& device, ID3D11DeviceContext& context, Dx11SpriteRaster& raster,
    const Pixels& expected)
{
    SpriteCopyScope copy(VisibleSurface, SceneRect, LogicalSurface, SceneRect);
    if (!VisibleSurface->Blit_From(SceneRect, *LogicalSurface, SceneRect)) return false;
    copy.Commit();
    SpriteLockScope lock(VisibleSurface);
    const auto* pixels = VisibleSurface->Lock();
    if (!pixels) return false;
    const SpriteRasterInput input{Width, Height, {}, {}, published.commands,
        published.rows, published.bytes, published.tables, {},
        {pixels, static_cast<std::size_t>(VisibleSurface->Stride()), published.depth, published.alpha}};
    auto* view = raster.Render(device, context, input);
    VisibleSurface->Unlock();
    if (!view) return false;

    // Test-only readback, including all untouched RGB565 pixels and depth values.
    ComPtr<ID3D11Resource> resource;
    view->GetResource(resource.GetAddressOf());
    ComPtr<ID3D11Buffer> buffer, staging;
    if (FAILED(resource.As(&buffer))) return false;
    D3D11_BUFFER_DESC desc{};
    buffer->GetDesc(&desc);
    if (desc.ByteWidth < sizeof(expected)) return false;
    desc.Usage = D3D11_USAGE_STAGING;
    desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    desc.BindFlags = desc.MiscFlags = desc.StructureByteStride = 0;
    if (FAILED(device.CreateBuffer(&desc, nullptr, staging.GetAddressOf()))) return false;
    context.CopyResource(staging.Get(), buffer.Get());
    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (FAILED(context.Map(staging.Get(), 0, D3D11_MAP_READ, 0, &mapped))) return false;
    const bool equal = std::memcmp(expected.data(), mapped.pData, sizeof(expected)) == 0;
    context.Unmap(staging.Get(), 0);
    return equal;
}

bool Run(ID3D11Device& device, ID3D11DeviceContext& context, Tactical& tactical, BulletClass& sprite)
{
    Dx11SpriteRaster raster;
    const auto center = tactical.Coord_To_Pixel_Absolute(sprite.PositionCoord);
    tactical.TacPixelY = center.Y - 10;
    tactical.TacPixelX = center.X - 16;

    auto draw = [&](std::size_t count, Pixels& cpu, bool clipped = false) {
        auto& layer = DisplayClass::Layer[sprite.In_Which_Layer()];
        if (!layer.Submit(&sprite, false)) return false;
        for (int pass = 0; pass < 3; ++pass) {
            Clear_Batch();
            published.commands.clear();
            LogicalSurface->Fill_Rect(SceneRect, 0x7bef);
            for (int y = 0; y < Height; ++y) {
                for (int x = 0; x < Width; ++x) {
                    const auto z = x % 4 == 0 ? DepthBuffer->Get_Scroll_Delta(y) - 100 : 0xffff;
                    DepthBuffer->Set(DepthBuffer->Get_Buffer_Offset({x, y}), 1, static_cast<unsigned short>(z));
                    AlphaBuffer->Set(AlphaBuffer->Get_Buffer_Offset({x, y}), 1, x % 2 ? 127 : 255);
                }
            }
            batch.frameActive = pass != 0;
            tactical.Draw_Objects(true);
            if (batch.pending.size() != (pass ? count : 0)) {
                std::fprintf(stderr, "Expected %zu queued draws, got %zu on pass %d.\n", count, batch.pending.size(), pass);
                return false;
            }
            if (pass && count) {
                const auto& body = batch.pending.back().command;
                if (body.mode != SceneRasterMode::LitSprite || body.depthWrite ||
                    (clipped && (body.x != 0 || batch.rows[body.firstRow].leadSkip != 2))) return false;
                if (count == 2) {
                    const auto& shadow = batch.pending.front().command;
                    if (shadow.mode != SceneRasterMode::ShadowSprite || shadow.depthWrite || shadow.y <= body.y) return false;
                }
                if (pass == 1) {
                    if (!Compare_GPU(device, context, raster, cpu)) return false;
                    continue;
                }
                Flush_Sprite_Batch();
            }
            Pixels result{};
            const auto* pixels = static_cast<const unsigned short*>(LogicalSurface->Lock());
            if (!pixels) return false;
            for (int y = 0; y < Height; ++y) {
                for (int x = 0; x < Width; ++x) {
                    const auto z = *reinterpret_cast<const unsigned short*>(DepthBuffer->Get_Buffer_Offset({x, y}));
                    result[y * Width + x] = (static_cast<unsigned>(z) << 16) | pixels[y * (LogicalSurface->Stride() / 2) + x];
                }
            }
            LogicalSurface->Unlock();
            if (!pass) cpu = result;
            else if (result != cpu) return false;
        }
        layer.Clear();
        return true;
    };

    Pixels hidden{}, body{}, shadow{}, alternate{}, clipped{}, surface{};
    sprite.Class->IsInvisible = true;
    if (!draw(0, hidden)) return false;
    sprite.Class->IsInvisible = false;
    sprite.Class->IsShadow = false;
    if (sprite.In_Which_Layer() != LAYER_AIR || !draw(1, body) || body == hidden) return false;
    // The first row starts at x=13. Two transparent pixels precede an opaque index behind nearer Z.
    constexpr int row = 9 * Width;
    if (body[row + 13] == hidden[row + 13] || body[row + 14] != hidden[row + 14] ||
        body[row + 16] != hidden[row + 16] || body[row + 17] == hidden[row + 17]) {
        std::fprintf(stderr, "SHP transparent run or depth rejection did not affect the reference pixels.\n");
        return false;
    }
    sprite.Class->IsShadow = true;
    if (!draw(2, shadow) || shadow == body) return false;
    sprite.Class->IsAnimPalette = true;
    if (!draw(2, alternate) || alternate == shadow) return false;
    tactical.TacPixelX = center.X - 1;
    if (!draw(2, clipped, true) || clipped == hidden) return false;
    tactical.TacPixelX = center.X - 16;
    sprite.Class->Flat = true;
    sprite.HeightAGL = 0;
    return sprite.In_Which_Layer() == LAYER_SURFACE && draw(1, surface) && surface != hidden;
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

    RulesClass rules;
    Rule = &rules;
    static ScenarioClass scenario;
    Scen = &scenario;
    Map.MapClass::One_Time();
    ColorSetup::Set_RGB565();
    Tactical tactical;
    TacticalRect = TacticalDimensions = SceneRect;
    std::unique_ptr<DSurface> target(DSurface::Create_Memory_Surface(Width, Height));
    std::unique_ptr<DSurface> visible(DSurface::Create_Memory_Surface(Width, Height));
    if (!target || !visible) return 1;
    LogicalSurface = target.get();
    VisibleSurface = visible.get();
    ZBuffer depth(SceneRect);
    ABuffer alpha(SceneRect);
    DepthBuffer = &depth;
    AlphaBuffer = &alpha;
    PaletteClass palette(RGBClass(0, 0, 0));
    palette[1] = RGBClass(220, 70, 30);
    ConvertClass normal(palette, palette, *target, 5, false);
    palette[1] = RGBClass(20, 190, 110);
    ConvertClass alternate(palette, palette, *target, 5, false);
    NormalDrawer = &normal;
    AnimDrawer = &alternate;

    Shape shape;
    BulletTypeClass type("AIRSPRITE");
    type.ImageData = &shape.file;
    BulletClass sprite;
    sprite.Class = &type;
    sprite.PositionCoord = Coord(640, 640, 0);
    sprite.HeightAGL = 48;
    sprite.IsInLimbo = false;
    const bool ok = Run(*device.Get(), *context.Get(), tactical, sprite);
    batch.frameActive = false;
    Clear_Batch();
    published.commands.clear();
    DisplayClass::Layer[sprite.In_Which_Layer()].Clear();
    type.ImageData = nullptr;
    LogicalSurface = VisibleSurface = nullptr;
    NormalDrawer = AnimDrawer = nullptr;
    DepthBuffer = nullptr;
    AlphaBuffer = nullptr;
    if (!ok) return 1;
    std::printf("PASS: Air and surface SHP layers, shadows, palettes, clipping and replay match CPU RGB565/Z on %s.\n", argv[1]);
    return 0;
}
