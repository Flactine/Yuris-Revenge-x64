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
#include "game/render_actor.h"
#include "layer.h"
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
#include "actor_replay.h"
#include "game/frozen_turret.h"
#include "game/extensions/yrpp_b_native.h"
#include "game/terrain_art.h"
#include "game/ecs/frozen_fog.h"
#include "palette_bank.h"
#include "rgb888_frame_test.h"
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

bool Read_GPU(ID3D11Device& device, ID3D11DeviceContext& context, ID3D11ShaderResourceView* scene, Pixels& out)
{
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
    std::memcpy(out.data(), mapped.pData, sizeof(out));
    context.Unmap(staging.Get(), 0);
    return true;
}

// Verify provenance before publication relocates table offsets. This uses the
// real converter bank, independently of the GPU's captured table resource.
bool Check_Bank_Capture()
{
    auto* bank = PaletteBank888::Active();
    if (!bank || !batch.indexed.Matches(batch.tables)) return false;
    unsigned found = 0;
    for (const auto& entry : batch.lookups) {
        const auto source = bank->Lookup(reinterpret_cast<const void*>(entry.key), entry.size);
        if (source.pixels.empty()) continue; // Integer shade rows are not palettes.
        const auto capture = batch.indexed.Colors();
        if (entry.offset > capture.size() || source.pixels.size() > capture.size() - entry.offset ||
            std::memcmp(source.pixels.data(), capture.data() + entry.offset, source.pixels.size_bytes())) return false;
        ++found;
    }
    return found != 0;
}

// Independent small CPU replay for the immutable ordinary fog commands. It
// checks all pixels, signed Z, clip skips and shadow rounding, not just whether
// the additional output view exists. These fixture-only scans cover 32x24.
bool Reference_High(const SpriteRasterInput& in, Pixels& high)
{
    std::array<unsigned short, Width * Height> z{};
    const auto* base = static_cast<const unsigned char*>(in.planes.color);
    for (unsigned y = 0; y < Height; ++y) {
        const auto* line = reinterpret_cast<const unsigned short*>(base + y * in.planes.pitch);
        for (unsigned x = 0; x < Width; ++x) {
            const unsigned p = y * Width + x;
            high[p] = BGRA8::Pack(RGB8::Display565(line[x])).word;
            z[p] = in.planes.depth.empty() ? 65535 : in.planes.depth[p];
        }
    }
    const auto* bytes = reinterpret_cast<const unsigned char*>(in.bytes.data());
    const auto colors = published.indexed.Colors();
    for (const auto& cmd : in.commands) {
        const bool indexed = cmd.mode == SceneRasterMode::IndexedSprite;
        const bool shadow = cmd.mode == SceneRasterMode::ShadowSprite;
        if ((!indexed && !shadow && cmd.mode != SceneRasterMode::LitSprite) || cmd.Ordered_RLE() ||
            cmd.voxelSlot != SpriteRasterCommand::NoVoxel || cmd.Light_Only() || cmd.lightStride ||
            (shadow && (cmd.tint >> 16))) return false;
        for (int y = 0; y < cmd.height; ++y) {
            const auto& row = in.rows[cmd.firstRow + y];
            const auto paint = [&](int x, unsigned index, unsigned sample) {
                if (!index) return true;
                const unsigned p = (cmd.y + y) * Width + cmd.x + x;
                const int depth = row.depthOffset == SpriteRasterRow::FlatDepth ? row.baseZ
                    : cmd.baseZ - static_cast<signed char>(bytes[row.depthOffset + sample]);
                if (depth >= int(z[p])) return true;
                if (shadow) {
                    unsigned result = 0xff000000u;
                    for (unsigned shift : {0u, 8u, 16u})
                        result |= ((((high[p] >> shift) & 255u) + 1u) / 2u) << shift;
                    high[p] = result;
                } else {
                    const unsigned alpha = in.planes.alpha.empty() ? 127 : in.planes.alpha[p];
                    if (alpha >= 256) return true;
                    const unsigned shade = cmd.shadeOffset == SpriteRasterCommand::NoShade ? 0 : in.tables[cmd.shadeOffset + alpha];
                    const auto at = cmd.paletteOffset + (index | shade);
                    if (at >= colors.size()) return false;
                    high[p] = colors[at].word;
                    if (cmd.tint & 65535u) high[p] |= BGRA8::Pack(RGB8::Display565(static_cast<unsigned short>(cmd.tint))).word;
                }
                if (cmd.depthWrite) z[p] = static_cast<unsigned short>(depth);
                return true;
            };
            if (indexed || (shadow && row.pixelCount)) {
                for (int x = 0; x < cmd.width; ++x)
                    if (!paint(x, bytes[row.rleOffset + x], unsigned(x))) return false;
                continue;
            }
            unsigned cursor = 0;
            int skip = row.leadSkip;
            while (skip > 0 && cursor < row.rleSize) {
                const unsigned index = bytes[row.rleOffset + cursor++];
                if (index) --skip;
                else { if (cursor == row.rleSize) return false; skip -= bytes[row.rleOffset + cursor++]; }
            }
            if (skip > 0) continue;
            const int cut = row.depthOffset == SpriteRasterRow::FlatDepth ? 0 : int(row.firstColumn);
            const int first = -skip - cut;
            for (int x = first; x < cmd.width && cursor < row.rleSize;) {
                const unsigned index = bytes[row.rleOffset + cursor++];
                if (!index) {
                    if (cursor == row.rleSize) return false;
                    x += bytes[row.rleOffset + cursor++];
                } else {
                    if (x >= 0 && !paint(x, index, unsigned(x - first))) return false;
                    ++x;
                }
            }
        }
    }
    return true;
}

bool Compare_GPU(Dx11SpriteRaster& raster, ID3D11Device& device, ID3D11DeviceContext& context, const Pixels& cpu,
    bool frame = false, Pixels* precise = nullptr)
{
    SpriteLockScope lock(VisibleSurface);
    const auto* pixels = VisibleSurface->Lock();
    if (!pixels) return false;
    const SpriteRasterInput input{Width, Height, {}, {}, published.commands,
        published.rows, published.bytes, published.tables, published.projections,
        {pixels, static_cast<std::size_t>(VisibleSurface->Stride()), published.depth, published.alpha}};
    Pixels old{}, paired{}, expected{}, high{};
    bool ok = Read_GPU(device, context, raster.Render(device, context, input), old) && old == cpu;
    if (ok) ok = published.indexed.Matches(published.tables) && Reference_High(input, expected);
    RasterFailure why{};
    ColorOutput888 output{published.indexed, 4 * 1024 * 1024};
    auto* view = ok ? raster.Render_Checked(device, context, input, why, &output) : nullptr;
    if (ok) ok = view && why == RasterFailure::None && output.status == ColorStatus888::Ready &&
        Read_GPU(device, context, view, paired) && paired == cpu &&
        Read_GPU(device, context, output.view, high) && high == expected;
    if (ok && precise) *precise = high;
    if (ok && frame) {
        std::array<BGRA8, Width * Height> image;
        for (unsigned i = 0; i < image.size(); ++i) image[i] = {expected[i]};
        ok = FrameProbe888::CheckScene(device, context, *output.view, Width, Height, image);
    }
    VisibleSurface->Unlock();
    if (!ok) std::fprintf(stderr, "Fog CPU/565/Z/RGB888 mismatch: failure=%u status=%u mode=%u.\n",
        unsigned(why), unsigned(output.status), output.rejectedMode);
    return ok;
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

// Independent of GPU state. The high count stresses only the bit set;
// no test map, object list or save is enlarged.
bool CheckFrozenCandidates()
{
    using namespace YR::ECS;
    FrozenFogView view;
    const int prefix = LayerMask::Capacity, count = prefix + 3;
    {
        FrozenFogView::Pass cold(&view, count, -32, -50, 64, 100);
        if (cold.Reusing()) return false;
        for (int i = cold.Next(0); i < count; i = cold.Next(i + 1)) {
            if (i == 63) continue; // Currently hidden: never exclude by CanDraw.
            const int x = i == 64 ? -206 : i == prefix - 1 ? 159 : 2048;
            cold.Observe(i, x, -4, 48, 8);
        }
        cold.Complete();
    }
    {
        FrozenFogView::Pass shifted(&view, count, -32 + 128, -50, 64, 100);
        if (!shifted.Reusing() || shifted.Next(0) != 63 || shifted.Next(64) != 64 ||
            shifted.Next(65) != prefix - 1 || shifted.Next(prefix) != prefix ||
            shifted.Next(prefix + 1) != prefix + 1 || shifted.Next(count) != count) return false;
        FrozenFogView::Pass nested(&view, count, 1000, 900, 64, 100);
        if (nested.Reusing() || nested.Next(0) != 0) return false;
        nested.Observe(63, 0, 0, 10, 10);
        nested.Complete();
        if (shifted.Next(0) != 63) return false;
    }
    {
        FrozenFogView::Pass outside(&view, count, -32 + 129, -50, 64, 100);
        if (outside.Reusing() || outside.Next(0) != 0) return false;
        outside.Observe(0, 3000, 0, 8, 8);
        // Abandon: a partial pass cannot restrict the next draw.
    }
    {
        FrozenFogView::Pass interrupted(&view, count, 97, -50, 64, 100);
        if (interrupted.Reusing()) return false;
        FogRecordsChanged();
        if (interrupted.Current() || interrupted.Next(2) != count) return false;
        interrupted.Complete();
    }
    {
        FrozenFogView::Pass rebuilt(&view, count, 97, -50, 64, 100);
        if (rebuilt.Reusing()) return false;
        rebuilt.Observe(0, INT_MIN, INT_MAX, INT_MAX, 3);
        rebuilt.Complete();
    }
    {
        FrozenFogView::Pass retired(&view, count, 97, -50, 64, 100);
        if (!retired.Reusing() || retired.Next(0) != 1) return false;
        RetireWorldViews();
        if (retired.Current() || retired.Next(1) != count) return false;
    }
    FrozenFogView::Pass fresh(&view, count, 97, -50, 64, 100);
    if (fresh.Reusing() || fresh.Next(0) != 0) return false;
    std::puts("PASS frozen fog mask, clipped margins, unsampled slot, native tail, nested pass and world retirement.");
    return true;
}

// Seed a single render record from cell (0,0), without changing visibility or discovery state.
bool Register(FoggedObjectClass& snapshot, RTTIType kind)
{
    snapshot.RTTI = kind;
    snapshot.Position = Coord(128, 128, 0);
    snapshot.BoundingRect = Rect(-4, kind == RTTI_BUILDING ? -2 : 13, 9, 4);
    return FoggedObjectClass::FoggedObjectIndex.Add_Index(INT_MAX - kind, &snapshot);
}

bool Run(Dx11SpriteRaster& raster, ID3D11Device& device, ID3D11DeviceContext& context, Tactical& tactical, CellClass& cell,
    FoggedObjectClass& snapshot, bool dirty, bool shifted = false, bool flat = false, bool customTerrain = false)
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
            if (!Check_Bank_Capture()) return false;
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
    const unsigned expected = (drill || customTerrain) ? 0x001fu : attachment ? 0x07e0u : 0xf800u;
    if (!(body & expected) || (body >> 16) == 0xffffu ||
        (shadow & 0xffffu) != ((Background >> 1) & 0x7bef) || (shadow >> 16) == 0xffffu) {
        std::fprintf(stderr, "Missing snapshot body, attachment or shadow: %08X / %08X.\n", body, shadow);
        return false;
    }
    return !dirty || ((cpu[8 * Width + 15] & 0xffffu) == Background && (cpu[10 * Width + 12] & 0xffffu) == Background);
}

// A red finished sheet and three differently offset green construction
// frames make a wrong sheet, a wrong stage or a stray foundation visible.
struct MakeSheet {
    SHPFile file{};
    std::array<SHPFrame, 5> other{};
    std::array<std::array<unsigned char, 8>, 4> rows{};
    MakeSheet()
    {
        file.Count = 6;
        file.Width = 9;
        file.Height = 4;
        rows.fill({8, 0, 2, 0, 2, 2, 2, 2});
        auto& first = file.Frames[0];
        first.Width = 6;
        first.Height = 4;
        first.Flags = 3;
        first.Offset = int(reinterpret_cast<char*>(rows.data()) - reinterpret_cast<char*>(&file));
        for (unsigned i = 0; i < other.size(); ++i) {
            other[i] = first;
            other[i].Left = (i + 1) % 3;
        }
    }
};

bool Check_Site_Stages(Dx11SpriteRaster& raster, ID3D11Device& device, ID3D11DeviceContext& context,
    Tactical& tactical, CellClass& cell, HouseClass& owner, BuildingTypeClass& type, DepthShape& depth)
{
    using namespace YR;
    struct Owner {
        Common::Detail::Identity prior = Common::Detail::current;
        Owner() { Common::Detail::current = {23, Common::Phase::Running, 0}; }
        ~Owner() { Common::Detail::current = prior; }
    } phase;
    struct Site : BuildingClass {
        LayerType In_Which_Layer() const override { return LAYER_GROUND; }
        Rect Get_Render_Rect() override { return SceneRect; }
        bool change{};
        mutable bool bound{};
        void Draw_It(const Point2D& at, const Rect& clip) const override
        {
            bound = RenderActorScope::Bound(this) && !ECS::activeActorDraw;
            if (change) {
                const_cast<Site*>(this)->CurrentMission = MISSION_DECONSTRUCTION;
                IsToDisplay = true;
            }
            BuildingClass::Draw_It(at, clip);
        }
    } site;
    auto& layer = DisplayClass::Layer[LAYER_GROUND];
    auto savedPrograms = std::move(actorCommands);
    actorCommands = std::make_unique<ActorCommands>();
    const auto originalDepth = depth.samples;
    MakeSheet make;
    Shape bib;
    const auto previousMake = type.Anims[BSTATE_CONSTRUCTION];
    const auto previousStrength = type.MaxStrength;
    const bool active = GameActive, mapped = cell.IsMapped, covered = cell.IsFogged;
    auto* previous = cell.OccupierPtr;
    type.BuildupData = &make.file;
    type.BibShape = reinterpret_cast<const ShapeSet*>(&bib.file);
    type.MaxStrength = 100;
    type.Anims[BSTATE_CONSTRUCTION].Start = 0;
    type.Anims[BSTATE_CONSTRUCTION].Count = 3;
    type.Anims[BSTATE_CONSTRUCTION].Rate = 1;
    tactical.TacPixelX = -16;
    tactical.TacPixelY = -10;
    site.Class = &type;
    site.House = &owner;
    site.PositionCoord = Coord(128, 128, 0);
    site.IsInLimbo = site.IsFogged = site.IsVisible = false;
    site.IsDown = true;
    site.Cloak = UNCLOAKED;
    site.Strength = 100;
    cell.OccupierPtr = &site;
    cell.IsMapped = GameActive = true;
    cell.IsFogged = false;
    DrawShapeShadows = false;
    auto clear = [&](bool deferred) {
        batch.frameActive = false;
        Clear_Batch();
        published.commands.clear();
        LogicalSurface = TileSurface;
        TileSurface->Fill_Rect(SceneRect, Background);
        DepthBuffer->Fill(0xffff);
        AlphaBuffer->Fill(127);
        Tactical::DirtyAreas.Clear();
        localLights.Begin(unsigned(Frame));
        batch.frameActive = deferred;
        if (deferred) Begin_Terrain_Frame(SceneRect, true);
    };
    const auto pose = [&](bool making, bool selling, int stage) {
        site.BState = making ? BSTATE_CONSTRUCTION : BSTATE_IDLE;
        site.CurrentMission = selling ? MISSION_DECONSTRUCTION : making ? MISSION_CONSTRUCTION : MISSION_GUARD;
        site.ActuallyPlacedOnMap = !making || selling;
        site.Animation.Set_Stage(stage);
        site.IsToDisplay = true;
    };
    const auto compare = [&](bool frozen, bool making, int stage, bool keep, Pixels* gate = nullptr) {
        Pixels cpu{};
        for (bool gpu : {false, true}) {
            clear(gpu);
            site.bound = false;
            {
                if (gpu) actorCommands->Prepare(ActorTestCapture::Device(), [] { return true; });
                ActorTestCapture prepared(gpu);
                if (gpu && !prepared) return false;
                tactical.Render_Fogged_Objects(RECT_NONE, RECT_NONE, true);
                tactical.Render_Buildings(RECT_NONE, RECT_NONE, true);
            }
            if (site.bound == frozen || ECS::activeActorDraw) {
                std::fprintf(stderr, "Static site: frozen=%d bound=%d\n", frozen, site.bound);
                return false;
            }
            if (gpu) {
                const auto count = making || gate ? 1u : 2u;
                if (batch.pending.size() != count || batch.pending[0].command.x != 12 + stage ||
                    batch.pending[0].actorPass != ECS::ActorPass::None || batch.actorSources.frame.generation) {
                    std::fprintf(stderr, "Static site: frozen=%d stage=%d draws=%zu x=%d\n",
                        frozen, stage, batch.pending.size(), batch.pending.empty() ? -1 : batch.pending[0].command.x);
                    return false;
                }
            }
            LogicalSurface = CompositeSurface;
            if (!Copy(CompositeSurface, TileSurface)) return false;
            if (!gpu) {
                if (!Read_Composite(cpu)) return false;
                const auto pixel = cpu[10 * Width + 12 + stage];
                if (gate) *gate = cpu;
                const bool green = making || gate;
                if ((pixel >> 16) == 0xffffu || !(pixel & (green ? 0x7e0u : 0xf800u)) ||
                        (pixel & (green ? 0xf800u : 0x7e0u))) {
                    std::fprintf(stderr, "Static site wrong ink: frozen=%d stage=%d pixel=%08x\n", frozen, stage, pixel);
                    return false;
                }
                continue;
            }
            if (!Copy(VisibleSurface, CompositeSurface) || !published.actors.Empty() ||
                !Compare_GPU(raster, device, context, cpu)) return false;
            if (!keep) continue;
            const auto id = batch.terrain.id;
            const auto count = batch.pending.size();
            const auto version = published.publication.Version();
            // Reuse a background without calling either building renderer.
            ++Frame;
            if (!id || Begin_Terrain_Frame(SceneRect, false) || batch.pending.size() != count ||
                !Copy(CompositeSurface, TileSurface) || !Copy(VisibleSurface, CompositeSurface) ||
                batch.terrain.id != id || published.publication.Version() == version ||
                !published.actors.Empty() || !Compare_GPU(raster, device, context, cpu)) {
                std::fprintf(stderr, "Static site could not retain %zu sprites, id=%llu\n", count, id);
                return false;
            }
        }
        return true;
    };

    const auto exercise = [&] {
        if (layer.Count() || !layer.Submit(&site, false)) return false;
        pose(true, false, 2);
        if (!compare(false, true, 2, true)) return false;
        // The logical state can leave construction one tick before opening.
        pose(false, false, 0);
        site.ActuallyPlacedOnMap = false;
        if (!compare(false, true, 0, false)) return false;
        pose(false, false, 0);
        if (!compare(false, false, 0, true)) return false;
        // The retained tile never takes an actor ID. Its signed depth and
        // RLE bytes are still live when recording, even for a fog record.
        const auto before = actorCommandTotals.depthPlanes;
        depth.samples[0] = -71;
        depth.samples[3] = 125;
        if (!compare(false, false, 0, true) || actorCommandTotals.depthPlanes != before + 1) {
            std::fprintf(stderr, "Live site Z: hits=%llu shapes=%llu rows=%llu\n",
                actorCommandTotals.depthPlanes - before, actorCommandTotals.shapes, actorCommandTotals.rows);
            return false;
        }
        {
            FoggedObjectClass lost(&site, true);
            cell.IsFogged = true;
            pose(true, false, 2);
            depth.samples[0] = 53;
            depth.samples[3] = -12;
            if (!site.IsFogged || !compare(true, false, 0, true) || actorCommandTotals.depthPlanes != before + 2) {
                std::fprintf(stderr, "Remembered site Z: hits=%llu\n", actorCommandTotals.depthPlanes - before);
                return false;
            }
        }
        cell.IsFogged = false;
        depth.samples = originalDepth;
        pose(false, false, 0);
        if (site.IsFogged || !compare(false, false, 0, true) || actorCommandTotals.depthPlanes != before + 3)
            return false;
        std::puts("PASS retained live/remembered/revealed site Z planes, changed depth and no foreground identity");
        // An open gate has a stage of its own. The closed gate uses the
        // solid depth footprint and bib, the open one must keep neither.
        const auto wasGate = type.IsGate;
        const auto stages = type.GateStages;
        const auto light = type.ExtraLight;
        const auto image = type.ImageData;
        type.IsGate = true;
        type.GateStages = 2;
        type.ImageData = &make.file;
        type.ExtraLight = -800;
        site.CurrentMission = MISSION_OPEN;
        site.Door.End_Count_Up();
        Pixels open{}, remembered{};
        const auto verify = [&] {
            if (!compare(false, false, 1, false, &open)) return false;
            FoggedObjectClass lost(&site, true);
            cell.IsFogged = true;
            site.Door.End_Count_Down();
            pose(false, false, 0);
            if (lost.Records.Count() != 1 || lost.Records[0].FrameNumber != 1 ||
                !lost.Records[0].SurfaceState.Gate() || lost.Records[0].SurfaceState.Making() ||
                !compare(true, false, 1, true, &remembered)) return false;
            // Live and remembered palettes can differ. Depth and coverage cannot.
            for (size_t i = 0; i < open.size(); ++i) {
                if ((open[i] >> 16) != (remembered[i] >> 16) ||
                    ((open[i] & 0xffffu) == Background) != ((remembered[i] & 0xffffu) == Background)) {
                    std::fprintf(stderr, "Gate depth or coverage at %zu: %08x / %08x\\n", i, open[i], remembered[i]);
                    return false;
                }
            }
            return true;
        };
        const bool same = verify();
        cell.IsFogged = false;
        type.IsGate = wasGate;
        type.GateStages = stages;
        type.ImageData = image;
        type.ExtraLight = light;
        if (!same || site.IsFogged) return false;
        for (bool selling : {false, true}) {
            pose(true, selling, 0);
            const int stage = selling ? 2 : 0;
            if (!compare(false, true, stage, false)) return false;
            ComPtr<IStream> stream;
            {
                FoggedObjectClass lost(&site, true);
                cell.IsFogged = true;
                pose(false, false, 0);
                if (!site.IsFogged || lost.Records.Count() != 1 || lost.Records[0].FrameNumber != stage ||
                    !lost.Records[0].SurfaceState.Making() || lost.Records[0].SurfaceState.Shifted() ||
                    !compare(true, true, stage, true) ||
                    FAILED(CreateStreamOnHGlobal(nullptr, TRUE, stream.GetAddressOf())) ||
                    FAILED(lost.Save(stream.Get(), FALSE))) return false;
                // One record and an empty turret (one trailing count byte).
                // A malformed load at this very cell must not uncover it.
                if (selling) {
                    LARGE_INTEGER index{};
                    index.QuadPart = -1 - LONGLONG(sizeof(FoggedObjectClass::DrawRecord)) +
                        LONGLONG(offsetof(FoggedObjectClass::DrawRecord, SurfaceState));
                    const auto write = [&](unsigned char flags) {
                        return SUCCEEDED(stream->Seek(index, STREAM_SEEK_END, nullptr)) &&
                            SUCCEEDED(stream->Write(&flags, 1, nullptr)) &&
                            SUCCEEDED(stream->Seek({}, STREAM_SEEK_SET, nullptr));
                    };
                    if (!write(0x80)) return false;
                    {
                        FoggedObjectClass broken;
                        const auto rejected = broken.Load(stream.Get());
                        Swizzler.Discard();
                        if (rejected != STG_E_INVALIDHEADER || broken.Records.Count()) return false;
                    }
                    if (!site.IsFogged || FoggedObjectClass::FoggedObjectIndex.Count() != 1 ||
                        !write(lost.Records[0].SurfaceState.flags)) return false;
                }
            }
            if (site.IsFogged) return false;
            {
                FoggedObjectClass loaded;
                if (FAILED(stream->Seek({}, STREAM_SEEK_SET, nullptr)) || FAILED(loaded.Load(stream.Get())) ||
                    FAILED(Swizzler.Here_I_Am(reinterpret_cast<SwizzleID>(&owner), &owner)) ||
                    FAILED(Swizzler.Here_I_Am(reinterpret_cast<SwizzleID>(&type), &type)) || FAILED(Swizzler.Reset())) {
                    Swizzler.Discard();
                    return false;
                }
                site.IsFogged = true;
                Update_Fogged_Objects();
                if (!compare(true, true, stage, false)) return false;
                // The map may already be visible when the snapshot retires.
                cell.IsFogged = false;
                clear(true);
                tactical.Render_Fogged_Objects(RECT_NONE, RECT_NONE, true);
                if (!batch.pending.empty()) return false;
            }
            if (site.IsFogged || !compare(false, false, 0, false)) return false;
        }
        // Remove the site between two frames of the same retained tile.
        // Wipe_Depth must resolve the old local rows before a ground refill.
        const auto previousID = batch.terrain.id;
        const Rect damage(8, 5, 18, 12);
        if (!previousID || Begin_Terrain_Frame(SceneRect, false)) return false;
        layer.Clear();
        LogicalSurface = TileSurface;
        tactical.Register_Dirty_Area(damage);
        tactical.Wipe_Depth(false, 0, 0, SceneRect);
        TileSurface->Fill_Rect(damage, Background);
        tactical.Render_Buildings(RECT_NONE, RECT_NONE, false);
        LogicalSurface = CompositeSurface;
        Pixels removed{};
        if (!Copy(CompositeSurface, TileSurface) || !Read_Composite(removed) ||
            (removed[10 * Width + 12] & 0xffffu) != Background || batch.terrain.id != previousID) {
            std::fputs("Retained site survived a local ground wipe or lost its terrain stream.\n", stderr);
            return false;
        }
        if (!layer.Submit(&site, false)) return false;
        pose(true, false, 1);
        if (!compare(false, true, 1, false)) return false;

        // Simulate an extension switching phases between dispatch and SHP.
        clear(true);
        ECS::groundAudience.Begin(CurrentBattleView(), true);
        site.change = true;
        tactical.Render_Buildings(RECT_NONE, RECT_NONE, true);
        if (!site.bound || !site.IsToDisplay || !batch.pending.empty() ||
            !ECS::groundAudience.Begin(CurrentBattleView(), true)) return false;
        site.change = false;
        layer.Clear();
        clear(true);
        tactical.Render_Buildings(RECT_NONE, RECT_NONE, true);
        return batch.pending.empty() && !RenderActorScope::Bound(&site);
    };
    const bool ok = exercise();
    if (!ok) std::fprintf(stderr, "Static site stage test: state=%d mission=%d fog=%d registered=%d\n",
        int(site.BState), int(site.CurrentMission), site.IsFogged, site.bound);
    clear(false);
    layer.Clear();
    site.IsDown = false;
    site.IsInLimbo = true;
    depth.samples = originalDepth;
    actorCommands = std::move(savedPrograms);
    type.BuildupData = nullptr;
    type.BibShape = nullptr;
    type.Anims[BSTATE_CONSTRUCTION] = previousMake;
    type.MaxStrength = previousStrength;
    cell.OccupierPtr = previous;
    cell.IsMapped = mapped;
    cell.IsFogged = covered;
    GameActive = active;
    DrawShapeShadows = true;
    LogicalSurface = CompositeSurface;
    if (ok) std::puts("PASS static construction, sale, foundation, gate depth, retained tile, fog save, reveal and interrupted submission.");
    return ok;
}

bool Check_Frozen_Turret(Dx11SpriteRaster& raster, ID3D11Device& device, ID3D11DeviceContext& context)
{
    // Frozen VXLs are owned index images, not a fresh scene projection. Use
    // production Save/Load and Paint, including two parts and left clipping.
    // This deliberately does not claim to test live VXL/HVA pose capture.
    FrozenTurret original, frozen;
    original.parts.push_back({Rect(-2, 0, 6, 2), -40, 1000, 0,
        {1, 0, 2, 1, 2, 0, 2, 1, 0, 2, 0, 1}});
    original.parts.push_back({Rect(0, 1, 4, 2), -40, 1000, 0,
        {0, 2, 1, 0, 1, 0, 2, 1}});
    ComPtr<IStream> stream;
    if (FAILED(CreateStreamOnHGlobal(nullptr, TRUE, &stream)) || FAILED(original.Save(stream.Get())) ||
        FAILED(stream->Seek({}, STREAM_SEEK_SET, nullptr)) || FAILED(frozen.Load(stream.Get()))) return false;
    original.parts.clear();
    stream.Reset(); // The rendered data must be owned by the loaded record.
    PaletteClass art(RGBClass(0, 0, 0));
    art[1] = RGBClass(16, 40, 8);
    art[2] = RGBClass(17, 41, 9);
    ConvertClass drawer(art, art, *TileSurface, 1, false);
    auto* bank = PaletteBank888::Active();
    if (!bank || drawer.Convert_Pixel(1) != drawer.Convert_Pixel(2)) return false;
    const auto source = bank->Lookup(drawer.Get_Translate_Table(), 256);
    if (source.pixels.size() != 256 || source.pixels[1].word != 0xff102808u ||
        source.pixels[2].word != 0xff112909u) return false;
    for (const auto anchor : {Point2D(14, 8), Point2D(-1, 8)}) {
        Pixels cpu{}, high{};
        for (unsigned pass = 0; pass < 2; ++pass) {
            batch.frameActive = false;
            Clear_Batch();
            published.commands.clear();
            TileSurface->Fill_Rect(SceneRect, Background);
            DepthBuffer->Fill(0xffff);
            AlphaBuffer->Fill(127);
            batch.frameActive = pass != 0;
            LogicalSurface = TileSurface;
            if (pass) {
                // Tactical::Render_Fogged_Objects establishes the same tile scope.
                SpriteBatchScope sprites(TileSurface);
                frozen.Paint(drawer, anchor, SceneRect);
            } else {
                frozen.Paint(drawer, anchor, SceneRect);
            }
            if (pass) {
                if (batch.pending.size() != 2 || !Check_Bank_Capture()) return false;
                for (const auto& pending : batch.pending)
                    if (pending.command.mode != SceneRasterMode::IndexedSprite || pending.command.depthWrite) return false;
            }
            LogicalSurface = CompositeSurface;
            if (!Copy(LogicalSurface, TileSurface)) return false;
            if (!pass) {
                if (!Read_Composite(cpu)) return false;
            } else {
                if (!Copy(VisibleSurface, LogicalSurface) || !Compare_GPU(raster, device, context, cpu, true, &high)) return false;
                unsigned a = 0, b = 0;
                for (const auto pixel : high) { a += pixel == 0xff102808u; b += pixel == 0xff112909u; }
                if (!a || !b) {
                    std::fprintf(stderr, "Frozen turret lost independently known source low bits.\n");
                    return false;
                }
            }
        }
    }
    batch.frameActive = false;
    Clear_Batch();
    published.commands.clear();
    return true;
}
} // namespace

int main(int argc, char** argv)
{
    if (argc != 2 || (std::strcmp(argv[1], "warp") && std::strcmp(argv[1], "hardware"))) return 2;
    const bool warp = !std::strcmp(argv[1], "warp");
    SetEnvironmentVariableA("YR_X64_GPU_SPRITES", "1");
    SetEnvironmentVariableA("YR_X64_ECS_WORKERS", "0");
    if (!CheckFrozenCandidates()) return 1;
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> context;
    if (FAILED(D3D11CreateDevice(nullptr, warp ? D3D_DRIVER_TYPE_WARP : D3D_DRIVER_TYPE_HARDWARE, nullptr, 0,
            nullptr, 0, D3D11_SDK_VERSION, device.GetAddressOf(), nullptr, context.GetAddressOf()))
        || device->GetFeatureLevel() < D3D_FEATURE_LEVEL_11_0) return warp ? 1 : 77;

    Map.MapClass::One_Time();
    ColorSetup::Set_RGB565();
    // Start before every converter. Ordinary CPU and original GPU checks still
    // run first; registration adds only render provenance for the paired pass.
    PaletteBank888 paletteBank(64 * 1024 * 1024);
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
        // All aliases have the same sort key. A warm native replay can
        // inspect just the nine bounds in the camera and its travel margin.
        using namespace YR::ECS;
        const auto failed = [&](const char* stage) {
            std::fprintf(stderr, "Frozen fog %s failed (records=%d, pending=%zu, camera=%d,%d)\n",
                stage, index.Count(), batch.pending.size(), tactical.TacPixelX, tactical.TacPixelY);
            return 1;
        };
        if (!ok || !frozenFog) return failed("capture");
        {
            FrozenFogView::Pass hot(frozenFog.get(), index.Count(), tactical.TacPixelX, tactical.TacPixelY, Width, Height);
            if (!hot.Reusing()) return failed("warm view");
            int visits = 0;
            for (int i = hot.Next(0); i < index.Count(); i = hot.Next(i + 1)) {
                const auto n = index.Fetch_By_Position(i) - field.get();
                if (n < 44 || n > 52) return failed("outside candidate");
                ++visits;
            }
            if (visits != 9) return failed("candidate count");
        }
        // The preceding partial pass deliberately left overlapping clips.
        // Isolate this whole-viewport check from that second draw.
        Tactical::DirtyAreas.Clear();
        Clear_Batch();
        batch.frameActive = true;
        LogicalSurface = TileSurface;
        cell.IsFogged = false;
        tactical.Render_Fogged_Objects(RECT_NONE, RECT_NONE, true);
        if (!batch.pending.empty()) return failed("revealed cell");
        cell.IsFogged = true;
        tactical.Render_Fogged_Objects(RECT_NONE, RECT_NONE, true);
        if (batch.pending.size() != 2) return failed("re-fogged cell");
        LogicalSurface = CompositeSurface;
        batch.frameActive = false;
        Clear_Batch();
        {
            FoggedObjectClass replacement;
            if (!Register(replacement, RTTI_OVERLAY)) return failed("registration");
            // Fetch to force a sort before removing this exact duplicate.
            if (index.Count() != 98 || !index.Fetch_By_Position(0)) return failed("duplicate order");
        }
        {
            FrozenFogView::Pass invalid(frozenFog.get(), index.Count(), tactical.TacPixelX, tactical.TacPixelY, Width, Height);
            if (index.Count() != 97 || invalid.Reusing() || invalid.Next(0) != 0) return failed("removal");
        }
        if (!Run(raster, *device.Get(), *context.Get(), tactical, cell, field[48], true)) return failed("restored draw");
        std::puts("PASS 97 same-key snapshots to 9 candidates, live re-scout, re-fog, same-count reorder and exact replay.");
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
        namespace B = GameExtensions::Battle;
        // Only the remembered type and owner are available. A provider may
        // supply new frames and positions too, but fog must keep its snapshot.
        struct Probe { int type, house, scheme, color; int calls{}; bool valid{true}; const char* file{}; };
        Probe probe{tree.Fetch_Heap_ID(), int(owner.HeapID), int(owner.Scheme), ColorSchemes.ID(&custom)};
        const auto pick = [](void* ctx, const YR_BEventV1* e, YR_BReplyV1* reply) -> int32_t {
            if (e->kind != YR_B_GROUND) return YR_B_PASS;
            auto& p = *static_cast<Probe*>(ctx);
            ++p.calls;
            const auto& v = e->data.picture;
            p.valid &= e->type_index == p.type && e->instance == -1 && v.frame == 0 &&
                v.owner_slot == p.house && v.palette == p.scheme && !v.maximum && !v.health;
            reply->count = p.file ? YR_B_PALETTE_FILE : p.color + 1;
            reply->palette_file = p.file;
            reply->owner.slot = 0;
            reply->value = 1;
            reply->dx = 12;
            return YR_B_SET;
        };
        FoggedObjectClass snapshot;
        snapshot.House = &owner;
        B::Connecting(true);
        const auto token = B::Service()->subscribe(YR_B_SPRITE, 0, 43, pick, &probe);
        B::Connecting(false);
        ok = ok && token && Register(snapshot, RTTI_TERRAIN) && snapshot.Records.Add({&tree})
            && Run(raster, *device.Get(), *context.Get(), tactical, cell, snapshot, false, false, false, true)
            && Run(raster, *device.Get(), *context.Get(), tactical, cell, snapshot, true, false, false, true)
            && probe.calls > 0 && probe.valid;
        // Exercise the same .pal reply used by Phobos. Write a private
        // six-bit palette once, without replacing an existing asset.
        char name[24]{};
        std::snprintf(name, sizeof name, "yrfog%08lx.pal", GetCurrentProcessId());
        const auto file = CreateFileA(name, GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_TEMPORARY, nullptr);
        if (file == INVALID_HANDLE_VALUE) return 1;
        unsigned char pal[768]{};
        pal[5] = pal[8] = 58;
        DWORD written{};
        const bool ready = WriteFile(file,pal,sizeof pal,&written,nullptr) && written == sizeof pal;
        CloseHandle(file);
        probe.file = name;
        probe.calls = 0;
        ok = ok && ready && Run(raster,*device.Get(),*context.Get(),tactical,cell,snapshot,false,false,false,true)
            && Run(raster,*device.Get(),*context.Get(),tactical,cell,snapshot,true,false,false,true)
            && probe.calls > 0 && probe.valid;
        if (!DeleteFileA(name)) return 1;
        probe.file = "yrfog_missing.pal";
        ok = ok && check(snapshot); // Missing custom file falls back to the tile palette.
        B::Service()->unsubscribe(token);
        if (!ok) std::fprintf(stderr, "Frozen terrain palette or snapshot changed (%d requests).\n", probe.calls);
        ok = ok && check(snapshot); // No extension installed.
        if (ok) std::puts("PASS frozen terrain .pal, scheme, missing file, provider removal and remembered owner");
    }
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
    building.ZShapePointMove = Point2D(4 - 198, 2 - 446);
    ok = ok && Check_Site_Stages(raster, *device.Get(), *context.Get(), tactical, cell, owner, building, zShape);
    ok = ok && Check_Frozen_Turret(raster, *device.Get(), *context.Get());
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
        live->ActuallyPlacedOnMap = true;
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
    std::printf("PASS: Ordered overlapping fog clips, restored coverage, overlapping sight, fog projection, ore memory, ore drill lift and palette, building remaps, re-scouting, exact removal, masks, shifted depth clips, safe depth fallback, frozen sun tracking; bank provenance, paired RGB565/Z + RGB888 and saved frozen turret low bits/frame output on %s.\n", argv[1]);
    return 0;
}
