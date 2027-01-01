// SPDX-License-Identifier: GPL-3.0-or-later
// Off-screen test using local VXL, HVA and VPL data.
#define INCLUDE_COM
#include "always.h"
#include "geometry.h"
#include "_convert.h"
#include "_map.h"
#include "_rules.h"
#include "aircraft.h"
#include "airctype.h"
#include "anim.h"
#include "display/render_pass.h"
#include "bsurface.h"
#include "building.h"
#include "blight.h"
#include "laser.h"
#include "ovrlight.h"
#include "fog.h"
#include "swizzle.h"
#include "game/frozen_turret.h"
#include "builtype.h"
#include "ccfile.h"
#include "cd.h"
#include "cell.h"
#include "drive.h"
#include "infantry.h"
#include "infatype.h"
#include "walk.h"
#include "isotype.h"
#include "terrain/dx11_tile.h"
#include "ship.h"
#include "spawnmgr.h"
#include "game/extensions/yrpp_b.h"
#include "bullet.h"
#include "bullettype.h"
#include "vanim.h"
#include "vanimtype.h"
#include "jumpjet.h"
#include "fly.h"
#include "ilocos.h"
#include "house.h"
#include "houstype.h"
#include "ini.h"
#include "display.h"
#include "lightcon.h"
#include "mixfile.h"
#include "pk.h"
#include "ramfile.h"
#include "rules.h"
#include "scenario.h"
#include "scheme.h"
#include "tactical.h"
#include "_tactica.h"
#include "_rect.h"
#include "unit.h"
#include "unittype.h"
#include "voxdrsys.h"
#include "voxfacing.h"

#include "display/check/actor_replay.h"
#include "game/render_actor.h"
#include "game/ecs/vehicle_draw.h"
#include "game/ecs/voxel_rows.h"
#include "game/blit_binding.h"
#include "game/ecs/infantry_draw.h"
#include "voxel_bake_check.h"
#include "../voxel_settings.h"
#include <dxgi1_6.h>
#include "game/unit_voxel_projection.h"
#include "game/voxel_shadow.h"
#include "game/building_shadow.h"
#include "game/battle_assets.h"
#include "game/ecs/aircraft_render_pose.h"
#include "display/building_shadow.h"
#include "display/unit_projection.h"
#include "draw.h"
#include "msanim.h"
#include "display/lighting_controls.h"
#include "display/scene_color.h"
#include "palette_bank.h"

#include <cstddef>
#include <climits>
#include <float.h>
#include <memory>

extern const char Keys[];
extern const ShapeSet* DAT_00A8F244;
extern "C" unsigned char VoxelPaletteTranslateTable[MAX_PALETTE_LOOKUP_ENTRIES][VOXEL_PALETTE_SIZE];
extern void Init_Voxel_Matrices();

namespace FPSCounter { extern unsigned CurrentFrameRate; }

namespace YR::Display {
struct UnitVoxelPoseCacheCheck {
    // Real, distinct objects with the same primary address hash. Only this
    // fixture probes candidate addresses (once, at most 1025 per type).
    // Construct just the pair, without allocating an array of VXL objects.
    template<class T> struct Pair {
        static constexpr unsigned buckets = 1u << UnitVoxelPoseCache::IndexBits;
        alignas(T) std::byte storage[buckets * alignof(T) + sizeof(T)];
        T* a{};
        T* b{};

        bool Create()
        {
            std::array<unsigned short, buckets> first{};
            for (unsigned i = 0; i <= buckets; ++i) {
                auto* p = storage + i * alignof(T);
                auto& seen = first[UnitVoxelPoseCache::Index(p)];
                if (!seen) {
                    seen = static_cast<unsigned short>(i + 1);
                    continue;
                }
                auto* q = storage + (seen - 1) * alignof(T);
                if (p - q < static_cast<std::ptrdiff_t>(sizeof(T))) continue;
                a = std::construct_at(reinterpret_cast<T*>(q));
                b = std::construct_at(reinterpret_cast<T*>(p));
                return true;
            }
            return false;
        }

        ~Pair()
        {
            if (b) std::destroy_at(b);
            if (a) std::destroy_at(a);
        }
    };

    static int Next_Collision(const VoxelIndexClass& index, int key)
    {
        // Fixture only. ASLR changes the primary bucket. Find the next real
        // key in that bucket, with the same 16-bit bound as the original test.
        const auto bucket = UnitVoxelPoseCache::Index(&index, key);
        while (++key < 65536) {
            if (UnitVoxelPoseCache::Index(&index, key) == bucket) return key;
        }
        return -1;
    }
};
} // namespace YR::Display

namespace {
using namespace YR::Display;
using Microsoft::WRL::ComPtr;

constexpr int Width = 96, Height = 80;
constexpr unsigned short Background = 0x39e7;
const Rect Area(0, 0, Width, Height);
using Pixels = std::array<unsigned, Width * Height>;
using BarrelPixels = std::array<std::uint8_t, Dx11VoxelRaster::Pixels>;

auto Projection_Transform(const VoxelProjectionInput& layer)
{
    return std::array{layer.origin, layer.stepX, layer.stepY, layer.stepZ};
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
    }
};

struct Vehicle : UnitClass {
    Vehicle(UnitTypeClass& type, HouseClass& owner) : UnitClass(nullptr, nullptr)
    {
        Class = &type;
        House = &owner;
        // New locomotors start with zero references. Take ownership before
        // a temporary locomotor can replace and then restore this one.
        Locomotion = static_cast<ILocomotion*>(new DriveLocomotionClass);
        Locomotion->Link_To_Object(this);
        PositionCoord = Coord(1664, 1664, 0);
        PrimaryFacing.Set(DirType(DIR_E << 8));
        BarrelPitch.Set(DirType(DIR_E << 8));
        Cloak = UNCLOAKED;
    }

    int Get_Z_Adjust() const override {
        return Class && Class->Underwater ? TechnoClass::Get_Z_Adjust() : -50;
    }
};

bool Load_Part(VoxelDataStruct& part, const char* vxl, const char* hva)
{
    CCFileClass model(vxl), motion(hva);
    if (!model.Is_Available() || !motion.Is_Available()) {
        std::fprintf(stderr, "Missing %s or %s\n", vxl, hva);
        return false;
    }
    part.VoxLib = new VoxelLibrary(model, 0);
    part.MotLib = new MotionLibrary(motion);
    if (part.VoxLib->Load_Failed() || part.MotLib->Load_Failed() || !part.VoxLib->Get_Layer_Count()) return false;
    // Use the same HVA translation units as ObjectTypeClass's VXL loader.
    part.MotLib->Scale(part.VoxLib->Get_Layer_Info(0, 0).Scale);
    return true;
}

bool Read(Surface& surface, Pixels& result)
{
    const auto* pixels = static_cast<const unsigned short*>(surface.Lock());
    if (!pixels) return false;
    for (int y = 0; y < Height; ++y) {
        for (int x = 0; x < Width; ++x) {
            const auto z = *reinterpret_cast<const unsigned short*>(DepthBuffer->Get_Buffer_Offset({x, y}));
            result[y * Width + x] = unsigned(z) << 16 | pixels[y * (surface.Stride() / 2) + x];
        }
    }
    surface.Unlock();
    return true;
}

bool Compare_GPU(ID3D11Device& device, ID3D11DeviceContext& context,
    Dx11SpriteRaster& raster, Surface& surface, const Pixels& expected)
{
    if (published.voxels.size() != published.projections.size()) return false;
    SpriteLockScope lock(&surface);
    const auto* pixels = surface.Lock();
    if (!pixels) return false;
    const SpriteRasterInput input{Width, Height, {}, {}, published.commands,
        published.rows, published.bytes, published.tables, published.projections,
        {pixels, static_cast<std::size_t>(surface.Stride()), published.depth, published.alpha}};
    RasterFailure failure{};
    ID3D11ShaderResourceView* scene{};
    if (published.actors.Empty()) {
        scene = raster.Render_Checked(device, context, input, failure);
        surface.Unlock();
    } else {
        if (!ReplayActorFrame(surface, input,
                [] { ObjectTypeClass::Clear_Voxel_Indexes(); },
                [&](const SpriteRasterInput& owned) {
                    scene = raster.Render_Checked(device, context, owned, failure);
                    return scene;
                })) return false;
    }
    if (!scene) {
        std::fprintf(stderr,"Raster failed %u, commands=%zu\n",unsigned(failure),published.commands.size());
        return false;
    }

    ComPtr<ID3D11Resource> resource;
    scene->GetResource(resource.GetAddressOf());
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
    const auto* actual = static_cast<const unsigned*>(mapped.pData);
    if (localLights.count) {
        // No terrain commands in this fixture. Only the directional VXL
        // response can change colour. The CPU replay must retain its base pose.
        unsigned changed = 0, invalid = 0;
        for (unsigned i = 0; i < expected.size(); ++i) {
            if (actual[i] == expected[i]) continue;
            ++changed;
            if ((actual[i] >> 16) != (expected[i] >> 16) || (expected[i] & 65535) == Background)
                ++invalid;
        }
        context.Unmap(staging.Get(), 0);
        std::printf("HTNK local light changed %u pixels, %u depth or background changes\n", changed, invalid);
        return changed && !invalid;
    }
    const auto different = std::mismatch(expected.begin(), expected.end(), actual).first - expected.begin();
    const bool equal = different == expected.size();
    if (!equal) std::fprintf(stderr, "GPU mismatch at %zux%zu: %08x vs %08x\n",
        different % Width, different / Width, expected[different], actual[different]);
    context.Unmap(staging.Get(), 0);
    return equal;
}

enum class Bands { Normal, Both, Ground, Vertical, Water };
bool Check_Snapshot_Lifetime(const MotionLibrary& motion)
{
    const auto matrix = Get_Isometric_View_Matrix();
    BarrelPixels before{}, after{};
    std::weak_ptr<const VoxelModel> lifetime;
    std::shared_ptr<const VoxelProjectionInput> saved;
    {
        CCFileClass file("HTNK.VXL");
        VoxelLibrary model(file);
        UnitVoxelProjection pose(false);
        if (!Begin_Voxel_Part(model, motion, 0, matrix)
            || !pose.Add_Prepared(model, {128,128}, Rect(0,0,256,256), &matrix)) return false;
        std::array<unsigned char, 256> translation{};
        for (unsigned i = 0; i < translation.size(); ++i) translation[i] = static_cast<unsigned char>(i);
        const auto input = pose.View(translation.data());
        const auto& layer = input.parts.front().layer;
        if (!layer.SourceModel()) return false;
        lifetime = *layer.model;
        saved = Own_Clipped_Unit(input);
        const auto& queued = saved->parts.front().layer;
        if (!queued.SourceModel() || queued.bytes.data() != layer.bytes.data()
            || queued.model == layer.model || saved->indexTranslation.data() == translation.data()) return false;
        // An unregistered or re-pointed span still needs a full snapshot.
        auto borrowed = layer;
        std::vector<std::uint8_t> mutableBytes(layer.bytes.begin(), layer.bytes.end());
        borrowed.bytes = mutableBytes;
        auto fallback = Own_Clipped_Unit(borrowed);
        if (fallback->model || fallback->bytes.data() == mutableBytes.data()) return false;
        mutableBytes[0] ^= 1;
        if (!std::ranges::equal(fallback->bytes, layer.bytes)) return false;
        Replay_Voxel_Projection(*saved, before);
        if (std::ranges::none_of(before, [](auto color){ return color != 0; })) return false;

        // Reusing the same library with a different VXL must not redirect a
        // queued contour. Even a second read of the original is a new load.
        CCFileClass replacement("HTNKBARL.VXL");
        if (!model.Read_File(replacement, 0) || lifetime.expired()) return false;
        model.Clear();
        if (!queued.SourceModel()) return false;
    }
    Replay_Voxel_Projection(*saved, after);
    if (before != after) return false;
    saved.reset();
    return lifetime.expired();
}

// Real RLE poses must also use the free neighbor. Otherwise the next
// barrel pitch can discard a live turret merely because of its address.
bool Check_Materialized_Bindings(const MotionLibrary& motion)
{
    UnitVoxelPoseCacheCheck::Pair<StaticBufferClass::Entry> entries;
    UnitVoxelPoseCacheCheck::Pair<VoxelLibrary> models;
    if (!entries.Create() || !models.Create()) return false;
    CCFileClass a("HTNK.VXL"), b("HTNK.VXL");
    if (!models.a->Read_File(a, 0) || !models.b->Read_File(b, 0)) return false;
    const auto remember = [&](StaticBufferClass::Entry& entry, VoxelLibrary& model) {
        VoxelProjectionInput layer{};
        VoxelExtraLayers extra{};
        SurfaceRegion region;
        if (!Begin_Voxel_Part(model, motion, 0, Get_Isometric_View_Matrix()) ||
            !Prepare_Unit_Voxel_Part(model, layer, extra, region, false)) return false;
        UnitVoxelPoses.Remember(entry, model, region, false);
        return UnitVoxelPoses.Find(entry, &model) != nullptr;
    };
    UnitVoxelPoses.Invalidate();
    const bool poses = remember(*entries.a, *models.a) && remember(*entries.b, *models.a) &&
        UnitVoxelPoses.Find(*entries.a, models.a);
    UnitVoxelPoses.Invalidate();
    StaticBufferClass::Entry separate[2]{};
    const bool libraries = remember(separate[0], *models.a) && remember(separate[1], *models.b) &&
        UnitVoxelPoses.Find(separate[0], models.a);
    if (!poses || !libraries) {
        std::fprintf(stderr, "Materialized collision lost a live binding: entries=%d models=%d\n", poses, libraries);
        return false;
    }
    // Invalidation and rebinding must not resurrect the old generation.
    UnitVoxelPoses.Invalidate_Model(*models.a);
    if (UnitVoxelPoses.Find(separate[0], models.a) || !UnitVoxelPoses.Find(separate[1], models.b)) return false;
    if (!remember(*entries.a, *models.a) || UnitVoxelPoses.Find(separate[0], models.a) ||
        !UnitVoxelPoses.Find(separate[1], models.b)) return false;
    UnitVoxelPoses.Invalidate();
    return !UnitVoxelPoses.Find(*entries.a, models.a) && !UnitVoxelPoses.Find(separate[1], models.b);
}

bool Check_Secondary_Bindings(const MotionLibrary& motion)
{
    UnitVoxelPoseCacheCheck::Pair<VoxelIndexClass> index;
    UnitVoxelPoseCacheCheck::Pair<VoxelLibrary> model;
    if (!index.Create() || !model.Create()) return false;
    const Point2D anchor(128, 128);
    const auto matrix = Get_Isometric_View_Matrix();
    const auto reserve = [&](VoxelIndexClass& owner, VoxelLibrary& voxel, int key) {
        UnitVoxelProjection part(false);
        return Begin_Voxel_Part(voxel, motion, 0, matrix)
            && part.Add_Prepared(voxel, anchor, Rect(0, 0, 256, 256), &matrix)
            && part.Reserve_Last(voxel, owner, key, anchor);
    };
    const auto second = [&](int key) { return UnitVoxelPoses.Find_Direct(*index.b, key, model.b); };
    CCFileClass first("HTNK.VXL"), other("HTNK.VXL");
    UnitVoxelPoses.Invalidate();
    if (!model.a->Read_File(first, 0) || !model.b->Read_File(other, 0)
        || !reserve(*index.a, *model.a, 0) || !reserve(*index.b, *model.b, 0)) return false;
    const auto* saved = second(0);
    if (!saved || !UnitVoxelPoses.Find_Direct(*index.a, 0, model.a)) return false;
    index.a->Clear();
    model.a->Clear();
    if (second(0) != saved || UnitVoxelPoses.Find_Direct(*index.a, 0, model.a)
        || reserve(*index.b, *model.b, 0)) return false;
    // Rebind the same owner, then the same model, in the now vacant primary.
    // Equal per-slot serials must never bring the stale secondary back.
    index.b->Clear();
    if (second(0) || !reserve(*index.b, *model.b, 1) || !second(1) || second(0)) return false;
    CCFileClass replacement("HTNK.VXL");
    if (!model.b->Read_File(replacement, 0) || second(1)
        || !reserve(*index.b, *model.b, 2) || !second(2) || second(1)) return false;
    UnitVoxelPoses.Drop_Direct(*index.b, 2);
    if (second(2) || !reserve(*index.b, *model.b, 2)) return false;
    UnitVoxelPoses.Invalidate();
    return !second(2);
}

enum class CacheStart { Current, Cold, AuxiliaryMiss, ShadowMiss };

bool Check_Bands(const Vehicle& unit, Bands bands, unsigned slot = 0)
{
    const auto& body = batch.pending[slot];
    const auto& cmd = body.command;
    const int y0 = cmd.y - DepthBuffer->Get_Bounds().Y;
    if (bands == Bands::Normal || bands == Bands::Water) {
        auto phase = CaptureGradient(HullGradient(unit)).Begin(DepthBuffer->Get_Scroll(),
            y0, y0 + cmd.height, unit.Get_Z_Adjust(), false);
        for (int y = 0; y < cmd.height; ++y) {
            if (batch.rows[cmd.firstRow + y].baseZ != phase.z) return false;
            phase.Advance();
        }
        return true;
    }
    // The model carries no ground seam. Derive it independently from
    // this placement's unclipped silhouette and actual atlas origin.
    const int ground = std::clamp(UnitCompositeDirtyRect.Y + UnitCompositeDirtyRect.Height -
        16 - int(body.voxel->y), 0, int(cmd.height));
    if ((bands == Bands::Both && (ground <= 0 || ground >= cmd.height))
        || (bands == Bands::Ground && ground != cmd.height)
        || (bands == Bands::Vertical && ground != 0)) {
        std::fprintf(stderr, "Unexpected split: ground=%d, height=%d\n", ground, cmd.height);
        return false;
    }
    const int top = static_cast<unsigned short>(DepthBuffer->Get_Scroll_Delta(y0)) + unit.Get_Z_Adjust() - 5;
    const int bottom = static_cast<unsigned short>(DepthBuffer->Get_Scroll_Delta(y0 + cmd.height - 1)) + unit.Get_Z_Adjust();
    for (int y = 0; y < cmd.height; ++y) {
        const int expected = y < ground ? top - y : bottom / 3 * 3 - (cmd.height - 1 - y) / 3;
        const int actual = batch.rows[cmd.firstRow + y].baseZ;
        if (actual != expected) {
            std::fprintf(stderr, "Row %d depth mismatch: %d vs %d\n", y, actual, expected);
            return false;
        }
    }
    return true;
}

struct ActorSubmission {
    unsigned world{}, markers{};
    bool payload{}, underlay{};
};

bool Check_Submission(ID3D11Device& device, ID3D11DeviceContext& context, Dx11SpriteRaster& raster,
    const Pixels& blank, const Pixels& expected, unsigned draws, bool writesDepth=false, ActorSubmission actor={})
{
    // The draw must own both the shared VPL and the mutable normals of each part.
    std::array<std::uint8_t, sizeof(VoxelPaletteTranslateTable)> vpl;
    std::memcpy(vpl.data(), VoxelPaletteTranslateTable, vpl.size());
    std::memset(VoxelPaletteTranslateTable, 0, vpl.size());
    bool copied = false;
    Pixels actual;
    {
        SpriteLockScope inspect(LogicalSurface);
        if (Read(*LogicalSurface, actual) && blank == actual) {
            SpriteCopyScope copy(VisibleSurface, Area, LogicalSurface, Area);
            copied = VisibleSurface->Blit_From(Area, *LogicalSurface, Area);
            if (copied) copy.Commit();
        }
    }
    const auto markers = actor.markers;
    const bool layers = !actor.world || (published.actors.Has(YR::ECS::ActorPass::Payload) == actor.payload &&
        published.actors.Has(YR::ECS::ActorPass::Underlay) == actor.underlay &&
        published.actors.Has(YR::ECS::ActorPass::Shadow) && published.actors.Has(YR::ECS::ActorPass::Body) &&
        published.actors.Has(YR::ECS::ActorPass::Status) == (markers != 0) &&
        published.render.worldEnd == actor.world && published.hudStart == actor.world + markers);
    if (actor.world && (!layers || published.voxels.size() != draws))
        std::fprintf(stderr, "Actor boundaries: world=%u HUD=%zu owners=%zu mixed=%d status=%d markers=%u\n",
            unsigned(published.render.worldEnd), std::size_t(published.hudStart), published.voxels.size(),
            batch.actorSources.mixed, published.actors.Has(YR::ECS::ActorPass::Status), markers);
    const bool gpu = copied && layers && published.voxels.size() == draws
        && Compare_GPU(device, context, raster, *VisibleSurface, expected);
    // VisibleSurface is a colour copy. The live depth ring still belongs
    // to LogicalSurface until Flush_Sprite_Batch replays the pending draw.
    bool publishedReplay = gpu && Read(*VisibleSurface, actual);
    if (publishedReplay && writesDepth) {
        for (size_t i=0;i<actual.size();++i)
            if ((actual[i]&65535)!=(expected[i]&65535) || (actual[i]>>16)!=(blank[i]>>16)) {
                publishedReplay=false;
                break;
            }
    } else if (publishedReplay) publishedReplay=expected==actual;
    Flush_Sprite_Batch();
    const bool pendingReplay = Read(*LogicalSurface, actual) && expected == actual;
    if (!gpu || !publishedReplay || !pendingReplay)
        std::fprintf(stderr,"Submission failed: copied=%d gpu=%d published=%d pending=%d draws=%zu\n",
            copied,gpu,publishedReplay,pendingReplay,published.commands.size());
    std::memcpy(VoxelPaletteTranslateTable, vpl.data(), vpl.size());
    batch.frameActive = false;
    Clear_Batch();
    return gpu && publishedReplay && pendingReplay;
}

bool Run_Pose(ID3D11Device& device, ID3D11DeviceContext& context, Dx11SpriteRaster& raster,
    Vehicle& unit, DirType facing, const Point2D& point, const Rect& clip, Pixels& expected, bool withShadow = false,
    const DirType* hotBarrelPitch = nullptr, BarrelPixels* barrelPixels = nullptr, Bands bands = Bands::Normal,
    CacheStart start = CacheStart::Current, SceneRasterMode mode = SceneRasterMode::Voxel,
    std::shared_ptr<const OwnedVoxelProjection>* captured = nullptr)
{
    const auto initialOffset = unit.SinkingYOffset;
    unit.SecondaryFacing.Set(facing);
    const auto draw = [&] { unit.Unit_Draw_Voxel(point, clip, 1200, 0, unit.Class); };
    const auto fill = [&] {
        LogicalSurface->Fill_Rect(Area, Background);
        if (Is_Warp(mode)) {
            for (int x = 1; x < Width; x += 2) LogicalSurface->Fill_Rect({x, 0, 1, Height}, 0x7e0);
        }
        for (int y = 0; y < Height; ++y) {
            for (int x = 0; x < Width; ++x) {
                // Probe both sides of the ground depth test as well as fully occluded/visible pixels.
                const unsigned short z = x % 5 == 0 ? 0 :
                    bands == Bands::Water ? DepthBuffer->Get_Scroll_Delta(y) - Tactical::Z_Lepton_To_Pixel(832) - 1 :
                    bands == Bands::Normal || x % 5 == 1 ? 0xffff
                    : DepthBuffer->Get_Scroll_Delta(y) + unit.Get_Z_Adjust() - 5 + x % 3 - 1;
                DepthBuffer->Set(DepthBuffer->Get_Buffer_Offset({x, y}), 1, z);
                AlphaBuffer->Set(AlphaBuffer->Get_Buffer_Offset({x, y}), 1, x % 2 ? 127 : 255);
            }
        }
    };

    batch.frameActive = false;
    const auto prepare = [&] {
        if (start == CacheStart::Cold) ObjectTypeClass::Clear_Voxel_Indexes();
        if (start == CacheStart::AuxiliaryMiss) {
            unit.Class->AuxVoxelIndex.Clear();
            unit.Class->AuxVoxel2Index.Clear();
        }
        if (start == CacheStart::ShadowMiss) unit.Class->ShadowVoxelIndex.Clear();
    };
    prepare();
    if (hotBarrelPitch && unit.Class->ShadowVoxelIndex.Count() == 0) {
        fill();
        draw();
        if (unit.Class->ShadowVoxelIndex.Count() == 0) return false;
    }
    std::array<std::uint32_t, 4> firstBarrelTransform{};
    if (hotBarrelPitch) {
        CCFileClass unrelated("HTNKBARL.VXL");
        {
            VoxelLibrary temporary(unrelated);
            if (temporary.Load_Failed()) return false;
        }
        const auto* entry = unit.Class->AuxVoxel2Index[0];
        const auto* pose = entry ? UnitVoxelPoses.Find(*entry, unit.Class->AuxVoxel2.VoxLib) : nullptr;
        if (!pose || !unit.BarrelPitch.Set(*hotBarrelPitch)) return false;
        firstBarrelTransform = Projection_Transform(pose->layer);
    }
    fill();
    Pixels blank;
    if (!Read(*LogicalSurface, blank)) return false;
    draw();
    if (!Read(*LogicalSurface, expected) || blank == expected) return false;

    const auto expectedOffset = unit.SinkingYOffset;
    unit.SinkingYOffset = initialOffset;
    // The CPU reference must not supply the GPU run's first-use entries.
    prepare();
    const int entries = unit.Class->VoxelIndex.Count();
    const int turrets = unit.Class->AuxVoxelIndex.Count();
    const int barrels = unit.Class->AuxVoxel2Index.Count();
    fill();
    batch.frameActive = true;
    {
        SpriteBatchScope sprites(LogicalSurface);
        draw();
    }
    const auto partsExpected = unit.Class->IsTurretEquipped ? 3u : 1u;
    const auto bodyLayers = unit.Class->Voxel.VoxLib->Get_Layer_Count();
    if (batch.pending.size() != (withShadow ? 2 : 1) || !batch.pending.front().voxel
        || batch.pending.front().command.mode != mode
        || batch.pending.front().voxel->projection.parts.size() != partsExpected
        || batch.pending.front().voxel->projection.parts.front().layer.depth.enabled != bool(unit.Class->UseBuffer)
        || batch.pending.front().voxel->projection.parts.front().extra.count + 1 != bodyLayers
        || batch.pending.front().voxel->layerCount != bodyLayers + partsExpected - 1
        || (withShadow && batch.pending.back().command.mode != SceneRasterMode::ShadowSprite)) {
        std::fprintf(stderr, "Vehicle failed to queue %u parts, %u hull layers, shadow=%d (pending=%zu)\n",
            partsExpected, bodyLayers, withShadow, batch.pending.size());
        if (!batch.pending.empty()) {
            const auto& draw = batch.pending.front();
            std::fprintf(stderr, "First draw mode=%u projected=%d parts=%zu layers=%u\n",
                unsigned(draw.command.mode), int(bool(draw.voxel)),
                draw.voxel ? draw.voxel->projection.parts.size() : std::size_t(0),
                draw.voxel ? unsigned(draw.voxel->layerCount) : 0u);
        }
        return false;
    }
    const bool gpuShadow = withShadow && bool(batch.pending.back().voxel);
    if (gpuShadow && (!batch.pending.back().voxel->projection.shadow
        || !batch.pending.back().voxel->projection.shadow->contour)) return false;
    if (withShadow && (start == CacheStart::Cold || start == CacheStart::ShadowMiss) && !gpuShadow) {
        std::fputs("First ground shadow did not project the contour on the GPU\n", stderr);
        return false;
    }
    if (unit.SinkingYOffset != expectedOffset || !Check_Bands(unit, bands)) return false;
    if (start != CacheStart::Current) {
        if (unit.Class->VoxelIndex.Count() != entries || unit.Class->AuxVoxelIndex.Count() != turrets
            || unit.Class->AuxVoxel2Index.Count() != barrels || unit.Class->ShadowVoxelIndex.Count() != int(withShadow && !gpuShadow)) {
            std::fputs("First-use projection changed the original RLE cache population\n", stderr);
            return false;
        }
        const auto* contour = static_cast<const unsigned char*>(EightBitSurface->Lock());
        if (!contour) return false;
        const bool cleared = std::all_of(contour, contour + Dx11VoxelRaster::Pixels, [](auto p) { return p == 0; });
        EightBitSurface->Unlock();
        if (!cleared) {
            std::fputs("First-use projection left a stale shadow contour\n", stderr);
            return false;
        }
    }
    if (hotBarrelPitch) {
        const auto& parts = batch.pending.front().voxel->projection.parts;
        const auto& barrel = parts[Is_Barrel_Ahead(unit.SecondaryFacing) ? 2 : 1].layer;
        if (barrel.bytes.size() != static_cast<unsigned>(unit.Class->AuxVoxel2.VoxLib->Get_Data_Size())
            || Projection_Transform(barrel) != firstBarrelTransform) {
            std::fputs("The GPU barrel dropped the indexed transform within a pitch sector\n", stderr);
            return false;
        }
        if (barrelPixels) Replay_Voxel_Projection(barrel, *barrelPixels);
    }
    if (captured) *captured = batch.pending.front().voxel;
    return Check_Submission(device, context, raster, blank, expected, 1 + unsigned(gpuShadow));
}

// Successive shots keep the same hull, turret heading and HVA frame.
// Compare a changed pitch against a cold CPU pose and a warmed RLE entry;
// comparing two paths that share the same bad key would hide a frozen gun.
bool Check_Vehicle_Mounts(ID3D11Device& device, ID3D11DeviceContext& context,
    Dx11SpriteRaster& raster, Vehicle& tank)
{
    struct Transform {
        std::array<std::uint32_t, 4> local;
        int x, y;
        bool operator==(const Transform&) const = default;
    };
    // A pure translation can move only the atlas destination while all
    // local voxel steps remain unchanged.
    const auto placed = [](const VoxelProjectionPart& part) {
        return Transform{Projection_Transform(part.layer), int(part.destX) - int(part.sourceX),
            int(part.destY) - int(part.sourceY)};
    };
    struct Pose { Transform hull, turret, barrel; };
    const DirType north(DIR_N << 8), east(DIR_E << 8), raised((DIR_E << 8) - 4096);
    tank.PrimaryFacing.Set(north);
    tank.SecondaryFacing.Set(north);
    tank.BarrelPitch.Set(east);
    auto& type = *tank.Class;
    const bool noShadow = type.NoShadow;
    type.NoShadow = true;
    ObjectTypeClass::Clear_Voxel_Indexes();
    auto images = std::make_unique<std::array<Pixels, 3>>();
    auto& [flat, hot, cold] = *images;
    const auto sample = [&](Pose& pose, Pixels& pixels) {
        std::shared_ptr<const OwnedVoxelProjection> copy;
        if (!Run_Pose(device, context, raster, tank, north, {43,38}, Area, pixels, false,
                nullptr, nullptr, Bands::Normal, CacheStart::Current, SceneRasterMode::Voxel, &copy)) return false;
        const auto& parts = copy->projection.parts;
        const bool ahead = Is_Barrel_Ahead(tank.SecondaryFacing);
        pose = {placed(parts[0]), placed(parts[ahead ? 1 : 2]), placed(parts[ahead ? 2 : 1])};
        return true;
    };
    Pose base{}, elevated{}, reset{}, recoil{}, recovered{};
    const auto failure = [&](const char* phase) {
        std::fprintf(stderr, "Mount %s: hull=%d turret=%d barrel=%d keys=%d/%d/%d, pitch=%d, equal=%d/%d\n",
            phase, base.hull == elevated.hull, base.turret == elevated.turret,
            base.barrel == elevated.barrel, type.VoxelIndex.Count(), type.AuxVoxelIndex.Count(),
            type.AuxVoxel2Index.Count(), int(tank.BarrelPitch.Current().As_Dir32()), flat == hot, hot == cold);
        return false;
    };
    if (!sample(base, flat)) return failure("flat");
    auto* hull = type.VoxelIndex[0];
    auto* fixed = type.AuxVoxelIndex[0];
    auto* barrel = type.AuxVoxel2Index[0];
    tank.BarrelPitch.Set(raised);
    const auto mount = YR::ECS::VehicleMount::Read(tank);
    const auto key = mount.BarrelKey(0);
    if (!hull || !fixed || !barrel || key <= 0 || mount.TurretKey(0, false, 256, 0, false) != -1 ||
        mount.TurretKey(0, false, 0, 128, false) != -1 || mount.TurretKey(2048, false, 0, 0, false) != -1 ||
        mount.TurretKey(0, false, 0, 0, true) != -1 || mount.BarrelKey(-1) != -1 ||
        !sample(elevated, hot) || hot == flat || base.hull != elevated.hull ||
        base.turret != elevated.turret || base.barrel == elevated.barrel ||
        type.VoxelIndex[0] != hull || type.AuxVoxelIndex[0] != fixed ||
        type.AuxVoxel2Index[0] != barrel || !type.AuxVoxel2Index[key]) return failure("warm pitch");
    ObjectTypeClass::Clear_Voxel_Indexes();
    if (!sample(reset, cold) || hot != cold || reset.barrel != elevated.barrel) return failure("cold pitch");
    tank.TurretRecoil.State = tank.BarrelRecoil.State = 1;
    tank.TurretRecoil.TravelSoFar = 2.f;
    tank.BarrelRecoil.TravelSoFar = 4.f;
    if (!sample(recoil, cold) || hot == cold || recoil.hull != reset.hull ||
        recoil.turret == reset.turret || recoil.barrel == reset.barrel ||
        type.AuxVoxelIndex.Count() != 1 || type.AuxVoxel2Index.Count() != 1) return failure("recoil");
    tank.TurretRecoil.State = tank.BarrelRecoil.State = 0;
    if (!sample(recovered, cold) || hot != cold || recovered.turret != reset.turret ||
        recovered.barrel != reset.barrel) return failure("recovery");
    tank.TurretRecoil.TravelSoFar = tank.BarrelRecoil.TravelSoFar = 0;
    tank.BarrelPitch.Set(east);
    type.NoShadow = noShadow;
    ObjectTypeClass::Clear_Voxel_Indexes();
    std::puts("PASS vehicle pitch sector transition, stable hull, independent recoil and cached recovery.");
    return true;
}

// Capture the actual vehicle draw. Keep one tile per part/direction, never
// the cross product of turret and hull orientations. A fractional pivot
// mismatch is counted as a miss, not rounded into a neighboring pose.
bool Check_Baked_Poses(ID3D11Device& device, ID3D11DeviceContext& context, Dx11SpriteRaster& raster,
    Vehicle& unit, const char* name, bool buffered)
{
    using namespace VoxelBake;
    const bool turret = unit.Class->IsTurretEquipped;
    unit.Class->UseBuffer = buffered;
    VoxelDrawSystem::Clear_Z_Buffer();
    Workspace workspace;
    Oracle oracle;
    std::vector<Texel> atlas;
    std::array<std::array<Tile, 32>, 3> tiles{};
    std::array<double, 3> elapsed{};
    std::array<unsigned, 3> misses{}, changed{};
    auto rejected = std::make_unique<std::array<std::uint8_t, Dx11VoxelRaster::Pixels>>();
    LARGE_INTEGER frequency;
    QueryPerformanceFrequency(&frequency);
    const auto check = [&](unsigned body, unsigned facing, bool generate, bool clipped) {
        Pixels scene{};
        std::shared_ptr<const OwnedVoxelProjection> captured;
        unit.PrimaryFacing.Set(DirType(int(body << 11)));
        if (!Run_Pose(device, context, raster, unit, DirType(int(facing << 11)),
                clipped ? Point2D(12,37) : Point2D(48,40), clipped ? Rect(3,4,80,64) : Area,
                scene, false, nullptr, nullptr, Bands::Normal, CacheStart::Current, SceneRasterMode::Voxel, &captured)
            || !captured || unsigned(unit.PrimaryFacing.Current().As_Dir32()) != body ||
            unsigned(unit.SecondaryFacing.Current().As_Dir32()) != facing) return false;
        const auto& input = captured->projection;
        const unsigned barrel = Is_Barrel_Ahead(unit.SecondaryFacing) ? 2 : 1;
        std::array<const Tile*, 3> order{};
        if (input.parts.size() != (turret ? 3u : 1u)) return false;
        const auto baseCount = atlas.size();
        std::array<Tile, 3> variants{};
        bool reuse = true;
        for (unsigned i = 0; i < input.parts.size(); ++i) {
            const unsigned role = !i ? 0 : i == barrel ? 2 : 1;
            auto& entry = tiles[role][i ? facing : body];
            const auto& part = input.parts[i];
            if (generate) {
                LARGE_INTEGER start, finish;
                QueryPerformanceCounter(&start);
                if (!workspace.Bake(part, atlas, entry)) return false;
                QueryPerformanceCounter(&finish);
                elapsed[role] += (finish.QuadPart - start.QuadPart) * 1.e6 / frequency.QuadPart;
            }
            if (!entry.Matches(part)) {
                if (generate || body == facing || !i) return false;
                ++misses[role];
                reuse = false;
            }
            order[i] = &entry;
        }
        const auto sequence = std::span(order).first(input.parts.size());
        if (!reuse) {
            // Never accept the wrong pivot. Bake just the missed parts
            // temporarily so every independent heading still gets compared.
            if (Compose(atlas, sequence, input, *rejected)) return false;
            for (unsigned i = 1; i < input.parts.size(); ++i) {
                if (order[i]->Matches(input.parts[i])) continue;
                if (!workspace.Bake(input.parts[i], atlas, variants[i])) return false;
                // Distinguish transform misses that only change placement
                // from those that actually change the cropped samples.
                const auto& base = *order[i];
                const auto& variant = variants[i];
                if (base.width != variant.width || base.height != variant.height ||
                    std::memcmp(atlas.data() + base.offset, atlas.data() + variant.offset,
                        base.width * base.height * sizeof(Texel))) ++changed[i == barrel ? 2 : 1];
                order[i] = &variant;
            }
        }
        for (unsigned i = 0; i < input.parts.size(); ++i) {
            if (!oracle.Part(device, context, atlas, *order[i], input.parts[i])) return false;
        }
        if (!oracle.Combined(device, context, atlas, sequence, input)) return false;
        if (!reuse) atlas.resize(baseCount);
        return true;
    };
    for (unsigned n = 0; n <= 32; ++n) {
        if (!check(n % 32, n % 32, n < 32, n == 32)) {
            std::fprintf(stderr, "%s depth=%d aligned heading %u failed\n", name, buffered, n);
            return false;
        }
    }
    if (turret) {
        for (unsigned facing = 0; facing < 32; ++facing) {
            if (!check(0, facing, false, facing % 2)) {
                std::fprintf(stderr, "%s depth=%d independent turret %u failed\n", name, buffered, facing);
                return false;
            }
        }
    }
    if (misses[1] >= 31 || misses[2] >= 31) return false;
    for (unsigned role = 0; role < (turret ? 3u : 1u); ++role) {
        unsigned minW = 256, minH = 256, maxW = 0, maxH = 0, bytes = 0;
        for (const auto& t : tiles[role]) {
            minW = (std::min)(minW,t.width);
            minH = (std::min)(minH,t.height);
            maxW = (std::max)(maxW,t.width);
            maxH = (std::max)(maxH,t.height);
            bytes += t.width * t.height * sizeof(Texel);
        }
        std::printf("V2 %s depth=%d part=%u 32 poses width=%u..%u height=%u..%u bytes=%u us/pose=%.2f transform_misses=%u changed_samples_poses=%u\n",
            name, buffered, role, minW, maxW, minH, maxH, bytes, elapsed[role]/32, misses[role], changed[role]);
    }
    return true;
}

bool Check_Baked_Atlas(ID3D11Device& device, ID3D11DeviceContext& context,
    Dx11SpriteRaster& raster, Vehicle& tank, HouseClass& owner)
{
    UnitTypeClass type("DX11ZEP");
    if (!Load_Part(type.Voxel, "ZEP.VXL", "ZEP.HVA")) return false;
    type.NoShadow = true;
    type.IsTurretEquipped = false;
    Vehicle zeppelin(type, owner);
    for (bool depth : {false, true}) {
        if (!Check_Baked_Poses(device, context, raster, zeppelin, "ZEP", depth) ||
            !Check_Baked_Poses(device, context, raster, tank, "HTNK", depth)) return false;
    }
    tank.Class->UseBuffer = false;
    tank.PrimaryFacing.Set(DirType(DIR_E << 8));
    VoxelDrawSystem::Clear_Z_Buffer();
    return true;
}

struct ActorDepthTile {
    std::array<unsigned, 5> header{1, 1, 60, 30, 20};
    IsoTileRecord record{};
    std::array<unsigned char, TerrainDiamondBytes> indices{}, z{};
    std::array<unsigned char, 60*30> extra{}, extraZ{};
    ActorDepthTile()
    {
        record.IsHasZData = true;
        record.ZDataOffset = sizeof(record) + TerrainDiamondBytes;
        record.ExtraOffset = record.ZDataOffset + TerrainDiamondBytes;
        record.ExtraZOffset = record.ExtraOffset + int(extra.size());
        record.ExtraWidth = 60;
        record.ExtraHeight = 30;
        record.ExtraY = -8;
        record.IsHasExtraData = true;
        indices.fill(1);
    }
};

bool Check_Ramp_Shadow(ID3D11Device& device, ID3D11DeviceContext& context, Dx11SpriteRaster& raster, Vehicle& unit)
{
    // One loaded TMP diamond. Populate Z independently of the shadow receiver
    // and put a nearer, occluding stripe through its uphill half.
    ActorDepthTile tile;
    IsometricTileTypeClass ground(ISOTILE_CLEAR, 0, 0, "RAMP");
    ground.ImageData = IsoTileSet::From_File_Data(&tile, sizeof(tile));
    if (!ground.ImageData) return false;
    const auto saved = sunLight;
    const auto position = unit.PositionCoord;
    const auto play = Map.PlayRect;
    const auto oldX = TacticalMap->TacPixelX, oldY = TacticalMap->TacPixelY;
    const auto id = unit.Get_Cell();
    auto& entry = Map.Array[id.X + id.Y * MAP_CELL_H];
    auto* previous = entry;
    CellClass cell;
    entry = &cell;
    cell.Set_CellID(id);
    cell.IsMapped = true;
    cell.ITType = static_cast<IsometricTileType>(IsometricTileTypes.ID(&ground));
    cell.SubTile = 0;
    cell.Height = 0;
    const Cell adjacent(id.X-1,id.Y);
    auto& other = Map.Array[adjacent.X + adjacent.Y * MAP_CELL_H];
    auto* savedOther = other;
    CellClass flat;
    flat.Set_CellID(adjacent);
    flat.IsMapped = true;
    flat.Height = flat.Ramp = 0;
    other = &flat;
    Map.PlayRect = Rect(0, 0, 2, 10);
    sunLight.shadows = true;
    const auto check = [&](int ramp, int hour, int cx, bool useDepth = true, bool crossing = false) {
        // Without the TMP bytes the legacy ground test must reject the
        // exact same uphill samples. Keep the receiver Z buffer unchanged.
        tile.record.IsHasZData = useDepth;
        cell.Ramp = ramp;
        unit.Locomotion->Force_New_Slope(ramp);
        unit.PositionCoord = crossing ? Coord(position.X-256,position.Y,0)
            : Coord(position.X, position.Y, Map.Get_Height_GL(position));
        const int groundZ = Tactical::Z_Lepton_To_Pixel(unit.Get_Height());
        TacticalMap->TacPixelX = 30 * (id.X - id.Y) - cx;
        TacticalMap->TacPixelY = 15 * (id.X + id.Y) - 26;
        const auto diamond = Prepare_Terrain_Diamond(cx - 30, 26, {0, 0, Width, Height});
        tile.record.IsHasExtraData = crossing;
        std::array<int, Width * Height> rise{};
        for (int y = 0; y < diamond.bounds.height; ++y) {
            const auto& row = diamond.rows[y];
            for (unsigned i = 0; i < row.pixelCount; ++i) {
                const int x = diamond.bounds.x + row.firstColumn + i;
                const unsigned z = crossing ? 30 : (x + y) % 5;
                tile.z[row.sourceOffset + i] = static_cast<unsigned char>(z);
                rise[(26 + y)*Width + x] = 30 - y - int(z) - groundZ;
            }
        }
        if (crossing) {
            // The hull still has the previous ramp pose while its center is
            // on flat ground. Only the extra plane protrudes above ground.
            tile.extra.fill(1);
            tile.extraZ.fill(8);
            for (int y=18;y<48;++y) for (int x=cx-30;x<cx+30;++x) {
                if (x==cx-10) tile.extra[(y-18)*60+x-cx+30]=0;
                if (x>=0 && x<Width) rise[y*Width+x]=48-y;
            }
        }
        sunLight.SetTime(hour*60);
        Pixels blank, bare, expected;
        const auto draw = [&](float opacity) {
            sunLight.opacity = opacity;
            LogicalSurface->Fill_Rect(Area, Background);
            for (int y=0; y<Height; ++y) {
                const auto z = static_cast<unsigned short>(DepthBuffer->Get_Scroll_Delta(y)) - groundZ;
                for (int x=0; x<Width; ++x)
                    DepthBuffer->Set(DepthBuffer->Get_Buffer_Offset({x,y}),1,
                        x == cx+15 ? 0 : z - rise[y*Width+x]);
            }
            AlphaBuffer->Fill(255);
            if (!Read(*LogicalSurface, blank)) return false;
            batch.frameActive = true;
            SpriteBatchScope sprites(LogicalSurface);
            unit.Unit_Draw_Voxel(crossing ? Point2D(cx-30,25) : Point2D(cx,40), Area, 1200, 0, unit.Class);
            return batch.pending.size() == (opacity ? 2u : 1u);
        };
        for (auto* pixels : {&bare, &expected}) {
            if (!draw(pixels == &bare ? 0.f : 0.45f)) return false;
            Flush_Sprite_Batch();
            batch.frameActive = false;
            Clear_Batch();
            if (!Read(*LogicalSurface,*pixels)) return false;
        }
        unsigned exposed = 0;
        for (int i=0; i<Width*Height; ++i) {
            if (bare[i] == expected[i]) continue;
            if (i%Width == cx+15 || (crossing && i%Width==cx-10 && rise[i]>=4) || (bare[i]>>16) != (expected[i]>>16) ||
                (bare[i]&65535) != Background) return false;
            if (rise[i] >= 4) ++exposed;
        }
        std::printf("VXL ramp %d, %02d:00, TMP depth %d, crossing %d: %u exposed uphill pixels\n",
            ramp, hour, int(useDepth), int(crossing), exposed);
        if ((exposed != 0) != useDepth || !draw(0.45f)) return false;
        // A later query must not overwrite the pending draw's depth bytes.
        Ramp_Receiver(Area, 0);
        return Check_Submission(device,context,raster,blank,expected,2);
    };
    const bool ok = check(1,6,48,false) && check(1,6,48) && check(3,18,48) && check(1,6,10)
        && check(1,6,48,false,true) && check(1,6,48,true,true);
    other = savedOther;
    unit.Locomotion->Force_New_Slope(0);
    unit.PositionCoord = position;
    entry = previous;
    Map.PlayRect = play;
    TacticalMap->TacPixelX = oldX;
    TacticalMap->TacPixelY = oldY;
    ground.ImageData = nullptr;
    sunLight = saved;
    return ok;
}

bool Check_Sun_Shadow(ID3D11Device& device, ID3D11DeviceContext& context, Dx11SpriteRaster& raster, Vehicle& unit)
{
    const auto saved = sunLight;
    auto& cell = Map[unit.Get_Cell()];
    const bool mapped = cell.IsMapped;
    cell.IsMapped = true;
    sunLight.shadows = true;
    Pixels bare, expected, blank;
    int liftHeight = 0;
    auto draw = [&] {
        LogicalSurface->Fill_Rect(Area, Background);
        // A snow tile already occupies the ground plane. A clear depth
        // buffer alone would also pass a projection buried under the tile.
        for (int y=0;y<Height;++y) {
            const auto z=static_cast<unsigned short>(DepthBuffer->Get_Scroll_Delta(y));
            for (int x=0;x<Width;++x)
                DepthBuffer->Set(DepthBuffer->Get_Buffer_Offset({x,y}),1,x==32 ? 0 : z);
        }
        AlphaBuffer->Fill(255);
        if (!Read(*LogicalSurface, blank)) return false;
        batch.frameActive = true;
        SpriteBatchScope sprites(LogicalSurface);
        unit.Unit_Draw_Voxel({48, 40 - Tactical::Z_Lepton_To_Pixel(liftHeight)}, Area, 1200, 0, unit.Class);
        return true;
    };
    for (const int hour : {0, 6, 12, 18}) {
        sunLight.SetTime(hour*60);
        sunLight.opacity = hour ? 0.45f : 0.f;
        if (!draw()) return false;
        if (batch.pending.size() != (hour ? 2 : 1) || !batch.pending.back().voxel ||
            (hour && (!batch.pending.front().voxel ||
             batch.pending.front().command.mode != SceneRasterMode::ShadowSprite ||
             batch.pending.front().voxel->projection.parts.size() != 3))) {
            std::fprintf(stderr, "Sun shadow failed at %d h, pending=%zu\n", hour, batch.pending.size());
            return false;
        }
        Flush_Sprite_Batch();
        batch.frameActive = false;
        Clear_Batch();
        if (!Read(*LogicalSurface, expected) || !draw() ||
            !Check_Submission(device, context, raster, blank, expected, hour ? 2 : 1)) return false;
        if (!hour) { bare = expected; continue; }
        int exposed = 0, offset = 0, contact = 0;
        const auto darkest = Shadow565(Background,115u<<16); // 45%, full coverage
        for (int i = 0; i < Width*Height; ++i) {
            if (bare[i] == expected[i]) continue;
            if ((bare[i] & 65535) != Background || (bare[i] >> 16) != (expected[i] >> 16)) return false;
            const auto shade = expected[i] & 65535;
            if ((shade & 0xf800) < (darkest & 0xf800) || (shade & 0x07e0) < (darkest & 0x07e0)
                || (shade & 31) < (darkest & 31)) return false;
            if (i%Width==32) return false;
            ++exposed;
            offset += i%Width - 48;
            if (i>=Width && (bare[i-Width]&65535)!=Background) ++contact;
        }
        std::printf("VXL sun %02d:00 exposed %d pixels, mean x offset %.1f\n",
            hour, exposed, double(offset)/(exposed ? exposed : 1));
        if (exposed < 50 || (hour != 12 && (hour == 6 ? offset : -offset) < 5*exposed)) return false;
        if (hour==12 && (contact<8 || offset>16*exposed)) {
            std::fprintf(stderr,"Noon track contact %d, offset %.1f\n",contact,double(offset)/exposed);
            return false;
        }
    }
    // Install the temporary locomotor on the same ground type and pose.
    // In particular the source link is already gone during the drop.
    const auto start = unit.PositionCoord;
    const int floor = Map.Get_Height_GL(start);
    const auto drive = unit.Locomotion;
    if (Jumpjet_Caster(unit)) return false;
    auto* jet = new JumpjetLocomotionClass;
    ILocomotionPtr lift(static_cast<ILocomotion*>(jet));
    if (FAILED(jet->Link_To_Object(&unit)) || FAILED(jet->Begin_Piggyback(drive))) return false;
    unit.Locomotion = lift;
    unit.IsAttackedByLocomotor = true;
    for (const int hour : {6, 18}) {
        sunLight.SetTime(hour * 60);
        int previous = 0;
        int previousHeight = 0;
        for (int height : {48, 128, 48, 0}) {
            liftHeight = height;
            unit.PositionCoord = Coord(start.X, start.Y, floor + height);
            const bool falling = height < previousHeight;
            unit.IsBeingManipulated = unit.IsCrashing = falling;
            sunLight.shadows = false;
            if (Jumpjet_Caster(unit)) return false;
            sunLight.shadows = true;
            if (Jumpjet_Caster(unit) != (height > 0) || !draw() || batch.pending.size() != 2) return false;
            const auto& shadow = batch.pending.front();
            if (!shadow.voxel || shadow.voxel->projection.parts.size() != 3 ||
                shadow.command.mode != SceneRasterMode::ShadowSprite || !(shadow.command.tint >> 16)) return false;
            const int center = shadow.command.x + shadow.command.width / 2;
            const int delta = hour == 6 ? center - previous : previous - center;
            if (previousHeight && (falling ? delta >= 0 : delta <= 0)) {
                std::fprintf(stderr, "Lift shadow failed at %d h, height %d, center %d -> %d\n",
                    hour, height, previous, center);
                return false;
            }
            previous = center;
            previousHeight = height;
            Flush_Sprite_Batch();
            batch.frameActive = false;
            Clear_Batch();
            if (!Read(*LogicalSurface, expected) || !draw() ||
                !Check_Submission(device, context, raster, blank, expected, 2)) return false;
        }
    }
    unit.IsBeingManipulated = unit.IsCrashing = false;
    if (jet->End_Piggyback(&unit.Locomotion) != S_OK || unit.Locomotion.GetInterfacePtr() != drive.GetInterfacePtr() ||
        unit.IsAttackedByLocomotor || Jumpjet_Caster(unit)) return false;
    unit.PositionCoord = start;
    std::puts("PASS magnetic lift: ground vehicle, directional climb, release, landing and replay.");
    sunLight = saved;
    cell.IsMapped = mapped;
    return true;
}

bool Check_Factory_Exit(HouseClass& owner, Vehicle& product)
{
    const auto saved=sunLight;
    sunLight.shadows=true;
    sunLight.opacity=0.45f;
    const bool checkDepth=_wgetenv(L"YR_TEST_BUILDING_DEPTH") && CCFileClass("YRDepth.bin").Is_Available();
    if (checkDepth) {
        Clear_Building_Shadows();
        YR::BattleAssets::Budget tight{1}, enough{64 * YR::BattleAssets::MiB};
        YR::BattleAssets::Counts count;
        WarmBuildingDepth(tight, count);
        if (count.skipped != 1 || count.loaded || tight.remaining != 1) return false;
        WarmBuildingDepth(enough, count);
        WarmBuildingDepth(enough, count);
        if (count.loaded != 1 || count.failed || !count.bytes ||
            enough.remaining + count.bytes != 64 * YR::BattleAssets::MiB) return false;
        std::printf("PASS building atlas budget, retry and single load (%zu bytes).\n", count.bytes);
    }
    SHPReference idle("GGWEAP.SHP"), ground("GGWEAP_2.SHP"), floor("GGWEAP_1.SHP"),
        roof("GGWEAP_3.SHP"), rear("GGWEAP_4.SHP");
    BuildingTypeClass type("GAWEAP");
    type.IsVoxel=type.NoShadow=false;
    type.MaxStrength=1000;
    type.ImageData=&idle;
    type.ImageAllocated=false;
    type.DeployingAnim=reinterpret_cast<ShapeSet*>(&ground);
    type.UnderDoorAnim=reinterpret_cast<ShapeSet*>(&floor);
    type.RoofDeployingAnim=reinterpret_cast<ShapeSet*>(&roof);
    type.UnderRoofDoorAnim=reinterpret_cast<ShapeSet*>(&rear);
    BuildingClass b;
    b.Class=&type;
    b.House=&owner;
    b.ActuallyPlacedOnMap=true;
    b.IsInLimbo=b.IsFogged=false;
    b.BState=BSTATE_IDLE;
    b.Strength=1000;
    b.CurrentMission=MISSION_GUARD;
    b.Animation.Set_Stage(0);
    if (!Replaces_Building_Shadow(b,&idle,0) || Factory_Art(b).body) return false;
    const auto light=Building_Facade(b,&idle,48,40);
    if (checkDepth && !light.map) return false;
    // Reuse the real body canvas for the measured-bib contract. Reuse of a
    // pre-lit cache entry must not apply the solar gain to ground art.
    type.BibShape=reinterpret_cast<ShapeSet*>(&rear);
    const auto body=Building_Facade(b,&idle,48,40,true,true);
    const auto bib=Building_Facade(b,&rear,48,40,false,true);
    if ((checkDepth && !body.samples) || bib.map || (body.samples && (bib.samples!=body.samples || bib.layer!=1 ||
        bib.left!=body.left || bib.top!=body.top))) return false;
    if (checkDepth) {
        // A co-located activity layer can only use this owner and this origin.
        // Exercise the real projection and visibility gate, not just packing.
        RenderDevicePublication live;
        live.Publish(true,false);
        const auto savedInputs=requestedRenderInputs;
        const auto savedPosition=b.PositionCoord;
        type.NoShadow=true;
        const auto unlitBody=Building_Facade(b,&idle,48,40,true,true);
        type.NoShadow=false;
        if (unlitBody.map || unlitBody.samples!=body.samples) return false;
        b.PositionCoord=Coord(128,128,0);
        Point2D at;
        TacticalMap->Coord_To_Pixel(b.Render_Coord(),at);
        const int x=at.X+TacticalRect.X, y=at.Y+TacticalRect.Y;
        AnimClass activity;
        activity.IsBuildingAnim=true;
        b.Anims[BANIM_ACTIVE_THREE]=&activity;
        requestedRenderInputs=YR_RENDER_BUILDING_HEIGHT;
        const auto legacy=Animation_Facade(&activity,&b,x,y);
        requestedRenderInputs|=YR_RENDER_SURFACES;
        const auto active=Animation_Facade(&activity,&b,x,y);
        const auto shifted=Animation_Facade(&activity,&b,x+1,y);
        b.IsFogged=true;
        const auto fog=Animation_Facade(&activity,&b,x,y);
        b.IsFogged=false;
        b.Anims[BANIM_ACTIVE_THREE]=nullptr;
        const auto detached=Animation_Facade(&activity,&b,x,y);
        b.PositionCoord=savedPosition;
        requestedRenderInputs=savedInputs;
        if (active.samples!=body.samples || active.layer!=2 || active.left!=body.left+x-48 ||
            active.top!=body.top+y-40 || legacy.samples || shifted.samples || fog.samples || detached.samples)
            return false;
        std::puts("PASS YRD1 body, unlit bib, aligned activity, opt-in, offset, fog and detachment.");
    }
    b.IsFogged=true;
    if (Building_Facade(b,&rear,48,40,false,true).samples) return false;
    b.IsFogged=false;
    type.BibShape=nullptr;
    b.CurrentMission=MISSION_UNLOAD;
    b.link_RadioLinks.Resize(1);
    b.link_RadioLinks[0]=&product;
    auto& unitType=*product.Class;
    const bool oldJump=unitType.JumpJet, oldHover=unitType.BalloonHover;
    for (int mode:{0,1,2}) {
        unitType.JumpJet=mode==1;
        unitType.BalloonHover=mode==2;
        const auto a=Factory_Art(b);
        if (a.roof!=(mode!=0) || a.body!=(mode ? type.RoofDeployingAnim : type.DeployingAnim) ||
            a.under!=(mode ? type.UnderRoofDoorAnim : type.UnderDoorAnim)) return false;
        for (const auto* layer:{a.body,a.under}) {
            const auto view=Building_Facade(b,layer,48,40);
            if (view.map!=light.map || view.left!=light.left || view.top!=light.top ||
                !Replaces_Building_Shadow(b,layer,0) || !Replaces_Building_Shadow(b,layer,1)) return false;
        }
    }
    unitType.JumpJet=oldJump;
    unitType.BalloonHover=oldHover;
    b.link_RadioLinks[0]=nullptr;
    b.CurrentMission=MISSION_GUARD;
    if (Building_Facade(b,&ground,48,40).map || Replaces_Building_Shadow(b,&ground,0) ||
        !Replaces_Building_Shadow(b,&idle,0)) return false;
    b.IsInLimbo=true;
    type.ImageData=nullptr;
    Clear_Building_Shadows();
    sunLight=saved;
    std::puts("Factory exit: ground and roof shadows, shared facade, return to idle");
    return true;
}

bool Check_Facade(ID3D11Device& device, ID3D11DeviceContext& context, Dx11SpriteRaster& raster)
{
    const auto* path=_wgetenv(L"YR_TEST_BUILDING_DEPTH");
    if (!path) return true;
    auto* file=_wfopen(path,L"rb");
    if (!file) return false;
    std::fseek(file,0,SEEK_END);
    const auto size=std::ftell(file);
    std::rewind(file);
    std::vector<unsigned char> atlas(size>0 && size<=64*1024*1024 ? size : 0);
    const auto read=std::fread(atlas.data(),1,atlas.size(),file);
    std::fclose(file);
    const auto field=BuildingDepth::Find(atlas,"NACNST");
    if (read!=atlas.size() || !field.pixels) return false;
    SHPReference art("NGCNST.SHP");
    FacadeLight map;
    FacadeSamples samples;
    bool paired = false;
    Pixels blank, expected, morning;
    auto draw=[&] {
        LogicalSurface->Fill_Rect(Area, Background);
        DepthBuffer->Fill(0xffff);
        AlphaBuffer->Fill(255);
        if (!Read(*LogicalSurface,blank)) return false;
        batch.frameActive=true;
        SpriteBatchScope sprites(LogicalSurface);
        FacadeScope light({&map,48+map.x,40+map.y,paired ? &samples : nullptr});
        Draw_Shape(*LogicalSurface,*NormalDrawer,reinterpret_cast<ShapeSet*>(&art),0,{48,40},Area,
            ShapeFlags_Type(SHAPE_WIN_REL|SHAPE_CENTER|SHAPE_ZGRAD|SHAPE_ZWRITE|SHAPE_ALPHA),
            nullptr,-4,ZGRAD_90DEG);
        if (batch.pending.size()==1 && batch.pending.front().command.lightStride &&
            batch.pending.front().command.Light_Step() == (paired ? 2u : 1u)) return true;
        std::fprintf(stderr,"facade capture failed, loaded=%d commands=%zu mode=%d\n",
            art.Data!=nullptr,batch.pending.size(),batch.pending.empty() ? -1 : int(batch.pending.front().command.mode));
        return false;
    };
    for (int hour:{7,17}) {
        map.Bake(field,hour*60);
        paired = false;
        if (!draw()) return false;
        Flush_Sprite_Batch();
        batch.frameActive=false;
        Clear_Batch();
        if (!Read(*LogicalSurface,expected) || !draw()) return false;
        if (!Check_Submission(device,context,raster,blank,expected,0,true)) {
            std::fprintf(stderr,"facade replay failed at %d\n",hour);
            return false;
        }
        // Changing to interleaved gain/YRD1 bytes must produce identical
        // RGB and Z during the real SHP replay, both clipped and pending.
        samples.Bake(field, &map);
        paired = true;
        if (!samples.Matches(&map) || !draw() || !Check_Submission(device,context,raster,blank,expected,0,true)) {
            std::fprintf(stderr,"paired facade replay failed at %d\n",hour);
            return false;
        }
        if (hour==7) morning=expected;
    }
    unsigned changed=0;
    for (size_t i=0;i<expected.size();++i) {
        if ((expected[i]>>16)!=(morning[i]>>16)) return false;
        changed+=expected[i]!=morning[i];
    }
    std::printf("NACNST facade: %u changed pixels in clipped SHP, identical Z and paired replay\n",changed);
    return changed>100;
}

bool Check_Sprite_Shadow(ID3D11Device& device, ID3D11DeviceContext& context, Dx11SpriteRaster& raster,
    const char* file, bool infantry)
{
    SHPReference art(file);
    const auto saved = sunLight;
    sunLight.shadows = true;
    Pixels blank, expected, standing;
    auto draw = [&](int frame) {
        LogicalSurface->Fill_Rect(Area, Background);
        DepthBuffer->Fill(0xffff);
        AlphaBuffer->Fill(255);
        if (!Read(*LogicalSurface, blank)) return false;
        batch.frameActive = true;
        SpriteBatchScope sprites(LogicalSurface);
        return Draw_Mobile_Shadow(*LogicalSurface, Area, {48,40}, -4, &art, frame, infantry)
            && batch.pending.size() == 1 && batch.pending.front().command.mode == SceneRasterMode::ShadowSprite;
    };
    for (int frame : {0, 10}) {
        for (int hour : {6, 18}) {
            sunLight.SetTime(hour*60);
            if (!draw(frame)) return false;
            Flush_Sprite_Batch();
            batch.frameActive = false;
            Clear_Batch();
            if (!Read(*LogicalSurface, expected) || expected == blank || !draw(frame) ||
                !Check_Submission(device, context, raster, blank, expected, 0)) return false;
            int offset = 0;
            for (int i = 0; i < Width*Height; ++i)
                if (expected[i] != blank[i]) offset += i%Width - 48;
            std::printf("%s sun frame %d at %02d:00, horizontal moment %d\n", file, frame, hour, offset);
            if ((hour == 6 ? offset : -offset) <= 0) return false;
            if (hour == 6) {
                if (frame && expected == standing) return false;
                standing = expected;
            }
        }
    }
    sunLight = saved;
    Clear_Building_Shadows();
    return true;
}

bool Check_Shadow_Z_State(HouseClass& owner)
{
    UnitTypeClass type("DX11ZTEST");
    BuildingTypeClass buildingType("DX11ZBLD");
    if (!Load_Part(type.Voxel, "HTNK.VXL", "HTNK.HVA")
        || !Load_Part(buildingType.AuxVoxel, "HTNKTUR.VXL", "HTNKTUR.HVA")) return false;
    type.UseBuffer = true;
    type.NoShadow = false;
    Vehicle unit(type, owner);
    BuildingClass building;
    building.Class = &buildingType;
    building.House = &owner;
    building.Cloak = UNCLOAKED;
    building.PositionCoord = unit.PositionCoord;
    const auto matrix = Get_Isometric_View_Matrix();
    const Point2D point(45, 37);
    const auto body = [&] {
        unit.Draw_Voxel(type.Voxel, 0, 0, &type.VoxelIndex, Area, point, matrix, 1000, 0, SHAPE_NORMAL);
    };
    const auto miss = [&](int key) {
        unit.Techno_Draw_Voxel_Shadow(type.Voxel, 0, key, &type.ShadowVoxelIndex, Area, point,
            matrix, true, nullptr, 0, 0);
    };
    ObjectTypeClass::Clear_Voxel_Indexes();
    body();
    const auto* original = type.VoxelIndex[0];
    if (!original || VoxelDrawSystem::EnableZBuffer) return false;
    VoxelDrawSystem::Enable_ZBuffer();
    miss(1);
    if (!type.ShadowVoxelIndex[1] || !VoxelDrawSystem::EnableZBuffer) return false;
    VoxelDrawSystem::Disable_ZBuffer();
    miss(0);
    body(); // A hot body does not run the renderer that normally clears Z.
    if (!type.ShadowVoxelIndex[0] || VoxelDrawSystem::EnableZBuffer || type.VoxelIndex[0] != original) return false;
    batch.frameActive = true;
    building.Draw_Voxel(buildingType.AuxVoxel, 0, -1, nullptr, Area, point, matrix, 1000, 0, SHAPE_NORMAL);
    const bool queued = batch.pending.size() == 1 && batch.pending.front().voxel;
    Flush_Sprite_Batch();
    batch.frameActive = false;
    Clear_Batch();
    ObjectTypeClass::Clear_Voxel_Indexes();
    return queued;
}

bool Check_Shadow_Batch(ID3D11Device& device, ID3D11DeviceContext& context, Dx11SpriteRaster& raster, Vehicle& unit)
{
    // Disable the per-type cache so each draw supplies an independent mask.
    auto& type = *unit.Class;
    type.DisableShadowCache = true;
    auto draw = [&] {
        ObjectTypeClass::Clear_Voxel_Indexes();
        SpriteBatchScope sprites(LogicalSurface);
        for (int i=0; i<130; ++i)
            unit.Unit_Draw_Voxel({40+(i%3)*8, 38}, Area, 1200, 0, &type);
    };
    Pixels blank, expected;
    LogicalSurface->Fill_Rect(Area, Background);
    draw();
    if (!Read(*LogicalSurface, expected)) return false;
    LogicalSurface->Fill_Rect(Area, Background);
    if (!Read(*LogicalSurface, blank)) return false;
    batch.frameActive = true;
    draw();
    type.DisableShadowCache = false;
    return batch.pending.size()==260 && batch.pending[1].voxel &&
        batch.pending[1].voxel->projection.shadow &&
        batch.pending[1].voxel==batch.pending.back().voxel &&
        Check_Submission(device, context, raster, blank, expected, 2);
}

// Exercise the same registrations as a model provider even when a particular
// vehicle does not request any scale or pose override.
struct ModelProvider {
    uint64_t picture{}, layers{};
    unsigned calls{}, shadowCalls{};
    std::array<YR_BShadowLayerV1, 3> selected{};
    unsigned count{};
    static int32_t __cdecl Decide(void* ctx, const YR_BEventV1* event, YR_BReplyV1* reply) {
        auto& provider = *static_cast<ModelProvider*>(ctx);
        if (event->stage == YR_B_VOXEL) ++provider.calls;
        if (event->stage != YR_B_SHADOW_LAYERS || !provider.count) return YR_B_PASS;
        reply->value = 1;
        ++provider.shadowCalls;
        reply->layers = provider.selected.data();
        reply->count = provider.count;
        return YR_B_SET;
    }
    ModelProvider() {
        namespace B = GameExtensions::Battle;
        B::Connecting(true);
        picture = B::Service()->subscribe(YR_B_VOXEL, 0, 13, Decide, this);
        layers = B::Service()->subscribe(YR_B_SHADOW_LAYERS, 0, 13, Decide, this);
        B::Connecting(false);
    }
    ~ModelProvider() {
        const auto* service = GameExtensions::Battle::Service();
        service->unsubscribe(layers);
        service->unsubscribe(picture);
    }
};

bool Read_Plane(ID3D11Device& device, ID3D11DeviceContext& context, ID3D11ShaderResourceView* view, Pixels& out)
{
    if (!view) return false;
    ComPtr<ID3D11Resource> resource;
    view->GetResource(resource.GetAddressOf());
    ComPtr<ID3D11Buffer> buffer, staging;
    if (FAILED(resource.As(&buffer))) return false;
    D3D11_BUFFER_DESC desc{};
    buffer->GetDesc(&desc);
    if (desc.ByteWidth < sizeof(out)) return false;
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

void Queue_Sea()
{
    // The CPU surface already contains this TMP. Keep its water classification
    // through the same publication path as a real partially redrawn tile.
    const unsigned shade = unsigned(batch.tables.size());
    batch.tables.resize(shade + 256);
    batch.indexed.Capture(batch.tables, shade, SceneColors888::Role::Shades);
    batch.tables.resize(shade + 512);
    batch.tables[shade + 257] = 0x18ec;
    std::array<BGRA8, 256> waterColors{};
    waterColors[1] = BGRA8::Pack(RGB8::Display565(0x18ec));
    batch.indexed.Capture(batch.tables, shade + 256, SceneColors888::Role::Palette, waterColors);
    const auto start = unsigned(batch.bytes.size()) * 4;
    batch.bytes.insert(batch.bytes.end(), Width / 4, 0x01010101u);
    SpriteRasterCommand tile{0, 0, Width, Height, unsigned(batch.rows.size()), shade, shade + 256,
        60000, SpriteRasterCommand::Tile_Material(9), SceneRasterMode::Terrain, 0};
    tile.voxelY = SpriteRasterCommand::MaterializedLight;
    batch.rows.insert(batch.rows.end(), Height, {start, Width, SpriteRasterRow::FlatDepth, 60000, 0, 0, Width});
    batch.Queue(PendingDraw{tile, {LogicalSurface}});
}

bool Reflected_Pixels(ID3D11Device& device, ID3D11DeviceContext& context, Dx11SpriteRaster& raster, Pixels& result,
    bool withLabel = false, bool expectImage = false)
{
    {
        SpriteLockScope inspect(LogicalSurface);
        SpriteCopyScope copy(VisibleSurface, Area, LogicalSurface, Area);
        if (!VisibleSurface->Blit_From(Area, *LogicalSurface, Area)) return false;
        copy.Commit();
    }
    Pixels base;
    {
        SpriteLockScope inspect(VisibleSurface);
        if (!Read(*VisibleSurface, base)) return false;
    }
    std::vector<unsigned> alpha(Width * Height, 255);
    SpriteRasterInput input{Width, Height, base, alpha, published.commands, published.rows, published.bytes,
        published.tables, published.projections};
    input.water = published.water;
    RasterFailure why{};
    Pixels water, mirror;
    if (!raster.Render_Checked(device, context, input, why) ||
        !Read_Plane(device, context, raster.Water_View(), water) ||
        !Read_Plane(device, context, raster.Reflection_View(), mirror)) {
        std::fprintf(stderr, "Water render failed %u commands=%zu\n", unsigned(why), published.commands.size());
        return false;
    }
    // Verify the actual paired shader too. A successful bind alone can mean
    // the device fell back to 565, so demand its independent colour view.
    ColorOutput888 rgb{published.indexed, ColorOutput888::DefaultBudget};
    Pixels highWater, highMirror;
    if (!raster.Render_Checked(device, context, input, why, &rgb) ||
        rgb.status != ColorStatus888::Ready || !rgb.view ||
        !Read_Plane(device, context, raster.Water_View(), highWater) ||
        !Read_Plane(device, context, raster.Reflection_View(), highMirror) ||
        highWater != water) {
        std::fprintf(stderr, "Water RGB888 failed %u status=%u mode=%u\n",
            unsigned(why), unsigned(rgb.status), rgb.rejectedMode);
        return false;
    }
    // A 3-D reflection carries a native color. A 2-D reflection needs a
    // valid row and unoccluded donor. Compare coverage across flash phases.
    result.fill(0);
    bool saved = false, image = false;
    for (unsigned i = 0; i < mirror.size(); ++i) {
        if ((mirror[i] & 0xff000000u) == 0x40000000u) {
            if ((highMirror[i] & 0xff000000u) != 0x40000000u) return false;
            image = true;
            if (water[i] & 0x80000000u) result[i] = 0x40000000u;
            continue;
        } else if (mirror[i] & 0x80000000u) {
            // The row slot beneath a label stores a 565 or BGRA8 donor,
            // so only its validity bits are equal across the two formats.
            if (!(highMirror[i] & 0x80000000u) || !(water[i] & 0x08000000u)) return false;
            saved = true;
        } else if (highMirror[i] != mirror[i]) return false;
        if (!mirror[i] || mirror[i] > Height) continue;
        if (expectImage) return false; // No simultaneous legacy reflection.
        const auto source = water[(mirror[i] - 1) * Width + i % Width];
        if ((water[i] & 0x80000000u) && !(source & 0xc0000000u) && (source & 65535u) == i / Width + 1)
            result[i] = mirror[i];
    }
    if (image != expectImage || saved != (withLabel && !expectImage)) {
        std::fprintf(stderr, "Image=%d expected=%d, saved donor=%d label=%d\n",
            int(image), int(expectImage), int(saved), int(withLabel));
        return false;
    }
    return std::ranges::any_of(result, [](unsigned row) { return row != 0; });
}

bool Check_Tug(ID3D11Device& device, ID3D11DeviceContext& context, Dx11SpriteRaster& raster, HouseClass& owner,
    bool image)
{
    auto type = std::make_unique<UnitTypeClass>("TESTTUG");
    if (!Load_Part(type->Voxel, "TUG.VXL", "TUG.HVA")) return false;
    type->Naval = type->IsVoxel = type->NoShadow = true;
    type->IsTurretEquipped = false;
    type->Speed = SPEED_FLOAT;
    Vehicle unit(*type, owner);
    unit.Locomotion = static_cast<ILocomotion*>(new ShipLocomotionClass);
    unit.Locomotion->Link_To_Object(&unit);
    const auto savedWater = waterCamera;
    waterCamera = {0, 0, 1, 1, 1, true};
    auto& cell = Map[unit.Get_Cell()];
    const bool mapped = cell.IsMapped;
    cell.IsMapped = true;
    bool ok = true;
    int slopes[2]{};
    const Rect box(33, 22, 30, 15);
    for (int face = 0; face < 32 && ok; ++face) {
        unit.PrimaryFacing.Set(DirType(face << 11));
        Pixels plain;
        for (bool label : {false, true}) {
            LogicalSurface->Fill_Rect(Area, 0x18ec);
            DepthBuffer->Fill(0xffff);
            AlphaBuffer->Fill(255);
            batch.frameActive = true;
            Queue_Sea();
            {
                SpriteBatchScope sprites(LogicalSurface);
                {
                    WaterReflectionScope mirror(WaterProfile::Mobile(WaterProfile::Contact::Hull, 1));
                    // A hull queued with reflections off has no extra pose.
                    // Enabling the effect at publication exercises the contact fallback.
                    waterCamera.reflection = image ? 1.f : 0.f;
                    unit.Unit_Draw_Voxel({48, 40}, Area, 1200, 0, type.get());
                    waterCamera.reflection = 1.f;
                }
                if (label) {
                    // Same primitives as TechnoClass::Draw_Text_Overlay.
                    LogicalSurface->Fill_Rect(box, 0);
                    LogicalSurface->Draw_Rect(box, 0x07e0);
                }
            }
            Pixels current{};
            if (!Reflected_Pixels(device, context, raster, current, label, image)) ok = false;
            Flush_Sprite_Batch();
            batch.frameActive = false;
            Clear_Batch();
            if (label) {
                // A diagonal bow can place a receiver underneath the label.
                // That patch of water must remain covered by the UI itself.
                for (int y = box.Y; y < box.Y + box.Height; ++y)
                    std::fill_n(plain.begin() + y * Width + box.X, box.Width, 0u);
                if (current != plain) {
                    const auto i = std::mismatch(current.begin(), current.end(), plain.begin()).first - current.begin();
                    std::fprintf(stderr, "TUG changed at (%d,%d) from %u to %u\n",
                        int(i%Width), int(i/Width), plain[i], current[i]);
                    ok = false;
                }
            } else {
                plain = current;
                int a = 0, b = 0;
                for (int x = 0; x < Width; ++x) {
                    for (int y = 1; y < Height; ++y) {
                        // Topmost visible mirrored voxel or first neighbour
                        // below its own donor on the contact fallback.
                        if (plain[y * Width + x] != (image ? 0x40000000u : unsigned(y))) continue;
                        if (!a) a = y;
                        b = y;
                        break;
                    }
                }
                if (std::abs(a-b) > 5) ++slopes[b>a];
            }
            if (!ok) std::fprintf(stderr, "TUG face=%d label=%d failed\n", face, int(label));
        }
    }
    cell.IsMapped = mapped;
    waterCamera = savedWater;
    std::printf("TUG %s 32 headings, rising/falling waterlines %d/%d, opaque label and border.\n",
        image ? "image" : "contact", slopes[0], slopes[1]);
    return ok && slopes[0] && slopes[1];
}

bool Check_Missile_Ship(ID3D11Device& device, ID3D11DeviceContext& context, Dx11SpriteRaster& raster, HouseClass& owner)
{
    auto type = std::make_unique<UnitTypeClass>("TESTDRED");
    if (!Load_Part(type->Voxel, "DRED.VXL", "DRED.HVA") ||
        !Load_Part(type->SpawnAltVoxel, "DREDWO.VXL", "DREDWO.HVA")) return false;
    type->Naval = type->NoSpawnAlt = type->IsVoxel = true;
    type->Speed = SPEED_FLOAT;
    type->IsTurretEquipped = type->NoShadow = false;
    SpawnManagerClass manager;
    Vehicle unit(*type, owner);
    unit.Locomotion = static_cast<ILocomotion*>(new ShipLocomotionClass);
    unit.Locomotion->Link_To_Object(&unit);
    auto* node = new SpawnManagerClass::SpawnControl{};
    manager.SpawnedNodes.Add(node);
    unit.SpawnManager = &manager;
    const auto saved = sunLight;
    auto& cell = Map[unit.Get_Cell()];
    const bool mapped = cell.IsMapped;
    cell.IsMapped = true;
    sunLight.shadows = true;
    sunLight.SetTime(10*60);
    sunLight.opacity = .45f;
    const auto savedWater = waterCamera;
    waterCamera = {0, 0, 1, 1, 1, true};
    bool ok = true;
    Pixels docked{}, empty{}, wetDocked{}, wetEmpty{};
    constexpr int linePhases = 6, phases = linePhases + 4;
    for (int mode : {0, 1, 2}) {
        std::optional<ModelProvider> provider;
        if (mode) provider.emplace();
        sunLight.shadows = mode != 2;
        type->NoShadow = mode == 2;
        for (int status : {SPAWN_IDLE, SPAWN_ATTACKING, SPAWN_IDLE}) {
            node->Status = status;
            const auto* hull = status == SPAWN_IDLE ? type->Voxel.VoxLib : type->SpawnAltVoxel.VoxLib;
            for (int step = 0; step < phases; ++step) {
                const bool wet = step >= linePhases;
                const int phase = wet ? step - linePhases : step;
                auto& reference = status == SPAWN_IDLE ? (wet ? wetDocked : docked) : (wet ? wetEmpty : empty);
                unit.IsSelected = phase != 0;
                unit.Flashing.FlashCount = phase == 1 || phase == 2 ? 2 : 0;
                LogicalSurface->Fill_Rect(Area, 0x18ec);
                DepthBuffer->Fill(0xffff);
                AlphaBuffer->Fill(255);
                batch.frameActive = true;
                Queue_Sea();
                {
                    WaterReflectionScope mirror(wet ? WaterProfile::Mobile(WaterProfile::Contact::Hull, 1) : WaterProfile{0, 46});
                    SpriteBatchScope sprites(LogicalSurface);
                    unit.Unit_Draw_Voxel({48, 40}, Area, 1200, 0, type.get());
                }
                bool reflected = false, directional = false;
                for (const auto& draw : batch.pending) {
                    if (!draw.voxel || draw.voxel->projection.parts.empty()) continue;
                    const auto& layer = draw.voxel->projection.parts.front().layer;
                    if (layer.bytes.size() != unsigned(hull->Get_Data_Size())) ok = false;
                    reflected |= draw.command.Can_Reflect() && (draw.command.tint & 0x80000000u);
                    directional |= draw.command.mode == SceneRasterMode::ShadowSprite && (draw.command.tint >> 16);
                }
                const auto tail = 1u + unsigned(wet);
                if (batch.pending.size() < tail || batch.pending.back().command.Hull_Image() != wet ||
                    !batch.pending[batch.pending.size() - tail].voxel ||
                    Last_Unit_Projection().get() != &batch.pending[batch.pending.size() - tail].voxel->projection) {
                    std::fprintf(stderr, "DRED mode=%d step=%d missing hull or wrong shadow source\n", mode, step);
                    ok = false;
                }
                if (phase >= 2) {
                    const Rect hud{33, 16, 34, 8};
                    // Materialize can compact earlier draws such as the shadow.
                    if (!Materialize(LogicalSurface, &hud, "selected unit HUD") ||
                        batch.pending.size() < tail || !batch.pending[batch.pending.size() - tail].command.Light_Only() ||
                        (wet && !batch.pending.back().command.Hull_Image())) {
                        std::fprintf(stderr, "DRED mode=%d step=%d lost hull after HUD read\n", mode, step);
                        ok = false;
                    }
                }
                // Simulate an opaque CPU overlay on either end of one mirror
                // pair after a HUD read. Its neighbours must still reflect.
                auto expected = reference;
                if (phase >= 4) {
                    const auto hit = std::ranges::find_if(expected, [](unsigned row) { return row != 0; });
                    if (hit == expected.end()) {
                        ok = false;
                    } else {
                        const auto i = unsigned(hit - expected.begin());
                        const auto y = phase == 4 ? *hit - 1 : i / Width;
                        SpriteLockScope write(LogicalSurface);
                        if (auto* pixels = static_cast<unsigned short*>(LogicalSurface->Lock())) {
                            pixels[y * (LogicalSurface->Stride() / 2) + i % Width] ^= 0xffff;
                            LogicalSurface->Unlock();
                            *hit = 0;
                        } else {
                            ok = false;
                        }
                    }
                }
                Pixels current{};
                if (!reflected || directional != sunLight.shadows || !Reflected_Pixels(device, context, raster, current, false, wet))
                    ok = false;
                if (!mode && !phase && std::ranges::all_of(reference, [](unsigned row) { return !row; }))
                    reference = expected = current;
                if (expected != current) {
                    std::fprintf(stderr, "DRED mode=%d docked=%d step=%d rows=%zu expected=%zu\n", mode,
                        manager.CountDockedSpawns(), step, current.size() - std::ranges::count(current, 0u),
                        expected.size() - std::ranges::count(expected, 0u));
                    ok = false;
                }
                Flush_Sprite_Batch();
                batch.frameActive = false;
                Clear_Batch();
            }
        }
        if (provider && (provider->calls != 3 * phases || !provider->picture || !provider->layers)) ok = false;
    }
    if (empty == docked || wetEmpty == wetDocked || docked == wetDocked || empty == wetEmpty) ok = false;
    if (ok) std::printf("PASS DRED/DREDWO RGB565+RGB888 %zu/%zu hull pixels, selection flash, HUD reads, source/receiver occlusion and rearm.\n",
        wetDocked.size() - std::ranges::count(wetDocked, 0u), wetEmpty.size() - std::ranges::count(wetEmpty, 0u));
    waterCamera = savedWater;
    unit.SpawnManager = nullptr;
    unit.IsSelected = false;
    cell.IsMapped = mapped;
    sunLight = saved;
    return ok;
}

// Exercise the public drawing callbacks. A provider can veto a
// shadow, change the scheme and animation palette independently, or
// invalidate the current draw before shared voxel scratch is touched.
struct OrdnanceProvider {
    std::uint64_t scheme{}, palette{}, shadow{};
    int selected{}, animation{}, schemes{}, palettes{}, shadows{};
    BulletClass* retireShot{};
    VoxelAnimClass* hideDebris{};
    bool cast = true;
    static int32_t __cdecl Decide(void* ctx, const YR_BEventV1* event, YR_BReplyV1* reply)
    {
        auto& self = *static_cast<OrdnanceProvider*>(ctx);
        if (event->kind == YR_B_PROJECTILE && event->stage == YR_B_VOXEL_PALETTE) {
            ++self.schemes;
            if (self.retireShot) self.retireShot->Class = nullptr;
            reply->value = self.selected;
        } else if (event->kind == YR_B_PROJECTILE && event->stage == YR_B_PROJECTILE_PALETTE) {
            ++self.palettes;
            reply->value = self.animation;
        } else if (event->kind == YR_B_DEBRIS && event->stage == YR_B_EXTRA_SHADOW) {
            ++self.shadows;
            if (self.hideDebris) self.hideDebris->Make_Invisible();
            reply->value = self.cast;
        } else return YR_B_PASS;
        return YR_B_SET;
    }
    OrdnanceProvider()
    {
        namespace B = GameExtensions::Battle;
        B::Connecting(true);
        scheme = B::Service()->subscribe(YR_B_VOXEL_PALETTE, 0, 17, Decide, this);
        palette = B::Service()->subscribe(YR_B_PROJECTILE_PALETTE, 0, 17, Decide, this);
        shadow = B::Service()->subscribe(YR_B_EXTRA_SHADOW, 0, 17, Decide, this);
        B::Connecting(false);
    }
    ~OrdnanceProvider()
    {
        const auto* service = GameExtensions::Battle::Service();
        service->unsubscribe(shadow);
        service->unsubscribe(palette);
        service->unsubscribe(scheme);
    }
};

bool Check_Ordnance(ID3D11Device& device, ID3D11DeviceContext& context, Dx11SpriteRaster& raster, HouseClass& owner)
{
    using YR::ECS::ActorPass;
    BulletTypeClass bomb("ECSBOMB");
    VoxelAnimTypeClass shard("ECSSHARD");
    if (!Load_Part(bomb.Voxel, "ZBOMB.VXL", "ZBOMB.HVA") ||
        !Load_Part(shard.Voxel, "HTNKTUR.VXL", "HTNKTUR.HVA")) return false;
    bomb.IsVoxel = true;
    bomb.Flat = bomb.IsInvisible = false;
    bomb.Color = owner.Scheme;
    BulletClass shot;
    shot.Class = &bomb;
    shot.Velocity = TVelocity3D<double>(1., 1., -1.);
    VoxelAnimClass debris;
    debris.Class = &shard;
    debris.House = &owner;
    const Coord origin(1664, 1664, 64);
    shot.Position = debris.Position = origin;
    const auto where = TacticalMap->Coord_To_Pixel_Absolute(origin);
    PaletteClass alternate(RGBClass(36, 246, 68));
    alternate[0] = RGBClass(0, 0, 0);
    ColorScheme overrideScheme;
    overrideScheme.Converter = new LightConvertClass(alternate, alternate, *LogicalSurface);
    struct Restore {
        YR::Common::Detail::Identity phase = YR::Common::Detail::current;
        Rect window = TacticalDimensions;
        int x = TacticalMap->TacPixelX, y = TacticalMap->TacPixelY;
        ConvertClass *voxels = VoxelDrawer, *animation = AnimDrawer;
        bool foreground = localLights.foreground;
        ~Restore()
        {
            batch.frameActive = false;
            Clear_Batch();
            ObjectTypeClass::Clear_Voxel_Indexes();
            YR::Common::Detail::current = phase;
            TacticalDimensions = window;
            TacticalMap->TacPixelX = x;
            TacticalMap->TacPixelY = y;
            VoxelDrawer = voxels;
            AnimDrawer = animation;
            localLights.foreground = foreground;
        }
    } restore;
    YR::Common::Detail::current = {57, YR::Common::Phase::Running, 0};
    TacticalDimensions = Area;
    TacticalMap->TacPixelX = where.X - Width / 2;
    TacticalMap->TacPixelY = where.Y - Height / 2;
    AnimDrawer = VoxelDrawer = NormalDrawer;
    OrdnanceProvider provider;
    if (!provider.scheme || !provider.palette || !provider.shadow) return false;
    provider.selected = ColorSchemes.Count() - 1;
    auto& layer = DisplayClass::Layer[LAYER_AIR];
    const auto draw = [&](ObjectClass& object, bool capture) {
        batch.frameActive = false;
        Clear_Batch();
        LogicalSurface->Fill_Rect(Area, Background);
        DepthBuffer->Fill(65535);
        AlphaBuffer->Fill(127);
        localLights.Begin(unsigned(Frame));
        provider.schemes = provider.palettes = provider.shadows = 0;
        object.IsInLimbo = false;
        if (layer.Count() || !layer.Submit(&object, false)) return false;
        batch.frameActive = capture;
        TacticalMap->Draw_Objects(true);
        layer.Clear();
        object.IsInLimbo = true;
        return !YR::ECS::activeActorDraw && !batch.actorSources.mixed;
    };
    Pixels blank, expected, first;
    LogicalSurface->Fill_Rect(Area, Background);
    DepthBuffer->Fill(65535);
    if (!Read(*LogicalSurface, blank)) return false;
    for (int mode : {0, 1}) {
        provider.animation = mode;
        if (!draw(shot, false) || provider.schemes != 1 || provider.palettes != 1 ||
            !Read(*LogicalSurface, expected) || expected == blank || (mode && expected == first)) {
            std::fprintf(stderr,"Projectile CPU palette %d, callbacks %d/%d\n",mode,provider.schemes,provider.palettes);
            return false;
        }
        first = expected;
        if (!draw(shot, true) || provider.schemes != 1 || provider.palettes != 1 || batch.pending.size() != 1 ||
            !batch.pending.front().voxel || batch.pending.front().actorPass != ActorPass::Projectile ||
            batch.pending.front().afterWorld) {
            std::fprintf(stderr,"Projectile GPU palette %d, callbacks %d/%d draws=%zu\n",
                mode,provider.schemes,provider.palettes,batch.pending.size());
            return false;
        }
        shot.Class = nullptr;
        const bool ok = Check_Submission(device,context,raster,blank,expected,1);
        shot.Class = &bomb;
        if (!ok) return false;
    }
    provider.retireShot = &shot;
    const bool stopped = draw(shot, true) && provider.schemes == 1 && !provider.palettes && batch.pending.empty();
    shot.Class = &bomb;
    provider.retireShot = nullptr;
    if (!stopped) return false;
    for (int mode : {0, 1, 2}) {
        provider.cast = mode != 0;
        shard.IsTranslucent = mode == 2;
        if (!draw(debris, false) || provider.shadows != 1 || !Read(*LogicalSurface, expected) ||
            expected == blank || (mode && expected == first)) {
            std::fprintf(stderr,"Debris CPU mode %d, callbacks %d\n",mode,provider.shadows);
            return false;
        }
        first = expected;
        if (!draw(debris, true) || provider.shadows != 1 || batch.pending.size() != 1u + provider.cast ||
            batch.pending.back().actorPass != ActorPass::Debris || batch.pending.back().afterWorld ||
            (provider.cast && batch.pending.front().actorPass != ActorPass::Shadow)) {
            std::fprintf(stderr,"Debris mode %d, callbacks %d draws=%zu\n",mode,provider.shadows,batch.pending.size());
            return false;
        }
        debris.Class = nullptr;
        const bool ok = Check_Submission(device,context,raster,blank,expected,0);
        debris.Class = &shard;
        if (!ok) return false;
    }
    provider.hideDebris = &debris;
    if (!draw(debris, true) || provider.shadows != 1 || !batch.pending.empty()) return false;
    debris.Make_Visible();
    provider.hideDebris = nullptr;
    shard.VoxelIndex = -1;
    if (!draw(debris, true) || provider.shadows || !batch.pending.empty()) return false;
    std::puts("PASS ZBOMB palette and animation overrides, HTNKTUR debris, shadow veto, translucent body, interrupted callbacks and detached frames.");
    return true;
}

bool Check_Rocking_Ship(ID3D11Device& device, ID3D11DeviceContext& context, Dx11SpriteRaster& raster,
    HouseClass& owner, const char* vxl, const char* hva)
{
    auto type = std::make_unique<UnitTypeClass>("TESTSHIP");
    if (!Load_Part(type->Voxel, vxl, hva)) return false;
    auto bomb = std::make_unique<BulletTypeClass>("TESTBOMB");
    if (!Load_Part(bomb->Voxel, "ZBOMB.VXL", "ZBOMB.HVA")) return false;
    bomb->Flat = false;
    bomb->Color = owner.Scheme;
    BulletClass projectile;
    projectile.Class = bomb.get();
    type->Naval = true;
    type->Speed = SPEED_FLOAT;
    type->IsTurretEquipped = type->NoShadow = false;
    Vehicle unit(*type, owner);
    unit.Locomotion = static_cast<ILocomotion*>(new ShipLocomotionClass);
    unit.Locomotion->Link_To_Object(&unit);
    const auto saved = sunLight;
    auto& cell = Map[unit.Get_Cell()];
    const bool mapped = cell.IsMapped;
    cell.IsMapped = true;
    sunLight.shadows = true;
    sunLight.SetTime(10*60);
    sunLight.opacity = .45f;
    ObjectTypeClass::Clear_Voxel_Indexes();
    Pixels blank, expected;
    const auto draw = [&](bool image = false) {
        LogicalSurface->Fill_Rect(Area, Background);
        if (!Read(*LogicalSurface, blank)) return false;
        batch.frameActive = true;
        const auto savedWater = waterCamera;
        if (image) waterCamera = {0, 0, 1, 1, 1, true};
        WaterReflectionScope mirror(image ? WaterProfile::Mobile(WaterProfile::Contact::Hull, 1) : WaterProfile{0, 46});
        SpriteBatchScope sprites(LogicalSurface);
        unit.Unit_Draw_Voxel({48,40}, Area, 1200, 0, type.get());
        waterCamera = savedWater;
        return true;
    };
    std::array<unsigned,4> levelBody{}, levelShadow{};
    std::optional<VoxelLayerTransform> levelImage;
    bool initial = true;
    for (float roll : {0.f, .12f, -.25f, .45f, -.6f, 0.f}) {
        unit.AngleRotatedSideways = roll;
        unit.AngleRotatedForwards = -.3f * roll;
        if (!draw()) return false;
        if (batch.pending.size()!=2 || !batch.pending.front().voxel ||
            batch.pending.front().command.mode!=SceneRasterMode::ShadowSprite ||
            !batch.pending.back().voxel || !(batch.pending.back().command.tint & 0x80000000u)) {
            std::fprintf(stderr,"%s roll %.2f: pending=%zu, last mode=%d tint=%08x\n", vxl,
                roll,batch.pending.size(),batch.pending.empty() ? -1 : int(batch.pending.back().command.mode),
                batch.pending.empty() ? 0 : batch.pending.back().command.tint);
            return false;
        }
        const auto& shadow = batch.pending.front().voxel->projection;
        const auto& body = batch.pending.back().voxel->projection;
        if (shadow.parts.empty() || body.parts.empty()) return false;
        const auto cast = Projection_Transform(shadow.parts.front().layer);
        const auto hull = Projection_Transform(body.parts.front().layer);
        const auto direct = VoxelLayerTransform::From(body.parts.front().layer);
        if (initial) {
            levelShadow = cast;
            levelBody = hull;
            initial = false;
        } else if ((levelBody == hull) != (roll == 0) || (levelShadow == cast) != (roll == 0)) {
            std::fprintf(stderr,"%s: stale body or shadow transform at roll %.2f\n", vxl, roll);
            return false;
        }
        Flush_Sprite_Batch();
        batch.frameActive=false;
        Clear_Batch();
        // Compare against an actual software bomb blit, including edge clipping.
        const auto drop = [&] {
            projectile.Draw_Voxel(bomb->Voxel, Get_Isometric_View_Matrix(),
                {roll < 0 ? 2 : 48, 40}, Area, 0, SHAPE_ALPHA, NORMAL_LIGHT);
        };
        Pixels ship;
        if (!Read(*LogicalSurface, ship)) return false;
        drop();
        if (!Read(*LogicalSurface,expected) || expected == ship) {
            std::fprintf(stderr,"%s roll %.2f: missing reference bomb\n", vxl, roll);
            return false;
        }
        for (bool image : {false, true}) {
            if (!draw(image)) return false;
            if (image) {
                if (batch.pending.size() != 3 || !batch.pending.back().command.Hull_Image() ||
                    !batch.pending.back().voxel || batch.pending.back().voxel->projection.parts.empty()) {
                    std::fprintf(stderr, "%s roll %.2f: missing reflection, pending=%zu tint=%08x\n", vxl, roll,
                        batch.pending.size(), batch.pending.empty() ? 0 : batch.pending.back().command.tint);
                    return false;
                }
                const auto& pose = batch.pending.back().voxel->projection;
                // Z traversal can reverse with identical projected XY steps.
                const auto flipped = VoxelLayerTransform::From(pose.parts.front().layer);
                if (flipped == direct || (levelImage && (*levelImage == flipped) != (roll == 0))) {
                    std::fprintf(stderr, "%s roll %.2f: stale or unflipped image\n", vxl, roll);
                    return false;
                }
                if (!roll) levelImage = flipped;
            }
            {
                SpriteBatchScope sprites(LogicalSurface);
                drop();
            }
            // Publish without water, then replay both copies on the CPU.
            // A queued reflection must never leak into either scene.
            const unsigned draws = 3u + unsigned(image);
            if (batch.pending.size()!=draws || !(batch.pending[1].command.tint & 0x80000000u) ||
                !batch.pending.back().voxel || batch.pending.back().command.baseZ != -1 ||
                !Check_Submission(device,context,raster,blank,expected,draws)) {
                std::fprintf(stderr,"%s + bomb roll %.2f: pending=%zu\n",vxl,roll,batch.pending.size());
                return false;
            }
        }
    }
    std::printf("PASS %s: rocking hull, shadow, reflected pose, bomb and dry replay.\n", vxl);
    sunLight = saved;
    cell.IsMapped = mapped;
    ObjectTypeClass::Clear_Voxel_Indexes();
    return true;
}

bool Check_Naval_Mounts(HouseClass& owner)
{
    // Use a three-piece test ship so turret yaw and gun pitch change
    // independently. Warm the ordinary RLE entries with shadows disabled.
    auto type = std::make_unique<UnitTypeClass>("TESTMOUNT");
    if (!Load_Part(type->Voxel, "DEST.VXL", "DEST.HVA") ||
        !Load_Part(type->AuxVoxel, "HTNKTUR.VXL", "HTNKTUR.HVA") ||
        !Load_Part(type->AuxVoxel2, "HTNKBARL.VXL", "HTNKBARL.HVA")) return false;
    type->Naval = type->IsVoxel = type->IsTurretEquipped = type->NoShadow = true;
    type->Speed = SPEED_FLOAT;
    type->TurretOffset = 24;
    Vehicle ship(*type, owner);
    ship.Locomotion = static_cast<ILocomotion*>(new ShipLocomotionClass);
    ship.Locomotion->Link_To_Object(&ship);
    auto& cell = Map[ship.Get_Cell()];
    const bool mapped = cell.IsMapped, cache = UseVoxelCache;
    const auto saved = waterCamera;
    cell.IsMapped = UseVoxelCache = true;
    waterCamera = {0, 0, 1, 1, 1, true};
    ObjectTypeClass::Clear_Voxel_Indexes();
    using Pose = std::array<std::array<unsigned, 4>, 3>;
    const auto sample = [&](Pose& result, DirType facing, DirType pitch) {
        ship.SecondaryFacing.Set(facing);
        ship.BarrelPitch.Set(pitch);
        const auto draw = [&] { ship.Unit_Draw_Voxel({48,40}, Area, 1200, 0, type.get()); };
        draw();
        batch.frameActive = true;
        {
            WaterReflectionScope mirror(WaterProfile::Mobile(WaterProfile::Contact::Hull, 1));
            SpriteBatchScope sprites(LogicalSurface);
            draw();
            draw(); // A second identical ship must reuse both poses.
        }
        const auto& tail = batch.pending;
        const bool paired = tail.size() == 4 && tail[1].command.Hull_Image() && tail[3].command.Hull_Image() &&
            tail[0].voxel && tail[1].voxel && tail[0].voxel != tail[1].voxel &&
            tail[0].voxel == tail[2].voxel && tail[1].voxel == tail[3].voxel &&
            tail[1].voxel->projection.parts.size() == 3;
        if (!paired && tail.size() == 4)
            std::fprintf(stderr, "Fleet reuse: body=%d image=%d\n",
                tail[0].voxel == tail[2].voxel, tail[1].voxel == tail[3].voxel);
        if (paired) {
            const auto parts = tail.back().voxel->projection.parts;
            const bool ahead = Is_Barrel_Ahead(ship.SecondaryFacing);
            result = {Projection_Transform(parts[0].layer), Projection_Transform(parts[ahead ? 1 : 2].layer),
                Projection_Transform(parts[ahead ? 2 : 1].layer)};
        }
        Flush_Sprite_Batch();
        batch.frameActive = false;
        Clear_Batch();
        return paired;
    };
    const DirType north(DIR_N << 8), east(DIR_E << 8), raised((DIR_E << 8) - 4096);
    Pose flat{}, elevated{}, rotated{}, hot{};
    const bool ok = sample(flat, north, east) && sample(elevated, north, raised) &&
        sample(rotated, east, raised) && sample(hot, north, east) && flat == hot &&
        flat[0] == elevated[0] && flat[1] == elevated[1] && flat[2] != elevated[2] &&
        rotated[0] == elevated[0] && rotated[1] != elevated[1] && rotated[2] != elevated[2];
    ObjectTypeClass::Clear_Voxel_Indexes();
    cell.IsMapped = mapped;
    UseVoxelCache = cache;
    waterCamera = saved;
    std::printf("%s reflected naval turret, barrel pitch and warm hull.\n", ok ? "PASS" : "FAIL");
    return ok;
}

bool Check_Shadow_Reuse(ID3D11Device& device, ID3D11DeviceContext& context, Dx11SpriteRaster& raster, Vehicle& unit)
{
    auto& type = *unit.Class;
    const auto draw = [&](int step) {
        if (step == 2) type.ShadowVoxelIndex.Clear();
        type.DisableShadowCache = step == 3;
        unit.SecondaryFacing.Set(DirType((step ? DIR_S : DIR_N) << 8));
        SpriteBatchScope sprites(LogicalSurface);
        unit.Unit_Draw_Voxel({43, 38}, step == 1 ? Rect(3, 4, 80, 44) : Area, 1200, 0, &type);
    };
    ObjectTypeClass::Clear_Voxel_Indexes();
    auto storage = std::make_unique<std::array<Pixels, 4>>();
    auto& expected = *storage;
    Pixels blank;
    for (int step = 0; step < 4; ++step) {
        LogicalSurface->Fill_Rect(Area, Background);
        draw(step);
        if (!Read(*LogicalSurface, expected[step])) return false;
    }
    ObjectTypeClass::Clear_Voxel_Indexes();
    std::shared_ptr<const VoxelShadowProjection> first;
    for (int step = 0; step < 4; ++step) {
        LogicalSurface->Fill_Rect(Area, Background);
        if (!Read(*LogicalSurface, blank)) return false;
        auto& center = VoxelDrawSystem::Get_Surface_Buffer()[128 * 256 + 128];
        const auto previous = center;
        center = 0x9b;
        batch.frameActive = true;
        draw(step);
        const bool untouched = center == 0x9b;
        center = previous;
        if (!untouched || batch.pending.size() != 2 || !batch.pending.back().voxel
            || type.ShadowVoxelIndex.Count() || type.VoxelIndex.Count()
            || type.AuxVoxelIndex.Count() || type.AuxVoxel2Index.Count()) return false;
        const auto& pose = batch.pending.back().voxel->projection.shadow;
        if (!pose || !pose->contour || pose->reusable != (step != 3)) return false;
        if (step == 0) first = pose;
        if ((step < 2) != (first == pose)) return false;
        if (!Check_Submission(device, context, raster, blank, expected[step], 2)) return false;
    }
    type.DisableShadowCache = false;
    ObjectTypeClass::Clear_Voxel_Indexes();
    return true;
}

bool Check_Clipped_Unit(ID3D11Device& device, ID3D11DeviceContext& context, Dx11SpriteRaster& raster, Vehicle& unit)
{
    auto& type = *unit.Class;
    const auto draw = [&](bool hidden) {
        unit.SecondaryFacing.Set(DirType((hidden ? DIR_S : DIR_N) << 8));
        SpriteBatchScope sprites(LogicalSurface);
        unit.Unit_Draw_Voxel(hidden ? Point2D(-256, 38) : Point2D(43, 38), Area, 1200, 0, &type);
    };
    ObjectTypeClass::Clear_Voxel_Indexes();
    Pixels blank, expected;
    LogicalSurface->Fill_Rect(Area, Background);
    if (!Read(*LogicalSurface, blank)) return false;
    draw(true);
    draw(false);
    if (!Read(*LogicalSurface, expected) || expected == blank) return false;

    ObjectTypeClass::Clear_Voxel_Indexes();
    LogicalSurface->Fill_Rect(Area, Background);
    batch.frameActive = true;
    SurfaceWork work;
    auto* old = surfaceWork;
    surfaceWork = &work;
    draw(true); // First pose must survive a change of turret direction.
    draw(true); // The hot key also needs neither a body draw nor an 8-bit clear.
    surfaceWork = old;
    if (work.fill.calls || !batch.pending.empty() || type.VoxelIndex.Count() ||
        type.AuxVoxelIndex.Count() || type.AuxVoxel2Index.Count() || type.ShadowVoxelIndex.Count()) {
        std::fprintf(stderr, "Clipped vehicle unexpectedly drew on CPU (%zu fills) or queued a hidden part\n",
            work.fill.calls);
        return false;
    }
    draw(false);
    if (batch.pending.size() != 2 || !batch.pending.back().voxel ||
        !batch.pending.back().voxel->projection.shadow || !batch.pending.back().voxel->projection.shadow->contour ||
        !Check_Submission(device, context, raster, blank, expected, 2)) return false;
    ObjectTypeClass::Clear_Voxel_Indexes();
    return true;
}

bool Check_Truck_Scratch(ID3D11Device& device, ID3D11DeviceContext& context, Vehicle& unit)
{
    auto& type = *unit.Class;
    auto& index = type.VoxelIndex;
    auto* model = type.Voxel.VoxLib;
    UseVoxelCache = true;
    unit.PrimaryFacing.Set(DirType(DIR_N << 8));
    constexpr int key = 0;
    const auto draw = [&](bool hidden) {
        SpriteBatchScope sprites(LogicalSurface);
        unit.Unit_Draw_Voxel(hidden ? Point2D(-355, 570) : Point2D(43, 38), Area, 1200, 0, &type);
    };
    const auto measured = [&](bool hidden) {
        SurfaceWork work;
        auto* previous = surfaceWork;
        surfaceWork = &work;
        draw(hidden);
        surfaceWork = previous;
        return work;
    };
    ObjectTypeClass::Clear_Voxel_Indexes();
    Pixels blank, expected;
    LogicalSurface->Fill_Rect(Area, Background);
    if (!Read(*LogicalSurface, blank)) return false;
    const auto legacy = measured(true);
    if (!index[key] || index[key]->Width != 51 || index[key]->Height != 45 || legacy.blit.pixels != 51 * 45
        || legacy.fill.pixels != 51 * 45) return false;
    draw(false);
    if (!Read(*LogicalSurface, expected) || expected == blank) return false;

    // Preserve two genuinely occupied candidates for this exact hull key.
    // Only the test searches keys, since ASLR changes the bucket on each run.
    ObjectTypeClass::Clear_Voxel_Indexes();
    const int first = UnitVoxelPoseCacheCheck::Next_Collision(index, key);
    const int second = UnitVoxelPoseCacheCheck::Next_Collision(index, first);
    const Point2D anchor(128, 128);
    UnitVoxelProjection pressure(type.UseBuffer);
    const auto reserve = [&](int k) { return pressure.Reserve_Last(*model, index, k, anchor); };
    if (first < 0 || second < 0 || !pressure.Add(type.Voxel, 0, Get_Isometric_View_Matrix(), anchor,
            EightBitSurface->Get_Rect()) || !reserve(first) || !reserve(second)
        || UnitVoxelPoses.Can_Remember_Direct(index, key, *model)) return false;
    const auto* a = UnitVoxelPoses.Find_Direct(index, first, model);
    const auto* b = UnitVoxelPoses.Find_Direct(index, second, model);
    LogicalSurface->Fill_Rect(Area, Background);
    batch.frameActive = true;
    auto& center = VoxelDrawSystem::Get_Surface_Buffer()[128 * 256 + 128];
    const auto before = center;
    center = 0x9b;
    const auto cold = measured(true);
    const auto hot = measured(true);
    const bool untouched = center == 0x9b;
    center = before;
    const auto* saved = UnitVoxelPoses.Find_Direct(index, key, model);
    if (!untouched || !saved || !a || !b || !batch.pending.empty() || index.Count() || type.ShadowVoxelIndex.Count()
        || cold.blit.calls || cold.fill.calls || hot.blit.calls || hot.fill.calls
        || UnitCompositeDirtyRect != Rect(103, 99, 51, 45)
        || UnitVoxelPoses.Find_Direct(index, first, model) != a || UnitVoxelPoses.Find_Direct(index, second, model) != b) {
        std::fprintf(stderr, "PTRUCK 51x45 conflict: cold blit/fill=%zu/%zu, hot=%zu/%zu, RLE=%d\n",
            cold.blit.pixels, cold.fill.pixels, hot.blit.pixels, hot.fill.pixels, index.Count());
        return false;
    }
    // Free the primary slot and release the sprite resources. A fresh raster
    // must reproduce the first pose and shadow without touching the scratch.
    UnitVoxelPoses.Drop_Direct(index, first);
    Release_Sprite_Device();
    Dx11SpriteRaster rebuilt;
    const auto visible = measured(false);
    if (visible.blit.calls || visible.fill.calls || UnitVoxelPoses.Find_Direct(index, key, model) != saved
        || batch.pending.size() != 2 || !batch.pending.front().voxel || !batch.pending.back().voxel
        || !Check_Submission(device, context, rebuilt, blank, expected, 2)) return false;

    // A later software consumer must still get real RLE bytes and the same
    // first silhouette. Releasing the sparse key cannot invalidate its input.
    LogicalSurface->Fill_Rect(Area, Background);
    draw(false);
    Pixels actual;
    if (!index[key] || UnitVoxelPoses.Find_Direct(index, key, model)
        || !Read(*LogicalSurface, actual) || expected != actual) return false;
    ObjectTypeClass::Clear_Voxel_Indexes();

    // Rollback, owner clear, model invalidation and full reset must each permit
    // reuse of the same addresses and keys without reviving an earlier pose.
    const auto stage = [&] { return reserve(first) && reserve(second) && reserve(key); };
    const auto find = [&] { return UnitVoxelPoses.Find_Direct(index, key, model); };
    if (!stage() || !find()) return false;
    UnitVoxelPoses.Drop_Direct(index, key);
    if (find() || !reserve(key)) return false;
    index.Clear();
    if (find() || !stage()) return false;
    UnitVoxelPoses.Invalidate_Model(*model);
    if (find() || !stage()) return false;
    UnitVoxelPoses.Invalidate();
    if (find() || !reserve(first) || !reserve(second)) return false;

    // Test only. At most two table capacities of distinct keys can fit.
    // Force the bounded cache to reject another conflict, then verify that
    // the real fallback still writes the expected image and reusable RLE.
    constexpr unsigned capacity = UnitVoxelPoseCacheCheck::Pair<VoxelIndexClass>::buckets;
    unsigned inserted = 2;
    for (int k = 1; k <= 2 * int(capacity) + 1; ++k) {
        if (k == first || k == second) continue;
        if (!reserve(k)) break;
        ++inserted;
    }
    if (inserted < capacity || inserted > 2 * capacity || reserve(key)) return false;
    batch.frameActive = true;
    const auto full = measured(true);
    batch.frameActive = false;
    if (!index[key] || find() || full.blit.pixels != 51 * 45 || full.fill.pixels != 51 * 45
        || !batch.pending.empty()) return false;
    LogicalSurface->Fill_Rect(Area, Background);
    draw(false);
    if (!Read(*LogicalSurface, actual) || expected != actual) return false;
    ObjectTypeClass::Clear_Voxel_Indexes();
    if (!stage()) return false;
    CCFileClass replacement("PTRUCK.VXL");
    if (!model->Read_File(replacement, 0) || find()) return false;
    ObjectTypeClass::Clear_Voxel_Indexes();
    return true;
}

bool Check_Clipped_Shadow(ID3D11Device& device, ID3D11DeviceContext& context, Dx11SpriteRaster& raster, Vehicle& unit)
{
    // Independently position a real ground shadow inside the viewport.
    struct OffsetDrive : DriveLocomotionClass {
        Point2DStruct STDMETHODCALLTYPE Shadow_Point() override { return {88, 0}; }
    };
    unit.Locomotion.Attach(new OffsetDrive);
    unit.Locomotion->Link_To_Object(&unit);
    auto& type = *unit.Class;
    type.DisableShadowCache = true;
    const auto draw = [&] {
        SpriteBatchScope sprites(LogicalSurface);
        unit.Unit_Draw_Voxel({-44, 38}, Area, 1200, 0, &type);
    };
    Pixels blank, expected;
    LogicalSurface->Fill_Rect(Area, Background);
    if (!Read(*LogicalSurface, blank)) return false;
    draw();
    if (!Read(*LogicalSurface, expected) || expected == blank) return false;
    ObjectTypeClass::Clear_Voxel_Indexes();
    LogicalSurface->Fill_Rect(Area, Background);
    batch.frameActive = true;
    draw();
    const bool ok = batch.pending.size() == 1 && batch.pending.front().voxel &&
        batch.pending.front().voxel->projection.shadow && batch.pending.front().voxel->projection.shadow->contour &&
        Check_Submission(device, context, raster, blank, expected, 1);
    ObjectTypeClass::Clear_Voxel_Indexes();
    return ok;
}

bool Check_Full_Batch(ID3D11Device& device, ID3D11DeviceContext& context, Dx11SpriteRaster& raster, Vehicle& unit)
{
    // Cross both layer and projection slot boundaries. The last cold pose must
    // reach a different location with both depth bands and no indexed fallback.
    constexpr auto draws = 2 * Dx11VoxelRaster::MaxSlots + 1;
    const auto draw = [&](bool cold = false) {
        ObjectTypeClass::Clear_Voxel_Indexes();
        SpriteBatchScope sprites(LogicalSurface);
        for (unsigned i = 0; i < draws; ++i) {
            // Force independent snapshots in the second run so the old
            // multi-atlas test still exercises all its projection splits.
            if (cold) batch.voxelHints.fill(~0u);
            unit.Unit_Draw_Voxel({19, 38}, Area, 1200, 0, unit.Class);
        }
        if (cold) batch.voxelHints.fill(~0u);
        ObjectTypeClass::Clear_Voxel_Indexes();
        unit.Unit_Draw_Voxel({72, 38}, Area, 1200, 0, unit.Class);
    };
    Pixels expected, blank;
    auto& cell = Map[unit.Get_Cell()];
    cell.IsUnderBridge = true;
    LogicalSurface->Fill_Rect(Area, Background);
    draw();
    if (!Read(*LogicalSurface, expected)) return false;
    LogicalSurface->Fill_Rect(Area, Background);
    if (!Read(*LogicalSurface, blank)) return false;
    batch.frameActive = true;
    draw();
    if (batch.pending.size() != draws + 1 || !batch.pending[draws].voxel ||
        !batch.pending.front().voxel || batch.pending.front().voxel != batch.pending[draws-1].voxel)
        return false;
    const unsigned unique = batch.pending.front().voxel == batch.pending.back().voxel ? 1 : 2;
    if (!Check_Submission(device, context, raster, blank, expected, unique)) return false;
    LogicalSurface->Fill_Rect(Area, Background);
    batch.frameActive = true;
    draw(true);
    cell.IsUnderBridge = false;
    return batch.pending.size() == draws + 1 && batch.pending[draws].voxel
        && Check_Submission(device, context, raster, blank, expected, draws + 1);
}

// Deliberately synthetic in-memory files exercise the actual VXL/HVA
// loaders, transform sort, cache and scene queue at the engine's layer limit.
bool Check_Layer_Limit(ID3D11Device& device, ID3D11DeviceContext& context,
    Dx11SpriteRaster& raster, HouseClass& owner)
{
    constexpr unsigned count = VoxelExtraLayers::Max + 1;
    struct Column {
        int first, last;
        unsigned char run[8];
    };
    struct ModelFile {
        VoxelHeaderStruct header;
        VoxelLayerHeaderStruct layers[count];
        Column data[count];
        VoxelLayerInfoStruct info[count];
    };
    struct MotionFile {
        VoxelAnimFileHeaderStruct header;
        char names[count][MAX_VOXEL_NAME_LENGTH];
        float matrix[2][count][12];
    };
    auto model = std::make_unique<ModelFile>();
    auto motion = std::make_unique<MotionFile>();
    model->header = {VOXEL_ANIM_ID, 0, count, count, sizeof(model->data)};
    motion->header = {"test", 2, count};
    for (unsigned i = 0; i < count; ++i) {
        model->layers[i].InfoIndex = i;
        auto& info = model->info[i];
        info.StartOffset = i * sizeof(Column);
        info.EndOffset = info.StartOffset + 4;
        info.DataOffset = info.StartOffset + 8;
        info.XSize = info.YSize = info.ZSize = 1;
        info.NormalType = (i & 1) ? 0 : 4;
        info.Scale = 1;
        info.MinBounds = Vector3(-0.5f, -0.5f, -0.5f);
        info.MaxBounds = Vector3(0.5f, 0.5f, 0.5f);
        info.Transform[0] = info.Transform[5] = info.Transform[10] = 1;
        const auto color = static_cast<unsigned char>(32 + i);
        model->data[i] = info.NormalType ? Column{0, 4, {0, 1, color, 0, 1}} : Column{0, 3, {0, 1, color, 1}};
        for (unsigned frame = 0; frame < 2; ++frame) {
            auto& m = motion->matrix[frame][i];
            m[0] = m[5] = m[10] = 1;
            m[3] = float(int(i % 8) * 3 - 10);
            m[7] = float(int(i / 8) * 3 - 10);
            m[11] = float((i + frame) % 3) + (frame && i == count - 1 ? 9.0f : 0.0f);
        }
    }
    RAMFileClass vxl(model.get(), sizeof(*model)), hva(motion.get(), sizeof(*motion));
    UnitTypeClass type("DX11MAX");
    type.Voxel.VoxLib = new VoxelLibrary(vxl);
    type.Voxel.MotLib = new MotionLibrary(hva);
    if (type.Voxel.VoxLib->Load_Failed() || type.Voxel.MotLib->Load_Failed()
        || type.Voxel.VoxLib->Get_Layer_Count() != count || type.Voxel.MotLib->Get_Layer_Count() != count) return false;
    type.NoShadow = true;
    type.IsTurretEquipped = false;
    Vehicle unit(type, owner);
    const DirType north(DIR_N << 8);
    unit.PrimaryFacing.Set(north);
    UseVoxelCache = true;
    auto frames = std::make_unique<std::array<Pixels, 3>>();
    auto& [cold, hot, animated] = *frames;
    const auto draw = [&](Pixels& target, CacheStart start) {
        return Run_Pose(device, context, raster, unit, north, {43, 38}, Area,
            target, false, nullptr, nullptr, Bands::Normal, start);
    };
    if (!draw(cold, CacheStart::Cold) || !draw(hot, CacheStart::Current) || hot != cold) return false;
    unit.TotalFramesWalked = 1;
    if (!draw(animated, CacheStart::Cold) || animated == cold) return false;
    type.UseBuffer = true;
    VoxelDrawSystem::Clear_Z_Buffer();
    const bool buffered = draw(cold, CacheStart::Cold) && draw(hot, CacheStart::Current) && hot == cold;
    VoxelDrawSystem::Clear_Z_Buffer();
    ObjectTypeClass::Clear_Voxel_Indexes();
    return buffered;
}

struct AircraftProbe : AircraftClass {
    int Get_Z_Adjust() const override { return -50; } // No terrain tiles in the fixture.
};

bool Check_Aircraft_Pose()
{
    using namespace YR::ECS;
    // Independent 3x3 composition checks the transform as well as the cache
    // flags. Do not use Matrix3D rotations to construct the reference: swapping
    // pitch/bank order in the preparation helper must change the result.
    struct Rotation {
        float m[3][3];
    };
    const auto rotate = [](int axis, float angle) {
        Rotation out{{{1,0,0},{0,1,0},{0,0,1}}};
        const int a = (axis + 1) % 3, b = (axis + 2) % 3;
        const float s = float(fastmath::sin(angle)), c = float(fastmath::cos(angle));
        out.m[a][a] = out.m[b][b] = c;
        out.m[a][b] = -s;
        out.m[b][a] = s;
        return out;
    };
    const auto multiply = [](const Rotation& a, const Rotation& b) {
        Rotation out{};
        for (int row = 0; row != 3; ++row)
            for (int col = 0; col != 3; ++col)
                for (int i = 0; i != 3; ++i) out.m[row][col] += a.m[row][i] * b.m[i][col];
        return out;
    };
    const auto equal = [](const Matrix3D& actual, const Rotation& expected) {
        for (int row = 0; row != 3; ++row) {
            for (int col = 0; col != 3; ++col)
                if (!(fabsf(actual[row][col] - expected.m[row][col]) <= 0.000002f)) return false;
            if (actual[row][3] != 0.0f) return false;
        }
        return true;
    };
    struct Case {
        const char* name;
        AircraftPoseInput input;
        float pitch, bank;
        int flags;
        bool crashOrder;
    };
    const Case cases[] = {
        {"below ground", {INT_MIN,0,0,true,true,true,true,.31,.27,.19f,-.23f}, 0,0,0,false},
        {"ground boundary", {0,0,0,true,true,true,true,.31,.27,.19f,-.23f}, 0,0,0,false},
        {"pitch speed boundary", {1,0,0,false,false,true,true,.31,.27,0,0}, 0,0,0,false},
        {"level flight", {1,0,0,false,true,false,false,0,0,0,0}, 0,0,0,false},
        {"pitch only", {1,0,0,false,true,false,false,.31,.27,0,0}, .31f,0,4,false},
        {"clockwise bank", {1,0,0,false,true,true,false,.31,.27,0,0}, .31f,.27f,5,false},
        {"counterclockwise bank", {1,0,0,false,true,false,true,.31,.27,0,0}, .31f,-.27f,6,false},
        {"clockwise priority", {1,0,0,false,true,true,true,.31,.27,0,0}, .31f,.27f,5,false},
        {"zero bank", {1,0,0,false,true,true,true,-.31,0,0,0}, -.31f,0,4,false},
        {"bank without pitch", {INT_MAX,0,0,false,true,false,true,0,-.27,0,0}, 0,.27f,2,false},
        {"crash below pitch speed", {1,0,0,true,false,true,true,.31,.27,.19f,-.23f}, -.23f,.19f,-1,true},
        {"crash above pitch speed", {INT_MAX,0,0,true,true,true,true,.31,.27,.19f,-.23f}, float(-.23f + .31),.19f,-1,true}
    };
    unsigned count = 0;
    for (const auto& test : cases) for (int direction = 0; direction != 32; ++direction) {
        auto input = test.input;
        input.direction32 = direction;
        input.facingRadians = float(direction * (2.0 * M_PI / 32.0));
        const auto yaw = rotate(2, input.facingRadians);
        const auto pitch = rotate(1, test.pitch), bank = rotate(0, test.bank);
        const auto expected = test.crashOrder ? multiply(multiply(yaw, bank), pitch) :
            multiply(multiply(yaw, pitch), bank);
        for (int seed : {0, 0x400, -1}) {
            const auto actual = Prepare_Aircraft_Pose(input, seed);
            const int key = test.flags == -1 ? -1 : seed | (direction * 8) | test.flags;
            if (actual.key != key || !equal(actual.matrix, expected)) {
                std::fprintf(stderr, "FAIL aircraft pure pose: %s direction=%d seed=%d key=%d expected=%d\n",
                    test.name, direction, seed, actual.key, key);
                return false;
            }
            ++count;
        }
    }
    // A nonidentity, translated slope catches an accidental replacement by yaw
    // or mutation of the captured slope. -1 must bypass the packed-key shifts.
    Matrix3D slope(true);
    slope.Rotate_X(.23f);
    slope.Rotate_Y(-.17f);
    slope.Translate(7,-11,13);
    for (int direction = 0; direction != 32; ++direction) for (int ramp : {0,1,19}) {
        const float facing = float(direction * (2.0 * M_PI / 32.0));
        Rotation base{};
        for (int row = 0; row != 3; ++row)
            for (int col = 0; col != 3; ++col) base.m[row][col] = slope[row][col];
        const auto expected = multiply(base, rotate(2, facing));
        for (int seed : {0,31,0x1fff,-1}) {
            const auto actual = Prepare_Aircraft_Shadow_Pose(slope, ramp, direction, facing, seed);
            const int key = seed == -1 ? -1 : 32 * (ramp + seed * 64) + direction;
            Matrix3D unshifted = actual.matrix;
            for (int row = 0; row != 3; ++row) {
                if (actual.matrix[row][3] != slope[row][3]) return false;
                unshifted[row][3] = 0;
            }
            if (actual.key != key || !equal(unshifted, expected)) {
                std::fprintf(stderr, "FAIL aircraft pure shadow pose: direction=%d ramp=%d seed=%d\n",
                    direction, ramp, seed);
                return false;
            }
            ++count;
        }
    }
    std::printf("PASS %u aircraft pure pose/shadow matrices and cache keys, height and pitch-speed boundaries.\n", count);
    return true;
}

bool Check_World_Model(ID3D11Device& device, ID3D11DeviceContext& context, Dx11SpriteRaster& raster,
    TechnoClass& object, VoxelDataStruct& model, VoxelIndexClass& cache)
{
    const bool aircraft = object.Fetch_RTTI() == RTTI_AIRCRAFT;
    const auto layers = model.VoxLib->Get_Layer_Count();
    const Matrix3D first = Get_Isometric_View_Matrix();
    Matrix3D tilted = first;
    tilted.Rotate_Z(1.2f);
    tilted.Rotate_Y(-0.35f);
    const auto draw = [&](int key, int frame, const Matrix3D& matrix, const Point2D& point,
                          const Rect& clip, int light, unsigned short tint, ShapeFlags_Type negflags = SHAPE_NORMAL) {
        if (aircraft) {
            static_cast<AircraftClass&>(object).Draw_A_VXL(model, frame, key, &cache, clip, point,
                matrix, light, negflags, tint);
        } else {
            object.Draw_Voxel(model, frame, key, &cache, clip, point, matrix, light, tint, negflags);
        }
    };
    enum class Start { Cold, Direct, Offscreen, Collision, Recovery, Special, Rle };
    const auto check = [&](int key, Start start, Point2D point, Rect clip, int light, unsigned short tint) {
        const bool hot = start != Start::Cold;
        ObjectTypeClass::Clear_Voxel_Indexes();
        batch.frameActive = false;
        const Point2D firstPoint(start == Start::Offscreen ? -256 : 42, 36);
        if (hot) draw(key, 0, first, firstPoint, Area, 1000, 0);
        const auto* entry = hot ? cache[key] : nullptr;
        if (hot && (!entry || !UnitVoxelPoses.Find(*entry, model.VoxLib))) return false;
        const int bottom = clip.Y + (hot ? point.Y + entry->Y + entry->Height : clip.Height);
        const int z = DepthBuffer->Get_Scroll_Delta(bottom - 1) + object.Get_Z_Adjust();
        for (int y = 0; y < Height; ++y) {
            for (int x = 0; x < Width; ++x) {
                const int threshold = z / 3 * 3 - (bottom - 1 - y) / 3;
                const int depth = x % 5 == 0 ? 0 : x % 5 == 1 ? 0xffff : threshold + x % 3 - 1;
                DepthBuffer->Set(DepthBuffer->Get_Buffer_Offset({x, y}), 1, depth);
                AlphaBuffer->Set(AlphaBuffer->Get_Buffer_Offset({x, y}), 1, x % 2 ? 127 : 255);
            }
        }
        Pixels blank, expected, special;
        LogicalSurface->Fill_Rect(Area, Background);
        if (!Read(*LogicalSurface, blank)) return false;
        const auto initialOffset = object.SinkingYOffset;
        draw(key, 1, tilted, point, clip, light, tint);
        const auto expectedOffset = object.SinkingYOffset;
        object.SinkingYOffset = initialOffset;
        if (!Read(*LogicalSurface, expected) || expected == blank) return false;
        if (start == Start::Special) {
            LogicalSurface->Fill_Rect(Area, Background);
            draw(key, 1, tilted, point, clip, light, tint, SHAPE_ALPHA);
            if (!Read(*LogicalSurface, special) || special == blank) return false;
        }

        // Cold draws must project without generating a CPU image or RLE entry.
        // Hot draws must use the first pose even though the matrix has changed.
        if (start != Start::Rle) ObjectTypeClass::Clear_Voxel_Indexes();
        if (UnitVoxelPoses.Find_Direct(cache, key, model.VoxLib)) return false;
        if (start == Start::Offscreen) {
            LogicalSurface->Fill_Rect(Area, Background);
            batch.frameActive = true;
            draw(key, 0, first, firstPoint, Area, 1000, 0);
            Pixels unchanged;
            if (!batch.pending.empty() || cache.Count() || !UnitVoxelPoses.Find_Direct(cache, key, model.VoxLib)
                || !Read(*LogicalSurface, unchanged) || unchanged != blank) return false;
            batch.frameActive = false;
        }
        const bool recover = start == Start::Recovery || start == Start::Special;
        if (start == Start::Direct || start == Start::Collision || recover) {
            Pixels firstExpected;
            LogicalSurface->Fill_Rect(Area, Background);
            draw(-1, 0, first, {42, 36}, Area, 1000, 0);
            if (!Read(*LogicalSurface, firstExpected)) return false;
            LogicalSurface->Fill_Rect(Area, Background);
            batch.frameActive = true;
            draw(key, 0, first, {42, 36}, Area, 1000, 0);
            if (!UnitVoxelPoses.Find_Direct(cache, key, model.VoxLib) || cache.Count()
                || !Check_Submission(device, context, raster, blank, firstExpected, 1)) return false;
        }
        if (start == Start::Collision) {
            const int other = UnitVoxelPoseCacheCheck::Next_Collision(cache, key);
            const int full = UnitVoxelPoseCacheCheck::Next_Collision(cache, other);
            if (other < 0 || full < 0 || !UnitVoxelPoses.Can_Remember_Direct(cache, other, *model.VoxLib))
                return false;
            const auto* original = UnitVoxelPoses.Find_Direct(cache, key, model.VoxLib);
            Pixels tiltedExpected;
            LogicalSurface->Fill_Rect(Area, Background);
            draw(-1, 1, tilted, point, clip, light, tint);
            if (!Read(*LogicalSurface, tiltedExpected) || tiltedExpected == blank) return false;
            LogicalSurface->Fill_Rect(Area, Background);
            batch.frameActive = true;
            draw(other, 1, tilted, point, clip, light, tint);
            const auto* second = UnitVoxelPoses.Find_Direct(cache, other, model.VoxLib);
            if (!second || second == original || cache.Count() || batch.pending.size() != 1
                || !batch.pending.front().voxel || UnitVoxelPoses.Can_Remember_Direct(cache, full, *model.VoxLib)
                || !Check_Submission(device, context, raster, blank, tiltedExpected, 1)) return false;
            // A third key must still take the real RLE path. Neither of the
            // two earlier draws has backing pixels that can be discarded.
            LogicalSurface->Fill_Rect(Area, Background);
            batch.frameActive = true;
            draw(full, 1, tilted, point, clip, light, tint);
            batch.frameActive = false;
            Pixels fallback;
            if (!cache[full] || UnitVoxelPoses.Find_Direct(cache, full, model.VoxLib)
                || !batch.pending.empty() || !Read(*LogicalSurface, fallback)
                || fallback != tiltedExpected || UnitVoxelPoses.Find_Direct(cache, key, model.VoxLib) != original
                || UnitVoxelPoses.Find_Direct(cache, other, model.VoxLib) != second) return false;
            // The cached blitter uses the unclipped entry bottom for depth.
            // Compare like for like using the third key's real cached image.
            LogicalSurface->Fill_Rect(Area, Background);
            draw(full, 0, first, point, clip, light, tint);
            if (!Read(*LogicalSurface, tiltedExpected) || tiltedExpected == blank) return false;
            Release_Sprite_Device();
            LogicalSurface->Fill_Rect(Area, Background);
            batch.frameActive = true;
            draw(other, 0, first, point, clip, light, tint);
            if (cache[other] || batch.pending.size() != 1 || !batch.pending.front().voxel
                || !Check_Submission(device, context, raster, blank, tiltedExpected, 1)) return false;
        }
        if (recover) {
            // Disable capture or request a nonstandard blitter between same-key
            // draws. Fallback must keep A and allow the next GPU draw to reuse A.
            LogicalSurface->Fill_Rect(Area, Background);
            batch.frameActive = start == Start::Special;
            draw(key, 1, tilted, point, clip, light, tint, start == Start::Special ? SHAPE_ALPHA : SHAPE_NORMAL);
            batch.frameActive = false;
            Pixels fallback;
            entry = cache[key];
            if (!entry || !Read(*LogicalSurface, fallback)
                || fallback != (start == Start::Special ? special : expected)) return false;
        }
        LogicalSurface->Fill_Rect(Area, Background);
        auto& center = VoxelDrawSystem::Get_Surface_Buffer()[128 * 256 + 128];
        const auto before = center;
        center ^= 0xff;
        batch.frameActive = true;
        draw(key, 1, tilted, point, clip, light, tint);
        const bool untouched = center == (before ^ 0xff);
        center = before;
        const bool rle = start == Start::Rle || recover;
        if (!untouched || object.SinkingYOffset != expectedOffset || cache.Count() != int(rle || start == Start::Collision) || (rle && cache[key] != entry)
            || batch.pending.size() != 1 || !batch.pending.front().voxel) return false;
        const auto& queued = *batch.pending.front().voxel;
        const auto& projection = queued.projection;
        if (queued.layerCount != layers || !projection.indexTranslation.empty()
            || queued.rawSize != model.VoxLib->Get_Data_Size()
            || projection.parts.size() != unsigned(layers > 1)
            || (layers > 1 && projection.parts.front().extra.count + 1 != layers)) return false;
        const auto& firstLayer = layers > 1 ? projection.parts.front().layer : projection;
        if (firstLayer.depth.enabled != bool(object.Techno_Type_Class()->UseBuffer)) return false;
        const auto& cmd = batch.pending.front().command;
        if (hot) {
            for (int y = 0; y < cmd.height; ++y) {
                if (batch.rows[cmd.firstRow + y].baseZ != z / 3 * 3 - (bottom - 1 - cmd.y - y) / 3) return false;
            }
        }
        return Check_Submission(device, context, raster, blank, expected, 1);
    };
    if (!check(-1, Start::Cold, {44, 38}, Area, 1200, 0)
        || !check(0, Start::Cold, {9, 7}, {5, 4, 78, 65}, 775, 0x0421)
        || !check(0, Start::Direct, {71, 57}, {3, 6, 75, 62}, 1200, 0x0821)
        || !check(0, Start::Offscreen, {45, 37}, Area, 950, 0x0401)
        || !check(0, Start::Collision, {45, 37}, Area, 950, 0x0401)
        || !check(0, Start::Recovery, {71, 57}, {3, 6, 75, 62}, 1200, 0x0821)
        || !check(0, Start::Special, {45, 37}, Area, 950, 0)
        || !check(0, Start::Rle, {45, 37}, Area, 950, 0)
        || !check(0, Start::Rle, {71, 57}, {3, 6, 75, 62}, 1200, 0x0821)) {
        std::fprintf(stderr, "Direct %s projection failed (%u layers, %zu pending)\n",
            aircraft ? "aircraft" : "building", layers, batch.pending.size());
        return false;
    }
    const_cast<TechnoTypeClass*>(object.Techno_Type_Class())->UseBuffer = true;
    VoxelDrawSystem::Clear_Z_Buffer();
    if (!check(-1, Start::Cold, {44, 38}, Area, 1200, 0x0401)
        || !check(0, Start::Direct, {45, 37}, Area, 950, 0)
        || !check(0, Start::Recovery, {71, 57}, {3, 6, 75, 62}, 1200, 0x0821)
        || !check(0, Start::Rle, {45, 37}, Area, 950, 0)) {
        std::fputs("UseBuffer world model mismatch\n", stderr);
        return false;
    }
    const_cast<TechnoTypeClass*>(object.Techno_Type_Class())->UseBuffer = false;
    VoxelDrawSystem::Clear_Z_Buffer();
    object.BeingWarpedOut = true;
    if (!aircraft) static_cast<BuildingClass&>(object).Class->DoubleThick = true;
    if (!check(0, Start::Cold, {44, 38}, Area, 1200, 0x0210)
        || !check(0, Start::Direct, {45, 37}, Area, 950, 0)) return false;
    object.BeingWarpedOut = false;
    object.WarpingOut = true;
    if (!check(0, Start::Rle, {45, 37}, Area, 950, 0)) return false;
    object.WarpingOut = false;
    object.House->IsPlayerControl = true;
    object.Disguised = true;
    object.DisguiseCreationFrame = Frame;
    if (!check(0, Start::Cold, {44, 38}, Area, 1200, 0)
        || !check(0, Start::Direct, {45, 37}, Area, 950, 0)) return false;
    object.Disguised = false;
    object.House->IsPlayerControl = false;
    object.IsSinking = true;
    object.SinkingYOffset = 0;
    if (!check(-1, Start::Cold, {44, 38}, Area, 1200, 0) || object.SinkingYOffset <= 0) return false;
    object.SinkingYOffset = TacticalMap->TacPixelY + 38;
    if (!check(0, Start::Cold, {44, 38}, Area, 1200, 0)
        || !check(0, Start::Rle, {44, 38}, Area, 1200, 0)) return false;
    object.SinkingYOffset = 0;
    object.IsSinking = false;
    // A missing side record must defer to the surviving RLE entry.
    UnitVoxelPoses.Invalidate_Model(*model.VoxLib);
    batch.frameActive = true;
    {
        SpriteBatchScope sprites(LogicalSurface);
        draw(0, 1, tilted, {43, 38}, Area, 1000, 0);
    }
    const bool fallback = batch.pending.size() == 1 && !batch.pending.front().voxel;
    Flush_Sprite_Batch();
    batch.frameActive = false;
    Clear_Batch();
    ObjectTypeClass::Clear_Voxel_Indexes();
    return fallback;
}

// Compare the final visible VXL pass with the frozen building alone. No
// body SHP masks a missing barrel, an invalid Z offset or a stale pose.
// Use the real building light, mask and depth buffer. Compare to the disk
// alone so the test cannot pass just because the ground spot is visible.
bool Check_Beam(ID3D11Device& device, ID3D11DeviceContext& context,
    Dx11SpriteRaster& raster, HouseClass& owner)
{
    BuildingTypeClass type("LIGHT");
    type.Size = BSIZE_44;
    BuildingClass b;
    b.Class = &type;
    b.House = &owner;
    b.IsOn = b.IsActive = true;
    b.IsInLimbo = b.IsFogged = b.Deactivated = false;
    b.Strength = 100;
    b.Cloak = UNCLOAKED;
    b.PositionCoord = Coord(1664,1664,0);
    BuildingLightClass lamp;
    lamp.Owner = &b;
    lamp.Behavior = LIGHT_BEHAVIOR_SWEEP;
    lamp.PositionCoord = Coord(940,940,0);
    CellClass nearCell, farCell;
    const auto play = Map.PlayRect;
    Map.PlayRect = Rect(0,0,4,10);
    const auto setup = [](CellClass& cell, int i) {
        cell.Set_CellID(Cell(i,i));
        cell.IsMapped = true;
        auto& slot = Map.Array[i+i*MAP_CELL_H];
        auto* old = slot;
        slot = &cell;
        return old;
    };
    auto* p1 = setup(nearCell,6);
    auto* p2 = setup(farCell,3);
    const int oldX = TacticalMap->TacPixelX, oldY = TacticalMap->TacPixelY;
    const auto scroll = DepthBuffer->Get_Scroll();
    const auto fps = FPSCounter::CurrentFrameRate;
    FPSCounter::CurrentFrameRate = 60;
    SpotLightClass::One_Time();
    TacticalMap->TacPixelX = -48;
    TacticalMap->TacPixelY = 94;
    DepthBuffer->Set_Scroll(ZBUFFER_MAX);
    TacticalRect = Rect(3,2,90,76);
    auto buffers = std::make_unique<std::array<Pixels,4>>();
    auto& [blank,disk,expected,actual] = *buffers;
    const auto clear = [] {
        LogicalSurface->Fill_Rect(Area,0x1082);
        DepthBuffer->Fill(ZBUFFER_MAX-40);
        AlphaBuffer->Fill(127);
    };
    const auto draw = [&] { lamp.Draw_It({0,0},TacticalRect); };
    // Reuse the two mapped cells for a vertical weapon beam. Exercise the
    // real Draw_It entry point as well as the standalone line primitive.
    {
        // Give all five falloff samples enough contrast to survive RGB565.
        const auto clearLaser = [&] {
            clear();
            LogicalSurface->Fill_Rect(Area,0xffff);
        };
        clearLaser();
        if (!Read(*LogicalSurface,blank)) return false;
        const RGBClass black(0,0,0);
        LaserDrawClass laser(b.PositionCoord,lamp.PositionCoord,0,true,black,black,black,10,false,true,1.f,0.f);
        laser.Thickness = 6;
        laser.Draw_It();
        if (!Read(*LogicalSurface,expected)) return false;
        // The two cells project onto x=48 plus TacticalRect.X. Radius 6
        // covers 11 pixels, with only the center fully opaque.
        const int center = 48 + TacticalRect.X;
        const auto pixel = [&](int x) { return expected[55*Width+x] & 65535u; };
        for (int x = 0; x < Width; ++x) {
            const int distance = std::abs(x-center);
            const auto color = pixel(x);
            const bool valid = distance >= laser.Thickness ? color == 0xffffu :
                distance == 0 ? color == 0 :
                color == pixel(2*center-x) && color < 0xffffu && color > pixel(center+distance-1);
            if (!valid) {
                std::fprintf(stderr,"Invalid laser falloff at x=%d, color=%04x\n",x,color);
                return false;
            }
        }
        clearLaser();
        batch.frameActive = true;
        {
            PrimitiveBatchScope prim(LogicalSurface);
            SpriteBatchScope sprites(LogicalSurface);
            laser.Draw_It();
        }
        if (!Check_Submission(device,context,raster,blank,expected,0)) return false;
        clearLaser();
        laser.IsHouseColor = true;
        laser.Draw_It();
        if (!Read(*LogicalSurface,actual) || actual != expected) return false;
        clearLaser();
        laser.BlinkState = true;
        laser.Draw_It();
        if (!Read(*LogicalSurface,actual) || actual != blank) return false;
        std::puts("PASS IsLaser black core, custom and house width, blink and GPU replay.");
    }
    clear();
    if (!Read(*LogicalSurface,blank)) return false;
    const auto height = type.Defence.StartHeight;
    type.Defence.StartHeight = 0;
    draw();
    if (!Read(*LogicalSurface,disk) || disk == blank) return false;
    type.Defence.StartHeight = height;
    clear();
    draw();
    if (!Read(*LogicalSurface,expected)) return false;
    int left = 0, right = 0;
    for (int i = 0; i < Width*Height; ++i) {
        if (expected[i] == disk[i]) continue;
        if ((expected[i] >> 16) != (disk[i] >> 16) || i/Width >= 78) return false;
        if (i/Width >= 36 && i/Width < 70) {
            if (i%Width < 51) ++left;
            if (i%Width > 51) ++right;
        }
    }
    if (left < 30 || right < 30) {
        std::fprintf(stderr,"Missing spotlight edges, left %d right %d\n",left,right);
        return false;
    }
    clear();
    DepthBuffer->Fill(0);
    draw();
    if (!Read(*LogicalSurface,actual)) return false;
    for (int i = 0; i < Width*Height; ++i) if (actual[i] != (disk[i]&65535)) return false;
    clear();
    batch.frameActive = true;
    {
        PrimitiveBatchScope prim(LogicalSurface);
        SpriteBatchScope sprites(LogicalSurface);
        draw();
    }
    if (!Check_Submission(device,context,raster,blank,expected,0)) return false;
    SpotLightClass::Clear_All();
    FPSCounter::CurrentFrameRate = fps;
    DepthBuffer->Set_Scroll(scroll);
    TacticalRect = Area;
    TacticalMap->TacPixelX = oldX;
    TacticalMap->TacPixelY = oldY;
    Map.Array[6+6*MAP_CELL_H] = p1;
    Map.Array[3+3*MAP_CELL_H] = p2;
    Map.PlayRect = play;
    std::puts("PASS spotlight disk, two beam edges, dark ground, clipping, foreground Z and GPU replay.");
    return true;
}

bool Check_Fogged_Turret(ID3D11Device& device, ID3D11DeviceContext& context,
    Dx11SpriteRaster& raster, HouseClass& owner)
{
    BuildingTypeClass type("FOGTURRET");
    if (!Load_Part(type.AuxVoxel, "HTNKTUR.VXL", "HTNKTUR.HVA") ||
        !Load_Part(type.AuxVoxel2, "HTNKBARL.VXL", "HTNKBARL.HVA")) return false;
    type.IsTurretAnimAVoxel = true;
    type.AnimData[BANIM_TURRET].Location = {3,-5};
    type.AnimData[BANIM_TURRET].ZAdjust = -48;
    BuildingClass building;
    building.Class = &type;
    building.House = &owner;
    building.Cloak = UNCLOAKED;
    building.PositionCoord = Coord(128,128,0);
    CellClass cell;
    auto* previous = Map.Array[0];
    Map.Array[0] = &cell;
    cell.Set_CellID(Cell(0,0));
    cell.IsMapped = cell.IsFogged = true;
    cell.Brightness = 1000;
    const auto oldWindow = MainWindow;
    const bool oldFog = Scen->Special.IsFogOfWar, oldCache = UseVoxelCache;
    const int oldX = TacticalMap->TacPixelX, oldY = TacticalMap->TacPixelY;
    MainWindow = HWND_MESSAGE;
    Scen->Special.IsFogOfWar = true;
    UseVoxelCache = false;
    auto buffers = std::make_unique<std::array<Pixels,3>>();
    auto& [blank,expected,actual] = *buffers;
    const auto clear = [&]() {
        LogicalSurface->Fill_Rect(Area,Background);
        DepthBuffer->Fill(0xffff);
        AlphaBuffer->Fill(255);
    };
    const auto compare = [&](const Rect& clip, unsigned draws) {
        clear();
        Draw_Fogged_Objects(clip);
        if (!Read(*LogicalSurface,actual) || actual != expected) {
            std::fprintf(stderr,"Fogged turret CPU mismatch, blank=%d\n",actual==blank);
            return false;
        }
        clear();
        batch.frameActive = true;
        {
            SpriteBatchScope capture(LogicalSurface);
            Draw_Fogged_Objects(clip);
        }
        if (batch.pending.size() != draws) {
            std::fprintf(stderr,"Fogged turret expected %u draws, got %zu\n",draws,batch.pending.size());
            return false;
        }
        return Check_Submission(device,context,raster,blank,expected,0);
    };
    for (int i = 0; i < 3; ++i) {
        const bool barrelOnly = i == 2;
        type.IsTurretAnimAVoxel = !barrelOnly;
        type.IsBarrelAnimAVoxel = barrelOnly;
        type.VoxelBarrelScale = 1;
        type.VoxelBarrelOffsetToBuildingPivotPoint = Point3D(0,0,0);
        type.VoxelBarrelOffsetToRotatePivotPoint = Point3D(0,0,0);
        type.VoxelBarrelOffsetToPitchPivotPoint = Point3D(0,0,0);
        type.UseBuffer = i == 1;
        const unsigned draws = barrelOnly ? 1 : 2;
        const Rect clip = i ? Rect(35,8,42,31) : Area;
        const Point2D anchor(43,38);
        building.IsFogged = false;
        building.PrimaryFacing.Set(DirType((i ? DIR_E : DIR_W) << 8));
        building.BarrelPitch.Set(DirType(i * 2048));
        building.TurretRecoil.State = building.BarrelRecoil.State = i == 1;
        building.TurretRecoil.TravelSoFar = 2;
        building.BarrelRecoil.TravelSoFar = 3;
        clear();
        if (!Read(*LogicalSurface,blank)) return false;
        FrozenTurret probe;
        building.Draw_Voxel_Turret({0,0},RECT_NONE,0,&probe);
        ComPtr<IStream> truncated;
        STATSTG stat{};
        if (probe.parts.size() != draws || FAILED(CreateStreamOnHGlobal(nullptr,TRUE,truncated.GetAddressOf()))
            || FAILED(probe.Save(truncated.Get())) || FAILED(truncated->Stat(&stat,STATFLAG_NONAME))
            || !stat.cbSize.QuadPart) return false;
        --stat.cbSize.QuadPart;
        if (FAILED(truncated->SetSize(stat.cbSize)) || FAILED(truncated->Seek({},STREAM_SEEK_SET,nullptr))
            || SUCCEEDED(probe.Load(truncated.Get())) || !probe.parts.empty()) return false;
        {
            FoggedObjectClass hidden(&building,false);
            Draw_Fogged_Objects(clip);
            if (!Read(*LogicalSurface,actual) || actual != blank) return false;
        }
        building.IsFogged = false;
        building.Draw_Voxel_Turret(anchor - clip.Top_Left(),clip,0,nullptr);
        if (!Read(*LogicalSurface,expected) || blank == expected) return false;
        ComPtr<IStream> stream;
        {
            TacticalMap->TacPixelX = 700;
            TacticalMap->TacPixelY = 500;
            clear();
            FoggedObjectClass frozen(&building,true);
            if (!Read(*LogicalSurface,actual) || actual != blank) return false;
            TacticalMap->TacPixelX = -anchor.X;
            TacticalMap->TacPixelY = -anchor.Y;
            building.PrimaryFacing.Set(DirType(DIR_S << 8));
            building.BarrelPitch.Set(DirType(0));
            VoxelDrawSystem::Clear_Buffer();
            ObjectTypeClass::Clear_Voxel_Indexes();
            if (!compare(clip,draws) || FAILED(CreateStreamOnHGlobal(nullptr,TRUE,stream.GetAddressOf()))
                || FAILED(frozen.Save(stream.Get(),FALSE))) return false;
        }
        clear();
        Draw_Fogged_Objects(Area);
        if (!Read(*LogicalSurface,actual) || actual != blank) return false;
        FoggedObjectClass restored;
        if (FAILED(stream->Seek({},STREAM_SEEK_SET,nullptr)) || FAILED(restored.Load(stream.Get()))
            || FAILED(Swizzler.Here_I_Am(reinterpret_cast<SwizzleID>(&owner),&owner))
            || FAILED(Swizzler.Here_I_Am(reinterpret_cast<SwizzleID>(&type),&type))
            || FAILED(Swizzler.Reset()) || !compare(clip,draws)) return false;
    }
    MainWindow = oldWindow;
    UseVoxelCache = oldCache;
    Scen->Special.IsFogOfWar = oldFog;
    TacticalMap->TacPixelX = oldX;
    TacticalMap->TacPixelY = oldY;
    Map.Array[0] = previous;
    Tactical::DirtyAreas.Clear();
    std::puts("PASS frozen building VXL turret, barrel order, pitch, recoil, off-camera capture, clips, save/load and GPU replay.");
    return true;
}

// Exercise the actual aircraft dispatch, including the nested payload.
// Record the body before rasterization so a second locomotor offset cannot
// be hidden by clipping or by a previously cached voxel image.
bool Check_Aircraft_Origin(AircraftTypeClass& type, HouseClass& owner)
{
    using YR::ECS::activeActorDraw;
    using YR::ECS::ActorPass;
    struct Bob : DriveLocomotionClass {
        int calls = 0;
        Point2DStruct STDMETHODCALLTYPE Draw_Point() override { ++calls; return {3, -5}; }
        boolean STDMETHODCALLTYPE Is_To_Have_Shadow() override { return false; }
        Matrix3DStruct STDMETHODCALLTYPE Draw_Matrix(int*) override { return {}; }
        Matrix3DStruct STDMETHODCALLTYPE Shadow_Matrix(int*) override { return {}; }
    };
    struct Carrier : AircraftProbe {
        mutable Point2D body{-1, -1};
        mutable int draws = 0;
        mutable bool bound = true;
        void Draw_Voxel(const VoxelDataStruct&, int, int, VoxelIndexClass*, const Rect&,
            const Point2D& point, const Matrix3D&, int, unsigned short, ShapeFlags_Type) const override {
            ++draws;
            body = point;
            bound &= activeActorDraw && activeActorDraw->pass == ActorPass::Body;
        }
    } carrier;
    struct Payload : AircraftProbe {
        mutable Point2D anchor{-1, -1};
        mutable int draws = 0;
        AircraftClass* transfer{};
        mutable bool bound = true;
        void Draw_It(const Point2D& point, const Rect&) const override {
            anchor = point;
            ++draws;
            bound &= activeActorDraw && activeActorDraw->pass == ActorPass::Payload;
            if (transfer) transfer->House = nullptr;
        }
    } cargo;
    const bool voxel = type.IsVoxel, carryall = type.IsCarryall;
    type.IsVoxel = type.IsCarryall = true;
    carrier.Class = cargo.Class = &type;
    carrier.House = cargo.House = &owner;
    carrier.Cloak = UNCLOAKED;
    carrier.PositionCoord = Coord(1664, 1664, 256);
    auto* bob = new Bob;
    carrier.Locomotion.Attach(bob);
    bob->Link_To_Object(&carrier);
    CellClass tile;
    tile.CellID = Cell(6, 6);
    tile.Height = tile.Ramp = 0;
    tile.IsUnderBridge = false;
    auto& slot = Map.Array[6 + 6 * MAP_CELL_W];
    auto* old = slot;
    slot = &tile;
    const int count = TacticalMap->SelectableCount;
    const auto saved = Tactical::SelectableObjects[0];
    TacticalMap->SelectableCount = 0;
    carrier.Cargo.Attach(&cargo);
    // A nested payload draw can invalidate the current owner. No carrier
    // shadow, selection or body may use that pre-callback sample.
    cargo.transfer = &carrier;
    carrier.Draw_It({40, 30}, TacticalRect);
    const bool retired = !carrier.House && !carrier.draws && !TacticalMap->SelectableCount &&
        cargo.draws == 1 && !activeActorDraw;
    cargo.transfer = nullptr;
    carrier.House = &owner;
    cargo.draws = bob->calls = 0;
    carrier.Draw_It({40, 30}, TacticalRect);
    const Point2D expected(43, 25);
    const auto& hit = Tactical::SelectableObjects[0];
    const bool attached = bob->calls == 1 && cargo.draws == 1 && carrier.draws == 1 &&
        carrier.body == expected && cargo.anchor == expected && TacticalMap->SelectableCount == 1 &&
        hit.Object == &carrier && hit.Position == expected + Point2D(TacticalMap->TacPixelX, TacticalMap->TacPixelY);
    const bool detached = carrier.Cargo.Detach_Object() == &cargo;
    TacticalMap->SelectableCount = 0;
    carrier.Draw_It({41, 31}, TacticalRect);
    const bool solo = bob->calls == 2 && cargo.draws == 1 && carrier.draws == 2 &&
        carrier.body == Point2D(44, 26) && carrier.Position.Z == 256 && !carrier.IsOnBridge;
    TacticalMap->SelectableCount = count;
    Tactical::SelectableObjects[0] = saved;
    slot = old;
    type.IsVoxel = voxel;
    type.IsCarryall = carryall;
    if (!retired || !carrier.bound || !cargo.bound || activeActorDraw || !attached || !detached || !solo) {
        std::fprintf(stderr, "Aircraft anchor mismatch: attached=%d detached=%d solo=%d offsets=%d body=%d cargo=%d\n",
            attached, detached, solo, bob->calls, carrier.draws, cargo.draws);
        return false;
    }
    std::puts("PASS aircraft body, cargo and selection share a single draw offset, including same-frame detach.");
    return true;
}

// Both native traversals must publish the board after all world draws.
template<class Actor, class Render>
bool Check_Selected_Actor(TechnoTypeClass& type, Actor& carrier, LayerType target, Render render)
{
    ActorMarkerShapes markers(true);
    const auto* pips = ObjectTypeClass::PipShapes;
    const auto* selection = ObjectTypeClass::SelectShapes;
    const auto* pips2 = ObjectTypeClass::Pip2Shapes;
    const auto window = TacticalDimensions;
    const auto strength = type.MaxStrength;
    const auto rounds = type.MaxAmmo;
    const auto scale = type.PipScale;
    const auto delta = type.PixelSelectionBracketDelta;
    const auto passengers = type.MaxPassengers;
    const auto yellow = Rule->ConditionYellow, red = Rule->ConditionRed;
    ObjectTypeClass::PipShapes = ObjectTypeClass::SelectShapes = ObjectTypeClass::Pip2Shapes = &markers.file;
    TacticalDimensions = Area;
    type.MaxStrength = 100;
    type.MaxAmmo = 8;
    type.PipScale = PIPSCALE_AMMO;
    type.MaxPassengers = type.PixelSelectionBracketDelta = 0;
    Rule->ConditionYellow = 0.5;
    Rule->ConditionRed = 0.25;
    carrier.Group = -1;
    carrier.IsInLimbo = false;
    carrier.IsSelected = carrier.IsDown = carrier.IsOwnedByPlayer = true;
    carrier.Strength = 47;
    carrier.Ammo = 3;
    auto& layer = DisplayClass::Layer[target];
    const bool submitted = layer.Submit(&carrier, false);
    const bool ok = submitted && render(false, 11) && render(true, 11);
    if (submitted) layer.Clear();
    carrier.IsInLimbo = true;
    carrier.IsSelected = carrier.IsDown = false;
    type.MaxStrength = strength;
    type.MaxAmmo = rounds;
    type.PipScale = scale;
    type.PixelSelectionBracketDelta = delta;
    type.MaxPassengers = passengers;
    Rule->ConditionYellow = yellow;
    Rule->ConditionRed = red;
    TacticalDimensions = window;
    ObjectTypeClass::PipShapes = pips;
    ObjectTypeClass::SelectShapes = selection;
    ObjectTypeClass::Pip2Shapes = pips2;
    return ok;
}

bool Begin_Actor_Draw(bool deferred, Pixels& blank)
{
    ObjectTypeClass::Clear_Voxel_Indexes();
    batch.frameActive = false;
    Clear_Batch();
    LogicalSurface->Fill_Rect(Area, Background);
    for (int y = 0; y < Height; ++y) {
        DepthBuffer->Set(DepthBuffer->Get_Buffer_Offset({0, y}), Width, 0xffff);
        AlphaBuffer->Set(AlphaBuffer->Get_Buffer_Offset({0, y}), Width, 127);
    }
    if (!Read(*LogicalSurface, blank)) return false;
    TacticalMap->SelectableCount = 0;
    // The fixture enters below Tactical's frame start. Reset the world
    // phase before each draw, including the software reference.
    localLights.Begin(unsigned(Frame));
    batch.frameActive = deferred;
    YR::Common::Detail::current.phase = deferred ? YR::Common::Phase::Running : YR::Common::Phase::Idle;
    return true;
}

// Draw a real SHAD body and its ground cast through AircraftClass::Draw_It.
// The suspended probe draws a second real pose, at the normal sling offset.
// Only the order of *surviving* commands is compared; no duplicate frame walk.
bool Check_Aircraft_Submission(AircraftTypeClass& type, HouseClass& owner,
    ID3D11Device& device, ID3D11DeviceContext& context, Dx11SpriteRaster& raster)
{
    using YR::ECS::ActorPass;
    struct Payload : AircraftProbe {
        void Draw_It(const Point2D& point, const Rect& clip) const override {
            Draw_Voxel(Class->Voxel, 1, -1, &Class->VoxelIndex, clip, point + Point2D(-13, 14),
                Get_Isometric_View_Matrix(), 1000, 0, SHAPE_NORMAL);
        }
    } cargo;
    struct Carrier : AircraftProbe {
        Coord Destination_Coord(TechnoClass*) const override { return Center_Coord(); }
        LayerType In_Which_Layer() const override { return LAYER_TOP; }
    } carrier;
    struct Motion : FlyLocomotionClass {
        Point2DStruct STDMETHODCALLTYPE Draw_Point() override { return {3, -4}; }
        boolean STDMETHODCALLTYPE Is_To_Have_Shadow() override { return true; }
    };
    const bool wasVoxel = type.IsVoxel, carryall = type.IsCarryall, noShadow = type.NoShadow;
    const auto savedIndex = type.ShadowIndex;
    const auto oldX = TacticalMap->TacPixelX, oldY = TacticalMap->TacPixelY;
    const auto count = TacticalMap->SelectableCount;
    const auto saved = Tactical::SelectableObjects[0];
    const auto sun = sunLight;
    sunLight.shadows = false;
    type.IsCarryall = type.IsVoxel = true;
    type.NoShadow = false;
    type.ShadowIndex = 0;
    carrier.Class = cargo.Class = &type;
    carrier.House = cargo.House = &owner;
    carrier.PositionCoord = Coord(1664, 1664, 96);
    cargo.PositionCoord = carrier.PositionCoord;
    carrier.Cloak = cargo.Cloak = UNCLOAKED;
    carrier.TotalFramesWalked = 0;
    carrier.Locomotion.Attach(new Motion);
    carrier.Locomotion->Link_To_Object(&carrier);
    carrier.Cargo.Attach(&cargo);
    CellClass tile;
    tile.CellID = Cell(6, 6);
    tile.Height = tile.Ramp = 0;
    tile.Brightness = 1000;
    tile.IsUnderBridge = false;
    tile.IsMapped = true;
    auto& slot = Map.Array[6 + 6 * MAP_CELL_W];
    auto* old = slot;
    slot = &tile;
    const auto ground = TacticalMap->Coord_To_Pixel_Absolute(Coord(1664, 1664, 0));
    TacticalMap->TacPixelX = ground.X - 48;
    TacticalMap->TacPixelY = ground.Y - 53;

    auto buffers = std::make_unique<std::array<Pixels, 2>>();
    auto& [blank, expected] = *buffers;
    bool loadedTank = false;
    const auto render = [&](bool deferred, unsigned markers) {
        if (!Begin_Actor_Draw(deferred, blank)) return false;
        if (markers) {
            PrimitiveBatchScope primitives(LogicalSurface);
            TacticalMap->Draw_Objects(true);
        } else {
            SpriteBatchScope sprites(deferred ? LogicalSurface : nullptr);
            carrier.Draw_It({45, 32}, TacticalRect);
        }
        YR::Common::Detail::current.phase = YR::Common::Phase::Running;
        if (YR::ECS::activeActorDraw || TacticalMap->SelectableCount != 1 ||
            Tactical::SelectableObjects[0].Object != &carrier) {
            std::fprintf(stderr, "Aircraft traversal: markers=%u selected=%d\n", markers, TacticalMap->SelectableCount);
            return false;
        }
        if (!deferred) return Read(*LogicalSurface, expected) && expected != blank;
        if (batch.pending.size() != 3 + markers || batch.pending[0].actorPass != ActorPass::Payload ||
            batch.pending[1].actorPass != ActorPass::Shadow || batch.pending[2].actorPass != ActorPass::Body ||
            !batch.pending[0].voxel || !batch.pending[1].voxel || !batch.pending[2].voxel ||
            !batch.pending[1].voxel->projection.shadow ||
            (loadedTank && batch.pending[0].voxel->projection.parts.size() != 3)) {
            std::fprintf(stderr, "Aircraft payload/cast/body order, count=%zu\n", batch.pending.size());
            return false;
        }
        for (const auto& draw : std::span(batch.pending).first(3))
            if (draw.afterWorld) return false;
        for (const auto& draw : std::span(batch.pending).subspan(3))
            if (draw.actorPass != ActorPass::Status || !draw.afterWorld || draw.command.depthWrite)
                return false;
        return Check_Submission(device, context, raster, blank, expected, 3, false, {3, markers, true});
    };
    bool ok = render(false, 0) && render(true, 0);

    // Same aircraft, this time through both native traversals. A real body
    // and a synthetic SHP board share one detached command stream. The board
    // follows the world and keeps existing depth. No separate HUD slot.
    ok = ok && Check_Selected_Actor(type, carrier, LAYER_TOP, render);
    carrier.Cargo.Detach_Object();
    // Exercise the real nested UnitClass::Draw_It with the same flags
    // used after PassengerLimbo::Enter. Only the aircraft is selectable.
    UnitTypeClass lifted("LIFTBOARD");
    lifted.IsTurretEquipped = lifted.IsVoxel = lifted.NoShadow = true;
    lifted.Speed = SPEED_TRACK;
    if (ok) ok = Load_Part(lifted.Voxel, "MTNK.VXL", "MTNK.HVA") &&
        Load_Part(lifted.AuxVoxel, "MTNKTUR.VXL", "MTNKTUR.HVA") &&
        Load_Part(lifted.AuxVoxel2, "MTNKBARL.VXL", "MTNKBARL.HVA");
    if (ok) {
        Vehicle load(lifted, owner);
        load.IsInTransport = load.IsInLimbo = true;
        load.Transporter = &carrier;
        carrier.Cargo.Attach(&load);
        loadedTank = true;
        ok = Check_Selected_Actor(type, carrier, LAYER_TOP, render);
        carrier.Cargo.Detach_Object();
        load.Transporter = nullptr;
        load.IsInTransport = false;
        if (ok) std::puts("PASS suspended MTNK payload, one selectable carrier and one HUD.");
    }
    TacticalMap->SelectableCount = count;
    Tactical::SelectableObjects[0] = saved;
    TacticalMap->TacPixelX = oldX;
    TacticalMap->TacPixelY = oldY;
    slot = old;
    type.IsVoxel = wasVoxel;
    type.IsCarryall = carryall;
    type.NoShadow = noShadow;
    type.ShadowIndex = savedIndex;
    sunLight = sun;
    if (!ok) std::fputs("FAIL registered aircraft world publication\n", stderr);
    else std::puts("PASS registered aircraft payload, shadow, body and HUD, delayed seal, pose release and replay.");
    return ok;
}

// Two different native objects in one layer. A per-actor flush would
// place the first health board before the second body, which is invalid
// even when isolated actors individually match their reference pictures.
bool Check_Foot_Formation(Vehicle& tank, ID3D11Device& device, ID3D11DeviceContext& context, Dx11SpriteRaster& raster)
{
    using YR::ECS::ActorPass;
    InfantryTypeClass type("GIBOARD");
    SHPReference image("GI.SHP");
    type.ImageData = &image;
    type.ImageAllocated = false;
    type.MaxStrength = 100;
    type.MaxAmmo = -1;
    type.NoShadow = false;
    type.DoControls[DO_STAND_READY].Count = 1;
    type.DoControls[DO_STAND_READY].Jump = 1;
    struct Soldier : InfantryClass {
        Coord Destination_Coord(TechnoClass*) const override { return Center_Coord(); }
        LayerType In_Which_Layer() const override { return LAYER_GROUND; }
    } soldier;
    soldier.Class = &type;
    soldier.House = tank.House;
    soldier.Doing = DO_STAND_READY;
    soldier.Locomotion = static_cast<ILocomotion*>(new WalkLocomotionClass);
    soldier.Locomotion->Link_To_Object(&soldier);
    const Coord origin(1744,1584,0);
    soldier.PositionCoord = origin;
    soldier.Cloak = UNCLOAKED;
    soldier.IsInLimbo = false;
    soldier.IsDown = soldier.IsSelected = soldier.IsOwnedByPlayer = true;
    soldier.Group = -1;
    soldier.Strength = 50;
    soldier.IonBlastYDrawOffset = 4;
    soldier.PrimaryFacing.Set(DirType(DIR_N << 8));
    // The minimal fixture has no theater. Exercise the real base depth
    // lookup with an invalid clear tile, a missing image, then a tall TMP.
    const auto savedTile = TILE_CLEAR;
    IsometricTileTypeClass floor(ISOTILE_CLEAR, 0, 0, "BOARD");
    floor.IsFileLoaded = false;
    TILE_CLEAR = static_cast<IsometricTileType>(IsometricTileTypes.Count());
    const int flat = soldier.TechnoClass::Get_Z_Adjust();
    TILE_CLEAR = static_cast<IsometricTileType>(IsometricTileTypes.ID(&floor));
    const int missing = soldier.TechnoClass::Get_Z_Adjust();
    ActorDepthTile sample;
    floor.ImageData = IsoTileSet::From_File_Data(&sample, sizeof(sample));
    const int tall = soldier.TechnoClass::Get_Z_Adjust();
    soldier.PrimaryFacing.Set(DirType(DIR_NE << 8));
    const int diagonal = soldier.TechnoClass::Get_Z_Adjust();
    const bool depth = floor.ImageData && flat == missing && tall == flat - 1 && flat == diagonal;
    if (!depth) std::fprintf(stderr, "Ground TMP: flat=%d missing=%d tall=%d diagonal=%d\n", flat, missing, tall, diagonal);
    soldier.PrimaryFacing.Set(DirType(DIR_N << 8));
    const auto saved = Tactical::SelectableObjects[1];
    const auto* savedShadow = DAT_00A8F244;
    ActorMarkerShapes cast(true);
    DAT_00A8F244 = reinterpret_cast<const ShapeSet*>(&cast.file);
    auto buffers = std::make_unique<std::array<Pixels, 2>>();
    auto& [blank, expected] = *buffers;
    auto& layer = DisplayClass::Layer[LAYER_GROUND];
    const auto render = [&](bool deferred, unsigned markers) {
        if (!Begin_Actor_Draw(deferred, blank)) return false;
        {
            PrimitiveBatchScope primitives(LogicalSurface);
            TacticalMap->Draw_Objects(true);
        }
        YR::Common::Detail::current.phase = YR::Common::Phase::Running;
        if (YR::ECS::activeActorDraw || TacticalMap->SelectableCount != 2) {
            std::fprintf(stderr, "Mixed layer selected=%d\n", TacticalMap->SelectableCount);
            return false;
        }
        const bool first = Tactical::SelectableObjects[0].Object == &soldier;
        const auto& hit = Tactical::SelectableObjects[first ? 0 : 1];
        if (hit.Object != &soldier || Tactical::SelectableObjects[first ? 1 : 0].Object != &tank ||
            hit.Position != TacticalMap->Coord_To_Pixel_Absolute(soldier.Render_Coord())) return false;
        if (!deferred) return Read(*LogicalSurface, expected) && expected != blank;
        const auto& pending = batch.pending;
        markers += 5; // Infantry board and four yellow HP pips.
        // Some theaters have an empty GI shadow frame. Empty frames must
        // not produce a draw. The airborne case always has its own cast.
        if (!image.Loaded || !image.Data) return false;
        const bool airborne = soldier.Get_Height_AGL() > 0;
        const auto box = image.Data->GetFrameBounds(soldier.Shape_Number() + image.Data->Get_Count() / 2);
        const bool shadow = airborne || (box.Width > 0 && box.Height > 0);
        const unsigned world = 3 + unsigned(shadow);
        if (pending.size() != world + markers) {
            std::fprintf(stderr, "Mixed layer: flying=%d draws=%zu expected=%u\\n", airborne, pending.size(), world + markers);
            return false;
        }
        const unsigned foot = first ? 0 : 2, hull = first ? world - 2 : 0;
        const auto& body = pending[foot + unsigned(airborne)];
        if (body.actorPass != ActorPass::Body || body.voxel ||
            pending[hull].actorPass != ActorPass::Body || !pending[hull].voxel ||
            pending[hull + 1].actorPass != ActorPass::Shadow || !pending[hull + 1].voxel) return false;
        if (shadow) {
            const auto& ground = pending[foot + unsigned(!airborne)];
            if (ground.actorPass != ActorPass::Shadow || ground.voxel) return false;
        }
        for (const auto& draw : std::span(pending).subspan(world))
            if (draw.actorPass != ActorPass::Status || !draw.afterWorld || draw.command.depthWrite) return false;
        return Check_Submission(device, context, raster, blank, expected, 2, false, {world, markers});
    };
    bool ok = depth;
    for (int altitude : {0, 64}) {
        soldier.PositionCoord = Coord(origin.X, origin.Y, altitude);
        if (soldier.Get_Height_AGL() != altitude || !layer.Submit(&soldier, false) ||
            !Check_Selected_Actor(*tank.Class, tank, LAYER_GROUND, render)) {
            std::fprintf(stderr, "Mixed layer failed at altitude %d\\n", altitude);
            ok = false;
            if (layer.Count()) layer.Clear();
            break;
        }
    }
    DAT_00A8F244 = savedShadow;
    floor.ImageData = nullptr;
    TILE_CLEAR = savedTile;
    Tactical::SelectableObjects[1] = saved;
    soldier.IsInLimbo = true;
    soldier.IsDown = soldier.IsSelected = false;
    type.ImageData = nullptr;
    if (!ok) std::fputs("FAIL registered infantry and tank in the same layer\n", stderr);
    else std::puts("PASS GI and HTNK in one sealed frame, ground and airborne casts and 16 foreground draws.");
    return ok;
}

// Run the two real producers in the same viewport. A hidden, rotating
// factory may contribute its last-seen turret, never a second live turret,
// a door, an exiting product or a repair marker. This fixture has no static
// body sprite, so its frozen image consists of exactly two saved parts.
bool Check_Factory_Fog(BuildingClass& site, ID3D11Device& device,
    ID3D11DeviceContext& context, Dx11SpriteRaster& raster)
{
    auto& cell = Map[site.Get_Cell()];
    auto* previous = cell.OccupierPtr;
    const auto before = MainWindow;
    const bool fog = Scen->Special.IsFogOfWar, covered = cell.IsFogged;
    MainWindow = HWND_MESSAGE;
    Scen->Special.IsFogOfWar = true;
    cell.OccupierPtr = &site;
    auto buffers = std::make_unique<std::array<Pixels, 3>>();
    auto& [blank, expected, rotated] = *buffers;
    const auto pose = [&](Pixels& image) {
        if (!Begin_Actor_Draw(false, blank)) return false;
        Point2D anchor;
        const bool visible = TacticalMap->Coord_To_Pixel(site.Render_Coord(), anchor);
        if (visible) site.Draw_Voxel_Turret(anchor, Area, 0, nullptr);
        YR::Common::Detail::current.phase = YR::Common::Phase::Running;
        return visible && Read(*LogicalSurface, image) && image != blank;
    };
    // Cell_Building only resolves a live occupant during gameplay.
    // Let snapshot retirement restore visibility through that native path.
    const bool active = GameActive;
    GameActive = true;
    bool ok = pose(expected);
    {
        FoggedObjectClass snapshot(&site, true);
        cell.IsFogged = true;
        site.PrimaryFacing.Set(DirType(DIR_E << 8));
        if (!site.IsFogged || !Begin_Actor_Draw(true, blank)) ok = false;
        if (ok) {
            actorCommands->Prepare(ActorTestCapture::Device(), [] { return true; });
            const auto bound = actorCommandTotals.boundRows;
            {
                ActorTestCapture commands(true);
                if (!commands) ok = false;
                PrimitiveBatchScope primitives(LogicalSurface);
                {
                    SpriteBatchScope sprites(LogicalSurface);
                    Draw_Fogged_Objects(Area);
                }
                TacticalMap->Draw_Objects(true);
            }
            ok = ok && actorCommandTotals.boundRows == bound &&
                !site.IsVisible && !TacticalMap->SelectableCount && batch.pending.size() == 2 &&
                !YR::ECS::activeActorDraw;
            for (const auto& draw : batch.pending)
                if (draw.actorPass != YR::ECS::ActorPass::None || draw.afterWorld) ok = false;
            if (!ok) std::fprintf(stderr, "Fogged factory: visible=%d selected=%d draws=%zu\n",
                site.IsVisible, TacticalMap->SelectableCount, batch.pending.size());
            if (ok) ok = Check_Submission(device, context, raster, blank, expected, 0);
        }
        // A cell can be revealed before the old record is destroyed.
        cell.IsFogged = false;
        if (ok && Begin_Actor_Draw(true, blank)) {
            SpriteBatchScope sprites(LogicalSurface);
            Draw_Fogged_Objects(Area);
            ok = batch.pending.empty();
        } else ok = false;
        batch.frameActive = false;
        Clear_Batch();
    }
    if (site.IsFogged) std::fputs("Factory still fogged after retiring the last snapshot\n", stderr);
    ok = ok && !site.IsFogged && pose(rotated) && rotated != expected;
    GameActive = active;
    cell.OccupierPtr = previous;
    cell.IsFogged = covered;
    Scen->Special.IsFogOfWar = fog;
    MainWindow = before;
    Tactical::DirtyAreas.Clear();
    if (!ok) std::fputs("FAIL factory live/frozen handoff\n", stderr);
    else std::puts("PASS hidden factory retains the previous heading, no live HUD or exit, reveal drops the old turret.");
    return ok;
}

// Use a test footprint, wrench and door with the native renderer, real
// vehicle and paired turret. Never redraw TileSurface for these extras.
template<class Product>
bool Check_Factory_Assembly(Product& product, ID3D11Device& device,
    ID3D11DeviceContext& context, Dx11SpriteRaster& raster)
{
    using YR::ECS::ActorPass;
    ActorMarkerShapes shapes(true);
    BuildingTypeClass type("EXITBOARD");
    if (!Load_Part(type.AuxVoxel, "HTNKTUR.VXL", "HTNKTUR.HVA") ||
        !Load_Part(type.AuxVoxel2, "HTNKBARL.VXL", "HTNKBARL.HVA")) return false;
    type.IsTurretAnimAVoxel = type.NoShadow = true;
    type.MaxStrength = 100;
    type.DoorStages = 4;
    type.DoorAnim = reinterpret_cast<ShapeSet*>(&shapes.file);
    struct Factory : BuildingClass {
        LayerType In_Which_Layer() const override { return LAYER_GROUND; }
        Rect Get_Render_Rect() override { return Area; }
    } site;
    site.Class = &type;
    site.House = product.House;
    site.PositionCoord = product.PositionCoord;
    site.IsInLimbo = site.IsFogged = false;
    site.IsDown = site.IsRepairing = site.IsTethered = true;
    site.CurrentMission = MISSION_UNLOAD;
    site.Cloak = UNCLOAKED;
    site.Group = -1;
    site.Strength = 100;
    site.BarrelPitch.Set(DirType(DIR_E << 8));
    site.link_RadioLinks.Resize(1);
    site.link_RadioLinks[0] = &product;
    product.IsInLimbo = false;
    product.IsDown = true;

    const auto* wrench = BuildingTypeClass::WrenchShapes;
    auto* mouse = MouseDrawer;
    const auto window = TacticalDimensions;
    BuildingTypeClass::WrenchShapes = &shapes.file;
    MouseDrawer = NormalDrawer;
    TacticalDimensions = Area;
    auto buffers = std::make_unique<std::array<Pixels, 2>>();
    auto& [blank, expected] = *buffers;
    auto& layer = DisplayClass::Layer[LAYER_GROUND];
    auto previous = std::move(actorCommands);
    actorCommands = std::make_unique<ActorCommands>();
    const auto prepare = [] { actorCommands->Prepare(ActorTestCapture::Device(), [] { return true; }); };
    int frame = 0;
    const auto render = [&](bool deferred) {
        if (!Begin_Actor_Draw(deferred, blank)) return false;
        const auto before = actorCommandTotals;
        if (deferred) prepare();
        {
            ActorTestCapture commands(deferred);
            if (deferred && !commands) return false;
            PrimitiveBatchScope primitives(LogicalSurface);
            TacticalMap->Draw_Objects(true);
        }
        YR::Common::Detail::current.phase = YR::Common::Phase::Running;
        if (YR::ECS::activeActorDraw || LogicalSurface != CompositeSurface ||
            TacticalMap->SelectableCount != 1 || Tactical::SelectableObjects[0].Object != &product) {
            std::fprintf(stderr, "Factory exit: selected=%d visible=%d\n", TacticalMap->SelectableCount, site.IsVisible);
            return false;
        }
        if (!deferred) {
            if (Read(*LogicalSurface, expected) && expected != blank) return true;
            std::fputs("Factory assembly: empty native reference\n", stderr);
            return false;
        }
        const auto& pending = batch.pending;
        const unsigned mount = type.NoShadow ? 4 : 5;
        const unsigned world = mount + 2;
        if (pending.size() != world + 1) {
            std::fprintf(stderr, "Factory assembly: %zu commands\n", pending.size());
            for (const auto& draw : pending)
                std::fprintf(stderr, "factory pass=%d voxel=%d mode=%u\n", int(draw.actorPass),
                    int(bool(draw.voxel)), unsigned(draw.command.mode));
            return false;
        }
        for (std::size_t i = 0; i < pending.size(); ++i) {
            const auto& draw = pending[i];
            const auto pass = !i ? ActorPass::Underlay : i == world ? ActorPass::Status :
                i == 2 || (i == 4 && !type.NoShadow) ? ActorPass::Shadow : ActorPass::Body;
            const bool voxel = i == 1 || i == 2 || i == mount || i == mount + 1;
            if (draw.actorPass != pass || draw.afterWorld != (i == world) || bool(draw.voxel) != voxel) {
                std::fprintf(stderr, "Factory slot=%zu pass=%d voxel=%d late=%d mode=%u\n", i,
                    int(draw.actorPass), int(bool(draw.voxel)), draw.afterWorld, unsigned(draw.command.mode));
                return false;
            }
        }
        if (actorCommandTotals.shadows != before.shadows + unsigned(frame == 7)) {
            std::fprintf(stderr, "Factory cast frame=%d mode=%u prepared=%llu accepted=%llu\n",
                frame, unsigned(pending[4].command.mode), actorCommandTotals.rows - before.rows,
                actorCommandTotals.shadows - before.shadows);
            return false;
        }
        const auto& door = pending[3].command;
        const auto& row = batch.rows[door.firstRow];
        const auto* pixels = reinterpret_cast<const unsigned char*>(batch.bytes.data());
        if (pixels[row.rleOffset] != shapes.data[frame][0][2] ||
            actorCommandTotals.rle != before.rle + unsigned(frame != 0)) {
            std::fprintf(stderr, "Factory door frame=%d ink=%u mode=%u size=%dx%d prepared=%llu hits=%llu\n",
                frame, unsigned(pixels[row.rleOffset]), unsigned(door.mode), int(door.width), int(door.height),
                actorCommandTotals.rows - before.rows, actorCommandTotals.rle - before.rle);
            return false;
        }
        const bool ahead = Is_Barrel_Ahead(site.PrimaryFacing);
        const auto model = [&](int at, const VoxelDataStruct& part) {
            // A building submits the two parts individually. Single-layer
            // projections carry the model directly, unlike a tank assembly.
            const auto& picture = pending[at].voxel->projection;
            if (picture.parts.empty() && picture.bytes.size() == unsigned(part.VoxLib->Get_Data_Size()))
                return true;
            std::fprintf(stderr, "Factory part=%d size=%zu bytes=%zu expected=%u\n", at, picture.parts.size(),
                picture.bytes.size(), unsigned(part.VoxLib->Get_Data_Size()));
            return false;
        };
        return model(mount + !ahead, type.AuxVoxel) && model(mount + ahead, type.AuxVoxel2) &&
            Check_Submission(device, context, raster, blank, expected, 4, false, {world, 1, false, true});
    };
    const bool joined = layer.Submit(&site, false);
    bool ok = joined;
    for (const int expectedFrame : {0, 3, 7}) {
        frame = expectedFrame;
        const auto heading = frame ? DIR_E : DIR_N;
        type.NoShadow = heading == DIR_N;
        if (frame) site.Door.End_Count_Up();
        else site.Door.End_Count_Down();
        type.IsDamagedDoor = frame == 7;
        site.HealthRatio = type.IsDamagedDoor ? 0.0 : 1.0;
        site.PrimaryFacing.Set(DirType(heading << 8));
        if (!ok || !render(false) || !render(true)) {
            std::fprintf(stderr, "Factory heading=%d joined=%d\n", int(heading), joined);
            ok = false;
            break;
        }
        if (heading == DIR_N && !Check_Factory_Fog(site, device, context, raster)) {
            ok = false;
            break;
        }
    }
    // The nested exit can retire the building. Its door, turret and
    // late wrench must then be absent, without dropping the tank.
    if (ok && Begin_Actor_Draw(true, blank)) {
        product.retireAtExit = &site;
        prepare();
        const auto bound = actorCommandTotals.boundRows;
        {
            ActorTestCapture commands(true);
            if (!commands) ok = false;
            PrimitiveBatchScope primitives(LogicalSurface);
            TacticalMap->Draw_Objects(true);
        }
        const auto& pending = batch.pending;
        ok = ok && !site.House && !YR::ECS::activeActorDraw && pending.size() == 3 &&
            actorCommandTotals.boundRows == bound &&
            pending[0].actorPass == ActorPass::Underlay && pending[1].actorPass == ActorPass::Body &&
            pending[2].actorPass == ActorPass::Shadow && pending[1].voxel && pending[2].voxel;
        if (!ok) std::fprintf(stderr, "Factory retirement: %zu commands\n", pending.size());
        product.retireAtExit = nullptr;
        site.House = product.House;
        batch.frameActive = false;
        Clear_Batch();
    } else ok = false;
    actorCommands = std::move(previous);
    if (joined) layer.Clear();
    site.link_RadioLinks[0] = nullptr;
    site.IsTethered = site.IsRepairing = site.IsDown = product.IsDown = false;
    site.IsInLimbo = product.IsInLimbo = true;
    type.DoorAnim = nullptr;
    BuildingTypeClass::WrenchShapes = wrench;
    MouseDrawer = mouse;
    TacticalDimensions = window;
    if (!ok) std::fputs("FAIL registered factory, exit and turret assembly\n", stderr);
    else std::puts("PASS registered factory, exiting tank, closed/open/damaged door and cast, both turret orders, two repair markers and mid-exit retirement.");
    return ok;
}

// The same registered vehicle enters the real ground traversal in both
// directions. A charge mode changes both models; an unmapped mode may only
// publish the hull. Evict voxel indexes before delayed rasterization.
bool Check_Vehicle_Submission(HouseClass& owner, ID3D11Device& device,
    ID3D11DeviceContext& context, Dx11SpriteRaster& raster, bool factoryOnly = false)
{
    using YR::ECS::ActorPass;
    UnitTypeClass type("VXLBOARD");
    type.IsVoxel = type.IsTurretEquipped = true;
    type.NoShadow = false;
    type.Speed = SPEED_TRACK;
    type.ShadowIndex = 0;
    type.ChargerCount = 2;
    type.ChargerTurrets = new VoxelDataStruct[2];
    type.ChargerBarrels = new VoxelDataStruct[2];
    if (!Load_Part(type.Voxel, "HTNK.VXL", "HTNK.HVA") ||
        !Load_Part(type.AuxVoxel, "HTNKTUR.VXL", "HTNKTUR.HVA") ||
        !Load_Part(type.AuxVoxel2, "HTNKBARL.VXL", "HTNKBARL.HVA") ||
        !Load_Part(type.ChargerTurrets[1], "MTNKTUR.VXL", "MTNKTUR.HVA") ||
        !Load_Part(type.ChargerBarrels[1], "MTNKBARL.VXL", "MTNKBARL.HVA")) return false;
    struct GroundTank : Vehicle {
        using Vehicle::Vehicle;
        BuildingClass* retireAtExit{};
        void Draw_It(const Point2D& point, const Rect& clip) const override {
            Vehicle::Draw_It(point, clip);
            if (retireAtExit) retireAtExit->House = nullptr;
        }
        Coord Destination_Coord(TechnoClass*) const override { return Center_Coord(); }
        LayerType In_Which_Layer() const override { return LAYER_GROUND; }
    } tank(type, owner);
    struct Drive : DriveLocomotionClass {
        int calls{};
        UnitClass* transfer{};
        bool reuse{}, replaced{};
        Point2DStruct STDMETHODCALLTYPE Draw_Point() override {
            ++calls;
            if (transfer && reuse) {
                const int id = transfer->ID;
                replaced = TargetTracker.Remove_Index(id) && TargetTracker.Add_Index(id, transfer);
            } else if (transfer) transfer->House = nullptr;
            return {2, -1};
        }
    };
    auto* drive = new Drive;
    tank.Locomotion = static_cast<ILocomotion*>(drive);
    tank.Locomotion->Link_To_Object(&tank);
    const auto oldX = TacticalMap->TacPixelX, oldY = TacticalMap->TacPixelY;
    const auto count = TacticalMap->SelectableCount;
    const auto saved = Tactical::SelectableObjects[0];
    const auto sun = sunLight;
    sunLight.shadows = false;
    CellClass tile;
    tile.CellID = Cell(6, 6);
    tile.Height = tile.Ramp = 0;
    tile.Brightness = 1000;
    tile.IsUnderBridge = false;
    tile.IsMapped = true;
    auto& slot = Map.Array[6 + 6 * MAP_CELL_W];
    auto* old = slot;
    slot = &tile;
    const auto ground = TacticalMap->Coord_To_Pixel_Absolute(tank.PositionCoord);
    TacticalMap->TacPixelX = ground.X - 45;
    TacticalMap->TacPixelY = ground.Y - 45;
    const auto restore = [&] {
        TacticalMap->SelectableCount = count;
        Tactical::SelectableObjects[0] = saved;
        TacticalMap->TacPixelX = oldX;
        TacticalMap->TacPixelY = oldY;
        slot = old;
        sunLight = sun;
        ObjectTypeClass::Clear_Voxel_Indexes();
    };
    if (factoryOnly) {
        tank.Group = -1;
        tank.IsOwnedByPlayer = true;
        tank.Strength = 47;
        tank.SecondaryFacing.Set(DirType(DIR_E << 8));
        const bool result = Check_Factory_Assembly(tank, device, context, raster);
        restore();
        return result;
    }
    auto buffers = std::make_unique<std::array<Pixels, 2>>();
    auto& [blank, expected] = *buffers;
    const auto render = [&](bool deferred, unsigned markers) {
        if (!Begin_Actor_Draw(deferred, blank)) return false;
        drive->calls = 0;
        {
            PrimitiveBatchScope primitives(LogicalSurface);
            TacticalMap->Draw_Objects(true);
        }
        YR::Common::Detail::current.phase = YR::Common::Phase::Running;
        if (YR::ECS::activeActorDraw || tank.TerrainPalette || LogicalSurface != CompositeSurface ||
            TacticalMap->SelectableCount != 1 || Tactical::SelectableObjects[0].Object != &tank) {
            std::fprintf(stderr, "Ground traversal: selected=%d palette=%d calls=%d\n",
                TacticalMap->SelectableCount, tank.TerrainPalette, drive->calls);
            return false;
        }
        if (!deferred) return Read(*LogicalSurface, expected) && expected != blank;
        const auto& pending = batch.pending;
        if (!type.IsVoxel) {
            const unsigned body = type.IsTurretEquipped ? 1u : 0u;
            if (pending.size() != markers + 2 || pending[body].actorPass != ActorPass::Body ||
                pending[1 - body].actorPass != ActorPass::Shadow || pending[body].voxel ||
                pending[0].afterWorld || pending[1].afterWorld) {
                std::fprintf(stderr, "SHP composite=%d draws=%zu body=%d cast=%d\n",
                    type.IsTurretEquipped, pending.size(), pending.empty() ? -1 : int(pending[0].actorPass),
                    pending.size() < 2 ? -1 : int(pending[1].actorPass));
                return false;
            }
            for (const auto& draw : std::span(pending).subspan(2))
                if (draw.actorPass != ActorPass::Status || !draw.afterWorld || draw.command.depthWrite) return false;
            return Check_Submission(device, context, raster, blank, expected, 0, false, {2, markers});
        }
        if (drive->calls != 1 || pending.size() != 2 + markers ||
            pending[0].actorPass != ActorPass::Body || pending[1].actorPass != ActorPass::Shadow ||
            pending[0].afterWorld || pending[1].afterWorld || !pending[0].voxel || !pending[1].voxel ||
            !pending[1].voxel->projection.shadow || !pending[1].voxel->projection.shadow->contour) {
            std::fprintf(stderr, "Ground body/cast/HUD order: draws=%zu origin calls=%d\n", pending.size(), drive->calls);
            return false;
        }
        const auto& parts = pending[0].voxel->projection.parts;
        if (type.TurretCount && (tank.CurrentTurretNumber == -1 || !type.ChargerBarrels)) {
            if (parts.size() != 1) return false;
        } else {
            const auto& turret = type.TurretCount ? type.ChargerTurrets[1] : type.AuxVoxel;
            const auto& barrel = type.TurretCount ? type.ChargerBarrels[1] : type.AuxVoxel2;
            const bool ahead = Is_Barrel_Ahead(tank.SecondaryFacing);
            if (parts.size() != 3 || parts[0].layer.bytes.size() != unsigned(type.Voxel.VoxLib->Get_Data_Size()) ||
                parts[ahead ? 1 : 2].layer.bytes.size() != unsigned(turret.VoxLib->Get_Data_Size()) ||
                parts[ahead ? 2 : 1].layer.bytes.size() != unsigned(barrel.VoxLib->Get_Data_Size())) return false;
        }
        for (const auto& draw : std::span(pending).subspan(2))
            if (draw.actorPass != ActorPass::Status || !draw.afterWorld || draw.command.depthWrite) return false;
        return Check_Submission(device, context, raster, blank, expected, 2, false, {2, markers});
    };
    bool ok = true;
    for (int mode : {0, 1, -1}) {
        type.TurretCount = mode ? 2 : 0;
        tank.CurrentTurretNumber = mode;
        tank.SecondaryFacing.Set(DirType((mode ? DIR_E : DIR_N) << 8));
        tank.BarrelPitch.Set(DirType((DIR_E << 8) - (mode ? 4096 : 0)));
        tank.BarrelRecoil.State = mode == 1;
        tank.BarrelRecoil.TravelSoFar = 3;
        if (!Check_Selected_Actor(type, tank, LAYER_GROUND, render)) {
            std::fprintf(stderr, "FAIL registered vehicle mode=%d\n", mode);
            ok = false;
            break;
        }
    }
    // A different art set can lack an entire companion table. Keep the
    // chassis visible and restore the table before destroying the type.
    auto* companion = type.ChargerBarrels;
    type.ChargerBarrels = nullptr;
    tank.CurrentTurretNumber = 1;
    if (ok) ok = Check_Selected_Actor(type, tank, LAYER_GROUND, render);
    type.ChargerBarrels = companion;
    type.TurretCount = 0;
    tank.CurrentTurretNumber = 0;
    tank.BarrelRecoil.State = 0;
    if (ok) ok = Check_Foot_Formation(tank, device, context, raster);
    if (ok) ok = Check_Factory_Assembly(tank, device, context, raster);
    // The ordinary SHP body precedes its cast. A mixed SHP/VXL vehicle
    // submits the shadow first, then copies its final 8-bit composite.
    ActorMarkerShapes panel(true);
    type.IsVoxel = false;
    type.ImageAllocated = false;
    type.ImageData = &panel.file;
    type.Facings = FACING_COUNT;
    type.WalkFrames = 0;
    type.StandingFrames = 1;
    type.StartStandFrame = 0;
    tank.FiringSyncDelay = tank.DeathCounter = -1;
    tank.BarrelRecoil.State = 0;
    tank.PrimaryFacing.Set(DirType(DIR_N << 8));
    tank.SecondaryFacing.Set(DirType(DIR_N << 8));
    for (bool turret : {false, true}) {
        type.IsTurretEquipped = turret;
        if (ok && !Check_Selected_Actor(type, tank, LAYER_GROUND, render)) {
            std::fprintf(stderr, "FAIL registered SHP vehicle turret=%d\n", turret);
            ok = false;
        }
    }
    if (ok) {
        // Diving SHP units compare against the surface exactly like
        // underwater voxels. The same frame must survive every water row.
        SHPReference image("DLPH.SHP");
        type.ImageData = &image;
        const int startWalk = type.StartWalkFrame, idleRate = type.IdleRate, startFire = type.StartFiringFrame;
        const bool noShadow = type.NoShadow;
        type.StartWalkFrame = 0;
        type.IdleRate = 8;
        type.WalkFrames = 6;
        type.StartStandFrame = FACING_COUNT * type.WalkFrames;
        type.FiringFrames = 6;
        type.StartFiringFrame = FACING_COUNT * (type.WalkFrames + type.StandingFrames);
        type.NoShadow = true;
        const auto old = tank.PositionCoord;
        type.IsTurretEquipped = false;
        type.Underwater = true;
        tank.DiveDepth = 128;
        tank.PositionCoord = Coord(old.X, old.Y, -tank.DiveDepth);
        tank.IsDown = true;
        tank.IsInLimbo = false;
        const auto draw = [&](bool water, Pixels& out) {
            if (!Begin_Actor_Draw(false, blank)) return false;
            if (water) for (int y = 0; y < Height; ++y)
                DepthBuffer->Set(DepthBuffer->Get_Buffer_Offset({0, y}), Width, DepthBuffer->Get_Scroll_Delta(y) - 1);
            tank.Draw_It({43, 35}, Area);
            if (!Read(*LogicalSurface, out)) return false;
            // This sprite does not write depth, so compare RGB565 samples.
            bool any = false;
            for (auto& pixel : out) {
                pixel &= 0xffff;
                any |= pixel != Background;
            }
            return any;
        };
        auto below = std::make_unique<Pixels>();
        for (int f = 0; f < FACING_COUNT && ok; ++f) {
            tank.PrimaryFacing.Set(DirType(f << 13));
            for (int k = 0; k < 12 && ok; ++k) {
                tank.FiringSyncDelay = k < 6 ? -1 : (k - 6) * 2;
                tank.TotalFramesWalked = k % 6;
                ok = draw(false, expected) && draw(true, *below) && *below == expected;
                if (!ok) std::fprintf(stderr, "FAIL submerged SHP body lost pixels to water: facing %d, frame %d\n", f, k);
            }
        }
        tank.PrimaryFacing.Set(DirType(DIR_N << 8));
        tank.TotalFramesWalked = 0;
        tank.FiringSyncDelay = -1;
        tank.IsInLimbo = true;
        tank.IsDown = false;
        tank.PositionCoord = old;
        tank.DiveDepth = 0;
        type.ImageData = &panel.file;
        type.StartWalkFrame = startWalk;
        type.IdleRate = idleRate;
        type.StartFiringFrame = startFire;
        type.NoShadow = noShadow;
        type.WalkFrames = type.FiringFrames = type.StartStandFrame = 0;
        type.Underwater = false;
        type.IsTurretEquipped = true;
        YR::Common::Detail::current.phase = YR::Common::Phase::Running;
    }
    type.ImageData = nullptr;
    type.IsVoxel = true;
    if (ok) std::puts("PASS native SHP body, submerged water depth, mixed SHP+VXL barrel, both shadow orders and delayed HUD replay.");
    // Lose ownership while borrowing both the unloading art and the
    // eight-bit canvas. No body, shadow or stale foreground may escape.
    UnitTypeClass harvester("OREBOARD");
    harvester.Harvester = true;
    harvester.UnloadingClass = &type;
    tank.IsDumping = true;
    drive->transfer = &tank;
    for (bool reuse : {false, true}) {
        if (!ok || !Begin_Actor_Draw(true, blank)) { ok = false; break; }
        tank.House = &owner;
        tank.Class = &harvester;
        drive->reuse = reuse;
        {
            SpriteBatchScope sprites(LogicalSurface);
            tank.Draw_It({45,45}, TacticalRect);
        }
        // An owner transfer still needs native cleanup. A new registration
        // at the same address owns its own attributes, even if identical.
        ok = (reuse ? drive->replaced && tank.House == &owner && tank.TerrainPalette && tank.Class == &type
                    : !tank.House && !tank.TerrainPalette && tank.Class == &harvester) &&
            LogicalSurface == CompositeSurface && !YR::ECS::activeActorDraw && batch.pending.empty();
        if (!ok) std::fprintf(stderr, "FAIL interrupted unloading art or indexed canvas, reuse=%d\n", reuse);
    }
    tank.TerrainPalette = false;
    batch.frameActive = false;
    Clear_Batch();
    tank.Class = &type;
    tank.IsDumping = false;
    tank.House = &owner;
    restore();
    if (ok) std::puts("PASS registered vehicle hull, turret/barrel order, charge switch, missing table, shadow, HUD, interrupted unload and same-slot reuse.");
    return ok;
}

struct OwnerPhase {
    YR::Common::Detail::Identity previous = YR::Common::Detail::current;
    OwnerPhase() { YR::Common::Detail::current = {37, YR::Common::Phase::Running, 0}; }
    ~OwnerPhase() { YR::Common::Detail::current = previous; }
};

bool Check_World_Voxels(ID3D11Device& device, ID3D11DeviceContext& context,
    Dx11SpriteRaster& raster, HouseClass& owner)
{
    AircraftTypeClass airType("DX11AIR");
    BuildingTypeClass buildingType("DX11VXL");
    if (!Load_Part(airType.Voxel, "SHAD.VXL", "SHAD.HVA")
        || !Load_Part(buildingType.AuxVoxel, "SCHP.VXL", "SCHP.HVA")
        || !Load_Part(buildingType.AuxVoxel2, "HTNKTUR.VXL", "HTNKTUR.HVA")) return false;
    {
        OwnerPhase phase;
        if (!Check_Aircraft_Origin(airType, owner) ||
            !Check_Aircraft_Submission(airType, owner, device, context, raster) ||
            !Check_Vehicle_Submission(owner, device, context, raster)) return false;
    }
    AircraftProbe plane;
    plane.Class = &airType;
    plane.House = &owner;
    plane.Cloak = UNCLOAKED;
    plane.PositionCoord = Coord(1664, 1664, 0);
    // D324. A temporary locomotor may request an offset outside this clip.
    // The aircraft already supplied a projected ground point.
    struct Drag : DriveLocomotionClass {
        Point2DStruct STDMETHODCALLTYPE Shadow_Point() override { return {0, 96}; }
    };
    plane.Locomotion.Attach(new Drag);
    plane.Locomotion->Link_To_Object(&plane);
    BuildingClass building;
    building.Class = &buildingType;
    building.House = &owner;
    building.Cloak = UNCLOAKED;
    building.PositionCoord = plane.PositionCoord;
    buildingType.IsTurretAnimAVoxel = true;
    airType.NoShadow = false;
    airType.ConsideredAircraft = true;
    const auto airShadow = [&](int key) {
        plane.Techno_Draw_Voxel_Shadow(airType.Voxel, 0, key, &airType.ShadowVoxelIndex,
            {3, 4, 80, 45}, {44, 38}, Get_Isometric_View_Matrix(), true, nullptr, 0, 0);
    };
    for (int key : {-1, 0}) {
        auto buffers = std::make_unique<std::array<Pixels, 2>>();
        auto& [blank, expected] = *buffers;
        ObjectTypeClass::Clear_Voxel_Indexes();
        LogicalSurface->Fill_Rect(Area, Background);
        if (!Read(*LogicalSurface, blank)) return false;
        airShadow(key);
        if (!Read(*LogicalSurface, expected) || blank == expected) return false;
        LogicalSurface->Fill_Rect(Area, Background);
        plane.Draw_Voxel_Shadow(airType.Voxel, 0, key, &airType.ShadowVoxelIndex,
            {3, 4, 80, 45}, {44, 38}, Get_Isometric_View_Matrix(), true, nullptr, 0, 0);
        auto dragged = std::make_unique<Pixels>();
        if (!Read(*LogicalSurface, *dragged) || *dragged != expected) {
            std::fputs("Dragged aircraft applied a second shadow offset\n", stderr);
            return false;
        }
        ObjectTypeClass::Clear_Voxel_Indexes();
        LogicalSurface->Fill_Rect(Area, Background);
        batch.frameActive = true;
        airShadow(key);
        if (batch.pending.size() != 1 || !batch.pending.front().voxel
            || !batch.pending.front().voxel->projection.shadow
            || batch.pending.front().voxel->projection.shadow->contour || airType.ShadowVoxelIndex.Count()
            || !Check_Submission(device, context, raster, blank, expected, 1)) return false;
    }
    std::puts("PASS aircraft shadows with and without a cache key, half scale, clipping and replay.");
    {
        const auto saved=sunLight;
        sunLight.shadows=true;
        sunLight.opacity=0.44f;
        UnitTypeClass type("DX11JET");
        type.JumpJet=true;
        type.NoShadow=false;
        if (!Load_Part(type.Voxel,"SHAD.VXL","SHAD.HVA")) return false;
        Vehicle jet(type,owner);
        if (!Jumpjet_Caster(jet)) return false;
        type.JumpJet=type.BalloonHover=false;
        type.Locomotor=CLSID_JumpjetLocomotion;
        if (!Jumpjet_Caster(jet)) return false;
        auto& cell=Map[jet.Get_Cell()];
        const bool mapped=cell.IsMapped;
        cell.IsMapped=true;
        const int floor=Map.Get_Height_GL(jet.PositionCoord);
        const auto start=jet.PositionCoord;
        auto buffers=std::make_unique<std::array<Pixels,2>>();
        auto& [blank,expected]=*buffers;
        for (bool aircraft:{false,true}) for (int hour:{6,18}) {
            sunLight.SetTime(hour*60);
            int prev=0;
            for (int altitude:{48,128}) {
                jet.PositionCoord=Coord(start.X,start.Y,floor+altitude);
                const auto draw=[&]() {
                    LogicalSurface->Fill_Rect(Area,Background);
                    DepthBuffer->Fill(0xffff);
                    AlphaBuffer->Fill(255);
                    if (!Read(*LogicalSurface,blank)) return false;
                    batch.frameActive=true;
                    SpriteBatchScope sprites(LogicalSurface);
                    if (aircraft) {
                        if (!Draw_Aircraft_Shadow(airType.Voxel,0,0,Get_Isometric_View_Matrix(),
                            Area,{48,47},floor,altitude)) return false;
                    } else {
                        jet.Unit_Draw_Voxel({48,47-Tactical::Z_Lepton_To_Pixel(altitude)},Area,1200,0,&type);
                    }
                    return batch.pending.size()==(aircraft ? 1u : 2u) &&
                        batch.pending.front().command.mode==SceneRasterMode::ShadowSprite &&
                        (batch.pending.front().command.tint>>16) && batch.pending.front().voxel;
                };
                if (!draw()) { std::printf("FAIL air projection aircraft=%d commands=%zu\n",aircraft,batch.pending.size()); return false; }
                const auto& cmd=batch.pending.front().command;
                const int center=cmd.x+cmd.width/2;
                if (prev && (hour==6 ? center<=prev : center>=prev)) return false;
                prev=center;
                Flush_Sprite_Batch();
                batch.frameActive=false;
                Clear_Batch();
                if (!Read(*LogicalSurface,expected) || expected==blank || !draw() ||
                    !Check_Submission(device,context,raster,blank,expected,aircraft ? 1 : 2)) return false;
            }
        }
        // Keep the hull above the clip. Only the rotor shadow can change.
        // Hold the heading, height and light fixed, then revisit the first pose.
        static_assert(Animated_Voxel_Key(1,0)!=Animated_Voxel_Key(0,1));
        static_assert(Animated_Voxel_Key(4,0)!=Animated_Voxel_Key(0,4));
        static_assert(Animated_Voxel_Key(0,32)!=Animated_Voxel_Key(0,0));
        static_assert(Animated_Voxel_Key(-1,1)==-1);
        sunLight.SetTime(830);
        const int altitude=560;
        jet.PositionCoord=Coord(start.X,start.Y,floor+altitude);
        const auto first=std::make_unique<Pixels>();
        const int frames=type.Voxel.MotLib->Get_Frame_Count();
        if (frames<2) { std::printf("FAIL SHAD HVA count %d\n",frames); return false; }
        for (bool aircraft:{false,true}) {
            ModelProvider provider;
            if (!provider.picture || !provider.layers) return false;
            // Exercise the unmodified pose, an explicit live layer list, a
            // fixed HVA frame and a sparse list on the very same cached pose.
            for (int mode : {0,1,2,3,1}) {
                provider.count=mode==0 ? 0 : mode==3 ? 2 : 3;
                provider.selected={{{0,0},{1,-1},{2,-1}}};
                if (mode==2) provider.selected[1].frame=provider.selected[2].frame=0;
                if (mode==3) provider.selected[1]={2,-1};
                for (int frame:{0,1,frames}) {
                    jet.TotalFramesWalked=frame;
                    const auto draw=[&]() {
                        LogicalSurface->Fill_Rect(Area,Background);
                        DepthBuffer->Fill(0xffff);
                        AlphaBuffer->Fill(255);
                        if (!Read(*LogicalSurface,blank)) return false;
                        batch.frameActive=true;
                        SpriteBatchScope sprites(LogicalSurface);
                        if (aircraft) {
                            if (!Draw_Aircraft_Shadow(airType.Voxel,frame%frames,0,Get_Isometric_View_Matrix(),
                                Area,{48,10},floor,altitude,&plane,airType.ShadowIndex)) return false;
                        } else {
                            jet.Unit_Draw_Voxel({48,10-Tactical::Z_Lepton_To_Pixel(altitude)},Area,1200,0,&type);
                        }
                        return batch.pending.size()==1 && batch.pending.front().voxel &&
                            batch.pending.front().voxel->layerCount==(mode==3 ? 2u : 3u) &&
                            (batch.pending.front().command.tint>>16) &&
                            batch.pending.front().command.mode==SceneRasterMode::ShadowSprite;
                    };
                    if (!draw()) { std::printf("FAIL rotor queue %d %d %zu\n",aircraft,frame,batch.pending.size()); return false; }
                    Flush_Sprite_Batch();
                    batch.frameActive=false;
                    Clear_Batch();
                    if (!Read(*LogicalSurface,expected) || expected==blank || !draw() ||
                        !Check_Submission(device,context,raster,blank,expected,1)) return false;
                    if (!frame) *first=expected;
                    else if (mode!=3 && (expected==*first)!=(frame==frames || mode==2)) {
                        std::printf("FAIL rotor animation aircraft=%d frame=%d/%d mode=%d\n",aircraft,frame,frames,mode);
                        return false;
                    }
                }
            }
            if (provider.shadowCalls!=24) return false;
        }
        std::printf("PASS SHAD %d-frame HVA rotor shadow, isolated from hull, wrap and replay.\n",frames);
        cell.IsMapped=mapped;
        sunLight=saved;
        std::puts("PASS SHAD JumpJet and aircraft directional casts, climb, clipping and replay.");
    }
    UseVoxelCache = true;
    return Check_World_Model(device, context, raster, plane, airType.Voxel, airType.VoxelIndex)
        && Check_World_Model(device, context, raster, building, buildingType.AuxVoxel, buildingType.AuxVoxelIndex)
        && Check_World_Model(device, context, raster, building, buildingType.AuxVoxel2, buildingType.AuxVoxel2Index);
}

bool Check_Dive_Rows(ID3D11Device& device, ID3D11DeviceContext& context, Dx11SpriteRaster& raster,
    Vehicle& unit, UnitTypeClass& type, const char* adapter)
{
    // Equal screen anchors isolate the depth test from the expected Y motion.
    // The two absolute heights straddle the projection's 728-lepton boundary.
    const auto old = unit.PositionCoord;
    const auto id = old.As_Cell();
    auto& entry = Map.Array[id.X + id.Y * MAP_CELL_W];
    auto* previous = entry;
    CellClass water;
    entry = &water;
    water.Set_CellID(id);
    water.IsMapped = true;
    type.Underwater = true;
    unit.PositionCoord = Coord(old.X, old.Y, 832);
    // A diagonal heading takes the flat-ground path without consulting
    // art for adjacent tiles. This fixture supplies only the water cell.
    const auto facing = unit.PrimaryFacing.Current();
    unit.PrimaryFacing.Set(DirType(DIR_NE << 8));
    const auto surfaceZ = unit.Get_Z_Adjust();
    const auto surfaceAnchor = unit.Render_Coord();
    Pixels hull, below;
    const auto drawHull = [&](Pixels& out, Bands plane) {
        const int y=27 + Tactical::Z_Lepton_To_Pixel(surfaceAnchor.Z)
            - Tactical::Z_Lepton_To_Pixel(unit.Render_Coord().Z);
        return Run_Pose(device, context, raster, unit, DirType(DIR_N << 8), {43,y}, Area,
            out,false,nullptr,nullptr,plane);
    };
    const bool surfaced = drawHull(hull,Bands::Normal);
    unit.PositionCoord = Coord(old.X, old.Y, 688);
    unit.DiveDepth = 144;
    const int dy=Tactical::Z_Lepton_To_Pixel(832)-Tactical::Z_Lepton_To_Pixel(688);
    bool diving = unit.Get_Z_Adjust()==surfaceZ-1 && unit.Get_Height()==688 && dy>0 && dy<Height &&
        unit.Render_Coord().Z==surfaceAnchor.Z-144 && YR::Display::HullGradient(unit)==ZGRAD_GROUND &&
        drawHull(below,Bands::Water);
    // Compare every output pixel, including the empty area above the
    // translated pose. Every fifth column is a solid foreground mask.
    for (int i=0;diving && i<Width*Height;++i) {
        const auto expected=i<dy*Width ? Background : (hull[i-dy*Width]&0xffffu);
        diving=(below[i]&0xffffu)==expected;
    }
    unit.IsOnBridge=true;
    const bool onDeck=!YR::Display::HullOffset(unit);
    unit.IsOnBridge=false;
    unit.IsSinking = true;
    const bool sinking = unit.Get_Z_Adjust()!=surfaceZ && onDeck &&
        YR::Display::HullGradient(unit)==unit.Get_Z_Gradient();
    unit.IsSinking = false;
    unit.DiveDepth = 0;
    const bool cleared = unit.Get_Z_Adjust()!=surfaceZ && !YR::Display::HullOffset(unit);
    unit.PositionCoord = old;
    type.Underwater = false;
    unit.PrimaryFacing.Set(facing);
    entry = previous;
    if (!surfaced || !diving || !sinking || !cleared) {
        std::fprintf(stderr,"Dive draw depth failed: surface=%d dive=%d sink=%d reset=%d\n",
            surfaced,diving,sinking,cleared);
        return false;
    }
    std::printf("PASS %s: dive water surface depth, unchanged world Z, sinking and reset, RGB565/Z and replays.\n",adapter);
    return true;
}

bool Check_Voxel_Bands(ID3D11Device& device, ID3D11DeviceContext& context,
    Dx11SpriteRaster& raster, Vehicle& grizzly, UnitTypeClass& grizzlyType, const char* adapter)
{
    const DirType north(DIR_N << 8);
    // A single projection must cover both depth bands, including clips
    // that leave only one side of the original seam visible.
    auto& cell = Map[grizzly.Get_Cell()];
    cell.IsUnderBridge = true;
    Pixels splitPose;
    const auto checkSplit = [&](Point2D point, Rect clip, Bands bands) {
        if (Run_Pose(device, context, raster, grizzly, north, point, clip, splitPose,
                !grizzlyType.NoShadow, nullptr, nullptr, bands)) return true;
        std::fprintf(stderr, "Failed split pose at %d,%d in %d,%d %dx%d\n", point.X, point.Y,
            clip.X, clip.Y, clip.Width, clip.Height);
        return false;
    };
    if (!checkSplit({43, 38}, Area, Bands::Both)) return false;
    const int seam = UnitCompositeDirtyRect.Y + UnitCompositeDirtyRect.Height - 16 - 128;
    grizzlyType.NoShadow = true;
    if (!checkSplit({13, 38}, {3, 4, 80, 38 + seam + 8}, Bands::Both)
        || !checkSplit({43, 38}, {0, 0, Width, 38 + seam}, Bands::Ground)
        || !checkSplit({43, -seam}, Area, Bands::Vertical)) return false;
    cell.IsUnderBridge = false;
    BuildingTypeClass factoryType("DX11FACTORY");
    factoryType.IsWeaponsFactory = true;
    BuildingClass factory;
    factory.Class = &factoryType;
    grizzly.RadioLinks[0] = &factory;
    grizzly.NavCom = &cell;
    if (!checkSplit({43, 38}, Area, Bands::Both)) return false;
    grizzly.NavCom = nullptr;
    if (!checkSplit({43, 38}, Area, Bands::Normal)) return false;
    grizzly.Radio_Off();
    grizzlyType.NoShadow = false;
    std::printf("PASS %s: bridge and factory exit, cropped depth bands, one VXL draw, RGB565/Z and replays.\n", adapter);
    return true;
}

// The two draws deliberately reuse a single pose, in both orders. A new
// clip, destination, bridge or factory must never be read from the shared VXL.
bool Check_Shared_Contact(ID3D11Device& device, ID3D11DeviceContext& context,
    Dx11SpriteRaster& raster, Vehicle& tank)
{
    auto& cell = Map[tank.Get_Cell()];
    const auto shadow = tank.Class->NoShadow;
    const bool bridge = cell.IsUnderBridge;
    tank.Class->NoShadow = true;
    const auto pair = [&](bool first) {
        const auto draw = [&] {
            SpriteBatchScope sprites(LogicalSurface);
            cell.IsUnderBridge = first;
            tank.Unit_Draw_Voxel({39, 38}, Area, 1200, 0, tank.Class);
            cell.IsUnderBridge = !first;
            tank.Unit_Draw_Voxel({55, 38}, Area, 1200, 0, tank.Class);
        };
        const auto clear = [&] {
            LogicalSurface->Fill_Rect(Area, Background);
            AlphaBuffer->Fill(255);
            for (int y = 0; y < Height; ++y) {
                const auto top = DepthBuffer->Get_Scroll_Delta(y) + tank.Get_Z_Adjust() - 5;
                for (int x = 0; x < Width; ++x)
                    DepthBuffer->Set(DepthBuffer->Get_Buffer_Offset({x, y}), 1, x % 5 == 0 ? 65535 : top + x % 3 - 1);
            }
        };
        Pixels blank{}, expected{};
        clear();
        if (!Read(*LogicalSurface, blank)) return false;
        draw();
        if (!Read(*LogicalSurface, expected) || expected == blank) return false;
        clear();
        batch.frameActive = true;
        draw();
        if (batch.pending.size() != 2 || !batch.pending[0].voxel || batch.pending[0].voxel != batch.pending[1].voxel ||
            !Check_Bands(tank, first ? Bands::Both : Bands::Normal, 0) ||
            !Check_Bands(tank, first ? Bands::Normal : Bands::Both, 1)) {
            std::fprintf(stderr, "Shared VXL: draws=%zu bridgeFirst=%d\n", batch.pending.size(), int(first));
            return false;
        }
        return Check_Submission(device, context, raster, blank, expected, 1);
    };
    const bool ok = pair(false) && pair(true);
    tank.Class->NoShadow = shadow;
    cell.IsUnderBridge = bridge;
    if (ok) std::puts("PASS two visible placements share one VXL with distinct ground bands, both draw orders");
    return ok;
}

bool Check_Voxel_Row_Profiles()
{
    using YR::ECS::VoxelRows;
    using Profile = VoxelRows::Profile;
    unsigned profiles = 0, checks = 0;
    const auto compare = [&](YR::ECS::BlitDepth depth, int height, int seam) {
        VoxelRows view{height, seam, 65543, depth};
        profiles |= 1u << unsigned(view.Select());
        int line = 0;
        bool same = true;
        view.Emit([&](int y, int z) {
            if (y != line || z != (y < seam ? view.groundZ - y : depth.z)) same = false;
            ++line;
            depth.Advance();
        });
        ++checks;
        return same && line == height;
    };
    // Cover both clipping anchors, native phases, signed Z and every
    // possible seam through a full-height projection. Verify the exact
    // fallback with nonstandard ratios and a taller synthetic source.
    for (int phase = 0; phase < 3; ++phase) {
        for (int h : {1, 2, 3, 19, 72, VoxelRows::MaxHeight, VoxelRows::MaxHeight + 1}) {
            for (int seam = 0; seam <= h; ++seam) {
                if (!compare({-9, phase, 1, 3, 1}, h, seam) ||
                    !compare({8, phase, 2, 3, -1}, h, seam) ||
                    !compare({-353, phase, 1, 1, -1}, h, seam) ||
                    !compare({1, phase, -1, -1, -1}, h, seam) ||
                    !compare({16, phase, 1, 1, 0}, h, seam) ||
                    !compare({65500, phase, 3, 7, 2}, h, seam)) return false;
            }
        }
    }
    if (profiles != (1u << (unsigned(Profile::Custom) + 1)) - 1u) return false;
    std::printf("PASS %u VXL depth row comparisons, all native profiles, custom ratios and every bridge seam.\n", checks);
    return true;
}

} // namespace

int main(int argc, char** argv)
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    const bool waterOnly = argc == 4 && !std::strcmp(argv[3], "water");
    const bool factoryOnly = argc == 4 && !std::strcmp(argv[3], "--factory-only");
    const bool rowsOnly = argc == 4 && !std::strcmp(argv[3], "--voxel-rows-only");
    const bool focused = factoryOnly || rowsOnly;
    if (argc != 3 && !focused && !waterOnly) return 2;
    const bool lowPower = !std::strcmp(argv[1], "power-saving");
    if (!lowPower && std::strcmp(argv[1], "warp") && std::strcmp(argv[1], "hardware")) return 2;
    if (!SetCurrentDirectoryA(argv[2])) return 2;
    const bool warp = !std::strcmp(argv[1], "warp");
    SetEnvironmentVariableA("YR_X64_GPU_SPRITES", "1");
    SetEnvironmentVariableA("YR_X64_ECS_WORKERS", "0");
    // Exercise ordinary launches even if a parent shell forced a baseline.
    SetEnvironmentVariableA("YR_X64_VXL_SHARED_MODELS", nullptr);
    SetEnvironmentVariableA("YR_X64_VXL_ATLAS", nullptr);
    if (!YR::Display::VoxelSettings::Atlas()) return 1;
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> context;
    const D3D_FEATURE_LEVEL level = D3D_FEATURE_LEVEL_11_0;
    ComPtr<IDXGIAdapter1> preferred;
    if (lowPower) {
        ComPtr<IDXGIFactory6> factory;
        if (FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&factory))) ||
            FAILED(factory->EnumAdapterByGpuPreference(0, DXGI_GPU_PREFERENCE_MINIMUM_POWER,
                IID_PPV_ARGS(&preferred)))) return 77;
    }
    const auto driver = lowPower ? D3D_DRIVER_TYPE_UNKNOWN : warp ? D3D_DRIVER_TYPE_WARP : D3D_DRIVER_TYPE_HARDWARE;
    if (FAILED(D3D11CreateDevice(preferred.Get(), driver, nullptr, 0,
            &level, 1, D3D11_SDK_VERSION, device.GetAddressOf(), nullptr, context.GetAddressOf()))) return warp ? 1 : 77;

    // Match startup.cpp before constructing the VXL camera and motion matrices.
    // Round-to-nearest changes the north-facing PTRUCK crop from 51 to 52 pixels.
    unsigned control;
    if (_controlfp_s(&control, _RC_CHOP, _MCW_RC)) return 1;
    if (!focused && !Check_Aircraft_Pose()) return 1;
    CD::Override_Swap(true);
    RAMFileClass keys(const_cast<char*>(Keys), static_cast<int>(std::strlen(Keys)));
    INIClass ini;
    ini.Load(keys);
    const auto key = ini.Get_PKey(true);
    MixFileClass ra2md("RA2MD.MIX", &key), ra2("RA2.MIX", &key);
    MixFileClass localmd("LOCALMD.MIX", &key), local("LOCAL.MIX", &key);
    MixFileClass cachemd("CACHEMD.MIX", &key), cache("CACHE.MIX", &key);
    MixFileClass conqmd("CONQMD.MIX", &key), conquer("CONQUER.MIX", &key);
    MixFileClass generic("GENERIC.MIX", &key);
    RulesClass rules;
    Rule = &rules;
    static ScenarioClass scenario;
    Scen = &scenario;
    UnitTypeClass type("DX11HTNK");
    if (!Load_Part(type.Voxel, "HTNK.VXL", "HTNK.HVA")
        || !Load_Part(type.AuxVoxel, "HTNKTUR.VXL", "HTNKTUR.HVA")
        || !Load_Part(type.AuxVoxel2, "HTNKBARL.VXL", "HTNKBARL.HVA")) return 1;
    UnitTypeClass grizzlyType("DX11MTNK");
    if (!Load_Part(grizzlyType.Voxel, "MTNK.VXL", "MTNK.HVA")
        || !Load_Part(grizzlyType.AuxVoxel, "MTNKTUR.VXL", "MTNKTUR.HVA")
        || !Load_Part(grizzlyType.AuxVoxel2, "MTNKBARL.VXL", "MTNKBARL.HVA")) return 1;
    CCFileClass vpl("VOXELS.VPL");
    if (VoxelDrawSystem::Load_VPL_File(vpl)) return 1;
    Set_Voxel_Camera_Angle(DefaultCameraAngle);
    Set_Voxel_Light_Angle(DefaultLightAngle);
    VoxelDrawSystem::Enable_Lighting();
    Init_Voxel_Matrices();

    // D320. Compare the transient VXL entry with unit lighting on a real
    // model. Reset the unused normal slots identically before each call.
    if (!focused) {
        Matrix3D transform;
        transform.Make_Identity();
        unsigned char expected[VOXEL_PALETTE_SIZE];
        std::memset(VoxelNormalTranslateTable, 0, sizeof(expected));
        VoxelDrawSystem::Precalculate_Light(type.Voxel.VoxLib, 0, 0, transform, VoxelCameraMatrix, VoxelLightSource, 3.0f);
        std::memcpy(expected, VoxelNormalTranslateTable, sizeof(expected));
        std::memset(VoxelNormalTranslateTable, 0, sizeof(expected));
        VoxelDrawSystem::Precalculate_Light(type.Voxel.VoxLib, 0, 0, transform, VoxelLightSource);
        if (std::memcmp(expected, VoxelNormalTranslateTable, sizeof(expected)) != 0) {
            std::fputs("Bullet and VoxelAnim lighting differs from unit lighting\n", stderr);
            return 1;
        }
    }

    Map.MapClass::One_Time();
    Tactical tactical;
    TacticalRect = Area;
    tactical.TacPixelY = 17;
    ColorSetup::Set_RGB565();
    PaletteBank888 paletteBank(64 * 1024 * 1024);
    std::unique_ptr<DSurface> target(DSurface::Create_Memory_Surface(Width, Height));
    std::unique_ptr<DSurface> visible(DSurface::Create_Memory_Surface(Width, Height));
    if (!target || !visible) return 1;
    LogicalSurface = CompositeSurface = target.get();
    VisibleSurface = visible.get();
    BSurface composite(256, 256, 1);
    composite.Fill(0);
    EightBitSurface = &composite;
    ZBuffer depth(Area);
    ABuffer alpha(Area);
    DepthBuffer = &depth;
    AlphaBuffer = &alpha;
    DepthBuffer->Set_Scroll(200);
    PaletteClass palette(RGBClass(0, 0, 0));
    for (unsigned i = 1; i < 256; ++i) palette[i] = RGBClass(i, i * 17 % 256, i * 23 % 256);
    ConvertClass indices(palette, palette, composite, 1, false);
    EightBitDrawer = &indices;
    ColorScheme scheme;
    scheme.Converter = new LightConvertClass(palette, palette, *target);
    NormalDrawer = scheme.Converter;
    auto* country = new HouseTypeClass("DX11OWNER");
    HouseClass owner(country);
    owner.Scheme = ColorSchemes.Count() - 1;
    PlayerPtr = &owner;
    if (rowsOnly) {
        if (!Check_Voxel_Row_Profiles()) return 1;
        UseVoxelCache = true;
        grizzlyType.IsTurretEquipped = true;
        grizzlyType.NoShadow = false;
        grizzlyType.Speed = SPEED_TRACK;
        grizzlyType.TooBigToFitUnderBridge = true;
        Vehicle grizzly(grizzlyType, owner);
        const DirType north(DIR_N << 8);
        grizzly.PrimaryFacing.Set(north);
        grizzly.SecondaryFacing.Set(north);
        Dx11SpriteRaster raster;
        if (!Check_Voxel_Bands(*device.Get(), *context.Get(), raster, grizzly, grizzlyType, argv[1]) ||
            !Check_Shared_Contact(*device.Get(), *context.Get(), raster, grizzly)) return 1;
        if (!Check_Sun_Shadow(*device.Get(), *context.Get(), raster, grizzly) ||
            !Check_Ramp_Shadow(*device.Get(), *context.Get(), raster, grizzly)) return 1;
        std::printf("PASS %s directional VXL shadow and sloping receiver.\n", argv[1]);
        // The projected sprite queue also serves submerged hulls, ordnance
        // and naval reflections. Exercise their own placements and replays.
        UseVoxelCache = false;
        type.IsTurretEquipped = true;
        type.NoShadow = true;
        type.TurretOffset = 24;
        Vehicle hull(type, owner);
        if (!Check_Dive_Rows(*device.Get(), *context.Get(), raster, hull, type, argv[1])) return 1;
        if (!Check_Ordnance(*device.Get(), *context.Get(), raster, owner)) {
            std::fputs("Projected ordnance or debris failed\n", stderr);
            return 1;
        }
        if (!Check_Rocking_Ship(*device.Get(), *context.Get(), raster, owner, "DEST.VXL", "DEST.HVA")) {
            std::fputs("Naval reflection depth failed\n", stderr);
            return 1;
        }
        std::printf("PASS %s projected ordnance, debris, ship movement and reflection replay.\n", argv[1]);
        return 0;
    }
    if (factoryOnly) {
        UseVoxelCache = false;
        OwnerPhase phase;
        Dx11SpriteRaster factoryRaster;
        std::printf("Factory-only %s\n", argv[1]);
        return Check_Vehicle_Submission(owner, *device.Get(), *context.Get(), factoryRaster, true) ? 0 : 1;
    }
    if (!Check_Snapshot_Lifetime(*type.Voxel.MotLib)) {
        std::fputs("VXL snapshot did not survive model reload or release its generation\n", stderr);
        return 1;
    }
    std::printf("PASS %s: queued VXL replay through reload and destruction.\n", argv[1]);
    if (!Check_Materialized_Bindings(*type.Voxel.MotLib)) return 1;
    std::puts("PASS colliding RLE pose and model bindings, isolated invalidation and rebind.");
    if (!Check_Secondary_Bindings(*type.Voxel.MotLib)) {
        std::fputs("Secondary model or index binding lost its first pose or survived reuse\n", stderr);
        return 1;
    }
    std::printf("PASS %s: direct reservations, secondary index and model bindings, reset and reuse.\n", argv[1]);
    if (!Check_Shadow_Z_State(owner)) {
        std::fputs("UseBuffer shadow miss leaked Z state across a cached body or blocked the next VXL draw\n", stderr);
        return 1;
    }
    std::printf("PASS %s: UseBuffer shadow restores both Z states across a hot body and the next direct draw.\n", argv[1]);
    type.IsTurretEquipped = true;
    type.NoShadow = true;
    type.TurretOffset = 24;
    UseVoxelCache = false;
    Vehicle unit(type, owner);
    {
        FlyLocomotionClass flight;
        flight.Link_To_Object(&unit);
        const Coord saved = unit.PositionCoord;
        Coord flying = saved;
        flying.Z = Map.Get_Height_GL(saved) + 256;
        unit.PositionCoord = flying;
        const auto offset = flight.Shadow_Point();
        if (offset.X || offset.Y != tactical.Z_Lepton_To_Pixel(256) || !offset.Y) {
            std::fputs("Fly vehicle shadow did not follow height above ground\n", stderr);
            return 1;
        }
        type.IsHunterSeeker = true;
        if (flight.Shadow_Point().Y) return 1;
        type.IsHunterSeeker = false;
        unit.PositionCoord = saved;
    }
    Dx11SpriteRaster raster;
    ComPtr<IDXGIDevice> dxgi;
    ComPtr<IDXGIAdapter> adapter;
    DXGI_ADAPTER_DESC desc{};
    if (SUCCEEDED(device.As(&dxgi)) && SUCCEEDED(dxgi->GetAdapter(&adapter)) &&
        SUCCEEDED(adapter->GetDesc(&desc))) std::printf("V2 %s adapter=%ls\n", argv[1], desc.Description);
    const auto checkShips = [&] {
        return Check_Tug(*device.Get(), *context.Get(), raster, owner, false) &&
            Check_Tug(*device.Get(), *context.Get(), raster, owner, true) &&
            Check_Missile_Ship(*device.Get(), *context.Get(), raster, owner) &&
            Check_Naval_Mounts(owner) &&
            Check_Rocking_Ship(*device.Get(), *context.Get(), raster, owner, "DEST.VXL", "DEST.HVA") &&
            Check_Rocking_Ship(*device.Get(), *context.Get(), raster, owner, "AEGIS.VXL", "AEGIS.HVA");
    };
    if (waterOnly) return checkShips() ? 0 : 1;
    if (!Check_Baked_Atlas(*device.Get(), *context.Get(), raster, unit, owner)) return 1;
    std::printf("PASS %s: 32-heading VXL atlas, part colors, depth, composition and wrap.\n", argv[1]);
    Pixels unshadowed, clipped, shadowed;
    if (!Run_Pose(*device.Get(), *context.Get(), raster, unit, DirType(DIR_N << 8), {43, 38}, Area, unshadowed)
        || !Run_Pose(*device.Get(), *context.Get(), raster, unit, DirType(DIR_S << 8), {13, 37}, Rect(3, 4, 80, 64), clipped)) return 1;
    if (!Check_Dive_Rows(*device.Get(), *context.Get(), raster, unit, type, argv[1])) return 1;
    localLights.Configure(true, 1);
    localLights.Begin(42);
    localLights.Add({78,30,20,78,30,20,140,0xffdd99u,1.5f});
    Pixels relit;
    if (!Run_Pose(*device.Get(), *context.Get(), raster, unit, DirType(DIR_N << 8), {43, 38}, Area, relit)
        || relit != unshadowed) return 1;
    localLights.Configure(false, 1);
    unit.IsSinking = true;
    Pixels firstSinking, halfSubmerged;
    if (!Run_Pose(*device.Get(), *context.Get(), raster, unit, DirType(DIR_N << 8), {43, 38}, Area, firstSinking)
        || unit.SinkingYOffset <= tactical.TacPixelY + 38 || firstSinking != unshadowed) return 1;
    unit.SinkingYOffset = tactical.TacPixelY + 38;
    if (!Run_Pose(*device.Get(), *context.Get(), raster, unit, DirType(DIR_N << 8), {43, 38}, Area, halfSubmerged)
        || halfSubmerged == firstSinking) return 1;
    unit.IsSinking = false;
    unit.SinkingYOffset = 0;
    std::printf("PASS %s: first sinking offset, clipped waterline, RGB565/Z and replays.\n", argv[1]);
    UseVoxelCache = true;
    type.UseBuffer = true;
    VoxelDrawSystem::Clear_Z_Buffer();
    Pixels buffered;
    UseVoxelCache = false;
    if (!Run_Pose(*device.Get(), *context.Get(), raster, unit, DirType(DIR_N << 8), {43, 38}, Area, buffered)
        || buffered == unshadowed || VoxelDrawSystem::EnableZBuffer) return 1;
    UseVoxelCache = true;
    if (!Run_Pose(*device.Get(), *context.Get(), raster, unit, DirType(DIR_S << 8), {13, 37},
            Rect(3, 4, 80, 64), buffered, false, nullptr, nullptr, Bands::Normal, CacheStart::Cold)
        || !Run_Pose(*device.Get(), *context.Get(), raster, unit, DirType(DIR_S << 8), {43, 38}, Area, buffered)
        || VoxelDrawSystem::EnableZBuffer) return 1;
    type.UseBuffer = false;
    VoxelDrawSystem::Clear_Z_Buffer();
    ObjectTypeClass::Clear_Voxel_Indexes();
    std::puts("PASS UseBuffer three-part vehicle, direct, clipped, cold, hot and both replays.");
    const auto effect = [&](SceneRasterMode mode, CacheStart start) {
        Pixels result;
        if (Run_Pose(*device.Get(), *context.Get(), raster, unit, DirType(DIR_N << 8), {43, 38}, Area,
                result, false, nullptr, nullptr, Bands::Normal, start, mode)) return true;
        std::fprintf(stderr, "Failed vehicle effect %u at cache start %u\n", unsigned(mode), unsigned(start));
        return false;
    };
    unit.BeingWarpedOut = true;
    if (!effect(SceneRasterMode::Blend50, CacheStart::Cold)
        || !effect(SceneRasterMode::Blend50, CacheStart::Current)
        || !effect(SceneRasterMode::Blend50, CacheStart::AuxiliaryMiss)) return 1;
    unit.BeingWarpedOut = false;
    owner.IsPlayerControl = true;
    unit.Disguised = true;
    unit.DisguiseCreationFrame = Frame;
    if (!effect(SceneRasterMode::Blend25, CacheStart::Cold)) return 1;
    unit.WarpingOut = true;
    if (!effect(SceneRasterMode::Blend75, CacheStart::Current)) return 1;
    unit.WarpingOut = false;
    unit.DisguiseCreationFrame = Frame - 4;
    if (!effect(SceneRasterMode::Blend50, CacheStart::Current)) return 1;
    unit.Disguised = false;
    owner.IsPlayerControl = false;
    unit.Cloak = CLOAKING;
    unit.IsOwnedByPlayer = false;
    type.CloakStages = 16;
    unit.CloakingDevice.Set_Stage(1);
    if (!effect(SceneRasterMode::Blend25, CacheStart::Current)) return 1;
    unit.CloakingDevice.Set_Stage(13);
    if (!effect(SceneRasterMode::Warp50, CacheStart::Current)) return 1;
    unit.Cloak = UNCLOAKED;
    unit.CloakingDevice.Set_Stage(0);
    std::printf("PASS %s: warp in/out, disguise phases, mixed part remaps and cloaking ripple.\n", argv[1]);
    type.DisableVoxelCache = true;
    type.NoShadow = false;
    type.Speed = SPEED_TRACK;
    Pixels coldPose, warmPose;
    if (!Run_Pose(*device.Get(), *context.Get(), raster, unit, DirType(DIR_N << 8), {43, 38}, Area, shadowed,
            true, nullptr, nullptr, Bands::Normal, CacheStart::Cold)
        || unshadowed == shadowed
        || !Run_Pose(*device.Get(), *context.Get(), raster, unit, DirType(DIR_N << 8), {43, 38}, Area, warmPose, true)
        || warmPose != shadowed) return 1;
    if (!Check_Shadow_Reuse(*device.Get(), *context.Get(), raster, unit)) {
        std::fputs("Shadow contour reuse, clear or cache bypass failed\n", stderr);
        return 1;
    }
    std::puts("PASS first ground contour, hot key across turret changes, single-index clear and cache bypass.");
    type.DisableVoxelCache = false;
    if (!Check_Shadow_Reuse(*device.Get(), *context.Get(), raster, unit)) {
        std::fputs("Keyed body or shadow unexpectedly rasterized on the CPU\n", stderr);
        return 1;
    }
    std::puts("PASS keyed vehicle body, turret, barrel and shadow without CPU projection.");
    if (!Check_Clipped_Unit(*device.Get(), *context.Get(), raster, unit)) return 1;
    std::puts("PASS fully clipped vehicle, cold and hot keys, first contour and visible RGB565/Z replays.");
    const auto checkRoadVehicle = [&](const char* name, const char* vxl, const char* hva) {
        auto road = std::make_unique<UnitTypeClass>(name);
        if (!Load_Part(road->Voxel, vxl, hva)) return false;
        road->IsTurretEquipped = road->NoShadow = false;
        road->Speed = SPEED_WHEEL;
        Vehicle car(*road, owner);
        if (!std::strcmp(name, "PTRUCK")) {
            if (!Check_Truck_Scratch(*device.Get(), *context.Get(), car)) return false;
            car.PrimaryFacing.Set(DirType(DIR_E << 8));
            std::printf("PASS %s: PTRUCK 51x45, 0 scratch blits/fills, RGB565/Z, rebuild, invalidation, full-cache RLE.\n", argv[1]);
        }
        return Check_Clipped_Unit(*device.Get(), *context.Get(), raster, car) &&
            Check_Clipped_Shadow(*device.Get(), *context.Get(), raster, car);
    };
    if (!checkRoadVehicle("CAR", "CAR.VXL", "CAR.HVA") ||
        !checkRoadVehicle("PTRUCK", "PTRUCK.VXL", "PTRUCK.HVA")) return 1;
    std::printf("PASS %s: CAR and PTRUCK clipped body, first shadow and visible replay.\n", argv[1]);
    if (!Run_Pose(*device.Get(), *context.Get(), raster, unit, DirType(DIR_N << 8), {43, 38}, Area, coldPose,
            true, nullptr, nullptr, Bands::Normal, CacheStart::Cold) || coldPose != shadowed
        || !Run_Pose(*device.Get(), *context.Get(), raster, unit, DirType(DIR_N << 8), {43, 38}, Area, warmPose, true)
        || warmPose != coldPose) return 1;
    const auto* originalHull = type.VoxelIndex.Fetch_By_Position(0);
    for (auto start : {CacheStart::AuxiliaryMiss, CacheStart::ShadowMiss}) {
        if (!Run_Pose(*device.Get(), *context.Get(), raster, unit, DirType(DIR_N << 8), {43, 38}, Area,
                warmPose, true, nullptr, nullptr, Bands::Normal, start)
            || warmPose != coldPose || type.VoxelIndex.Fetch_By_Position(0) != originalHull) return 1;
    }
    type.NoShadow = true;
    if (!Run_Pose(*device.Get(), *context.Get(), raster, unit, DirType(DIR_S << 8), {13, 37}, Rect(3, 4, 80, 64),
            coldPose, false, nullptr, nullptr, Bands::Normal, CacheStart::Cold) || coldPose != clipped) return 1;
    type.TooBigToFitUnderBridge = true;
    if (!Check_Full_Batch(*device.Get(), *context.Get(), raster, unit)) {
        std::fputs("Multi-batch VXL submission lost a projection or a depth band\n", stderr);
        return 1;
    }
    std::printf("PASS %s: cold, warm and mixed body/shadow caches, contour cleanup and 130 queued VXL draws.\n", argv[1]);

    grizzlyType.IsTurretEquipped = true;
    grizzlyType.NoShadow = false;
    grizzlyType.Speed = SPEED_TRACK;
    grizzlyType.TooBigToFitUnderBridge = true; // A tall unit on open ground still uses one gradient.
    Vehicle grizzly(grizzlyType, owner);
    const DirType north(DIR_N << 8), east(DIR_E << 8);
    grizzly.PrimaryFacing.Set(north);
    grizzly.SecondaryFacing.Set(north);
    if (!Check_Sun_Shadow(*device.Get(), *context.Get(), raster, grizzly)) return 1;
    if (!Check_Ramp_Shadow(*device.Get(), *context.Get(), raster, grizzly)) {
        std::fputs("VXL ramp shadow failed\n",stderr);
        return 1;
    }
    type.NoShadow = false;
    if (!Check_Sun_Shadow(*device.Get(), *context.Get(), raster, unit)) return 1;
    if (!Check_Shadow_Batch(*device.Get(), *context.Get(), raster, unit)) {
        std::fputs("Repeated original shadow batch failed\n",stderr);
        return 1;
    }
    if (!checkShips()) {
        std::fputs("Ship model, selection or rocking failed\n",stderr);
        return 1;
    }
    if (!Check_Ordnance(*device.Get(), *context.Get(), raster, owner)) {
        std::fputs("Sealed projectile or debris failed\n",stderr);
        return 1;
    }
    std::puts("PASS 130 shared shadow draws, rocking DEST/AEGIS, ZBOMB, reflection tags and RGB565/Z replay.");
    if (!Check_Factory_Exit(owner,grizzly)) {
        std::fputs("Factory exit failed\n",stderr);
        return 1;
    }
    if (!Check_Facade(*device.Get(), *context.Get(), raster)) {
        std::fputs("NACNST facade failed\n",stderr);
        return 1;
    }
    type.NoShadow = true;
    if (!Check_Sprite_Shadow(*device.Get(), *context.Get(), raster, "GI.SHP", true) ||
        !Check_Sprite_Shadow(*device.Get(), *context.Get(), raster, "SQD.SHP", false)) {
        std::fputs("SHP sun shadow failed\n", stderr);
        return 1;
    }

    if (!Check_Vehicle_Mounts(*device.Get(), *context.Get(), raster, grizzly)) {
        std::fputs("FAIL vehicle mount state or cache isolation\n", stderr);
        return 1;
    }
    // A change inside a 32-way pitch sector still draws the original pose.
    // Keep this distinct from an actual pitch change, checked above.
    const DirType samePitch((DIR_E << 8) + 256);
    Pixels firstPose, reusedPose;
    BarrelPixels firstBarrel, reusedBarrel;
    ObjectTypeClass::Clear_Voxel_Indexes();
    if (!Run_Pose(*device.Get(), *context.Get(), raster, grizzly, north, {43, 38}, Area, firstPose, true, &samePitch, &firstBarrel)) return 1;
    const auto* hull = grizzlyType.VoxelIndex[0];
    const auto* turret = grizzlyType.AuxVoxelIndex[0];
    const auto* barrel = grizzlyType.AuxVoxel2Index[0];
    if (!hull || !turret || !barrel || grizzlyType.ShadowVoxelIndex.Count() != 1) {
        std::fputs("The Grizzly did not create the default key 0 entries and ground shadow\n", stderr);
        return 1;
    }

    const auto draw_cached_frame = [&](auto check) {
        batch.frameActive = true;
        {
            SpriteBatchScope sprites(LogicalSurface);
            grizzly.Unit_Draw_Voxel({43, 38}, Area, 1200, 0, grizzly.Class);
        }
        const bool ok = check();
        Flush_Sprite_Batch();
        batch.frameActive = false;
        Clear_Batch();
        return ok;
    };
    if (!Check_Voxel_Bands(*device.Get(), *context.Get(), raster, grizzly, grizzlyType, argv[1])) return 1;
    // Change the packed bytes in the same VoxelLibrary. Its live RLE entry
    // still represents the earlier asset, so it must now take the CPU path.
    CCFileClass replacement("HTNKBARL.VXL");
    auto& model = *grizzlyType.AuxVoxel2.VoxLib;
    const int oldSize = model.Get_Data_Size();
    if (!model.Read_File(replacement, 0) || oldSize == model.Get_Data_Size()) return 1;
    const bool fellBack = draw_cached_frame([&] {
        return grizzlyType.AuxVoxel2Index[0] == barrel
            && std::ranges::none_of(batch.pending, [](const auto& draw) { return bool(draw.voxel); });
    });
    if (!fellBack) {
        std::fputs("Replacing VXL bytes in place left a stale projected pose\n", stderr);
        return 1;
    }
    // The hull precedes the barrel in both cold draws. Rebuild the same keys
    // at the same addresses with the replacement data and compare the barrel independently.
    grizzly.BarrelPitch.Set(east);
    ObjectTypeClass::Clear_Voxel_Indexes();
    if (!Run_Pose(*device.Get(), *context.Get(), raster, grizzly, north, {43, 38}, Area, reusedPose, true, &samePitch, &reusedBarrel)) return 1;
    if (grizzlyType.VoxelIndex[0] != hull || grizzlyType.AuxVoxel2Index[0] != barrel || firstBarrel == reusedBarrel) {
        std::fprintf(stderr, "Reset asset check: hull reused = %d, barrel reused = %d, barrel pixels changed = %d\n",
            grizzlyType.VoxelIndex[0] == hull, grizzlyType.AuxVoxel2Index[0] == barrel, firstBarrel != reusedBarrel);
        return 1;
    }
    const auto checkLayers = [&](const char* name, const char* vxl, const char* hva) {
        UnitTypeClass modelType(name);
        if (!Load_Part(modelType.Voxel, vxl, hva) || modelType.Voxel.VoxLib->Get_Layer_Count() != 3
            || modelType.Voxel.MotLib->Get_Layer_Count() != 3) return false;
        modelType.IsTurretEquipped = false;
        modelType.NoShadow = true;
        Vehicle layered(modelType, owner);
        Pixels direct, cold, warm;
        UseVoxelCache = false;
        if (!Run_Pose(*device.Get(), *context.Get(), raster, layered, north, {43, 38}, Area, direct)) return false;
        UseVoxelCache = true;
        if (!Run_Pose(*device.Get(), *context.Get(), raster, layered, north, {43, 38}, Area, cold,
                false, nullptr, nullptr, Bands::Normal, CacheStart::Cold) || direct != cold
            || !Run_Pose(*device.Get(), *context.Get(), raster, layered, north, {43, 38}, Area, warm)
            || cold != warm) return false;
        layered.PrimaryFacing.Set(north);
        layered.TotalFramesWalked = 1;
        modelType.TooBigToFitUnderBridge = true;
        return Run_Pose(*device.Get(), *context.Get(), raster, layered, north, {13, 37}, Rect(3, 4, 80, 64),
            cold, false, nullptr, nullptr, Bands::Normal, CacheStart::Cold)
            && Check_Full_Batch(*device.Get(), *context.Get(), raster, layered);
    };
    if (!checkLayers("DX11SCHP", "SCHP.VXL", "SCHP.HVA") || !checkLayers("DX11SHAD", "SHAD.VXL", "SHAD.HVA")) {
        std::fputs("Three-layer vehicle projection failed\n", stderr);
        return 1;
    }
    std::printf("PASS %s: SCHP and SHAD three-layer VXL, direct, cold, warm, clipped animation and layer budget.\n", argv[1]);
    std::printf("PASS %s: MTNK key 0 hits and cached ground shadow match CPU RGB565/Z, with in-place reload and arena reuse.\n", argv[1]);
    std::printf("PASS %s: Rhino draw orders, clipping, ground shadow, keyed animation and both replay paths match CPU RGB565/Z.\n", argv[1]);
    if (!Check_Layer_Limit(*device.Get(), *context.Get(), raster, owner)) {
        std::fputs("Synthetic 64-layer VXL/HVA vehicle failed\n", stderr);
        return 1;
    }
    std::puts("PASS synthetic 64-layer VXL/HVA vehicle, mixed normal types, cold, hot, animated and UseBuffer.");
    if (!Check_Beam(*device.Get(), *context.Get(), raster, owner)) {
        std::fputs("Building spotlight mismatch\n", stderr);
        return 1;
    }
    if (!Check_Fogged_Turret(*device.Get(), *context.Get(), raster, owner)) {
        std::fputs("Fogged building turret failed\n", stderr);
        return 1;
    }
    if (!Check_World_Voxels(*device.Get(), *context.Get(), raster, owner)) return 1;
    std::printf("PASS %s: aircraft and building VXL, cold/direct/RLE, offscreen first pose, secondary hit, RLE exhaustion, clipping, tint and RGB565/Z.\n", argv[1]);
    return 0;
}
