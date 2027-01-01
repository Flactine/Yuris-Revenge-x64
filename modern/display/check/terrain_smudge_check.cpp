// SPDX-License-Identifier: GPL-3.0-or-later
// Run check_terrain_smudge.ps1 against an x64 Release build.
#define INCLUDE_COM
#include "always.h"
#include "geometry.h"
#include "_map.h"
#include "_rect.h"
#include "_rules.h"
#include "_tactica.h"
#include "ccfile.h"
#include "cd.h"
#include "cell.h"
#include "display.h"
#include "dsurface.h"
#include "globals.h"
#include "ini.h"
#include "isotype.h"
#include "lightcon.h"
#include "mixfile.h"
#include "msanim.h"
#include "pk.h"
#include "ramfile.h"
#include "rules.h"
#include "smudtype.h"
#include "tactical.h"
#include "terrain.h"
#include "game/gpu_sprite_test.h"
#include "game/terrain_camera.h"
#include "game/terrain_handoff.h"
#include "game/gpu_shroud.h"
#include "game/menu_blit.h"
#include "game/tile_water_cache.h"
#include "game/water_impacts.h"
#include "display/local_lights.h"
#include "display/water_settings.h"
#include "display/building_shadow.h"
#include "simd/planes.h"
#include "game/building_shadow.h"

#include <string>

extern Rect TacticalDimensions;
extern const char Keys[];

namespace {
using namespace YR::Display;
using Microsoft::WRL::ComPtr;

constexpr int Width = 96, Height = 72, Top = 6;
constexpr unsigned short Background = 0x39e7;
const Rect Scene(0, 0, Width, Height), View(0, Top, Width, Height - Top);
using Pixels = std::array<unsigned, Width * Height>;
#define CHECK(condition) do { if (!(condition)) { std::fprintf(stderr, "Line %d: %s\n", __LINE__, #condition); return false; } } while (false)

bool Check_Diamond_Storage()
{
    Clear_Batch();
    std::array<unsigned char, TerrainDiamondBytes> indices{}, depth{};
    indices.fill(7);
    depth.fill(2);
    // A full zoomed-out capture used to exceed the history byte limit.
    for (int i = 0; i < 8307; ++i) {
        CHECK(Store_Diamond(indices.data()) == 0);
        CHECK(Store_Diamond(depth.data()) == TerrainDiamondBytes);
    }
    CHECK(batch.bytes.size() * sizeof(unsigned) == 2 * TerrainDiamondBytes);
    indices.back() = 99;
    {
        BatchAppend failed;
        CHECK(Store_Diamond(indices.data()) == 2 * TerrainDiamondBytes);
        CHECK(reinterpret_cast<const unsigned char*>(batch.bytes.data())[TerrainDiamondBytes - 1] == 7);
    }
    CHECK(Store_Diamond(indices.data()) == 2 * TerrainDiamondBytes);
    Clear_Batch();
    CHECK(Store_Diamond(depth.data()) == 0);
    depth.front() = 1;
    CHECK(Store_Diamond(depth.data()) == TerrainDiamondBytes);
    CHECK(std::memcmp(batch.bytes.data(), depth.data(), TerrainDiamondBytes) != 0);
    Clear_Batch();
    return true;
}

bool Check_Pending_Targets()
{
    std::unique_ptr<DSurface> a(DSurface::Create_Memory_Surface(4, 4));
    std::unique_ptr<DSurface> b(DSurface::Create_Memory_Surface(4, 4));
    std::unique_ptr<DSurface> c(DSurface::Create_Memory_Surface(4, 4));
    CHECK(a && b && c);
    const Rect pixel(0, 0, 1, 1);
    Append_Solid(*a, pixel, 1);
    Append_Solid(*b, pixel, 2);
    CHECK(batch.MayTouch(a.get()) && batch.MayTouch(b.get()) && !batch.MayTouch(c.get()));
    Append_Solid(*c, pixel, 3);
    CHECK(batch.MayTouch(c.get()) && Materialize(c.get(), &pixel, "check"));
    CHECK(batch.pending.size() == 2);
    const auto* rgb = static_cast<const unsigned short*>(c->Lock());
    CHECK(rgb && *rgb == 3);
    c->Unlock();
    Forget_Sprite_Surface(b.get());
    CHECK(batch.pending.size() == 1 && batch.MayTouch(a.get()));
    Clear_Batch();
    Append_Solid(*b, pixel, 4);
    CHECK(!batch.MayTouch(a.get()) && !batch.MayTouch(c.get()) && batch.MayTouch(b.get()));
    Clear_Batch();
    return true;
}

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

struct Tile {
    std::array<unsigned, 5> header{1, 1, 60, 30, 20};
    IsoTileRecord record{};
    std::array<unsigned char, TerrainDiamondBytes> indices{}, z{};
    std::array<unsigned char, 50> extra{}, extraZ{};

    Tile()
    {
        record.IsHasZData = true;
        record.ZDataOffset = sizeof(record) + TerrainDiamondBytes;
        record.ExtraOffset = record.ZDataOffset + TerrainDiamondBytes;
        record.ExtraZOffset = record.ExtraOffset + static_cast<int>(extra.size());
        record.ExtraX = 25;
        record.ExtraY = 8;
        record.ExtraWidth = 10;
        record.ExtraHeight = 5;
        indices.fill(1);
        extra.fill(4);
    }
};

bool Check_Coast_Masks()
{
    using Kind = TileWaterMask;
    Tile ocean, quay;
    ocean.record.TileType = 9;
    quay.record.TileType = 15;
    quay.record.IsHasExtraData = true;
    quay.z.fill(15);
    std::fill_n(quay.indices.begin(), 400, 4);
    std::fill_n(quay.extra.begin(), 20, 1);
    auto* sea = IsoTileSet::From_File_Data(&ocean, sizeof(ocean));
    auto* art = IsoTileSet::From_File_Data(&quay, sizeof(quay));
    CHECK(sea && art);
    unsigned char palette[768]{};
    palette[5] = 100;
    palette[12] = 160;
    TileWaterCache cache;
    cache.Register(37, false, "WClifB", "Custom Name");
    cache.Prepare(palette, sea);
    CHECK(!cache.Resolve(9, art, 0, quay.record));
    const auto* first = cache.Resolve(37, art, 0, quay.record);
    CHECK(first && first->base.kind == Kind::Mixed && first->extra.kind == Kind::Mixed);
    CHECK(cache.Resolve(37, art, 0, quay.record) == first);
    CHECK(cache.Resolve(9, sea, 0, ocean.record)->base.kind == Kind::Automatic);
    // Reload at the very same address. Never reuse the old variant or
    // misinterpret the raised floor of a second theater as the old sea.
    cache.Forget(art);
    quay.indices.fill(1);
    const auto* next = cache.Resolve(37, art, 0, quay.record);
    CHECK(next && next->base.kind == Kind::Littoral);
    cache.Forget(art);
    quay.record.Height = 4;
    const auto* upper = cache.Resolve(37, art, 0, quay.record);
    CHECK(upper && upper->base.kind == Kind::Bank && upper->extra.kind == Kind::Bank);
    cache.Reset();
    cache.Register(9, false, "ovrpsb", "Wood Bridge");
    // Same ID and deck color, different height. A raised deck never
    // inherits the water from the supporting TMP record.
    cache.Prepare(palette, sea);
    CHECK(!cache.Resolve(9, art, 0, quay.record));
    quay.record.Height = 0;
    const auto* pier = cache.Resolve(9, art, 0, quay.record);
    CHECK(pier && pier->base.kind == Kind::Littoral && pier->extra.kind == Kind::Bank);
    cache.Forget(art);
    quay.indices.fill(4);
    std::fill_n(quay.indices.begin(), 100, 1);
    CHECK(cache.Resolve(9, art, 0, quay.record)->base.kind == Kind::Automatic);
    // Snow WCLIFX uses the very same blue on ice and sea. An ice
    // patch alone is dry, while the same index among sea colors is wet.
    cache.Reset();
    palette[8] = 128;
    std::fill_n(ocean.indices.begin(), 450, 2);
    cache.Register(37, false, "WCLIFX", "", true);
    cache.Prepare(palette, sea);
    quay.indices.fill(1);
    std::fill_n(quay.indices.begin(), 400, 2);
    quay.indices[100] = 1;
    const auto* ice = cache.Resolve(37, art, 0, quay.record);
    CHECK(ice && ice->extra.kind == Kind::Bank && ice->base.kind == Kind::Mixed);
    CHECK((ice->base.words[100/32] & (1u << (100%32))) != 0);
    CHECK((ice->base.words[700/32] & (1u << (700%32))) == 0);
    cache.Reset();
    cache.Register(37, false, "WCLIFX", "", false);
    cache.Prepare(palette, sea);
    const auto* rock = cache.Resolve(37, art, 0, quay.record);
    CHECK(rock && rock->base.kind == Kind::Littoral && rock->extra.kind == Kind::Mixed);
    cache.Reset();
    CHECK(!cache.Resolve(37, art, 0, quay.record));
    cache.Prepare(palette, sea);
    CHECK(!cache.Resolve(37, art, 0, quay.record));
    return true;
}

// Optional checks against actual unmodified RA2.MIX. Do not copy art
// into the fixture. Use ranges so palette dithering can vary by edition.
bool Check_Stock_Coast(const char* pal, const char* sea, const char* name, int slot,
    unsigned low, unsigned high, bool cliff, bool ice = false)
{
    auto read = [](const char* path, std::vector<unsigned char>& bytes) {
        CCFileClass file(path);
        CHECK(file.Is_Available());
        const int length = file.Size();
        CHECK(length > 0 && length <= 512*1024);
        bytes.resize(length);
        CHECK(file.Read(bytes.data(), length) == length);
        return true;
    };
    std::vector<unsigned char> rgb, ref, data;
    CHECK(read(pal, rgb) && rgb.size() == 768 && read(sea, ref) && read(name, data));
    for (auto& v : rgb) v <<= 2;
    const auto* ocean = IsoTileSet::From_File_Data(ref.data(), ref.size());
    const auto* image = IsoTileSet::From_File_Data(data.data(), data.size());
    CHECK(ocean && image && slot < image->Tile_Count());
    TileWaterCache cache;
    cache.Register(12, !cliff, name, "", ice);
    cache.Prepare(rgb.data(), ocean);
    const auto* r = image->Fetch_Record_Pointer_Unsafe(slot);
    CHECK(r);
    const auto* masks = cache.Resolve(12, image, slot, *r);
    if (!high) {
        // The visually similar pavement abutment and elevated deck
        // must both stay out of the water pass.
        CHECK(masks && masks->base.kind == TileWaterMask::Automatic);
        const auto* deck = image->Fetch_Record_Pointer_Unsafe(3);
        CHECK(deck && deck->Height && !cache.Resolve(12, image, 3, *deck));
        return true;
    }
    CHECK(masks && masks->base.kind == TileWaterMask::Mixed);
    unsigned count = 0;
    for (unsigned i = 0; i < TerrainDiamondBytes; ++i)
        count += (masks->base.words[i/32] >> (i%32)) & 1u;
    std::printf("Coast %s:%d, %u wet texels.\n", name, slot, count);
    CHECK(count >= low && count <= high);
    if (cliff) {
        // The near tip is below the deck, but the top has mixed color
        // samples from the same palette and must never be wet.
        const auto* top = image->Fetch_Record_Pointer_Unsafe(0);
        CHECK(top && top->Height && cache.Resolve(12, image, 0, *top)->base.kind == TileWaterMask::Bank);
        if (ice) {
            CHECK(r->IsHasExtraData && masks->extra.kind == TileWaterMask::Bank);
        } else if (slot == 2) {
            // WCLIFF04. The extra on the next diamond contains sea too.
            // Treating the entire overhang as dry leaves a sawtooth seam.
            const auto* foot = image->Fetch_Record_Pointer_Unsafe(5);
            CHECK(foot && foot->IsHasExtraData);
            const auto& mask = cache.Resolve(12, image, 5, *foot)->extra;
            CHECK(mask.kind == TileWaterMask::Mixed);
            const auto at = 15u*foot->ExtraWidth + 6;
            CHECK(mask.words[at/32] & (1u << (at%32)));
        }
    }
    return true;
}

// Both forms place the same cropped frame five pixels left and eight below
// the cell anchor. The left edge of the dirty rect bisects a transparent run.
struct Shape {
    SHPFile file{};
    std::array<std::array<unsigned char, 11>, 5> encoded;
    std::array<std::array<unsigned char, 10>, 5> raw;

    explicit Shape(bool rle)
    {
        file.Width = 16;
        file.Height = 36;
        file.Count = 1;
        auto& f = file.Frames[0];
        f.Left = 3;
        f.Top = 26;
        f.Width = 10;
        f.Height = 5;
        f.Flags = rle ? 3 : 1;
        encoded.fill({11, 0, 2, 0, 3, 2, 3, 2, 2, 3, 2});
        raw.fill({2, 0, 0, 0, 2, 3, 2, 2, 3, 2});
        const auto* data = rle ? encoded[0].data() : raw[0].data();
        f.Offset = static_cast<int>(data - reinterpret_cast<const unsigned char*>(&file));
    }
};

bool Copy(Surface* dest, Surface* source)
{
    SpriteCopyScope copy(dest, Scene, source, Scene);
    CHECK(dest->Blit_From(Scene, *source, Scene));
    copy.Commit();
    return true;
}

bool Read_Composite(Pixels& frame)
{
    const auto* pixels = static_cast<const unsigned short*>(CompositeSurface->Lock());
    CHECK(pixels);
    for (int y = 0; y < Height; ++y) {
        for (int x = 0; x < Width; ++x) {
            const unsigned z = y < Top ? 0xffff :
                *reinterpret_cast<const unsigned short*>(DepthBuffer->Get_Buffer_Offset({x, y - Top}));
            frame[y * Width + x] = (z << 16) | pixels[y * (CompositeSurface->Stride() / 2) + x];
        }
    }
    CompositeSurface->Unlock();
    return true;
}

bool Compare_GPU(Dx11SpriteRaster& raster, ID3D11Device& device, ID3D11DeviceContext& context,
    std::span<const unsigned> cpu, bool revisions = false)
{
    const auto w = unsigned(VisibleSurface->Get_Width()), h = unsigned(VisibleSurface->Get_Height());
    CHECK(cpu.size() == std::size_t(w) * h);
    SpriteLockScope lock(VisibleSurface);
    const auto* pixels = VisibleSurface->Lock();
    CHECK(pixels);
    auto* mask = published.shroud.Source();
    static std::uint64_t revision;
    if (revisions) published.changes.revision = ++revision;
    const auto color = published.window.Input({pixels, w, h, std::size_t(VisibleSurface->Stride())},
        published.changes.color);
    const SpriteRasterInput input{w, h, {}, {}, published.commands, published.rows,
        published.bytes, published.tables, {}, {color.pixels, color.pitch,
        published.depth, mask ? std::span<const unsigned short>{} : published.alpha,
        revisions ? published.changes : NativeSceneChanges{}, mask, published.depthContent, published.World_Rect(),
        published.prefix, published.Kept_Color()}};
    if (revisions && published.Kept_Color().Area()) {
        auto stale = input;
        stale.planes.changes.previousRevision += 2;
        CHECK(!raster.Render(device, context, stale));
        stale = input;
        --stale.height;
        --stale.planes.keepColor.bottom;
        stale.planes.changes.color = {};
        CHECK(!raster.Render(device, context, stale));
        stale = input;
        const auto y = unsigned(published.commands.front().y);
        stale.planes.keepColor = {0, y, w, y + 1};
        CHECK(!raster.Render(device, context, stale));
    }
    auto* scene = raster.Render(device, context, input);
    VisibleSurface->Unlock();
    CHECK(scene);

    if (revisions) {
        published.changes = {0, revision};
        published.uploaded = true;
        if (published.bar) published.bar->resident = true;
    }
    // Read back the off-screen regression only. The game never needs the result on the CPU.
    ComPtr<ID3D11Resource> resource;
    scene->GetResource(&resource);
    ComPtr<ID3D11Buffer> buffer, staging;
    CHECK(SUCCEEDED(resource.As(&buffer)));
    D3D11_BUFFER_DESC desc{};
    buffer->GetDesc(&desc);
    desc.Usage = D3D11_USAGE_STAGING;
    desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    desc.BindFlags = desc.MiscFlags = desc.StructureByteStride = 0;
    CHECK(SUCCEEDED(device.CreateBuffer(&desc, nullptr, &staging)));
    context.CopyResource(staging.Get(), buffer.Get());
    D3D11_MAPPED_SUBRESOURCE mapped{};
    CHECK(SUCCEEDED(context.Map(staging.Get(), 0, D3D11_MAP_READ, 0, &mapped)));
    const auto* actual = static_cast<const unsigned*>(mapped.pData);
    const auto diff = std::mismatch(cpu.begin(), cpu.end(), actual);
    if (diff.first != cpu.end()) {
        const int i = static_cast<int>(diff.first - cpu.begin());
        std::fprintf(stderr, "Pixel (%d,%d) CPU=%08x GPU=%08x\n", i % int(w), i / int(w), cpu[i], actual[i]);
    }
    context.Unmap(staging.Get(), 0);
    return diff.first == cpu.end();
}

enum class Pass { Full, Dirty, CellRedraw, Pan, Multi, Overhang, Overlap, Shroud, Original };

bool Check_Initial_Background(ID3D11Device& device, ID3D11DeviceContext& context)
{
    const Rect view(0, 16, 632, 568);
    DSurface tile(632, 600), composite(632, 600), visible(800, 600);
    ZBuffer depth(view);
    ABuffer alpha(view);
    CompositeSurface = &composite;
    TileSurface = &tile;
    VisibleSurface = &visible;
    DepthBuffer = &depth;
    AlphaBuffer = &alpha;
    const Point2D point(631, 583);
    const auto start = [&](bool editDest = false) {
        batch.frameActive = false;
        Clear_Batch();
        CHECK(composite.Fill(0) && tile.Fill(0));
        if (editDest) CHECK(composite.Put_Pixel(point, 0x1234));
        batch.frameActive = true;
        CHECK(Begin_Terrain_Frame(view, true) && depth.Fill(0xffff) && alpha.Fill(127));
        return true;
    };
    const auto draw = [&](unsigned expected, unsigned short pixel) {
        SurfaceWork work;
        surfaceWork = &work;
        {
            SpriteCopyScope copy(&composite, view, &tile, view);
            const bool ok = copy.Copy_Terrain_Base() || composite.Blit_From(view, tile, view);
            surfaceWork = nullptr;
            CHECK(ok);
            copy.Commit();
        }
        std::printf("Initial 632x568: %zu copied, %zu compared.\n", work.blit.pixels, work.visibleCopy.pixels);
        CHECK(work.blit.pixels == expected && !work.visibleCopy.pixels && batch.terrain.tile == &tile);
        CHECK(composite.Get_Pixel(point) == pixel);
        return true;
    };
    // The 4784 x 2816 battlefield produced 15215 terrain commands. Their
    // unshared rows alone exceeded the retained stream's 262144-row limit.
    const auto diamond = Prepare_Terrain_Diamond(40, view.Y, {0, view.Y, view.Width, view.Height});
    std::array<unsigned char, TerrainDiamondBytes> art{}, z{};
    art.fill(1);
    z.fill(7);
    unsigned short light[256]{};
    const unsigned short colors565[256]{0, 0x1234, 0x4321};
    auto captureTile = [&](unsigned short* pixels, int x, int baseZ, bool shifted = false) {
        auto shape = diamond;
        shape.bounds.x = x;
        if (shifted) ++shape.rows.back().firstColumn;
        const TerrainDraw cmd{&tile, pixels + x, tile.Stride(), art.data(), z.data(),
            reinterpret_cast<unsigned short*>(depth.Get_Buffer_Offset({x, 0})), view.Width,
            reinterpret_cast<unsigned short*>(Shroud_Offset(alpha, {x, 0}, 60, 29, true)),
            view.Width, baseZ, light, colors565, 256};
        return Try_Queue_Terrain(cmd, shape);
    };
    CHECK(start());
    {
        TerrainBatchScope terrain(&tile);
        TerrainCaptureGuard capture(tile, true);
        auto* pixels = static_cast<unsigned short*>(tile.Lock(view.Top_Left()));
        CHECK(pixels && capture);
        // The widest row ends in a partial vector. A bad high byte just
        // beyond it is irrelevant, but any covered sample must reject.
        auto* row = reinterpret_cast<unsigned short*>(alpha.Get_Buffer_Offset({40, 14}));
        row[60] = 256;
        for (int x : {0, 7, 8, 31, 56, 59}) {
            row[x] = 0x8000;
            CHECK(!captureTile(pixels, 40, 1) && batch.pending.empty());
            row[x] = 127;
        }
        // Unused invalid banks are legal on a live plane. A change in
        // place to a used bank must invalidate that proof immediately.
        light[255] = 0xff00;
        CHECK(captureTile(pixels, 40, 1));
        light[127] = 256;
        CHECK(!captureTile(pixels, 40, 2) && batch.pending.size() == 1);
        light[127] = light[255] = 0;
        CHECK(captureTile(pixels, 40, 2) && tile.Unlock());
    }
    // A placement clears Z in only part of a retained diamond. Keep its
    // material for the untouched fringe, but never repeat a CPU write.
    surfaceSettings.relief=1;
    {
        SpriteAccessScope cut(&tile,{68,view.Y,2,1});
    }
    CHECK(batch.pending.size()==2 && batch.pending[0].command.Light_Only() &&
          batch.pending[1].command.Light_Only());
    CHECK(tile.Put_Pixel({68,view.Y},0x5678));
    CHECK(tile.Get_Pixel({68,view.Y})==0x5678 && batch.pending.size()==2);
    surfaceSettings.relief=0;
    // Shore mask data must survive an asset release, horizontal clip,
    // and in-place forwarding of both shared rows and a cropped extra.
    CHECK(start());
    {
        TerrainBatchScope terrain(&tile);
        TerrainCaptureGuard capture(tile, true);
        auto* pixels = static_cast<unsigned short*>(tile.Lock(view.Top_Left()));
        CHECK(pixels && capture);
        batch.bytes.resize(512); // Retired prefix to compact away.
        auto* a = reinterpret_cast<unsigned short*>(alpha.Get_Buffer_Offset({40, 0}));
        TerrainDraw shore{&tile, pixels+40, tile.Stride(), art.data(), nullptr, nullptr, 0,
            a, view.Width, 0, light, colors565, 256, 15};
        TileWaterMask mask{TileWaterMask::Mixed};
        shore.water = &mask;
        CHECK(!Try_Queue_Terrain(shore, diamond) && batch.pending.empty());
        mask.words.assign((TerrainDiamondBytes+31)/32, 0x55555555u);
        CHECK(Try_Queue_Terrain(shore, diamond) && Try_Queue_Terrain(shore, diamond));
        CHECK(batch.pending[0].command.firstRow == batch.pending[1].command.firstRow);
        mask.words[13] ^= 1u << 4; // First pixel of the widest row (offset 420).
        CHECK(Try_Queue_Terrain(shore, diamond));
        CHECK(batch.pending[0].command.firstRow != batch.pending[2].command.firstRow);
        shore.water = nullptr;
        CHECK(Try_Queue_Terrain(shore, diamond));
        CHECK(!batch.pending[3].command.Water_Tile() &&
            batch.pending[3].command.firstRow != batch.pending[2].command.firstRow);
        const unsigned char extra[]{0,2,1,1,0,0,0, 1,1,1,1};
        shore.indices = extra;
        shore.water = &mask;
        shore.waterStart = 31;
        mask.words = {0x80000000u, 0x00000142u};
        CHECK(Try_Queue_Terrain_Extra(shore, {40,view.Y,4,2}, 7));
        mask.words.pop_back();
        CHECK(!Try_Queue_Terrain_Extra(shore, {40,view.Y,4,2}, 7));
        CHECK(batch.pending.size() == 5 && tile.Unlock());
    }
    const auto verifyShore = [&]() {
        const auto& same = batch.pending[0].command;
        CHECK(same.Water_Tile() && same.Masked_Tile());
        const auto bit = [](const SpriteRasterRow& r, unsigned x) {
            const auto b = r.Water_Bit() + x;
            return b/32 < batch.bytes.size() && (batch.bytes[b/32] & (1u << (b%32)));
        };
        auto middle = batch.rows[same.firstRow+14];
        CHECK(bit(middle, 0) && !bit(batch.rows[batch.pending[2].command.firstRow+14], 0));
        CHECK(Clip_Pan_Row(middle, same.mode, 13, 32) && middle.pixelCount == 32);
        CHECK(!bit(middle, 0) && bit(middle, 31));
        const auto first = batch.pending.back().command.firstRow;
        CHECK(bit(batch.rows[first], 0) && !bit(batch.rows[first], 1) && bit(batch.rows[first], 2));
        CHECK(bit(batch.rows[first+1], 0) && !bit(batch.rows[first+1], 1) && bit(batch.rows[first+1], 2));
        return true;
    };
    CHECK(verifyShore() && draw(0, 0) && !Begin_Terrain_Frame(view, false));
    CHECK(!batch.terrainDestination && batch.terrain.detachedTiles == 5 && !batch.terrain.forwarded);
    CHECK(!batch.Mirror(batch.pending.front()).surface && !batch.MayTouch(&composite));
    CHECK(draw(0, 0) && batch.terrain.forwarded == 5 && !batch.terrain.detachedTiles &&
        batch.terrainDestination == &composite && batch.Mirror(batch.pending.back()).surface == &composite);
    const Rect coastCut(53, view.Y + 2, 32, 25);
    unsigned polls = 0;
    batch.Prepare_Pan(coastCut, [&] { return ++polls <= 2; });
    CHECK(batch.terrain.plannedTiles == 5 && batch.panEdges.count == 4 && polls == 3);
    CHECK(batch.panRows && batch.panRows->count == 2 && batch.panRows->used == 50);
    const auto* shoreScratch = batch.panRows.get();
    batch.Prepare_Pan(coastCut, [] { return true; });
    CHECK(shoreScratch == batch.panRows.get() && shoreScratch->count == 4 && shoreScratch->used == 100);
    CHECK(shoreScratch->stream == batch.terrain.id && verifyShore());
    for (unsigned i = 0; i < shoreScratch->count; ++i) {
        const auto& cut = shoreScratch->cuts[i];
        const auto& original = batch.pending[i].command;
        CHECK(cut.slot == i && cut.firstRow == original.firstRow && cut.length == 25);
        for (unsigned j = 0; j < cut.length; ++j) {
            auto row = batch.rows[cut.firstRow + 2 + j];
            CHECK(Clip_Pan_Row(row, original.mode, 13, 32));
            CHECK(!std::memcmp(&row, shoreScratch->spans + cut.offset + j, sizeof(row)));
        }
    }
    // Coordinates, row base and raster mode all contribute to identity.
    auto changedSite = batch.pending[0].command;
    ++changedSite.x;
    CHECK(batch.panRows->Take(0, changedSite).empty());
    changedSite = batch.pending[1].command;
    ++changedSite.firstRow;
    CHECK(batch.panRows->Take(1, changedSite).empty());
    changedSite = batch.pending[2].command;
    changedSite.mode = SceneRasterMode::IndexedSprite;
    CHECK(batch.panRows->Take(2, changedSite).empty());
    CHECK(batch.panRows->Take(3, batch.pending[3].command).size() == 25);
    batch.Prepare_Pan(coastCut, [] { return true; });
    CHECK(!Begin_Terrain_Frame(view, false) && batch.terrain.detachedTiles == 5);
    const auto oldCoast = batch.terrain.id;
    batch.bytes.resize(TerrainHistory::MaxWords+1);
    CHECK(draw(0, 0) && batch.terrain.id != oldCoast && batch.bytes.size() < 512 && verifyShore());
    CHECK(!batch.terrain.plannedTiles && shoreScratch->stream != batch.terrain.id);
    batch.Prepare_Pan(coastCut, [] { return true; });
    CHECK(shoreScratch->stream == batch.terrain.id && batch.terrain.plannedTiles == 5);
    // A shorter copy cannot adopt tags left by the old full viewport.
    CHECK(!Begin_Terrain_Frame(view, false) && batch.terrain.detachedTiles == 5);
    const Rect outside(560, view.Y, 32, 32);
    {
        SpriteCopyScope copy(&composite, outside, &tile, outside);
        CHECK(composite.Blit_From(outside, tile, outside));
        copy.Commit();
    }
    CHECK(!batch.terrain.tile && !batch.terrain.detachedTiles && !batch.terrain.plannedTiles && batch.pending.size() == 5);
    for (const auto& pending : batch.pending) CHECK(!batch.Mirror(pending).surface);
    std::puts("PASS mixed shore, cropped overhang, shared rows, mask lifetime, pan and repacking.");
    std::puts("PASS retained terrain: detach, reattach, packing and mismatched copy bounds.");
    // A flat diamond paints index zero. The overlapping extra skips
    // zero, then a read-only shadow fails at equal Z on both surfaces.
    CHECK(start());
    {
        TerrainBatchScope terrain(&tile);
        TerrainCaptureGuard capture(tile, true);
        auto* pixels = static_cast<unsigned short*>(tile.Lock(view.Top_Left()));
        CHECK(pixels && capture);
        const unsigned short colors[256]{0x1234, 0xf800, 0x07e0};
        const unsigned char extra[]{0, 2, 0, 2};
        art.front() = 0;
        auto* a = reinterpret_cast<unsigned short*>(alpha.Get_Buffer_Offset({40, 0}));
        const TerrainDraw flat{&tile, pixels + 40, tile.Stride(), art.data(), nullptr, nullptr, 0,
            a, view.Width, 0, light, colors, 256, 9};
        CHECK(Try_Queue_Terrain(flat, diamond));
        CHECK(batch.pending.back().command.tint == SpriteRasterCommand::Tile_Material(9));
        art.front() = 1;
        const TerrainDraw edge{&tile, pixels + 68, tile.Stride(), extra, nullptr, nullptr, 0,
            a + 28, view.Width, 0, light, colors, 256};
        CHECK(Try_Queue_Terrain_Extra(edge, {68, view.Y, 4, 1}, 4));
        SpriteBatchScope sprites(&tile);
        SpriteCaptureGuard shadow(tile, true);
        const unsigned char mask[]{255, 255, 0, 255};
        auto* zRow = reinterpret_cast<unsigned short*>(depth.Get_Buffer_Offset({68, 0}));
        zRow[1] = 100;
        zRow[2] = 97;
        zRow[3] = 94;
        SpriteDraw drawShadow{};
        drawShadow.target = {&tile, pixels + 68, zRow, a + 28};
        drawShadow.input.encoded = mask;
        auto& shadowView = drawShadow.view;
        shadowView.x = 68;
        shadowView.y = view.Y;
        shadowView.width = shadowView.indexStride = 4;
        shadowView.height = 1;
        shadowView.pitch = tile.Stride();
        shadowView.depthStride = shadowView.alphaStride = view.Width;
        shadowView.depth.z = 100;
        shadowView.tint = 0x7bef;
        shadowView.mode = SceneRasterMode::ShadowSprite;
        const unsigned char lift[]{0,0,0,9};
        shadowReceiver={mask,lift,sizeof(mask)};
        // A softer caster first, then two equal casters on the same
        // receiver. Both CPU destinations must show one 50% shadow.
        dynamicShadowOpacity=64;
        CHECK(Try_Queue_Sprite(drawShadow));
        dynamicShadowOpacity=128;
        CHECK(Try_Queue_Sprite(drawShadow) && Try_Queue_Sprite(drawShadow));
        shadowReceiver={};
        // A flying SHP can shade the lower receiver at 97 but must not
        // darken the higher one at 94, even with a stronger opacity.
        const unsigned char flying[]{0,0,255,255};
        drawShadow.input.encoded=flying;
        shadowView.depth.z=104+Air_Shadow_Adjust(0,3);
        dynamicShadowOpacity=192;
        CHECK(Try_Queue_Sprite(drawShadow) && tile.Unlock());
        dynamicShadowOpacity=0;
    }
    CHECK(draw(0, 0) && batch.pending.size() == 6);
    CHECK(Replay_Selected({6}, "flat and shadow") && batch.pending.empty());
    constexpr unsigned short expectedRow[]{(0x1234 >> 1) & 0x7bef, 0x07e0, 0x3800, (0x07e0 >> 1) & 0x7bef};
    constexpr unsigned short expectedZ[]{0xffff,100,97,94};
    for (int i = 0; i < 4; ++i) {
        const Point2D p(68 + i, view.Y);
        CHECK(tile.Get_Pixel(p) == expectedRow[i] && composite.Get_Pixel(p) == expectedRow[i]);
        CHECK(*reinterpret_cast<unsigned short*>(depth.Get_Buffer_Offset({p.X, 0})) == expectedZ[i]);
    }
    // A real read of the last diamond between preparation and the pan
    // shortens the valid prefix. Only the left edge may use the old rows.
    CHECK(start());
    {
        const auto prior = terrainPanTotals;
        const Rect source(47, view.Y, 288, view.Height);
        batch.Prepare_Pan(source, [] { return true; });
        CHECK(terrainPanTotals.unavailable == prior.unavailable + 1);
        {
            TerrainBatchScope terrain(&tile);
            TerrainCaptureGuard capture(tile, true);
            auto* pixels = static_cast<unsigned short*>(tile.Lock(view.Top_Left()));
            CHECK(pixels && capture);
            for (int x : {40, 160, 300}) CHECK(captureTile(pixels, x, 100));
            CHECK(tile.Unlock());
        }
        CHECK(draw(0, 0) && batch.terrain.forwarded == 3);
        const Rect to(0, view.Y, source.Width, source.Height);
        batch.Prepare_Pan(source, [] { return false; }, &to);
        CHECK(terrainPanTotals.noTime == prior.noTime + 1 && !batch.terrain.plannedTiles &&
            batch.panCommands.commands.empty());
        batch.Prepare_Pan(source, [] { return true; }, &to);
        CHECK(batch.panCommands.commands.size() == 3 && batch.panCommands.crossings == 2);
        CHECK(batch.terrain.plannedTiles == 3 && batch.panRows && batch.panRows->count == 2);
        CHECK(composite.Get_Pixel({328, view.Y}) == 0x1234);
        CHECK(batch.terrain.plannedTiles == 2 && batch.terrain.forwarded == 2 && batch.pending.size() == 2);
        CHECK(!Begin_Terrain_Frame(view, false) && batch.terrain.detachedTiles == 2);
        CHECK(Pan_Terrain_Frame(to, source) && batch.terrain.recordedTiles == 2);
        CHECK(batch.panCommands.commands.size() == 2 &&
            !std::memcmp(&batch.pending.front().command, &batch.panCommands.commands.front(), sizeof(SpriteRasterCommand)) &&
            !std::memcmp(&batch.pending.back().command, &batch.panCommands.commands.back(), sizeof(SpriteRasterCommand)));
        CHECK(batch.panRows->next == 1 && batch.pending.size() == 2 &&
            batch.pending.front().command.width == 53 && batch.pending.back().command.x == 113);
        CHECK(terrainPanTotals.requested == prior.requested + 3 &&
            terrainPanTotals.prepared == prior.prepared + 1 && terrainPanTotals.reused == prior.reused + 1 &&
            terrainPanTotals.tiles == prior.tiles + 3 && terrainPanTotals.usedTiles == prior.usedTiles + 2 &&
            terrainPanTotals.rows == prior.rows + 2 * TerrainDiamondRows &&
            terrainPanTotals.usedRows == prior.usedRows + TerrainDiamondRows);
        std::puts("PASS live CPU read reduced a staged pan from 3 to 2 tiles/commands and 58 to 29 rows.");
    }
    const auto diamonds = [&](std::initializer_list<int> locations) {
        CHECK(start());
        {
            TerrainBatchScope terrain(&tile);
            TerrainCaptureGuard capture(tile, true);
            auto* pixels = static_cast<unsigned short*>(tile.Lock(view.Top_Left()));
            CHECK(pixels && capture);
            for (const int x : locations) CHECK(captureTile(pixels, x, 100));
            CHECK(tile.Unlock());
        }
        CHECK(draw(0, 0) && batch.terrain.forwarded == locations.size());
        return true;
    };
    {
        // One rejected box before the first survivor, then a late CPU read.
        // An input slot count of three certifies only two dense commands.
        CHECK(diamonds({40, 160, 300, 500}));
        const Rect source(125, view.Y, 410, view.Height), to(0, view.Y, source.Width, source.Height);
        batch.Prepare_Pan(source, [] { return true; }, &to);
        CHECK(batch.terrain.plannedTiles == 4 && batch.panCommands.commands.size() == 3);
        CHECK(composite.Get_Pixel({528, view.Y}) == 0x1234 && batch.terrain.plannedTiles == 3);
        CHECK(!Begin_Terrain_Frame(view, false) && Pan_Terrain_Frame(to, source));
        CHECK(batch.pending.size() == 2 && batch.terrain.recordedTiles == 2 && batch.panCommands.commands.size() == 2);
        CHECK(batch.panCommands.commands[0].x == 35 && batch.panCommands.commands[1].x == 175);
    }
    {
        // The tiny top-right corner of the middle diamond has no colored
        // pixels, despite an intersecting rectangle. The suffix must remain
        // in order on the ordinary path, never use the missing diamond.
        CHECK(diamonds({160, 40, 300}));
        const Rect source(97, view.Y, 288, 1), to(0, view.Y, source.Width, source.Height);
        batch.Prepare_Pan(source, [] { return true; }, &to);
        CHECK(batch.panCommands.commands.size() == 3 && batch.panCommands.crossings == 3);
        CHECK(!Begin_Terrain_Frame(view, false) && Pan_Terrain_Frame(to, source));
        CHECK(batch.pending.size() == 2 && batch.terrain.recordedTiles == 1 && batch.panCommands.commands.size() == 1);
        CHECK(batch.pending[1].command.x == 203 && batch.panCommands.commands.front().x == 63 &&
            !std::memcmp(&batch.pending.front().command, &batch.panCommands.commands.front(), sizeof(SpriteRasterCommand)));
    }
    {
        // A new target, even for the exact prepared source, changes every
        // position. Geometry and row clips remain independently reusable.
        CHECK(diamonds({40, 160, 300}));
        const Rect source(47, view.Y, 288, view.Height), to(0, view.Y, source.Width, source.Height);
        batch.Prepare_Pan(source, [] { return true; }, &to);
        CHECK(!Begin_Terrain_Frame(view, false) && Pan_Terrain_Frame(to + Point2D(9, 0), source));
        CHECK(!batch.terrain.recordedTiles && batch.panRows->next == 2 && batch.pending[1].command.x == 122);
    }
    std::puts("PASS independent TMP dense prefix: discarded boxes, late read, transparent middle cut and destination mismatch.");
    CHECK(start());
    {
        TerrainBatchScope terrain(&tile);
        TerrainCaptureGuard capture(tile, true);
        auto* pixels = static_cast<unsigned short*>(tile.Lock(view.Top_Left()));
        CHECK(pixels && capture);
        for (int i = 0; i < 15215; ++i) CHECK(captureTile(pixels, 40, i));
        CHECK(tile.Unlock());
    }
    CHECK(draw(0, 0) && batch.pending.size() == 15215 && batch.rows.size() == TerrainDiamondRows);
    // All of these draws use the same diamond. Verify the large block is
    // bounded, and append refusal preserves all earlier values and offsets.
    {
        const Rect source(0, view.Y, view.Width - 8, view.Height), to(8, view.Y, source.Width, source.Height);
        batch.Prepare_Pan(source, [] { return true; }, &to);
        auto& block = batch.panCommands;
        CHECK(block.commands.size() == 15215 && block.commands.capacity() <= TerrainPanCommands::MaxCapacity);
        CHECK(block.commands.front().x == 48 && block.commands.back().x == 48 && batch.pending.back().command.x == 40);
        const auto* storage = block.commands.data();
        unsigned polls = 0;
        batch.Prepare_Pan(source, [&] { return ++polls == 1; }, &to);
        CHECK(polls == 2 && block.commands.size() == TerrainPanEdges<Rect>::Chunk && block.commands.data() == storage);
        auto impure = batch.pending.front();
        impure.afterWorld = true;
        CHECK(!block.Append(impure, false));
        impure.afterWorld = false;
        impure.actorPass = YR::ECS::ActorPass::Body;
        CHECK(!block.Append(impure, false));
        impure.actorPass = YR::ECS::ActorPass::None;
        impure.command.voxelY = SpriteRasterCommand::MaterializedLight;
        CHECK(impure.command.Light_Only() && !block.Append(impure, false) && block.commands.size() == 128);
        CHECK(!block.Matches(batch.terrain, batch.world + 1, batch.capture) &&
            !block.Matches(batch.terrain, batch.world, {batch.world, 999}));
        std::printf("PASS staged TMP commands: 15215 values, 128 on timeout, identity and light/actor cutoffs, %zu bytes fixed + %zu allocated.\n",
            sizeof(TerrainPanCommands), block.commands.capacity()*sizeof(SpriteRasterCommand));
    }
    // 256 geometric candidates but only 64 cuts of 16 rows can be staged.
    // Pure vertical trimming reuses the source, and both row limits must
    // preserve the exact same geometry prefix on a partial preparation.
    batch.Prepare_Pan(Rect(53, view.Y, 32, 16), [] { return true; });
    CHECK(batch.terrain.plannedTiles == 256 && batch.panRows && batch.panRows->count == 64 &&
        batch.panRows->used == 1024 && batch.rows.size() == TerrainDiamondRows);
    batch.Prepare_Pan(Rect(53, view.Y, 32, 29), [] { return true; });
    CHECK(batch.terrain.plannedTiles == 256 && batch.panRows->count == 35 && batch.panRows->used == 1015);
    batch.Prepare_Pan(Rect(0, view.Y+4, view.Width, 8), [] { return true; });
    CHECK(batch.terrain.plannedTiles == 256 && !batch.panRows->count && !batch.panRows->used);
    std::printf("PASS pan rows: mixed coast, source checks, shared input, interrupted work, repack, "
        "64 cuts, 1024 rows, %zu bytes on demand.\n", sizeof(TerrainPanRows));
    // Model a wide retained view with partial sharing and a retired prefix.
    // Time background copy + retention only, never assert a machine-specific limit.
    CHECK(!Begin_Terrain_Frame(view, false));
    const auto wideId = batch.terrain.id;
    const auto tileRows = batch.rows;
    const auto tileWords = batch.bytes;
    CHECK(tileWords.size() == 2 * TerrainDiamondBytes / sizeof(unsigned));
    constexpr unsigned variants = 3500, spans = 7200;
    batch.rows.resize(60000);
    batch.bytes.resize(600000);
    for (unsigned i = 0; i < variants; ++i)
        batch.bytes.insert(batch.bytes.end(), tileWords.begin(), tileWords.end());
    for (unsigned i = 0; i < spans; ++i) {
        const auto delta = unsigned((600000 + (i % variants) * tileWords.size()) * sizeof(unsigned));
        for (auto row : tileRows) {
            row.rleOffset += delta;
            row.depthOffset += delta;
            batch.rows.push_back(row);
        }
    }
    for (unsigned i = 0; i < batch.pending.size(); ++i)
        batch.pending[i].command.firstRow = 60000 + (i % spans) * TerrainDiamondRows;
    CHECK(batch.terrain.Pressure(batch) == (TerrainHistory::Rows | TerrainHistory::Words));
    LARGE_INTEGER before, after, frequency;
    QueryPerformanceFrequency(&frequency);
    QueryPerformanceCounter(&before);
    CHECK(draw(0, 0));
    QueryPerformanceCounter(&after);
    CHECK(batch.terrain.id != wideId && batch.rows.size() == spans * TerrainDiamondRows);
    CHECK(batch.bytes.size() == variants * tileWords.size() && batch.pending.back().command.firstRow ==
        (15214 % spans) * TerrainDiamondRows);
    std::printf("Repacked 15215 draws, %zu rows, %zu words with forwarding in %.3f ms.\n",
        batch.rows.size(), batch.bytes.size(), 1000.0 * (after.QuadPart - before.QuadPart) / frequency.QuadPart);
    CHECK(!Begin_Terrain_Frame(view, false));
    const auto seed = batch.pending.front();
    TerrainHistory testBudget{};
    testBudget.recordedTiles = testBudget.plannedTiles = testBudget.detachedTiles = testBudget.forwarded = 12;
    CHECK(testBudget.Reusable_Commands(true) == 12);
    testBudget.firstResolvedWater = 7;
    testBudget.firstResolvedTile = 5;
    CHECK(testBudget.Reusable_Commands(true, true) == 5 && testBudget.Reusable_Commands(false, true) == 12);
    CHECK(testBudget.Reusable_Commands(true) == 7 && testBudget.Reusable_Commands(false) == 12);
    testBudget.Changed_From(3);
    CHECK(testBudget.plannedTiles == 3 && testBudget.detachedTiles == 3 && testBudget.recordedTiles == 3);
    CHECK(testBudget.Reusable_Commands(true) == 3 && testBudget.Reusable_Commands(false) == 3);
    testBudget.initialCommands=500;
    CHECK(testBudget.GrowthLimit()==1024);
    testBudget.initialCommands=2700;
    CHECK(testBudget.GrowthLimit()==1350);
    testBudget.New_Stream();
    CHECK(testBudget.GrowthLimit()==1350 && !testBudget.recordedTiles);
    CHECK(batch.terrain.GrowthLimit()==TerrainHistory::MaxExtraCommands);
    batch.pending.resize(batch.terrain.initialCommands + TerrainHistory::MaxExtraCommands, seed);
    CHECK(!batch.terrain.Pressure(batch));
    batch.pending.push_back(seed);
    CHECK(batch.terrain.Pressure(batch) == TerrainHistory::Growth);
    batch.terrain.Save(batch, &tile, &composite, view);
    CHECK(!batch.terrain.tile);
    CHECK(start() && visible.Fill(0x4321));
    unsigned short edited[256]{};
    Store_Table(edited, 256);
    {
        TerrainBatchScope terrain(&tile);
        TerrainCaptureGuard capture(tile, true);
        auto* pixels = static_cast<unsigned short*>(tile.Lock(view.Top_Left()));
        CHECK(pixels && capture);
        const unsigned char indices[]{1, 0, 2, 2, 1, 2};
        const unsigned short shades[256]{}, palette[256]{0, 0xf800, 0x07e0};
        const TerrainDraw cmd{&tile, pixels, tile.Stride(), indices, nullptr, nullptr, 0,
            reinterpret_cast<unsigned short*>(Shroud_Offset(alpha, {0, 0}, 3, 2, true)),
            view.Width, 0, shades, palette, 256};
        CHECK(Try_Queue_Terrain_Extra(cmd, {0, view.Y, 3, 2}, 3));
        // Simulate retired draws between live commands. Subsequent diamonds
        // share descriptors and have separate byte and depth ranges.
        batch.rows.resize(batch.rows.size() + 80);
        batch.bytes.resize(batch.bytes.size() + 512);
        CHECK(captureTile(pixels, 40, 100) && captureTile(pixels, 105, 200));
        CHECK(batch.pending[1].command.firstRow == batch.pending[2].command.firstRow);
        z.back() = 9;
        CHECK(captureTile(pixels, 170, 300));
        art.front() = 2;
        CHECK(captureTile(pixels, 235, 400) && captureTile(pixels, 300, 500, true));
        CHECK(batch.rows.size() == 82 + 4 * TerrainDiamondRows && tile.Unlock());
    }
    CHECK(draw(0, 0));
    const Rect world(0, 0, 632, 600);
    {
        SpriteCopyScope copy(&visible, world, &composite, world);
        CHECK(copy.Copy_Visible_Base());
        copy.Commit();
    }
    std::vector<unsigned> expected(800 * 600, 0xffff4321u);
    for (int y = 0; y < world.Height; ++y) std::fill_n(expected.data() + y * 800, world.Width, 0xffff0000u);
    const unsigned colors[]{0xfffff800u, 0xffff0000u, 0xffff07e0u, 0xffff07e0u, 0xfffff800u, 0xffff07e0u};
    std::copy_n(colors, 3, &expected[16 * 800]);
    std::copy_n(colors + 3, 3, &expected[17 * 800]);
    for (int i = 0; i < 5; ++i) {
        for (int y = 0; y < TerrainDiamondRows; ++y) {
            const auto row = diamond.rows[y];
            const auto x = 40 + 65 * i + row.firstColumn + (i == 4 && y == TerrainDiamondRows - 1);
            for (unsigned k = 0; k < row.pixelCount; ++k) {
                const auto offset = row.sourceOffset + k;
                const unsigned depthValue = 100 * (i + 1) + (i >= 2 && offset == TerrainDiamondBytes - 1 ? 9 : 7);
                expected[(view.Y + y) * 800 + x + k] = (depthValue << 16) | (i >= 3 && !offset ? 0x4321 : 0x1234);
            }
        }
    }
    Dx11SpriteRaster raster;
    CHECK(published.terrain == 6 && Compare_GPU(raster, device, context, expected, true));
    const auto oldPrefix = published.prefix;
    CHECK(oldPrefix.id && !Begin_Terrain_Frame(view, false));
    batch.rows.resize(TerrainHistory::MaxRows + 1);
    batch.bytes.resize(TerrainHistory::MaxWords + 1);
    const auto palettes = batch.lookups.size() - 1;
    for (unsigned i = 1; i <= TerrainHistory::MaxLookups; ++i) {
        edited[1] = static_cast<unsigned short>(i);
        Store_Table(edited, 256);
    }
    CHECK(batch.terrain.Pressure(batch) == (TerrainHistory::Rows | TerrainHistory::Words | TerrainHistory::Lookups));
    CHECK(draw(0, 0) && batch.terrain.id != oldPrefix.id && !batch.terrain.publishedPrefix);
    CHECK(batch.lookups.size() == palettes && batch.tables.size() == palettes * 256);
    CHECK(batch.rows.size() == 2 + 4 * TerrainDiamondRows && batch.bytes.size() < oldPrefix.words);
    CHECK(batch.pending[1].command.firstRow == 2 && batch.pending[2].command.firstRow == 2);
    CHECK(!Begin_Terrain_Frame(view, false));
    const auto packedId = batch.terrain.id;
    for (unsigned i = 1; i <= TerrainHistory::MaxLookups; ++i) {
        edited[1] = static_cast<unsigned short>(i);
        Store_Table(edited, 256);
    }
    CHECK(batch.terrain.Pressure(batch) == TerrainHistory::Lookups);
    CHECK(draw(0, 0) && batch.terrain.id != packedId && batch.lookups.size() == palettes);
    // The impulse belongs to this publication only, outside the retained
    // terrain prefix. Neither the off-screen hit nor a CPU replay paints it.
    waterCamera = {32, 48, 0, 1, 0, true, 120};
    waterImpacts.Add(100, 68, 100, 96);
    waterImpacts.Add(3000, 2000, 400, 96);
    // A point light over black terrain must stay outside the reusable prefix.
    // A second light wholly inside the sidebar must not reach the GPU.
    localLights.Configure(true, 1);
    localLights.Begin(120);
    localLights.Animation(400, 250, 0, 26, false, false, 0, 10);
    localLights.Animation(750, 250, 0, 26, false, false, 0, 10);
    {
        SpriteCopyScope copy(&visible, world, &composite, world);
        CHECK(copy.Copy_Visible_Base());
        copy.Commit();
    }
    waterImpacts.Clear();
    waterCamera = {};
    localLights.Configure(false, 1);
    CHECK(published.commands.size() == published.terrain + 2);
    CHECK(published.commands[published.terrain].mode == SceneRasterMode::LocalLight);
    const auto& ripple = published.commands.back();
    CHECK(ripple.mode == SceneRasterMode::WaterWake && ripple.baseZ == 68 && ripple.shadeOffset == 20 &&
        ripple.paletteOffset == 52 && ripple.tint == 127 && ripple.y == view.Y);
    CHECK(published.prefix.id == batch.terrain.id && Compare_GPU(raster, device, context, expected, true));
    // Retain a real dry tile on each side of two water markers. A change
    // in Z at the same location must also survive. Only the final dry
    // marker is eligible to fold into subsequent copies and an equal paint.
    CHECK(!Begin_Terrain_Frame(view, false) && batch.pending.size() == 6);
    const auto paint = batch.pending[1];
    auto marker = paint;
    marker.command.voxelY = SpriteRasterCommand::MaterializedLight;
    auto water = marker, changed = marker, rejected = paint;
    water.command.tint = 9u << 16;
    changed.command.baseZ += 2;
    ++rejected.command.baseZ;
    batch.pending.insert(batch.pending.end(), {marker, water, water, changed, marker, rejected});
    const auto publishTerrain = [&] {
        SpriteCopyScope copy(&visible, world, &composite, world);
        CHECK(copy.Copy_Visible_Base());
        copy.Commit();
        return true;
    };
    CHECK(draw(0, 0) && publishTerrain() && batch.terrain.publishedPrefix == 12);
    CHECK(Compare_GPU(raster, device, context, expected, true));
    const auto prior = published.prefix;
    CHECK(!Begin_Terrain_Frame(view, false));
    batch.pending.insert(batch.pending.end(), batch.terrain.GrowthLimit(), marker);
    batch.pending.push_back(paint);
    CHECK(batch.terrain.Pressure(batch) == TerrainHistory::Growth);
    CHECK(draw(0, 0) && batch.pending.size() == 12 && batch.terrain.publishedPrefix == 10);
    CHECK(batch.terrain.firstResolvedWater == 7 && batch.terrain.initialCommands == 6);
    CHECK(batch.pending[6].command.Light_Only() && batch.pending[7].command.tint == water.command.tint &&
        batch.pending[8].command.tint == water.command.tint && batch.pending[9].command.baseZ == changed.command.baseZ &&
        batch.pending[10].command.baseZ == rejected.command.baseZ && !batch.pending[10].retainTerrainMaterial &&
        batch.pending[11].retainTerrainMaterial && !batch.pending[11].command.Light_Only());
    CHECK(publishTerrain() && published.prefix.id == prior.id && published.prefix.commandId != prior.commandId);
    CHECK(Compare_GPU(raster, device, context, expected, true));
    Release_Sprite_Device();
    Dx11SpriteRaster rebuilt;
    CHECK(Compare_GPU(rebuilt, device, context, expected, true));
    CHECK(visible.Get_Pixel({1, 17}) == 0xf800 && composite.Get_Pixel({2, 16}) == 0x07e0);
    CHECK(visible.Get_Pixel({68, view.Y}) == 0x1234 && composite.Get_Pixel({263, view.Y}) == 0x4321);
    CHECK(composite.Get_Pixel({133, view.Y}) == 0x1234 &&
        *reinterpret_cast<unsigned short*>(depth.Get_Buffer_Offset({133, 0})) == 207);
    // A CPU read after disabling ground effects must keep the inherited
    // material, but should not retain other paints or write a second time.
    CHECK(!surfaceSettings.Ground() && Replay_Selected({batch.pending.size()}, "folded terrain"));
    CHECK(batch.pending.size() == 5 && batch.pending.back().retainTerrainMaterial &&
        batch.pending.back().command.Light_Only());
    CHECK(!Begin_Terrain_Frame(view, false));
    // One redundant marker would just fit. Insufficient headroom must
    // preserve the exact pending stream and take the usual full redraw.
    const auto over = batch.terrain.initialCommands + batch.terrain.GrowthLimit() + 1;
    batch.pending.resize(over, paint);
    {
        SpriteCopyScope copy(&composite, view, &tile, view);
        CHECK(copy.Copy_Terrain_Base() || composite.Blit_From(view, tile, view));
        copy.Commit();
    }
    CHECK(!batch.terrain.tile && batch.pending.size() == over && batch.pending[4].command.Light_Only() &&
        !batch.pending[5].retainTerrainMaterial && Begin_Terrain_Frame(view, false));

    // CPU access leaves TMP and SHP material records interleaved. Repeated
    // clips have fresh row numbers, even when they address the same samples.
    CHECK(start());
    art.fill(1);
    z.fill(7);
    {
        TerrainBatchScope terrain(&tile);
        TerrainCaptureGuard capture(tile, true);
        auto* pixels = static_cast<unsigned short*>(tile.Lock(view.Top_Left()));
        CHECK(pixels && capture && captureTile(pixels, 40, 100) && tile.Unlock());
    }
    CHECK(draw(0, 0) && publishTerrain());
    for (int y = 0; y < world.Height; ++y) std::fill_n(expected.data() + y * 800, world.Width, 0xffff0000u);
    for (int y = 0; y < TerrainDiamondRows; ++y) {
        const auto& row = diamond.rows[y];
        std::fill_n(expected.data() + (view.Y + y) * 800 + 40 + row.firstColumn, row.pixelCount, 0x006b1234u);
    }
    CHECK(Compare_GPU(rebuilt, device, context, expected, true));
    CHECK(!Begin_Terrain_Frame(view, false) && batch.pending.size() == 1);
    // Repeated no-Z material samples can exhaust both the command and
    // storage budgets in the same frame. Keep the original real draw.
    {
        const auto stream = batch.terrain.id;
        auto flat = batch.pending.front();
        flat.command.mode = SceneRasterMode::Terrain;
        flat.command.depthWrite = 0;
        flat.command.voxelY = SpriteRasterCommand::MaterializedLight;
        flat.target.depth = nullptr;
        flat.command.firstRow = unsigned(batch.rows.size());
        const auto original = batch.rows;
        for (auto row : original) {
            row.depthOffset = SpriteRasterRow::FlatDepth;
            batch.rows.push_back(row);
        }
        batch.pending.insert(batch.pending.end(), batch.terrain.GrowthLimit() + 1, flat);
        batch.rows.resize(TerrainHistory::MaxRows + 1);
        CHECK(batch.terrain.Pressure(batch) == (TerrainHistory::Growth | TerrainHistory::Rows));
        CHECK(draw(0, 0) && batch.terrain.tile == &tile && batch.terrain.id != stream);
        CHECK(batch.pending.size() == 2 && batch.rows.size() == 2 * TerrainDiamondRows &&
            !batch.pending.front().command.Light_Only() && batch.pending.back().command.Light_Only());
        CHECK(publishTerrain() && Compare_GPU(rebuilt, device, context, expected, true));
        CHECK(!Begin_Terrain_Frame(view, false));
        std::puts("PASS flat TMP receiver folding under simultaneous row and growth pressure.");
    }
    // Restart with the original one-command scene for the interleaved case.
    CHECK(start());
    {
        TerrainBatchScope terrain(&tile);
        TerrainCaptureGuard capture(tile, true);
        auto* pixels = static_cast<unsigned short*>(tile.Lock(view.Top_Left()));
        CHECK(pixels && capture && captureTile(pixels, 40, 100) && tile.Unlock());
    }
    CHECK(draw(0, 0) && publishTerrain() && !Begin_Terrain_Frame(view, false));
    const auto interleavedId = batch.terrain.id;
    auto dry = batch.pending.front();
    dry.command.voxelY = SpriteRasterCommand::MaterializedLight;
    const auto spansCopy = batch.rows;
    CHECK(spansCopy.size() == TerrainDiamondRows);
    auto duplicate = dry, different = dry;
    duplicate.command.firstRow = unsigned(batch.rows.size());
    batch.rows.insert(batch.rows.end(), spansCopy.begin(), spansCopy.end());
    different.command.firstRow = unsigned(batch.rows.size());
    batch.rows.insert(batch.rows.end(), spansCopy.begin(), spansCopy.end());
    ++batch.rows.back().firstColumn; // Same position, different coverage in the last span.
    auto body = dry;
    body.command = {68, view.Y, 1, 1, unsigned(batch.rows.size()), dry.command.shadeOffset,
        dry.command.paletteOffset, 107, 0, SceneRasterMode::IndexedSprite, 1};
    body.target.pixels += 28;
    body.target.depth += 28;
    body.target.alpha += 28;
    batch.rows.push_back({spansCopy.front().rleOffset, 1, SpriteRasterRow::FlatDepth, 107});
    auto receiver = body;
    receiver.command.voxelX = SpriteRasterCommand::MaterializedLight;
    // Only a resolved SHP may be crossed. A real sprite is a barrier even
    // when it happens to fail the depth test in this particular frame.
    auto changedBody = receiver;
    changedBody.command.firstRow = unsigned(batch.rows.size());
    batch.rows.push_back({unsigned(batch.bytes.size() * 4), 1, SpriteRasterRow::FlatDepth, 107});
    batch.bytes.push_back(2); // Same bounds and palette, different index.
    batch.pending.insert(batch.pending.end(), {dry, receiver, different, changedBody, dry, body});
    constexpr unsigned repetitions = 520;
    for (unsigned i = 0; i < repetitions; ++i) {
        batch.pending.push_back(i % 2 ? duplicate : dry);
        batch.pending.push_back(receiver);
    }
    CHECK(batch.terrain.Pressure(batch) == TerrainHistory::Growth);
    CHECK(draw(0, 0) && batch.terrain.id == interleavedId && batch.terrain.initialCommands == 1);
    CHECK(batch.pending.size() == 9 && batch.terrain.publishedPrefix == 1);
    CHECK(batch.pending[1].command.Light_Only() && batch.pending[3].command.firstRow == different.command.firstRow &&
        batch.pending[5].command.Light_Only() && !batch.pending[6].command.Light_Only());
    CHECK(batch.pending[2].command.firstRow == receiver.command.firstRow &&
        batch.pending[4].command.firstRow == changedBody.command.firstRow &&
        batch.pending[7].command.firstRow == duplicate.command.firstRow &&
        batch.pending[8].command.firstRow == receiver.command.firstRow);
    CHECK(publishTerrain() && Compare_GPU(rebuilt, device, context, expected, true));

    // Clipped RLE records also duplicate the encoded bytes and Z shape.
    // Preserve distinct depth samples and both sides of a real TMP paint.
    CHECK(!Begin_Terrain_Frame(view, false));
    const auto rle = [&](unsigned char zSample) {
        auto d = receiver;
        d.command.mode = SceneRasterMode::LitSprite;
        d.command.firstRow = unsigned(batch.rows.size());
        const unsigned index = unsigned(batch.bytes.size() * 4);
        batch.bytes.push_back(1);
        batch.bytes.push_back(zSample);
        batch.rows.push_back({index, 1, index + 4, 107});
        return d;
    };
    const auto flat = rle(0), raised = rle(1), copy = rle(0);
    const auto tilePaint = batch.pending.front();
    batch.pending.insert(batch.pending.end(), {flat, raised, copy, tilePaint});
    for (unsigned i = 0; i < repetitions; ++i)
        batch.pending.insert(batch.pending.end(), {flat, copy});
    CHECK(batch.terrain.Pressure(batch) == TerrainHistory::Growth && draw(0, 0));
    // The equal tile paint also inherits the earlier dry marker at slot 7.
    CHECK(batch.pending.size() == 13 && batch.pending[7].command.firstRow == receiver.command.firstRow &&
        batch.pending[8].command.firstRow == flat.command.firstRow && batch.pending[9].command.firstRow == raised.command.firstRow &&
        batch.pending[10].command.firstRow == copy.command.firstRow && !batch.pending[11].command.Light_Only() &&
        batch.pending[11].retainTerrainMaterial && batch.pending[12].command.firstRow == copy.command.firstRow);
    CHECK(publishTerrain() && Compare_GPU(rebuilt, device, context, expected, true));

    // A measured wall has a separate gain/height plane. A one-byte height
    // change must survive even with the same image, Z, tint and measurement.
    CHECK(!Begin_Terrain_Frame(view, false));
    const auto beforeWalls = batch.pending.size();
    const auto wall = [&](unsigned height) {
        auto d = receiver;
        d.command.lightStride = SpriteRasterCommand::PairedLight | SpriteRasterCommand::MeasureOnly | 2u;
        d.command.lightOffset = unsigned(batch.bytes.size() * 4);
        batch.bytes.push_back(128u | (height << 8));
        return d;
    };
    const auto low = wall(45), high = wall(46), lowCopy = wall(45);
    batch.pending.insert(batch.pending.end(), {low, high});
    for (unsigned i = 0; i < repetitions; ++i)
        batch.pending.insert(batch.pending.end(), {low, lowCopy});
    CHECK(batch.terrain.Pressure(batch) == TerrainHistory::Growth && draw(0, 0));
    CHECK(batch.terrain.tile && batch.pending.size() == beforeWalls + 3 &&
        batch.pending[beforeWalls].command.lightOffset == low.command.lightOffset &&
        batch.pending[beforeWalls + 1].command.lightOffset == high.command.lightOffset &&
        batch.pending.back().command.lightOffset == lowCopy.command.lightOffset);
    CHECK(publishTerrain() && Compare_GPU(rebuilt, device, context, expected, true));

    // Dry overhangs have transparent holes and fresh source spans. Cross a
    // resolved extra, never its actual paint or a shore marker. The clipped
    // span starts at column one but each Z array starts at its own offset.
    CHECK(!Begin_Terrain_Frame(view, false));
    const auto beforeExtras = batch.pending.size();
    const auto overhang = [&](unsigned index, unsigned sample) {
        auto d = body;
        d.command.mode = SceneRasterMode::TerrainExtraDepth;
        d.command.voxelY = SpriteRasterCommand::MaterializedLight;
        d.command.width = 3;
        d.command.baseZ = 100;
        d.command.firstRow = unsigned(batch.rows.size());
        const unsigned offset = unsigned(batch.bytes.size() * 4);
        batch.bytes.push_back(index << 8);
        batch.bytes.push_back(sample << 8);
        batch.rows.push_back({offset, 2, offset + 4, 0, 0, 1, 2});
        return d;
    };
    auto extraPaint = overhang(0, 0), coast = dry;
    extraPaint.command.voxelY = 0;
    coast.command.tint = SpriteRasterCommand::Tile_Material(10);
    const auto edge = overhang(1, 7), edgeCopy = overhang(1, 7);
    const auto altIndex = overhang(2, 7), altZ = overhang(1, 8);
    batch.pending.insert(batch.pending.end(), {extraPaint, edge, altIndex, altZ, edge, coast, edge, extraPaint});
    for (unsigned i = 0; i < repetitions / 2; ++i)
        batch.pending.insert(batch.pending.end(), {dry, edge, duplicate, edgeCopy});
    CHECK(batch.terrain.Pressure(batch) == TerrainHistory::Growth && draw(0, 0));
    CHECK(batch.pending.size() == beforeExtras + 10 &&
        batch.pending[beforeExtras + 2].command.firstRow == altIndex.command.firstRow &&
        batch.pending[beforeExtras + 3].command.firstRow == altZ.command.firstRow &&
        batch.pending[beforeExtras + 5].command.Water_Material() &&
        !batch.pending[beforeExtras + 7].command.Light_Only() &&
        batch.pending[beforeExtras + 8].command.firstRow == duplicate.command.firstRow &&
        batch.pending.back().command.firstRow == edgeCopy.command.firstRow);
    CHECK(publishTerrain() && Compare_GPU(rebuilt, device, context, expected, true));

    // A distant sprite cannot affect the diamond. Interleave so that
    // no two markers are adjacent and the old global barrier would drop
    // the entire viewport. An actual overlap, a facade in the same column
    // and an unrelated wet tile must still separate identical markers.
    CHECK(!Begin_Terrain_Frame(view, false));
    const auto beforeLocal = batch.pending.size();
    auto farBody = body, facade = body, wet = coast;
    farBody.command.x += 192;
    farBody.target.pixels += 192;
    farBody.target.depth += 192;
    farBody.target.alpha += 192;
    facade.command.y += 128;
    facade.target.pixels += 128 * (tile.Stride() / 2);
    facade.target.depth += 128 * view.Width;
    facade.target.alpha += 128 * view.Width;
    facade.command.Set_Water_Line(0);
    // Keep the real footprints, with a transparent index, so the image
    // reference stays unchanged even on CPU replay and device recovery.
    facade.command.firstRow = farBody.command.firstRow = unsigned(batch.rows.size());
    batch.rows.push_back({unsigned(batch.bytes.size() * 4), 1, SpriteRasterRow::FlatDepth, 107});
    batch.bytes.push_back(0);
    wet.command.x += 192;
    wet.target.pixels += 192;
    wet.target.depth += 192;
    wet.target.alpha += 192;
    batch.pending.insert(batch.pending.end(), {coast, dry, body, duplicate, facade, dry, wet, duplicate});
    for (unsigned i = 0; i < repetitions; ++i)
        batch.pending.insert(batch.pending.end(), {farBody, i % 2 ? duplicate : dry});
    batch.pending.push_back(tilePaint);
    CHECK(batch.terrain.Pressure(batch) == TerrainHistory::Growth && draw(0, 0));
    CHECK(batch.pending.size() == beforeLocal + 8 + repetitions &&
        batch.pending[beforeLocal + 1].command.firstRow == dry.command.firstRow &&
        batch.pending[beforeLocal + 3].command.firstRow == duplicate.command.firstRow &&
        batch.pending[beforeLocal + 5].command.firstRow == dry.command.firstRow &&
        batch.pending[beforeLocal + 6].command.Water_Material() && batch.pending.back().retainTerrainMaterial);
    for (unsigned i = 0; i < repetitions; ++i)
        CHECK(batch.pending[beforeLocal + 7 + i].command.x == farBody.command.x);
    CHECK(publishTerrain() && Compare_GPU(rebuilt, device, context, expected, true));
    Release_Sprite_Device();
    Dx11SpriteRaster localRaster;
    CHECK(Compare_GPU(localRaster, device, context, expected, true));
    std::puts("PASS local terrain blockers, reflected columns, shore barrier and equal clipped rows.");

    // An otherwise identical SHP bound to another Z sample must still
    // invalidate the retained mapping on the tile -> composite copy.
    CHECK(!Begin_Terrain_Frame(view, false));
    auto foreign = low;
    const auto beforeForeign = batch.pending.size();
    ++foreign.target.depth;
    batch.pending.push_back(foreign);
    batch.pending.insert(batch.pending.end(), batch.terrain.GrowthLimit(), lowCopy);
    {
        SpriteCopyScope scope(&composite, view, &tile, view);
        CHECK(scope.Copy_Terrain_Base() || composite.Blit_From(view, tile, view));
        scope.Commit();
    }
    CHECK(!batch.terrain.tile && batch.pending.size() == beforeForeign + 2 &&
        batch.pending[beforeForeign].target.depth == foreign.target.depth);
    CHECK(Replay_Selected({batch.pending.size()}, "interleaved markers"));
    CHECK(tile.Get_Pixel({68, view.Y}) == 0x1234 && composite.Get_Pixel({68, view.Y}) == 0x1234 &&
        *reinterpret_cast<unsigned short*>(depth.Get_Buffer_Offset({68, 0})) == 107);
    std::puts("PASS interleaved receivers, dry overhangs, equivalent spans, coverage and sprite barriers.");
    CHECK(start() && tile.Put_Pixel(point, 0x07e0) && draw(1, 0x07e0));
    {
        SpriteCopyScope copy(&visible, world, &composite, world);
        CHECK(copy.Copy_Visible_Base());
        copy.Commit();
    }
    CHECK(published.commands.size() == published.terrain);
    CHECK(start(true) && draw(1, 0));
    auto* alias = static_cast<unsigned short*>(tile.Lock(point));
    CHECK(alias && tile.Unlock() && start());
    *alias = 0xabcd;
    CHECK(draw(view.Width * view.Height, *alias));
    Clear_Batch();
    batch.frameActive = false;
    TileSurface = VisibleSurface = CompositeSurface = nullptr;
    DepthBuffer = nullptr;
    AlphaBuffer = nullptr;
    return true;
}

// Same 632 x 568 software transfer as the 800 x 600 tactical pass, then a
// misaligned subview of an odd-stride surface. No device or presenter mocks.
bool Check_Background_Blit(int width, const Rect& area)
{
    Clear_Batch();
    batch.frameActive = false;
    DSurface tile(width, 600), composite(width, 600);
    ZBuffer depth(area);
    ABuffer alpha(area);
    TileSurface = &tile;
    CompositeSurface = &composite;
    DepthBuffer = &depth;
    AlphaBuffer = &alpha;
    CHECK(tile.Fill(Background) && composite.Fill(0));
    const auto point = area.Top_Left() + Point2D(1, 2);
    const bool sparse = width != 800;
    if (sparse) CHECK(tile.Put_Pixel(point, 0xf800));
    batch.frameActive = true;
    const auto begin = [&](bool force = true) {
        CHECK(Begin_Terrain_Frame(area, force));
        CHECK(depth.Fill(0xffff) && alpha.Fill(127));
        return true;
    };
    const auto blit = [&](unsigned expected) {
        SurfaceWork work;
        surfaceWork = &work;
        SpriteCopyScope copy(&composite, area, &tile, area);
        const bool ok = copy.Copy_Terrain_Base() || composite.Blit_From(area, tile, area);
        if (ok) copy.Commit();
        surfaceWork = nullptr;
        if (work.blit.pixels != expected)
            std::fprintf(stderr, "Redraw expected %u software pixels, got %zu\n", expected, work.blit.pixels);
        CHECK(ok && work.blit.pixels == expected && work.blit.calls == (expected != 0));
        return true;
    };
    const unsigned full = unsigned(area.Width * area.Height);
    CHECK(begin() && blit(full));
    {
        DSurface visible(width, 600);
        VisibleSurface = &visible;
        const auto publish = [&](unsigned visited) {
            CHECK(Try_Queue_Fill(*CompositeSurface, {area.X + 30, area.Y, 1, 1}, 0x1234));
            SurfaceWork work;
            surfaceWork = &work;
            SpriteCopyScope copy(&visible, area, CompositeSurface, area);
            const bool ok = copy.Copy_Visible_Base();
            surfaceWork = nullptr;
            CHECK(ok && work.visibleCopy.pixels == visited && !work.blit.pixels);
            copy.Commit();
            return true;
        };
        const auto pan = [&](int dx, unsigned probe, unsigned span) {
            CHECK(!Begin_Terrain_Frame(area, false));
            Set_Scene_Pan(dx, 0);
            const Point2D delta(dx, 0);
            const auto src = Intersect(area, area - delta);
            SurfaceWork work;
            surfaceWork = &work;
            CHECK(Pan_Terrain_Frame(src + delta, src));
            depth.Pan(-dx, 0, 0xffff);
            alpha.Pan(-dx, 0, 127);
            auto* old = CompositeSurface;
            CompositeSurface = static_cast<DSurface*>(TileSurface);
            TileSurface = old;
            SpriteCopyScope copy(CompositeSurface, area, TileSurface, area);
            const bool ok = copy.Copy_Terrain_Base();
            surfaceWork = nullptr;
            CHECK(ok && work.blit.pixels == 2 * span && work.visibleCopy.pixels == probe);
            copy.Commit();
            return true;
        };
        // Its old position survives on the exposed left strip. The reverse
        // pan must cover the envelope of both points and remove the copy.
        CHECK(publish(full) && pan(4, full, sparse ? 1 : 0) && publish(sparse ? 1 : 0));
        if (sparse) CHECK(visible.Get_Pixel(point) == 0xf800 && visible.Get_Pixel(point + Point2D(4, 0)) == 0xf800);
        CHECK(pan(-4, 0, sparse ? 6 : 0) && publish(sparse ? 6 : 0));
        CHECK(visible.Get_Pixel(point) == (sparse ? 0xf800 : Background) &&
            visible.Get_Pixel(point + Point2D(4, 0)) == Background);
        Forget_Sprite_Surface(&visible);
        VisibleSurface = nullptr;
    }
    const auto id = batch.terrain.id;
    CHECK(begin() && blit(0) && batch.terrain.id && batch.terrain.id != id);
    // Small edits beyond the old 128-update boundary retain the same stream.
    const auto stable = batch.terrain.id;
    for (unsigned i = 0; i < 260; ++i) {
        CHECK(!Begin_Terrain_Frame(area, false));
        batch.rows.push_back({});
        CHECK(blit(0) && batch.terrain.tile && batch.terrain.id == stable);
    }
    // The absolute row budget must still expire the stream.
    CHECK(!Begin_Terrain_Frame(area, false));
    batch.rows.resize(TerrainHistory::MaxRows + 1);
    CHECK(blit(0) && !batch.terrain.tile && batch.base.expired);
    Clear_Batch(batch.base.expired); // Same hand-off as the next SpriteFrameScope.
    CHECK(begin(false) && blit(0));
    // An ordinary copy has no matching scope. It cannot forward GPU draws.
    CHECK(begin());
    SurfaceWork unscoped;
    surfaceWork = &unscoped;
    const bool copied = composite.Blit_From(area, tile, area);
    surfaceWork = nullptr;
    CHECK(copied && unscoped.blit.pixels == full && blit(full));
    CHECK(begin() && tile.Put_Pixel(point, 0x07e0) && blit(full));
    CHECK(composite.Get_Pixel(point) == 0x07e0);
    CHECK(composite.Put_Pixel(point, 0x55ab) && begin() && blit(full));
    if (width != 800) {
        // Only the source is exposed at this point.
        auto* escaped = static_cast<unsigned short*>(tile.Lock(point));
        CHECK(escaped && tile.Unlock() && begin() && blit(full));
        *escaped = 0x3333;
        CHECK(begin() && blit(full) && composite.Get_Pixel(point) == 0x3333);
        CHECK(tile.Put_Pixel(point, 0x07e0) && begin() && blit(full));
    }
    CHECK(begin());
    auto* borrowed = static_cast<unsigned short*>(composite.Lock(point));
    CHECK(borrowed);
    *borrowed = 0x1234;
    CHECK(blit(full) && *borrowed == 0x07e0 && composite.Unlock());
    CHECK(begin() && blit(full) && begin() && blit(0));
    // A real pointer can outlive Unlock and a later successful blit.
    // Write through each alias without another Lock notification.
    CHECK(begin());
    *borrowed = 0x4321;
    CHECK(blit(full) && *borrowed == 0x07e0);
    auto* source = static_cast<unsigned short*>(tile.Lock(point));
    CHECK(source && tile.Unlock() && begin() && blit(full));
    CHECK(begin());
    *source = 0x3456;
    CHECK(blit(full) && *borrowed == 0x3456);
    *source = 0x07e0;
    CHECK(begin() && blit(full) && *borrowed == 0x07e0);
    CHECK(begin());
    Release_Sprite_Device();
    CHECK(blit(full));
    CHECK(begin());
    Forget_Sprite_Surface(&tile);
    CHECK(blit(full));
    CHECK(begin() && begin() && blit(full)); // Abandoned redraw.
    CHECK(composite.Get_Pixel(point) == 0x07e0 && composite.Get_Pixel({0, 0}) == 0);
    batch.frameActive = false;
    Clear_Batch();
    Shroud_Reset(alpha, false);
    TileSurface = CompositeSurface = nullptr;
    DepthBuffer = nullptr;
    AlphaBuffer = nullptr;
    return true;
}

// A left-hand sidebar displaces the complete 632x568 view by 168 pixels.
// Include the cost of producing every non-world pixel for a full DX11 retry.
bool Check_Dense_Window(ID3D11Device& device, ID3D11DeviceContext& context)
{
    constexpr int width = 800, height = 600, left = 168;
    constexpr unsigned area = 632 * 568, border = width * height - area;
    const Rect view(0, 16, width - left, 568), screen = view + Point2D(left, 0);
    DSurface a(view.Width, height), b(view.Width, height);
    std::optional<DSurface> visible(std::in_place, width, height);
    ZBuffer z(view);
    ABuffer alpha(view);
    Dx11SpriteRaster raster;
    TileSurface = &a;
    CompositeSurface = &b;
    VisibleSurface = &*visible;
    DepthBuffer = &z;
    AlphaBuffer = &alpha;
    CHECK(z.Fill(0xffff) && alpha.Fill(127) && visible->Fill(0x5021));
    std::vector<unsigned> expected(width * height, 0xffff5021u);
    {
        SpriteLockScope initialize(&a);
        auto* data = static_cast<unsigned short*>(a.Lock(view.Top_Left()));
        CHECK(data);
        for (int y = 0; y < view.Height; ++y) {
            for (int x = 0; x < view.Width; ++x) {
                const auto ink = static_cast<unsigned short>(x * 727 + y * 31);
                data[y * view.Width + x] = ink;
                expected[(screen.Y + y) * width + left + x] = 0xffff0000u | ink;
            }
        }
        CHECK(a.Unlock());
    }
    batch.frameActive = true;
    const auto frame = [&](int dx, bool restart = false, bool corners = false) {
        CHECK(Begin_Terrain_Frame(view, false) == restart);
        Set_Scene_Pan(dx, 0);
        if (dx) {
            const Point2D move(dx, 0);
            const auto src = Intersect(view, view - move);
            CHECK(Pan_Terrain_Frame(src + move, src));
            z.Pan(-dx, 0, 0xffff);
            alpha.Pan(-dx, 0, 127);
            auto* old = CompositeSurface;
            CompositeSurface = static_cast<DSurface*>(TileSurface);
            TileSurface = old;
            const auto prior = expected;
            for (int y = 0; y < src.Height; ++y) {
                const int i = (src.Y + y) * width + left + src.X;
                std::copy_n(prior.data() + i, src.Width, expected.data() + i + dx);
            }
        }
        if (corners) {
            CHECK(TileSurface->Put_Pixel(view.Top_Left(), 0x5678));
            CHECK(TileSurface->Put_Pixel({view.Width - 1, view.Y + view.Height - 1}, 0x4321));
            expected[view.Y * width + left] = 0xffff5678u;
            expected[(view.Y + view.Height) * width - 1] = 0xffff4321u;
        }
        {
            SpriteCopyScope copy(CompositeSurface, view, TileSurface, view);
            CHECK(copy.Copy_Terrain_Base() || CompositeSurface->Blit_From(view, *TileSurface, view));
            copy.Commit();
        }
        CHECK(Try_Queue_Fill(*CompositeSurface, {4, view.Y, 1, 1}, 0xf800));
        {
            SpriteCopyScope copy(&*visible, screen, CompositeSurface, view);
            CHECK(copy.Copy_Visible_Base());
            copy.Commit();
        }
        if (corners) {
            const auto& color = published.changes.color;
            unsigned pixels = 0;
            CHECK(color.patches && color.patches->SubmitSparse(color, [&](ScenePlaneRect r) { pixels += r.Area(); }));
            CHECK(pixels == 2 && (published.changes.scroll.planes & ScenePlaneScroll::Color));
        }
        auto painted = expected;
        painted[view.Y * width + left + 4] = 0xfffff800u;
        return Compare_GPU(raster, device, context, painted, true);
    };
    CHECK(frame(0, true) && frame(4));
    const auto period = published.window.period;
    CHECK(period && visible->Put_Pixel({0, 0}, 0x1234));
    expected.front() = 0xffff1234u;
    SurfaceWork work;
    surfaceWork = &work;
    const bool ok = frame(-4);
    surfaceWork = nullptr;
    CHECK(ok && !work.visibleCopy.pixels && work.blit.pixels == border + 2 * 4 * view.Height);
    CHECK(frame(0));
    std::printf("PASS 800x600 offset: %zu copies including %u border, %zu compared, %zu ring bytes.\n",
        work.blit.pixels, border, work.visibleCopy.pixels, 4 * period);

    SurfaceWork corners;
    surfaceWork = &corners;
    const bool separate = frame(4, false, true);
    surfaceWork = nullptr;
    CHECK(separate && corners.blit.pixels == work.blit.pixels + 6 && !corners.visibleCopy.pixels);

    // A nonsignaled handle forces the exact 100 ms timeout in destruction.
    // Reuse the object's address. Neither its old commands nor its ring may
    // write into this replacement, even if its pixels have the same address.
    const auto previous = DAT_00B78168;
    const auto blocked = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    CHECK(blocked && published.window.active);
    DAT_00B78168 = blocked;
    visible.reset();
    DAT_00B78168 = previous;
    CloseHandle(blocked);
    CHECK(!published.surface.load() && !published.commands.empty());
    VisibleSurface = &visible.emplace(width, height);
    CHECK(visible->Fill(0x5021));
    CHECK(published.commands.empty() && !published.bar && !published.chrono);
    published.Restore_Color();
    CHECK(!published.window.active && visible->Get_Pixel(screen.Top_Left()) == 0x5021);
    expected.front() = 0xffff5021u;
    CHECK(frame(0) && frame(-4));
    std::printf("PASS opposite corners: %zu copies, 2 upload pixels, timed-out window replacement.\n",
        corners.blit.pixels);

    // A genuine pointer taken after several pans must expose the shifted
    // terrain immediately. It may write again after another copy and Unlock.
    auto* escaped = static_cast<unsigned short*>(TileSurface->Lock(view.Top_Left()));
    const int at = 24 * width + left + 7;
    const int sample = (24 - view.Y) * view.Width + 7;
    CHECK(escaped && escaped[sample] == (expected[at] & 0xffffu) && TileSurface->Unlock());
    CHECK(frame(0) && frame(0));
    escaped[sample] = 0x1abc;
    expected[at] = 0xffff1abcu;
    SurfaceWork borrowed;
    surfaceWork = &borrowed;
    const bool written = frame(0);
    surfaceWork = nullptr;
    CHECK(written && CompositeSurface->Get_Pixel({7, 24}) == 0x1abc);
    CHECK(borrowed.visibleCopy.pixels == area + 1 && borrowed.blit.pixels == 1);
    // The same alias can change both the first and last rows without a
    // Lock call. The retained screen receives only those independent spans.
    escaped[0] = 0x8321;
    escaped[area - 1] = 0x3939;
    expected[view.Y * width + left] = 0xffff8321u;
    expected[(view.Y + view.Height) * width - 1] = 0xffff3939u;
    borrowed = {};
    surfaceWork = &borrowed;
    const bool disjoint = frame(0);
    surfaceWork = nullptr;
    CHECK(disjoint && borrowed.visibleCopy.pixels == area + 2 && borrowed.blit.pixels == 2);
    std::printf("PASS escaped tile: %u required checks + 2 published pixels, %zu restored.\n",
        area, borrowed.blit.pixels);
    Clear_Batch();
    batch.frameActive = false;
    Shroud_Reset(alpha, false);
    TileSurface = VisibleSurface = CompositeSurface = nullptr;
    DepthBuffer = nullptr;
    AlphaBuffer = nullptr;
    return true;
}

struct Fixture {
    ID3D11Device& device;
    ID3D11DeviceContext& context;
    Tactical& tactical;
    CellClass& cell;
    SmudgeTypeClass& smudge;
    Dx11SpriteRaster raster;

    bool Check_Native_Bands()
    {
        using Pass = YR::ECS::GroundPass;
        CHECK(YR::ECS::SimulationConfigured());
        const auto play = Map.PlayRect, view = TacticalRect;
        const int oldX = tactical.TacPixelX, oldY = tactical.TacPixelY;
        // Compare against the game's own conversion and radar test. A negative
        // coordinate must not shift just the lit shroud onto another diagonal.
        TacticalRect = Rect(13, 27, 1920, 1080);
        Map.PlayRect = Rect(7, 9, 38, 29);
        int count{}, negatives{};
        std::vector<Cell> native, actual;
        const auto compare = [&]<Pass P>(Rect area) {
            constexpr bool overlay = P == Pass::Overlay, shadow = P == Pass::Shadow;
            const auto pixel = area.Top_Left() + Point2D(tactical.TacPixelX, tactical.TacPixelY) - TacticalRect.Top_Left();
            Cell base = Coord(tactical.Pixel_To_Lepton(pixel), 0).As_Cell();
            const bool negative = base.X < 0 || base.Y < 0;
            base.X -= overlay ? 4 : 2;
            base.Y += overlay ? -2 : shadow ? 3 : 0;
            native.clear();
            const int rows = area.Height / 15 + (overlay ? 22 : shadow ? 20 : 17);
            for (int i = 0; i < rows; ++i) {
                const int y = overlay ? rows - i - 1 : i;
                Cell id = base + Cell(y / 2, (y + 1) / 2);
                for (int n = area.Width / 60 + (shadow ? 7 : 4); n > 0; --n, ++id.X, --id.Y)
                    if (Map.In_Radar(id)) native.push_back(id);
            }
            actual.clear();
            bool matched = true;
            Walk_Terrain<P>(tactical, area, [&](const TerrainSample& site) {
                actual.push_back(site.id);
                Point2D expected;
                tactical.Coord_To_Pixel(Coord_Whole(Coord(site.id)), expected);
                const auto draw = site.Draw(tactical);
                matched &= site.projected && site.whole == expected && draw.X == expected.X - 30 && draw.Y == expected.Y;
            });
            CHECK(native == actual && matched);
            count += int(actual.size());
            if (negative) negatives += int(actual.size());
            return true;
        };
        for (Point2D camera : {Point2D(-1081, 41), Point2D(-121, 0), Point2D(0, 37),
                               Point2D(361, 101), Point2D(499, 593), Point2D(0, 1439)}) {
            tactical.TacPixelX = camera.X;
            tactical.TacPixelY = camera.Y;
            for (Rect clip : {TacticalRect, Rect(26, 319, 331, 61), Rect(13, 27, 1, 1080),
                              Rect(25, 29, 1891, 1), Rect(996, 43, 59, 31)}) {
                CHECK(compare.operator()<Pass::Tile>(clip));
                CHECK(compare.operator()<Pass::Shadow>(clip));
                CHECK(compare.operator()<Pass::Overlay>(clip));
            }
        }
        tactical.TacPixelX = oldX;
        tactical.TacPixelY = oldY;
        Map.PlayRect = play;
        TacticalRect = view;
        CHECK(negatives > 0 && count > negatives);
        std::printf("PASS native pixel/radar traversal and vertex projection: %d cells, %d from signed edge scans.\n", count, negatives);
        return true;
    }

    bool Check_Shroud_Edge()
    {
        // The first tile projects to (451,15). The old lit path clamped
        // (-7,8) to (0,8) and missed (1,1) even though it was inside the view.
        // No SHP is required. Observe the two real Cell_Shadow writes, which
        // precede the early return for an absent scenario/asset.
        CHECK(!Scen && cell.Fetch_CellID() == Cell(1, 1));
        const auto play = Map.PlayRect, view = TacticalRect;
        const int x = tactical.TacPixelX, y = tactical.TacPixelY;
        const auto oldWindow = MainWindow;
        auto* oldAlpha = AlphaBuffer;
        const bool mapped = cell.IsMapped, visible = cell.IsVisible;
        const bool fogMapped = cell.IsFogMapped, fogVisible = cell.IsFogVisible;
        const auto oldShadow = cell.ShadowFrame, oldFog = cell.FogFrame;
        TacticalRect = Rect(0, Top, 632, 66);
        Map.PlayRect = Rect(0, 0, 1, 1);
        tactical.TacPixelX = -481;
        tactical.TacPixelY = 15;
        ABuffer edge(TacticalRect);
        AlphaBuffer = &edge;
        // The cell walk checks the window only for presence. Never draw
        // to, create or query a real application window in this fixture.
        MainWindow = HWND_MESSAGE;
        cell.IsMapped = cell.IsFogMapped = false;
        cell.IsVisible = false;
        cell.IsFogVisible = true;
        cell.ShadowFrame = cell.FogFrame = 42;
        tactical.Draw_Shroud(TacticalRect);
        const bool cpu = cell.ShadowFrame == char(-2) && cell.FogFrame == char(-1);
        // Swap live visibility before capture to detect a stale decision.
        cell.IsVisible = true;
        cell.IsFogVisible = false;
        cell.ShadowFrame = cell.FogFrame = 42;
        struct Target final : Raster::ShroudMaskTarget {
            void Stamp(const Raster::ShroudStamp&) noexcept override {}
            void Clear_Rect(const Rect&) noexcept override {}
        } target;
        Capture_Lit_Shroud(tactical, target, TacticalRect);
        const bool lit = cell.ShadowFrame == char(-1) && cell.FogFrame == char(-2);
        MainWindow = oldWindow;
        cell.IsMapped = mapped;
        cell.IsVisible = visible;
        cell.IsFogMapped = fogMapped;
        cell.IsFogVisible = fogVisible;
        cell.ShadowFrame = oldShadow;
        cell.FogFrame = oldFog;
        AlphaBuffer = oldAlpha;
        tactical.TacPixelX = x;
        tactical.TacPixelY = y;
        TacticalRect = view;
        Map.PlayRect = play;
        CHECK(cpu && lit);
        std::puts("PASS real shroud and captured local lights reach the signed map edge and re-read visibility.");
        return true;
    }

    bool Check_Scroll_Plan()
    {
        // Native scroll input edits only the desired centre. The next AI
        // step must retain the previous pixels until the display consumes them.
        const auto play = Map.PlayRect, local = Map.LocalRect;
        const auto old = tactical.TacticalCoord, desired = tactical.DesiredTacticalCoord;
        const auto visible = tactical.VisibleCellRect;
        Map.LocalRect = Map.PlayRect = Rect(0, 0, 12, 12);
        tactical.Set_Tactical_Position(Point2D(0, 300));
        tactical.LastTacPixelX = tactical.TacPixelX;
        tactical.LastTacPixelY = tactical.TacPixelY;
        const Point2D origin(tactical.TacPixelX, tactical.TacPixelY);
        tactical.Scroll_Map(FACING_E, 8);
        tactical.Scroll_Map(FACING_N, 3);
        CHECK(tactical.TacPixelX == origin.X && tactical.TacPixelY == origin.Y);
        CHECK(tactical.DesiredTacticalCoord == Point2D(8, 297));
        tactical.AI();
        CHECK(tactical.TacPixelX == origin.X + 8 && tactical.TacPixelY == origin.Y - 3);
        CHECK(tactical.LastTacPixelX == origin.X && tactical.LastTacPixelY == origin.Y);
        Prepare_Terrain(tactical, [] { return true; });
        auto* plan = terrainPlan<Rect>.get();
        const auto motion = TerrainPan<Rect>::Make(TacticalRect, TacticalDimensions, -8, 3);
        CHECK(plan && plan->Preparing_Pan() && plan->Geometry().source == motion.source);
        CHECK(plan->Geometry().destination == motion.destination);
        // A second move between preparation and display invalidates it.
        tactical.Scroll_Map(FACING_W, 1);
        tactical.AI();
        CHECK(!plan->Pan(Terrain_Stamp(tactical)) && !plan->Pending());
        Map.PlayRect = play;
        Map.LocalRect = local;
        tactical.TacticalCoord = old;
        tactical.DesiredTacticalCoord = desired;
        tactical.VisibleCellRect = visible;
        std::puts("PASS native Scroll_Map, AI camera update, signed pan and late correction.");
        return true;
    }

    bool Check_Terrain_Plan(CellClass& replacement)
    {
        // Read the real ring contents after a complete pan/background pair.
        // Use two runs with different physical ring starts and identical inputs.
        Map.PlayRect = Rect(0, 0, 1, 1);
        cell.Smudge = SMUDGE_NONE;
        auto& plan = terrainPlan<Rect>;
        using Mask = std::array<unsigned short, Width * (Height - Top)>;
        const auto draw = [&](int dx, int dy, bool early, Pixels& pixels, Mask& mask) {
            Clear_Batch();
            published.commands.clear();
            batch.frameActive = false;
            if (plan) plan->Reset();
            auto* oldTile = TileSurface;
            auto* oldComposite = CompositeSurface;
            CHECK(TileSurface->Fill_Rect(Scene, Background) && CompositeSurface->Fill_Rect(Scene, Background));
            CHECK(TileSurface->Put_Pixel({8, Top + 10}, 0x1203));
            // Fill changes the samples, not the scroll used to encode tile Z.
            // Give both draws the same logical origin, retaining ring wrap.
            DepthBuffer->Set_Scroll(0x8000);
            AlphaBuffer->Set_Scroll(0x8000);
            CHECK(DepthBuffer->Fill(0x3456) && AlphaBuffer->Fill(42));
            LogicalSurface = CompositeSurface;
            tactical.LastTacPixelX = -48;
            tactical.LastTacPixelY = 12;
            tactical.TacPixelX = -48 - dx;
            tactical.TacPixelY = 12 - dy;
            tactical.IsToRedraw = true;
            tactical.CellRedrawCount = 2;
            tactical.CellRedraw[0] = tactical.CellRedraw[1] = &cell;
            Tactical::DirtyAreas.Clear();
            CHECK(Tactical::DirtyAreas.Add(DirtyAreaStruct({-6, 1, 16, 7}, false)));
            CHECK(Tactical::DirtyAreas.Add(DirtyAreaStruct({43, 21, 5, 6}, false)));
            CHECK(Tactical::DirtyAreas.Add(DirtyAreaStruct({Width + 10, 2, 4, 4}, true)));
            CHECK(Tactical::DirtyAreas.Add(DirtyAreaStruct({13, 21, 5, 5}, true)));
            YR::ECS::groundAudience.Begin(CurrentBattleView(), false);
            if (early) {
                Prepare_Terrain(tactical, [] { return true; });
                CHECK(plan && plan->Pending() && plan->FindCell(0, 1, 1));
                CHECK(plan->Preparing_Pan() == bool(dx || dy));
                using Scan = YR::ECS::GroundPass;
                for (const auto scan : {Scan::Tile, Scan::Shadow, Scan::Overlay}) {
                    CHECK(bool(plan->Scan(scan, plan->Geometry().xStrip, 1, 1, Terrain_Projection(tactical))) == bool(dx));
                    CHECK(bool(plan->Scan(scan, plan->Geometry().yStrip, 1, 1, Terrain_Projection(tactical))) == bool(dy));
                }
                const auto* dirty = plan->Find(1, {43, 21, 5, 6}, true);
                CHECK(dirty && !TerrainWork::Reading());
                const auto basis = Terrain_Projection(tactical);
                auto other = basis;
                other.rows[7] += 1;
                for (const auto scan : {Scan::Tile, Scan::Shadow, Scan::Overlay}) {
                    CHECK(plan->Scan(scan, dirty->world, 1, 1, basis, 1));
                    CHECK(!plan->Scan(scan, dirty->world, 1, 1, basis, 0));
                    CHECK(!plan->Scan(scan, dirty->world, 1, 1, other, 1));
                }
                CHECK(Tactical::DirtyAreas.Count() == 4 && Tactical::DirtyAreas[0].Area.X == -6);
                CHECK(TileSurface == oldTile && CompositeSurface == oldComposite);
            }
            tactical.Render(CompositeSurface, false, DRAW_PASS_PAN);
            CHECK(!early || plan->Pending());
            CHECK(TileSurface == ((dx || dy) ? oldComposite : oldTile));
            // Equal count replacements, a changed flag, a new area and removal
            // of an off-screen entry all happen after the early projection.
            Tactical::DirtyAreas[0].IsToRefreshShroud = true;
            Tactical::DirtyAreas[1] = DirtyAreaStruct({34, 32, 7, 9}, true);
            tactical.CellRedraw[1] = &replacement;
            tactical.Register_Dirty_Area({59, 21, 7, 7}, false);
            tactical.Render(CompositeSurface, false, DRAW_PASS_BACKGROUND);
            CHECK((!plan || !plan->Pending()) && !TerrainWork::Reading() &&
                !tactical.CellRedrawCount && !Tactical::DirtyAreas.Count());
            CHECK(Read_Composite(pixels));
            for (int y = 0; y < View.Height; ++y)
                for (int x = 0; x < Width; ++x)
                    mask[y * Width + x] = *reinterpret_cast<unsigned short*>(AlphaBuffer->Get_Buffer_Offset({x, y}));
            CHECK((pixels[(Top + 10 + dy) * Width + 8 + dx] & 0xffffu) == 0x1203u);
            CHECK(mask[(34 + dy) * Width + 36 + dx] == 127 && mask[(24 + dy) * Width + 60 + dx] == 42);
            return true;
        };
        for (const auto& shift : {Point2D(0, 0), Point2D(5, 2), Point2D(-5, 2), Point2D(5, -2), Point2D(-5, -2)}) {
            Pixels now{}, prepared{};
            Mask first{}, second{};
            CHECK(draw(shift.X, shift.Y, false, now, first));
            CHECK(draw(shift.X, shift.Y, true, prepared, second));
            if (now != prepared || first != second) {
                const auto rgbz = std::mismatch(now.begin(), now.end(), prepared.begin());
                const auto a = std::mismatch(first.begin(), first.end(), second.begin());
                std::fprintf(stderr, "move (%d,%d) first RGB/Z %zu (%08x/%08x), first alpha %zu (%u/%u)\n",
                    shift.X, shift.Y, rgbz.first - now.begin(), rgbz.first == now.end() ? 0 : *rgbz.first,
                    rgbz.second == prepared.end() ? 0 : *rgbz.second, a.first - first.begin(),
                    a.first == first.end() ? 0 : *a.first, a.second == second.end() ? 0 : *a.second);
                return false;
            }
        }
        std::puts("PASS real pan/background, reordered live damage, changed flags and cell IDs, RGB, Z and alpha rings.");
        tactical.IsToRedraw = false;
        tactical.CellRedraw[0] = tactical.CellRedraw[1] = nullptr;
        return true;
    }

    bool Check_Pan_Handoff(bool gpu)
    {
        using Mask = std::array<unsigned short, Width * (Height - Top)>;
        enum class Change { Camera, Depth, Alpha, Audience, MissingBackground, DepthPan, AlphaPan,
            Renderer, Device, LateFull, IdleReset };
        struct RestoreBudget {
            bool gpu{renderBudget.useGPU};
            ~RestoreBudget() { renderBudget.useGPU = gpu; }
        } restore;
        const bool observer = Session.MultiplayerObserver;
        auto& plan = terrainPlan<Rect>;
        const auto run = [&](Change change, bool early, bool reference, Pixels& pixels, Mask& mask, bool& retired) {
            RenderDevicePublication replacement;
            Clear_Batch();
            renderBudget.useGPU = gpu;
            published.commands.clear();
            batch.frameActive = false;
            if (plan) plan->Reset();
            Session.MultiplayerObserver = observer;
            Map.PlayRect = Rect(0, 0, 1, 1);
            cell.Smudge = SMUDGE_NONE;
            tactical.CellRedrawCount = 0;
            Tactical::DirtyAreas.Clear();
            tactical.LastTacPixelX = tactical.TacPixelX = -48;
            tactical.LastTacPixelY = tactical.TacPixelY = 12;
            tactical.IsToRedraw = true;
            LogicalSurface = CompositeSurface;
            CHECK(TileSurface->Fill_Rect(Scene, Background) && CompositeSurface->Fill_Rect(Scene, Background));
            DepthBuffer->Set_Scroll(0x8000);
            AlphaBuffer->Set_Scroll(0x8000);
            CHECK(DepthBuffer->Fill(0xffff) && AlphaBuffer->Fill(127));
            YR::ECS::groundAudience.Begin(CurrentBattleView(), false);
            // Establish an identical live background before either branch.
            batch.frameActive = gpu;
            tactical.Render(CompositeSurface, true, DRAW_PASS_PAN);
            tactical.Render(CompositeSurface, true, DRAW_PASS_BACKGROUND);
            if (gpu) CHECK(batch.terrain.tile == TileSurface && batch.terrain.id && !batch.pending.empty());
            else CHECK(!renderBudget.useGPU && !batch.frameActive && batch.pending.empty());
            const auto prefix = batch.terrain.id;
            if (change == Change::IdleReset) tactical.IsToRedraw = false;
            else {
                tactical.TacPixelX -= 5;
                tactical.TacPixelY -= 2;
            }
            if (early) {
                Prepare_Terrain(tactical, [] { return true; });
                CHECK(plan && plan->Pending());
                if (gpu && plan->Preparing_Pan()) {
                    batch.Prepare_Pan(plan->Geometry().source, [] { return true; }, &plan->Geometry().destination);
                    CHECK(batch.terrain.plannedTiles == batch.terrain.forwarded && batch.terrain.plannedTiles);
                }
            }
            if (!reference) tactical.Render(CompositeSurface, false, DRAW_PASS_PAN);
            CHECK(reference || (terrainHandoff.Pending() && (!gpu || batch.reusingTerrain)));
            switch (change) {
            case Change::Renderer: renderBudget.useGPU = !gpu; break;
            case Change::Device: replacement.Publish(true, false); break;
            case Change::LateFull: break;
            case Change::IdleReset: CHECK(AlphaBuffer->Fill(62)); break;
            case Change::Camera: --tactical.TacPixelX; break;
            case Change::Depth: CHECK(DepthBuffer->Fill(0x3456)); break;
            case Change::Alpha: CHECK(AlphaBuffer->Fill(42)); break;
            case Change::Audience: Session.MultiplayerObserver = !observer; break;
            case Change::DepthPan: if (!reference) DepthBuffer->Pan(1, 0, 0xffff); break;
            case Change::AlphaPan: if (!reference) AlphaBuffer->Pan(1, 0, 127); break;
            case Change::MissingBackground:
                // LastTac still describes the previous completed background.
                // A second PAN must not apply the first displacement twice.
                --tactical.TacPixelX;
                if (early) Prepare_Terrain(tactical, [] { return true; });
                if (!reference) tactical.Render(CompositeSurface, false, DRAW_PASS_PAN);
                break;
            }
            if (reference) {
                tactical.Render(CompositeSurface, true, DRAW_PASS_PAN);
                tactical.Render(CompositeSurface, true, DRAW_PASS_BACKGROUND);
            } else tactical.Render(CompositeSurface, change == Change::LateFull, DRAW_PASS_BACKGROUND);
            retired = !terrainHandoff.Pending() && (!gpu || batch.terrain.id != prefix);
            CHECK(Read_Composite(pixels));
            for (int y = 0; y < View.Height; ++y)
                for (int x = 0; x < Width; ++x)
                    mask[y * Width + x] = *reinterpret_cast<unsigned short*>(AlphaBuffer->Get_Buffer_Offset({x, y}));
            Session.MultiplayerObserver = observer;
            return true;
        };
        bool ok = true;
        const char* names[]{"camera", "depth reset", "alpha reset", "audience", "missing background", "depth pan", "alpha pan",
            "renderer", "device", "late full", "idle alpha reset"};
        for (bool early : {false, true}) {
            for (Change change : {Change::Camera, Change::Depth, Change::Alpha, Change::Audience, Change::MissingBackground,
                    Change::DepthPan, Change::AlphaPan, Change::Renderer, Change::Device, Change::LateFull, Change::IdleReset}) {
                if (change == Change::IdleReset && early) continue; // No pan or dirty input to prepare.
                Pixels actual{}, expected{};
                Mask a{}, e{};
                bool retired = false, referenceRetired = false;
                CHECK(run(change, early, false, actual, a, retired) && run(change, early, true, expected, e, referenceRetired));
                // Compare tactical pixels only; the surrounding command bar
                // is not owned by the ground handoff.
                std::size_t rgb = 0, z = 0, alpha = 0;
                for (int y = Top; y < Height; ++y)
                    for (int x = 0; x < Width; ++x) {
                        const auto i = y * Width + x;
                        rgb += (actual[i] & 0xffffu) != (expected[i] & 0xffffu);
                        z += (actual[i] >> 16) != (expected[i] >> 16);
                        const auto j = (y - Top) * Width + x;
                        alpha += a[j] != e[j];
                    }
                const bool same = !rgb && !z && !alpha && retired;
                std::printf("%s PAN handoff %s %s plan=%d RGB=%zu Z=%zu alpha=%zu retired=%d\n",
                    same ? "PASS" : "FAIL", gpu ? "GPU" : "CPU", names[int(change)], early, rgb, z, alpha, retired);
                ok &= same;
            }
        }
        if (plan) plan->Reset();
        batch.frameActive = false;
        tactical.IsToRedraw = false;
        Session.MultiplayerObserver = observer;
        return ok;
    }

    bool Check_Request_Order()
    {
        // Independent reference with the original delete-immediately policy.
        // Both sides use engine TRect: Union(a,b) can differ from Union(b,a).
        auto& queue = Tactical::DirtyAreas;
        auto& map = tactical;
        std::vector<DirtyAreaStruct> native;
        const auto accumulate = [&](Rect area, bool refresh) {
            int best = -1, least = INT_MAX;
            for (int i = 0; i < int(native.size()); ++i) {
                const Rect rect = native[i].Area;
                const Rect overlap = Intersect(rect, area);
                if (!overlap.Is_Valid()) continue;
                if (overlap == area) {
                    if (!refresh || native[i].IsToRefreshShroud) return;
                } else if (overlap == rect) {
                    if (refresh || !native[i].IsToRefreshShroud) {
                        native.erase(native.begin() + i);
                        --i;
                    }
                } else {
                    const int size = Union(rect, area).Size();
                    if (size < rect.Size() + area.Size() && size < least) {
                        least = size;
                        best = i;
                    }
                }
            }
            if (best == -1) native.emplace_back(area, refresh);
            else native[best] = DirtyAreaStruct(Union(area, native[best].Area), refresh || native[best].IsToRefreshShroud);
        };
        unsigned seed = 0x6d2790u;
        const auto random = [&](int n) {
            seed = seed * 1664525u + 1013904223u;
            return int((seed >> 8) % n);
        };
        const auto equal = [&] {
            if (int(native.size()) != queue.Count()) return false;
            for (int i = 0; i < queue.Count(); ++i)
                if (native[i] != queue[i]) return false;
            return true;
        };
        // Includes untouched suffixes, partial merges with ties, replacement
        // after earlier deletions, the refresh bit, and disjoint inputs.
        for (int stream = 0; stream < 256; ++stream) {
            queue.Reset_Active();
            native.clear();
            std::vector<DirtyAreaStruct> inputs;
            for (int i = 0; i < 80; ++i) {
                const int x = random(88) - 35, y = random(68) - 23;
                const int width = random(37), height = random(31);
                Rect area(x, y, width, height);
                bool refresh = random(2) != 0;
                if (i && i % 13 == 0) area = inputs.back().Area;
                if (i == 61) {
                    area = {-48, -42, 180, 155};
                    refresh = true;
                }
                inputs.emplace_back(area, refresh);
                accumulate(area, refresh);
                map.Register_Dirty_Area(area, refresh);
                CHECK(equal());
            }
            queue.Reset_Active();
            TerrainInbox pending(true, YR::ECS::WorldLifetime());
            for (const auto& entry : inputs) map.Register_Dirty_Area(entry.Area, entry.IsToRefreshShroud);
            CHECK(!queue.Count());
            CHECK(pending.Finish([&] { return Terrain_Stamp(map); },
                [&](const auto& batch) { return Publish_Terrain_Requests(map, batch); }));
            CHECK(equal());
        }
        queue.Reset_Active();
        std::puts("PASS 20480 native damage mutations and 256 deferred batches, original order, merge choices and shroud flags.");
        return true;
    }

    bool Check_Late_Requests()
    {
        struct PaintRequest final : TerrainClass {
            mutable int visits{};
            mutable bool valid{true};
            Rect Get_Render_Rect() override { return {0, 0, View.Width, View.Height}; }
            bool Render(Rect& clip, bool, bool) const override
            {
                auto* inbox = TerrainInbox::Current();
                if (!inbox) { valid = false; return false; }
                auto& dirty = Tactical::DirtyAreas;
                ++visits;
                if (visits == 1) {
                    valid &= clip == Rect(4, Top + 4, 13, 9);
                    TacticalMap->Register_Dirty_Area({41, 33, 7, 5}, true);
                    for (int n = 0; n < 300; ++n) TacticalMap->Register_Dirty_Area({42, 34, 1, 1}, false);
                    valid &= dirty.Count() == 1 && dirty[0].Area == Rect(4, 4, 13, 9);
                } else if (visits == 2) {
                    valid &= clip == Rect(41, Top + 33, 7, 5);
                    // The headless screen starts with GS_REDRAW_ALL. Inject
                    // at the acceptance boundary after Flag_Cell's checks.
                    inbox->Flag(Terrain_Stamp(*TacticalMap), 1, 1);
                    valid &= !TacticalMap->CellRedrawCount;
                } else if (visits == 3) {
                    valid &= clip == Tile_Area(*TacticalMap, Cell(1, 1));
                } else valid = false;
                return true;
            }
        };
        TerrainTypeClass type("QUEUE");
        type.IsAnimated = false;
        PaintRequest probe;
        probe.Class = &type;
        probe.PositionCoord = Coord(Cell(1, 1));
        probe.IsActive = probe.IsDown = true;
        probe.IsInLimbo = false;
        probe.Strength = 10;
        auto& layer = DisplayClass::Layer[LAYER_GROUND];
        CHECK(!layer.Count() && layer.Submit(&probe, false));
        struct Cleanup {
            LayerClass& layer;
            PaintRequest& probe;
            ~Cleanup() {
                layer.Clear();
                probe.Layer = LAYER_NONE;
                probe.IsActive = probe.IsDown = false;
                probe.Class = nullptr;
            }
        } cleanup{layer, probe};
        probe.Layer = LAYER_GROUND;
        Tactical::DirtyAreas.Reset_Active();
        tactical.CellRedrawCount = 0;
        tactical.TacPixelX = tactical.LastTacPixelX = -48;
        tactical.TacPixelY = tactical.LastTacPixelY = 12;
        Map.PlayRect = Rect(0, 0, 1, 1);
        tactical.IsFirstRender = false;
        tactical.Register_Dirty_Area({4, 4, 13, 9}, false);
        CHECK(AlphaBuffer->Fill(42));
        for (int pass = 1; pass <= 4; ++pass) {
            tactical.IsToRedraw = false;
            tactical.Render(CompositeSurface, false, DRAW_PASS_PAN);
            tactical.Render(CompositeSurface, false, DRAW_PASS_BACKGROUND);
            CHECK(!TerrainInbox::Current() && probe.valid && probe.visits == (pass < 4 ? pass : 3));
            CHECK(Tactical::DirtyAreas.Count() == (pass == 1));
            CHECK(tactical.CellRedrawCount == (pass == 2));
            if (pass == 1) {
                CHECK(Tactical::DirtyAreas[0].Area == Rect(41, 33, 7, 5) && Tactical::DirtyAreas[0].IsToRefreshShroud);
                CHECK(*reinterpret_cast<unsigned short*>(AlphaBuffer->Get_Buffer_Offset({42, 34})) == 42);
            } else if (pass == 2) {
                CHECK(tactical.CellRedraw[0] == &cell);
                CHECK(*reinterpret_cast<unsigned short*>(AlphaBuffer->Get_Buffer_Offset({42, 34})) == 127);
            }
        }
        tactical.CellRedraw[0] = nullptr;
        std::puts("PASS real terrain draw callback: later rectangle, shroud, cell-only delivery and quiet fourth pass.");
        return true;
    }

    bool Check_Pass(Pass pass, const SHPStruct& shape, bool prepare = false)
    {
        const bool overhang = pass == Pass::Overhang;
        const bool pan = pass == Pass::Pan, multi = pass == Pass::Multi || overhang;
        const bool dirty = pass == Pass::Dirty || overhang, overlap = pass == Pass::Overlap;
        const bool full = !pan && !dirty && pass != Pass::CellRedraw;
        const Rect stripX(0, Top, 5, View.Height), stripY(5, Top, Width - 5, 2);
        const Rect crop(45, 33, 5, 2);
        Tactical::DirtyAreas.Clear();
        if (dirty) CHECK(Tactical::DirtyAreas.Add(DirtyAreaStruct(crop - View.Top_Left(), false)));
        tactical.CellRedrawCount = pass == Pass::CellRedraw ? 1 : 0;
        tactical.CellRedraw[0] = &cell;
        tactical.TacPixelX = pan ? -3 : multi ? -78 : -48;
        tactical.TacPixelY = pan ? 40 : multi ? -3 : 12;
        Map.PlayRect = Rect(0, 0, 1, overlap ? 2 : 1);
        cell.Smudge = smudge.HeapID;
        cell.SmudgeData = multi ? 1 : 0;
        smudge.ImageData = &shape;
        smudge.Width = multi ? 2 : 1;
        if (prepare) {
            const auto id = cell.Fetch_CellID();
            const auto sample = TerrainSample::At(tactical, id, YR::ECS::TerrainBand::Point::From(id.X, id.Y));
            const auto* whole = sample.Bounds(tactical, cell);
            CHECK(whole && cell.Cell_Render_Rect_At(whole) == cell.Cell_Render_Rect());
            CHECK(cell.Cell_Render_Rect_At(whole, false) == cell.Cell_Render_Rect(false));
            auto stale = sample;
            ++stale.id.X;
            CHECK(!stale.Bounds(tactical, cell));
            const auto oldHeight = cell.Height;
            cell.Height = 3;
            CHECK(cell.Cell_Render_Rect_At(whole) == cell.Cell_Render_Rect());
            cell.Height = oldHeight;
        }
        if (overhang) {
            CHECK(!cell.Cell_Render_Rect(false).Is_Overlapping(crop));
            CHECK(cell.Cell_Render_Rect().Is_Overlapping(crop));
        }
        if (pan) {
            // Place the physical ends of the two rings inside different visible rows.
            DepthBuffer->Pan(-5, 0, 0xffff);
            AlphaBuffer->Pan(-6, -1, 127);
        }
        Pixels cpu{}, replay{};
        for (bool capture : {false, true}) {
            Clear_Batch();
            published.commands.clear();
            batch.frameActive = capture;
            LogicalSurface = TileSurface;
            CHECK(TileSurface->Fill_Rect(Scene, Background));
            CHECK(DepthBuffer->Fill(0xffff) && AlphaBuffer->Fill(127));
            // The full pass starts the smudge at unsigned scroll delta 65535.
            // Even a pre-existing zero depth must retain its Z and take the new color.
            DepthBuffer->Set_Scroll(32 - Top - 1);
            DepthBuffer->Set(DepthBuffer->Get_Buffer_Offset({43, 32 - Top}), 1, 0);
            AlphaBuffer->Set(AlphaBuffer->Get_Buffer_Offset({47, 33 - Top}), 1, 255);
            if (pass == Pass::Shroud) {
                const auto mask = Capture_Shroud(AlphaBuffer, View);
                CHECK(bool(mask) == capture);
                Raster::ClearShroudRect(*AlphaBuffer, {47, 32 - Top, 3, 3});
            }
            if (capture && prepare) {
                tactical.LastTacPixelX = tactical.TacPixelX + (pan ? 5 : 0);
                tactical.LastTacPixelY = tactical.TacPixelY + (pan ? 2 : 0);
                Prepare_Terrain(tactical, [] { return true; });
                const auto& work = terrainPlan<Rect>;
                const auto stamp = Terrain_Stamp(tactical);
                CHECK(work && work->Pan(stamp) && work->Background(stamp));
                TerrainWork::ReadScope reading(work.get());
                const auto& motion = work->Geometry();
                tactical.Render_Tiles(motion.xStrip, motion.yStrip, full);
            } else {
                tactical.Render_Tiles(pan ? stripX : RECT_NONE, pan ? stripY : RECT_NONE, full);
            }
            CHECK(!Is_Sprite_Capture_Active(TileSurface) && !batch.terrainSurface);
            CHECK(Shroud_Deferred() == (capture && pass == Pass::Shroud));
            if (capture && pass == Pass::Full) {
                // Inspect the backing surface without triggering CPU replay.
                SpriteLockScope lock(TileSurface);
                const auto* pixel = static_cast<const unsigned short*>(TileSurface->Lock({43, 32}));
                CHECK(pixel && *pixel == Background);
                TileSurface->Unlock();
            }
            LogicalSurface = CompositeSurface;
            CHECK(Copy(LogicalSurface, TileSurface));
            if (!capture) {
                CHECK(batch.pending.empty() && Read_Composite(cpu));
                continue;
            }
            const unsigned count = overlap ? 5 : pan ? 4 : overhang ? 1 : 2;
            CHECK(batch.pending.size() == count && Copy(VisibleSurface, LogicalSurface));
            CHECK(published.commands.size() == count && published.foreground == 0);
            if (!overhang) CHECK(published.commands[0].mode == SceneRasterMode::TerrainDepth);
            if (overlap) {
                // A second elevated cell projects at exactly the same location.
                CHECK(published.commands[1].mode == SceneRasterMode::TerrainExtraDepth);
                CHECK(published.commands[3].mode == SceneRasterMode::TerrainDepth);
                CHECK(published.commands[4].mode == SceneRasterMode::TerrainExtraDepth);
            }
            const auto mode = shape.HasCompression(0) ? SceneRasterMode::LitSprite : SceneRasterMode::IndexedSprite;
            const auto& mark = published.commands[overhang ? 0 : overlap ? 2 : 1];
            CHECK(mark.mode == mode && !mark.depthWrite && mark.baseZ < 0);
            if (pan) {
                CHECK(Bounds(mark) == Rect(0, Top, 5, 3));
                CHECK(published.commands[2].mode == SceneRasterMode::TerrainDepth);
                CHECK(published.commands[3].mode == mode && Bounds(published.commands[3]) == Rect(5, Top, 3, 2));
            } else if (pass != Pass::Original) {
                CHECK(Bounds(mark) == (dirty ? crop : Rect(43, 32, 10, 5)));
                if (!dirty) CHECK(mark.baseZ == -1);
            }
            CHECK(Compare_GPU(raster, device, context, cpu));
            CHECK(Read_Composite(replay) && batch.pending.empty() && cpu == replay);
        }
        if (pass == Pass::Full || overlap) {
            const auto* row = cpu.data() + 32 * Width;
            CHECK((row[43] >> 16) == 0 && row[43] != Background);
            CHECK(((row[47] & 0xffff) == (row[44] & 0xffff)) == overlap);
        }
        if (dirty) CHECK((cpu[33 * Width + 44] & 0xffff) == Background &&
            (cpu[33 * Width + 47] & 0xffff) != Background);
        return true;
    }

    bool Check_Command_Bar(int inset)
    {
        const Rect full(inset, 0, Width - 2 * inset, Height);
        const Rect shorter(inset, 0, full.Width, Height - 8);
        const Rect map(0, Top, Width, shorter.Height - Top);
        auto* oldDepth = DepthBuffer;
        auto* oldAlpha = AlphaBuffer;
        ZBuffer z(map);
        ABuffer a(map);
        DepthBuffer = &z;
        AlphaBuffer = &a;
        batch.frameActive = false;
        Clear_Batch();
        published.commands.clear();
        CHECK(z.Fill(0xffff) && a.Fill(127));
        CHECK(CompositeSurface->Fill(Background) && VisibleSurface->Fill(Background));
        batch.frameActive = true;
        constexpr int row = Height - 4;
        constexpr unsigned short red = 0xf800, blue = 0x001f;
        const unsigned char raw[]{1, 0, 2, 1}, rle[]{6, 0, 2, 0, 2, 1};
        unsigned short palette[256]{0, red, blue};
        Pixels expected{};
        const auto submit = [&](const Rect& view, bool draw, unsigned short color) {
            if (draw) {
                CHECK(Queue_Scene_Art(*CompositeSurface, {{4, row, 4, 1}, raw, palette, 4, 0, 0,
                    SceneRasterMode::IndexedSprite, 0}));
                CHECK(Queue_Scene_Art(*CompositeSurface, {{6, row, 4, 1}, rle, palette, 0, 0, 0,
                    SceneRasterMode::LitSprite, 0}));
            }
            if (color != Background) CHECK(Try_Queue_Fill(*CompositeSurface, {10, Top, 1, 1}, color));
            SpriteCopyScope copy(VisibleSurface, view, CompositeSurface, view);
            CHECK(copy.Copy_Visible_Base());
            copy.Commit();
            Clear_Batch();
            if (view == full) expected.fill(0xffff0000u | Background);
            expected[Top * Width + 10] = 0xffff0000u | color;
            if (draw) {
                expected[row * Width + 4] = 0xffff0000u | red;
                expected[row * Width + 6] = 0xffff0000u | blue;
                expected[row * Width + 7] = 0xffff0000u | red;
                expected[row * Width + 9] = 0xffff0000u | red;
            }
            return true;
        };
        CHECK(submit(full, true, red) && Compare_GPU(raster, device, context, expected, true));
        CHECK(submit(shorter, false, blue) && published.bar && !published.bar->attached);
        CHECK(published.commands.size() == 1 && published.Kept_Color().Area() == unsigned(full.Width * 8));
        CHECK(Compare_GPU(raster, device, context, expected, true));
        if (inset) {
            // The retained output has no claim on pixels to either side.
            CHECK(VisibleSurface->Put_Pixel({0, row}, blue));
            expected[row * Width] = 0xffff0000u | blue;
        }
        const auto* storage = published.bar->art.bytes.data();
        CHECK(submit(shorter, false, red) && published.bar && published.bar->art.bytes.data() == storage);
        CHECK(published.commands.size() == 1 && Compare_GPU(raster, device, context, expected, true));
        if (inset) CHECK(VisibleSurface->Put_Pixel({0, row}, Background));
        if (inset) expected[row * Width] = 0xffff0000u | Background;
        CHECK(submit(shorter, false, Background) && published.commands.size() == 1 && !published.bar->attached);
        CHECK(Compare_GPU(raster, device, context, expected, true));
        CHECK(submit(shorter, false, red) && Compare_GPU(raster, device, context, expected, true));
        // A legacy read must see both the retained strip and the new world.
        CHECK(VisibleSurface->Get_Pixel({9, row}) == red && published.commands.empty() && !published.bar);
        CHECK(VisibleSurface->Get_Pixel({10, Top}) == red);
        CHECK(submit(full, true, red) && Compare_GPU(raster, device, context, expected, true));
        CHECK(submit(shorter, false, blue) && published.bar && Compare_GPU(raster, device, context, expected, true));
        // A covered window may miss several updates before getting a new device.
        CHECK(submit(shorter, false, red) && submit(shorter, false, blue));
        Release_Sprite_Device();
        Dx11SpriteRaster fresh;
        published.Prepare_Bar(false);
        CHECK(published.commands.size() == 3 && !published.Kept_Color().Area());
        CHECK(Compare_GPU(fresh, device, context, expected, true));
        CHECK(submit(shorter, false, red) && published.bar && published.commands.size() == 1);
        CHECK(Compare_GPU(fresh, device, context, expected, true));
        // A full replacement drops the old SHPs instead of stamping a stale strip.
        CHECK(submit(full, false, blue) && !published.bar && Compare_GPU(fresh, device, context, expected, true));
        // The first large copy may never reach the presenter. In that case
        // an older GPU revision does not own the newly drawn color.
        CHECK(submit(full, true, red) && submit(shorter, false, blue));
        CHECK(published.bar && !published.bar->resident);
        published.Prepare_Bar(true);
        CHECK(published.commands.size() == 3 && Compare_GPU(fresh, device, context, expected, true));
        CHECK(submit(shorter, false, red) && !published.bar->attached);
        CHECK(Compare_GPU(fresh, device, context, expected, true));
        CHECK(VisibleSurface->Put_Pixel({4, row}, blue) && !published.bar && published.commands.empty());
        CHECK(VisibleSurface->Get_Pixel({4, row}) == blue && VisibleSurface->Get_Pixel({9, row}) == red);
        CHECK(submit(full, true, red) && Compare_GPU(fresh, device, context, expected, true));
        CHECK(submit(shorter, false, blue) && published.bar);
        Forget_Sprite_Surface(VisibleSurface);
        CHECK(!published.bar && published.commands.empty());
        published.commands.clear();
        Clear_Batch();
        batch.frameActive = false;
        DepthBuffer = oldDepth;
        AlphaBuffer = oldAlpha;
        return true;
    }

    bool Check_Visible_Base()
    {
        // Keep the deliberately escaped pointers separate from the surfaces
        // used by the ordinary retained terrain and pan checks.
        std::unique_ptr<DSurface> tile(DSurface::Create_Memory_Surface(Width, Height));
        std::unique_ptr<DSurface> composite(DSurface::Create_Memory_Surface(Width, Height));
        std::unique_ptr<DSurface> visible(DSurface::Create_Memory_Surface(Width, Height));
        CHECK(tile && composite && visible);
        struct Reset {
            Surface* tile = TileSurface;
            DSurface* composite = CompositeSurface;
            Surface* visible = VisibleSurface;
            ~Reset()
            {
                Clear_Batch();
                batch.frameActive = false;
                TileSurface = tile;
                CompositeSurface = composite;
                VisibleSurface = visible;
            }
        } reset;
        TileSurface = tile.get();
        CompositeSurface = composite.get();
        VisibleSurface = visible.get();
        Clear_Batch();
        batch.frameActive = false;
        constexpr unsigned full = Width * Height;
        constexpr unsigned short red = 0xf800, blue = 0x001f;
        CHECK(DepthBuffer->Fill(0xffff) && AlphaBuffer->Fill(127));
        CHECK(tile->Fill(Background) && composite->Fill(Background) && visible->Fill(0));
        // Front-end transitions use this same window surface before a game.
        // Both outer locks discard the pointer and the two blits are bounded.
        const Rect strip(2, 0, Width - 4, 2), panel(0, 2, 5, 2);
        const auto menu = [&]() {
            return Copy_Menu_Frame(*visible, *composite, true, strip, strip, &panel, &panel).edges != UINT64_MAX;
        };
        CHECK(menu() && menu() && !pixelBorrows.Exposed(visible.get()) && !pixelBorrows.Exposed(composite.get()));
        CHECK(tile->Put_Pixel({0, Top}, blue));
        Pixels expected;
        expected.fill(0xffff0000u | Background);
        expected[Top * Width] = 0xffff0000u | blue;
        expected[Top * Width + 10] = 0xffff0000u | red;
        batch.frameActive = true;
        const auto background = [&](bool restart = false) {
            CHECK(Begin_Terrain_Frame(View, false) == restart);
            SpriteCopyScope copy(CompositeSurface, View, TileSurface, View);
            CHECK(copy.Copy_Terrain_Base() || CompositeSurface->Blit_From(View, *TileSurface, View));
            copy.Commit();
            CHECK(batch.terrain.tile == TileSurface);
            return true;
        };
        const auto publish = [&](unsigned visited, bool present = true,
                                 const Rect& from = Scene, const Rect& to = Scene) {
            CHECK(Try_Queue_Fill(*CompositeSurface, {10, Top, 1, 1}, red));
            SurfaceWork work;
            surfaceWork = &work;
            {
                SpriteCopyScope copy(VisibleSurface, to, CompositeSurface, from);
                const bool copied = copy.Copy_Visible_Base();
                surfaceWork = nullptr;
                CHECK(copied);
                copy.Commit();
            }
            if (work.visibleCopy.pixels != visited)
                std::fprintf(stderr, "Expected %u compared pixels, got %zu\n", visited, work.visibleCopy.pixels);
            CHECK(work.visibleCopy.pixels == visited && !published.commands.empty());
            CHECK(!present || Compare_GPU(raster, device, context, expected, true));
            return true;
        };
        CHECK(background(true) && publish(full) && background() && publish(0));
        // Even a disjoint menu strip must materialize the old published
        // picture before the outer lock. The next game copy starts afresh.
        CHECK(menu() && published.commands.empty() && visible->Get_Pixel({10, Top}) == red);
        CHECK(background() && publish(full) && background() && publish(0));
        // Accumulate GPU damage even though the CPU copy became current.
        CHECK(tile->Put_Pixel({1, Top}, red) && tile->Put_Pixel({Width - 1, Height - 1}, blue));
        expected[Top * Width + 1] = 0xffff0000u | red;
        expected.back() = 0xffff0000u | blue;
        CHECK(background() && publish(2, false));
        CHECK(tile->Put_Pixel({5, Top + 2}, red));
        expected[(Top + 2) * Width + 5] = 0xffff0000u | red;
        CHECK(background() && publish(1));
        // The top border survives the background restore. The other edit
        // is a transient CPU foreground pixel and must disappear next frame.
        CHECK(background() && composite->Put_Pixel({0, 0}, red) &&
            composite->Put_Pixel({Width - 2, Height - 1}, blue));
        expected[0] = 0xffff0000u | red;
        expected[full - 2] = 0xffff0000u | blue;
        CHECK(publish(2));
        expected[full - 2] = 0xffff0000u | Background;
        CHECK(background() && publish(1) && background() && publish(0));
        CHECK(background() && Try_Queue_Fill(*composite, {20, Top, 2, 1}, blue));
        CHECK(composite->Get_Pixel({20, Top}) == blue);
        expected[Top * Width + 20] = expected[Top * Width + 21] = 0xffff0000u | blue;
        CHECK(publish(2));
        expected[Top * Width + 20] = expected[Top * Width + 21] = 0xffff0000u | Background;
        CHECK(background() && publish(2));
        CHECK(visible->Put_Pixel({2, Top}, red) && background() && publish(1));
        CHECK(background() && publish(0));
        Set_Scene_Pan(1, 1);
        CHECK(background() && publish(full) && background() && publish(0));
        Release_Sprite_Device();
        CHECK(background() && publish(full) && background() && publish(0));
        Invalidate_Terrain_Frame();
        CHECK(background(true) && publish(full) && background() && publish(0));

        // An inset copy with a horizontal translation uses the source pitch
        // for restore boxes and the screen origin for visible-side edits.
        const Rect from(3, 0, Width - 6, Height), to(5, 0, Width - 6, Height);
        auto original = expected;
        expected[Top * Width + 10] = expected[(Top + 2) * Width + 5] = 0xffff0000u | Background;
        expected[Top * Width + 12] = expected[(Top + 2) * Width + 7] = 0xffff0000u | red;
        CHECK(background() && publish(from.Width * Height, true, from, to));
        CHECK(background() && publish(0, true, from, to));
        CHECK(tile->Put_Pixel({36, Top}, blue) && visible->Put_Pixel({90, Height - 1}, blue));
        expected[Top * Width + 38] = original[Top * Width + 36] = 0xffff0000u | blue;
        CHECK(background() && publish(2, true, from, to));
        expected = original;
        CHECK(background() && publish(full));

        // A raw pointer can survive Unlock, a later successful copy and a
        // new terrain stream. No subsequent write below takes another lock.
        auto* raw = static_cast<unsigned short*>(composite->Lock());
        CHECK(raw && composite->Unlock() && background() && publish(full));
        CHECK(background());
        raw[Width - 1] = blue;
        expected[Width - 1] = 0xffff0000u | blue;
        CHECK(publish(full));
        raw[full - 1] = red;
        CHECK(background() && publish(full));
        auto* terrain = static_cast<unsigned short*>(tile->Lock());
        CHECK(terrain && tile->Unlock() && background() && publish(full));
        Invalidate_Terrain_Frame();
        CHECK(background(true) && publish(full));
        terrain[full - 1] = red;
        expected.back() = 0xffff0000u | red;
        CHECK(background() && publish(full));
        auto* screen = static_cast<unsigned short*>(visible->Lock());
        CHECK(screen && visible->Unlock() && background() && publish(full));
        CHECK(menu() && pixelBorrows.Exposed(visible.get()) && pixelBorrows.Exposed(composite.get()));
        CHECK(background() && publish(full));
        CHECK(background());
        // The old GPU pixel differs even though both CPU pointers now agree.
        raw[7] = screen[7] = blue;
        expected[7] = 0xffff0000u | blue;
        CHECK(publish(full));

        // Exhaust the retained stream at the actual background commit.
        // Losing its prefix does not revoke either writable pointer.
        CHECK(!Begin_Terrain_Frame(View, false));
        batch.rows.resize(TerrainHistory::MaxRows + 1);
        {
            SpriteCopyScope copy(composite.get(), View, tile.get(), View);
            CHECK(copy.Copy_Terrain_Base() || composite->Blit_From(View, *tile, View));
            copy.Commit();
        }
        CHECK(!batch.terrain.tile && batch.base.expired);
        raw[8] = screen[8] = blue;
        expected[8] = 0xffff0000u | blue;
        CHECK(publish(full));
        CHECK(background(true));
        Invalidate_Terrain_Frame();
        raw[9] = screen[9] = blue;
        expected[9] = 0xffff0000u | blue;
        CHECK(publish(full));
        return true;
    }

    // These checks replace DRAW_PASS_BACKGROUND with a reference copy.
    // Consume the real PAN transaction first, including the redraw decision.
    bool TakeManualPan(bool expectedFull = false)
    {
        bool full = false;
        CHECK(terrainHandoff.Take(tactical, Terrain_Stamp(tactical), full));
        CHECK(full == expectedFull);
        return true;
    }

    bool Check_Color_Pan()
    {
        constexpr unsigned view = Width * (Height - Top), border = Width * Top;
        constexpr unsigned overlap = (Width - 3) * (Height - Top - 2);
        constexpr unsigned short blue = 0x001f, red = 0xf800;
        Pixels tile, composite;
        const auto copy = [&]() {
            SpriteCopyScope copy(CompositeSurface, View, TileSurface, View);
            CHECK(copy.Copy_Terrain_Base() || CompositeSurface->Blit_From(View, *TileSurface, View));
            copy.Commit();
            std::copy(tile.begin() + border, tile.end(), composite.begin() + border);
            return true;
        };
        const auto publish = [&](unsigned compared, unsigned copied, bool submit = true, unsigned moved = 0) {
            CHECK(Try_Queue_Fill(*CompositeSurface, {10, Top, 1, 1}, red));
            SurfaceWork work;
            surfaceWork = &work;
            {
                SpriteCopyScope copy(VisibleSurface, Scene, CompositeSurface, Scene);
                const bool ok = copy.Copy_Visible_Base();
                surfaceWork = nullptr;
                CHECK(ok);
                copy.Commit();
            }
            if (work.visibleCopy.pixels != compared || work.blit.pixels != copied)
                std::fprintf(stderr, "Color pan compared %zu/%u, copied %zu/%u\n",
                    work.visibleCopy.pixels, compared, work.blit.pixels, copied);
            CHECK(work.visibleCopy.pixels == compared && work.blit.pixels == copied);
            if (moved) CHECK((published.changes.scroll.planes & ScenePlaneScroll::Color) &&
                published.changes.scroll.source.Area() == moved);
            if (published.window.active) {
                // The GPU may skip the overlap entirely. Also compare the
                // complete contiguous fallback, including under the command.
                SurfaceWork borderWork;
                surfaceWork = &borderWork;
                SpriteLockScope inspect(VisibleSurface);
                const auto* pixels = VisibleSurface->Lock();
                CHECK(pixels);
                const auto input = published.window.Input({pixels, Width, Height, std::size_t(VisibleSurface->Stride())},
                    published.changes.color);
                CHECK(VisibleSurface->Unlock());
                surfaceWork = nullptr;
                CHECK(input.pixels && borderWork.blit.pixels <= border);
                for (int y = 0; y < Height; ++y) {
                    const auto* row = static_cast<const unsigned short*>(input.pixels) + y * (input.pitch / 2);
                    for (int x = 0; x < Width; ++x) CHECK(row[x] == (composite[y * Width + x] & 0xffffu));
                }
            }
            auto expected = composite;
            expected[border + 10] = 0xffff0000u | red;
            CHECK(!submit || Compare_GPU(raster, device, context, expected, true));
            return true;
        };
        const auto start = [&](bool dense) {
            Clear_Batch();
            published.commands.clear();
            batch.frameActive = false;
            CHECK(DepthBuffer->Fill(0xffff) && AlphaBuffer->Fill(127));
            CHECK(TileSurface->Fill(Background) && CompositeSurface->Fill(blue));
            tile.fill(0xffff0000u | Background);
            composite.fill(0xffff0000u | blue);
            if (dense) {
                SpriteLockScope initialize(TileSurface);
                auto* p = static_cast<unsigned short*>(TileSurface->Lock());
                CHECK(p);
                for (unsigned i = border; i < tile.size(); ++i) {
                    p[i] = static_cast<unsigned short>(i * 37);
                    tile[i] = 0xffff0000u | p[i];
                }
                CHECK(TileSurface->Unlock());
            }
            batch.frameActive = true;
            // start() seeds the background directly instead of rendering the
            // first camera frame. Give it the same owner as a real initial
            // PAN, otherwise the first scroll is a viewer change/full redraw.
            const auto owner = Terrain_Stamp(tactical);
            YR::ECS::groundAudience.Begin(owner.audience, owner.fog);
            CHECK(Begin_Terrain_Frame(View, false) && copy() && publish(Width * Height, 0));
            return true;
        };
        const auto pan = [&](int sign, unsigned probe, unsigned copied, bool edit = false, int step = 0) {
            const Point2D delta(sign * 3, sign * 2);
            const auto src = Intersect(View, View - delta);
            const auto dst = src + delta;
            // Independent full-copy reference, including the strips that
            // stay on the old composite and the alternating top border.
            for (int y = 0; y < src.Height; ++y) {
                std::copy_n(tile.data() + (src.Y + y) * Width + src.X, src.Width,
                    composite.data() + (dst.Y + y) * Width + dst.X);
            }
            tile.swap(composite);
            tactical.LastTacPixelX = tactical.TacPixelX;
            tactical.LastTacPixelY = tactical.TacPixelY;
            tactical.TacPixelX -= delta.X;
            tactical.TacPixelY -= delta.Y;
            tactical.IsToRedraw = true;
            SurfaceWork work;
            surfaceWork = &work;
            tactical.Render(CompositeSurface, false, DRAW_PASS_PAN);
            CHECK(TakeManualPan());
            if (edit) {
                const auto ink = static_cast<unsigned short>(blue + 97 * step);
                const Point2D p = step ? Point2D(step % Width, sign > 0 ? Top : Height - 1) : Point2D(47, 40);
                CHECK(TileSurface->Put_Pixel(p, ink) && TileSurface->Get_Pixel(p) == ink);
                tile[p.Y * Width + p.X] = 0xffff0000u | ink;
            }
            const bool ok = copy();
            surfaceWork = nullptr;
            if (work.visibleCopy.pixels != probe || work.blit.pixels != copied)
                std::fprintf(stderr, "Terrain pan probed %zu/%u, copied %zu/%u\n",
                    work.visibleCopy.pixels, probe, work.blit.pixels, copied);
            CHECK(ok && work.visibleCopy.pixels == probe && work.blit.pixels == copied);
            return true;
        };
        CHECK(start(false) && pan(1, view, 0) && publish(border, 0));
        CHECK(pan(-1, 0, 1, true) && publish(border + 1, 0));
        // Both the old and incoming colored point fit a 4 by 3 rectangle.
        CHECK(pan(1, 0, 24) && publish(border + 12, 0));
        CHECK(pan(-1, 0, 24) && publish(border + 12, 0));
        // A CPU foreground write in the uncovered strip stays on the new
        // tile. Missing the whole visible copy must invalidate its mapping.
        CHECK(start(false) && pan(-1, view, 0) && publish(border, 0));
        CHECK(CompositeSurface->Put_Pixel({0, Top}, blue));
        composite[border] = 0xffff0000u | blue;
        CHECK(pan(1, 0, 1) && publish(border + 1, 0));
        CHECK(pan(-1, 0, 2) && pan(1, 0, 0) && publish(Width * Height, 0));
        constexpr unsigned edges = 2 * (view - overlap);
        CHECK(start(true) && pan(1, Width, 2 * view + 1, true) && publish(border, edges + 2, true, overlap));
        CHECK(pan(-1, 0, 0) && publish(border, edges, false, overlap));
        // A missed submit keeps the first GPU move. Replace the second
        // destination from the new ring window, without scanning the overlap.
        CHECK(pan(1, 0, 0) && publish(border, edges));
        CHECK(pan(-1, 0, 0) && publish(border, edges, true, overlap));
        const auto* storage = published.window.storage.get();
        const auto origin = published.window.origin;
        CHECK(storage && !Begin_Terrain_Frame(View, false) && copy() && publish(0, 0));
        // More than one complete revolution in each direction. Keep
        // injecting unique edge colors as the original pattern leaves.
        for (int i = 1; i <= 148; ++i) {
            const int direction = i <= 74 ? 1 : -1;
            CHECK(pan(direction, 0, 1, true, i));
            const Point2D p(i % Width, direction > 0 ? Top : Height - 1);
            CHECK(CompositeSurface->Get_Pixel(p) == (tile[p.Y * Width + p.X] & 0xffffu));
            CHECK(publish(border, edges + 2, true, overlap) && published.window.storage.get() == storage);
        }
        CHECK(origin == published.window.origin);
        CHECK(pan(1, 0, 0) && publish(border, edges, true, overlap));
        Release_Sprite_Device();
        auto expected = composite;
        expected[border + 10] = 0xffff0000u | red;
        Dx11SpriteRaster fresh;
        CHECK(Compare_GPU(fresh, device, context, expected, true));
        CHECK(VisibleSurface->Get_Pixel({10, Top}) == red && published.commands.empty());
        CHECK(VisibleSurface->Get_Pixel({47, 40}) == (expected[40 * Width + 47] & 0xffffu));
        const auto exact = [&](const Surface& surface, const Pixels& frame) {
            SpriteLockScope inspect(&surface);
            const auto* p = static_cast<const unsigned short*>(surface.Lock());
            CHECK(p);
            const auto mismatch = std::mismatch(frame.begin(), frame.end(), p,
                [](unsigned a, unsigned short b) { return (a & 0xffffu) == b; });
            CHECK(surface.Unlock() && mismatch.first == frame.end());
            return true;
        };
        CHECK(exact(*VisibleSurface, expected) && exact(*TileSurface, tile) && exact(*CompositeSurface, composite));

        // In-place replay after a failed present must start from the same
        // rolling base, and use the existing lock without a detached copy.
        CHECK(start(true) && pan(-1, Width, 2 * view) && publish(border, edges, true, overlap));
        expected = composite;
        expected[border + 10] = 0xffff0000u | red;
        {
            SpriteLockScope inspect(VisibleSurface);
            const auto* pixels = VisibleSurface->Lock();
            CHECK(pixels);
            Dx11Presenter unavailable;
            Rgb565FrameView frame{pixels, Width, Height, std::size_t(VisibleSurface->Stride())};
            long error = S_OK;
            CHECK(!Try_Present_Sprites(unavailable, frame, true, error) && FAILED(error));
            CHECK(frame.pixels == pixels && published.commands.empty() && !published.window.active);
            CHECK(VisibleSurface->Unlock() && exact(*VisibleSurface, expected));
        }

        // A skipped visible transfer must resolve the pending pan before
        // the next swap. Only the one edited pixel is already materialized.
        CHECK(start(true) && pan(1, Width, 2 * view + 1, true));
        CHECK(pan(-1, 0, 2 * view - 1 + 2 * overlap) && publish(Width * Height, 0));
        CHECK(exact(*TileSurface, tile) && exact(*CompositeSurface, composite));
        Clear_Batch();
        batch.frameActive = false;
        std::printf("PASS RGB565 pan: first probe %u, solid border %u, sparse copies 24 + compare 12, "
            "dense overlap %u, mirrored edges %u, 148 wrap/reverse frames, missed submit, rebuild and in-place replay.\n",
            view, border, overlap, edges);
        return true;
    }

    bool Check_Terrain_Restore(bool prepare = false)
    {
        Clear_Batch();
        published.commands.clear();
        Tactical::DirtyAreas.Clear();
        batch.frameActive = false;
        CHECK(TileSurface->Fill_Rect(Scene, Background) && CompositeSurface->Fill_Rect(Scene, 0));
        CHECK(DepthBuffer->Fill(0xffff) && AlphaBuffer->Fill(127));
        batch.frameActive = true;
        LogicalSurface = CompositeSurface;
        tactical.IsToRedraw = false;
        tactical.CellRedrawCount = 0;
        tactical.LastTacPixelX = tactical.TacPixelX;
        tactical.LastTacPixelY = tactical.TacPixelY;
        tactical.LastTacticalCoord = tactical.TacticalCoord;
        constexpr unsigned full = Width * (Height - Top);
        const auto background = [&](unsigned pixels) {
            SurfaceWork work;
            surfaceWork = &work;
            tactical.Render(CompositeSurface, false, DRAW_PASS_PAN);
            tactical.Render(CompositeSurface, false, DRAW_PASS_BACKGROUND);
            surfaceWork = nullptr;
            if (work.blit.pixels != pixels)
                std::fprintf(stderr, "Expected %u restored pixels, got %zu\n", pixels, work.blit.pixels);
            CHECK(work.blit.pixels == pixels && batch.terrain.tile == TileSurface);
            return true;
        };
        const auto pixel = [](int x, int y) {
            SpriteLockScope inspect(CompositeSurface);
            return CompositeSurface->Get_Pixel({x, y});
        };
        CHECK(background(full) && background(0));
        // Reads borrow no writable pointers. Without a replay there is
        // nothing to restore, even after touching opposite corners.
        CHECK(TileSurface->Get_Pixel({1, Top}) == Background &&
            CompositeSurface->Get_Pixel_Clip({Width - 1, Height - 1}, View) == Background && background(0));
        // Distant terrain and foreground writes should not span the entire view.
        CHECK(CompositeSurface->Put_Pixel({1, Top}, 0x1234));
        CHECK(TileSurface->Put_Pixel({Width - 1, Height - 1}, 0x4321));
        CHECK(CompositeSurface->Put_Pixel({0, 0}, 0x3210));
        CHECK(background(2) && pixel(1, Top) == Background && pixel(Width - 1, Height - 1) == 0x4321);
        CHECK(pixel(0, 0) == 0x3210 && background(0));
        // Replaying a deferred foreground draw dirties the CPU base too.
        CHECK(Try_Queue_Fill(*CompositeSurface, {4, Top + 1, 5, 3}, 0x5678));
        CHECK(CompositeSurface->Get_Pixel({4, Top + 1}) == 0x5678 && batch.pending.empty());
        CHECK(background(15) && pixel(8, Top + 3) == Background);
        auto* raw = static_cast<unsigned short*>(CompositeSurface->Lock({3, Top}));
        CHECK(raw);
        *raw = 0xf81f;
        CompositeSurface->Unlock();
        CHECK(background(full) && pixel(3, Top) == Background && background(0));
        raw = static_cast<unsigned short*>(TileSurface->Lock({3, Top}));
        CHECK(raw);
        *raw = 0xf800;
        TileSurface->Unlock();
        CHECK(background(full) && pixel(3, Top) == 0xf800 && background(0));
        Release_Sprite_Device();
        CHECK(background(full) && background(0));
        if (prepare) {
            tactical.LastTacPixelX = tactical.TacPixelX + 2;
            Prepare_Terrain(tactical, [] { return true; });
            CHECK(terrainPlan<Rect> && terrainPlan<Rect>->Pending());
        }
        auto* tileBeforeLoss = TileSurface;
        Invalidate_Terrain_Frame();
        CHECK(background(full) && background(0));
        if (prepare) CHECK(tileBeforeLoss == TileSurface && !terrainPlan<Rect>->Pending());
        Forget_Sprite_Surface(CompositeSurface);
        CHECK(background(full) && background(0));
        Clear_Batch();
        batch.frameActive = false;
        return true;
    }

    bool Check_Pan_Base(const Rect& view)
    {
        Clear_Batch();
        published.commands.clear();
        TacticalRect = TacticalDimensions = view;
        const unsigned both = (2 * view.Width - 2) * view.Height;
        const int right = view.X + view.Width - 1;
        const auto copy = [&]() {
            SpriteCopyScope copy(CompositeSurface, view, TileSurface, view);
            CHECK(copy.Copy_Terrain_Base() || CompositeSurface->Blit_From(view, *TileSurface, view));
            copy.Commit();
            CHECK(batch.terrain.tile == TileSurface);
            return true;
        };
        const auto begin = [&](bool mixed = false) {
            batch.frameActive = false;
            CHECK(DepthBuffer->Fill(0xffff) && AlphaBuffer->Fill(127));
            CHECK(TileSurface->Fill_Rect(Scene, Background) && CompositeSurface->Fill_Rect(Scene, 0));
            if (view.X) CHECK(TileSurface->Put_Pixel({0, Top}, 0xabcd));
            if (mixed) CHECK(TileSurface->Put_Pixel({right, Height - 1}, 0x007f));
            batch.frameActive = true;
            CHECK(Begin_Terrain_Frame(view, false));
            Set_Scene_Pan(0, 0);
            CHECK(copy());
            return true;
        };
        const auto shift = [&](int dx, unsigned expected, unsigned short* between = nullptr) {
            tactical.LastTacPixelX = tactical.TacPixelX;
            tactical.LastTacPixelY = tactical.TacPixelY;
            tactical.TacPixelX -= dx;
            tactical.IsToRedraw = true;
            SurfaceWork work;
            surfaceWork = &work;
            tactical.Render(CompositeSurface, false, DRAW_PASS_PAN);
            CHECK(TakeManualPan());
            if (between) *between = 0x1234;
            const bool copied = copy();
            surfaceWork = nullptr;
            if (between) CHECK(work.visibleCopy.pixels == both);
            if (work.blit.pixels != expected)
                std::fprintf(stderr, "Pan expected %u copied pixels, got %zu\n", expected, work.blit.pixels);
            CHECK(copied && work.blit.pixels == expected);
            return true;
        };
        const auto read = [](int x, int y) {
            SpriteLockScope inspect(CompositeSurface);
            return CompositeSurface->Get_Pixel({x, y});
        };
        CHECK(begin() && shift(2, 0));
        CHECK(TileSurface->Get_Pixel({10, Top}) == Background &&
            CompositeSurface->Get_Pixel({right, Height - 1}) == Background && shift(-2, 0));
        CHECK(CompositeSurface->Put_Pixel({10, Top}, 0xf800));
        CHECK(shift(2, both) && read(10, Top) == Background);
        CHECK(begin(true) && shift(-2, both) && read(right - 2, Height - 1) == 0x007f);
        CHECK(shift(2, both) && read(right, Height - 1) == 0x007f);
        CHECK(begin() && shift(-2, 0));
        auto* raw = static_cast<unsigned short*>(TileSurface->Lock({10, Top}));
        CHECK(raw);
        *raw = 0x1234;
        TileSurface->Unlock();
        CHECK(shift(2, both) && read(12, Top) == 0x1234);
        CHECK(begin() && shift(-2, 0));
        // Two swaps brought the escaped tile pointer back to the source.
        // A cached solid result cannot certify the next pan after a bare write.
        *raw = 0x2345;
        CHECK(shift(2, both) && read(12, Top) == 0x2345);
        CHECK(begin() && shift(-2, 0));
        Release_Sprite_Device();
        CHECK(shift(2, both));
        CHECK(begin() && shift(-2, 0));
        CHECK(TileSurface->Put_Pixel({10, Top}, 0x4321));
        CHECK(!Begin_Terrain_Frame(view, false));
        Set_Scene_Pan(0, 0);
        CHECK(copy() && shift(2, both) && read(12, Top) == 0x4321);
        CHECK(begin() && shift(-2, 0));
        // This pointer will belong to the new tile after the next swap.
        // The overlap comparison cannot certify the subsequent restore.
        auto* between = static_cast<unsigned short*>(CompositeSurface->Lock({10, Top}));
        CHECK(between && CompositeSurface->Unlock() && begin());
        CHECK(shift(2, view.Size(), between) && read(10, Top) == 0x1234);
        TacticalRect = TacticalDimensions = View;
        Clear_Batch();
        batch.frameActive = false;
        return true;
    }

    bool Check_Retained(const SHPStruct& shape)
    {
        Clear_Batch();
        published.commands.clear();
        Tactical::DirtyAreas.Clear();
        tactical.CellRedrawCount = 0;
        Map.PlayRect = Rect(0, 0, 1, 1);
        cell.Smudge = smudge.HeapID;
        cell.SmudgeData = 0;
        smudge.ImageData = &shape;
        smudge.Width = smudge.Height = 1;
        const auto camera = [&](int x, int y) {
            tactical.TacPixelX = -48 - x;
            tactical.TacPixelY = 12 - y;
        };
        const auto reset = [&](int y) {
            DepthBuffer->Set_Scroll(0x8000 + y);
            return TileSurface->Fill_Rect(Scene, Background) && CompositeSurface->Fill_Rect(Scene, Background)
                && DepthBuffer->Fill(0xffff) && AlphaBuffer->Fill(127);
        };
        const auto reference = [&](Pixels& result, int x, int y) {
            camera(x, y);
            CHECK(reset(y));
            LogicalSurface = TileSurface;
            tactical.Render_Tiles(RECT_NONE, RECT_NONE, true);
            LogicalSurface = CompositeSurface;
            CHECK(Copy(CompositeSurface, TileSurface) && Read_Composite(result));
            return true;
        };
        Pixels initial, moved, clipped, corner, mark, clean, replay;
        batch.frameActive = false;
        CHECK(reference(initial, 0, 0) && reference(moved, 5, 2) && reference(clipped, 20, 0));
        CHECK(reference(mark, -45, 0));
        CHECK(reference(corner, -20, -20));
        cell.Smudge = SMUDGE_NONE;
        CHECK(reference(clean, 0, 0));
        CHECK(initial != clean && initial != moved);
        cell.Smudge = smudge.HeapID;
        DepthBuffer->Pan(-7, -2, 0xffff);
        AlphaBuffer->Pan(-11, -3, 127);
        CHECK(reset(0));
        batch.frameActive = true;
        const auto blit = [&]() {
            LogicalSurface = CompositeSurface;
            SpriteCopyScope copy(CompositeSurface, View, TileSurface, View);
            CHECK(copy.Copy_Terrain_Base() || CompositeSurface->Blit_From(View, *TileSurface, View));
            copy.Commit();
            CHECK(batch.terrain.tile == TileSurface);
            return true;
        };
        const auto publish = [&](const Pixels& expected) {
            SpriteCopyScope copy(VisibleSurface, Scene, CompositeSurface, Scene);
            CHECK(copy.Copy_Visible_Base());
            copy.Commit();
            CHECK(!published.commands.empty() && Compare_GPU(raster, device, context, expected));
            return true;
        };
        CHECK(Begin_Terrain_Frame(View, false));
        LogicalSurface = TileSurface;
        tactical.Render_Tiles(RECT_NONE, RECT_NONE, true);
        CHECK(blit() && batch.pending.size() == 2);
        CHECK(batch.MayTouch(TileSurface) && batch.MayTouch(CompositeSurface) && !batch.MayTouch(VisibleSurface));
        const auto rows = batch.rows.size();
        auto withForeground = initial;
        withForeground[10 * Width + 12] = (initial[10 * Width + 12] & 0xffff0000u) | 0x7be0u;
        CHECK(Try_Queue_Fill(*CompositeSurface, {12, 10, 1, 1}, 0x7be0));
        CHECK(publish(withForeground));
        const auto prior = published.prefix.id;
        // Full redraw while covered: remove the previous foreground, rebuild
        // the terrain commands twice, then submit only the newest picture.
        for (int i = 0; i != 2; ++i) {
            tactical.Render(CompositeSurface, true, DRAW_PASS_PAN);
            CHECK(TakeManualPan(true));
            LogicalSurface = TileSurface;
            tactical.Render_Tiles(RECT_NONE, RECT_NONE, true);
            SurfaceWork work;
            surfaceWork = &work;
            const bool copied = blit();
            surfaceWork = nullptr;
            CHECK(copied && work.blit.calls == 0 && batch.pending.size() == 2);
        }
        CHECK(publish(initial) && published.prefix.id != prior);
        const auto stream = published.prefix;
        CHECK(stream.id && stream.rows == rows && stream.words && stream.tables);
        CHECK(stream.commandId && stream.commands == batch.terrain.forwarded && stream.commands);
        CHECK(!Begin_Terrain_Frame(View, false) && batch.rows.size() == rows && batch.pending.size() == 2);
        CHECK(blit() && publish(initial));
        CHECK(published.prefix.id == stream.id && published.prefix.rows == rows);
        CHECK(published.prefix.commandId == stream.commandId && published.prefix.commands == stream.commands);
        CHECK(batch.terrain.publishedPrefix && batch.terrain.forwarded == batch.terrain.publishedPrefix);
        // A real CPU read materializes this picture, then the next publish
        // recovers only its immutable terrain storage, never its old planes.
        const auto* retainedCommands = published.commands.data();
        const auto* retainedRows = published.rows.data();
        const auto* retainedWords = published.bytes.data();
        const auto* retainedTables = published.tables.data();
        CHECK(VisibleSurface->Get_Pixel({44, 32}) == (initial[32 * Width + 44] & 0xffff));
        CHECK(published.commands.empty() && published.terrainVersions.HasIdle());
        CHECK(!published.terrainVersions.Borrowed());
        CHECK(!Begin_Terrain_Frame(View, false) && blit());
        // No terrain covers this background sample. Change the live Z plane
        // without invalidating the command stream so stale plane reuse is visible.
        constexpr int planeX = Width - 1, planeY = Top + 1;
        auto* plane = reinterpret_cast<unsigned short*>(DepthBuffer->Get_Buffer_Offset({planeX, planeY - Top}));
        const auto previousDepth = *plane;
        *plane = 0x1234;
        auto changedPlane = initial;
        changedPlane[planeY * Width + planeX] = 0x12340000u | (initial[planeY * Width + planeX] & 0xffff);
        CHECK(publish(changedPlane));
        CHECK(!published.terrainVersions.HasIdle());
        CHECK(published.commands.data() == retainedCommands && published.rows.data() == retainedRows &&
            published.bytes.data() == retainedWords && published.tables.data() == retainedTables);
        CHECK(published.prefix.id == stream.id && published.prefix.commandId == stream.commandId &&
            published.prefix.commands == stream.commands);
        CHECK(published.depth[planeY * Width + planeX] == 0x1234);
        CHECK(published.changes.color.Area() == unsigned(Scene.Size()) &&
            published.changes.depth.Area() == unsigned(Scene.Size()) &&
            published.changes.alpha.Area() == unsigned(Scene.Size()));
        *plane = previousDepth;
        CHECK(!Begin_Terrain_Frame(View, false) && blit() && publish(initial));
        // Removing the foreground cannot disturb the earlier terrain prefix.
        CHECK(!Begin_Terrain_Frame(View, false) && blit());
        CHECK(Try_Queue_Fill(*CompositeSurface, {12, 10, 1, 1}, 0x7be0));
        CHECK(publish(withForeground));
        CHECK(published.prefix.commandId == stream.commandId && published.prefix.commands == stream.commands);
        CHECK(!Begin_Terrain_Frame(View, false) && blit() && publish(initial));
        CHECK(published.prefix.commandId == stream.commandId);
        auto* oldTile = TileSurface;
        enum class BlockCase { Direct, ShortAllocation, ReplacedDevice, MissingRows };
        const auto pan = [&](int dx, int dy, const Pixels& expected, bool clippedEdge = false,
            BlockCase test = BlockCase::Direct) {
            constexpr unsigned remaining = 2;
            tactical.LastTacPixelX = tactical.TacPixelX;
            tactical.LastTacPixelY = tactical.TacPixelY;
            tactical.TacPixelX -= dx;
            tactical.TacPixelY -= dy;
            tactical.IsToRedraw = true;
            // Same live ground and smudge, alternating prepared, stale and
            // expired-budget selections. A stale full box would drop a cut
            // diamond if it were mistaken for the actual partial source.
            const auto motion = TerrainPan<Rect>::Make(View, TacticalDimensions, dx, dy);
            const bool wrong = dx == 20 && !dy, exhausted = dx == -5;
            const auto before = batch.rows.size();
            batch.Prepare_Pan(wrong ? View : motion.source, [&] { return !exhausted; }, &motion.destination);
            const bool recorded = !wrong && !exhausted;
            CHECK(batch.panCommands.commands.size() == (recorded ? 1u : 0u));
            if (test == BlockCase::ShortAllocation) {
                // Model a block with room for terrain but not the smudge.
                // Keep publication storage large enough for the complete list.
                auto& staged = batch.panCommands.commands;
                std::vector<SpriteRasterCommand>(staged).swap(staged);
                CHECK(staged.capacity() < remaining && published.commands.capacity() >= remaining);
            }
            const auto* block = batch.panCommands.commands.data();
            CHECK(batch.terrain.plannedTiles == (exhausted ? 0 : batch.terrain.forwarded));
            CHECK(batch.terrain.forwarded && batch.rows.size() == before && batch.terrainDestination == CompositeSurface);
            const bool preparedCut = clippedEdge && !wrong;
            if (preparedCut) {
                CHECK(batch.panEdges.count && !batch.panEdges.slot[0]);
                CHECK(batch.panRows && batch.panRows->count && !batch.panRows->next);
                CHECK(batch.panRows->cuts[0].slot == 0 && batch.panRows->stream == batch.terrain.id);
            }
            SurfaceWork work;
            surfaceWork = &work;
            tactical.Render(CompositeSurface, false, DRAW_PASS_PAN);
            CHECK(TakeManualPan());
            CHECK(!batch.terrain.plannedTiles);
            if (preparedCut) {
                CHECK(batch.panRows->next && batch.pending.size() == remaining);
                const auto& cut = batch.panRows->cuts[0];
                const auto& actual = batch.pending.front().command;
                CHECK(cut.length == unsigned(actual.height) && actual.firstRow == before);
                CHECK(!std::memcmp(batch.rows.data() + actual.firstRow,
                    batch.panRows->spans + cut.offset, sizeof(SpriteRasterRow) * cut.length));
            }
            const bool copied = blit();
            surfaceWork = nullptr;
            CHECK(copied && work.blit.calls == 0);
            if (!batch.reusingTerrain || batch.pending.size() != remaining)
                std::fprintf(stderr, "pan (%d,%d) reuse=%d pending=%zu/%u rows=%zu/%zu\n", dx, dy,
                    batch.reusingTerrain, batch.pending.size(), remaining, batch.rows.size(), rows);
            CHECK(batch.reusingTerrain && batch.pending.size() == remaining);
            CHECK(clippedEdge ? batch.rows.size() > rows : batch.rows.size() == rows);
            CHECK(batch.pending.front().target.surface == TileSurface);
            CHECK(!batch.terrain.publishedPrefix);
            const auto beforePan = published.prefix.commandId;
            const auto totals = terrainPanTotals;
            CHECK(batch.terrain.recordedTiles == unsigned(recorded));
            if (recorded) {
                CHECK(block == batch.panCommands.commands.data() && !batch.panCommands.classified &&
                    !std::memcmp(block, &batch.pending.front().command, sizeof(*block)));
            }
            // A changed packet must not bypass the ordinary publishing pass.
            // Poison its color coordinates so accidental use is also visible.
            const auto* priorStorage = published.commands.data();
            const bool reject = test == BlockCase::ReplacedDevice || test == BlockCase::MissingRows;
            if (reject) {
                if (test == BlockCase::ReplacedDevice) ++batch.panCommands.owner.device;
                else batch.panCommands.rows = batch.terrain.rows + 1;
                ++batch.panCommands.commands.front().x;
            }
            const bool adopted = recorded && !reject;
            const bool movedBlock = adopted && test != BlockCase::ShortAllocation;
            CHECK(publish(expected));
            CHECK(!batch.terrain.recordedTiles && terrainPanTotals.accepted == totals.accepted + unsigned(adopted));
            CHECK(terrainPanTotals.moved == totals.moved + unsigned(movedBlock));
            if (adopted) CHECK(batch.panCommands.commands.empty());
            if (movedBlock) CHECK(published.commands.data() == block);
            if (test == BlockCase::ShortAllocation) CHECK(published.commands.data() == priorStorage);
            CHECK(!published.prefix.commands || published.prefix.commandId != beforePan);
            return true;
        };
        CHECK(pan(5, 2, moved) && TileSurface != oldTile);
        CHECK(pan(-5, -2, initial) && TileSurface == oldTile);
        // Removing the mark must preserve the tile outside the dirty area.
        CHECK(!Begin_Terrain_Frame(View, false));
        cell.Smudge = SMUDGE_NONE;
        CHECK(Tactical::DirtyAreas.Add(DirtyAreaStruct(Rect(43, 32 - Top, 10, 5), false)));
        LogicalSurface = TileSurface;
        tactical.Wipe_Depth(false, 0, 0, View);
        tactical.Render_Tiles(RECT_NONE, RECT_NONE, false);
        CHECK(blit() && publish(clean) && Read_Composite(replay) && replay == clean);
        CHECK(published.prefix.id == stream.id && published.prefix.rows > rows);
        Tactical::DirtyAreas.Clear();
        CHECK(Begin_Terrain_Frame(Rect(1, Top, Width - 1, View.Height), false) && batch.pending.empty());
        cell.Smudge = smudge.HeapID;
        batch.frameActive = false;
        CHECK(reset(0));
        batch.frameActive = true;
        LogicalSurface = TileSurface;
        tactical.Render_Tiles(RECT_NONE, RECT_NONE, true);
        CHECK(blit() && publish(initial));
        CHECK(published.prefix.id != stream.id);
        // The right edge now cuts through the diamond but misses the mark.
        CHECK(pan(20, 0, clipped, true));
        CHECK(batch.pending.front().command.firstRow == rows && published.prefix.rows > rows);
        CHECK(!Begin_Terrain_Frame(View, false));
        batch.bytes.resize(TerrainHistory::MaxWords + 1);
        CHECK(blit() && publish(clipped));
        CHECK(batch.pending.front().command.firstRow < rows);
        CHECK(Read_Composite(replay) && replay == clipped);
        CHECK(DepthBuffer->Fill(0xffff) && Begin_Terrain_Frame(View, false) && batch.pending.empty());
        const auto restart = [&]() {
            camera(0, 0);
            batch.frameActive = false;
            CHECK(reset(0));
            batch.frameActive = true;
            LogicalSurface = TileSurface;
            tactical.Render_Tiles(RECT_NONE, RECT_NONE, true);
            return true;
        };
        for (auto test : {BlockCase::ShortAllocation, BlockCase::ReplacedDevice, BlockCase::MissingRows}) {
            CHECK(restart() && blit() && publish(initial) && pan(5, 2, moved, false, test));
            CHECK(Read_Composite(replay) && replay == moved);
            CHECK(DepthBuffer->Fill(0xffff) && Begin_Terrain_Frame(View, false));
        }
        std::puts("PASS retained publication storage, stale device and missing rows, GPU comparison and native replay.");
        // A simultaneous left/top cut advances the Z and alpha ring pointers
        // as well as the first retained row and its source byte offsets.
        CHECK(restart());
        CHECK(blit() && publish(initial) && pan(-20, -20, corner, true));
        CHECK(Read_Composite(replay) && replay == corner);
        CHECK(DepthBuffer->Fill(0xffff) && Begin_Terrain_Frame(View, false));
        // The smudge begins at x=43. Cut two pixels off a raw row or into
        // the transparent RLE run. Neither dependency should replay on pan.
        CHECK(restart() && blit() && publish(initial) && pan(-45, 0, mark, true));
        CHECK(batch.pending.back().command.x == 0 && batch.pending.back().command.width == 8);
        CHECK(Read_Composite(replay) && replay == mark);
        CHECK(DepthBuffer->Fill(0xffff) && Begin_Terrain_Frame(View, false));
        // A left cut accumulates independently of the signed shape's initial
        // skip. Invalid cuts must still leave the previous row intact.
        SpriteRasterRow shaped{0, 9, 16, 123, 1};
        CHECK(Clip_Pan_Row(shaped, SceneRasterMode::LitSprite, 0, 7));
        CHECK(Clip_Pan_Row(shaped, SceneRasterMode::LitSprite, 2, 5));
        CHECK(!Clip_Pan_Row(shaped, SceneRasterMode::LitSprite, 65535, 1));
        CHECK(shaped.leadSkip == 1 && shaped.depthOffset == 16 && shaped.firstColumn == 2);
        CHECK(restart() && blit() && AlphaBuffer->Fill(127) && Begin_Terrain_Frame(View, false));
        std::puts("PASS independent TMP command storage adopted once, new command id, smudge suffix, stale/expired plans and RGB565 GPU comparison.");
        smudge.ImageData = nullptr;
        return true;
    }

    bool Check_Removal()
    {
        // Four cells in a 2x2 footprint all draw the same anchored image.
        // Its opaque rectangle reaches the interior of each diamond.
        struct LargeShape {
            SHPFile file{};
            std::array<unsigned char, 30 * 36> pixels{};
        } shape;
        shape.file.Count = 1;
        shape.file.Width = 30;
        shape.file.Height = 96;
        auto& f = shape.file.Frames[0];
        f.Width = 30;
        f.Height = 36;
        f.Top = 59;
        f.Flags = 1;
        f.Offset = static_cast<int>(shape.pixels.data() - reinterpret_cast<const unsigned char*>(&shape.file));
        shape.pixels.fill(2);
        smudge.ImageData = &shape.file;
        smudge.Width = smudge.Height = 2;
        Map.PlayRect = Rect(0, 0, 2, 2);
        tactical.TacPixelX = -48;
        tactical.TacPixelY = 57;
        tactical.CellRedrawCount = 0;
        Tactical::DirtyAreas.Clear();
        const Rect dirty(33, 20, 30, 36);
        const auto mark = [&](bool present) {
            for (int i = 0; i < 4; ++i) {
                auto& part = Map[Cell(2 + i % 2, 2 + i / 2)];
                part.Height = 0;
                part.Smudge = present ? smudge.HeapID : SMUDGE_NONE;
                part.SmudgeData = present ? i : 0;
            }
        };
        const auto draw = [&](bool capture, bool full) {
            Clear_Batch();
            published.commands.clear();
            batch.frameActive = capture;
            LogicalSurface = TileSurface;
            if (full) {
                CHECK(TileSurface->Fill_Rect(Scene, Background));
                CHECK(DepthBuffer->Fill(0xffff) && AlphaBuffer->Fill(127));
                DepthBuffer->Set_Scroll(0x8000);
            }
            tactical.Render_Tiles(RECT_NONE, RECT_NONE, full);
            LogicalSurface = CompositeSurface;
            CHECK(Copy(LogicalSurface, TileSurface));
            return !capture || Copy(VisibleSurface, LogicalSurface);
        };

        // Independent full software references with and without the mark.
        Pixels clean{}, marked{}, replay{};
        mark(false);
        CHECK(draw(false, true) && Read_Composite(clean));
        mark(true);
        CHECK(draw(false, true) && Read_Composite(marked));
        for (Point2D p : {Point2D(48, 21), Point2D(36, 37), Point2D(60, 37), Point2D(48, 53)}) {
            CHECK(clean[p.Y * Width + p.X] != marked[p.Y * Width + p.X]);
        }

        CHECK(draw(true, true));
        unsigned marks = 0;
        for (const auto& command : published.commands) {
            if (command.mode != SceneRasterMode::IndexedSprite) continue;
            CHECK(Bounds(command) == dirty && !command.depthWrite);
            ++marks;
        }
        CHECK(marks == 4 && Compare_GPU(raster, device, context, marked));
        // A later surface consumer materializes frame one, including its tile copy.
        CHECK(Read_Composite(replay) && replay == marked && batch.pending.empty());
        CHECK(TileSurface->Get_Pixel({48, 53}) == (marked[53 * Width + 48] & 0xffff));
        mark(false);
        CHECK(Tactical::DirtyAreas.Add(DirtyAreaStruct(dirty - View.Top_Left(), false)));
        // Keep every pixel and Z value from the previous frame. Only redraw the dirty area.
        CHECK(draw(true, false) && !published.commands.empty());
        for (const auto& command : published.commands)
            CHECK(command.mode == SceneRasterMode::TerrainDepth && Contains(dirty, Bounds(command)));
        CHECK(Compare_GPU(raster, device, context, clean));
        CHECK(Read_Composite(replay) && replay == clean);
        smudge.ImageData = nullptr;
        return true;
    }

    bool Check_Originals(const std::string& dir)
    {
        CD::Override_Swap(true);
        RAMFileClass keys(const_cast<char*>(Keys), static_cast<int>(std::strlen(Keys)));
        INIClass ini;
        ini.Load(keys);
        const auto key = ini.Get_PKey(true);
        MixFileClass base((dir + "/RA2.MIX").c_str(), &key);
        MixFileClass cache("CACHE.MIX", &key), temperate("TEMPERAT.MIX", &key);
        MixFileClass generic("GENERIC.MIX", &key), tem("TEM.MIX", &key);
        {
            MixFileClass snow("SNOW.MIX",&key), sno("SNO.MIX",&key);
            for (const auto* name:{"SROCK01.SNO","TROCK01.TEM"}) {
                SHPReference art(name);
                BuildingSilhouette shape;
                CHECK(Read_Building_Silhouette(shape,&art,0,1,1));
                TerrainTypeClass type("DXROCK");
                type.ImageData=&art;
                type.ImageAllocated=type.IsAnimated=type.IsTiberiumSpawn=false;
                TerrainClass rock;
                rock.Class=&type;
                rock.Strength=100;
                rock.PositionCoord=Coord(384,384,0);
                const auto origin=tactical.Coord_To_Pixel_Absolute(rock.Render_Coord());
                const auto play=Map.PlayRect;
                const bool playing=GameActive, mapped=cell.IsMapped;
                auto* old=cell.OccupierPtr;
                Map.PlayRect=Rect(0,0,1,3);
                cell.IsMapped=GameActive=true;
                cell.OccupierPtr=&rock;
                rock.IsInLimbo=false;
                rock.IsDown=true;
                BuildingProjection cast;
                cast.width=cast.height=96;
                cast.mask.assign(96*96,255);
                const int left=origin.X-48, top=origin.Y-48;
                const auto received=Terrain_Receiver(cast,left,top,0);
                int covered=0;
                if (received.lift)
                    for (int i=0;i<96*96;++i) covered+=received.lift[i]!=0;
                int opaque=0;
                for (auto run:shape.runs) opaque+=run.end-run.x;
                const bool self=Terrain_Receiver(cast,left,top,0,&rock).lift!=nullptr;
                rock.IsInLimbo=true;
                rock.IsDown=false;
                cell.OccupierPtr=old;
                GameActive=playing;
                cell.IsMapped=mapped;
                Map.PlayRect=play;
                type.ImageData=nullptr;
                Clear_Building_Shadows();
                std::printf("%s rock receiver %s %d/%d pixels, self=%d\n",
                    covered==opaque && !self ? "PASS" : "FAIL",name,covered,opaque,self);
                CHECK(covered==opaque && !self);
            }
        }
        {
            SHPReference tree("TREE01.TEM");
            YR::Display::BuildingSilhouette shape;
            YR::Display::BuildingProjection shadow;
            CHECK(YR::Display::Read_Building_Silhouette(shape,&tree,0,1,1));
            CHECK(shadow.ProjectMobile(shape,nullptr,420,false,true));
            const int morning=shadow.x;
            CHECK(shadow.ProjectMobile(shape,nullptr,1020,false,true) && shadow.x<morning);
            std::printf("PASS TREE01.TEM shadow x=%d -> %d\n",morning,shadow.x);
        }
        const char* allied = CCFileClass("GTPOWR.SHP").Is_Available() ? "GTPOWR.SHP" : "GGPOWR.SHP";
        const char* soviet = CCFileClass("NTPOWR.SHP").Is_Available() ? "NTPOWR.SHP" : "NGPOWR.SHP";
        for (const char* name : {allied,soviet}) {
            SHPReference shape(name);
            YR::Display::BuildingSilhouette silhouette;
            YR::Display::BuildingProjection mask;
            std::printf("Building %s has %d frames\n",name,shape.Get_Count());
            CHECK(shape.Get_Count() >= 4);
            for (int frame : {0,1}) {
                CHECK(YR::Display::Read_Building_Silhouette(silhouette,&shape,frame,2,2));
                CHECK(mask.Project(silhouette,720));
                CHECK(std::find(mask.mask.begin(),mask.mask.end(),255)!=mask.mask.end());
                CHECK(mask.Project(silhouette,420));
                const int morning = mask.x;
                CHECK(mask.Project(silhouette,1020) && mask.x < morning);
                CHECK(std::find(mask.mask.begin(),mask.mask.end(),255)!=mask.mask.end());
                std::printf("PASS %s frame %d projected %dx%d\n",name,frame,mask.width,mask.height);
            }
        }
        MixFileClass conquer("CONQUER.MIX",&key), isogen("ISOGEN.MIX",&key), isotemp("ISOTEMP.MIX",&key);
        {
            MixFileClass isourb("ISOURB.MIX",&key);
            // Green shallows, a type-9 beach and dry rocks above a ford.
            CHECK(Check_Stock_Coast("ISOTEM.PAL","WATER01.TEM","SHORE04.TEM",1,480,615,false));
            CHECK(Check_Stock_Coast("ISOTEM.PAL","WATER01.TEM","SHORE42.TEM",30,660,800,false));
            CHECK(Check_Stock_Coast("ISOTEM.PAL","WATER01.TEM","SHORE42.TEM",33,235,395,false));
            CHECK(Check_Stock_Coast("ISOTEM.PAL","WATER01.TEM","WBRDGE01.TEM",5,380,560,false));
            CHECK(Check_Stock_Coast("ISOURB.PAL","WATER01.URB","OVRPS01.URB",1,0,0,false));
            CHECK(Check_Stock_Coast("ISOURB.PAL","WATER01.URB","OVRPS02.URB",5,650,810,false));
            CHECK(Check_Stock_Coast("ISOTEM.PAL","WATER01.TEM","WATER07.TEM",0,420,620,false));
            CHECK(Check_Stock_Coast("ISOURB.PAL","WATER01.URB","WCLIFF04.URB",2,560,750,true));
            CHECK(Check_Stock_Coast("ISOURB.PAL","WATER01.URB","WCLIFA03.URB",1,400,550,true));
            // Ice cliffs are shipped in the expansion archive. The base
            // RA2-only fixture must still work when it isn't installed.
            const auto expansion = dir + "/RA2MD.MIX";
            if (CCFileClass(expansion.c_str()).Is_Available()) {
                MixFileClass snow("ISOSNOW.MIX",&key), md(expansion.c_str(),&key);
                MixFileClass ice("ISOSNOMD.MIX",&key);
                CHECK(Check_Stock_Coast("ISOSNO.PAL","WATER01.SNO","WCLIFX03.SNO",2,195,265,true,true));
            }
        }
        const auto* atlasName = _wgetenv(L"YR_TEST_BUILDING_DEPTH");
        if (atlasName) {
            FILE* source=_wfopen(atlasName,L"rb");
            CHECK(source);
            std::fseek(source,0,SEEK_END);
            const long length=std::ftell(source);
            CHECK(length>0 && length<64*1024*1024);
            std::rewind(source);
            std::vector<unsigned char> atlas(length);
            CHECK(std::fread(atlas.data(),1,atlas.size(),source)==atlas.size());
            std::fclose(source);
            struct MakeArt { const char* name; const char* id; int w,h; };
            for (const auto& art : std::array{
                MakeArt{"GTPOWRMK.SHP","GAPOWR",2,2}, MakeArt{"NTPOWRMK.SHP","NAPOWR",2,2},
                MakeArt{"GTWEAPMK.SHP","GAWEAP",3,5}, MakeArt{"GTCNSTMK.SHP","GACNST",4,4},
                MakeArt{"NTCNSTMK.SHP","NACNST",4,4}, MakeArt{"GTREFNMK.SHP","GAREFN",4,3},
                MakeArt{"GTPILEMK.SHP","GAPILE",2,2}}) {
                SHPReference make(art.name);
                const int count=make.Get_Count()/2;
                CHECK(count>2);
                const auto field=BuildingDepth::Find(atlas,art.id);
                BuildingSilhouette shape;
                BuildingProjection am,pm;
                int changes=0;
                for (int i=0;i<count;++i) {
                    CHECK(Read_Building_Silhouette(shape,&make,i,art.w,art.h));
                    CHECK(am.ProjectBuildup(shape,360,field,i,count));
                    CHECK(pm.ProjectBuildup(shape,1080,field,i,count));
                    if (am.x>pm.x && am.x+am.width>pm.x+pm.width) ++changes;
                }
                CHECK(changes==count);
                CHECK(pm.Project(shape,360,{},field));
                CHECK(am.x==pm.x && am.y==pm.y && am.width==pm.width && am.mask==pm.mask);
                // Compare with frame zero of the separate idle SHP too. Some
                // parts of the MK frame become independent idle attachments.
                std::string file=std::string(art.name,6)+".SHP";
                if (!CCFileClass(file.c_str()).Is_Available()) file[1]='G';
                CHECK(CCFileClass(file.c_str()).Is_Available());
                SHPReference finished(file.c_str());
                BuildingSilhouette idleBody;
                BuildingProjection before;
                CHECK(Read_Building_Silhouette(idleBody,&finished,0,art.w,art.h));
                CHECK(pm.Project(idleBody,360,{},field));
                CHECK(before.Project(shape,360));
                auto gap=[&](const BuildingProjection& p) {
                    return (std::max)({std::abs(p.x-pm.x),std::abs(p.y-pm.y),
                        std::abs(p.x+p.width-pm.x-pm.width),std::abs(p.y+p.height-pm.y-pm.height)});
                };
                CHECK(gap(am)<=gap(before));
                std::printf("PASS buildup %s: %d directional frames, idle bounds gap %d -> %d px, depth=%d\n",
                    art.name,changes,gap(before),gap(am),field.pixels!=nullptr);
            }
            const auto depth=BuildingDepth::Find(atlas,"NACNST");
            CHECK(depth.pixels && depth.width>150);
            SHPReference yard("NGCNST.SHP"), idle("NGCNST_C.SHP"), work("NGCNST_B.SHP");
            BuildingSilhouette base,claw,arm;
            CHECK(Read_Building_Silhouette(base,&yard,0,4,4));
            unsigned mapped=0, bodyPixels=0;
            for (const auto& run:base.runs) for (int u=run.x;u<run.end;++u) {
                ++bodyPixels;
                if (depth.Height(u,run.y)>=0) ++mapped;
            }
            std::printf("Building NACNST atlas coverage %u/%u, SHP x=%d w=%d y=%d..%d\n",
                mapped,bodyPixels,base.left,base.width,base.runs.front().y,base.runs.back().y);
            CHECK(mapped*10>bodyPixels*9);
            for (const char* id : {"NACNST","GAWEAP"}) {
                const auto field=BuildingDepth::Find(atlas,id);
                if (!field.pixels) continue;
                FacadeLight morning, evening, cached;
                morning.Bake(field,420);
                evening.Bake(field,1020);
                FacadeNormals normals;
                normals.Prepare(field);
                cached.Bake(field,420,0.45f,&normals);
                CHECK(cached.gain==morning.gain);
                cached.Bake(field,1020,0.45f,&normals);
                CHECK(cached.gain==evening.gain);
                unsigned changed=0, lit=0, dark=0, jumps=0, pairs=0;
                CHECK(morning.minutes==420 && evening.minutes==1020);
                for (size_t i=0;i<morning.gain.size();++i) {
                    const int a=morning.gain[i], b=evening.gain[i];
                    if (!field.pixels[i]) { CHECK(a==128 && b==128); continue; }
                    CHECK(a>=99 && a<=167 && b>=99 && b<=167);
                    if (i%field.width && field.pixels[i-1]) {
                        ++pairs;
                        jumps+=std::abs(a-morning.gain[i-1])>=24;
                    }
                    changed+=std::abs(a-b)>12;
                    lit+=a>134 || b>134;
                    dark+=a<112 || b<112;
                }
                std::printf("%s directional surface changed=%u lit=%u dark=%u\n",id,changed,lit,dark);
                CHECK(changed>500 && lit>500 && dark>500);
                CHECK(pairs && jumps*10<pairs);
                morning.Bake(field,660,0);
                CHECK(std::all_of(morning.gain.begin(),morning.gain.end(),[](int g){ return g==128; }));
            }
            CHECK(Read_Building_Silhouette(claw,&idle,0,1,1));
            CHECK(Read_Building_Silhouette(arm,&work,10,1,1));
            BuildingProjection projected;
            const BuildingPart attachment{&claw,0,0}, production{&arm,0,0};
            CHECK(projected.Project(base,660,{&attachment,1},depth));
            const auto day=projected;
            CHECK(projected.Project(base,660,{&production,1},depth) && projected.mask!=day.mask);
            CHECK(projected.Project(base,660,{&attachment,1},depth) && projected.mask==day.mask);
            CHECK(projected.Project(base,0,{&attachment,1},depth));
            CHECK(projected.mask!=day.mask);
            const auto coverage=[](const BuildingProjection& p,int u,int v) {
                if (u<p.x || u>=p.x+p.width || v<p.y || v>=p.y+p.height) return 0;
                return int(p.mask[(v-p.y)*p.width+u-p.x]);
            };
            // The former filled bounds cast a stationary rectangle behind
            // the Soviet yard even with the sun behind the structure.
            unsigned sharedRear=0, opaqueDay=0, edge=0;
            for (int v=-60;v<180;++v) for (int u=-140;u<170;++u) {
                const int a=coverage(day,u,v);
                if (a==255) ++opaqueDay;
                if (a && a<255) ++edge;
                if (v<-10 && a && coverage(projected,u,v)) ++sharedRear;
            }
            std::printf("Building NACNST at 11h opaque=%u feathered=%u sharedRear=%u\n",opaqueDay,edge,sharedRear);
            CHECK(opaqueDay>100 && edge>50 && sharedRear<100);
            // Inspect the exposed front of the yard. Long parallel streaks
            // produce many crossings even when total shaded area looks right.
            for (int minute : {480,660,720}) {
                CHECK(projected.Project(base,minute,{&attachment,1},depth));
                unsigned solid=0, most=0;
                for (int v=55;v<130;++v) {
                    unsigned crossings=0;
                    bool previous=false;
                    for (int u=15;u<150;++u) {
                        const bool shaded=coverage(projected,u,v)>100;
                        if (shaded) ++solid;
                        if (shaded!=previous) ++crossings;
                        previous=shaded;
                    }
                    most=(std::max)(most,crossings);
                }
                std::printf("Building NACNST at %d min solid=%u max crossings=%u\n",minute,solid,most);
                CHECK(solid>500 && most<=4);
            }
        }
        CCFileClass pal("ISOTEM.PAL");
        unsigned char values[768];
        CHECK(pal.Is_Available() && pal.Read(values, sizeof(values)) == sizeof(values));
        PaletteClass palette;
        for (int i = 0; i < 256; ++i)
            palette[i] = RGBClass(values[3*i] << 2, values[3*i+1] << 2, values[3*i+2] << 2);
        LightConvertClass drawer(palette, palette, *TileSurface);
        for (const char* name : {"CRATER01.TEM", "BURNT01.TEM", "CRATER06.TEM", "BURNT06.TEM",
                "CRATER12.TEM", "BURNT12.TEM"}) {
            SHPReference shape(name);
            CHECK(shape.Get_Count() > 0 && !shape.Loaded);
            auto* previous = cell.Drawer;
            cell.Drawer = &drawer;
            const bool ok = Check_Pass(Pass::Original, shape) && shape.Loaded && shape.Data
                && Check_Pass(Pass::Original, *shape.Data);
            cell.Drawer = previous;
            smudge.ImageData = nullptr;
            CHECK(ok);
            std::printf("PASS %s with ISOTEM.PAL\n", name);
        }
        return true;
    }
};
} // namespace

int main(int argc, char** argv)
{
    if ((argc != 2 && argc != 3) || (std::strcmp(argv[1], "warp") && std::strcmp(argv[1], "hardware"))) return 2;
    const bool warp = !std::strcmp(argv[1], "warp");
    const bool onlyPlan = argc == 3 && !std::strcmp(argv[2], "--terrain-plan");
    const bool onlyCommands = argc == 3 && !std::strcmp(argv[2], "--pan-commands");
    const bool full = !onlyPlan && !onlyCommands;
    if (onlyPlan) SetEnvironmentVariableA("YR_X64_ECS_WORKERS", "0");
    YR::Simd::Initialize("Auto");
    SetEnvironmentVariableA("YR_X64_GPU_TERRAIN", "1");
    SetEnvironmentVariableA("YR_X64_GPU_SPRITES", "1");
    SetEnvironmentVariableA("YR_X64_GPU_SHROUD", "1");
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> context;
    if (FAILED(D3D11CreateDevice(nullptr, warp ? D3D_DRIVER_TYPE_WARP : D3D_DRIVER_TYPE_HARDWARE, nullptr,
        0, nullptr, 0, D3D11_SDK_VERSION, &device, nullptr, &context)) ||
        device->GetFeatureLevel() < D3D_FEATURE_LEVEL_11_0) return warp ? 1 : 77;

    Map.MapClass::One_Time();
    ColorSetup::Set_RGB565();
    RulesClass rules;
    Rule = &rules;
    Tactical tactical;
    if (full && (!Check_Diamond_Storage() || !Check_Coast_Masks() || !Check_Pending_Targets() || !Check_Initial_Background(*device.Get(), *context.Get()) ||
        !Check_Dense_Window(*device.Get(), *context.Get()) ||
        !Check_Background_Blit(800, {0, 16, 632, 568}) ||
        !Check_Background_Blit(641, {3, 16, 632, 568}))) return 1;
    if (full) std::puts("PASS 632x568 pan: one probe, solid 0/0, odd stride sparse 1/6 visible pixels, redraw and escaped pointers.");
    TacticalRect = TacticalDimensions = View;
    std::unique_ptr<DSurface> tile(DSurface::Create_Memory_Surface(Width, Height));
    std::unique_ptr<DSurface> composite(DSurface::Create_Memory_Surface(Width, Height));
    std::unique_ptr<DSurface> visible(DSurface::Create_Memory_Surface(Width, Height));
    if (!tile || !composite || !visible) return 1;
    TileSurface = tile.get();
    CompositeSurface = composite.get();
    VisibleSurface = visible.get();
    ZBuffer depth(View);
    ABuffer alpha(View);
    DepthBuffer = &depth;
    AlphaBuffer = &alpha;
    PaletteClass palette(RGBClass(0, 0, 0));
    for (int i = 1; i < 256; ++i) palette[i] = RGBClass(i, (i * 43) & 255, 255 - i);
    LightConvertClass drawer(palette, palette, *tile);
    Tile image;
    IsometricTileTypeClass ground(ISOTILE_CLEAR, 0, 0, "CLEAR");
    ground.ImageData = IsoTileSet::From_File_Data(&image, sizeof(image));
    if (!ground.ImageData) return 1;
    SmudgeTypeClass smudge("TEST");
    const Cell locations[]{{1, 1}, {2, 2}, {1, 2}, {2, 1}, {2, 3}, {3, 2}, {3, 3}};
    CellClass cells[std::size(locations)];
    for (std::size_t i = 0; i < std::size(cells); ++i) {
        auto& c = cells[i];
        Map.Array[locations[i].X + locations[i].Y * MAP_CELL_H] = &c;
        c.Set_CellID(locations[i]);
        c.ITType = static_cast<IsometricTileType>(IsometricTileTypes.ID(&ground));
        c.SubTile = 0;
        c.Height = i == 1 ? 2 : 0;
        c.Drawer = &drawer;
        c.TileBrightness = 860;
    }
    Fixture fixture{*device.Get(), *context.Get(), tactical, cells[0], smudge};
    if (full) {
        // Cell (1,1) projects to (-30,30). Crop its centre and sample the
        // original TMP offsets at row 14, including a one-pixel shift.
        const auto oldRect=Map.PlayRect;
        Map.PlayRect=Rect(0,0,1,3);
        BuildingProjection p;
        p.width=4; p.height=1; p.mask.assign(4,255);
        if (Terrain_Receiver(p,-2,44,0).lift) return 1;
        cells[0].Ramp=1;
        const auto saved=image.z;
        image.z.fill(16);
        image.z[449]=10;
        image.z[450]=7;
        const auto patch=Terrain_Receiver(p,-2,44,0);
        if (!patch.lift || patch.lift[0]!=0 || patch.lift[1]!=6 || patch.lift[2]!=9 || patch.lift[3]!=0) {
            std::fputs("FAIL TMP slope shadow depth\n",stderr);
            return 1;
        }
        const auto shifted=Terrain_Receiver(p,-1,44,0);
        if (!shifted.lift || shifted.lift[0]!=6 || shifted.lift[1]!=9) return 1;
        cells[0].Ramp=0;
        image.z=saved;
        Map.PlayRect=oldRect;
        std::puts("PASS TMP slope shadow depth and panning.");
    }
    // Check_Terrain_Restore expects the original empty play rectangle.
    // The comparisons below deliberately map a real cell and read raw pixels.
    bool ok = onlyCommands || (onlyPlan ? (fixture.Check_Native_Bands() && fixture.Check_Shroud_Edge() &&
        fixture.Check_Terrain_Restore(true) &&
        fixture.Check_Scroll_Plan() && fixture.Check_Terrain_Plan(cells[1]) && fixture.Check_Request_Order() && fixture.Check_Late_Requests() &&
        fixture.Check_Pan_Handoff(true) && fixture.Check_Pan_Handoff(false)) :
        fixture.Check_Command_Bar(0) && fixture.Check_Command_Bar(3) &&
        fixture.Check_Visible_Base() && fixture.Check_Color_Pan() && fixture.Check_Terrain_Restore() &&
        fixture.Check_Pan_Base(View) &&
        fixture.Check_Pan_Base(Rect(3, Top, Width - 6, Height - Top)));
    for (bool rle : {true, false}) {
        if (!ok) break;
        Shape shape(rle);
        if (onlyCommands) {
            ok = fixture.Check_Retained(shape.file);
            smudge.ImageData = nullptr;
            continue;
        }
        for (Pass pass : {Pass::Full, Pass::Dirty, Pass::CellRedraw, Pass::Pan, Pass::Multi,
                Pass::Overhang, Pass::Overlap, Pass::Shroud}) {
            if (onlyPlan && pass != Pass::Dirty && pass != Pass::CellRedraw && pass != Pass::Pan && pass != Pass::Overhang) continue;
            image.record.IsHasExtraData = pass == Pass::Overlap;
            if (!(ok = fixture.Check_Pass(pass, shape.file, onlyPlan))) {
                std::fprintf(stderr, "Failed pass %d, RLE=%d\n", static_cast<int>(pass), rle);
                break;
            }
        }
        image.record.IsHasExtraData = false;
        if (ok && !onlyPlan) ok = fixture.Check_Retained(shape.file);
        smudge.ImageData = nullptr;
        if (!ok) break;
    }
    if (ok && full && argc == 3) ok = fixture.Check_Originals(argv[2]);
    if (ok && full) ok = fixture.Check_Removal();
    batch.frameActive = false;
    Clear_Batch();
    published.commands.clear();
    Tactical::DirtyAreas.Clear();
    for (auto& c : cells) {
        const auto location = c.Fetch_CellID();
        Map.Array[location.X + location.Y * MAP_CELL_H] = nullptr;
        c.Drawer = nullptr;
    }
    ground.ImageData = smudge.ImageData = nullptr;
    LogicalSurface = TileSurface = VisibleSurface = CompositeSurface = nullptr;
    DepthBuffer = nullptr;
    AlphaBuffer = nullptr;
    if (!ok) return 1;
    if (onlyCommands) {
        std::printf("PASS direct and copied pan commands with RLE/raw smudge on %s.\n", argv[1]);
        return 0;
    }
    if (onlyPlan) {
        std::printf("PASS prepared terrain on %s: invalidation, RLE and raw tile/dirty/pan GPU replay against CPU.\n", argv[1]);
        return 0;
    }
    std::printf("PASS terrain smudges: retained command bar, visible RGB565 reuse and escaped writes, sparse base restore, solid pan, RLE/raw, retained foreground removal, pan/reverse/clip, ring resets, "
        "full/dirty/cell, 2x2 removal, depth, order, shroud and replay on %s.\n", argv[1]);
    return 0;
}
