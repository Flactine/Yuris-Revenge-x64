// SPDX-License-Identifier: GPL-3.0-or-later
// Off-screen production HUD comparison. See check_unit_hud.ps1.
#define INCLUDE_COM
#include "always.h"
#include "geometry.h"
#include "_convert.h"
#include "_map.h"
#include "_rect.h"
#include "_rules.h"
#include "_tactica.h"
#include "bomb.h"
#include "aircraft.h"
#include "airctype.h"
#include "building.h"
#include "builtype.h"
#include "ccfile.h"
#include "cd.h"
#include "cell.h"
#include "display.h"
#include "draw.h"
#include "globals.h"
#include "house.h"
#include "houstype.h"
#include "infantry.h"
#include "infatype.h"
#include "laser.h"
#include "ini.h"
#include "mixfile.h"
#include "msanim.h"
#include "goptions.h"
#include "palette.h"
#include "pk.h"
#include "ramfile.h"
#include "rules.h"
#include "scenario.h"
#include "tactical.h"
#include "unit.h"
#include "unittype.h"
#include <string>
#include <thread>
#include "display/check/actor_replay.h"
#include "game/ground_view.h"
#include "game/battle_view.h"
#include "game/ecs/parallel.h"
#include "game/ecs/visible_draw.h"
#include "game/common_object.h"
#include "game/extensions/visible_art.h"
#include "game/extensions/yrpp_b.h"
#include "game/extensions/selected_display_api.h"
#include "game/render_effect.h"

extern Rect TacticalDimensions;
extern const char Keys[];

namespace {
using namespace YR::Display;
using Microsoft::WRL::ComPtr;

constexpr int Width = 144, Height = 96;
constexpr unsigned short Background = 0x39e7;
const Rect Area(0, 0, Width, Height);
const Rect Window(7, 6, Width - 16, Height - 12);
using Pixels = std::array<unsigned, Width * Height>;

struct ColorSetup : DSurface {
    static void Set_RGB565()
    {
        PrimaryColorMode = COLORMODE_565;
        RedRight = 11;
        RedLeft = BlueLeft = 3;
        GreenRight = 5;
        GreenLeft = 2;
        BlueRight = 0;
        HalfbrightMask = 0x7bef;
        QuarterbrightMask = 0x39e7;
    }
};

using Shapes = ActorMarkerShapes;

// Bypass locomotion and body assets, but run the real object traversal, selection,
// health, cargo, veterancy, self-healing and talk-bubble code.
template<class Base>
struct HudFoot final : Base {
    HudFoot() : Base(nullptr, nullptr) {}
    bool Limbo() override { return true; }
    Coord Destination_Coord(TechnoClass*) const override { return this->Center_Coord(); }
    bool Render(Rect& clip, bool, bool) const override
    {
        if (body) {
            Point2D at;
            TacticalMap->Coord_To_Pixel(this->Center_Coord(), at);
            Draw_Shape(*LogicalSurface, *NormalDrawer, body, 7, at + Point2D(1, -26), clip,
                ShapeFlags_Type(SHAPE_CENTER | SHAPE_WIN_REL | SHAPE_ALPHA | SHAPE_ZWRITE));
        }
        return true;
    }
    const ShapeSet* body = nullptr;
};

void Require(bool ok, const char* what)
{
    if (!ok) {
        std::fprintf(stderr, "FAIL %s\n", what);
        std::exit(1);
    }
}

// Exercise the native aircraft foreground with one registered aircraft while
// isolating locomotion and theater body assets from this HUD-only fixture.
struct HudAircraft final : AircraftClass {
    enum class Change { None, Transfer, Reuse, Depart, MoveCamera };
    Change change = Change::None;
    mutable bool probingArt{};
    mutable int artReads{};
    const TechnoTypeClass* Techno_Type_Class() const override
    {
        if (!probingArt) return AircraftClass::Techno_Type_Class();
        ++artReads;
        return nullptr; // Record the very first type lookup, before any DLL invocation.
    }
    HudAircraft() : AircraftClass(nullptr, nullptr) {}
    bool Limbo() override { return true; }
    Coord Destination_Coord(TechnoClass*) const override { return Center_Coord(); }
    LayerType In_Which_Layer() const override { return HeightAGL > 0 ? LAYER_TOP : LAYER_GROUND; }
    bool Render(Rect&, bool, bool) const override
    {
        CheckProjection("aircraft body receives current ECS projection");
        ++bodyDraws;
        auto* self = const_cast<HudAircraft*>(this);
        switch (change) {
            case Change::None: break;
            case Change::Transfer: self->House = nullptr; break;
            case Change::Reuse: {
                using GameExtensions::Battle::Marker::ArtPass;
                const auto* prior = ArtPass::active;
                const bool wasActive = IsActive;
                self->IsActive = true;
                probingArt = true;
                { ArtPass normal(this, 0, 0); }
                Require(artReads == 1 && ArtPass::active == prior, "visible-art positive control");
                {
                    ArtPass stale(this, 0, 0);
                    Require(TargetTracker.Remove_Index(ID) && TargetTracker.Add_Index(ID, self),
                        "replace aircraft registration at the very same address");
                }
                Require(artReads == 1 && ArtPass::active == prior, "visible art skipped a retired actor");
                probingArt = false;
                self->IsActive = wasActive;
                break;
            }
            case Change::Depart: self->IsInLimbo = true; break;
            case Change::MoveCamera: ++TacticalMap->TacPixelX; break;
        }
        return true;
    }
    void Draw_Post_Render(const Point2D& point, const Rect& clip) const override
    {
        CheckProjection("aircraft foreground receives current ECS projection");
        const auto ref = YR::Common::Reference(*this);
        if (YR::Common::Scenario().phase == YR::Common::Phase::Running) {
            Require(ref.registration && YR::Common::Resolve(ref).object == this,
                "aircraft foreground has a live Common reference");
            ++publishedDraws;
        } else {
            Require(!ref.registration, "aircraft native reference bypasses publication");
            ++nativeDraws;
        }
        AircraftClass::Draw_Post_Render(point, clip);
    }
    void CheckProjection(const char* message) const
    {
        const auto* input = YR::ECS::visibleDrawInput;
        Require(input && input->Identity(TargetTracker, ID, RTTI_AIRCRAFT) &&
            input->Position(PositionCoord, IsOnBridge) && input->Center(Center_Coord()), message);
    }
    mutable int bodyDraws = 0, nativeDraws = 0, publishedDraws = 0;
};

void Read(Surface& surface, Pixels& image)
{
    const auto* pixels = static_cast<const unsigned short*>(surface.Lock());
    Require(pixels != nullptr, "read surface");
    for (int y = 0; y < Height; ++y) {
        for (int x = 0; x < Width; ++x) {
            const auto z = *reinterpret_cast<unsigned short*>(DepthBuffer->Get_Buffer_Offset({x, y}));
            image[y * Width + x] = (unsigned(z) << 16) | pixels[y * (surface.Stride() / 2) + x];
        }
    }
    surface.Unlock();
}

void Compare(const Pixels& expected, const unsigned* actual, const char* pass)
{
    for (std::size_t i = 0; i < expected.size(); ++i) {
        if (actual[i] == expected[i]) continue;
        std::fprintf(stderr, "%s x=%zu y=%zu expected Z/RGB565 %08x got %08x\n",
            pass, i % Width, i / Width, expected[i], actual[i]);
        std::exit(1);
    }
}

// Keep the native center, pre-render and foreground hooks while avoiding
// a dependency on theater-specific building art in the offscreen check.
struct HudBuilding final : BuildingClass {
    using BuildingClass::BuildingClass;
    enum class Change { None, Transfer, Fog, Reuse };
    Change change = Change::None;
    bool Render(Rect&, bool, bool) const override
    {
        if (requireProjection) {
            const auto* input = YR::ECS::visibleDrawInput;
            Require(input && input->Identity(TargetTracker, ID, RTTI_BUILDING) &&
                input->Position(PositionCoord, IsOnBridge) && input->Center(Center_Coord()),
                "building body receives registered ECS projection");
            const auto origin = Render_Coord();
            Require(input->render.ready && input->render.accepted && input->render.x == origin.X &&
                input->render.y == origin.Y && input->render.z == origin.Z,
                "early repair marker published the distinct render origin");
            const auto* active = YR::ECS::activeActorDraw;
            if (YR::Common::Scenario().phase == YR::Common::Phase::Running)
                Require(active && active->pass == YR::ECS::ActorPass::Body && input->actor.registration,
                    "building extras use the registered body pass");
            else Require(!active, "unregistered building takes the native path");
            ++projectionDraws;
        }
        auto* self = const_cast<HudBuilding*>(this);
        switch (change) {
            case Change::None: break;
            case Change::Transfer: self->House = nullptr; break;
            case Change::Fog: self->IsFogged = true; break;
            case Change::Reuse:
                Require(TargetTracker.Remove_Index(ID) && TargetTracker.Add_Index(ID, self),
                    "replace building registration at the same address");
                break;
        }
        return true;
    }
    bool requireProjection = false;
    mutable int projectionDraws = 0;
};

struct Pass {
    bool early = false;
    bool world = false;
    bool shadow = false;
    bool shroud = false;
    bool selectionFrame = false;
    bool repairPosition = false;
    SHPReference* reload = nullptr;
    std::array<int, 4> passengerFrames{-1};
    std::vector<int> ammoFrames;
    int healthFrame = -1;
    int healthPips = 0;
    int healthY = -1;
    // The software reference retains native foreground traversal but makes
    // Common publication unavailable. The captured pass uses the same actor
    // in Running, then verifies GPU and both software replay paths against it.
    bool nativeReference = false;
    LayerType layer = LAYER_GROUND;
    bool extensionTiles = false;
    bool battleEffects = false;
};

struct Scene {
    ID3D11Device& device;
    ID3D11DeviceContext& context;
    Tactical& tactical;
    Dx11SpriteRaster raster;

    void Render(const Pixels& expected, TechnoClass& subject)
    {
        SpriteLockScope inspect(VisibleSurface);
        const auto* pixels = VisibleSurface->Lock();
        Require(pixels != nullptr, "visible base");
        auto* mask = published.shroud.Source();
        const SpriteRasterInput input{Width, Height, {}, {}, published.commands, published.rows,
            published.bytes, published.tables, {},
            {pixels, std::size_t(VisibleSurface->Stride()), published.depth,
                mask ? std::span<const unsigned short>{} : published.alpha, {}, mask}};
        ID3D11ShaderResourceView* view{};
        if (published.actors.Empty()) {
            view = raster.Render(device, context, input);
            VisibleSurface->Unlock();
        } else {
            const int hp = subject.Strength, ammo = subject.Ammo;
            const auto replay = ReplayActorFrame(*VisibleSurface, input, [&] {
                subject.Strength = hp > 1 ? 1 : 100;
                subject.Ammo = ammo ? 0 : 8;
            }, [&](const SpriteRasterInput& owned) {
                view = raster.Render(device, context, owned);
                return view;
            });
            subject.Strength = hp;
            subject.Ammo = ammo;
            Require(replay, "sealed actor HUD survives a tick, damage and reload");
        }
        Require(view != nullptr, "DX11 render");

        // Only this off-screen check reads the GPU result back.
        ComPtr<ID3D11Resource> resource;
        view->GetResource(resource.GetAddressOf());
        ComPtr<ID3D11Buffer> buffer, staging;
        Require(SUCCEEDED(resource.As(&buffer)), "scene buffer");
        D3D11_BUFFER_DESC desc{};
        buffer->GetDesc(&desc);
        desc.Usage = D3D11_USAGE_STAGING;
        desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        desc.BindFlags = desc.MiscFlags = desc.StructureByteStride = 0;
        Require(SUCCEEDED(device.CreateBuffer(&desc, nullptr, staging.GetAddressOf())), "staging");
        context.CopyResource(staging.Get(), buffer.Get());
        D3D11_MAPPED_SUBRESOURCE mapped{};
        Require(SUCCEEDED(context.Map(staging.Get(), 0, D3D11_MAP_READ, 0, &mapped)), "map");
        Compare(expected, static_cast<const unsigned*>(mapped.pData), "GPU");
        context.Unmap(staging.Get(), 0);
    }

    void Check(const char* name, TechnoClass& subject, Point2D position, int count, Pass pass = {})
    {
        const auto center = tactical.Coord_To_Pixel_Absolute(subject.Center_Coord());
        tactical.TacPixelX = center.X - position.X;
        tactical.TacPixelY = center.Y - position.Y;
        auto& layer = DisplayClass::Layer[pass.layer];
        Require(layer.Submit(&subject, false), "submit unit");
        const bool site = subject.RTTI == RTTI_BUILDING && !pass.early;
        Pixels expected, base, actual;
        for (bool capture : {false, true}) {
            Clear_Batch();
            batch.frameActive = false;
            LogicalSurface->Fill(Background);
            for (int y = 0; y < Height; ++y) {
                for (int x = 0; x < Width; ++x) {
                    const unsigned short lights[] = {0, 47, 127, 183, 255};
                    DepthBuffer->Set(DepthBuffer->Get_Buffer_Offset({x, y}), 1, x % 2 ? 0 : 0xffff);
                    AlphaBuffer->Set(AlphaBuffer->Get_Buffer_Offset({x, y}), 1, lights[(x + y) % 5]);
                }
            }
            Read(*LogicalSurface, base);
            localLights.Begin(unsigned(Frame));
            batch.frameActive = capture;
            if (pass.shroud) {
                Shapes mask(false);
                auto scope = Capture_Shroud(AlphaBuffer, Area, capture);
                Require(bool(scope) == capture, "shroud capture");
                Raster::DrawShroudFrame(*AlphaBuffer, mask.file, 0,
                    Window.Top_Left() + position + Point2D(-2, -28), Area, 0);
            }
            {
                SpriteLockScope lock(LogicalSurface);
                Require(LogicalSurface->Lock() != nullptr, "foreground lock");
            }
            {
                const auto savedPhase = YR::Common::Detail::current.phase;
                if ((pass.nativeReference || site) && !capture)
                    YR::Common::Detail::current.phase = YR::Common::Phase::Idle;
                PrimitiveBatchScope primitives(LogicalSurface);
                if (pass.early) Tactical::Draw_Render_Hooks(&subject, Window);
                else tactical.Draw_Objects(true);
                if (pass.battleEffects) {
                    // The beam is destroyed before the world is published.
                    const auto a = subject.Center_Coord();
                    LaserDrawClass beam(a, a + Coord(64, -64, 0), 0, false, RGBClass(231, 94, 20),
                        RGBClass(0, 0, 0), RGBClass(0, 0, 0), 8, false, false, 1.f, 1.f);
                    Draw_Tactical_Effects(tactical, *LogicalSurface);
                }
                YR::Common::Detail::current.phase = savedPhase;
            }
            LogicalSurface->Unlock();
            Require(!Is_Sprite_Capture_Active(LogicalSurface), "batch leaked");
            Require(!YR::ECS::activeActorDraw, "actor scope leaked");
            if (!capture) {
                Read(*LogicalSurface, expected);
                Require((expected != base) == (count != 0), "missing or unexpected reference pixels");
                if (pass.extensionTiles) {
                    for (const int phase : {YR_B_MARKER_BEFORE, YR_B_MARKER_AFTER}) {
                        const auto i = (Window.Y + phase) * Width + Window.X + 1;
                        Require((expected[i] & 0xffff) == 0 && expected[i+1] == base[i+1] &&
                            (expected[i+2] & 0xffff) != Background, "callback black, hole and tint");
                    }
                }
                if (pass.battleEffects) {
                    // Both extension writes hit the same pixel, in order.
                    const auto i = (Window.Y + 7) * Width + Window.X + 3;
                    Require((expected[i] & 0xffff) == 0x800f, "extension red over blue");
                    Require((expected[i+2] & 0xffff) == 0x07e0 && (expected[i+5] & 0xffff) == 0x07e0 &&
                        (expected[i+6] & 0xffff) == 0xf801 && (expected[i+7+Width] & 0xffff) == 0xf801 &&
                        expected[i+8] == base[i+8], "line and fill use the viewport origin exactly once");
                }
                if (pass.reload) pass.reload->Unload();
                continue;
            }
            if ((count >= 0 && int(batch.pending.size()) != count) || (count < 0 && batch.pending.empty())) {
                std::fprintf(stderr, "%s expected %d commands, got %zu\n", name, count, batch.pending.size());
                if (pass.battleEffects) for (const auto& item : batch.pending)
                    if (item.actorPass != YR::ECS::ActorPass::Status)
                        std::fprintf(stderr, "  pass=%u mode=%u at %d,%d (%dx%d)\n",
                            unsigned(item.actorPass), unsigned(item.command.mode), item.command.x, item.command.y,
                            item.command.width, item.command.height);
                std::exit(1);
            }
            if (pass.extensionTiles)
                Require(batch.pending.front().command.mode == SceneRasterMode::ExtensionArgb &&
                    batch.pending.back().command.mode == SceneRasterMode::ExtensionArgb,
                    "extension tiles surround the native foreground");
            if (pass.repairPosition) {
                // The first marker is the wrench. Its source origin is (2, 1)
                // in a 10x6 shape; calculate its screen bounds independently
                // of the shared CPU/GPU traversal and projection cache.
                const auto render = tactical.Coord_To_Pixel_Absolute(subject.Render_Coord());
                const auto& wrench = batch.pending.front().command;
                Require(wrench.x == Window.X + render.X - tactical.TacPixelX - 5 + 2 &&
                    wrench.y == Window.Y + render.Y - tactical.TacPixelY - 3 + 1,
                    "repair uses current render coordinate and camera");
            }
            bool sawShadow = false;
            bool sawSelectionFrame = false;
            if (pass.battleEffects) {
                const auto n = batch.pending.size();
                Require(n >= 6, "missing effect commands");
                const auto tail = [&](std::size_t index, YR::ECS::ActorPass source, SceneRasterMode mode) {
                    const auto& item = batch.pending[n - 6 + index];
                    Require(item.actorPass == source && item.command.mode == mode &&
                        item.afterWorld && !item.command.depthWrite, "post-object effect order and depth");
                };
                tail(0, YR::ECS::ActorPass::PostEffect, SceneRasterMode::Laser);
                tail(1, YR::ECS::ActorPass::BattleCanvas, SceneRasterMode::Solid);
                tail(2, YR::ECS::ActorPass::BattleCanvas, SceneRasterMode::Solid);
                tail(3, YR::ECS::ActorPass::BattleCanvas, SceneRasterMode::Solid);
                tail(4, YR::ECS::ActorPass::BattleCanvas, SceneRasterMode::Laser);
                tail(5, YR::ECS::ActorPass::BattleCanvas, SceneRasterMode::ExtensionArgb);
            }
            for (const auto& pending : batch.pending) {
                if (pass.battleEffects && &pending >= &batch.pending[batch.pending.size() - 6]) {
                    const auto& cmd = pending.command;
                    const Rect bounds(cmd.x, cmd.y, cmd.width, cmd.height);
                    Require(Intersect(Window, bounds) == bounds, "post-object clip");
                    continue;
                }
                if (pass.nativeReference)
                    Require(pending.actorPass == YR::ECS::ActorPass::Status && pending.afterWorld,
                        "aircraft status reached the ordered foreground");
                if (site)
                    Require(pending.actorPass == (pending.afterWorld ? YR::ECS::ActorPass::Status :
                        YR::ECS::ActorPass::Underlay), "early building overlay and late status remain separate");
                const auto& cmd = pending.command;
                const Rect bounds(cmd.x, cmd.y, cmd.width, cmd.height);
                Require(Intersect(Window, bounds) == bounds, "outside clip");
                if (pass.world && &pending == &batch.pending.front()) {
                    Require(cmd.depthWrite, "body order");
                    continue;
                }
                if (cmd.mode == SceneRasterMode::ExtensionArgb) {
                    const bool first = &pending == &batch.pending.front();
                    Require(pass.extensionTiles && !cmd.depthWrite && cmd.width == 3 && cmd.height == 1 &&
                        cmd.x == Window.X + 1 && (first || &pending == &batch.pending.back()) &&
                        cmd.y == Window.Y + (first ? YR_B_MARKER_BEFORE : YR_B_MARKER_AFTER),
                        "extension tiles must preserve HUD order, translation and depth");
                    continue;
                }
                if (pass.selectionFrame && cmd.mode == SceneRasterMode::DepthShadedLine) {
                    Require(!cmd.depthWrite, "selection frame must preserve scene depth");
                    sawSelectionFrame = true;
                    continue;
                }
                Require(!cmd.depthWrite && cmd.baseZ == -1, "foreground depth");
                sawShadow |= cmd.mode == SceneRasterMode::ShadowSprite;
            }
            Require(sawShadow == pass.shadow, "self-heal shadow");
            Require(sawSelectionFrame == pass.selectionFrame, "selection frame capture");
            if (pass.passengerFrames[0] >= 0) {
                // These synthetic cases end with four unclipped cargo stamps.
                // Check the chosen SHP frames independently of the software
                // reference, which shares the same Ares slot calculation.
                const auto& frames = pass.passengerFrames;
                Require(batch.pending.size() >= frames.size(), "missing cargo slots");
                const auto first = batch.pending.size() - frames.size();
                const auto* bytes = reinterpret_cast<const unsigned char*>(batch.bytes.data());
                for (std::size_t i = 0; i < frames.size(); ++i) {
                    const auto& cmd = batch.pending[first + i].command;
                    const auto& row = batch.rows[cmd.firstRow];
                    Require(cmd.width == 6 && cmd.height == 4 && row.rleSize &&
                        bytes[row.rleOffset] == 1 + frames[i], "Ares passenger frame");
                }
            }
            if (!pass.ammoFrames.empty()) {
                const auto first = batch.pending.size() - pass.ammoFrames.size();
                const auto* bytes = reinterpret_cast<const unsigned char*>(batch.bytes.data());
                for (std::size_t i = 0; i < pass.ammoFrames.size(); ++i) {
                    const auto& cmd = batch.pending[first + i].command;
                    const auto& row = batch.rows[cmd.firstRow];
                    Require(cmd.width == 6 && cmd.height == 4 && row.rleSize &&
                        bytes[row.rleOffset] == 1 + pass.ammoFrames[i], "native ammo frame");
                    if (i) {
                        const auto& previous = batch.pending[first + i - 1].command;
                        Require(cmd.x == previous.x + 4 && cmd.y == previous.y, "native ammo spacing");
                    }
                }
            }
            if (pass.healthFrame >= 0) {
                // Inspect synthetic SHP data independently of CPU/GPU agreement.
                // Veterancy is emitted before the board, so identify HP frames
                // by their distinctive first-row ink rather than queue position.
                const auto* bytes = reinterpret_cast<const unsigned char*>(batch.bytes.data());
                int pips = 0;
                for (const auto& pending : batch.pending) {
                    const auto& cmd = pending.command;
                    const auto& row = batch.rows[cmd.firstRow];
                    if ((pass.healthY < 0 || cmd.y == pass.healthY) &&
                        cmd.width == 6 && cmd.height == 4 && row.rleSize &&
                        bytes[row.rleOffset] == 1 + pass.healthFrame) ++pips;
                }
                Require(pips == pass.healthPips, "health threshold frame and count");
            }
            Require(Shroud_Deferred() == pass.shroud, "HUD resolved deferred shroud");
            {
                SpriteLockScope inspect(LogicalSurface);
                Read(*LogicalSurface, actual);
                Compare(base, actual.data(), "unmodified CPU base");
            }
            if (!batch.pending.empty()) {
                {
                    SpriteCopyScope copy(VisibleSurface, Area, LogicalSurface, Area);
                    Require(copy.Copy_Visible_Base(), "base copy");
                    copy.Commit();
                }
                Require(published.commands.size() == batch.pending.size(), "publication");
                if (pass.battleEffects)
                    Require(published.actors.Has(YR::ECS::ActorPass::PostEffect) &&
                        published.actors.Has(YR::ECS::ActorPass::BattleCanvas), "battle effect publication");
                if (pass.nativeReference) {
                    Require(published.actors.Has(YR::ECS::ActorPass::Status) &&
                        !published.actors.Has(YR::ECS::ActorPass::Body) && !published.render.worldEnd &&
                        published.actors.CanDetach(YR::ECS::WorldLifetime(), published.publication.Version(),
                            published.prefix.commands, published.render.worldEnd, published.hudStart,
                            published.voxels.size(), published.projections.size()),
                        "registered aircraft HUD publication");
                } else if (site) {
                    Require(published.actors.Has(YR::ECS::ActorPass::Underlay) &&
                        published.actors.Has(YR::ECS::ActorPass::Status) &&
                        !published.actors.Has(YR::ECS::ActorPass::Body) &&
                        published.render.worldEnd > 0 && published.render.worldEnd < published.hudStart &&
                        published.actors.CanDetach(YR::ECS::WorldLifetime(), published.publication.Version(),
                            published.prefix.commands, published.render.worldEnd, published.hudStart,
                            published.voxels.size(), published.projections.size()),
                        "registered building early and late foreground boundaries");
                    if (pass.repairPosition) Require(published.render.worldEnd == 11 && published.hudStart == 22,
                        "wrench, health and garrison stay on their original sides of the world boundary");
                } else Require(published.actors.Empty(), "no registered identity inherited");
                Require(bool(published.shroud.Source()) == pass.shroud, "shroud publication");
                Render(expected, subject);
                Read(*VisibleSurface, actual);
                // Published replay writes color only. Depth is checked in the
                // GPU comparison and after materializing the tactical surface.
                for (std::size_t i = 0; i < actual.size(); ++i)
                    Require((actual[i] & 0xffff) == (expected[i] & 0xffff), "visible replay");
            }
            Flush_Sprite_Batch();
            Read(*LogicalSurface, actual);
            Compare(expected, actual.data(), "pending replay");
            if (pass.shroud) Shroud_Flush(*AlphaBuffer);
            std::printf("PASS %s\n", name);
        }
        layer.Clear();
        batch.frameActive = false;
        Clear_Batch();
    }

    void Check_Access(TechnoClass& subject, const ShapeSet* icon)
    {
        const auto center = tactical.Coord_To_Pixel_Absolute(subject.Center_Coord());
        tactical.TacPixelX = center.X - 58;
        tactical.TacPixelY = center.Y - 46;
        Pixels expected, actual;
        for (bool capture : {false, true}) {
            LogicalSurface->Fill(Background);
            batch.frameActive = capture;
            Tactical::Draw_Render_Hooks(&subject, Window);
            const auto count = batch.pending.size();
            // A software overlay intersects the elite pip but not the HP row.
            Draw_Shape(*LogicalSurface, *NormalDrawer, icon, 4, {68, 52}, Window,
                ShapeFlags_Type(SHAPE_CENTER | SHAPE_WIN_REL));
            if (capture) Require(!batch.pending.empty() && batch.pending.size() < count, "local replay");
            Read(*LogicalSurface, capture ? actual : expected);
            batch.frameActive = false;
            Clear_Batch();
        }
        Compare(expected, actual.data(), "local replay");
        Require(LogicalSurface->Lock() != nullptr, "borrowed pixels");
        batch.frameActive = true;
        Tactical::Draw_Render_Hooks(&subject, Window);
        Require(batch.pending.empty(), "borrowed surface must stay immediate");
        LogicalSurface->Unlock();
        batch.frameActive = false;
        std::puts("PASS local replay and borrowed surface");
    }
};

void Check_Assets(Scene& scene, TechnoClass& vehicle, const std::string& dir)
{
    CD::Override_Swap(true);
    RAMFileClass keys(const_cast<char*>(Keys), int(std::strlen(Keys)));
    INIClass ini;
    ini.Load(keys);
    const auto key = ini.Get_PKey(true);
    MixFileClass md((dir + "/RA2MD.MIX").c_str(), &key), base((dir + "/RA2.MIX").c_str(), &key);
    MixFileClass localmd("LOCALMD.MIX", &key), local("LOCAL.MIX", &key);
    MixFileClass cachemd("CACHEMD.MIX", &key), cache("CACHE.MIX", &key);
    MixFileClass conqmd("CONQMD.MIX", &key), conquer("CONQUER.MIX", &key);
    const auto load = [](const char* name) {
        CCFileClass file(name);
        Require(file.Is_Available() && file.Size() > 0, name);
        std::vector<unsigned char> bytes(file.Size());
        Require(file.Read(bytes.data(), int(bytes.size())) == int(bytes.size()), name);
        return bytes;
    };
    SHPReference bars("PIPBRD.SHP");
    Require(bars.Get_Count() >= 2, "PIPBRD.SHP");
    auto pips = load("PIPS.SHP"), cargo = load("PIPS2.SHP");
    ObjectTypeClass::SelectShapes = &bars;
    ObjectTypeClass::PipShapes = pips.data();
    ObjectTypeClass::Pip2Shapes = cargo.data();
    scene.Check("local PIPBRD, PIPS, PIPS2", vehicle, {58, 46}, -1, {.shadow = true, .reload = &bars});
    Require(bars.Loaded, "lazy selection frame");
    scene.Check("local clipped SHP", vehicle, {12, 25}, -1, {.shadow = true});
}

struct RunningScope {
    YR::Common::Detail::Identity previous = YR::Common::Detail::current;
    RunningScope() { YR::Common::Detail::current = {51, YR::Common::Phase::Running, 0}; }
    ~RunningScope() { YR::Common::Detail::current = previous; }
};

// Drive the host's real, callback-scoped blend entry while Draw_Objects owns
// the same outer surface lock and primitive scope as the tactical foreground.
struct MarkerTileProvider {
    HudAircraft& actor;
    YR_BMeasureV1 measure{};
    std::uint64_t ticket{};
    int before{}, after{};
    decltype(YR_BRenderV1::blend) blend{};

    static int32_t __cdecl Paint(void* ctx, const YR_BEventV1* e, YR_BReplyV1*)
    {
        auto& self = *static_cast<MarkerTileProvider*>(ctx);
        Require(e->stage == YR_B_MARKER &&
            (e->kind == YR_B_MARKER_BEFORE || e->kind == YR_B_MARKER_AFTER), "marker event");
        ++(e->kind == YR_B_MARKER_BEFORE ? self.before : self.after);
        const auto* canvas = e->data.marker.render;
        Require(canvas && canvas->blend && canvas->width == Window.Width &&
            canvas->height == Window.Height, "borrowed tactical canvas");
        self.blend = canvas->blend;
        std::uint32_t pixels[]{0xff000000u, 0x00ffffffu, 0x8037c5eeu};
        const YR_BRasterV1 tile{sizeof(tile), 1, int(e->kind), 3, 1, 3, pixels};
        Require(self.blend(&tile) == 1, "host accepted marker tile");
        std::fill_n(pixels, 3, 0xffffffffu);
        self.measure = e->data.marker.measure;
        int hp{}, maximum{};
        Require(self.measure && self.measure(PH_VALUE_HP, 1, &hp, &maximum) &&
            hp == self.actor.Strength && maximum == self.actor.Class->MaxStrength, "current marker health");
        ++TacticalRect.Y;
        Require(!self.measure(PH_VALUE_HP, 1, &hp, &maximum) && !self.blend(&tile),
            "reject moved marker canvas");
        --TacticalRect.Y;
        if (YR::ECS::activeActorDraw) {
            auto* const owner = self.actor.House;
            self.actor.House = nullptr;
            Require(!self.measure(PH_VALUE_HP, 1, &hp, &maximum) && !self.blend(&tile),
                "reject detached marker actor");
            self.actor.House = owner;
        }
        return YR_B_PASS;
    }

    explicit MarkerTileProvider(HudAircraft& unit) : actor(unit)
    {
        namespace B = GameExtensions::Battle;
        B::Connecting(true);
        ticket = B::Service()->subscribe(YR_B_MARKER_WITH_DETAILS, 0, 17, Paint, this);
        B::Connecting(false);
        Require(ticket != 0, "marker subscription");
    }
    ~MarkerTileProvider() { GameExtensions::Battle::Service()->unsubscribe(ticket); }
};

struct BattleCanvasProvider {
    std::uint64_t ticket{};
    int calls{};
    decltype(YR_BRenderV1::draw) draw{};

    static int32_t __cdecl Paint(void* ctx, const YR_BEventV1* event, YR_BReplyV1*)
    {
        auto& self = *static_cast<BattleCanvasProvider*>(ctx);
        ++self.calls;
        const auto& canvas = event->data.render;
        Require(event->stage == YR_B_RENDER && event->original >= int(sizeof(canvas)) &&
            canvas.camera_x == TacticalMap->TacPixelX && canvas.camera_y == TacticalMap->TacPixelY &&
            canvas.width == Window.Width && canvas.height == Window.Height &&
            canvas.draw && canvas.lasers && canvas.blend, "global render canvas");
        self.draw = canvas.draw;
        const YR_BPrimitiveV1 dot{YR_B_PIXEL, 0x001f, 3, 7};
        const YR_BTrailSegmentV1 beam{sizeof(beam), {65, 52, 0}, {80, 54, 0}, 0x53dde8, 2, 200};
        std::uint32_t pixel = 0x80ff0000u;
        const YR_BRasterV1 tile{sizeof(tile), 3, 7, 1, 1, 1, &pixel};
        const YR_BPrimitiveV1 more[]{
            {YR_B_LINE, 0x07e0, 5, 7, 8, 7}, {YR_B_FILL, 0xf801, 9, 7, 10, 8},
            {YR_B_FILL, 0x7bef, 1, 1, Window.Width, 1}};
        Require(canvas.draw(&dot, 1) == 1 && canvas.draw(more, 3) == 2 && canvas.lasers(&beam, 1) == 1 &&
            canvas.blend(&tile) == 1, "global primitives, trail and tile");
        pixel = 0xffffffffu;
        // Probe the host thunks on an unrelated thread, while the real
        // subscriber is still active and the surface is live on its owner.
        bool denied = false;
        std::thread other([&] {
            denied = !canvas.draw(&dot, 1) && !canvas.lasers(&beam, 1) && !canvas.blend(&tile);
        });
        other.join();
        Require(denied, "a callback canvas cannot cross threads");
        ++TacticalMap->TacPixelX;
        Require(!canvas.draw(&dot, 1) && !canvas.lasers(&beam, 1) && !canvas.blend(&tile),
            "reject changed camera inside global callback");
        --TacticalMap->TacPixelX;
        ++TacticalRect.X;
        Require(!canvas.blend(&tile), "reject shifted tactical origin inside global callback");
        --TacticalRect.X;
        return YR_B_PASS;
    }

    BattleCanvasProvider()
    {
        namespace B = GameExtensions::Battle;
        B::Connecting(true);
        ticket = B::Service()->subscribe(YR_B_RENDER, 0, 18, Paint, this);
        B::Connecting(false);
        Require(ticket != 0, "global render subscription");
    }
    ~BattleCanvasProvider() { GameExtensions::Battle::Service()->unsubscribe(ticket); }
};

void Check_Battle_Effects(Scene& scene, HudAircraft& aircraft)
{
    Pass restored;
    restored.nativeReference = true;
    restored.layer = LAYER_TOP;
    const bool active = aircraft.IsActive;
    aircraft.IsActive = true;
    CellClass cell;
    cell.CellID = aircraft.Get_Cell();
    cell.Height = 0;
    auto& slot = Map.Array[cell.CellID.X + cell.CellID.Y * MAP_CELL_W];
    auto* const previous = std::exchange(slot, &cell);
    cell.IsMapped = cell.IsVisible = true;
    cell.IsFogged = false;
    {
        MarkerTileProvider tiles(aircraft);
        restored.extensionTiles = true;
        scene.Check("borrowed marker tiles before and after native aircraft HUD", aircraft, {49, 48}, 24, restored);
        const std::uint32_t black = 0xff000000u;
        const YR_BRasterV1 expired{sizeof(expired), 1, 1, 1, 1, 1, &black};
        int hp{}, maximum{};
        Require(tiles.before == 2 && tiles.after == 2 && tiles.blend && !tiles.blend(&expired) &&
            tiles.measure && !tiles.measure(PH_VALUE_HP, 1, &hp, &maximum),
            "blend is valid only inside the four host callbacks");
    }
    {
        BattleCanvasProvider canvas;
        restored.extensionTiles = false;
        restored.battleEffects = true;
        scene.Check("native laser and global extension canvas after HUD", aircraft, {49, 48}, 28, restored);
        const YR_BPrimitiveV1 expired{YR_B_PIXEL, 0x001f, 3, 7};
        Require(canvas.calls == 2 && canvas.draw && !canvas.draw(&expired, 1) &&
            !LaserDrawClass::LaserDraws.Count(), "no callback, active laser or view borrowed by replay");
    }
    slot = previous;
    aircraft.IsActive = active;
}

void Check_Aircraft(Scene& scene, HouseClass& owner, const ShapeSet* shapes, bool effectsOnly = false)
{
    RunningScope running;
    Require(YR::Common::OnSimulationThread() && YR::ECS::SimulationConfigured(),
        "aircraft fixture uses the configured simulation owner");
    AircraftTypeClass type("HUDPLANE");
    type.MaxStrength = 100;
    type.MaxAmmo = 8;
    type.MaxPassengers = 0;
    type.PipScale = PIPSCALE_AMMO;
    type.PixelSelectionBracketDelta = 0;
    ObjectTypeClass::PipShapes = ObjectTypeClass::SelectShapes = ObjectTypeClass::Pip2Shapes = shapes;
    HudAircraft aircraft;
    aircraft.Class = &type;
    aircraft.House = &owner;
    aircraft.PositionCoord = Coord(1664, 1664, 0);
    aircraft.Group = -1;
    aircraft.Cloak = UNCLOAKED;
    aircraft.IsSelected = aircraft.IsOwnedByPlayer = aircraft.IsDown = true;
    aircraft.IsInLimbo = false;
    aircraft.Strength = 47;
    aircraft.Ammo = 3;
    Map[aircraft.Get_Cell()].IsMapped = true;
    const auto identity = YR::Common::Reference(aircraft);
    Require(identity.id > 0 && identity.registration && identity.kind == RTTI_AIRCRAFT &&
        YR::Common::Resolve(identity).object == &aircraft, "registered native aircraft fixture");
    if (effectsOnly) {
        aircraft.Strength = 100;
        type.PipWrap = 4;
        aircraft.Ammo = 5;
        aircraft.PositionCoord = Coord(1792, 1664, 256);
        Check_Battle_Effects(scene, aircraft);
        return;
    }
    const auto check = [&](const char* name, int health, int frame, std::vector<int> ammo,
        LayerType layer = LAYER_GROUND, Point2D point = {58, 46}) {
        Pass pass;
        pass.healthFrame = frame;
        pass.healthPips = health;
        // Synthetic six-pixel SHP: selection delta -25, centered -3,
        // first source row +1. Ammo may share frame 16, but not this row.
        pass.healthY = Window.Y + point.Y - 27;
        pass.ammoFrames = std::move(ammo);
        pass.nativeReference = true;
        pass.layer = layer;
        scene.Check(name, aircraft, point, 1 + health + int(pass.ammoFrames.size()), pass);
        const auto current = YR::Common::Reference(aircraft);
        Require(current.generation == identity.generation && current.id == identity.id &&
            current.registration == identity.registration && current.kind == identity.kind,
            "aircraft state changes preserve its registered identity");
    };
    check("native aircraft yellow HP and three rounds", 7, 17, {13, 13, 13});
    aircraft.Strength = 50;
    check("native aircraft inclusive yellow threshold", 8, 17, {13, 13, 13});
    aircraft.Strength = 25;
    check("native aircraft inclusive red threshold", 4, 18, {13, 13, 13});
    aircraft.Strength = 1;
    check("native aircraft minimum visible HP", 1, 18, {13, 13, 13});
    aircraft.Strength = 100;
    aircraft.Ammo = 0;
    check("native aircraft full HP and empty magazine", 17, 16, {});
    // Use the actual aircraft radio reload entry, so the next foreground is
    // sampled from the same fields modified by native dock servicing.
    RadioMessageParam parameter = 0;
    Require(aircraft.Receive_Message(nullptr, RADIO_RELOAD, parameter) == RADIO_ROGER &&
        aircraft.Ammo == 1, "native aircraft reload adds one round");
    check("native aircraft first replenished round", 17, 16, {13});
    for (int next = 2; next <= type.MaxAmmo; ++next)
        Require(aircraft.Receive_Message(nullptr, RADIO_RELOAD, parameter) == RADIO_ROGER &&
            aircraft.Ammo == next, "native aircraft consecutive dock reload");
    Require(aircraft.Receive_Message(nullptr, RADIO_RELOAD, parameter) == RADIO_NEGATIVE &&
        aircraft.Ammo == type.MaxAmmo, "native aircraft full magazine rejects reload");
    check("native aircraft replenished magazine", 17, 16, {13, 13, 13, 13, 13, 13, 13, 13});
    type.PipWrap = 4;
    aircraft.Ammo = 5;
    check("native aircraft wrapped five rounds", 17, 16, {16, 15, 15, 15});
    aircraft.PositionCoord = Coord(1792, 1664, 256);
    Map[aircraft.Get_Cell()].IsMapped = true;
    check("native aircraft airborne foreground after movement", 17, 16, {16, 15, 15, 15}, LAYER_TOP);
    check("native aircraft airborne foreground after camera pan", 17, 16, {16, 15, 15, 15},
        LAYER_TOP, {49, 48});
    Require(aircraft.bodyDraws == 20 && aircraft.nativeDraws == 10 && aircraft.publishedDraws == 10,
        "aircraft native and published foreground paths both ran for every state");
    std::puts("PASS registered aircraft native/publication HUD parity, reload, movement and sealed replay");

    // Run both real native passes. The body projection was accepted, but
    // after the callback the same foreground ordinal is no longer valid.
    using Change = HudAircraft::Change;
    auto& layer = DisplayClass::Layer[LAYER_TOP];
    Require(layer.Submit(&aircraft, false), "submit aircraft for lifecycle changes");
    const auto camera = scene.tactical.TacPixelX;
    for (const auto change : {Change::Transfer, Change::Depart, Change::MoveCamera, Change::Reuse}) {
        const int before = aircraft.bodyDraws;
        aircraft.change = change;
        localLights.Begin(unsigned(Frame));
        batch.frameActive = true;
        {
            PrimitiveBatchScope primitives(LogicalSurface);
            scene.tactical.Draw_Objects(true);
        }
        batch.frameActive = false;
        Require(aircraft.bodyDraws == before + 1 && aircraft.publishedDraws == 10 &&
            aircraft.nativeDraws == 10 && batch.pending.empty() && !YR::ECS::activeActorDraw,
            "retired aircraft cannot submit stale foreground");
        aircraft.House = &owner;
        aircraft.IsInLimbo = false;
        scene.tactical.TacPixelX = camera;
    }
    layer.Clear();
    Require(!YR::Common::Resolve(identity).object, "old aircraft registration expired");
    aircraft.change = Change::None;
    Pass restored;
    restored.nativeReference = true;
    restored.layer = LAYER_TOP;
    scene.Check("new registration gets a fresh foreground", aircraft, {49, 48}, 22, restored);
    Require(aircraft.publishedDraws == 11 && aircraft.nativeDraws == 11, "fresh aircraft foreground");
    std::puts("PASS aircraft transfer, departure, camera change and same-address reuse");

    Check_Battle_Effects(scene, aircraft);
}

void Run(ID3D11Device& device, ID3D11DeviceContext& context, const char* mix, bool effectsOnly)
{
    RulesClass rules;
    Rule = &rules;
    static ScenarioClass scenario;
    Scen = &scenario;
    Scen->Special.IsFogOfWar = false;
    GameActive = false;
    Map.MapClass::One_Time();
    Tactical tactical;
    TacticalRect = TacticalDimensions = Window;
    ColorSetup::Set_RGB565();
    std::unique_ptr<DSurface> target(DSurface::Create_Memory_Surface(Width, Height));
    std::unique_ptr<DSurface> visible(DSurface::Create_Memory_Surface(Width, Height));
    Require(target && visible, "surfaces");
    ZBuffer depth(Area);
    ABuffer alpha(Area);
    DepthBuffer = &depth;
    AlphaBuffer = &alpha;
    LogicalSurface = CompositeSurface = target.get();
    VisibleSurface = visible.get();
    depth.Set_Scroll(200);
    PaletteClass palette(RGBClass(0, 0, 0));
    for (unsigned i = 1; i < 256; ++i) palette[i] = RGBClass(i * 41, i * 89, i * 13);
    ConvertClass normal(palette, palette, *target, 53, false);
    ConvertClass mouse(palette, palette, *target, 1, false);
    NormalDrawer = &normal;
    MouseDrawer = &mouse;
    HouseTypeClass country("HUD");
    BuildingTypeClass buildingType("HUDHOUSE");
    HouseClass owner(&country);
    PlayerPtr = &owner;
    UnitTypeClass type("HUDUNIT");
    InfantryTypeClass inf("HUDINF");
    type.MaxStrength = inf.MaxStrength = 100;
    type.MaxPassengers = 4;
    type.PipScale = PIPSCALE_PASSENGERS;
    type.PixelSelectionBracketDelta = inf.PixelSelectionBracketDelta = 0;
    inf.Pip = PIP_YELLOW;
    inf.Size = 2;
    HudFoot<UnitClass> vehicle;
    HudFoot<InfantryClass> passenger;
    vehicle.Class = &type;
    passenger.Class = &inf;
    vehicle.House = passenger.House = &owner;
    vehicle.PositionCoord = Coord(1664, 1664, 0);
    passenger.PositionCoord = vehicle.PositionCoord;
    vehicle.Group = passenger.Group = -1;
    vehicle.Cloak = passenger.Cloak = UNCLOAKED;
    vehicle.IsSelected = passenger.IsSelected = true;
    vehicle.Strength = 47;
    passenger.Strength = 12;
    vehicle.Veterancy.Set_Elite(true);
    passenger.Veterancy.Set_Veteran(true);
    rules.ConditionYellow = 0.5;
    rules.ConditionRed = 0.25;
    rules.SelfHealUnitFrames = 30;
    Frame = 3;
    Shapes rle(true), raw(false);
    ObjectTypeClass::PipShapes = ObjectTypeClass::SelectShapes = &rle.file;
    ObjectTypeClass::Pip2Shapes = ObjectTypeClass::TalkBubbleShapes = &raw.file;
    Scene scene{device, context, tactical};
    const auto cleanup = [&] {
        Forget_Sprite_Surface(visible.get());
        ObjectTypeClass::PipShapes = ObjectTypeClass::SelectShapes = ObjectTypeClass::Pip2Shapes = nullptr;
        ObjectTypeClass::TalkBubbleShapes = nullptr;
        PlayerPtr = nullptr;
        NormalDrawer = MouseDrawer = nullptr;
        LogicalSurface = CompositeSurface = nullptr;
        VisibleSurface = nullptr;
        DepthBuffer = nullptr;
        AlphaBuffer = nullptr;
    };
    if (effectsOnly) {
        Check_Aircraft(scene, owner, reinterpret_cast<const ShapeSet*>(&rle.file), true);
        cleanup();
        return;
    }
    vehicle.Cargo.Attach(&passenger);
    vehicle.body = reinterpret_cast<const ShapeSet*>(&rle.file);
    scene.Check("body, elite, selection, yellow HP, passenger", vehicle, {58, 46}, 14, {.world = true});
    {
        // The same offscreen fixture fills several whole mask words without
        // allocating hundreds of game objects. Only the moving slot is unique.
        auto& layer = DisplayClass::Layer[LAYER_GROUND];
        HudFoot<UnitClass> distant;
        distant.Class = &type;
        distant.House = &owner;
        distant.PositionCoord = Coord(30000, 30000, 0);
        for (int i = 0; i < GroundView::Minimum; ++i)
            Require(layer.Submit(&distant, false), "ground padding");
        const Coord home = vehicle.PositionCoord;
        vehicle.Layer = LAYER_GROUND;
        vehicle.PositionCoord = Coord(32000, 32000, 0);
        Require(layer.Submit(&vehicle, false), "ground mover");
        tactical.Draw_Objects(true);
        Require(groundView.Next(0) == layer.Count() && !vehicle.IsVisible, "clear before excluding");
        tactical.Draw_Objects(true);
        Require(!vehicle.IsVisible && groundView.Populated(), "cached offscreen ground");
        vehicle.PositionCoord = home;
        Require(!groundView.Active(), "teleport invalidates exclusion");
        tactical.Draw_Objects(true);
        Require(vehicle.IsVisible && groundView.Next(0) == GroundView::Minimum, "teleport restores HUD");
        layer.Sort();
        Require(groundView.Next(0) == GroundView::Minimum - 1, "ground sort follows adjacent swap");
        tactical.Draw_Objects(true);
        Require(vehicle.IsVisible, "visible after sort");
        Map.Remove(&vehicle);
        Require(groundView.Next(0) == layer.Count(), "ground removal");
        Require(layer.Submit(&vehicle, true), "ground reinsertion");
        vehicle.Layer = LAYER_GROUND;
        Require(groundView.Next(0) == 0, "insert at first sorted slot");
        tactical.Draw_Objects(true);
        Require(vehicle.IsVisible, "visible after sorted reinsertion");
        vehicle.Layer = LAYER_NONE;
        layer.Clear();
        groundView.Reset();
        distant.Class = nullptr;
        distant.House = nullptr;
        std::printf("PASS ground spatial exclusion, teleport, layer sort and reinsertion\n");
    }
    vehicle.body = nullptr;
    scene.Check_Access(vehicle, reinterpret_cast<const ShapeSet*>(&raw.file));
    owner.UnitsSelfHeal = 1;
    TechnoClass::TalkBubbleOwner = &vehicle;
    TechnoClass::TalkBubbleType = TalkType(1);
    TechnoClass::TalkBubbleTimer = 10000;
    scene.Check("early render hook and status", vehicle, {58, 46}, 15, {.early = true, .shadow = true});
    scene.Check("deferred lighting mask", vehicle, {58, 46}, 15, {.shadow = true, .shroud = true});
    depth.Pan(-14, -27, 0);
    alpha.Pan(-14, -27, 127);
    scene.Check("top and left RLE clip, panned planes", vehicle, {0, 27}, -1, {.shadow = true});
    ObjectTypeClass::PipShapes = ObjectTypeClass::SelectShapes = &raw.file;
    scene.Check("raw lit and shadow frames", vehicle, {58, 46}, 15, {.shadow = true});
    scene.Check("bottom and right clip", vehicle, {116, 80}, -1);
    TechnoClass::TalkBubbleOwner = nullptr;
    ObjectTypeClass::TalkBubbleShapes = nullptr;
    if (mix) Check_Assets(scene, vehicle, mix);
    ObjectTypeClass::PipShapes = ObjectTypeClass::SelectShapes = &rle.file;
    ObjectTypeClass::Pip2Shapes = &raw.file;
    owner.UnitsSelfHeal = 0;
    type.MaxPassengers = 36;
    scene.Check("custom transport capacity", vehicle, {24, 46}, -1);
    type.MaxPassengers = 4;
    type.Gunner = true;
    type.PassengersBySize = true;
    scene.Check("gunner with size-two passenger", vehicle, {58, 46}, 13,
        {.passengerFrames = {PIP_YELLOW, 3, 0, 0}});
    type.PassengersBySize = false;
    scene.Check("gunner with count-based capacity", vehicle, {58, 46}, 13,
        {.passengerFrames = {PIP_YELLOW, 0, 0, 0}});
    Require(vehicle.Cargo.Detach_Object() == &passenger, "detach passenger");
    scene.Check("empty gunner and remaining seats", vehicle, {58, 46}, 13,
        {.passengerFrames = {0, 0, 0, 0}});
    type.Gunner = false;
    type.MaxPassengers = 0;
    type.PipScale = PIPSCALE_AMMO;
    type.MaxAmmo = 8;
    ObjectTypeClass::Pip2Shapes = &rle.file;
    vehicle.Ammo = 3;
    scene.Check("unwrapped native ammo", vehicle, {58, 46}, 12,
        {.ammoFrames = {13, 13, 13}});
    type.PipWrap = 4;
    vehicle.Ammo = 5;
    scene.Check("wrapped native ammo", vehicle, {58, 46}, 13,
        {.ammoFrames = {16, 15, 15, 15}});
    vehicle.Ammo = 0;
    scene.Check("empty wrapped native ammo", vehicle, {58, 46}, 13,
        {.ammoFrames = {14, 14, 14, 14}});
    type.PipWrap = 0;
    type.MaxPassengers = 4;
    type.PipScale = PIPSCALE_PASSENGERS;
    ObjectTypeClass::Pip2Shapes = &raw.file;
    type.Gunner = false;
    type.PassengersBySize = true;
    scene.Check("infantry, veteran, red HP", passenger, {56, 42}, 3);
    // Keep neighboring values on both sides of the inclusive color thresholds.
    // One HP also guards the minimum visible pip; full HP guards the upper clamp.
    struct HealthCase { int strength, frame, infantryPips, vehiclePips; const char* name; };
    const HealthCase healthCases[] = {
        {51, 16, 4, 8, "above yellow"},
        {50, 17, 4, 8, "at yellow"},
        {26, 17, 2, 4, "above red"},
        {25, 18, 2, 4, "at red"},
        {1, 18, 1, 1, "minimum HP"},
        {100, 16, 8, 17, "full HP"}
    };
    for (const auto& test : healthCases) {
        passenger.Strength = vehicle.Strength = test.strength;
        const auto infantryName = std::string("infantry HP ") + test.name;
        scene.Check(infantryName.c_str(), passenger, {56, 42}, test.infantryPips + 2,
            {.healthFrame = test.frame, .healthPips = test.infantryPips});
        const auto vehicleName = std::string("vehicle HP ") + test.name;
        scene.Check(vehicleName.c_str(), vehicle, {58, 46}, test.vehiclePips + 6,
            {.healthFrame = test.frame, .healthPips = test.vehiclePips});
    }
    passenger.Strength = 12;
    vehicle.Strength = 47;

    Check_Aircraft(scene, owner, reinterpret_cast<const ShapeSet*>(&rle.file));
    ObjectTypeClass::PipShapes = ObjectTypeClass::SelectShapes = &rle.file;
    ObjectTypeClass::Pip2Shapes = &raw.file;

    {
        BombClass status;
        rules.BOMBCURS_SHP = reinterpret_cast<const ShapeSet*>(&rle.file);
        passenger.AttachedBomb = &status;
        passenger.BombVisible = true;
        Map[passenger.Get_Cell()].IsMapped = true;
        scene.Check("visible status icon", passenger, {56, 42}, 4);
        Map[passenger.Get_Cell()].IsMapped = false;
        scene.Check("shrouded status icon", passenger, {56, 42}, 3);
        passenger.AttachedBomb = nullptr;
        passenger.BombVisible = false;
        rules.BOMBCURS_SHP = nullptr;
    }
    {
        RunningScope running;
        buildingType.MaxStrength = 100;
        buildingType.MaxNumberOccupants = 3;
        buildingType.ShowOccupantPips = true;
        buildingType.ZHeight = 1;
        HudBuilding building(&buildingType, &owner);
        building.PositionCoord = vehicle.PositionCoord;
        building.Group = -1;
        building.Strength = 60;
        building.IsMouseHovering = true;
        building.IsRepairing = true;
        building.Cloak = UNCLOAKED;
        inf.OccupyPip = PIP_YELLOW;
        building.Occupants.Add(&passenger);
        Map[building.Get_Cell()].IsMapped = true;
        BuildingTypeClass::WrenchShapes = &raw.file;
        scene.Check("repair, slanted HP and garrison", building, {58, 52}, 11, {.early = true});
        Require(YR::ECS::SimulationConfigured() && building.ID > 0, "ECS projection fixture");
        // A synthetic render stub is not unlimboed by Map. The late
        // foreground deliberately skips off-map buildings.
        const bool initialLimbo = building.IsInLimbo;
        building.IsInLimbo = false;
        building.requireProjection = true;
        const auto buildingCenter = building.Center_Coord();
        const auto buildingRender = building.Render_Coord();
        Require(buildingCenter.X != buildingRender.X || buildingCenter.Y != buildingRender.Y ||
            buildingCenter.Z != buildingRender.Z, "distinct building render coordinate");
        scene.Check("building center and foreground", building, {58, 52}, 22, {.repairPosition = true});
        const Coord home = building.PositionCoord;
        building.PositionCoord = home + Coord(256, 128, 0);
        Map[building.Get_Cell()].IsMapped = true;
        scene.Check("moved building repair projection", building, {62, 56}, 22, {.repairPosition = true});
        scene.Check("panned building repair projection", building, {49, 48}, 22, {.repairPosition = true});
        Require(building.projectionDraws >= 6, "ECS body projection exercised in both raster paths");
        // An early repair marker has already been drawn when the site
        // disappears. Never restart the layer or attach late data to it.
        using Change = HudBuilding::Change;
        auto& layer = DisplayClass::Layer[LAYER_GROUND];
        Require(layer.Submit(&building, false), "submit building for lifecycle changes");
        for (auto change : {Change::Transfer, Change::Fog, Change::Reuse}) {
            building.change = change;
            const int before = building.projectionDraws;
            Scen->Special.IsFogOfWar = change == Change::Fog;
            localLights.Begin(unsigned(Frame));
            batch.frameActive = true;
            {
                PrimitiveBatchScope primitives(LogicalSurface);
                tactical.Draw_Objects(true);
            }
            batch.frameActive = false;
            Require(building.projectionDraws == before + 1 && batch.pending.size() == 11 &&
                !YR::ECS::activeActorDraw, "retired building cannot publish a late status");
            for (const auto& draw : batch.pending)
                Require(draw.actorPass == YR::ECS::ActorPass::Underlay && !draw.afterWorld,
                    "only the accepted early building markers survive");
            Clear_Batch();
            building.House = &owner;
            building.IsFogged = false;
        }
        Scen->Special.IsFogOfWar = false;
        layer.Clear();
        building.change = Change::None;
        scene.Check("building visibility and new registration after marker retirement", building,
            {58, 52}, 22, {.repairPosition = true});
        building.requireProjection = false;
        building.PositionCoord = home;
        building.IsSelected = true;
        scene.Check("selected building back and front frame", building, {58, 52}, -1, {.selectionFrame = true});
        scene.Check("selected building clipped frame", building, {12, 35}, -1, {.selectionFrame = true});
        building.IsSelected = false;

        Scen->Special.IsFogOfWar = true;
        building.IsFogged = true;
        scene.Check("fog excludes live building markers", building, {58, 52}, 0);
        namespace Replay = YR::Spawn::Replay;
        const auto before = CurrentBattleView();
        Replay::playback = Replay::Playback::Offline;
        Replay::spectator = Replay::revealMap = true;
        {
            Replay::RenderScope render(Session.MultiplayerObserver);
            Require(CurrentBattleView().fullMap && CurrentBattleView().observer, "full-map viewer");
            scene.Check("replay observer sees both building passes", building, {58, 52}, 22);
        }
        Require(CurrentBattleView() == before && building.IsFogged, "scope restores viewer without editing fog");
        Replay::playback = Replay::Playback::Inactive;
        Replay::spectator = Replay::revealMap = false;
        scene.Check("no replay marker leaks back to player", building, {58, 52}, 0);
        building.IsFogged = false;
        Scen->Special.IsFogOfWar = false;
        building.BeingWarpedOut = true;
        scene.Check("repair hidden while warping", building, {58, 52}, 10, {.early = true});
        building.Occupants.Clear();
        BuildingTypeClass::WrenchShapes = nullptr;
        building.IsRepairing = building.BeingWarpedOut = false;
        buildingType.ShowOccupantPips = false;
        buildingType.MaxPassengers = 4;
        buildingType.PipScale = PIPSCALE_PASSENGERS;
        buildingType.UnitAbsorb = buildingType.InfantryAbsorb = true;
        building.Cargo.Attach(&passenger);
        building.Cargo.Attach(&vehicle);
        scene.Check("building absorption order and empty slots", building, {58, 52}, 11,
            {.early = true, .passengerFrames = {4, PIP_YELLOW, 0, 0}});
        Require(building.Cargo.Detach_Object() == &vehicle &&
            building.Cargo.Detach_Object() == &passenger, "detach absorbed passengers");
        building.IsInLimbo = initialLimbo;
    }
    vehicle.IsSelected = false;
    vehicle.IsMouseHovering = true;
    vehicle.Strength = 100;
    scene.Check("hover, full HP, empty transport", vehicle, {58, 46}, 22);
    Options.HealthBarMode = 1;
    vehicle.IsMouseHovering = false;
    scene.Check("mode 1 unselected full HP", vehicle, {58, 46}, 22);
    type.IsInvisible = true;
    vehicle.IsOwnedByPlayer = false;
    scene.Check("automatic bars do not expose invisible units", vehicle, {58, 46}, 0);
    type.IsInvisible = false;
    Options.HealthBarMode = 2;
    scene.Check("mode 2 unselected full HP", vehicle, {58, 46}, 1);
    vehicle.IsMouseHovering = true;
    scene.Check("mode 2 hovered full HP", vehicle, {58, 46}, 22);
    vehicle.IsMouseHovering = false;
    vehicle.Strength = 50;
    scene.Check("mode 2 unselected damaged", vehicle, {58, 46}, 13);
    Options.HealthBarMode = 0;
    scene.Check("default unselected damaged", vehicle, {58, 46}, 1);
    vehicle.Strength = 100;
    vehicle.IsSinking = true;
    scene.Check("hidden markers after state change", vehicle, {58, 46}, 0);
    cleanup();
}
} // namespace

int main(int argc, char** argv)
{
    if ((argc != 2 && argc != 3) || (std::strcmp(argv[1], "warp") && std::strcmp(argv[1], "hardware"))) return 2;
    const bool warp = !std::strcmp(argv[1], "warp");
    SetEnvironmentVariableA("YR_X64_ECS_WORKERS", "0");
    SetEnvironmentVariableA("YR_X64_GPU_SPRITES", "1");
    SetEnvironmentVariableA("YR_X64_GPU_TERRAIN", "1");
    SetEnvironmentVariableA("YR_X64_GPU_SHROUD", "1");
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> context;
    const D3D_FEATURE_LEVEL level = D3D_FEATURE_LEVEL_11_0;
    if (FAILED(D3D11CreateDevice(nullptr, warp ? D3D_DRIVER_TYPE_WARP : D3D_DRIVER_TYPE_HARDWARE,
        nullptr, 0, &level, 1, D3D11_SDK_VERSION, device.GetAddressOf(), nullptr, context.GetAddressOf())))
        return warp ? 1 : 77;
    const bool effectsOnly = argc == 3 && !std::strcmp(argv[2], "--battle-effects");
    Run(*device.Get(), *context.Get(), argc == 3 && !effectsOnly ? argv[2] : nullptr, effectsOnly);
    std::printf("PASS %s %s RGB565, depth, clipping and replay\n", argv[1],
        effectsOnly ? "battle effects" : "unit HUD");
    return 0;
}
