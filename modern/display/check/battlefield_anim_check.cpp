// SPDX-License-Identifier: GPL-3.0-or-later
// Build against the x64 game objects with check_battlefield_anim.ps1.
#define INCLUDE_COM
#include "always.h"
#include "geometry.h"
#include "_convert.h"
#include "_map.h"
#include "_rect.h"
#include "_rules.h"
#include "_tactica.h"
#include "anim.h"
#include "building.h"
#include "bullet.h"
#include "bullettype.h"
#include "builtype.h"
#include "cell.h"
#include "house.h"
#include "convert.h"
#include "display.h"
#include "draw.h"
#include "dsurface.h"
#include "globals.h"
#include "goptions.h"
#include "lightcon.h"
#include "msanim.h"
#include "particle.h"
#include "partsys.h"
#include "ptype.h"
#include "rules.h"
#include "scheme.h"
#include "session.h"
#include "tactical.h"

#include "abuffer.h"
#include "zbuffer.h"
#include "_surface.h"
#include "game/gpu_sprite_test.h"
#include "game/gpu_shroud.h"
#include "game/view_cull.h"
#include "game/common_scenario.h"
#include "game/spawn_playback.h"
#include "game/battle_view.h"
#include "game/ecs/particle_draw.h"
#include "game/render_effect.h"
#include "display/check/actor_replay.h"
#include <optional>
#include "game/extensions/battle_visuals.h"
#include "game/extensions/yrpp_b_native.h"
#include <d3d11.h>
#include <wrl/client.h>
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <memory>
#include <utility>

extern Rect TacticalDimensions;
namespace FPSCounter { extern unsigned CurrentFrameRate; }

namespace {
using namespace YR::Display;
using Microsoft::WRL::ComPtr;

constexpr int Width = 32, Height = 24;
constexpr unsigned short Background = 0x39e7;
const Rect Bounds(0, 0, Width, Height);
using ScenePixels = std::array<unsigned, Width * Height>;

// The optional second SHP frame shares the body's RLE rows at a different offset.
struct Shape {
    SHPFile file{};
    SHPFrame shadow{};
    std::array<std::array<unsigned char, 8>, 3> rows;

    explicit Shape(unsigned char ink)
    {
        file.Flags = 0;
        file.Width = 6;
        file.Height = 3;
        file.Count = 1;
        auto& frame = file.Frames[0];
        frame.Width = file.Width;
        frame.Height = file.Height;
        frame.Flags = 3;
        frame.Offset = static_cast<int>(reinterpret_cast<const char*>(rows.data()) -
            reinterpret_cast<const char*>(&file));
        rows.fill({8, 0, ink, 0, 2, ink, ink, ink});
    }

    void Add_Shadow()
    {
        file.Count = 2;
        file.Width = 9;
        shadow = file.Frames[0];
        shadow.Left = 3;
    }
};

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

struct Animation {
    Shape shape;
    AnimTypeClass type;
    AnimClass anim;

    Animation(const char* name, unsigned char ink, int z, bool writesDepth)
        : shape(ink), type(name)
    {
        type.ImageData = &shape.file;
        type.UseNormalLight = true;
        type.Layer = LAYER_GROUND;
        anim.Type = &type;
        anim.PositionCoord = Coord(640, 640, 0);
        anim.HeightAGL = 0;
        anim.Height = 0;
        anim.IsInLimbo = false;
        anim.IsFogged = false;
        anim.TranslucencyLevel = 0;
        anim.ZAdjust = z;
        anim.AnimFlags = ShapeFlags_Type(SHAPE_WIN_REL | SHAPE_CENTER | (writesDepth ? SHAPE_ZWRITE : 0));
    }
};

bool Require(bool passed, const char* message)
{
    if (!passed) std::fprintf(stderr, "%s\n", message);
    return passed;
}

struct EffectReplay {
    AnimClass* animation{};
    ParticleClass* particle{};
};

bool Render_Queued(ID3D11Device& device, ID3D11DeviceContext& context, Surface& visible,
    ScenePixels& frame, EffectReplay replay)
{
    SpriteLockScope lock(&visible);
    const auto* pixels = visible.Lock();
    if (!pixels) return false;
    Dx11SpriteRaster raster;
    const SpriteRasterInput input{Width, Height, {}, {}, published.commands,
        published.rows, published.bytes, published.tables, {},
        {pixels, static_cast<std::size_t>(visible.Stride()), published.depth, published.alpha}};
    ID3D11ShaderResourceView* scene{};
    if (replay.particle) {
        using YR::ECS::ActorPass;
        if (!published.actors.Has(ActorPass::Animation) || !published.actors.Has(ActorPass::Particle) ||
            published.actors.Has(ActorPass::Status)) {
            visible.Unlock();
            return Require(false, "published animation and particle layers were not retained");
        }
        auto& anim = *replay.animation;
        auto& point = *replay.particle;
        ObjectClass* anchor = anim.OwnerObject;
        if (!anchor) anchor = &anim;
        const auto native = anchor->PositionCoord;
        const auto position = point.PositionCoord;
        const auto color = point.Color;
        const auto opacity = point.Translucency;
        const auto moved = ReplayActorFrame(visible, input, [&] {
            anchor->PositionCoord = native + Coord(2048, 0, 0);
            point.PositionCoord = position + Coord(0, 1536, 0);
            point.Color = RGBClass(255, 0, 0);
            point.Translucency = 75;
        }, [&](const SpriteRasterInput& owned) {
            scene = raster.Render(device, context, owned);
            return scene;
        });
        anchor->PositionCoord = native;
        point.PositionCoord = position;
        point.Color = color;
        point.Translucency = opacity;
        if (!Require(moved, "sealed effects did not survive changes to anchor and particle")) return false;
    } else {
        scene = raster.Render(device, context, input);
        visible.Unlock();
    }
    if (!scene) return false;

    ComPtr<ID3D11Resource> result;
    scene->GetResource(result.GetAddressOf());
    D3D11_BUFFER_DESC description{};
    ComPtr<ID3D11Buffer> buffer;
    if (FAILED(result.As(&buffer))) return false;
    buffer->GetDesc(&description);
    description.Usage = D3D11_USAGE_STAGING;
    description.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    description.BindFlags = description.MiscFlags = description.StructureByteStride = 0;
    ComPtr<ID3D11Buffer> staging;
    if (FAILED(device.CreateBuffer(&description, nullptr, staging.GetAddressOf()))) return false;
    context.CopyResource(staging.Get(), buffer.Get());
    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (FAILED(context.Map(staging.Get(), 0, D3D11_MAP_READ, 0, &mapped))) return false;
    std::memcpy(frame.data(), mapped.pData, sizeof(frame));
    context.Unmap(staging.Get(), 0);
    return true;
}

struct ExpectedSprite {
    unsigned depthWrite;
    SceneRasterMode mode = SceneRasterMode::LitSprite;
};

struct Scene {
    Tactical tactical;
    std::unique_ptr<DSurface> target{DSurface::Create_Memory_Surface(Width, Height)};
    std::unique_ptr<DSurface> visible{DSurface::Create_Memory_Surface(Width, Height)};
    ZBuffer depth{Bounds};
    ABuffer alpha{Bounds};
    int uniformAlpha = -1;
    int shroudEdge = 0;
    int shroudTop = 0;
    int nearerZ = 32;
    EffectReplay effectReplay{};
    bool prepareEffects{};

    Scene()
    {
        TacticalRect = TacticalDimensions = Bounds;
        const auto center = tactical.Coord_To_Pixel_Absolute(Coord(640, 640, 0));
        tactical.TacPixelX = center.X - 16;
        tactical.TacPixelY = center.Y - 10;
        LogicalSurface = target.get();
        VisibleSurface = visible.get();
        DepthBuffer = &depth;
        AlphaBuffer = &alpha;
    }

    ~Scene()
    {
        batch.frameActive = false;
        Clear_Batch();
        published.commands.clear();
        DisplayClass::Layer[LAYER_GROUND].Clear();
        LogicalSurface = VisibleSurface = nullptr;
        DepthBuffer = nullptr;
        AlphaBuffer = nullptr;
    }

    bool Draw(ID3D11Device& device, ID3D11DeviceContext& context, std::initializer_list<AnimClass*> order,
        bool capture, std::initializer_list<ExpectedSprite> expected, ScenePixels& frame, bool replay)
    {
        Clear_Batch();
        published.commands.clear();
        auto& layer = DisplayClass::Layer[LAYER_GROUND];
        layer.Clear();
        for (auto* anim : order) {
            if (!layer.Submit(anim, false)) return false;
        }
        target->Fill_Rect(Bounds, Background);
        if (shroudTop) target->Fill_Rect({0, 0, Width, shroudTop}, 0);
        for (int y = 0; y < Height; ++y) {
            for (int x = 0; x < Width; ++x) {
                const auto z = x % 4 == 0 ? depth.Get_Scroll_Delta(y) - nearerZ : 0xffff;
                depth.Set(depth.Get_Buffer_Offset({x, y}), 1, static_cast<unsigned short>(z));
                const int light = x < shroudEdge || y < shroudTop ? 0 :
                    uniformAlpha >= 0 ? uniformAlpha : (x % 2 ? 127 : 255);
                alpha.Set(alpha.Get_Buffer_Offset({x, y}), 1, static_cast<unsigned short>(light));
            }
        }

        // WARP is excluded by the game's device policy. Open only the frame gate in this fixture.
        batch.frameActive = capture;
        // The production call is inside the tactical pan, which starts a
        // new light pass before drawing the world and its final markers.
        localLights.Begin(unsigned(Frame));
        {
            if (capture && prepareEffects)
                actorCommands->Prepare(ActorTestCapture::Device(), [] { return true; });
            ActorTestCapture recording(capture && prepareEffects);
            if (capture && prepareEffects && !recording) return false;
            tactical.Draw_Objects(true);
        }
        if (!Require(!YR::ECS::activeActorDraw, "effect pass leaked out of Draw_Objects")) return false;
        if (capture && !replay && effectReplay.particle) {
            using YR::ECS::ActorPass;
            if (!Require(batch.pending.size() == 2 && batch.pending.front().actorPass == ActorPass::Animation &&
                    batch.pending.back().actorPass == ActorPass::Particle && !batch.pending.back().afterWorld &&
                    !batch.actorSources.mixed && batch.actorSources.frame.generation == 43 &&
                    batch.actorSources.frame.tick == Frame, "effect owner, pass or append order differs")) {
                std::fprintf(stderr, "Effect count=%zu first=%d last=%d post=%d mixed=%d scene=%llu tick=%d/%d\n",
                    batch.pending.size(), batch.pending.empty() ? -1 : int(batch.pending.front().actorPass),
                    batch.pending.empty() ? -1 : int(batch.pending.back().actorPass),
                    !batch.pending.empty() && batch.pending.back().afterWorld, batch.actorSources.mixed,
                    batch.actorSources.frame.generation, batch.actorSources.frame.tick, Frame);
                return false;
            }
        }
        if (batch.pending.size() != expected.size()) {
            std::fprintf(stderr, "expected %zu queued draws, got %zu\n", expected.size(), batch.pending.size());
            return false;
        }
        auto next = expected.begin();
        for (const auto& pending : batch.pending) {
            if (!Require(pending.target.surface == target.get() && pending.command.mode == next->mode
                    && pending.command.depthWrite == next->depthWrite, "queued sprite mode or order differs")) return false;
            ++next;
        }

        if (replay) Flush_Sprite_Batch();
        if (!batch.pending.empty()) {
            SpriteCopyScope copy(visible.get(), Bounds, target.get(), Bounds);
            if (!visible->Blit_From(Bounds, *target, Bounds)) return false;
            copy.Commit();
            return Require(published.commands.size() == expected.size(), "sprite commands lost on copy")
                && Render_Queued(device, context, *visible, frame, effectReplay);
        }
        const auto* pixels = static_cast<const unsigned short*>(target->Lock());
        if (!pixels) return false;
        for (int y = 0; y < Height; ++y) {
            for (int x = 0; x < Width; ++x) {
                const auto z = *reinterpret_cast<const unsigned short*>(depth.Get_Buffer_Offset({x, y}));
                frame[y * Width + x] = (static_cast<unsigned>(z) << 16) | pixels[y * (target->Stride() / 2) + x];
            }
        }
        target->Unlock();
        return true;
    }
};

bool Compare(const ScenePixels& expected, const ScenePixels& actual)
{
    for (std::size_t i = 0; i < expected.size(); ++i) {
        if (expected[i] == actual[i]) continue;
        std::fprintf(stderr, "x=%zu y=%zu expected Z/RGB565 %08X, got %08X\n", i % Width, i / Width,
            expected[i], actual[i]);
        return false;
    }
    return true;
}

// Exercise the actual AnimClass virtual coordinate and tactical draw paths.
// Deliberately separate the host's native origin from its visual center.
bool Check_Animation_Anchors(ID3D11Device& device, ID3D11DeviceContext& context, Scene& scene)
{
    struct Host : AnimClass {
        Coord Center_Coord() const override { return Get_Coord() + Coord(16, 0, 8); }
    } host;
    host.PositionCoord = Coord(624, 624, 8);
    host.IsInLimbo = false;
    Animation attached("ANCHORATTACHED", 1, 0, false);
    Animation independent("ANCHORINDEPENDENT", 1, 0, false);
    const Coord local(0, 16, 4);
    attached.anim.PositionCoord = local;
    attached.anim.OwnerObject = &host;
    CellClass ground;
    ground.CellID = Cell(2, 2);
    ground.Height = 0;
    ground.Ramp = 0;
    auto& slot = Map.Array[2 + 2 * MAP_CELL_W];
    auto* previous = std::exchange(slot, &ground);
    const auto run = [&]() {
        if (!Require(Map.Is_Valid(ground.CellID), "anchor fixture ground cell is invalid")) return false;
        for (int moved : {0, 1}) {
            host.PositionCoord = Coord(624 + moved * 16, 624 + moved * 16, 8);
            for (unsigned char mode : {0, 1, 2}) {
                attached.anim.AnchorMode = mode;
                // These values are independent of AnimClass::Center_Coord and
                // of the production render/cull coordinate helper.
                const Coord expected(624 + moved * 16 + (mode == 0 ? 16 : 0),
                    640 + moved * 16, mode == 0 ? 20 : mode == 1 ? 12 : 0);
                if (!Require(attached.anim.Center_Coord() == expected,
                        "attached animation lost host origin, local offset or ground anchor") ||
                    !Require(attached.anim.Get_Coord() == local,
                        "moving the host changed the animation's local offset")) return false;
                independent.anim.PositionCoord = expected;
                if (!Require(independent.anim.Center_Coord() == expected,
                        "independent animation coordinate changed")) return false;
                ScenePixels reference{}, cpu{}, gpu{}, replay{}, empty{};
                if (!scene.Draw(device, context, {}, false, {}, empty, false) ||
                    !scene.Draw(device, context, {&independent.anim}, false, {}, reference, false) ||
                    !Require(reference != empty, "anchor reference did not draw inside the viewport") ||
                    !scene.Draw(device, context, {&attached.anim}, false, {}, cpu, false) ||
                    !Compare(reference, cpu) ||
                    !scene.Draw(device, context, {&attached.anim}, true, {{false}}, gpu, false) ||
                    !Compare(reference, gpu) ||
                    !scene.Draw(device, context, {&attached.anim}, true, {{false}}, replay, true) ||
                    !Compare(reference, replay)) return false;
            }
        }
        return true;
    };
    const bool ok = run();
    DisplayClass::Layer[LAYER_GROUND].Clear();
    attached.anim.OwnerObject = nullptr;
    slot = previous;
    if (ok) std::puts("PASS: Independent and attached animation anchors, local offsets and host movement match CPU, GPU and replay.");
    return ok;
}

// A hand-authored Draw_Shape oracle keeps the submission contract independent
// of AnimClass::Draw_It: a shared CPU/GPU placement bug must fail this check.
bool Check_Animation_Submission(ID3D11Device& device, ID3D11DeviceContext& context, Scene& scene)
{
    Animation normal("SUBMITNORMAL", 1, -7, true);
    normal.shape.Add_Shadow();
    normal.type.Shadow = true;
    normal.type.YDrawOffset = 4;
    Animation tiled("SUBMITTILED", 2, -7, true);
    tiled.type.Tiled = true;
    tiled.type.YDrawOffset = 4;
    const auto snapshot = [&](ScenePixels& frame) {
        const auto* pixels = static_cast<const unsigned short*>(scene.target->Lock());
        if (!pixels) return false;
        for (int y = 0; y < Height; ++y) {
            for (int x = 0; x < Width; ++x) {
                const auto z = *reinterpret_cast<const unsigned short*>(scene.depth.Get_Buffer_Offset({x, y}));
                frame[y * Width + x] = (static_cast<unsigned>(z) << 16)
                    | pixels[y * (scene.target->Stride() / 2) + x];
            }
        }
        scene.target->Unlock();
        return true;
    };
    const auto flags = ShapeFlags_Type(SHAPE_WIN_REL | SHAPE_CENTER | SHAPE_ZWRITE | SHAPE_ALPHA);
    for (bool isTiled : {false, true}) {
        auto& fixture = isTiled ? tiled : normal;
        const auto* image = reinterpret_cast<const ShapeSet*>(&fixture.shape.file);
        ScenePixels empty{}, expected{}, cpu{}, gpu{}, replay{};
        if (!scene.Draw(device, context, {}, false, {}, empty, false)) return false;
        // The fixture world origin projects to (16,10). Height is zero.
        // Tiled draws start half a frame above that origin and advance by
        // three pixels, with a four-unit depth step (3 + floor(3/2)).
        if (isTiled) {
            for (const auto [y, z] : {std::pair{13, -53}, {10, -57}, {7, -61}, {4, -65}, {1, -69}}) {
                Draw_Shape(*scene.target, *AnimDrawer, image, 0, {16, y}, Bounds,
                    ShapeFlags_Type(flags | SHAPE_ZGRAD), 0, z, ZGRAD_90DEG, 1000, 0, 0, 0, {0, 0});
            }
        } else {
            Draw_Shape(*scene.target, *AnimDrawer, image, 0, {16, 14}, Bounds,
                ShapeFlags_Type(flags | SHAPE_ZGRAD), 0, -5, ZGRAD_90DEG, 1000, 0, 0, 0, {0, 0});
            // Stock shadows retain the unshifted ground point and ignore
            // both the body's YDrawOffset and its ZAdjust.
            Draw_Shape(*scene.target, *AnimDrawer, image, 1, {16, 10}, Bounds,
                ShapeFlags_Type(flags | SHAPE_DARKEN), 0, -2, ZGRAD_GROUND, 1000, 0, 0, 0, {0, 0});
        }
        if (!snapshot(expected) || !Require(expected != empty, "submission oracle did not draw")) return false;
        const std::initializer_list<ExpectedSprite> normalCommands{{true}, {true, SceneRasterMode::ShadowSprite}};
        const std::initializer_list<ExpectedSprite> tiledCommands{{true}, {true}, {true}, {true}, {true}};
        const auto commands = isTiled ? tiledCommands : normalCommands;
        if (!scene.Draw(device, context, {&fixture.anim}, false, {}, cpu, false) || !Compare(expected, cpu)
            || !scene.Draw(device, context, {&fixture.anim}, true, commands, gpu, false) || !Compare(expected, gpu)
            || !scene.Draw(device, context, {&fixture.anim}, true, commands, replay, true) || !Compare(expected, replay)) return false;
    }
    std::puts("PASS: Tiled and normal/shadow submission matches independent positions, depth and order on CPU, GPU and replay.");
    return true;
}

// Compare exact scaling against authored, already enlarged RLE, without using
// the production geometry or sampling helpers to construct the reference.
bool Check_Scaled_Shape(ID3D11Device& device, ID3D11DeviceContext& context, Scene& scene)
{
    struct Enlarged {
        SHPFile file{};
        std::array<std::array<unsigned char, 12>, 6> rows;
        explicit Enlarged(unsigned char ink) {
            file.Width = 16; file.Height = 10; file.Count = 1;
            auto& frame = file.Frames[0];
            frame.Left = frame.Top = 2;
            frame.Width = 12; frame.Height = 6; frame.Flags = 3;
            frame.Offset = static_cast<int>(reinterpret_cast<const char*>(rows.data()) -
                reinterpret_cast<const char*>(&file));
            rows.fill({12, 0, ink, ink, 0, 4, ink, ink, ink, ink, ink, ink});
        }
    } referenceOne(1), referenceTwo(2);
    Shape one(1), two(2);
    for (auto* shape : {&one, &two}) {
        shape->file.Width = 8; shape->file.Height = 5;
        shape->file.Frames[0].Left = shape->file.Frames[0].Top = 1;
    }
    // A two-row depth plane crops a third, unscaled draw. The reference
    // has two rows from the outset and no depth plane.
    Shape cropped(3);
    cropped.file.Frames[0].Height = 2;
    Shape body(3), plane(0);
    plane.file.Frames[0].Height = 2;
    plane.file.Frames[0].Flags = 0;
    plane.rows = {};
    const Rect clip(5, 4, 20, 15);
    const auto flags = ShapeFlags_Type(SHAPE_CENTER | SHAPE_WIN_REL | SHAPE_ALPHA | SHAPE_ZWRITE);
    const auto render = [&](bool enlarged, bool capture, bool replay, ScenePixels& picture,
                            SHPReference* cold = nullptr, int residentRows = 0) {
        ScenePixels empty{};
        if (!scene.Draw(device, context, {}, false, {}, empty, false)) return false;
        batch.frameActive = capture;
        {
            SpriteBatchScope sprites(scene.target.get());
            const auto draw = [&](const SHPFile& file, Point2D point) {
                const auto* image = reinterpret_cast<const ShapeSet*>(&file);
                GameExtensions::Battle::ScaleScope scale;
                if (!enlarged) scale.set(image, 2000, true);
                Draw_Shape(*scene.target, *AnimDrawer, image, 0, point, clip, flags,
                    nullptr, -5, ZGRAD_90DEG, 1000, 0, nullptr, 0, {0, 0});
            };
            // First frame crosses the top/left; second crosses the right.
            // Queue both before consuming either: the sampler reuses TLS storage.
            draw(enlarged ? referenceOne.file : one.file, {3, 2});
            draw(enlarged ? referenceTwo.file : two.file, {16, 9});
            const auto* image = reinterpret_cast<const ShapeSet*>(enlarged ? &cropped.file : &body.file);
            const auto* depth = enlarged ? nullptr : cold ? reinterpret_cast<const ShapeSet*>(cold)
                : reinterpret_cast<const ShapeSet*>(&plane.file);
            GameExtensions::Battle::ScaleScope disabledByDepth;
            if (depth) disabledByDepth.set(image, 2000, true);
            if (cold) {
                Draw_Shape(*scene.target, *AnimDrawer, image, 0, {-50, 11}, clip, flags,
                    nullptr, -5, ZGRAD_90DEG, 1000, 0, depth, 0, {3, 1});
                if (!Require(!cold->Loaded, "invisible color frame loaded a depth plane")) return false;
            }
            Draw_Shape(*scene.target, *AnimDrawer, image, 0, {5, 11}, clip, flags,
                nullptr, -5, ZGRAD_90DEG, 1000, 0, depth, 0, {3, 1});
        }
        if (cold && residentRows) {
            if (!Require(cold->Loaded && cold->Data && cold->Data->GetFrameBounds(0).Height == residentRows,
                    "depth reference did not resolve the resident replacement")) return false;
            cold->Unload();
        } else if (cold && !Require(!cold->Loaded && !cold->Data, "missing file became resident")) return false;
        if (!Require(batch.pending.size() == (capture ? 3u : 0u),
                "scaled Draw_Shape lost a partially clipped submission")) return false;
        if (replay) Flush_Sprite_Batch();
        if (capture && !replay) {
            SpriteCopyScope copy(scene.visible.get(), Bounds, scene.target.get(), Bounds);
            if (!scene.visible->Blit_From(Bounds, *scene.target, Bounds)) return false;
            copy.Commit();
            return Require(published.commands.size() == 3, "scaled commands lost on copy")
                && Render_Queued(device, context, *scene.visible, picture, {});
        }
        const auto* pixels = static_cast<const unsigned short*>(scene.target->Lock());
        if (!pixels) return false;
        for (int y = 0; y < Height; ++y) {
            for (int x = 0; x < Width; ++x) {
                const auto z = *reinterpret_cast<const unsigned short*>(scene.depth.Get_Buffer_Offset({x, y}));
                picture[y * Width + x] = (static_cast<unsigned>(z) << 16)
                    | pixels[y * (scene.target->Stride() / 2) + x];
            }
        }
        scene.target->Unlock();
        return Require(picture != empty, "scaled shape reference drew no pixels");
    };
    ScenePixels expected{}, cpu{}, gpu{}, replay{};
    if (!render(true, false, false, expected) || !render(false, false, false, cpu) || !Compare(expected, cpu)
        || !render(false, true, false, gpu) || !Compare(expected, gpu)
        || !render(false, true, true, replay) || !Compare(expected, replay)) return false;
    std::puts("PASS: Exact ScaleScope geometry, partial clipping, depth crop and consecutive samples match authored RLE on CPU, GPU and replay.");

    // A cold SHP has a shared probe cache. A different frame can become
    // resident between that probe and the draw, even with the same index.
    struct Temporary {
        char name[MAX_PATH]{};
        bool created = GetTempFileNameA(".", "yrz", 0, name) != 0;
        bool Erase()
        {
            if (!created || std::remove(name)) return false;
            created = false;
            return true;
        }
        ~Temporary() { if (created) Erase(); }
        bool Put(const Shape& value) const
        {
            auto* f = std::fopen(name, "wb");
            if (!f) return false;
            const bool ok = std::fwrite(&value, sizeof(value), 1, f) == 1;
            return !std::fclose(f) && ok;
        }
    } temp;
    if (!Require(temp.created, "create depth fixture")) return false;
    for (const short rows : {2, 1}) {
        const short preview = 3 - rows;
        cropped.file.Frames[0].Height = rows;
        ScenePixels target = expected;
        if (rows == 1 && !render(true, false, false, target)) return false;
        plane.file.Frames[0].Height = rows;
        ScenePixels resident{};
        if (!render(false, false, false, resident)) return false;
        // ZGRAD_90DEG quantizes a flat copy, but a real Z plane starts
        // at the bottom row. Here the one-row plane starts one unit higher.
        bool differentZ = false;
        for (std::size_t i = 0; i < target.size(); ++i) {
            if (target[i] == resident[i]) continue;
            if (!Require(rows == 1 && resident[i] == target[i] + 0x10000u,
                    "resident plane differs from authored color or native Z")) return false;
            differentZ = true;
        }
        if (!Require(differentZ == (rows == 1), "depth oracle must distinguish one and two rows")) return false;
        for (int pass = 0; pass < 3; ++pass) {
            plane.file.Frames[0].Height = preview;
            if (!Require(temp.Put(plane), "write depth preview")) return false;
            SHPReference cold(temp.name);
            if (!Require(cold.GetFrameBounds(0).Height == preview && !cold.Loaded, "cold depth preview")) return false;
            plane.file.Frames[0].Height = rows;
            if (!Require(temp.Put(plane) && cold.GetFrameBounds(0).Height == preview && !cold.Loaded,
                    "depth preview must remain cached until resolution")) return false;
            ScenePixels resolved{};
            if (!render(false, pass != 0, pass == 2, resolved, &cold, rows)) return false;
            if (!Require(Compare(resident, resolved), "stale depth preview cropped the resident image")) return false;
        }
    }
    std::puts("PASS cold SHP depth growth and shrink use resident bounds on CPU, GPU and software replay.");

    // A failed load must never attach the old scratch plane to the body.
    body.file.Frames[0].Height = 2;
    plane.file.Frames[0].Height = 1;
    if (!Require(temp.Put(plane), "write disappearing depth image")) return false;
    SHPReference missing(temp.name);
    if (!Require(missing.GetFrameBounds(0).Height == 1 && temp.Erase(), "remove depth file after preview"))
        return false;
    if (!render(false, false, false, cpu, &missing) || !Compare(expected, cpu) ||
        !render(false, true, false, gpu, &missing) || !Compare(expected, gpu) ||
        !render(false, true, true, replay, &missing) || !Compare(expected, replay)) return false;
    std::puts("PASS failed depth load does not reuse the temporary plane.");

    // Empty depth pixels cannot allocate a scratch plane or clip the body.
    plane.file.Frames[0].Offset = 0;
    if (!render(false, false, false, cpu) || !Compare(expected, cpu) ||
        !render(false, true, false, gpu) || !Compare(expected, gpu) ||
        !render(false, true, true, replay) || !Compare(expected, replay)) return false;
    std::puts("PASS missing SHP depth pixels preserve the full color crop.");
    return true;
}

// These entry points need a building's animation slots, without creating a
// complete house or submitting the fixture building to a live map.
class TechBuilding : public BuildingClass {
public:
    explicit TechBuilding(NoInitClass const& init) : BuildingClass(init) {}
    Coord Render_Coord() const override { return Coord(640, 640, 0); }
};

// SOV01UMD returns to previously discovered structures after action 51.
// Reopening a foundation must schedule the upper floors without a garrison.
bool Check_Building_Reveal(Scene& scene)
{
    struct Civilian : TechBuilding {
        Civilian() : TechBuilding(NoInitClass()) {}
        Coord Center_Coord() const override { return Render_Coord(); }
        Rect area = Bounds;
        Rect Get_Render_Rect() override { return area; }
        mutable bool drawn = false;
        void Draw_Extras(Point2D&, Rect&) override {}
        void Draw_It(Point2D const& point, Rect const& clip) const override {
            drawn = clip == area;
            if (Class) Draw_Shape(*LogicalSurface, *AnimDrawer, (ShapeSet*)Class->ImageData,
                Shape_Number(), point, clip, ShapeFlags_Type(SHAPE_CENTER | SHAPE_WIN_REL | SHAPE_ZWRITE));
        }
    };
    auto storage = std::make_unique<unsigned char[]>(sizeof(Civilian));
    auto& building = *::new (storage.get()) Civilian;
    building.AbstractFlags = 3;
    building.IsDown = building.IsDiscoveredByPlayer = true;
    building.IsInLimbo = building.IsToDisplay = false;
    auto owner = std::make_unique<unsigned char[]>(sizeof(HouseClass));
    auto* savedPlayer = PlayerPtr;
    PlayerPtr = ::new (owner.get()) HouseClass(NoInitClass());
    CellClass cell;
    cell.CellID = Cell(2, 2);
    cell.Height = 0;
    cell.OccupierPtr = &building;
    auto& slot = Map.Array[2 + 2 * MAP_CELL_W];
    auto* old = std::exchange(slot, &cell);
    auto& layer = DisplayClass::Layer[LAYER_GROUND];
    layer.Clear();
    const bool submitted = layer.Submit(&building, false);
    cell.IsMapped = false;
    Map.Reveal_Nearby_Technos(&cell, PlayerPtr, true);
    bool ok = submitted && !building.IsToDisplay;
    cell.IsMapped = true;
    Map.Reveal_Nearby_Technos(&cell, PlayerPtr, true);
    Map.Reveal_Nearby_Technos(&cell, PlayerPtr, true);
    ok = ok && building.IsToDisplay && scene.tactical.IsToRedraw;
    auto& view = scene.tactical;
    view.LastTacPixelX = view.TacPixelX;
    view.LastTacPixelY = view.TacPixelY;
    scene.tactical.Register_Dirty_Buildings(Bounds);
    ok = ok && !building.IsToDisplay && Tactical::DirtyAreas.Count() == 1
        && Tactical::DirtyAreas[0].Area == Bounds;
    const Rect noPan(0, 0, 0, 0);
    scene.tactical.Render_Buildings(noPan, noPan, false);
    ok = ok && building.drawn;
    building.drawn = false;
    building.IsFogged = true;
    scene.tactical.Render_Buildings(noPan, noPan, false);
    ok = ok && !building.drawn;
    scene.tactical.Reset_Dirty_Rectangles();

    // Reopen a damaged building while the camera is moving. Frame one of
    // this synthetic SHP is offset by three pixels from the intact body.
    BuildingTypeClass type("REVEALFIXTURE");
    Shape art(2);
    art.Add_Shadow();
    type.ImageData = &art.file;
    type.MaxStrength = 100;
    building.Class = &type;
    building.BState = BSTATE_IDLE;
    building.Strength = 20;
    building.Animation.Set_Stage(0);
    building.IsFogged = false;
    building.area = Rect(11, 8, 10, 5);
    scene.target->Fill_Rect(Bounds, Background);
    scene.depth.Fill(0);
    Map.Reveal_Nearby_Technos(&cell, PlayerPtr, true);
    Rect extras = Bounds;
    building.Render(extras, true, true);
    ok &= Require(building.IsToDisplay, "extras consumed the pending building redraw");
    view.LastTacPixelX += 12;
    view.LastTacPixelY += 6;
    view.Register_Dirty_Buildings(Bounds);
    view.Wipe_Depth(false, 12, 6, Bounds);
    ok &= Require(Tactical::DirtyAreas.Count() == 1 && Tactical::DirtyAreas[0].Area == building.area,
        "camera displacement applied twice to the remapped building");
    view.Render_Buildings(noPan, noPan, false);
    ok &= Require(building.Shape_Number() == 1 && building.drawn &&
        scene.target->Get_Pixel({15, 9}) != Background && scene.target->Get_Pixel({12, 9}) == Background,
        "damaged frame missing or replaced by the intact frame");
    view.Reset_Dirty_Rectangles();
    view.LastTacPixelX = view.TacPixelX;
    view.LastTacPixelY = view.TacPixelY;
    type.ImageData = nullptr;
    layer.Clear();
    slot = old;
    cell.OccupierPtr = nullptr;
    PlayerPtr = savedPlayer;
    return Require(ok, "remapped building did not invalidate its full sprite");
}

bool Check_Tech_Animation(ID3D11Device& device, ID3D11DeviceContext& context, Scene& scene)
{
    BuildingTypeClass type("TECHFIXTURE");
    type.NeedsEngineer = true;
    Animation normal("TECHNORMAL", 1, 0, false), damaged("TECHDAMAGED", 2, 0, false);
    normal.shape.Add_Shadow();
    damaged.shape.Add_Shadow();
    for (auto* art : {&normal.type, &damaged.type}) {
        art->End = art->LoopEnd = 2;
        art->MiddleFrameIndex = -1;
        art->Rate = 1;
        art->Normalized = false;
        art->ShouldUseCellDrawer = false;
    }
    auto storage = std::make_unique<unsigned char[]>(sizeof(TechBuilding));
    auto& building = *new (storage.get()) TechBuilding(NoInitClass());
    building.Class = &type;
    building.IsOn = true;
    building.Strength = 100;
    std::strcpy(type.AnimData[BANIM_ACTIVE_ONE].Anim, "TECHNORMAL");
    std::strcpy(type.AnimData[BANIM_ACTIVE_ONE].AnimDamaged, "TECHDAMAGED");
    const auto frameBefore = Frame;
    const auto render = [&](AnimClass& anim, ScenePixels& picture) {
        // The constructor deliberately cannot enter the inactive fixture map.
        // Draw through the production tactical layer using its real SHP data.
        anim.PositionCoord = building.Render_Coord();
        anim.IsInLimbo = false;
        ScenePixels cpu{}, replay{};
        if (!scene.Draw(device, context, {&anim}, false, {}, cpu, false) ||
            !scene.Draw(device, context, {&anim}, true, {{false}}, picture, false) || !Compare(cpu, picture) ||
            !scene.Draw(device, context, {&anim}, true, {{false}}, replay, true) || !Compare(cpu, replay)) return false;
        DisplayClass::Layer[LAYER_GROUND].Clear();
        return true;
    };
    const auto run = [&]() {
        building.PlayAnim("TECHNORMAL", BANIM_ACTIVE_ONE, false, false, 0);
        auto* anim = building.Anims[BANIM_ACTIVE_ONE];
        if (!Require(anim && anim->PowerOff && !anim->Invisible,
                "uncaptured tech must create visible, stopped animation art")) return false;
        ScenePixels first{}, paused{}, hurt{}, restored{};
        if (!render(*anim, first)) return false;
        anim->SkipProcessOnce = false;
        Frame += 10;
        anim->AI();
        if (!Require(anim->Animation.Fetch_Stage() == 0, "uncaptured animation advanced") ||
            !render(*anim, paused) || !Compare(first, paused)) return false;
        Release_Sprite_Device();
        if (!render(*anim, restored) || !Compare(first, restored)) return false;
        building.PlayNthAnim(BANIM_ACTIVE_ONE, true, false, 0);
        anim = building.Anims[BANIM_ACTIVE_ONE];
        if (!Require(anim && anim->Type == &damaged.type && anim->PowerOff,
                "damaged replacement must remain visible and stopped") ||
            !render(*anim, hurt) || !Require(hurt != first, "damage art did not replace normal art")) return false;
        anim->SkipProcessOnce = false;
        Frame += 10;
        anim->AI();
        if (!Require(anim->Animation.Fetch_Stage() == 0, "damaged uncaptured animation restarted")) return false;
        building.HasEngineer = true;
        building.Power_On();
        if (!Require(building.Anims[BANIM_ACTIVE_ONE] == anim && !anim->PowerOff,
                "capture must resume the existing attachment")) return false;
        Frame += 10;
        anim->AI();
        if (!Require(anim->Animation.Fetch_Stage() == 1, "captured attachment did not advance")) return false;
        building.HasEngineer = false;
        building.Power_Off();
        building.PlayNthAnim(BANIM_ACTIVE_ONE, false, false, 0);
        anim = building.Anims[BANIM_ACTIVE_ONE];
        if (!Require(anim && anim->Type == &normal.type && anim->PowerOff,
                "repair replacement must preserve stopped state")) return false;
        type.AnimData[BANIM_ACTIVE_TWO].Powered = false;
        building.PlayAnim("TECHNORMAL", BANIM_ACTIVE_TWO, false, false, 0);
        auto* flag = building.Anims[BANIM_ACTIVE_TWO];
        if (!Require(flag && !flag->PowerOff, "unpowered artwork must retain its configured behavior")) return false;
        type.NeedsEngineer = false;
        building.PlayAnim("TECHNORMAL", BANIM_ACTIVE_THREE, false, false, 0);
        auto* ordinary = building.Anims[BANIM_ACTIVE_THREE];
        if (!Require(ordinary && !ordinary->PowerOff, "ordinary building must not require an engineer")) return false;
        type.IsPowered = true;
        building.PlayAnim("TECHNORMAL", BANIM_ACTIVE_THREE, false, false, 0);
        ordinary = building.Anims[BANIM_ACTIVE_THREE];
        return Require(ordinary && ordinary->PowerOff, "ordinary power loss must still stop powered art");
    };
    const bool ok = run();
    DisplayClass::Layer[LAYER_GROUND].Clear();
    for (const auto slot : {BANIM_ACTIVE_ONE, BANIM_ACTIVE_TWO, BANIM_ACTIVE_THREE}) {
        AnimClass* anim = building.Anims[slot];
        building.Anims[slot] = nullptr;
        delete anim;
    }
    // No ordinary building lifetime began. Its zeroed fixture storage has no
    // registered building, owner, extensions or other allocated members.
    Frame = frameBefore;
    if (ok) std::puts("PASS: uncaptured tech art, stopped damage/repair replacements, capture resume, GPU and replay.");
    return ok;
}
struct RunningEffects {
    YR::Common::Detail::Identity previous = YR::Common::Detail::current;
    RunningEffects() { YR::Common::Detail::current = {43, YR::Common::Phase::Running, 0}; }
    ~RunningEffects() { YR::Common::Detail::current = previous; }
};

// Exercise the real ANIM_DRAW owner fallback and the higher priority SPRITE
// choice without requiring an extension DLL or the game's MIX archives.
bool Check_Animation_Palettes(ID3D11Device& device, ID3D11DeviceContext& context, Scene& scene)
{
    namespace B = GameExtensions::Battle;
    RunningEffects running;
    auto storage = std::make_unique<unsigned char[]>(sizeof(HouseClass));
    auto* owner = ::new (storage.get()) HouseClass(NoInitClass());
    owner->ID = 7001;
    owner->HeapID = HousesType(Houses.Count());
    if (!Houses.Add(owner)) return false;
    auto* player = std::exchange(PlayerPtr, owner);
    PaletteClass unit(RGBClass(0, 0, 0)), custom(RGBClass(0, 0, 0));
    unit[237] = RGBClass(252, 0, 252);
    custom[237] = RGBClass(8, 8, 0);
    HSVClass hue(75, 220, 255);
    owner->Scheme = ColorSchemes.Count() + 1;
    ColorScheme unlit("TEST", hue, unit, unit, 1, true);
    ColorScheme lit("TEST", hue, unit, unit, 53, true);
    LightConvertClass inherited(custom, custom, *scene.target, 1000, 1000, 1000);
    const auto callback = [](void*, const YR_BEventV1* event, YR_BReplyV1* reply) -> int32_t {
        if (event->stage == YR_B_ANIM_DRAW && (event->kind & 4)) {
            reply->value = 1;
            reply->owner = event->owner;
            return YR_B_SET;
        }
        if (event->stage == YR_B_SPRITE) {
            reply->value = event->data.picture.frame;
            reply->count = PlayerPtr->Scheme;
            return YR_B_SET;
        }
        return YR_B_PASS;
    };
    B::Connecting(true);
    const auto remap = B::Service()->subscribe(YR_B_ANIM_DRAW, 0, 42, callback, nullptr);
    B::Connecting(false);
    Animation effect("DESTROY", 237, 0, false);
    auto& anim = effect.anim;
    anim.Owner = owner;
    effect.type.AltPalette = true;
    anim.LightConvert = &inherited;
    const auto draw = [&](ScenePixels& output, bool gpu = false, bool replay = false) {
        return scene.Draw(device, context, {&anim}, gpu, gpu ? std::initializer_list<ExpectedSprite>{{false}} :
            std::initializer_list<ExpectedSprite>{}, output, replay);
    };
    ScenePixels generic{}, real{}, ref{}, gpu{}, replay{};
    scene.uniformAlpha = 127;
    const auto destroy = [&]() {
        if (!Require(remap && B::AnimPalette(B::AnimDraw(anim)) == unlit.Converter, "owner remap not engaged") ||
            !draw(generic)) return false;
        effect.type.AltPalette = false;
        if (!draw(ref) || !Require(ref != generic, "named palette test lacks contrast")) return false;
        effect.type.AltPalette = true;
        std::strcpy(anim.PaletteName, "lib");
        if (!draw(real) || !Require(real == ref, "DestroyAnim lost the building palette to an owner remap") ||
            !draw(gpu, true) || !Compare(ref, gpu) || !draw(replay, true, true) || !Compare(ref, replay)) return false;
        B::Connecting(true);
        const auto sprite = B::Service()->subscribe(YR_B_SPRITE, 0, 43, callback, nullptr);
        B::Connecting(false);
        const bool explicitArt = sprite && draw(real) && Compare(generic, real);
        B::Service()->unsubscribe(sprite);
        return Require(explicitArt, "explicit SPRITE palette lost priority");
    };
    const bool named = destroy();
    if (named) std::puts("PASS: DestroyAnim named palette, generic owner remap and explicit SPRITE priority.");
    anim.PaletteName[0] = 0;
    anim.LightConvert = lit.Converter;
    AnimClass host;
    host.IsInLimbo = false;
    host.Parachute = &anim;
    host.PositionCoord = Coord(640, 640, 2 * LEVEL_LEPTON_H - 75);
    anim.PositionCoord = Coord(0, 0, 75);
    anim.OwnerObject = &host;
    const int cameraY = scene.tactical.TacPixelY;
    scene.tactical.TacPixelY = scene.tactical.Coord_To_Pixel_Absolute(anim.Center_Coord()).Y - 10;
    CellClass ground, air;
    ground.CellID = Cell(2, 2);
    air.CellID = Cell(1, 1);
    ground.Height = air.Height = 0;
    ground.IsMapped = true;
    air.IsMapped = false;
    auto* oldGround = std::exchange(Map.Array[2 + 2 * MAP_CELL_W], &ground);
    auto* oldAir = std::exchange(Map.Array[1 + MAP_CELL_W], &air);
    const auto chute = [&]() {
        ScenePixels empty{};
        if (!scene.Draw(device, context, {}, false, {}, empty, false) ||
            !Require(!ground.Is_Shrouded() && Map.Is_Shrouded(anim.Center_Coord()), "test missed projected black shroud") ||
            !draw(real) || !Require(real == empty, "parachute visible above black shroud") ||
            !scene.Draw(device, context, {&anim}, true, {}, gpu, false) || !Compare(empty, gpu)) return false;
        host.Parachute = nullptr;
        if (!draw(real) || !Require(real != empty, "unrelated host effect suppressed as a canopy")) return false;
        {
            // The native bomb path attaches by type without a reverse link.
            BulletTypeClass type("TESTBOMB");
            BulletClass bomb;
            bomb.Class = &type;
            bomb.IsInLimbo = false;
            bomb.PositionCoord = host.PositionCoord;
            const auto* previous = std::exchange(Rule->BombParachute, &effect.type);
            anim.OwnerObject = &bomb;
            const bool hidden = draw(real) && real == empty;
            anim.OwnerObject = &host;
            Rule->BombParachute = previous;
            if (!Require(hidden, "native bomb parachute bypassed shroud")) return false;
        }
        host.Parachute = &anim;
        const int observer = std::exchange(Session.MultiplayerObserver, 1);
        const bool obscured = draw(real) && real == empty;
        Session.MultiplayerObserver = observer;
        if (!Require(obscured, "observer flag alone bypassed the black shroud")) return false;
        const bool full = std::exchange(YR::Spawn::Replay::drawingFullMap, true);
        const bool shown = draw(ref) && ref != empty;
        YR::Spawn::Replay::drawingFullMap = full;
        if (!Require(shown, "full-map replay hid an airborne parachute")) return false;
        air.IsMapped = true;
        if (!draw(real) || !Require(real != empty, "revealed parachute stayed hidden") ||
            !draw(gpu, true) || !Compare(real, gpu) || !draw(replay, true, true) || !Compare(real, replay)) return false;
        // A revealed anchor may still straddle the black edge. Test the
        // actual alpha lookup, separate from the projected-cell rejection.
        scene.shroudEdge = Width / 2;
        ref = real;
        for (int y = 0; y < Height; ++y) for (int x = 0; x < scene.shroudEdge; ++x) {
            const auto p = y * Width + x;
            if (real[p] != empty[p]) ref[p] &= 0xffff0000u;
        }
        if (!Require(ref != real, "parachute did not cross the shroud edge") ||
            !draw(real) || !Compare(ref, real) || !draw(gpu, true) || !Compare(ref, gpu) ||
            !draw(replay, true, true) || !Compare(ref, replay)) return false;
        // A custom canopy can opt out of the host's cell drawer. Its
        // AltPalette still needs a shaded variant, with or without an owner.
        anim.LightConvert = nullptr;
        effect.type.ShouldUseCellDrawer = false;
        if (!draw(real) || !Require(ref == real, "unlit owner remap bypassed the shroud edge")) return false;
        anim.Owner = nullptr;
        return draw(real) && Require(ref == real, "unowned canopy bypassed the shroud edge") &&
            draw(gpu, true) && Compare(ref, gpu) && draw(replay, true, true) && Compare(ref, replay);
    };
    const bool visible = chute();
    if (visible) std::puts("PASS: Raised and custom parachutes follow projected shroud, partial reveal, GPU and replay.");
    // An attached tech-building marker is offset in screen pixels. Its
    // anchor stays in sight even with every opaque row above the black edge.
    struct OilDerrick : TechBuilding {
        OilDerrick() : TechBuilding(NoInitClass()) {}
        Coord Center_Coord() const override { return Render_Coord(); }
        VisualType Visual_Character(bool, HouseClass const*) const override { return VISUAL_NORMAL; }
    };
    auto oilStorage = std::make_unique<unsigned char[]>(sizeof(OilDerrick));
    auto& oil = *::new (oilStorage.get()) OilDerrick;
    oil.AbstractFlags = 3;
    oil.House = owner;
    anim.OwnerObject = &oil;
    anim.Owner = owner;
    anim.PositionCoord = Coord(0, 0, 0);
    anim.LightConvert = nullptr;
    anim.ZAdjust = -124;
    effect.type.YDrawOffset = -8; // Fit both the ground anchor and raised art in the 24-row scene.
    scene.tactical.TacPixelY = cameraY;
    scene.shroudEdge = 0;
    const auto marker = [&]() {
        ScenePixels empty{};
        const auto check = [&]() {
            return draw(real) && Compare(ref, real) && draw(gpu, true) && Compare(ref, gpu) &&
                draw(replay, true, true) && Compare(ref, replay);
        };
        if (!Require(!Map.Is_Shrouded(anim.Center_Coord()), "building marker anchor not in sight") ||
            !scene.Draw(device, context, {}, false, {}, empty, false) || !draw(ref) ||
            !Require(ref != empty, "revealed building marker missing")) return false;
        const auto revealed = ref;
        const int arrowY = 10 + effect.type.YDrawOffset;
        if (!Require(!std::equal(revealed.begin(), revealed.begin() + arrowY * Width, empty.begin()),
                "marker has no pixels above the shroud edge")) return false;
        for (int edge : {arrowY + 2, arrowY, 0}) {
            scene.shroudTop = edge;
            if (!scene.Draw(device, context, {}, false, {}, empty, false)) return false;
            ref = revealed;
            std::copy_n(empty.begin(), edge * Width, ref.begin());
            if (!Require((ref == empty) == (edge > arrowY), "marker did not straddle the shroud edge")) return false;
            if (!check()) return false;
        }
        return true;
    };
    const bool ownerMarker = marker();
    anim.Owner = nullptr;
    const bool markerVisible = ownerMarker && marker();
    if (markerVisible) std::puts("PASS: Offset building marker follows full and partial shroud on CPU, GPU and replay.");
    DisplayClass::Layer[LAYER_GROUND].Clear();
    Map.Array[2 + 2 * MAP_CELL_W] = oldGround;
    Map.Array[1 + MAP_CELL_W] = oldAir;
    scene.tactical.TacPixelY = cameraY;
    scene.shroudEdge = 0;
    scene.shroudTop = 0;
    scene.uniformAlpha = -1;
    anim.OwnerObject = nullptr;
    anim.Owner = nullptr;
    anim.LightConvert = nullptr;
    host.Parachute = nullptr;
    B::Service()->unsubscribe(remap);
    PlayerPtr = player;
    Houses.Delete(owner);
    return named && visible && markerVisible;
}
#include "actor_effects_check.inc"

bool Check_Effect_Borrows(Scene& scene)
{
    using namespace YR::ECS;
    Animation a("EFFECT", 3, 0, false);
    AnimClass host;
    host.PositionCoord = Coord(640, 640, 0);
    a.anim.OwnerObject = &host;
    const auto view = EffectFrame::Capture(CurrentBattleView());
    if (!Require(view.source.generation == 43 && view.Current(), "effect fixture did not bind the live scene")) return false;
    const auto run = [&] {
        RenderEffectScope outer(view, a.anim);
        if (!EffectCurrent(&a.anim) || !activeActorDraw || activeActorDraw->pass != ActorPass::Animation) return false;
        host.PositionCoord = Coord(641, 640, 0);
        const bool rejected = !EffectCurrent(&a.anim);
        host.PositionCoord = Coord(640, 640, 0);
        if (!rejected) return false;
        a.anim.OwnerObject = nullptr;
        if (EffectCurrent(&a.anim)) return false;
        a.anim.OwnerObject = &host;
        a.anim.IsFogged = true;
        if (EffectCurrent(&a.anim)) return false;
        a.anim.IsFogged = false;
        ++scene.tactical.TacPixelX;
        const bool stale = !EffectCurrent(&a.anim);
        --scene.tactical.TacPixelX;
        if (!stale || !EffectCurrent(&a.anim)) return false;

        ParticleSystemClass system;
        system.OwnerHouse = nullptr;
        system.PositionCoord = Coord(640, 640, 0);
        std::optional<ParticleClass> point{std::in_place};
        point->PositionCoord = system.PositionCoord;
        point->System = &system;
        const auto sample = EffectProjection::Capture(point->PositionCoord, Point2D(13, 16));
        Point2D pixel(0, 0);
        {
            RenderEffectScope inner(view, *point, &sample);
            if (!activeActorDraw || activeActorDraw->pass != ActorPass::Particle ||
                !RenderEffectScope::Project(&*point, point->PositionCoord, pixel) || pixel != Point2D(13, 16) ||
                RenderEffectScope::Project(&*point, Coord(640, 640, 1), pixel)) return false;
            ++Frame;
            const bool expired = !RenderEffectScope::Project(&*point, point->PositionCoord, pixel);
            --Frame;
            if (!expired || !EffectCurrent(&*point)) return false;
            system.Delete_Me();
            if (EffectCurrent(&*point)) return false;
        }
        if (!activeActorDraw || activeActorDraw->pass != ActorPass::Animation) return false;
        point->System = nullptr;
        {
            const auto* before = &*point;
            RenderEffectScope old(view, *point, &sample);
            point.emplace();
            point->PositionCoord = system.PositionCoord;
            if (before != &*point || EffectCurrent(&*point) ||
                RenderEffectScope::Project(&*point, point->PositionCoord, pixel)) return false;
            RenderEffectScope fresh(view, *point, &sample);
            if (!EffectCurrent(&*point)) return false;
        }
        return ParticleLight::Size(0, 0, 90) == 0 && ParticleLight::Size(4, 0, 90) == 90 &&
            ParticleLight::Size(2, 8, 90) == 36 && ParticleLight::Size(6, 8, 100) == 75 &&
            !ParticleSpark::Valid(1, 2, .1) && !ParticleSpark::Valid(-1, 2, .2) &&
            !ParticleSpark::Valid(0, 2, std::numeric_limits<double>::quiet_NaN()) &&
            ParticleSpark::Capture(1, 2, 65533, 6, 4, RGBClass(0, 0, 0), RGBClass(1, 1, 1), .5).depth == -51;
    };
    const bool ok = run();
    a.anim.OwnerObject = nullptr;
    return Require(ok && !activeActorDraw, "effect borrow leaked or accepted changed owner, camera or reused address");
}
} // namespace

int main(int argc, char** argv)
{
    const bool scaledOnly = argc == 3 && !std::strcmp(argv[2], "--scaled-shape");
    const bool effectsOnly = argc == 3 && !std::strcmp(argv[2], "--actor-effects");
    if ((argc != 2 && !scaledOnly && !effectsOnly) || (std::strcmp(argv[1], "warp") && std::strcmp(argv[1], "hardware"))) return 2;
    const bool warpDevice = !std::strcmp(argv[1], "warp");
    SetEnvironmentVariableA("YR_X64_GPU_SPRITES", "1");
    SetEnvironmentVariableA("YR_X64_ECS_WORKERS", "0");
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> context;
    const auto driver = warpDevice ? D3D_DRIVER_TYPE_WARP : D3D_DRIVER_TYPE_HARDWARE;
    if (FAILED(D3D11CreateDevice(nullptr, driver, nullptr, 0, nullptr, 0, D3D11_SDK_VERSION,
            device.GetAddressOf(), nullptr, context.GetAddressOf()))
        || device->GetFeatureLevel() < D3D_FEATURE_LEVEL_11_0) {
        std::fprintf(stderr, "D3D11 %s compute device unavailable.\n", argv[1]);
        return warpDevice ? 1 : 77;
    }

    RulesClass rules;
    Rule = &rules;
    Map.MapClass::One_Time();
    ColorSetup::Set_RGB565();
    Scene scene;
    if (!scene.target || !scene.visible) return 1;
    PaletteClass palette(RGBClass(0, 0, 0));
    palette[1] = RGBClass(220, 70, 30);
    palette[2] = RGBClass(20, 190, 110);
    palette[3] = RGBClass(100, 10, 250);
    ConvertClass drawer(palette, palette, *scene.target, 5, false);
    AnimDrawer = &drawer;

    if (scaledOnly || effectsOnly) {
        const bool ok = effectsOnly ? Check_Actor_Effects(*device.Get(), *context.Get(), scene)
                                    : Check_Scaled_Shape(*device.Get(), *context.Get(), scene);
        AnimDrawer = nullptr;
        return ok ? 0 : 1;
    }
    if (!Check_Animation_Anchors(*device.Get(), *context.Get(), scene)) return 1;
    if (!Check_Animation_Submission(*device.Get(), *context.Get(), scene)) return 1;
    if (!Check_Scaled_Shape(*device.Get(), *context.Get(), scene)) return 1;
    if (!Check_Building_Reveal(scene)) return 1;
    if (!Check_Tech_Animation(*device.Get(), *context.Get(), scene)) return 1;
    if (!Check_Animation_Palettes(*device.Get(), *context.Get(), scene)) return 1;

    Animation first("FIRST", 1, 0, true);
    first.type.Flat = true;
    Animation second("SECOND", 2, -8, false);
    second.anim.PositionCoord = Coord(656, 640, 0);
    Animation blend("BLEND", 3, -4, false);
    Animation warp("WARP", 3, -12, false);
    warp.anim.PositionCoord = Coord(614, 666, 0);
    warp.anim.AnimFlags = ShapeFlags_Type(warp.anim.AnimFlags | SHAPE_PREDATOR);
    warp.type.Translucency = 50;
    LightConvertClass buildingDrawer(palette, palette, *scene.target, 300, 900, 450);
    Animation building("BUILD", 3, -4, false);
    building.shape.Add_Shadow();
    // BuildingClass::PlayAnim creates a depth-reading attachment in the tactical object layer.
    building.anim.IsBuildingAnim = true;
    building.anim.AnimFlags = ShapeFlags_Type(SHAPE_CENTER | SHAPE_WIN_REL | SHAPE_ZREAD);
    Animation delayed("DELAYED", 3, 0, false);
    delayed.anim.LoopDelay = 1;
    Animation fogged("FOGGED", 3, 0, false);
    fogged.anim.IsFogged = true;
    Animation offscreen("OFFSCREEN", 3, 0, false);
    offscreen.anim.PositionCoord = Coord(30000, 30000, 0);

    {
        Clear_Batch();
        batch.frameActive = true;
        scene.alpha.Fill(127);
        auto& cell = Map[second.anim.Center_Coord().As_Cell()];
        const bool mapped = cell.IsMapped;
        cell.IsMapped = false;
        {
            Rect view(0, 0, Width, Height);
            auto capture = Capture_Shroud(&scene.alpha, view);
            if (!capture) return 1;
            std::array<unsigned char, Width * Height> black{};
            Raster::Active_Shroud_Mask(scene.alpha)->Stamp({view, {0, 0}, Width, black,
                Raster::ShroudAsset::Shroud, 0, Raster::ShroudOp::Replace});
            ShroudCullScope world(ShroudCullScope::world, true);
            SpriteBatchScope sprites(LogicalSurface);
            second.anim.Render(view, true, false);
            if (!Require(batch.pending.empty(), "black animation reached the GPU queue")) return 1;
            Raster::ClearShroudRect(scene.alpha, {16, 10, 1, 1});
            second.anim.Render(view, true, false);
            if (!Require(batch.pending.size() == 1, "partial reveal failed to restore animation")) return 1;
        }
        Clear_Batch();
        cell.IsMapped = mapped;
        scene.alpha.Fill(127);
        std::printf("PASS: Fully shrouded animation culled and restored on a one-pixel reveal.\n");
    }
    ScenePixels empty{}, cpu{}, reversed{}, gpu{}, blended{}, fallback{};
    const auto draw = [&](std::initializer_list<AnimClass*> order, bool capture,
                          std::initializer_list<ExpectedSprite> expected, ScenePixels& frame, bool replay = false) {
        return scene.Draw(*device.Get(), *context.Get(), order, capture, expected, frame, replay);
    };
    if (!draw({}, false, {}, empty)
        || !draw({&first.anim, &second.anim}, false, {}, cpu)
        || !draw({&second.anim, &first.anim}, false, {}, reversed)
        || !Require(cpu != empty && cpu != reversed, "opaque fixtures did not exercise color and order")
        || !draw({&first.anim, &second.anim}, true, {{true}, {false}}, gpu) || !Compare(cpu, gpu)) return 1;
    std::printf("PASS: Tactical animations queued in order; %s matches CPU RGB565 and Z.\n", argv[1]);

    for (const auto [percent, mode] : {std::pair{25, SceneRasterMode::Blend25},
            std::pair{50, SceneRasterMode::Blend50}, std::pair{75, SceneRasterMode::Blend75}}) {
        for (bool progressive : {false, true}) {
            // Keep the test SHP on frame zero while advancing Translucent=yes.
            const int stage = progressive ? 1 + percent / 25 * 2 : 0;
            blend.type.Start = -stage;
            blend.type.End = 10;
            blend.anim.Animation.Set_Stage(stage);
            blend.type.Translucent = progressive;
            blend.type.Translucency = progressive ? 0 : percent;
            for (bool writes : {false, true}) {
                blend.anim.AnimFlags = ShapeFlags_Type(SHAPE_WIN_REL | SHAPE_CENTER | (writes ? SHAPE_ZWRITE : 0));
                const auto order = {&first.anim, &blend.anim, &second.anim};
                const std::initializer_list<ExpectedSprite> expected{{true}, {writes, mode}, {false}};
                if (!draw(order, false, {}, blended)
                    || !Require(blended != cpu, "translucent fixture did not affect output")
                    || !draw(order, true, expected, gpu) || !Compare(blended, gpu)
                    || !draw(order, true, expected, fallback, true) || !Compare(blended, fallback)) return 1;
            }
        }
        std::printf("PASS: %d%% translucent animation preserves order, RGB565 and Z on GPU and replay.\n", percent);
    }

    // The RLE warp rectangle ends at x=12, but samples the sprite starting at x=13.
    ScenePixels warpOnly{}, cpuWarp{};
    if (!draw({&warp.anim}, false, {}, warpOnly)
        || !draw({&first.anim, &warp.anim}, false, {}, cpuWarp)
        || !Require(cpuWarp[9 * Width + 11] != warpOnly[9 * Width + 11], "warp did not sample its neighbor")
        || !draw({&first.anim, &warp.anim}, true, {{true}, {false, SceneRasterMode::Warp50}}, gpu) || !Compare(cpuWarp, gpu)
        || !draw({&first.anim, &warp.anim}, true, {{true}, {false, SceneRasterMode::Warp50}}, fallback, true)
        || !Compare(cpuWarp, fallback)) return 1;
    std::puts("PASS: RLE warp samples the preceding sprite outside its own rectangle.");

    if (!draw({&building.anim}, false, {}, cpu) || !Require(cpu != empty, "building fixture did not draw")
        || !draw({&building.anim, &delayed.anim, &fogged.anim, &offscreen.anim}, true, {{false}}, gpu)
        || !Compare(cpu, gpu) || !Require(!offscreen.anim.IsVisible, "offscreen animation marked visible")) return 1;

    building.type.UseNormalLight = false;
    building.type.ShouldUseCellDrawer = true;
    building.anim.LightConvert = &buildingDrawer;
    building.anim.TintColor = 850;
    ScenePixels lit{};
    if (!draw({&building.anim}, false, {}, lit) || !Require(lit != cpu, "attachment ignored its light converter")
        || !draw({&building.anim}, true, {{false}}, gpu) || !Compare(lit, gpu)) return 1;
    building.type.Shadow = true;
    if (!draw({&building.anim}, false, {}, cpu) || !Require(lit != cpu, "attachment shadow did not affect output")
        || !draw({&building.anim}, true, {{false}, {false, SceneRasterMode::ShadowSprite}}, gpu)
        || !Compare(cpu, gpu)) return 1;

    building.anim.TranslucencyLevel = 7;
    const auto attachments = {&first.anim, &building.anim, &second.anim};
    const std::initializer_list<ExpectedSprite> ordered{
        {true}, {false, SceneRasterMode::Blend50}, {false, SceneRasterMode::ShadowSprite}, {false}};
    if (!draw({&first.anim, &second.anim}, false, {}, cpu)
        || !draw(attachments, false, {}, blended) || !Require(blended != cpu, "attachment was fully occluded")
        || !draw(attachments, true, ordered, gpu) || !Compare(blended, gpu)
        || !draw(attachments, true, ordered, fallback, true) || !Compare(blended, fallback)) return 1;
    building.anim.IsFogged = true;
    building.type.ShouldFogRemove = true;
    if (!draw({&building.anim}, true, {}, gpu) || !Compare(empty, gpu)) return 1;
    building.anim.IsFogged = false;
    building.anim.TranslucencyLevel = 16;
    if (!draw({&building.anim}, true, {}, gpu) || !Compare(empty, gpu)) return 1;
    std::puts("PASS: Building attachments preserve independent lighting, shadows, order, replay and visibility.");

    // Scene::Draw replaces only the ground layer. Keep the same particle above it on the air layer.
    Shape smokeFrame(3);
    RunningEffects running;
    if (!Check_Effect_Borrows(scene)) return 1;
    std::puts("PASS: Effect projection, anchors, fog, camera, nested retirement and same-address reuse.");
    ParticleTypeClass smokeType("SMOKE");
    smokeType.BehavesLike = BEHAVIOR_SMOKE;
    smokeType.ImageData = &smokeFrame.file;
    ParticleClass smoke;
    smoke.Class = &smokeType;
    smoke.PositionCoord = Coord(640, 640, 0);
    smoke.IsInLimbo = false;
    smoke.Height = 0;
    smoke.HeightAGL = 0;
    auto& air = DisplayClass::Layer[LAYER_AIR];
    if (smoke.In_Which_Layer() != LAYER_AIR || !air.Submit(&smoke, false)) return 1;

    FPSCounter::CurrentFrameRate = 60;
    Options.DetailLevel = 0;
    if (!draw({}, true, {}, gpu) || !Compare(empty, gpu) || !draw({&first.anim}, false, {}, cpu)) return 1;
    Options.DetailLevel = 2;
    for (const auto [percent, mode] : {std::pair{0, SceneRasterMode::LitSprite},
            std::pair{25, SceneRasterMode::Blend25}, std::pair{50, SceneRasterMode::Blend50},
            std::pair{75, SceneRasterMode::Blend75}}) {
        smoke.Translucency = static_cast<signed char>(percent);
        scene.effectReplay = percent == 25 ? EffectReplay{&first.anim, &smoke} : EffectReplay{};
        const std::initializer_list<ExpectedSprite> expected{{true}, {false, mode}};
        if (!draw({&first.anim}, false, {}, blended)
            || !Require(blended != cpu, "airborne smoke did not affect the ground sprite")
            || !draw({&first.anim}, true, expected, gpu) || !Compare(blended, gpu)
            || !draw({&first.anim}, true, expected, fallback, true) || !Compare(blended, fallback)) return 1;
    }
    Options.DetailLevel = 1;
    if (!draw({}, true, {{false}}, gpu) || !Require(gpu != empty, "low-detail smoke disappeared")) return 1;
    Options.DetailLevel = 2;
    FPSCounter::CurrentFrameRate = 0;
    if (!draw({}, true, {}, gpu) || !Compare(empty, gpu)) return 1;
    FPSCounter::CurrentFrameRate = 60;
    smoke.PositionCoord = Coord(30000, 30000, 0);
    if (!draw({}, true, {}, gpu) || !Compare(empty, gpu)) return 1;
    air.Clear();
    smokeType.ImageData = nullptr;
    std::puts("PASS: Airborne smoke preserves layer order, blending, replay, detail and visibility gates.");

    // This point lies on a solid pixel of the first SHP. ColorAccum interpolates to (200,184,116).
    ParticleTypeClass sparkType("SPARK");
    sparkType.BehavesLike = BEHAVIOR_SPARK;
    if (!sparkType.ColorList.Add(RGBClass(0, 0, 0)) ||
        !sparkType.ColorList.Add(RGBClass(56, 148, 224))) return 1;
    ParticleClass spark;
    spark.Class = &sparkType;
    spark.Color = RGBClass(248, 196, 80);
    spark.ColorAccum = 0.25;
    spark.PositionCoord = Coord(648, 632, 0);
    spark.IsInLimbo = false;
    Point2D point;
    if (!scene.tactical.Coord_To_Pixel(spark.PositionCoord, point) || point.X != 17 || point.Y != 10 ||
        !air.Submit(&spark, false)) return 1;
    constexpr int spot = 10 * Width + 17;
    const std::initializer_list<ExpectedSprite> single{{false, SceneRasterMode::Spark}};
    scene.uniformAlpha = 0;
    if (!draw({}, false, {}, cpu) || !Compare(empty, cpu) || !draw({}, true, {}, gpu) || !Compare(empty, gpu)) return 1;
    for (const auto [light, rgb] : {std::pair{1, 0x0000u}, std::pair{126, 0xc5aeu},
            std::pair{127, 0xcdceu}, std::pair{255, 0xcdceu}}) {
        scene.uniformAlpha = light;
        auto expected = empty;
        expected[spot] = (expected[spot] & 0xffff0000u) | rgb;
        if (!draw({}, false, {}, cpu) || !Compare(expected, cpu)
            || !draw({}, true, single, gpu) || !Compare(cpu, gpu)
            || !draw({}, true, single, fallback, true) || !Compare(cpu, fallback)) return 1;
    }

    // At x=16 the initial Z plane already equals the point's depth. It must still be submitted.
    scene.nearerZ = 50;
    spark.PositionCoord = Coord(640, 640, 0);
    if (!draw({}, false, {}, cpu) || !Require((cpu[spot - 1] & 0xffffu) == Background, "equal Z was not rejected")
        || !draw({}, true, single, gpu) || !Compare(cpu, gpu)
        || !draw({}, true, single, fallback, true) || !Compare(cpu, fallback)) return 1;
    scene.nearerZ = 32;
    spark.PositionCoord = Coord(648, 632, 0);

    // Hardware must use depth written by the earlier command, even when that command hides the point.
    const std::initializer_list<ExpectedSprite> overlap{{true}, {false, SceneRasterMode::Spark}};
    for (int adjustment : {0, -100}) {
        air.Clear();
        first.anim.ZAdjust = adjustment;
        if (!draw({&first.anim}, false, {}, cpu)
            || !Require((cpu[spot] >> 16) != (empty[spot] >> 16), "ground SHP did not write depth at spark")) return 1;
        if (!air.Submit(&spark, false)) return 1;
        auto expected = cpu;
        if (adjustment == 0) expected[spot] = (expected[spot] & 0xffff0000u) | 0xcdceu;
        AnimClass host;
        host.PositionCoord = first.anim.PositionCoord;
        first.anim.PositionCoord = Coord(0, 0, 0);
        first.anim.OwnerObject = &host;
        scene.effectReplay = {&first.anim, &spark};
        const bool same = draw({&first.anim}, false, {}, blended) && Compare(expected, blended)
            && draw({&first.anim}, true, overlap, gpu) && Compare(blended, gpu)
            && draw({&first.anim}, true, overlap, fallback, true) && Compare(blended, fallback);
        scene.effectReplay = {};
        first.anim.OwnerObject = nullptr;
        first.anim.PositionCoord = host.PositionCoord;
        if (!same) return 1;
    }
    first.anim.ZAdjust = 0;
    Options.DetailLevel = 0;
    if (!draw({}, true, {}, gpu) || !Compare(empty, gpu)) return 1;
    Options.DetailLevel = 2;
    spark.PositionCoord = Coord(30000, 30000, 0);
    if (!draw({}, true, {}, gpu) || !Compare(empty, gpu)) return 1;
    air.Clear();
    std::puts("PASS: Spark lighting, visibility and ordered read-only depth agree on GPU and replay.");
    AnimDrawer = nullptr;
    return 0;
}
