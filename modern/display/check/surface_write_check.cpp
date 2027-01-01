// SPDX-License-Identifier: GPL-3.0-or-later
// Run with check_surface_write.ps1. Only this off-screen fixture reads back D3D11.
#define INCLUDE_COM
#include "always.h"
#include "dialog.h"
#include "geometry.h"
#include "msanim.h"
#include "scheme.h"
bool failPublication = false;
#include "game/gpu_sprite_test.h"
#include "game/water_impacts.h"

namespace {
using namespace YR::Display;
using Microsoft::WRL::ComPtr;
#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expr); return false; } } while (false)

constexpr int Width = 65, Height = 39;
const Rect Area(0, 0, Width, Height);
constexpr unsigned short Base = 0x3165, Depth = 0x4321;
using Colors = std::array<unsigned short, Width * Height>;

bool Check_GPU(Dx11SpriteRaster& raster, ID3D11Device& device, ID3D11DeviceContext& context, const Colors& expected)
{
    ComPtr<ID3D11Resource> resource;
    {
        SpriteLockScope inspect(VisibleSurface);
        const auto* pixels = VisibleSurface->Lock();
        CHECK(pixels);
        const SpriteRasterInput input{Width, Height, {}, {}, published.commands, published.rows,
            published.bytes, published.tables, {}, {pixels, static_cast<std::size_t>(VisibleSurface->Stride()),
            published.depth, published.alpha}};
        auto* view = raster.Render(device, context, input);
        CHECK(VisibleSurface->Unlock() && view);
        view->GetResource(&resource);
    }
    ComPtr<ID3D11Buffer> result, staging;
    CHECK(SUCCEEDED(resource.As(&result)));
    D3D11_BUFFER_DESC desc{};
    result->GetDesc(&desc);
    desc.Usage = D3D11_USAGE_STAGING;
    desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    desc.BindFlags = desc.MiscFlags = desc.StructureByteStride = 0;
    CHECK(SUCCEEDED(device.CreateBuffer(&desc, nullptr, &staging)));
    context.CopyResource(staging.Get(), result.Get());
    D3D11_MAPPED_SUBRESOURCE mapped{};
    CHECK(SUCCEEDED(context.Map(staging.Get(), 0, D3D11_MAP_READ, 0, &mapped)));
    const auto* actual = static_cast<const unsigned*>(mapped.pData);
    bool ok = true;
    for (unsigned i = 0; i < expected.size(); ++i) {
        const unsigned packed = (unsigned(Depth) << 16) | expected[i];
        if (actual[i] == packed) continue;
        std::fprintf(stderr, "RGB565/Z (%u,%u) got %08x expected %08x\n", i % Width, i / Width, actual[i], packed);
        ok = false;
        break;
    }
    context.Unmap(staging.Get(), 0);
    return ok;
}

bool Check_Colors(Surface& surface, const Colors& expected)
{
    const auto* pixels = surface.Lock();
    CHECK(pixels);
    const bool ok = !std::memcmp(pixels, expected.data(), sizeof(expected));
    return surface.Unlock() && ok;
}

bool Check_Frame(ID3D11Device& device, ID3D11DeviceContext& context, DSurface& target, DSurface& visible,
    const Colors& expected, unsigned count)
{
    CHECK(batch.pending.size() == count);
    {
        SpriteCopyScope copy(&visible, Area, &target, Area);
        CHECK(copy.Copy_Visible_Base());
        copy.Commit();
    }
    Dx11SpriteRaster raster, restored;
    CHECK(published.commands.size() == count && Check_GPU(raster, device, context, expected));
    Release_Sprite_Device();
    CHECK(Check_GPU(restored, device, context, expected));
    if (published.commands.front().paletteOffset) {
        // Reject an invalid phase, a wrapped uint numerator and an oversized
        // horizontal read before dispatching any commands.
        SpriteLockScope inspect(&visible);
        const auto* pixels = visible.Lock();
        CHECK(pixels);
        const auto original = published.commands.front();
        auto image = original;
        const SpriteRasterInput invalid{Width, Height, {}, {}, {&image, 1}, published.rows,
            published.bytes, published.tables, {}, {pixels, std::size_t(visible.Stride()), published.depth, published.alpha}};
        image.baseZ = image.paletteOffset;
        CHECK(!restored.Render(device, context, invalid));
        image = original;
        image.shadeOffset = UINT_MAX;
        CHECK(!restored.Render(device, context, invalid));
        image = original;
        image.shadeOffset *= 2;
        CHECK(!restored.Render(device, context, invalid));

        Dx11Presenter unavailable;
        long result = S_OK;
        Rgb565FrameView frame{pixels, Width, Height, std::size_t(visible.Stride())};
        CHECK(!Try_Present_Sprites(unavailable, frame, true, result) && FAILED(result) &&
            published.commands.empty() && frame.pixels == pixels &&
            !std::memcmp(pixels, expected.data(), sizeof(expected)) && visible.Unlock());
    }
    CHECK(Check_Colors(visible, expected) && published.commands.empty());
    CHECK(Check_Colors(target, expected) && batch.pending.empty());
    return true;
}

struct Measure {
    SurfaceWork work;
    Measure() { surfaceWork = &work; }
    ~Measure() { surfaceWork = nullptr; }
};

// A foreground point in the next pan's uncovered strip survives retirement
// of the foreground command list. The reverse pan replaces it with the tile.
bool Point_Across_Pan()
{
    const Rect view(0, 0, 632, 568);
    const Point2D point(22, 335);
    DSurface tile(800, 600), target(800, 600);
    ZBuffer depth(view);
    ABuffer alpha(view);
    TileSurface = &tile;
    CompositeSurface = &target;
    DepthBuffer = &depth;
    AlphaBuffer = &alpha;
    CHECK(tile.Fill(Base) && target.Fill(0));
    batch.frameActive = true;
    CHECK(Begin_Terrain_Frame(view, true) && depth.Fill(0xffff) && alpha.Fill(127));
    const auto restore = [&] {
        SpriteCopyScope copy(CompositeSurface, view, TileSurface, view);
        CHECK(copy.Copy_Terrain_Base() || CompositeSurface->Blit_From(view, *TileSurface, view));
        copy.Commit();
        return true;
    };
    CHECK(restore() && batch.base.Tracks(&target));
    {
        SpriteLockScope pass(&target);
        CHECK(target.Lock());
    }
    {
        PrimitiveBatchScope foreground(&target);
        CHECK(target.Put_Pixel(point, 0xe00f));
    }
    CHECK(target.Unlock()); // No read or publication may materialize a pending point before the pan.
    const auto pan = [&](int dx) {
        CHECK(!Begin_Terrain_Frame(view, false));
        Set_Scene_Pan(dx, 0);
        const Point2D shift(dx, 0);
        const auto src = Intersect(view, view - shift);
        CHECK(Pan_Terrain_Frame(src + shift, src));
        depth.Pan(-dx, 0, 0xffff);
        alpha.Pan(-dx, 0, 127);
        auto* old = CompositeSurface;
        CompositeSurface = static_cast<DSurface*>(TileSurface);
        TileSurface = old;
        return restore();
    };
    CHECK(pan(23) && CompositeSurface->Get_Pixel(point) == 0xe00f &&
        CompositeSurface->Get_Pixel({45, 335}) == Base);
    CHECK(pan(-23) && CompositeSurface->Get_Pixel(point) == Base);
    Clear_Batch();
    batch.frameActive = false;
    TileSurface = CompositeSurface = nullptr;
    DepthBuffer = nullptr;
    AlphaBuffer = nullptr;
    std::puts("Foreground (22,335) remains in the uncovered strip and is replaced on reverse pan");
    return true;
}

bool Points(ID3D11Device& device, ID3D11DeviceContext& context)
{
    DSurface target(Width, Height), visible(Width, Height), reference(Width, Height);
    CompositeSurface = &target;
    VisibleSurface = &visible;
    Clear_Batch();
    batch.frameActive = false;
    CHECK(target.Fill(Base) && reference.Fill(Base));
    DSurface::RedRight = 11;
    DSurface::GreenRight = 5;
    DSurface::BlueRight = 0;
    DSurface::RedLeft = DSurface::BlueLeft = 3;
    DSurface::GreenLeft = 2;
    PaletteClass palette(RGBClass(0, 0, 0));
    HSVClass hue(75, 220, 255);
    ColorScheme scheme("Surface", hue, palette, palette, 1, true);
    const auto paint = [&](DSurface& dest) {
        LogicalSurface = &dest;
        // The two corners overwrite ends of previously submitted lines.
        Draw_Box({3, 4, 27, 13}, BOXSTYLE_RAISED, true);
        LogicalSurface = nullptr;
        return dest.Put_Pixel({0, 0}, 0x12345) && dest.Put_Pixel_Clip({64, 38}, -1, Area) &&
            !dest.Put_Pixel_Clip({1, 1}, 1, {2, 0, 3, 3}) && !dest.Put_Pixel({Width, 0}, 1);
    };
    Colors expected;
    CHECK(paint(reference));
    const auto* result = reference.Lock();
    CHECK(result);
    std::memcpy(expected.data(), result, sizeof(expected));
    CHECK(reference.Unlock() && expected.front() == 0x2345 && expected.back() == 0xffff &&
        expected[17 * Width + 3] != Base && expected[17 * Width + 3] == expected[4 * Width + 30]);
    Measure m;
    batch.frameActive = true;
    {
        SpriteLockScope pass(&target);
        CHECK(target.Lock());
    }
    {
        PrimitiveBatchScope primitives(&target);
        CHECK(paint(target));
    }
    CHECK(target.Unlock() && !m.work.fill.calls && !m.work.lock.calls);
    CHECK(batch.pending.size() == 9 && batch.rows.size() == 9 && batch.bytes.empty());
    {
        SpriteLockScope inspect(&target);
        CHECK(target.Get_Pixel({3, 17}) == Base && target.Get_Pixel({0, 0}) == Base);
    }
    CHECK(Check_Frame(device, context, target, visible, expected, 9));
    auto* raw = static_cast<unsigned short*>(target.Lock());
    CHECK(raw && target.Put_Pixel({0, 0}, 42) && raw[0] == 42 && target.Unlock());
    CHECK(target.Put_Pixel({0, 0}, 43) && raw[0] == 43 && batch.pending.empty());
    raw[0] = 44;
    CHECK(target.Get_Pixel({0, 0}) == 44);
    batch.frameActive = false;
    std::puts("Draw_Box and clipped points: 9 GPU solids, no CPU corner replay, held and escaped aliases immediate");
    return true;
}

bool Copies(ID3D11Device& device, ID3D11DeviceContext& context)
{
    DSurface target(Width, Height), visible(Width, Height);
    CompositeSurface = &target;
    VisibleSurface = &visible;
    batch.frameActive = false;
    CHECK(target.Fill(Base));
    Clear_Batch();
    Colors expected;
    expected.fill(Base);
    const Rect srcClip(1, 1, 14, 11), dstClip(3, 2, 32, 17);
    const auto paint = [&](DSurface& out, Surface& src) {
        return out.Fill_Rect({5, 4, 15, 11}, 0xcafe) &&
            out.Blit_From(dstClip, {-2, 1, 15, 9}, src, srcClip, {-1, 0, 15, 9}) &&
            out.Blit_From({9, 5, 13, 9}, src, {2, 1, 13, 9}, true) &&
            out.Blit_From({7, 7, 15, 9}, out, {4, 5, 15, 9}, true);
    };
    Measure m;
    {
        DSurface src(17, 13), reference(Width, Height);
        auto* raw = static_cast<unsigned short*>(src.Lock());
        CHECK(raw && src.Unlock());
        for (int i = 0; i < 17 * 13; ++i) raw[i] = i % 5 ? 0x8200 + i : 0;
        CHECK(reference.Fill(Base) && paint(reference, src));
        CHECK(reference.Blit_From({39, 23, 13, 9}, src, {2, 1, 13, 9}));
        CHECK(reference.Blit_From({42, 24, 13, 9}, src, {2, 1, 13, 9}, true));
        const auto* result = reference.Lock();
        CHECK(result);
        std::memcpy(expected.data(), result, sizeof(expected));
        CHECK(reference.Unlock());
        m.work = {};
        batch.frameActive = true;
        CHECK(paint(target, src));
        // Reading the source of the overlapping copy consumed just its predecessors.
        CHECK(batch.pending.size() == 1 && batch.pending.front().command.mode == SceneRasterMode::HudImage);
        CHECK(target.Blit_From({39, 23, 13, 9}, src, {2, 1, 13, 9}));
        CHECK(target.Blit_From({42, 24, 13, 9}, src, {2, 1, 13, 9}, true));
        const auto words = batch.bytes.size();
        CHECK(target.Blit_From(Area, target, Area) && batch.bytes.size() == words && batch.pending.size() == 3);
        CHECK(!target.Blit_From({Width, 0, 2, 3}, src, {0, 0, 2, 3}));
        raw[19] ^= 0xffff; // Neither a later write nor source destruction may affect the packet.
        SpriteLockScope inspect(&target);
        CHECK(target.Get_Pixel({39, 23}) == Base);
    }
    CHECK(!m.work.blit.calls && !m.work.lock.calls && !m.work.fill.calls);
    CHECK(Check_Frame(device, context, target, visible, expected, 3));

    // The read above lent the caller a writable pointer. It remains live across Unlock.
    auto* escaped = static_cast<unsigned short*>(target.Lock());
    CHECK(escaped && target.Unlock());
    BSurface image(5, 3, 2);
    CHECK(image.Fill(0x1357));
    CHECK(target.Blit_From({0, 0, 5, 3}, image, image.Get_Rect()) && escaped[0] == 0x1357);
    escaped[0] = 0x2468;
    CHECK(target.Get_Pixel({0, 0}) == 0x2468 && batch.pending.empty() && m.work.blit.calls == 1);
    std::puts("5 RGB565 copies, 0 software blits before alias, 3 published images, 1 immediate alias blit");
    batch.frameActive = false;
    return true;
}

bool Scaling(ID3D11Device& device, ID3D11DeviceContext& context)
{
    DSurface target(Width, Height), visible(Width, Height), reference(Width, Height);
    CompositeSurface = &target;
    VisibleSurface = &visible;
    Clear_Batch();
    batch.frameActive = false;
    std::array<unsigned char, 1 + 17 * 13 * 2> storage{};
    BSurface image(17, 13, 2, storage.data() + 1);
    for (int i = 0; i < 17 * 13; ++i) {
        const unsigned short value = i % 3 ? 0x8800 + i : 0;
        std::memcpy(storage.data() + 1 + i * 2, &value, 2);
    }
    CHECK(target.Fill(Base) && reference.Fill(Base));
    const auto paint = [&](DSurface& out, bool capture) {
        CHECK(out.Blit_From({41, 2, 13, 17}, image, {1, 2, 13, 3}));
        if (capture) CHECK(batch.rows.size() == 17 && batch.bytes.size() == 3 * 7 &&
            batch.rows[0].rleOffset == batch.rows[5].rleOffset);
        CHECK(out.Blit_From({3, 2, 29, 17}, {-4, -2, 37, 20}, image,
            {2, 1, 13, 11}, {-2, -1, 15, 14}, true));
        if (capture) {
            const auto& cmd = batch.pending.back().command;
            CHECK(cmd.shadeOffset == 15 && cmd.paletteOffset == 37 && cmd.baseZ == 1);
            CHECK(batch.rows[cmd.firstRow].rleSize == 22 && cmd.width == 28);
        }
        CHECK(out.Blit_From({4, 21, 11, 7}, {-2, -1, 13, 8}, image,
            {0, 0, 17, 13}, {0, 0, 17, 13}));
        CHECK(out.Blit_From({43, 4, 18, 15}, out, {41, 2, 13, 17}, true));
        const auto words = batch.bytes.size();
        CHECK(out.Blit_From({12, 32, 15, 6}, image, {0, 0, 1, 1}, true));
        CHECK(out.Blit_From({29, 33, 19, 5}, image, {1, 0, 1, 1}));
        if (capture) CHECK(batch.pending.size() == 4 && batch.bytes.size() == words &&
            batch.pending.back().command.mode == SceneRasterMode::Solid);
        return true;
    };
    CHECK(paint(reference, false));
    Colors expected;
    const auto* pixels = reference.Lock();
    CHECK(pixels);
    std::memcpy(expected.data(), pixels, sizeof(expected));
    CHECK(reference.Unlock());
    Measure m;
    batch.frameActive = true;
    CHECK(paint(target, true));
    CHECK(!m.work.scale.calls && !m.work.lock.calls);
    storage.fill(0);
    CHECK(Check_Frame(device, context, target, visible, expected, 4));
    auto* raw = static_cast<unsigned short*>(target.Lock());
    CHECK(raw && target.Blit_From({1, 1, 7, 5}, image, {0, 0, 17, 13}) &&
        raw[Width + 1] == 0 && target.Unlock());
    CHECK(target.Blit_From({1, 1, 7, 5}, image, {0, 0, 17, 13}));
    raw[Width + 1] = 0x1122;
    CHECK(target.Get_Pixel({1, 1}) == 0x1122 && m.work.scale.calls == 2 && batch.pending.empty());
    std::puts("6 stretches, 0 software scales before alias, 17 output rows from 3 packed rows, 2 alias fallbacks");
    batch.frameActive = false;
    return true;
}

bool Check_Phases(ID3D11Device& device, ID3D11DeviceContext& context)
{
    DSurface target(Width, Height), reference(Width, Height), source(19, 15), visible(Width, Height);
    CompositeSurface = &target;
    VisibleSurface = &visible;
    Dx11SpriteRaster raster;
    auto* raw = static_cast<unsigned short*>(source.Lock());
    CHECK(raw && source.Unlock());
    for (int i = 0; i < 19 * 15; ++i) raw[i] = i % 4 ? i : 0;
    const Rect clip(4, 2, 31, 25), src(2, 1, 15, 13);
    unsigned hits = 0;
    for (int i = 0; i < 384; ++i) {
        const Rect dst(-i % 7, -(i / 7) % 5, 2 + i % 41, 2 + i % 29);
        const Rect part(i % 5 - 2, i % 3 - 1, 1 + i % 19, 1 + i % 15);
        Clear_Batch();
        batch.frameActive = false;
        CHECK(target.Fill(Base) && reference.Fill(Base));
        const bool expected = reference.Blit_From(clip, dst, source, src, part, i & 1);
        Measure m;
        batch.frameActive = true;
        CHECK(target.Blit_From(clip, dst, source, src, part, i & 1) == expected);
        CHECK(!m.work.scale.calls && !m.work.blit.calls);
        Colors colors;
        const auto* b = reference.Lock();
        CHECK(b);
        std::memcpy(colors.data(), b, sizeof(colors));
        CHECK(reference.Unlock());
        if (!batch.pending.empty()) {
            ++hits;
            {
                SpriteCopyScope copy(&visible, Area, &target, Area);
                CHECK(copy.Copy_Visible_Base());
                copy.Commit();
            }
            CHECK(published.commands.size() == 1 && Check_GPU(raster, device, context, colors));
        }
        Flush_Sprite_Batch();
        const SpriteLockScope inspect(&target);
        CHECK(Check_Colors(target, colors));
    }
    std::printf("384 clipped sampling phases, %u GPU readbacks and 384 replays match software\n", hits);
    return hits == 315;
}

struct ReplaySurface final : DSurface {
    ReplaySurface() : DSurface(Area.Width, Area.Height) {}
    static void Set565() { PrimaryColorMode = COLORMODE_565; }
    bool fail = false;
    mutable int failOn = 0;
    bool rejectBlit = false;
    int blits = 0;
    bool Blit_From(const Rect& dest, const Surface& source, const Rect& src, bool trans, bool flag) override {
        ++blits;
        return !rejectBlit && DSurface::Blit_From(dest, source, src, trans, flag);
    }
    void* Lock(Point2D at = {0, 0}) const override {
        return fail || (failOn && !--failOn) ? nullptr : DSurface::Lock(at);
    }
};

std::shared_ptr<SidebarHudShapes> Blend_Panel()
{
    auto run = std::make_shared<SidebarHudShapes>();
    run->part = SidebarPanelScope::Credits;
    run->bounds = {0, 0, 1, 1};
    run->rows.push_back({});
    run->commands.push_back({0, 0, 1, 1, 0, 129, 0, 0, 0xffff, SceneRasterMode::Solid, 0});
    return run;
}

bool Check_Base_Recovery()
{
    Clear_Batch();
    ReplaySurface source, visible, copy;
    VisibleSurface = &visible;
    CompositeSurface = &source;
    CHECK(visible.Fill(0) && source.Fill(0) && copy.Fill(0));
    Colors prior{};
    prior[0] = Base;
    published.surface = &visible;
    CHECK(published.window.Seed(Width, Height, Area, {prior.data(), Width}, {0, 0}));
    published.window.active = true;
    batch.frameActive = true;
    {
        SpriteCopyScope scope(&visible, Area, &source, Area);
        visible.failOn = 1;
        CHECK(!scope.Copy_Visible_Base() && published.window.active);
        visible.failOn = 2;
        CHECK(!visible.Lock() && !visible.Is_Locked() && published.window.active);
    }
    CHECK(visible.Get_Pixel({0, 0}) == Base && !published.window.active);

    ReplaySurface::Set565();
    batch.chrono = std::make_shared<FrozenScene>();
    batch.rows.push_back({});
    const SpriteRasterCommand blend{0, 0, 1, 1, 0, 129, 0, 0, 0xffff, SceneRasterMode::Solid, 0};
    batch.Queue({blend, {&source}, {&copy}});
    copy.fail = true;
    CHECK(!Freeze_Chrono(source, 0) && batch.pending.size() == 1 && !chronoCue.frozen);
    copy.fail = false;
    CHECK(Freeze_Chrono(source, 0) && batch.pending.empty() && chronoCue.frozen &&
        chronoCue.frozen->scene.fallback[0] == 0x7bef && copy.Get_Pixel({0, 0}) == 0x7bef);
    Reset_Chrono();
    Clear_Batch();
    batch.frameActive = false;
    VisibleSurface = CompositeSurface = nullptr;
    return true;
}

bool Check_Hud_Failures()
{
    ReplaySurface side, radar;
    CHECK(side.Fill(0) && radar.Fill(0));
    auto& pass = sidebarPips.emplace();
    pass.target = &side;
    pass.panels = std::make_shared<SidebarPanels>();
    pass.panels->runs = {Blend_Panel(), Blend_Panel()};
    pass.panels->Compact();
    pass.Update_Bounds();
    side.failOn = 2;
    CHECK(!side.Lock() && sidebarPips && !side.Is_Locked());
    const Rect hit(0, 0, 1, 1), miss(3, 0, 1, 1);
    side.failOn = 2;
    CHECK(Materialize(&side, &miss, "miss") && !Materialize(&side, &hit, "panels"));
    CHECK(sidebarPips && sidebarPips->panels->runs.size() == 1 && !side.Is_Locked());
    CHECK(side.Get_Pixel({0, 0}) == 0xb5d6 && !sidebarPips);

    radarSource = {&radar, std::make_shared<RadarGradients>(), true};
    float step = 0.25f, position = 0;
    CHECK(radarSource.lines->Append({0, 0}, {1, 0}, 0xffffff, 0xffffff, step, position));
    radar.failOn = 2;
    CHECK(!radar.Lock() && radarSource.lines && !radar.Is_Locked());
    radar.fail = true;
    CHECK(Materialize(&radar, &miss, "miss") && !Materialize(&radar, &hit, "gradient"));
    Flush_Sprite_Batch();
    CHECK(radarSource.lines);
    radar.fail = false;
    CHECK(Materialize(&radar, &hit, "retry") && !radarSource.lines);
    return true;
}

bool Check_Hud_Timeout(bool destroyDest)
{
    std::optional<ReplaySurface> side, visible;
    SidebarSurface = &side.emplace();
    VisibleSurface = &visible.emplace();
    CHECK(side->Fill(0) && visible->Fill(0));
    const auto previous = DAT_00B78168;
    const auto blocked = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    CHECK(blocked);
    DAT_00B78168 = blocked;
    const bool emptyDenied = !visible->Lock();
    DAT_00B78168 = previous;
    CHECK(emptyDenied && !visible->Is_Locked());
    auto& pass = sidebarPips.emplace();
    pass.target = SidebarSurface;
    pass.shapes = Blend_Panel();
    pass.Update_Bounds();
    sidebarHudUsed = batch.frameActive = true;
    CHECK(Blit_Sidebar_Hud(*visible, Area, *side, Area) && sidebarCopy.pending);
    visible->rejectBlit = true;
    CHECK(!Blit_Sidebar_Hud(*visible, Area, *side, Area) && sidebarCopy.pending);
    visible->rejectBlit = false;
    batch.frameActive = false;
    DAT_00B78168 = blocked;
    CHECK(!visible->Lock());
    if (destroyDest) visible.reset();
    else side.reset();
    DAT_00B78168 = previous;
    CloseHandle(blocked);
    if (destroyDest) {
        VisibleSurface = &visible.emplace();
        const SpriteLockScope raw(VisibleSurface);
        CHECK(visible->Fill(Base));
    } else {
        SidebarSurface = &side.emplace();
        CHECK(side->Fill(Base));
        const SpritePresentScope guard(VisibleSurface);
        CHECK(guard && sidebarCopy.pass && !sidebarCopy.pass->target);
        visible->fail = true;
        Hide_Sidebar_Hud();
        CHECK(sidebarCopy.pending && !visible->Is_Locked());
        visible->fail = false;
    }
    Hide_Sidebar_Hud();
    CHECK(!sidebarCopy.pass && !sidebarPips && !sidebarHudUsed);
    CHECK(visible->Get_Pixel({0, 0}) == (destroyDest ? Base : 0x7bef));
    CHECK(side->Get_Pixel({0, 0}) == (destroyDest ? 0x7bef : Base));
    VisibleSurface = SidebarSurface = nullptr;
    return true;
}

bool Check_Pan_Failure()
{
    ReplaySurface tile, composite;
    TileSurface = &tile;
    CompositeSurface = &composite;
    batch.frameActive = true;
    composite.rejectBlit = true;
    batch.Queue({{0, 0, 2, 1, 0, 129, 0, 0, 0xffff, SceneRasterMode::Solid, 0}, {&tile}});
    Set_Scene_Pan(1, 0);
    CHECK(!Move_Terrain_Color({1, 0, 2, 1}, {0, 0, 2, 1}));
    CHECK(composite.blits == 1 && batch.pending.empty() && !batch.pan.X && !batch.reusingTerrain);
    batch.frameActive = false;
    TileSurface = nullptr;
    CompositeSurface = nullptr;
    return true;
}

bool Check_Publication_Repair(bool failFlush, bool failBlit)
{
    Clear_Batch();
    ReplaySurface source, visible, side;
    VisibleSurface = &visible;
    CompositeSurface = &source;
    SidebarSurface = &side;
    CHECK(source.Fill(0) && visible.Fill(0) && side.Fill(0));
    const Rect world(0, 0, Width - 1, Height - 1);
    batch.frameActive = true;
    auto& pass = sidebarPips.emplace();
    pass.target = &side;
    pass.shapes = Blend_Panel();
    pass.Update_Bounds();
    sidebarHudUsed = true;
    const Rect hud(Width - 1, 0, 1, 1);
    CHECK(Blit_Sidebar_Hud(visible, hud, side, pass.bounds) && sidebarCopy.pending);
    visible.blits = 0;
    batch.rows.push_back({});
    const SpriteRasterCommand blend{0, 0, 1, 1, 0, 129, 0, 0, 0xffff, SceneRasterMode::Solid, 0};
    batch.Queue({blend, {&source}});
    Publish(&visible, world, &source, world, false, published);
    CHECK(!sidebarCopy.pending && published.hudStart == 1 && published.commands.size() == 2);
    auto& bar = published.bar.emplace();
    bar.owner = world;
    bar.art.bounds = {0, Height - 1, 1, 1};
    bar.art.rows.push_back({});
    bar.art.commands.push_back(blend);
    bar.art.commands.back().y = Height - 1;
    {
        SpriteCopyScope scope(&visible, world, &source, world);
        CHECK(scope.Copy_Visible_Base());
        source.fail = failFlush;
        visible.rejectBlit = failBlit;
        failPublication = true;
        scope.Commit();
        failPublication = false;
    }
    CHECK(visible.blits == (failFlush ? 0 : 1) && !visible.Is_Locked() && !source.Is_Locked());
    if (failBlit || failFlush) {
        CHECK(published.incomplete == world && published.commands.empty() && published.bar && sidebarCopy.pending);
        CHECK(!visible.Lock() && !visible.Put_Pixel({0, 0}, 0x1111));
        Dx11Presenter unavailable;
        Rgb565FrameView frame{};
        long error = S_OK;
        CHECK(Try_Present_Sprites(unavailable, frame, true, error) && FAILED(error));
        source.fail = visible.rejectBlit = false;
        if (failFlush) {
            batch.frameActive = false;
            const Rect partial(0, 0, 1, 1);
            SpriteCopyScope partialCopy(&visible, partial, &source, partial);
            CHECK(!partialCopy.Copy_Visible_Base() && !visible.Lock() && published.incomplete == world);
        }
        SpriteCopyScope retry(&visible, world, &source, world);
        CHECK(retry.Copy_Visible_Base());
        retry.Commit();
    }
    CHECK(!published.incomplete.Is_Valid() && !published.commands.empty());
    const auto* pixels = static_cast<unsigned short*>(visible.Lock());
    CHECK(pixels && pixels[0] == 0x7bef && pixels[(Height - 1) * Width] == 0x7bef && pixels[Width - 1] == 0x7bef);
    CHECK(visible.Unlock() && !published.bar && published.commands.empty() && !sidebarCopy.pass);
    batch.frameActive = false;
    Hide_Sidebar_Hud();
    Clear_Batch();
    VisibleSurface = CompositeSurface = SidebarSurface = nullptr;
    return true;
}

bool Check_Translated_Camera()
{
    Clear_Batch();
    ReplaySurface source, visible;
    PublishedScene scene;
    const auto savedCamera = waterCamera;
    auto* savedVisible = VisibleSurface;
    const auto savedPrepare = prepareWorldPasses;
    VisibleSurface = &visible;
    waterCamera = {107, -28, 2.f, 1.f, 0.5f, true, 81};
    waterCamera.screenWidth = 123;
    waterCamera.theater = YR_RENDER_SNOW;
    waterImpacts.Clear();
    waterImpacts.Add(113, -21, 40, 81); // source (6,7) becomes (10,9)
    prepareWorldPasses = [](RenderSubmission& submission) noexcept { submission.frame.scenario = 42; };
    batch.rows.push_back({});
    batch.Queue({{6, 7, 1, 1, 0, 0, 0, 0, 0, SceneRasterMode::Terrain}, {&source}});
    Publish(&visible, {9,8,8,5}, &source, {5,6,8,5}, false, scene);
    prepareWorldPasses = savedPrepare;
    VisibleSurface = savedVisible;
    waterCamera = savedCamera;
    waterImpacts.Clear();
    Clear_Batch();

    const auto& frame = scene.render.frame;
    CHECK(frame.scenario == 42 && frame.tick == 81 && frame.origin_x == 103 && frame.origin_y == -30);
    CHECK(frame.origin_x == scene.water.x && frame.origin_y == scene.water.y);
    CHECK(frame.left == 9 && frame.top == 8 && frame.right == 17 && frame.bottom == 13);
    CHECK(frame.screen_width == 123 && frame.screen_height == 5 && (frame.native_effects & YR_RENDER_WATER));
    CHECK((frame.native_effects & YR_RENDER_THEATER_MASK) == (YR_RENDER_SNOW << YR_RENDER_THEATER_SHIFT));
    CHECK(scene.commands.size() == 2 && scene.render.worldEnd == 1 && scene.hudStart == 2);
    const auto& hit = scene.commands.back();
    CHECK(hit.mode == SceneRasterMode::WaterWake && hit.baseZ == 10 && hit.shadeOffset == 9);
    return true;
}

bool Check_Publication_Order()
{
    Clear_Batch();
    ReplaySurface source, other, visible;
    PublishedScene scene;
    CHECK(AlphaBuffer->Fill(127));
    batch.rows.push_back({});
    const Rect from(5, 6, 8, 5), to(9, 8, 8, 5);
    const auto planes = [](int x, int y, unsigned short z, unsigned short a, Surface* target) {
        auto* depth = reinterpret_cast<unsigned short*>(DepthBuffer->Get_Buffer_Offset({x, y}));
        auto* alpha = reinterpret_cast<unsigned short*>(AlphaBuffer->Get_Buffer_Offset({x, y}));
        *depth = z;
        *alpha = a;
        return ReplayTarget::Planes(target, depth, Width, alpha, Width);
    };
    // Neither a different surface nor a clipped foreground draw closes the world.
    SpriteRasterCommand solid{6, 7, 1, 1, 0, 0, 0, 0, 1, SceneRasterMode::Solid, 0};
    batch.Queue({solid, {&other}});
    batch.pending.back().afterWorld = true;
    solid.x = 4;
    solid.width = 2;
    batch.Queue({solid, {&source}});
    batch.pending.back().afterWorld = true;
    // Mirror only. The next, canonical draw overlaps the first sample.
    // A second remapped sample must survive at the adjacent coordinate.
    SpriteRasterCommand spark{1, 2, 1, 1, 0, 0, 0, 42, 0xabcdef, SceneRasterMode::Spark, 0};
    batch.Queue({spark, planes(18, 17, 111, 11, &other), {&source, 6, 7}});
    batch.Queue({spark, planes(19, 17, 222, 22, &other), {&source, 7, 7}});
    spark.x = 6;
    spark.y = 7;
    batch.Queue({spark, planes(6, 7, 333, 33, &source)});
    solid.x = 8;
    batch.Queue({solid, {&source}});
    batch.pending.back().afterWorld = true;
    Publish(&visible, to, &source, from, false, scene);
    CHECK(scene.commands.size() == 4 && scene.render.worldEnd == 3 && scene.foreground == 2);
    CHECK(scene.commands[0].x == 10 && scene.commands[0].y == 9 && scene.commands[1].x == 11 &&
        scene.commands[2].x == 10 && scene.commands[3].x == 12);
    constexpr auto p = 9 * Width + 10;
    CHECK(scene.depth.size() > p + 1 && scene.alpha.size() > p + 1);
    CHECK(scene.depth[p] == 333 && scene.alpha[p] == 33 &&
        scene.depth[p + 1] == 222 && scene.alpha[p + 1] == 22);
    CHECK(batch.pending.front().command.x == 6 && batch.pending[2].command.x == 1);
    Clear_Batch();
    CHECK(DepthBuffer->Fill(Depth) && AlphaBuffer->Fill(127));
    return true;
}

bool Check_Replay_Retirement()
{
    Clear_Batch();
    ReplaySurface primary, old, replacement;
    CHECK(primary.Fill(0) && old.Fill(0) && replacement.Fill(0));
    batch.rows.push_back({});
    const SpriteRasterCommand blend{0, 0, 1, 1, 0, 129, 0, 0, 0xffff, SceneRasterMode::Solid, 0};
    // Lose a primary and a mirror in one retirement. The surviving command
    // must no longer inherit the removed copy's offset or lock requirement.
    batch.Queue({blend, {&old}});
    batch.Queue({blend, {&primary}, {&old, 3, 1}});
    auto offset = blend;
    offset.x = 1;
    batch.Queue({offset, {&primary}, {&replacement, 2, 1}});
    CHECK(batch.MayTouch(&old) && batch.MayTouch(&replacement));
    Forget_Sprite_Surface(&old);
    CHECK(batch.pending.size() == 2 && !batch.MayTouch(&old));
    const auto& detached = batch.Mirror(batch.pending.front());
    CHECK(!detached.surface && !detached.x && !detached.y);
    old.fail = true;
    const Rect sample(2, 1, 1, 1);
    CHECK(Materialize(&replacement, &sample, "check.replacement") && batch.pending.size() == 1);
    CHECK(batch.pending.front().command.x == 0 && replacement.Get_Pixel({2,1}) == 0x7bef);
    CHECK(Materialize(&primary, nullptr, "check.detached") && batch.pending.empty());
    old.fail = false;
    CHECK(primary.Get_Pixel({0,0}) == 0x7bef && primary.Get_Pixel({1,0}) == 0x7bef &&
        old.Get_Pixel({3,1}) == 0 && old.Get_Pixel({0,0}) == 0);
    return true;
}

// Real background forwarding, delayed surface reads and failed mirror locks.
// All draws deliberately use the same raster row, including the foreground.
bool Check_Terrain_Mirror_Retirement()
{
    Clear_Batch();
    ReplaySurface tile, composite, other;
    CHECK(tile.Fill(0) && composite.Fill(0) && other.Fill(0));
    auto* rgb = static_cast<unsigned short*>(tile.Lock());
    auto* old = static_cast<unsigned short*>(composite.Lock());
    CHECK(rgb && old && tile.Unlock() && composite.Unlock());
    TileSurface = &tile;
    CompositeSurface = &composite;
    batch.frameActive = true;
    CHECK(Begin_Terrain_Frame(Area, true));
    auto* z = reinterpret_cast<unsigned short*>(DepthBuffer->Get_Buffer_Offset({0, 0}));
    auto* a = reinterpret_cast<unsigned short*>(Shroud_Offset(*AlphaBuffer, {0, 0}, 1, 1, true));
    batch.rows.emplace_back();
    SpriteRasterCommand blend{0, 0, 1, 1, 0, 129, 0, 0, 0xffff, SceneRasterMode::Solid, 0};
    for (int i = 0; i != 5; ++i) {
        blend.x = i;
        batch.Queue({blend, {&tile, rgb + i, z + i, a + i, tile.Stride(), Width, Width}});
    }
    const auto attach = [&] {
        SpriteCopyScope copy(&composite, Area, &tile, Area);
        copy.Commit();
        return batch.terrain.tile == &tile && batch.terrain.retainedCommands == batch.pending.size() &&
            batch.MayTouch(&composite) && batch.Mirror(batch.pending.back()).surface == &composite;
    };
    CHECK(attach());
    blend.x = 12;
    batch.Queue({blend, {&composite}});
    const Rect firstTwo(0, 0, 2, 1), middle(2, 0, 1, 1);
    composite.failOn = 2;
    CHECK(!Materialize(&composite, &firstTwo, "check.terrain.failure"));
    CHECK(batch.terrain.retainedCommands == 4 && batch.pending.size() == 5 &&
        rgb[0] == 0x7bef && old[0] == rgb[0] && !rgb[1] && !old[1]);
    CHECK(Materialize(&tile, &middle, "check.terrain.middle") && rgb[2] == 0x7bef && old[2] == rgb[2]);
    CHECK(batch.terrain.retainedCommands == 3 && batch.pending.size() == 4);
    // An ordinary partial copy may override one, but not all, destinations.
    {
        const Rect from(3, 0, 1, 1), to(8, 0, 1, 1);
        SpriteCopyScope copy(&other, to, &tile, from);
        copy.Commit();
    }
    CHECK(batch.Mirror(batch.pending[1]).surface == &other && batch.Mirror(batch.pending[1]).x == 8);
    const auto epoch = batch.mirrorEpoch;
    CHECK(!Begin_Terrain_Frame(Area, false) && batch.pending.size() == 3 && batch.mirrorEpoch != epoch);
    CHECK(batch.MayTouch(&tile) && !batch.MayTouch(&composite) && !batch.MayTouch(&other));
    for (const auto& draw : batch.pending) CHECK(!batch.Mirror(draw).surface);
    composite.fail = other.fail = true;
    CHECK(Materialize(&tile, &firstTwo, "check.terrain.retry") && batch.pending.size() == 2);
    CHECK(rgb[0] == 0x7bef && rgb[1] == 0x7bef && !old[1] && !old[12]);
    // Cross the retained cut before a failed foreground lock. Only one
    // of the two backgrounds shares that foreground's read rectangle.
    composite.fail = other.fail = false;
    CHECK(attach());
    blend.x = 2;
    batch.Queue({blend, {&composite}});
    composite.failOn = 2;
    const Rect throughForeground(2, 0, 2, 1);
    CHECK(!Materialize(&composite, &throughForeground, "check.terrain.foreground"));
    CHECK(batch.terrain.retainedCommands == 1 && batch.pending.size() == 2 && rgb[3] == 0x7bef && old[3] == rgb[3]);
    CHECK(!Begin_Terrain_Frame(Area, false) && batch.pending.size() == 1 && !batch.MayTouch(&composite));
    // Reusing the same addresses must bind only the new copy. Force a
    // wrap with a direct mirror overriding the shared destination.
    batch.mirrorEpoch = UINT32_MAX;
    CHECK(attach());
    {
        SpriteCopyScope copy(&other, Area, &tile, Area);
        copy.Commit();
    }
    CHECK(batch.Mirror(batch.pending.front()).surface == &other);
    CHECK(!Begin_Terrain_Frame(Area, false) && batch.mirrorEpoch == 1);
    CHECK(!batch.Mirror(batch.pending.front()).surface && !batch.MayTouch(&composite) && !batch.MayTouch(&other));
    Forget_Sprite_Surface(&composite);
    composite.fail = true;
    CHECK(Materialize(&tile, nullptr, "check.terrain.wrap") && batch.pending.empty());
    CHECK(rgb[3] == 0x7bef && rgb[4] == 0x7bef && old[3] == rgb[3] && !old[4]);
    composite.fail = false;
    batch.frameActive = false;
    Clear_Batch();
    TileSurface = CompositeSurface = nullptr;
    std::printf("PASS terrain mirrors: shared foreground row, partial reads, lock retry, rebind + wrap (%zu bytes/draw)\n",
        sizeof(PendingDraw));
    return true;
}

bool Check_Replay_Failure(bool failMain, bool failCopy, bool flush)
{
    Clear_Batch();
    ReplaySurface first, target, copy;
    CHECK(first.Fill(0) && target.Fill(0) && copy.Fill(0));
    auto* a = static_cast<unsigned short*>(first.Lock());
    auto* b = static_cast<unsigned short*>(target.Lock());
    auto* c = static_cast<unsigned short*>(copy.Lock());
    CHECK(a && b && c && first.Unlock() && target.Unlock() && copy.Unlock());
    batch.rows.push_back({});
    const SpriteRasterCommand blend{0, 0, 1, 1, 0, 129, 0, 0, 0xffff, SceneRasterMode::Solid, 0};
    if (!flush) {
        auto separate = blend;
        separate.x = 4;
        batch.Queue({separate, {&first}});
    }
    batch.Queue({blend, {&first}, {&copy, 1, 0}});
    batch.Queue({blend, {&target}, {&copy}});
    batch.Queue({blend, {&target}, {&copy, 2, 0}});
    target.fail = failMain;
    copy.fail = failCopy;
    if (flush) Flush_Sprite_Batch();
    else CHECK(!Materialize(&copy, nullptr, "check"));
    CHECK(!first.Is_Locked() && !target.Is_Locked() && !copy.Is_Locked());
    CHECK(batch.pending.size() == (failCopy ? 3 : 2) + !flush);
    CHECK(!b[0] && !c[0] && !c[2] && a[0] == (failCopy ? 0 : 0x7bef) && a[0] == c[1]);
    if (!flush) {
        const Rect separate(4, 0, 1, 1);
        CHECK(!a[4] && Materialize(&first, &separate, "separate") && a[4] == 0x7bef);
    }
    target.fail = copy.fail = false;
    CHECK(Materialize(&copy, nullptr, "retry") && batch.pending.empty());
    CHECK(a[0] == 0x7bef && c[1] == 0x7bef && c[0] == 0x7bef && c[2] == 0x7bef);
    CHECK(b[0] == 0xb5d6); // Two blends with weights 128/127 and divisor 256.
    return true;
}

bool Check_Partial_Replay()
{
    Clear_Batch();
    ReplaySurface source, copy, dest;
    CHECK(source.Fill(0) && copy.Fill(0) && dest.Fill(0));
    batch.rows.push_back({});
    const SpriteRasterCommand blend{0, 0, 2, 1, 0, 129, 0, 0, 0xffff, SceneRasterMode::Solid, 0};
    batch.Queue({blend, {&source}, {&copy}});
    const Rect part(0, 0, 1, 1);
    batch.frameActive = true;
    copy.fail = true;
    {
        SpriteCopyScope scope(&dest, part, &source, part);
        CHECK(!source.Lock() && batch.pending.size() == 1 && !source.Is_Locked());
    }
    copy.fail = false;
    batch.frameActive = false;
    CHECK(source.Get_Pixel({0, 0}) == 0x7bef && copy.Get_Pixel({1, 0}) == 0x7bef && batch.pending.empty());
    return true;
}

bool Check_Weather_Replay()
{
    ReplaySurface target;
    auto* z = reinterpret_cast<unsigned short*>(DepthBuffer->Get_Buffer_Offset({0,0}));
    auto* alpha = reinterpret_cast<unsigned short*>(AlphaBuffer->Get_Buffer_Offset({0,0}));
    const auto oldAlpha = *alpha;
    const auto oldPrepare = prepareWorldPasses;
    auto* oldComposite = CompositeSurface;
    auto* oldTile = TileSurface;
    CompositeSurface = &target;
    *alpha = 127;
    for (int step=0; step<4; ++step) {
        Clear_Batch();
        TileSurface = step==1 ? &target : nullptr;
        CompositeSurface = TileSurface ? nullptr : &target;
        CHECK(target.Fill(Base));
        *z = Depth;
        prepareWorldPasses = +[](RenderSubmission&) noexcept {};
        if (step==3) prepareWorldPasses = nullptr;
        batch.bytes.push_back(1);
        batch.rows.push_back({0,1,SpriteRasterRow::FlatDepth,42,0,0,1});
        batch.tables.resize(512);
        batch.tables[257] = 0x71ab;
        SpriteRasterCommand ore{0,0,1,1,0,0,256,42,0,SceneRasterMode::IndexedSprite,1};
        batch.Queue({ore, ReplayTarget::Planes(&target, z, Width, alpha, Width)});
        batch.pending.back().afterWorld = step==2;
        CHECK(Materialize(&target,nullptr,"weather replay"));
        CHECK(*z==42 && target.Get_Pixel({0,0})==0x71ab);
        if (step<2) {
            CHECK(batch.pending.size()==1 && batch.pending.front().command.Light_Only());
            CHECK(target.Put_Pixel({0,0},0x1309));
            CHECK(Materialize(&target,nullptr,"weather reread"));
            CHECK(batch.pending.size()==1 && target.Get_Pixel({0,0})==0x1309);
        } else CHECK(batch.pending.empty());
    }
    Clear_Batch();
    CompositeSurface = oldComposite;
    TileSurface = oldTile;
    prepareWorldPasses = oldPrepare;
    *alpha = oldAlpha;
    *z = Depth;
    return true;
}

bool Check_Replay_Depth()
{
    Clear_Batch();
    ReplaySurface target, copy;
    CHECK(target.Fill(0xffff) && copy.Fill(0));
    auto* pixels = static_cast<unsigned short*>(target.Lock());
    CHECK(pixels && target.Unlock());
    auto* z = reinterpret_cast<unsigned short*>(DepthBuffer->Get_Buffer_Offset({0, 0}));
    auto* alpha = reinterpret_cast<unsigned short*>(AlphaBuffer->Get_Buffer_Offset({0, 0}));
    batch.bytes.push_back(1);
    batch.rows.push_back({0, 1, SpriteRasterRow::FlatDepth, 42, 0, 0, 1});
    const SpriteRasterCommand shadow{0, 0, 1, 1, 0, 0, 0, 42, 0x7bef, SceneRasterMode::ShadowSprite, 1};
    batch.Queue({shadow, {&target, pixels, z, alpha, target.Stride(), Width, Width}, {&copy}});
    copy.fail = true;
    Flush_Sprite_Batch();
    CHECK(batch.pending.size() == 1 && *pixels == 0xffff && *z == Depth);
    copy.fail = false;
    Flush_Sprite_Batch();
    CHECK(batch.pending.empty() && *pixels == 0x7bef && *z == 42 && copy.Get_Pixel({0, 0}) == 0x7bef);
    *z = Depth;
    return true;
}

template<class Plane>
bool Check_Plane_Release(Plane*& active)
{
    Clear_Batch();
    ReplaySurface target;
    auto* previous = active;
    {
        Plane temporary(Area);
        active = &temporary;
        auto* z = reinterpret_cast<unsigned short*>(DepthBuffer->Get_Buffer_Offset({0, 0}));
        auto* alpha = reinterpret_cast<unsigned short*>(AlphaBuffer->Get_Buffer_Offset({0, 0}));
        const SpriteRasterCommand spark{0, 0, 1, 1, 0, 0, 0, 42, 0xffff, SceneRasterMode::Spark, 0};
        batch.Queue({spark, ReplayTarget::Planes(&target, z, Width, alpha, Width)});
        target.fail = true;
    }
    active = previous;
    CHECK(batch.pending.empty() && !target.Is_Locked());
    return true;
}

bool Run(ID3D11Device& device, ID3D11DeviceContext& context)
{
    ZBuffer depth(Area);
    ABuffer alpha(Area);
    CHECK(depth.Fill(Depth));
    DepthBuffer = &depth;
    AlphaBuffer = &alpha;
    CHECK(Check_Translated_Camera() && Check_Publication_Order() && Check_Replay_Retirement());
    CHECK(Check_Terrain_Mirror_Retirement());
    CHECK(Check_Replay_Failure(true, false, false) && Check_Replay_Failure(false, true, false) &&
        Check_Replay_Failure(true, true, false) && Check_Replay_Failure(true, false, true) &&
        Check_Replay_Failure(false, true, true) && Check_Partial_Replay() && Check_Replay_Depth() && Check_Weather_Replay());
    CHECK(Check_Plane_Release(DepthBuffer) && Check_Plane_Release(AlphaBuffer));
    CHECK(Check_Base_Recovery() && Check_Hud_Failures() && Check_Hud_Timeout(false) && Check_Hud_Timeout(true));
    CHECK(Check_Pan_Failure());
    CHECK(Check_Publication_Repair(false, false) && Check_Publication_Repair(true, false) &&
        Check_Publication_Repair(false, true));
    Clear_Batch();
    const bool ok = Points(device, context) && Copies(device, context) &&
        Scaling(device, context) && Check_Phases(device, context);
    batch.frameActive = false;
    Clear_Batch();
    VisibleSurface = CompositeSurface = nullptr;
    DepthBuffer = nullptr;
    AlphaBuffer = nullptr;
    return ok;
}
} // namespace

int main(int argc, char** argv)
{
    if (argc != 2 || (std::strcmp(argv[1], "warp") && std::strcmp(argv[1], "hardware"))) return 2;
    SetEnvironmentVariableA("YR_X64_GPU_SPRITES", "1");
    SetEnvironmentVariableA("YR_X64_GPU_TERRAIN", "1");
    const bool warp = !std::strcmp(argv[1], "warp");
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> context;
    if (FAILED(D3D11CreateDevice(nullptr, warp ? D3D_DRIVER_TYPE_WARP : D3D_DRIVER_TYPE_HARDWARE,
        nullptr, 0, nullptr, 0, D3D11_SDK_VERSION, &device, nullptr, &context)) ||
        device->GetFeatureLevel() < D3D_FEATURE_LEVEL_11_0) return 1;
    if (!Point_Across_Pan() || !Run(*device.Get(), *context.Get())) return 1;
    std::printf("PASS %s: RGB565/Z 65x39, opaque/keyed snapshots, clipped self-copy, replay and escaped writes.\n", argv[1]);
    return 0;
}
