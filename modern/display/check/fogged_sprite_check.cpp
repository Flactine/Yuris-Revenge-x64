// SPDX-License-Identifier: GPL-3.0-or-later
// Run check_battlefield_anim.ps1 -Fixture fogged_sprite_check with an x64 Release build.
#define INCLUDE_COM
#include "always.h"
#include "geometry.h"
#include "_convert.h"
#include "_map.h"
#include "_rect.h"
#include "_rules.h"
#include "_tactica.h"
#include "animtype.h"
#include "builtype.h"
#include "building.h"
#include "game/building_shadow.h"
#include "display/lighting_controls.h"
#include "cell.h"
#include "fog.h"
#include "swizzle.h"
#include "goptions.h"
#include "house.h"
#include "houstype.h"
#include "display.h"
#include "dsurface.h"
#include "globals.h"
#include "lightcon.h"
#include "msanim.h"
#include "rules.h"
#include "scenario.h"
#include "scheme.h"
#include "tactical.h"
#include "terrain.h"
#include "tiberium.h"
#include "overtype.h"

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
struct Shape {
    SHPFile file{};
    SHPFrame shadow{};
    std::array<std::array<unsigned char, 8>, 4> rows;

    explicit Shape(unsigned char ink = 1)
    {
        file.Width = 9;
        file.Height = 4;
        file.Count = 2;
        auto& body = file.Frames[0];
        body.Width = 6;
        body.Height = file.Height;
        body.Flags = 3;
        body.Offset = static_cast<int>(reinterpret_cast<const char*>(rows.data()) -
            reinterpret_cast<const char*>(&file));
        rows.fill({8, 0, ink, 0, 2, ink, ink, ink});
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

bool Compare_GPU(Dx11SpriteRaster& raster, ID3D11Device& device, ID3D11DeviceContext& context, const Pixels& cpu)
{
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

struct DepthShape {
    SHPFile file{};
    std::array<signed char, 36> samples{};

    DepthShape()
    {
        file.Count = 1;
        auto& frame = file.Frames[0];
        frame.Width = file.Width = 9;
        frame.Height = file.Height = 4;
        frame.Offset = static_cast<int>(reinterpret_cast<const char*>(samples.data()) -
            reinterpret_cast<const char*>(&file));
        samples[9] = 6;
        samples[12] = -3;
    }
};

// Seed a single render record from cell (0,0), without changing visibility or discovery state.
bool Register(FoggedObjectClass& snapshot, RTTIType kind)
{
    snapshot.RTTI = kind;
    snapshot.Position = Coord(128, 128, 0);
    snapshot.BoundingRect = Rect(-4, kind == RTTI_BUILDING ? -2 : 13, 9, 4);
    return FoggedObjectClass::FoggedObjectIndex.Add_Index(INT_MAX - kind, &snapshot);
}

bool Run(Dx11SpriteRaster& raster, ID3D11Device& device, ID3D11DeviceContext& context, Tactical& tactical, CellClass& cell,
    FoggedObjectClass& snapshot, bool dirty, bool shifted = false, bool flat = false)
{
    tactical.TacPixelX = -16;
    const bool drill = snapshot.RTTI == RTTI_TERRAIN &&
        static_cast<TerrainTypeClass*>(snapshot.Records[0].TypeClass)->IsTiberiumSpawn;
    // With the camera moved up 16 px, the old unshifted ore bounds are
    // outside the viewport and the drill should land exactly on the test rows.
    tactical.TacPixelY = snapshot.RTTI == RTTI_BUILDING ? -10 : drill ? -11 : 5;
    Tactical::DirtyAreas.Clear();
    // The pan and the last dirty clip overlap. Preserve both draws, skip
    // the intervening miss and clip offscreen regions before batching.
    const Rect pan = dirty ? Rect(14, 9, 6, 2) : RECT_NONE;
    const Rect tail(15, 9, 5, 2);
    if (dirty && (!Tactical::DirtyAreas.Add(DirtyAreaStruct(tail, false))
        || !Tactical::DirtyAreas.Add(DirtyAreaStruct(Rect(0, 0, 3, 3), false))
        || !Tactical::DirtyAreas.Add(DirtyAreaStruct(Rect(-8, -8, 2, 2), false)))) return false;
    const bool attachment = snapshot.Records.Count() > 1;
    const bool bib = snapshot.RTTI == RTTI_BUILDING &&
        static_cast<BuildingTypeClass*>(snapshot.Records[0].TypeClass)->BibShape;
    const unsigned group = 2 + unsigned(attachment) + unsigned(bib);
    const unsigned count = dirty ? 2 * group : group;
    Pixels cpu{};
    for (int pass = 0; pass < 3; ++pass) {
        Clear_Batch();
        published.commands.clear();
        TileSurface->Fill_Rect(SceneRect, Background);
        DepthBuffer->Fill(0xffff);
        AlphaBuffer->Fill(127);
        AlphaBuffer->Set(AlphaBuffer->Get_Buffer_Offset({16, 10}), 1, 255);
        batch.frameActive = pass != 0;
        LogicalSurface = TileSurface;
        if (pass) {
            snapshot.CanDraw = false;
            tactical.Render_Fogged_Objects(pan, RECT_NONE, !dirty);
            snapshot.CanDraw = true;
            snapshot.BoundingRect.X += Width;
            tactical.Render_Fogged_Objects(pan, RECT_NONE, !dirty);
            snapshot.BoundingRect.X -= Width;
            if (!batch.pending.empty()) return false;
            tactical.Render_Fogged_Objects(pan, RECT_NONE, !dirty);
        } else {
            // Independent CPU reference using the original per-clip scan.
            ::Draw_Fogged_Objects(dirty ? pan : TacticalRect);
            if (dirty) ::Draw_Fogged_Objects(tail);
        }
        if (cell.Overlay != OVERLAY_NONE || cell.OverlayData != 7) {
            std::fprintf(stderr, "Drawing a saved overlay changed the live cell.\n");
            return false;
        }
        if (batch.pending.size() != (pass ? count : 0)) {
            std::fprintf(stderr, "Fogged type %d, dirty=%d: expected %u draws, got %zu.\n",
                snapshot.RTTI, dirty, pass ? count : 0, batch.pending.size());
            return false;
        }
        if (pass) {
            if (dirty && batch.pending[group].command.x != tail.X) return false;
            const auto& body = batch.pending[0].command;
            const auto& shadow = batch.pending[1].command;
            if (body.mode != SceneRasterMode::LitSprite || !body.depthWrite ||
                shadow.mode != SceneRasterMode::ShadowSprite || !shadow.depthWrite ||
                body.x != (dirty ? 14 : 12) || body.y != (dirty ? 9 : 8)) return false;
            if (snapshot.RTTI == RTTI_BUILDING &&
                (batch.rows[body.firstRow].depthOffset == SpriteRasterRow::FlatDepth) != flat) return false;
            if (flat && !dirty && (body.height != 4 || body.width != 6)) return false;
            if (shifted) {
                const auto* bytes = reinterpret_cast<const signed char*>(batch.bytes.data());
                const auto* first = bytes + batch.rows[body.firstRow].depthOffset;
                if (body.width != 4 || body.height != 3 || first[0] != 127 || first[3] != -128) {
                    std::fprintf(stderr, "Incorrect row transition in the shifted building depth map.\n");
                    return false;
                }
            }
            if (bib && batch.pending[2].command.paletteOffset != body.paletteOffset) return false;
            const auto& last = batch.pending.back().command;
            if (attachment && (last.mode != SceneRasterMode::LitSprite || last.depthWrite)) return false;
        }
        LogicalSurface = CompositeSurface;
        if (!Copy(LogicalSurface, TileSurface)) return false;
        if (pass == 1) {
            if (!Copy(VisibleSurface, LogicalSurface) || published.commands.size() != count ||
                published.foreground || !Compare_GPU(raster, device, context, cpu)) return false;
            continue;
        }
        Pixels result{};
        if (!Read_Composite(result)) return false;
        if (pass == 0) cpu = result;
        else if (result != cpu) return false;
    }
    const auto body = cpu[10 * Width + (shifted ? 12 : 16)];
    const auto shadow = cpu[10 * Width + 18];
    const unsigned expected = drill ? 0x001fu : attachment ? 0x07e0u : 0xf800u;
    if (!(body & expected) || (body >> 16) == 0xffffu ||
        (shadow & 0xffffu) != ((Background >> 1) & 0x7bef) || (shadow >> 16) == 0xffffu) {
        std::fprintf(stderr, "Missing snapshot body, attachment or shadow: %08X / %08X.\n", body, shadow);
        return false;
    }
    return !dirty || ((cpu[8 * Width + 15] & 0xffffu) == Background && (cpu[10 * Width + 12] & 0xffffu) == Background);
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
    static ScenarioClass scenario;
    Scen = &scenario;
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
    palette[1] = RGBClass(220, 0, 0);
    palette[2] = RGBClass(0, 210, 0);
    LightConvertClass drawer(palette, palette, *tile);
    Shape shape, roof(2);
    DepthShape zShape;
    CellClass cell;
    Map.Array[0] = &cell;
    cell.Set_CellID(Cell(0, 0));
    cell.Drawer = &drawer;
    cell.Brightness = cell.TileBrightness = 1000;
    cell.Overlay = OVERLAY_NONE;
    cell.OverlayData = 7;
    DrawShapeShadows = true;
    Options.DetailLevel = 2;
    OverlayTypeClass cover("COVER");
    TerrainTypeClass tree("TREE");
    HouseTypeClass country("TESTHOUSE");
    BuildingTypeClass building("FACILITY");
    AnimTypeClass animation("ROOF");
    HouseClass owner(&country);
    ColorScheme scheme;
    scheme.Converter = new LightConvertClass(palette, palette, *tile, 900, 450, 300);
    owner.Scheme = ColorSchemes.ID(&scheme);
    cover.ImageData = tree.ImageData = building.ImageData = &shape.file;
    animation.ImageData = &roof.file;
    BuildingTypeClass::BuildingZShape = &zShape.file;
    building.ZShapePointMove = Point2D(4 - 198, 2 - 446);
    animation.UseNormalLight = true;
    animation.ShouldUseCellDrawer = true;

    // Only the non-null guard in Draw_Fogged_Objects needs a window. No window is created or messaged.
    MainWindow = HWND_MESSAGE;
    PlayerPtr = &owner;
    CellClass edge;
    edge.Set_CellID(Cell(1, 0));
    Map.Array[1] = &edge;
    cell.IsFogged = true;
    cell.FogFrame = 0;
    edge.FogFrame = -2;
    const Coord center(128, 128, 0);
    Scen->Special.IsFogOfWar = false;
    if (Map.Is_Fogged(center)) return 1;
    Scen->Special.IsFogOfWar = true;
    if (!Map.Is_Fogged(center) || !Map.Is_Fogged(Coord(384, 384, LEVEL_LEPTON_H))
        || !Map.Is_Fogged(Coord(-256, 128, 0))) {
        std::fprintf(stderr, "Fog projection or map boundary mismatch.\n");
        return 1;
    }
    owner.IsDefeated = true;
    if (Map.Is_Fogged(center)) return 1;
    owner.IsDefeated = false;
    owner.IsVisionary = true;
    if (Map.Is_Fogged(center)) return 1;
    owner.IsVisionary = false;
    edge.FogFrame = -1;
    if (Map.Is_Fogged(center)) return 1;
    edge.FogFrame = -2;
    auto& index = FoggedObjectClass::FoggedObjectIndex;
    {
        FoggedObjectClass older;
        if (!Register(older, RTTI_TERRAIN)) return 1;
        {
            FoggedObjectClass newer;
            if (!Register(newer, RTTI_TERRAIN)) return 1;
        }
        if (index.Count() != 1 || index.Fetch_By_Position(0) != &older) return 1;
    }
    // Restoring snapshots is the one path outside the live fog transition.
    // Restore coverage once, after swizzling, never on every idle update.
    {
        ComPtr<IStream> stream;
        FoggedObjectClass original, loaded;
        if (!Register(original, RTTI_OVERLAY)) return 1;
        original.Overlay = cover.HeapID;
        if (FAILED(CreateStreamOnHGlobal(nullptr, TRUE, stream.GetAddressOf()))
            || FAILED(original.Save(stream.Get(), FALSE))
            || FAILED(stream->Seek({}, STREAM_SEEK_SET, nullptr))
            || FAILED(loaded.Load(stream.Get())) || FAILED(Swizzler.Reset())) {
            Swizzler.Discard();
            return 1;
        }
        cell.IsFogged = false;
        Update_Fogged_Objects();
        if (!cell.IsFogged || index.Count() != 2) return 1;
        cell.IsFogged = false;
        Update_Fogged_Objects();
        if (cell.IsFogged) return 1;
        cell.IsFogged = true;
    }
    if (index.Count()) return 1;
    // Use a real sight transition and harvest. Until re-scouted, neither
    // depletion nor the last ore disappearing may replace the saved frame.
    TiberiumClass ore("TESTORE");
    ore.Overlay = &cover;
    ore.Variety = 1;
    cover.IsTiberium = true;
    Map.PlayRect = Rect(0, 0, 8, 8);
    CellClass mine;
    const Cell at(1, 8);
    mine.Set_CellID(at);
    Map.Array[1 + 8 * MAP_CELL_W] = &mine;
    mine.IsMapped = mine.IsVisible = mine.IsFogMapped = true;
    mine.IsFogVisible = false;
    mine.IsFogged = false;
    mine.Height = 0;
    mine.Overlay = cover.HeapID;
    mine.OverlayData = 1;
    const bool grow = rules.IsShroudGrow;
    rules.IsShroudGrow = false;
    mine.IsFogVisible = true;
    Map.Encroach_Fog();
    if (mine.IsFogged || mine.IsToFog || index.Count()) return 1;
    mine.IsFogVisible = false;
    rules.IsShroudGrow = grow;
    auto viewer = mine.Cell_Coord();
    mine.IsToFog = true;
    Map.RevealArea1(&viewer, 1, &owner, false, true, false, false, true);
    Map.RevealArea1(&viewer, 1, &owner, false, true, false, true, true);
    if (mine.IsToFog || mine.IsFogged || !mine.IsFogMapped || mine.IsFogVisible) return 1;
    Map.Encroach_Fog();
    if (!mine.IsFogged || index.Count() != 1 || mine.FogFrame != -2) {
        std::fprintf(stderr, "Sight loss failed to freeze the ore.\n");
        return 1;
    }
    Update_Fogged_Objects();
    Map.Encroach_Fog();
    if (!mine.IsFogged || mine.IsToFog || index.Count() != 1) return 1;
    if (mine.Reduce_Tiberium(1) != 1 || mine.OverlayData != 0 ||
        index.Fetch_By_Position(0)->OverlayData != 1) return 1;
    mine.Overlay = OVERLAY_NONE;
    mine.Fog_Cell();
    if (index.Count() != 1 || index.Fetch_By_Position(0)->Overlay != cover.HeapID
        || index.Fetch_By_Position(0)->OverlayData != 1) return 1;
    Map.RevealFogShroud(at, &owner, false);
    Update_Fogged_Objects();
    if (mine.IsFogged || index.Count() || mine.FoggedObjects || mine.Overlay != OVERLAY_NONE) {
        std::fprintf(stderr, "Re-scouting did not retire the ore snapshot.\n");
        return 1;
    }
    Map.Array[1 + 8 * MAP_CELL_W] = nullptr;
    cover.IsTiberium = false;
    cell.IsFogged = true;
    Dx11SpriteRaster raster;
    const auto check = [&](FoggedObjectClass& snapshot) {
        return Run(raster, *device.Get(), *context.Get(), tactical, cell, snapshot, false)
            && Run(raster, *device.Get(), *context.Get(), tactical, cell, snapshot, true);
    };
    bool ok;
    {
        // Force several storage expansions. Only the central snapshot
        // should draw. Saving must still see the original insertion order.
        auto& snapshots = FoggedObjectClass::FoggyObjects;
        auto field = std::make_unique<FoggedObjectClass[]>(97);
        if (snapshots.Count() != 97) return 1;
        for (int i = 0; i < 97; ++i) {
            if (snapshots[i] != &field[i] || !Register(field[i], RTTI_OVERLAY)) return 1;
            field[i].Overlay = cover.HeapID;
            field[i].BoundingRect.X += (i - 48) * Width;
        }
        ok = check(field[48]);
    }
    if (index.Count() || FoggedObjectClass::FoggyObjects.Count()) return 1;
    {
        FoggedObjectClass snapshot;
        ok = ok && Register(snapshot, RTTI_TERRAIN)
            && snapshot.Records.Add({&tree}) && check(snapshot);
    }
    {
        FoggedObjectClass snapshot;
        snapshot.House = &owner;
        ok = ok && Register(snapshot, RTTI_BUILDING)
            && snapshot.Records.Add({&building}) && check(snapshot)
            && snapshot.Records.Add({&animation, 0, 0, -24}) && check(snapshot);
    }
    PaletteClass special(RGBClass(0, 0, 0));
    special[1] = special[2] = RGBClass(0, 0, 230);
    ColorScheme custom;
    custom.Converter = new LightConvertClass(special, special, *tile);
    {
        FoggedObjectClass snapshot;
        tree.IsTiberiumSpawn = true;
        auto* normal = TiberiumDrawer;
        TiberiumDrawer = custom.Converter;
        cell.TileBrightness = 0;
        ok = ok && Register(snapshot, RTTI_TERRAIN) && snapshot.Records.Add({&tree}) && check(snapshot);
        if (!ok) std::fprintf(stderr, "Ore drill anchor, palette or lighting failed.\n");
        cell.TileBrightness = 1000;
        TiberiumDrawer = normal;
        tree.IsTiberiumSpawn = false;
    }
    {
        FoggedObjectClass snapshot;
        snapshot.House = &owner;
        DynamicVectorClass<ColorScheme*> remaps;
        if (!remaps.Add(&custom) || !remaps.Add(&scheme)) return 1;
        const int original = owner.Scheme;
        // Global slot 1 is blue, but the building uses its own red/green slot 1.
        owner.Scheme = ColorSchemes.ID(&custom);
        if (owner.Scheme != 1) return 1;
        building.Palette = &remaps;
        building.BibShape = reinterpret_cast<const ShapeSet*>(&shape.file);
        ok = ok && Register(snapshot, RTTI_BUILDING) && snapshot.Records.Add({&building}) && check(snapshot)
            && snapshot.Records.Add({&animation, 0, 0, -24}) && check(snapshot);
        if (!ok) std::fprintf(stderr, "Custom building, bib or attachment palette failed.\n");
        building.BibShape = nullptr;
        // TerrainPalette takes priority for the body, even with a blue custom
        // remap. Attachments still inherit their building's converter.
        remaps[1] = &custom;
        building.IsTerrainPalette = true;
        cell.Brightness = 0;
        snapshot.Records.Set_Active(1);
        ok = ok && check(snapshot);
        building.IsTerrainPalette = false;
        cell.Brightness = 1000;
        // A missing custom slot must fall back to the saved house scheme.
        remaps.Clear();
        owner.Scheme = original;
        ok = ok && check(snapshot);
        if (!ok) std::fprintf(stderr, "Terrain palette or house fallback failed.\n");
        building.Palette = nullptr;
    }
    {
        // Draw_Shape clips the frame while its signed depth origin remains
        // (-1,1). The first opaque pixel reads the last byte of row zero.
        building.ZShapePointMove = Point2D(3 - 198, 3 - 446);
        zShape.samples[8] = 127;
        zShape.samples[11] = -128;
        FoggedObjectClass snapshot;
        snapshot.House = &owner;
        ok = ok && Register(snapshot, RTTI_BUILDING) && snapshot.Records.Add({&building})
            && Run(raster, *device.Get(), *context.Get(), tactical, cell, snapshot, false, true);
    }
    {
        // A tall frame can begin above the depth plane. A crop shortens
        // the sprite without fixing the negative depth pointer.
        building.ZShapePointMove = Point2D(4 - 198, 1 - 446);
        FoggedObjectClass snapshot;
        snapshot.House = &owner;
        ok = ok && Register(snapshot, RTTI_BUILDING) && snapshot.Records.Add({&building})
            && Run(raster, *device.Get(), *context.Get(), tactical, cell, snapshot, false, false, true)
            && Run(raster, *device.Get(), *context.Get(), tactical, cell, snapshot, true, false, true);
        if (!ok) std::fprintf(stderr, "Frozen depth fallback or preceding pixel check failed.\n");
    }
    batch.frameActive = false;
    Clear_Batch();
    NormalDrawer = &drawer;
    sunLight.shadows = true;
    struct Tower {
        SHPFile file{};
        SHPFrame shadow{};
        std::array<unsigned char, 12 * 80> pixels{};
    } tower;
    tower.file.Count = 2;
    auto& front = tower.file.Frames[0];
    tower.file.Width = front.Width = 12;
    tower.file.Height = front.Height = 80;
    front.Offset = int(reinterpret_cast<const char*>(tower.pixels.data()) -
        reinterpret_cast<const char*>(&tower.file));
    tower.shadow.Offset = front.Offset + int(tower.pixels.size());
    tower.pixels.fill(1);
    building.ImageData = &tower.file;
    cell.IsMapped = true;
    tactical.TacPixelX = -16;
    tactical.TacPixelY = 10;
    LogicalSurface = CompositeSurface;
    const auto cast = [&](int hour, Pixels& out) {
        sunLight.SetTime(hour * 60);
        Begin_Building_Shadows();
        CompositeSurface->Fill_Rect(SceneRect, Background);
        DepthBuffer->Fill(0xffff);
        AlphaBuffer->Fill(127);
        Draw_Fogged_Shadows(*CompositeSurface);
        return Read_Composite(out);
    };
    Pixels blank{}, morning{}, evening{}, cleared{};
    ok = ok && cast(8, blank);
    {
        struct Civilian : BuildingClass {
            Civilian() : BuildingClass(NoInitClass()) {}
            Rect Get_Render_Rect() override { return SceneRect; }
        };
        auto storage = std::make_unique<unsigned char[]>(sizeof(Civilian));
        auto* live = ::new (storage.get()) Civilian;
        live->Class = &building;
        live->House = &owner;
        live->PositionCoord = center;
        building.MaxStrength = 100;
        live->Strength = 100;
        live->Animation.Set_Stage(0);
        live->BState = BSTATE_IDLE;
        FoggedObjectClass saved(live, true);
        if (saved.Records[0].FrameNumber != 0) return 1;
        storage.reset(); // There is no longer a live building to consult.
        if (!Replaces_Frozen_Shadow(building, &tower.file, 0) || !cast(8, morning) ||
            !cast(16, evening) || morning == blank || evening == blank || morning == evening) {
            std::fprintf(stderr, "Frozen tower shadow did not track sunlight.\n");
            return 1;
        }
    }
    ok = ok && cast(8, cleared) && cleared == blank;
    sunLight.shadows = false;
    NormalDrawer = nullptr;
    Clear_Building_Shadows();
    MainWindow = nullptr;
    batch.frameActive = false;
    Clear_Batch();
    published.commands.clear();
    Tactical::DirtyAreas.Clear();
    PlayerPtr = nullptr;
    Map.Array[1] = nullptr;
    Map.Array[0] = nullptr;
    cell.Drawer = nullptr;
    cover.ImageData = tree.ImageData = building.ImageData = animation.ImageData = nullptr;
    BuildingTypeClass::BuildingZShape = nullptr;
    LogicalSurface = TileSurface = VisibleSurface = CompositeSurface = nullptr;
    DepthBuffer = nullptr;
    AlphaBuffer = nullptr;
    if (!ok) return 1;
    std::printf("PASS: Ordered overlapping fog clips, restored coverage, overlapping sight, fog projection, ore memory, ore drill lift and palette, building remaps, re-scouting, exact removal, masks, shifted depth clips, safe depth fallback, frozen sun tracking, RGB565 and Z on %s and replay.\n", argv[1]);
    return 0;
}
