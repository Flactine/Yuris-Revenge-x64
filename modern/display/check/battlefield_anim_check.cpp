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
#include "ptype.h"
#include "rules.h"
#include "tactical.h"

#include "abuffer.h"
#include "zbuffer.h"
#include "_surface.h"
#include "game/gpu_sprite_test.h"
#include "game/gpu_shroud.h"
#include "game/view_cull.h"
#include <d3d11.h>
#include <wrl/client.h>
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

bool Render_Queued(ID3D11Device& device, ID3D11DeviceContext& context, Surface& visible, ScenePixels& frame)
{
    SpriteLockScope lock(&visible);
    const auto* pixels = visible.Lock();
    if (!pixels) return false;
    Dx11SpriteRaster raster;
    const SpriteRasterInput input{Width, Height, {}, {}, published.commands,
        published.rows, published.bytes, published.tables, {},
        {pixels, static_cast<std::size_t>(visible.Stride()), published.depth, published.alpha}};
    auto* scene = raster.Render(device, context, input);
    visible.Unlock();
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
    int nearerZ = 32;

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
        for (int y = 0; y < Height; ++y) {
            for (int x = 0; x < Width; ++x) {
                const auto z = x % 4 == 0 ? depth.Get_Scroll_Delta(y) - nearerZ : 0xffff;
                depth.Set(depth.Get_Buffer_Offset({x, y}), 1, static_cast<unsigned short>(z));
                const int light = uniformAlpha >= 0 ? uniformAlpha : (x % 2 ? 127 : 255);
                alpha.Set(alpha.Get_Buffer_Offset({x, y}), 1, static_cast<unsigned short>(light));
            }
        }

        // WARP is excluded by the game's device policy. Open only the frame gate in this fixture.
        batch.frameActive = capture;
        tactical.Draw_Objects(true);
        if (batch.pending.size() != expected.size()) {
            std::fprintf(stderr, "expected %zu queued draws, got %zu\n", expected.size(), batch.pending.size());
            return false;
        }
        auto next = expected.begin();
        for (const auto& pending : batch.pending) {
            if (!Require(pending.dest == target.get() && pending.command.mode == next->mode
                    && pending.command.depthWrite == next->depthWrite, "queued sprite mode or order differs")) return false;
            ++next;
        }

        if (replay) Flush_Sprite_Batch();
        if (!batch.pending.empty()) {
            SpriteCopyScope copy(visible.get(), Bounds, target.get(), Bounds);
            if (!visible->Blit_From(Bounds, *target, Bounds)) return false;
            copy.Commit();
            return Require(published.commands.size() == expected.size(), "sprite commands lost on copy")
                && Render_Queued(device, context, *visible, frame);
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
        auto* anim = std::exchange(building.Anims[slot], nullptr);
        delete anim;
    }
    // No ordinary building lifetime began. Its zeroed fixture storage has no
    // registered building, owner, extensions or other allocated members.
    Frame = frameBefore;
    if (ok) std::puts("PASS: uncaptured tech art, stopped damage/repair replacements, capture resume, GPU and replay.");
    return ok;
}
} // namespace

int main(int argc, char** argv)
{
    if (argc != 2 || (std::strcmp(argv[1], "warp") && std::strcmp(argv[1], "hardware"))) return 2;
    const bool warpDevice = !std::strcmp(argv[1], "warp");
    SetEnvironmentVariableA("YR_X64_GPU_SPRITES", "1");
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

    if (!Check_Building_Reveal(scene)) return 1;
    if (!Check_Tech_Animation(*device.Get(), *context.Get(), scene)) return 1;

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
        if (!draw({&first.anim}, false, {}, blended) || !Compare(expected, blended)
            || !draw({&first.anim}, true, overlap, gpu) || !Compare(blended, gpu)
            || !draw({&first.anim}, true, overlap, fallback, true) || !Compare(blended, fallback)) return 1;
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
