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
#include "game/gpu_sprite_test.h"
#include "game/ground_view.h"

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

// Distinct frame indices, asymmetric origins and runs crossing the left clip.
struct Shapes {
    SHPFile file{};
    SHPFrame extra[20]{};
    unsigned char data[21][4][8]{};

    explicit Shapes(bool rle)
    {
        file.Count = 21;
        file.Width = 10;
        file.Height = 6;
        for (int i = 0; i < file.Count; ++i) {
            auto& frame = i ? extra[i - 1] : file.Frames[0];
            frame.Left = 2;
            frame.Top = 1;
            frame.Width = 6;
            frame.Height = 4;
            frame.Flags = rle ? 3 : 1;
            frame.Offset = int(reinterpret_cast<char*>(data[i]) - reinterpret_cast<char*>(&file));
            auto* out = &data[i][0][0];
            for (int y = 0; y < 4; ++y) {
                const unsigned char ink = 1 + i + y;
                if (rle) {
                    *out++ = 8;
                    *out++ = 0;
                }
                *out++ = ink;
                *out++ = 0;
                *out++ = rle ? 2 : 0;
                *out++ = ink;
                *out++ = ink;
                *out++ = ink;
            }
        }
    }
};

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

struct Pass {
    bool early = false;
    bool world = false;
    bool shadow = false;
    bool shroud = false;
    SHPReference* reload = nullptr;
    std::array<int, 4> passengerFrames{-1};
};

struct Scene {
    ID3D11Device& device;
    ID3D11DeviceContext& context;
    Tactical& tactical;
    Dx11SpriteRaster raster;

    void Render(const Pixels& expected)
    {
        SpriteLockScope inspect(VisibleSurface);
        const auto* pixels = VisibleSurface->Lock();
        Require(pixels != nullptr, "visible base");
        auto* mask = published.shroud.Source();
        const SpriteRasterInput input{Width, Height, {}, {}, published.commands, published.rows,
            published.bytes, published.tables, {},
            {pixels, std::size_t(VisibleSurface->Stride()), published.depth,
                mask ? std::span<const unsigned short>{} : published.alpha, {}, mask}};
        auto* view = raster.Render(device, context, input);
        VisibleSurface->Unlock();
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
        auto& layer = DisplayClass::Layer[LAYER_GROUND];
        Require(layer.Submit(&subject, false), "submit unit");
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
                PrimitiveBatchScope primitives(LogicalSurface);
                if (pass.early) Tactical::Draw_Render_Hooks(&subject, Window);
                else tactical.Draw_Objects(true);
            }
            LogicalSurface->Unlock();
            Require(!Is_Sprite_Capture_Active(LogicalSurface), "batch leaked");
            if (!capture) {
                Read(*LogicalSurface, expected);
                Require((expected != base) == (count != 0), "missing or unexpected reference pixels");
                if (pass.reload) pass.reload->Unload();
                continue;
            }
            if ((count >= 0 && int(batch.pending.size()) != count) || (count < 0 && batch.pending.empty())) {
                std::fprintf(stderr, "%s expected %d commands, got %zu\n", name, count, batch.pending.size());
                std::exit(1);
            }
            bool sawShadow = false;
            for (const auto& pending : batch.pending) {
                const auto& cmd = pending.command;
                const Rect bounds(cmd.x, cmd.y, cmd.width, cmd.height);
                Require(Intersect(Window, bounds) == bounds, "outside clip");
                if (pass.world && &pending == &batch.pending.front()) {
                    Require(cmd.depthWrite, "body order");
                    continue;
                }
                Require(!cmd.depthWrite && cmd.baseZ == -1, "foreground depth");
                sawShadow |= cmd.mode == SceneRasterMode::ShadowSprite;
            }
            Require(sawShadow == pass.shadow, "self-heal shadow");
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
                Require(bool(published.shroud.Source()) == pass.shroud, "shroud publication");
                Render(expected);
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

void Run(ID3D11Device& device, ID3D11DeviceContext& context, const char* mix)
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
    type.PassengersBySize = true;
    scene.Check("infantry, veteran, red HP", passenger, {56, 42}, 3);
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
        buildingType.MaxStrength = 100;
        buildingType.MaxNumberOccupants = 3;
        buildingType.ShowOccupantPips = true;
        buildingType.ZHeight = 1;
        BuildingClass building(&buildingType, &owner);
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
    Forget_Sprite_Surface(visible.get());
    ObjectTypeClass::PipShapes = ObjectTypeClass::SelectShapes = ObjectTypeClass::Pip2Shapes = nullptr;
    PlayerPtr = nullptr;
    NormalDrawer = MouseDrawer = nullptr;
    LogicalSurface = CompositeSurface = nullptr;
    VisibleSurface = nullptr;
    DepthBuffer = nullptr;
    AlphaBuffer = nullptr;
}
} // namespace

int main(int argc, char** argv)
{
    if ((argc != 2 && argc != 3) || (std::strcmp(argv[1], "warp") && std::strcmp(argv[1], "hardware"))) return 2;
    const bool warp = !std::strcmp(argv[1], "warp");
    SetEnvironmentVariableA("YR_X64_GPU_SPRITES", "1");
    SetEnvironmentVariableA("YR_X64_GPU_TERRAIN", "1");
    SetEnvironmentVariableA("YR_X64_GPU_SHROUD", "1");
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> context;
    const D3D_FEATURE_LEVEL level = D3D_FEATURE_LEVEL_11_0;
    if (FAILED(D3D11CreateDevice(nullptr, warp ? D3D_DRIVER_TYPE_WARP : D3D_DRIVER_TYPE_HARDWARE,
        nullptr, 0, &level, 1, D3D11_SDK_VERSION, device.GetAddressOf(), nullptr, context.GetAddressOf())))
        return warp ? 1 : 77;
    Run(*device.Get(), *context.Get(), argc == 3 ? argv[2] : nullptr);
    std::printf("PASS %s unit HUD RGB565, depth, clipping and replay\n", argv[1]);
    return 0;
}
