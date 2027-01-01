// SPDX-License-Identifier: GPL-3.0-or-later
// check_surface_write.ps1 -Fixture menu_scene_check. No game or visible window.
#define INCLUDE_COM
#include "../game_display.cpp"
#include "../dx11_frame_renderer.h"
#include "always.h"
#include "geometry.h"
#include "globals.h"
#include "_map.h"
#include "_tooltip.h"
#include "cctooltip.h"
#include "goptions.h"
#include "gscreen.h"
#include "tactical.h"
#include "_rect.h"
#include "game/gpu_sprite_test.h"
#include "game/menu_blit.h"
#include "game/battle_view.h"
#include "game/ecs/view_transition.h"
#include "game/battlefield_camera.h"

extern Rect* DAT_00B0FC58;

namespace {
using namespace YR::Display;
using Microsoft::WRL::ComPtr;
#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expr); return false; } } while (false)

constexpr int Width = 65, Height = 39;
constexpr unsigned short Ground = 0x3165, Ink = 0xff80, Depth = 0x4321;
const Rect Area(0, 0, Width, Height);
using Pixels = std::array<unsigned short, Width * Height>;

bool Check_GPU(ID3D11Device& device, ID3D11DeviceContext& context, const Pixels& expected, int depthHeight = Height)
{
    Dx11SpriteRaster raster;
    SpriteLockScope inspect(VisibleSurface);
    const auto* pixels = VisibleSurface->Lock();
    CHECK(pixels);
    const SpriteRasterInput input{Width, Height, {}, {}, published.commands, published.rows,
        published.bytes, published.tables, {}, {pixels, std::size_t(VisibleSurface->Stride()),
        published.depth, published.alpha}};
    auto* view = raster.Render(device, context, input);
    CHECK(VisibleSurface->Unlock() && view);
    ComPtr<ID3D11Resource> resource;
    view->GetResource(&resource);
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
        const unsigned z = i < unsigned(depthHeight * Width) ? Depth : 0xffffu;
        const unsigned packed = (z << 16) | expected[i];
        if (actual[i] == packed) continue;
        std::fprintf(stderr, "RGB565/Z (%u,%u) got %08x expected %08x\n", i % Width, i / Width, actual[i], packed);
        ok = false;
        break;
    }
    context.Unmap(staging.Get(), 0);
    return ok;
}

bool Check_CPU(const Pixels& expected)
{
    const auto* pixels = VisibleSurface->Lock();
    CHECK(pixels);
    const bool ok = !std::memcmp(pixels, expected.data(), sizeof(expected));
    return VisibleSurface->Unlock() && ok;
}

bool Publish_World(ID3D11Device& device, ID3D11DeviceContext& context, Pixels& expected)
{
    Clear_Batch();
    CHECK(CompositeSurface->Fill(Ground));
    batch.frameActive = true;
    CHECK(Try_Queue_Fill(*CompositeSurface, Area, Ink));
    {
        SpriteCopyScope copy(VisibleSurface, Area, CompositeSurface, Area);
        CHECK(copy.Copy_Visible_Base());
        copy.Commit();
    }
    batch.frameActive = false;
    expected.fill(Ink);
    CHECK(published.commands.size() == 1 && published.alpha.empty());
    return Check_GPU(device, context, expected);
}

// Exercise the real tactical blit, including the decision to replace the
// command strip. A tooltip can be visible without drawing into the strip.
bool Check_Command_Strip(ID3D11Device& device, ID3D11DeviceContext& context)
{
    struct Tip : CCToolTip {
        ToolTip item;
        Tip() : CCToolTip(nullptr) { CurrentToolTipInfo = {}; }
        void Show(bool show) { CurrentToolTip = show ? &item : nullptr; }
    } tip;
    constexpr int top = Height - 8;
    Rect strip(0, top, Width, Height - top);
    const Rect map(0, 0, Width, top);
    DSurface composite(Width, Height), visible(Width, Height);
    ZBuffer z(map);
    ABuffer alpha(map);
    CHECK(z.Fill(Depth) && alpha.Fill(127) && composite.Fill(Ground) && visible.Fill(0));
    CompositeSurface = &composite;
    VisibleSurface = &visible;
    DepthBuffer = &z;
    AlphaBuffer = &alpha;
    TacticalActive = true;
    ToolTips = &tip;
    DAT_00B0FC58 = &strip;
    Map.ScreenX = Map.ScreenY = 0;
    Options.IsSidebarOnRight = true;
    const unsigned char raw[]{1, 1, 1, 1};
    unsigned short colors[256]{0, Ink};
    const auto paint = [&](bool bar, bool showing, unsigned short tile) {
        Clear_Batch();
        batch.frameActive = true;
        Map.unknown_byte_5546 = bar;
        tip.Show(showing);
        CHECK(Try_Queue_Fill(composite, {2, 3, 1, 1}, tile));
        // The upper rows will be replaced by the next map. Preserve only
        // the bottom two, even after device loss and a software pixel read.
        if (bar) CHECK(Try_Queue_Fill(composite, {1, top - 2, 2, 4}, Ink));
        if (bar) CHECK(Queue_Scene_Art(composite, {{4, top + 2, 4, 1}, raw, colors, 4, 0, 0,
            SceneRasterMode::IndexedSprite, 0}));
        const auto stamp = battleCapture.Begin();
        CHECK(battleCapture.Complete(stamp, &composite) && battleCapture.Waiting());
        Update_Visible_Surface(false, &composite);
        CHECK(battleCapture.Visible(&visible) && !battleCapture.Waiting());
        batch.frameActive = false;
        CHECK(published.worldCopy == (bar ? Area : map));
        return true;
    };
    CHECK(paint(true, false, 0xf800));
    CHECK(paint(false, false, 0x07e0) && published.bar);
    {
        const auto saved = TacticalRect;
        const bool active = GameActive, scenario = ScenarioActive;
        auto tactical = std::make_unique<Tactical>();
        TacticalRect = map;
        GameActive = ScenarioActive = true;
        visible.Set_As_Window_Surface();
        Map.ScreenX = -3;
        Map.ScreenY = 2;
        CHECK(paint(false, false, 0xf81f) && published.bar && !published.commands.empty());
        CHECK(Frame_Layout().shake.x == -3 && Frame_Layout().shake.y == 2);
        CHECK(!battlePresentation.source.cx && Frame_Layout().logicalWorld.bottom == top);
        Map.ScreenX = Map.ScreenY = 0;
        GameActive = active;
        ScenarioActive = scenario;
        TacticalRect = saved;
    }
    CHECK(paint(false, true, 0x001f) && published.bar);
    CHECK(!Frame_Layout().shake.x && !Frame_Layout().shake.y);
    Pixels expected;
    expected.fill(Ground);
    expected[3 * Width + 2] = 0x001f;
    std::fill_n(expected.begin() + (top + 2) * Width + 4, 4, Ink);
    for (int y = top; y < top + 2; ++y) std::fill_n(expected.begin() + y * Width + 1, 2, Ink);
    published.Prepare_Bar(false);
    CHECK(Check_GPU(device, context, expected, top));
    CHECK(paint(false, false, 0x0123) && published.bar);
    CHECK(visible.Get_Pixel({4, top + 2}) == Ink && visible.Get_Pixel({2, 3}) == 0x0123);
    CHECK(visible.Get_Pixel({1, top}) == Ink && visible.Get_Pixel({1, top - 1}) == Ground);
    // A genuinely redrawn strip must still replace the retained art.
    colors[1] = 0x07e0;
    CHECK(paint(true, true, 0x1234));
    CHECK(paint(false, false, 0x4321) && published.bar);
    CHECK(visible.Get_Pixel({4, top + 2}) == colors[1]);

    // A replay seek can land on the same viewer and both the same surfaces.
    // A partial update still must not grant input to the new map.
    namespace Replay = YR::Spawn::Replay;
    YR::ECS::ViewTransition view;
    const auto prior = Session.MultiplayerObserver;
    Replay::playback = Replay::Playback::Offline;
    Replay::spectator = Replay::revealMap = true;
    {
        Replay::RenderScope replay(Session.MultiplayerObserver);
        CHECK(CurrentBattleView().observer && CurrentBattleView().fullMap);
        CHECK(!view.Observe(CurrentBattleView(), -1, false));
        CHECK(battleCapture.InputReady());
        YR::ECS::RetireWorldViews();
        const auto seek = YR::ECS::WorldLifetime();
        CHECK(view.Observe(CurrentBattleView(), -1, false) && YR::ECS::WorldLifetime() == seek);
        Invalidate_Battlefield_View();
        CHECK(!battleCapture.InputReady() && radarViewDirty);
        CHECK(battleCapture.Complete(battleCapture.Begin(), &composite));
        Rect patch(0, 0, 2, 2);
        Update_Visible_Surface(false, &composite, &patch);
        CHECK(!battleCapture.InputReady() && !battleCapture.Visible(&visible));
        Update_Visible_Surface(false, &composite);
        CHECK(battleCapture.InputReady() && battleCapture.Visible(&visible));
        CHECK(!view.Observe(CurrentBattleView(), -1, false));
        CHECK(battleCapture.Complete(battleCapture.Begin(), &composite) && battleCapture.InputReady());
        Update_Visible_Surface(false, &composite);
    }
    Replay::playback = Replay::Playback::Inactive;
    Replay::spectator = Replay::revealMap = false;
    CHECK(Session.MultiplayerObserver == prior && !CurrentBattleView().fullMap);
    CHECK(view.Observe(CurrentBattleView(), -1, false) && !battleCapture.InputReady());
    CHECK(paint(true, false, Ground) && battleCapture.InputReady());
    std::puts("PASS replay scope, seek on reused surfaces, partial and complete copy, input and exit.");
    tip.Show(false);
    Clear_Batch();
    TacticalActive = false;
    ToolTips = nullptr;
    DAT_00B0FC58 = nullptr;
    VisibleSurface = CompositeSurface = nullptr;
    DepthBuffer = nullptr;
    AlphaBuffer = nullptr;
    return true;
}

bool Check_Exit(ID3D11Device& device, ID3D11DeviceContext& context)
{
    DSurface page(Width, Height), crop(Width - 1, Height);
    HiddenSurface = &page;
    // The new shell matches the uncomposited base except for one corner.
    CHECK(page.Fill(Ground) && page.Put_Pixel({0, 0}, 0) && crop.Fill(0));
    Pixels expected;
    CHECK(Publish_World(device, context, expected));
    CHECK(battleCapture.Complete(battleCapture.Begin(), CompositeSurface));
    battleCapture.Copied(CompositeSurface, VisibleSurface);
    display.window = MainWindow;
    HWND window = std::exchange(MainWindow, nullptr);
    Update_Visible_Surface(false, HiddenSurface);
    MainWindow = window;
    CHECK(battleCapture.Visible(VisibleSurface) && published.commands.size() == 1 && Check_GPU(device, context, expected));
    Update_Visible_Surface(false, HiddenSurface);
    CHECK(!battleCapture.OwnsPrimary() && battleCapture.Preview(CompositeSurface));
    display.window = nullptr;
    expected.fill(Ground);
    expected.front() = 0;
    // Replay allocates the implicit alpha plane. A full replacement must
    // leave it implicit, even when most raw destination pixels compare equal.
    CHECK(Check_CPU(expected) && published.commands.empty() && published.alpha.empty());
    CHECK(!VisibleSurface->Is_Locked() && !page.Is_Locked());

    // A partial overwrite retains the old right edge, including the overlay.
    CHECK(Publish_World(device, context, expected));
    HiddenSurface = &crop;
    Update_Visible_Surface(false, HiddenSurface);
    for (int y = 0; y < Height; ++y) std::fill_n(expected.data() + y * Width, Width - 1, 0);
    CHECK(Check_CPU(expected) && published.commands.empty());
    HiddenSurface = nullptr;
    return true;
}

bool Check_Pause(ID3D11Device& device, ID3D11DeviceContext& context)
{
    DSurface menu(Width, Height);
    AlternateSurface = &menu;
    CHECK(menu.Fill(0) && menu.Put_Pixel({Width - 1, Height - 1}, Ground));
    // A pointer obtained before entering the dialog must see the writes
    // immediately, even if the caller keeps it beyond Unlock.
    auto* escaped = static_cast<unsigned short*>(VisibleSurface->Lock());
    CHECK(escaped && VisibleSurface->Unlock());
    Pixels expected;
    CHECK(Publish_World(device, context, expected));
    display.window = MainWindow;
    CHECK(battleCapture.Complete(battleCapture.Begin(), CompositeSurface));
    battleCapture.Copied(CompositeSurface, VisibleSurface);
    CHECK(menu.Lock() && !Try_Replace_Menu_Backdrop(*VisibleSurface, menu, Area) && menu.Unlock());
    CHECK(battleCapture.Visible(VisibleSurface));
    CHECK(published.commands.size() == 1 && Check_GPU(device, context, expected));
    for (const Rect area : {Area, Rect(-1, -2, Width + 3, Height + 4)}) {
        const auto damage = Copy_Menu_Frame(*VisibleSurface, menu, false, area, area);
        CHECK(!battleCapture.OwnsPrimary() && battleCapture.Preview(CompositeSurface));
        expected.fill(0);
        expected.back() = Ground;
        CHECK(!pauseBase.menu && !pauseBase.remaining.Is_Valid());
        CHECK(damage.edges == UINT64_MAX && !std::memcmp(escaped, expected.data(), sizeof(expected)));
        CHECK(published.commands.empty() && published.alpha.empty() && Check_CPU(expected));
        CHECK(!menu.Is_Locked() && !VisibleSurface->Is_Locked());
        // Cancel and resume. Neither the menu nor a stale color mapping
        // may reappear when the next world frame is published.
        CHECK(Publish_World(device, context, expected));
        CHECK(battleCapture.Complete(battleCapture.Begin(), CompositeSurface));
        battleCapture.Copied(CompositeSurface, VisibleSurface);
    }
    display.window = nullptr;

    // A real partial paint must retain the battlefield everywhere else.
    const Rect part(6, 3, 13, 7);
    Copy_Menu_Frame(*VisibleSurface, menu, false, part, part);
    for (int y = part.Y; y < part.Y + part.Height; ++y)
        std::fill_n(expected.data() + y * Width + part.X, part.Width, 0);
    CHECK(Check_CPU(expected) && published.commands.empty());
    CHECK(Publish_World(device, context, expected));
    CHECK(Check_CPU(expected) && published.commands.empty());
    escaped[0] = 0xdead;
    CHECK(VisibleSurface->Get_Pixel({0, 0}) == 0xdead);
    AlternateSurface = nullptr;
    return true;
}

enum class Resume { Full, BottomBand, SidebarOnly, Edit, Borrowed, PartialMenu, Destroy, Timeout, Blit };

bool Check_Resume(ID3D11Device& device, ID3D11DeviceContext& context, Resume mode)
{
    constexpr int panel = 13, world = Width - panel;
    constexpr unsigned short control = 0x07e0, highlight = 0x001f;
    DSurface visible(Width, Height), menu(Width, Height), sidebar(panel, Height);
    VisibleSurface = &visible;
    AlternateSurface = &menu;
    SidebarSurface = &sidebar;
    visible.Set_As_Window_Surface();
    CHECK(sidebar.Fill(control) && sidebar.Put_Pixel({panel - 1, Height - 1}, highlight));
    Pixels expected;
    const auto cycle = [&](bool left, int rows, unsigned short page, bool again) {
        const int x = left ? panel : 0, side = left ? 0 : world;
        const Rect strip(side, 0, panel, Height);
        CHECK(menu.Fill(page) && menu.Put_Pixel({x, Height - 1}, highlight));
        CHECK(Publish_World(device, context, expected) && !pixelBorrows.Exposed(&visible));
        if (mode == Resume::PartialMenu) {
            // An initial child paint still needs the scene outside its bounds.
            const Rect part(6, 3, 13, 7);
            Copy_Menu_Frame(visible, menu, false, part, part);
            CHECK(!pauseBase.menu && !pauseBase.remaining.Is_Valid());
            for (int y = part.Y; y < part.Y + part.Height; ++y)
                std::fill_n(expected.data() + y * Width + part.X, part.Width, page);
            return Check_CPU(expected);
        }
        auto damage = FrameDamage::Full();
        CHECK(Try_Replace_Menu_Backdrop(visible, menu, Area, &damage));
        CHECK(pauseBase.menu && pauseBase.spare && !pauseBase.remaining.Is_Valid());
        CHECK(published.commands.empty() && !visible.Is_Locked() && !menu.Is_Locked());
        if (mode == Resume::BottomBand) {
            const auto* saved = pauseBase.spare.get();
            Release_Presentation_Resources(display);
            Release_Presentation_Resources(display);
            CHECK(pauseBase.menu && pauseBase.owner == &visible && pauseBase.spare.get() == saved);
        }
        if (mode == Resume::Destroy) return true;

        expected.fill(page);
        expected[(Height - 1) * Width + x] = highlight;
        const void* alias = nullptr;
        if (mode == Resume::Borrowed) {
            alias = visible.Lock();
            CHECK(alias && !std::memcmp(alias, expected.data(), sizeof(expected)) && visible.Unlock());
        }
        batch.frameActive = true;
        {
            const SpriteLockScope lock(&visible, &sidebar);
            copyingSidebarHud = true;
            const bool copied = Copy_Visible_Rows(&visible, strip, &sidebar, sidebar.Get_Rect());
            copyingSidebarHud = false;
            CHECK(copied);
        }
        if (!alias) {
            CHECK(!pauseBase.menu && pauseBase.remaining == Rect(x, 0, world, Height));
        }
        if (rows) {
            const SpriteLockScope lock(&visible, CompositeSurface);
            CHECK(Copy_Visible_Rows(&visible, Rect(x, 0, world, rows), CompositeSurface,
                Rect(0, 0, world, rows), true));
            if (!alias && rows < Height) {
                CHECK(pauseBase.remaining == Rect(x, rows, world, Height - rows));
            } else CHECK(!pauseBase.remaining.Is_Valid());
        }
        batch.frameActive = false;

        // Compare the whole odd-pitch frame, including both sides of each seam.
        for (int y = 0; y < Height; ++y) {
            auto* line = expected.data() + y * Width;
            std::fill_n(line + side, panel, control);
            if (y < rows) std::fill_n(line + x, world, Ground);
        }
        expected[(Height - 1) * Width + side + panel - 1] = highlight;
        if (mode == Resume::Timeout) {
            // An unsignalled wait must not expose either incomplete buffer.
            const auto blocked = CreateEventW(nullptr, TRUE, FALSE, nullptr);
            CHECK(blocked);
            const auto previous = DAT_00B78168;
            DAT_00B78168 = blocked;
            const Rect edit(x + 2, rows + 1, 1, 1), sample(0, 0, 1, 1);
            bool copied;
            {
                SpriteCopyScope outer(&visible, edit, &sidebar, sample);
                copied = visible.Blit_From(edit, sidebar, sample);
            }
            const auto* denied = visible.Lock();
            DAT_00B78168 = previous;
            CloseHandle(blocked);
            CHECK(!copied);
            CHECK(!denied && !visible.Is_Locked() && pauseBase.remaining.Is_Valid());
        }
        if (mode == Resume::Blit) {
            const Rect edit(x + 2, rows + 1, 1, 1);
            CHECK(visible.Blit_From(edit, sidebar, Rect(0, 0, 1, 1)));
            expected[(rows + 1) * Width + x + 2] = control;
        }
        if (mode == Resume::Edit) {
            // A bounded write inside the saved strip must survive a later raw read.
            CHECK(visible.Put_Pixel({x + 1, rows}, Ink));
            expected[rows * Width + x + 1] = Ink;
        }
        if (again) {
            // Inspect the completed first frame without leaking a pointer.
            const SpriteLockScope inspect(&visible);
            return Check_CPU(expected);
        }
        const auto* pixels = visible.Lock();
        CHECK(pixels && (!alias || pixels == alias));
        CHECK(!std::memcmp(pixels, expected.data(), sizeof(expected)) && visible.Unlock());
        CHECK(!pauseBase.remaining.Is_Valid() && pixelBorrows.Exposed(&visible));
        return true;
    };
    if (mode == Resume::Full) CHECK(cycle(false, Height, 0xf800, true));
    const bool left = mode == Resume::Full || mode == Resume::SidebarOnly;
    const int rows = mode == Resume::SidebarOnly ? 0 : mode == Resume::Full ? Height : Height - 4;
    CHECK(cycle(left, rows, 0x780f, false));
    Clear_Batch();
    SidebarSurface = nullptr;
    AlternateSurface = VisibleSurface = nullptr;
    return true;
}

bool Check_Pause_Refresh(ID3D11Device& device, ID3D11DeviceContext& context)
{
    DSurface menu(Width, Height);
    AlternateSurface = &menu;
    Pixels expected;
    CHECK(menu.Fill(0xf800) && Publish_World(device, context, expected));
    CHECK(!pixelBorrows.Exposed(VisibleSurface));
    Dx11FrameRenderer renderer;
    CHECK(SUCCEEDED(renderer.Initialize(device)));
    ComPtr<ID3D11Texture2D> output, staging;
    ComPtr<ID3D11RenderTargetView> view;
    D3D11_TEXTURE2D_DESC desc{};
    desc.Width = Width;
    desc.Height = Height;
    desc.ArraySize = desc.MipLevels = desc.SampleDesc.Count = 1;
    desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    desc.BindFlags = D3D11_BIND_RENDER_TARGET;
    CHECK(SUCCEEDED(device.CreateTexture2D(&desc, nullptr, &output)));
    CHECK(SUCCEEDED(device.CreateRenderTargetView(output.Get(), nullptr, &view)));
    desc.BindFlags = 0;
    desc.Usage = D3D11_USAGE_STAGING;
    desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    CHECK(SUCCEEDED(device.CreateTexture2D(&desc, nullptr, &staging)));
    auto& visible = *static_cast<DSurface*>(VisibleSurface);
    const auto redraw = [&](const Rect& rect, FrameDamage pending, unsigned pixels) {
        Copy_Menu_Frame(visible, menu, false, rect, rect);
        const auto damage = baseDirty.Take();
        const SpriteLockScope inspect(&visible);
        const auto* raw = visible.Lock();
        CHECK(raw && !std::memcmp(raw, expected.data(), sizeof(expected)));
        unsigned uploaded{};
        const Rect unchanged(0, 0, 0, 0);
        CHECK(renderer.Upload(device, context, {raw, Width, Height, std::size_t(visible.Stride())},
            damage, &uploaded) == S_OK && visible.Unlock_Region(&unchanged));
        CHECK(uploaded == pixels && damage.edges == pending.edges && damage.second == pending.second);
        CHECK(renderer.Draw(context, *view.Get(), Width, Height));
        context.CopyResource(staging.Get(), output.Get());
        D3D11_MAPPED_SUBRESOURCE mapped{};
        CHECK(SUCCEEDED(context.Map(staging.Get(), 0, D3D11_MAP_READ, 0, &mapped)));
        bool matches = true;
        for (int y = 0; y < Height; ++y) {
            const auto* row = reinterpret_cast<const unsigned*>(
                static_cast<const unsigned char*>(mapped.pData) + y * mapped.RowPitch);
            for (int x = 0; x < Width; ++x)
                matches &= row[x] == (expected[y * Width + x] == 0xf800 ? 0xffff0000u : 0xff00ff00u);
        }
        context.Unmap(staging.Get(), 0);
        return matches;
    };
    expected.fill(0xf800);
    baseDirty.Take();
    CHECK(redraw(Area, FrameDamage::Full(), Width * Height));
    CHECK(redraw(Area, FrameDamage::Unchanged_Copy(), 0));
    CHECK(redraw({-1, -2, Width + 3, Height + 4}, FrameDamage::Unchanged_Copy(), 0));
    CHECK(menu.Put_Pixel({Width - 1, Height - 1}, 0x07e0));
    expected.back() = 0x07e0;
    CHECK(redraw(Area, FrameDamage::Region({Width - 1, Height - 1, Width, Height}), 1));
    // Prior damage must survive an unchanged re-paint.
    Request_Game_Present({3, 4, 9, 6});
    CHECK(redraw(Area, FrameDamage::Region({3, 4, 9, 6}), 12));
    CHECK(menu.Lock() && redraw(Area, FrameDamage::Full(), Width * Height) && menu.Unlock());
    // Both CPU buffers can agree after an unannounced write, while the GPU
    // still contains the old pixel. An escaped primary needs the full upload.
    auto* alias = static_cast<unsigned short*>(visible.Lock());
    CHECK(alias && visible.Unlock());
    baseDirty.Take();
    alias[0] = expected.front() = 0x07e0;
    CHECK(menu.Put_Pixel({0, 0}, 0x07e0) && redraw(Area, FrameDamage::Full(), Width * Height));
    AlternateSurface = nullptr;
    return true;
}

bool Check_Battle_Presentation()
{
    CHECK(!display.window && !battleFrameOpen);
    display.window = MainWindow;
    for (int i = 0; i < 4; ++i) {
        BattlePresentScope frame(true);
        // Both a timer firing during input and no timer at all must leave
        // exactly one pending frame for the post-render call.
        if (i % 2) {
            Request_Cursor_Present();
            CHECK(Handle_Game_Present_Timer(MainWindow, presentTimer) && framePending.load());
        }
        Request_Game_Present({1, 2, 3, 4});
        CHECK(framePending.load());
        {
            BattlePresentScope nested(true);
            nested.Present();
            CHECK(framePending.load());
        }
        frame.Present();
        CHECK(!allowBattleBorrowRetry && !framePending.load());
        CHECK(Handle_Game_Present_Timer(MainWindow, presentTimer) && !framePending.load());
    }
    {
        BattlePresentScope frame(true);
        display.modal = MainWindow;
        Request_Cursor_Present();
        CHECK(Handle_Game_Present_Timer(MainWindow, presentTimer) && !framePending.load());
        display.modal = nullptr;
        Request_Cursor_Present(); // Interrupted before Render.
    }
    CHECK(!battleFrameOpen && framePending.load());
    {
        BattlePresentScope disabled(false);
        disabled.Present();
        CHECK(framePending.load());
        CHECK(Handle_Game_Present_Timer(MainWindow, presentTimer) && !framePending.load());
    }
    display.window = nullptr;
    baseDirty.Reset();
    return true;
}

bool Run(ID3D11Device& device, ID3D11DeviceContext& context)
{
    CHECK(Check_Battle_Presentation());
    CHECK(Check_Command_Strip(device, context));
    DSurface world(Width, Height), visible(Width, Height);
    ZBuffer depth(Area);
    ABuffer alpha(Area);
    CHECK(depth.Fill(Depth) && alpha.Fill(127));
    DepthBuffer = &depth;
    AlphaBuffer = &alpha;
    CompositeSurface = &world;
    for (auto mode : {Resume::Full, Resume::BottomBand, Resume::SidebarOnly, Resume::Edit,
            Resume::Borrowed, Resume::PartialMenu, Resume::Destroy, Resume::Timeout, Resume::Blit}) {
        CHECK(Check_Resume(device, context, mode));
        CHECK(!pauseBase.menu && !pauseBase.spare && !pauseBase.remaining.Is_Valid());
    }
    VisibleSurface = &visible;
    visible.Set_As_Window_Surface();
    Options.IsSidebarOnRight = true;
    const bool ok = Check_Pause_Refresh(device, context) && Check_Exit(device, context) && Check_Pause(device, context);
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
    const bool warp = !std::strcmp(argv[1], "warp");
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> context;
    if (FAILED(D3D11CreateDevice(nullptr, warp ? D3D_DRIVER_TYPE_WARP : D3D_DRIVER_TYPE_HARDWARE,
        nullptr, 0, nullptr, 0, D3D11_SDK_VERSION, &device, nullptr, &context)) ||
        device->GetFeatureLevel() < D3D_FEATURE_LEVEL_11_0) return 1;
    MainWindow = CreateWindowExW(0, L"STATIC", L"", WS_POPUP, 0, 0, Width, Height, nullptr, nullptr, nullptr, nullptr);
    if (!MainWindow) return 1;
    const bool ok = Run(*device.Get(), *context.Get());
    DestroyWindow(MainWindow);
    MainWindow = nullptr;
    if (!ok) return 1;
    std::printf("PASS %s: battle presentation, command bar under tooltips, exit and pause, full and partial copies, cancel, resume and CPU replay, RGB565/Z.\n", argv[1]);
    return 0;
}
