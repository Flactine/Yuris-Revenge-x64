// SPDX-License-Identifier: GPL-3.0-or-later
// check_fullscreen_movie.ps1 links the game objects, without starting the game.
#define INCLUDE_COM
#include "../game_display.cpp"
#include "bink/bridge.h"
#include "always.h"
#include "geometry.h"
#include "_keyboar.h"
#include "_map.h"
#include "_surface.h"
#include "_xmouse.h"
#include "cd.h"
#include "bitfont.h"
#include "bsurface.h"
#include "dsurface.h"
#include "globals.h"
#include "goptions.h"
#include "gscreen.h"
#include "ini.h"
#include "keyboard.h"
#include "mixfile.h"
#include "movies.h"
#include "ownrdraw.h"
extern OwnerDraw::Tooltip ODTooltip;
#include "pk.h"
#include "ramfile.h"
#include "subtitle.h"
#include "vector.h"
#include "vqa.h"
#include "vqafile.h"
#include "vqoption.h"
#include "wwmous.h"
#include "game/gpu_hud_shape.h"

extern "C" {
#include <libavutil/cpu.h>
}
#include <vector>
#include <optional>
#include <source_location>
#include <string>

extern const char Keys[];
LRESULT CALLBACK Windows_Procedure(HWND, UINT, WPARAM, LPARAM);
void __fastcall Darken_Surface(Surface*, bool);
extern int VideoModeWidth, VideoModeHeight;
extern Rect* DAT_00B0FC58;
extern bool DAT_00B0FBE0;
void Load_Interface_Shapes();
void Load_Interface_Palettes();
void __fastcall Layout_Interface_Art(int, int);
void Free_Interface_Art();

namespace {
using namespace YR::Display;
using Microsoft::WRL::ComPtr;
constexpr SIZE Logical{864, 624};
constexpr unsigned short Base = 0x39e7;
constexpr unsigned short Caption = 0x07e0;

void Check(bool ok, const char* what)
{
    if (ok) return;
    std::fprintf(stderr, "FAIL %s (%s)\n", what, LegacyBink::BinkGetError());
    std::exit(1);
}

unsigned Bgra(unsigned color)
{
    const auto r = color >> 11, g = (color >> 5) & 63, b = color & 31;
    return 0xff000000u | ((r << 3 | r >> 2) << 16) | ((g << 2 | g >> 4) << 8) | (b << 3 | b >> 2);
}

// Capture the real swap-chain target inside the frame callback, before flip-discard.
// swscale is called only here, after checking the player left the RGB565 base alone.
template<class Expected>
void Compare_Pixels(SIZE client, unsigned short backdrop, bool checkBase, Expected expectedPixel)
{
    ID3D11Device* device;
    ID3D11DeviceContext* context;
    Check(display.presenter.Get_Device(device, context), "get device");
    ComPtr<ID3D11Texture2D> staging;
    const auto logical = Present_Game_Frame(&display, MainWindow, client, [&](const auto& consume) {
        return Read_Window_Frame([&](const WindowPresentation::FrameView& frame) {
            for (int y = 0; checkBase && y < frame.height; ++y) {
                const auto* row = frame.pixels + y * (frame.pitch / 2);
                for (int x = 0; x < frame.width; ++x) Check(row[x] == backdrop, "CPU backdrop changed");
            }
            consume(frame);
            ComPtr<ID3D11RenderTargetView> view;
            context->OMGetRenderTargets(1, &view, nullptr);
            Check(view != nullptr, "render target");
            ComPtr<ID3D11Resource> resource;
            view->GetResource(&resource);
            ComPtr<ID3D11Texture2D> target;
            Check(SUCCEEDED(resource.As(&target)), "back buffer");
            D3D11_TEXTURE2D_DESC desc{};
            target->GetDesc(&desc);
            Check(desc.Width == client.cx && desc.Height == client.cy &&
                desc.Format == DXGI_FORMAT_B8G8R8A8_UNORM, "back buffer dimensions");
            desc.BindFlags = desc.MiscFlags = 0;
            desc.Usage = D3D11_USAGE_STAGING;
            desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
            Check(SUCCEEDED(device->CreateTexture2D(&desc, nullptr, &staging)), "staging");
            context->CopyResource(staging.Get(), target.Get());
        });
    });
    Check(logical.cx == VisibleSurface->Get_Width() && logical.cy == VisibleSurface->Get_Height(), "present movie");
    const auto viewport = WindowPresentation::Fit_Viewport(client, logical);
    D3D11_MAPPED_SUBRESOURCE mapped{};
    Check(SUCCEEDED(context->Map(staging.Get(), 0, D3D11_MAP_READ, 0, &mapped)), "readback");
    for (LONG y = 0; y < client.cy; ++y) {
        const auto* row = reinterpret_cast<const unsigned*>(static_cast<const unsigned char*>(mapped.pData)
            + y * mapped.RowPitch);
        for (LONG x = 0; x < client.cx; ++x) {
            const auto point = WindowPresentation::Map_Viewport_Point(viewport, logical, {x, y});
            const unsigned expected = point.inside ? expectedPixel(point.logical) : 0;
            if (row[x] != Bgra(expected)) {
                std::fprintf(stderr, "%ldx%ld at (%ld,%ld) got %08X expected %08X\n",
                    client.cx, client.cy, x, y, row[x], Bgra(expected));
                std::exit(1);
            }
        }
    }
    context->Unmap(staging.Get(), 0);
}

void Compare(BinkHandle& player, SIZE client, unsigned short backdrop, bool software = false)
{
    int pitch = 0;
    const unsigned char* rgb = nullptr;
    Compare_Pixels(client, backdrop, !software, [&](POINT p) {
            if (!rgb) {
                rgb = LegacyBink::Frame_Pixels(player.Bink, LegacyBink::rgb565, pitch);
                Check(rgb != nullptr, "software reference");
            }
            const auto sx = p.x - player.DestRect.X, sy = p.y - player.DestRect.Y;
            unsigned expected = backdrop;
            if (sx >= 0 && sy >= 0 && sx < player.Bink->Width && sy < player.Bink->Height) {
                expected = reinterpret_cast<const unsigned short*>(rgb + sy * pitch)[sx];
                if (const auto* subs = player.Subtitles; subs && subs->SubSurface && !subs->Callback) {
                    const auto& area = subs->CaptionRect;
                    const int u = sx - (player.DestRect.Width - subs->SubSurface->Get_Width()) / 2;
                    const int v = sy - (player.DestRect.Height - subs->SubSurface->Get_Height());
                    if (u >= area.X && u < area.X + area.Width && v >= area.Y && v < area.Y + area.Height) {
                        if (const auto ink = subs->SubSurface->Get_Pixel({u, v})) expected = ink;
                    }
                }
            }
            return expected;
    });
    Check(display.fullscreen.active == !software && (software || display.fullscreen.traced), "fullscreen state");
}

#include "vqa_movie_check.inl"

BinkHandle* playing;
bool seen;

void CALLBACK Inspect(HWND window, UINT, UINT_PTR timer, DWORD)
{
    if (!playing->Bink->LastFrameNum) return;
    KillTimer(window, timer);
    seen = true;
    Check(display.fullscreen.active && display.fullscreen.owner == playing->Bink, "blocking player selected");
    Compare(*playing, {1365, 769}, Base);
    playing->Pause(true);
    playing->Redraw();
    Compare(*playing, {517, 481}, Base);
    Check(VisibleSurface->Fill(0x634d), "change backdrop");
    Compare(*playing, Logical, 0x634d);
    playing->Pause(false);
    Check(Keyboard->Put(KN_ESC | KN_RLSE_BIT), "queue skip");
}

void Run(const char* name)
{
    Check(VisibleSurface->Fill(Base), "clear base");
    BinkHandle player(name);
    Check(player.Bink && player.Bink->Width == 800 && player.Bink->Height == 600, name);
    Check(player.DrawSurface == VisibleSurface && player.DestRect.X == 32 && player.DestRect.Y == 12,
        "logical centering");
    player.FUN_00432BD0(31);
    playing = &player;
    seen = false;
    Check(SetTimer(MainWindow, 1, 20, Inspect) != 0, "timer");
    player.FUN_00432C70();
    KillTimer(MainWindow, 1);
    playing = nullptr;
    Check(seen && !display.fullscreen.owner && !display.fullscreen.active && !player.FUN_00432C50(),
        "skip releases layer");

    // Exercise the same seek and redraw paths used when the player regains focus.
    Register_Fullscreen_Movie(player.Bink);
    player.Redraw();
    Check(display.fullscreen.active, "resume");
    player.FUN_00432BD0(5);
    Check(!display.fullscreen.active, "seek invalidates old image");
    player.Pause(false);
    Check(player.Render_Frame(), "decode after seek");
    Compare(player, {801, 601}, 0x634d);
    player.Close();
    Check(!display.fullscreen.owner && !display.fullscreen.active, "close releases owner");
    std::printf("PASS %s: native MIX, blocking playback, skip, pause, seek, resize and RGB565 reference.\n", name);
}

// Exercise the legacy software cursor callbacks without capturing the OS mouse.
struct BackdropMouse final : Mouse {
    void Draw_Mouse(Surface* surface, bool) override
    {
        Check(surface == HiddenSurface && surface->Fill_Rect(Rect(31, 23, 1, 1), Caption), "draw cursor");
    }
    void Erase_Mouse(Surface* surface, bool) override
    {
        Check(surface == HiddenSurface && surface->Fill_Rect(Rect(31, 23, 1, 1), 0), "restore cursor");
    }
    void Set_Cursor(const Point2D&, const ShapeSet*, int) override {}
    bool Is_Hidden() const override { return false; }
    void Hide_Mouse() override {}
    void Show_Mouse() override {}
    bool captured = false;
    void Release_Mouse() override { captured = false; }
    void Capture_Mouse() override { captured = true; }
    bool Is_Captured() const override { return captured; }
    void Conditional_Hide_Mouse(Rect) override {}
    void Conditional_Show_Mouse() override {}
    int Get_Mouse_State() const override { return 0; }
    int Get_Mouse_X() const override { return 31; }
    int Get_Mouse_Y() const override { return 23; }
    Point2D Get_Mouse_Point() const override { return {31, 23}; }
    void Set_Mouse_Point(int, int) override {}
    void Convert_Coordinate(int&, int&) const override {}
};

void Check_Front_End_Copy(Dx11Driver driver)
{
    constexpr SIZE size{800, 600}, scaled{1173, 793};
    auto* previous = static_cast<DSurface*>(VisibleSurface);
    auto primary = std::unique_ptr<DSurface>(DSurface::Create_Memory_Surface(size.cx, size.cy));
    auto hidden = std::unique_ptr<DSurface>(DSurface::Create_Memory_Surface(size.cx, size.cy));
    Check(primary && hidden && !HiddenSurface && !AlternateSurface && !MouseCursor && !IsWindowVisible(MainWindow),
        "front end surfaces");
    const bool sidebarRight = Options.IsSidebarOnRight;
    Options.IsSidebarOnRight = true;
    HiddenSurface = hidden.get();
    VisibleSurface = primary.get();
    primary->Set_As_Window_Surface();
    const auto black = [](POINT) { return 0; };
    Compare_Pixels(size, 0, true, black);
    // Inspect the real publication, then give the same damage to the
    // swap-chain draw. Keep cursor paints coalesced with the base.
    const auto expect = [&](FrameDamage expected, std::source_location at = std::source_location::current()) {
        const auto damage = baseDirty.Take();
        const bool pending = framePending.exchange(false);
        if (!pending || damage.edges != expected.edges || damage.second != expected.second ||
            primary->Is_Locked() || hidden->Is_Locked()) {
            std::fprintf(stderr, "front end line %u pending %d locked %d/%d damage %016llx/%016llx expected %016llx/%016llx\n",
                at.line(),pending,primary->Is_Locked(),hidden->Is_Locked(),damage.edges,damage.second,expected.edges,expected.second);
            Check(false, "front end damage and locks");
        }
        baseDirty.Merge(damage);
    };
    framePending.store(false);
    Update_Visible_Surface(true, HiddenSurface);
    Update_Visible_Surface(false, HiddenSurface);
    expect(FrameDamage::Unchanged_Copy());
    Compare_Pixels(scaled, 0, true, black);
    BackdropMouse mouse;
    MouseCursor = &mouse;
    Update_Visible_Surface(true, HiddenSurface);
    expect(FrameDamage::Unchanged_Copy());
    mouse.Capture_Mouse(); // Fixture flag only. Needs_Cursor_Blit skips uncaptured pointers.
    Update_Visible_Surface(true, HiddenSurface);
    mouse.Release_Mouse();
    MouseCursor = nullptr;
    Check(hidden->Get_Pixel({31, 23}) == 0, "cursor restored on source");
    expect(FrameDamage::Region({31, 23, 32, 24}));
    Compare_Pixels(size, 0, false, [](POINT p) { return p.x == 31 && p.y == 23 ? Caption : 0; });

    BinkHandle player("A01_F00E.BIK");
    Check(player.Bink && player.Bink->Width == size.cx && player.Bink->Height == size.cy, "front end movie");
    player.FUN_00432BD0(31);
    Check(LegacyBink::BinkDoFrame(player.Bink), "decode front end background");
    int pitch{};
    const auto* rgb = LegacyBink::Frame_Pixels(player.Bink, LegacyBink::rgb565, pitch);
    auto* dest = static_cast<unsigned char*>(hidden->Lock());
    Check(rgb && dest && pitch >= size.cx * 2, "front end movie rows");
    for (int y = 0; y < size.cy; ++y) std::memcpy(dest + y * hidden->Stride(), rgb + y * pitch, size.cx * 2);
    Check(hidden->Unlock(), "front end movie unlock");
    const auto pixel = [&](POINT p) { return reinterpret_cast<const unsigned short*>(rgb + p.y * pitch)[p.x]; };
    Update_Visible_Surface(true, HiddenSurface);
    Compare_Pixels(size, 0, false, pixel);

    // Exercise the game's actual WM_PAINT source, including a nested paint
    // while a read-only client holds the primary. No OS input or visible HWND.
    Check(WindowPresentation::GameWindow.Attach(MainWindow, size, Present_Game_Frame, &display,
        Read_Window_Frame, Client_Size_Changed), "attach paint");
    const auto busyPaint = [&] {
        const Rect unchanged(0, 0, 0, 0);
        Check(primary->Lock() != nullptr, "borrow before paint");
        framePending.store(false);
        Windows_Procedure(MainWindow, WM_PAINT, 0, 0);
        Check(primary->Unlock_Region(&unchanged) && framePending.load(), "busy paint requests retry");
    };
    busyPaint();
    expect({});
    Compare_Pixels(scaled, 0, false, pixel);
    // The producer can switch without replacing the window surface. Compare
    // to the current primary, never to the last frame from that producer.
    auto alternate = std::unique_ptr<DSurface>(DSurface::Create_Memory_Surface(size.cx, size.cy));
    Check(alternate && alternate->Blit_From(*hidden), "alternate MIX source");
    AlternateSurface = alternate.get();
    Update_Visible_Surface(false, AlternateSurface);
    expect(FrameDamage::Unchanged_Copy());
    Check(!alternate->Is_Locked(), "release alternate source");
    Compare_Pixels(size, 0, false, pixel);
    const int corner = pixel({799, 599}) ^ 0xffff;
    Check(alternate->Fill_Rect(Rect(799, 599, 1, 1), corner), "alternate corner");
    const auto lastPixel = FrameDamage::Region({799, 599, 800, 600});
    Update_Visible_Surface(false, AlternateSurface);
    busyPaint();
    expect(lastPixel);
    Compare_Pixels(scaled, 0, false, [&](POINT p) { return p.x == 799 && p.y == 599 ? corner : pixel(p); });
    Update_Visible_Surface(false, HiddenSurface);
    expect(lastPixel);
    Compare_Pixels(size, 0, false, pixel);
    Check(alternate->Lock() != nullptr, "hold alternate source");
    Update_Visible_Surface(false, AlternateSurface);
    Check(alternate->Is_Locked() && alternate->Unlock() && !alternate->Is_Locked(), "preserve alternate borrow");
    expect(FrameDamage::Full());
    Compare_Pixels(size, 0, false, [&](POINT p) { return p.x == 799 && p.y == 599 ? corner : pixel(p); });
    Update_Visible_Surface(false, HiddenSurface);
    expect(lastPixel);
    Compare_Pixels(size, 0, false, pixel);
    AlternateSurface = nullptr;
    display.gpuMenu = true;
    Check(Begin_Game_Page(PageType::Startup, size.cx, size.cy), "front end startup");
    gamePage.background.Box(0, 0, size.cx, size.cy, Base);
    Check(Show_Game_Page(), "cover front end");
    busyPaint();
    Compare_Pixels(scaled, 0, false, [](POINT) { return Base; });
    Check(gamePage.visible, "busy paint must not retire a page");
    Update_Visible_Surface(false, HiddenSurface);
    expect(FrameDamage::Unchanged_Copy());
    Compare_Pixels(size, 0, false, pixel);
    Check(!gamePage.visible, "unchanged copy exposes backdrop");
    Close_Game_Page();
    display.gpuMenu = false;

    const auto edit = pixel({71, 53}) ^ 0xffff;
    const auto second = pixel({697, 501}) ^ 0x07e0;
    Check(hidden->Fill_Rect(Rect(71, 53, 1, 1), edit), "first hidden edit");
    Update_Visible_Surface(false, HiddenSurface);
    busyPaint();
    Request_Cursor_Present();
    Check(hidden->Fill_Rect(Rect(697, 501, 1, 1), second), "second hidden edit");
    Update_Visible_Surface(true, HiddenSurface);
    expect(FrameDamage::Region({71, 53, 72, 54}).With(FrameDamage::Region({697, 501, 698, 502})));
    const auto changed = [&](POINT p) {
        return p.x == 71 && p.y == 53 ? edit : p.x == 697 && p.y == 501 ? second : pixel(p);
    };
    Compare_Pixels(scaled, 0, false, changed);
    // Once the consumer ran, an unsuccessful release is still unsafe.
    Check(!Present_Game_Frame(&display, MainWindow, size, [](const auto& consume) {
        Check(Read_Window_Frame(consume), "consume before failed release");
        return false;
    }).cx, "reject failed release");
    busyPaint();
    expect(FrameDamage::Full());
    Compare_Pixels(size, 0, false, changed);
    WindowPresentation::GameWindow.Detach(MainWindow);
    std::puts("PASS WM_PAINT retry: retained MIX, page, sparse edits and failed release.");
    Check(SUCCEEDED(display.presenter.Initialize(MainWindow, driver)), "replace front end device");
    Update_Visible_Surface(false, HiddenSurface);
    expect(FrameDamage::Unchanged_Copy());
    Compare_Pixels(size, 0, false, changed);

    Check(hidden->Fill(0), "clear movie backdrop");
    Update_Visible_Surface(true, HiddenSurface);
    expect(FrameDamage::Black(size.cx, size.cy));
    Compare_Pixels(size, 0, true, black);
    // Darken_Surface actually draws the shell artwork. Resolve its
    // palettes against the same neutral archives as the menu check.
    const int width = VideoModeWidth, height = VideoModeHeight;
    VideoModeWidth = size.cx;
    VideoModeHeight = size.cy;
    AlternateSurface = hidden.get();
    Check(MixFileClass::Offset("MNSCRNL.SHP") && MixFileClass::Offset("SHELL.PAL"), "neutral shell archives");
    Load_Interface_Shapes();
    Load_Interface_Palettes();
    Layout_Interface_Art(size.cx, size.cy);
    DAT_00B0FBE0 = true;
    const auto shell = [&](SIZE client, bool repeat) {
        Darken_Surface(nullptr, true);
        if (repeat) expect(FrameDamage::Unchanged_Copy());
        const auto* art = static_cast<const unsigned short*>(hidden->Lock());
        Check(art != nullptr, "shell artwork");
        Compare_Pixels(client, 0, false, [&](POINT p) { return art[p.y * size.cx + p.x]; });
        Check(hidden->Unlock(), "release shell artwork");
    };
    shell(size, false);
    shell(scaled, true);
    // Start_Scenario blanks the primary, then Select_Game copies HiddenSurface
    // again with the tactical flag set, before Session.Resume. A pending clear
    // must survive this copy even when the command bar is excluded.
    Check(!ScenarioActive && !TacticalActive && !::Frame, "load before tactical activation");
    Rect commandBar(0, size.cy - 32, size.cx - 168, 32);
    auto* previousBar = DAT_00B0FC58;
    DAT_00B0FC58 = &commandBar;
    const auto oldBar = Map.unknown_byte_5546;
    Check(hidden->Fill(0), "blank before resume");
    Update_Visible_Surface(true, HiddenSurface);
    ScenarioActive = TacticalActive = true;
    Map.unknown_byte_5546 = 0;
    Update_Visible_Surface(true, HiddenSurface);
    expect(FrameDamage::Black(size.cx, size.cy));
    Compare_Pixels(size, 0, true, black);
    Map.unknown_byte_5546 = 1;
    Update_Visible_Surface(true, HiddenSurface);
    expect(FrameDamage::Unchanged_Copy());
    Compare_Pixels(scaled, 0, true, black);
    Check(hidden->Fill(Base), "nonblack load screen");
    Update_Visible_Surface(true, HiddenSurface);
    expect(FrameDamage::Region({0, 0, size.cx, size.cy}));
    Compare_Pixels(size, Base, true, [](POINT) { return Base; });
    Map.unknown_byte_5546 = 0;
    const LONG end = size.cy - DAT_00B0FC58->Height;
    Check(hidden->Fill_Rect(Rect(size.cx - 1, end - 1, 1, 2), Caption), "edit across command bar");
    Update_Visible_Surface(true, HiddenSurface);
    expect(FrameDamage::Region({size.cx - 1, end - 1, size.cx, end}));
    Compare_Pixels(scaled, 0, false, [&](POINT p) { return p.x == size.cx - 1 && p.y == end - 1 ? Caption : Base; });
    Check(hidden->Fill(0), "blank only above command bar");
    Update_Visible_Surface(true, HiddenSurface);
    expect(FrameDamage::Region({0, 0, size.cx, end}));
    Compare_Pixels(size, 0, false, [&](POINT p) { return p.y < end ? 0 : Base; });
    ::Frame = 1;
    Update_Visible_Surface(true, HiddenSurface);
    expect(FrameDamage::Full());
    Compare_Pixels(size, 0, false, [&](POINT p) { return p.y < end ? 0 : Base; });
    ::Frame = 0;
    Map.unknown_byte_5546 = oldBar;
    DAT_00B0FC58 = previousBar;
    TacticalActive = ScenarioActive = false;
    std::puts("PASS pre-resume copy: pending clear, repeat, full image and cropped command bar.");
    Free_Interface_Art();
    VideoModeWidth = width;
    VideoModeHeight = height;
    AlternateSurface = nullptr;
    display.pauseRegion.shellBackdrop = false;
    Check(primary->Lock() != nullptr && hidden->Fill(Base), "nested writer");
    Update_Visible_Surface(false, HiddenSurface);
    Check(primary->Is_Locked() && !baseDirty.Take().Has_Update() && primary->Unlock(), "outer lock owns damage");
    Update_Visible_Surface(false, HiddenSurface);
    expect(FrameDamage::Full());
    Compare_Pixels(size, Base, true, [](POINT) { return Base; });
    HiddenSurface = VisibleSurface;
    Update_Visible_Surface(false, HiddenSurface);
    HiddenSurface = hidden.get();
    Compare_Pixels(size, Base, true, [](POINT) { return Base; });
    auto replacement = std::unique_ptr<DSurface>(DSurface::Create_Memory_Surface(size.cx, size.cy));
    Check(replacement && replacement->Fill(Caption), "same-size replacement");
    VisibleSurface = replacement.get();
    replacement->Set_As_Window_Surface();
    Check(hidden->Fill(Caption), "match replacement primary");
    Update_Visible_Surface(false, HiddenSurface);
    Check(!replacement->Is_Locked(), "release new window primary");
    expect(FrameDamage::Full());
    Compare_Pixels(size, Caption, true, [](POINT) { return Caption; });
    Update_Visible_Surface(false, HiddenSurface);
    expect(FrameDamage::Unchanged_Copy());
    Compare_Pixels(scaled, Caption, true, [](POINT) { return Caption; });
    std::puts("PASS MIX source switches and same-size primary replacement.");
    player.Close();
    VisibleSurface = previous;
    previous->Set_As_Window_Surface();
    HiddenSurface = nullptr;
    Options.IsSidebarOnRight = sidebarRight;
    std::puts("PASS Update_Visible_Surface: startup, MIX, page, coalescing, device, clear and unknown writer.");
}

void Check_Recovery(Dx11Driver driver)
{
    constexpr SIZE cropped{640, 480};
    auto primary = std::unique_ptr<DSurface>(DSurface::Create_Memory_Surface(cropped.cx, cropped.cy));
    Check(primary != nullptr, "small primary");
    auto* previous = static_cast<DSurface*>(VisibleSurface);
    VisibleSurface = primary.get();
    primary->Set_As_Window_Surface();
    Check(primary->Fill(Base), "clear small primary");
    BinkHandle player("A01_F00E.BIK");
    Check(player.Bink && player.DestRect.X == -80 && player.DestRect.Y == -60, "signed centered crop");
    Register_Fullscreen_Movie(player.Bink);
    player.FUN_00432BD0(31);
    Check(player.Render_Frame(), "oversize movie");
    player.Pause(true);
    Compare(player, {1193, 661}, Base);

    // Exercise both recovery outcomes on an actual replacement D3D device.
    display.fullscreen.Release_Device();
    Check(SUCCEEDED(display.presenter.Initialize(MainWindow, driver)), "recreate device");
    Check(primary->Lock() != nullptr, "hold primary");
    Check(!Present_Game_Frame(&display, MainWindow, cropped, Read_Window_Frame).cx
        && display.fullscreen.restore, "locked recovery defers presentation");
    primary->Unlock();
    Compare(player, cropped, Base);

    // Replay that exact frame through the software copy. Both draws must
    // match the same RGB565 rows starting at source (80, 60).
    Unregister_Movie(player.Bink);
    SetEnvironmentVariableW(L"YR_X64_GPU_MOVIE", L"0");
    Register_Fullscreen_Movie(player.Bink);
    player.Redraw();
    Compare(player, cropped, Base, true);
    Unregister_Movie(player.Bink);
    SetEnvironmentVariableW(L"YR_X64_GPU_MOVIE", L"1");
    Register_Fullscreen_Movie(player.Bink);
    Check(primary->Fill(Base), "reset crop backdrop");

    // Decode a new YUV-only frame. Disable the SSSE3 matching path just
    // during recovery to force Frame_Planes to reject the paused frame.
    player.FUN_00432BD0(37);
    player.Pause(false);
    Check(player.Render_Frame(), "fresh YUV frame");
    player.Pause(true);
    const auto next = player.Bink->FrameNum;
    LegacyBink::VideoPlanes before{}, after{};
    Check(LegacyBink::Frame_Planes(player.Bink, before), "planes before reset");
    display.fullscreen.Release_Device();
    Check(SUCCEEDED(display.presenter.Initialize(MainWindow, driver)), "recreate before failure");
    const auto flags = av_get_cpu_flags();
    av_force_cpu_flags(flags & ~AV_CPU_FLAG_SSSE3);
    Compare(player, cropped, Base, true);
    av_force_cpu_flags(flags);
    Check(!display.fullscreen.restore && player.Bink->FrameNum == next
        && LegacyBink::Frame_Planes(player.Bink, after) && before.serial == after.serial,
        "repaint did not advance playback");
    player.Close();
    VisibleSurface = previous;
    previous->Set_As_Window_Surface();
}

void Check_Menu_Ownership()
{
    BinkInfo menu{};
    display.movie.owner = &menu;
    display.movie.dialog = MainWindow;
    Check(display.Show_Menu(), "retained menu");
    BinkHandle player("A01_F00E.BIK");
    Check(player.Bink != nullptr, "menu transition player");
    Register_Fullscreen_Movie(player.Bink);
    Check(!display.Show_Menu(), "before first frame");
    const auto flags = av_get_cpu_flags();
    av_force_cpu_flags(flags & ~AV_CPU_FLAG_SSSE3);
    Check(player.Render_Frame() && !display.fullscreen.active && !display.Show_Menu(), "first upload failure");
    av_force_cpu_flags(flags);
    player.Redraw();
    Check(display.fullscreen.active && !display.Show_Menu(), "GPU redraw");
    player.FUN_00432BD0(2);
    Check(!display.fullscreen.active && !display.Show_Menu(), "menu hidden during seek");
    player.Close();
    Check(display.movie.owner == &menu && display.Show_Menu(), "reveal retained menu");
    BinkHandle end("A01_F00E.BIK");
    Check(end.Bink && VisibleSurface->Fill(Base), "natural end setup");
    end.Bink->Frames = 1;
    end.Flag = true;
    end.FUN_00432C70();
    Check(end.FUN_00432C50() && end.Bink->LastFrameNum == 1 && display.Show_Menu()
        && VisibleSurface->Get_Pixel({32, 12}) == Base, "natural end releases GPU movie");
    Unregister_Movie(&menu);
}

void Check_Radar(Dx11Driver driver)
{
    constexpr int width = 168;
    auto sidebar = std::unique_ptr<DSurface>(DSurface::Create_Memory_Surface(width, Logical.cy));
    Check(sidebar && sidebar->Fill(Base), "sidebar");
    SidebarSurface = sidebar.get();
    const Rect dirty(0, 48, width, 110);
    std::vector<unsigned short> reference(140 * 110);
    const auto publish = [&](int x, bool tooltip, SIZE client) {
        Check(VisibleSurface->Fill(0x634d) && sidebar->Fill(Base), "radar backdrop");
        if (tooltip) {
            Check(sidebar->Fill_Rect(Rect(30, 50, 8, 4), Caption), "tooltip");
            Cover_Radar_Movie(30, 50, 8, 4);
        }
        Check(Blit_Sidebar_Hud(*VisibleSurface, Rect(x, 48, width, 110), *sidebar, dirty), "sidebar blit");
        Copy_Radar_Movie(0, 48, width, 110, x, 0);
        Copy_Radar_Movie(0, 0, width, 16, 0, 0); // unrelated credits patch
        Copy_Radar_Movie(16, 49, 2, 3, x, 0); // small refresh inside a retained frame
        ODTooltip.isActive = true;
        ODTooltip.isHidden = false;
        ODTooltip.bounds = Rect(x + 110, 91, 9, 6);
        Check(VisibleSurface->Fill_Rect(ODTooltip.bounds, 0xffe0), "owner-drawn tooltip");
        Compare_Pixels(client, 0, false, [&](POINT p) -> unsigned {
            const int u = p.x - x, v = p.y - 48;
            if (u < 0 || u >= width || v < 0 || v >= 110) return 0x634d;
            if (tooltip && u >= 30 && u < 38 && v >= 2 && v < 6) return Caption;
            if (u >= 110 && u < 119 && v >= 43 && v < 49) return 0xffe0;
            if (u < 13 || u >= 153) return Base;
            return reference[v * 140 + u - 13];
        });
        ODTooltip.isActive = false;
        Check(display.radar.traced && !display.radar.restore, "GPU radar presented");
    };
    {
        BinkHandle player("A01_P01E.BIK", SidebarSurface);
        Check(player.Bink && player.Bink->Width == 140 && player.Bink->Height == 110, "real radar movie");
        player.Set_Position(13, 48);
        for (const unsigned frame : {1u, unsigned(player.Bink->Frames)}) {
            Begin_Radar_Movie(true);
            player.FUN_00432BD0(frame);
            Check(!display.radar.visible, "seek removes prior radar frame");
            player.Pause(false);
            Check(LegacyBink::BinkDoFrame(player.Bink) && player.Bink->LastFrameNum == frame, "decode radar endpoint");
            player.Pause(true);
            Check(sidebar->Fill(Base), "sidebar base");
            player.Redraw();
            Check(display.radar.owner == player.Bink && !display.radar.visible
                && sidebar->Get_Pixel({13, 48}) == Base && sidebar->Get_Pixel({152, 157}) == Base,
                "no software movie or premature publication");
            int pitch = 0;
            const auto* rgb = LegacyBink::Frame_Pixels(player.Bink, LegacyBink::rgb565, pitch);
            Check(rgb != nullptr, "radar reference");
            for (int y = 0; y < 110; ++y) std::memcpy(&reference[y * 140], rgb + y * pitch, 280);
            publish(0, true, Logical);
            player.Redraw();
            Check(display.radar.visible, "paused redraw keeps published image");
            Begin_Radar_Movie(true);
            display.radar.Release_Device();
            Check(SUCCEEDED(display.presenter.Initialize(MainWindow, driver)), "replace radar device");
            const int flags = av_get_cpu_flags();
            if (frame == 1) av_force_cpu_flags(flags & ~AV_CPU_FLAG_SSSE3);
            publish(Logical.cx - width, false, {1147, 803});
            av_force_cpu_flags(flags);
            Check(player.Bink->LastFrameNum == frame, "radar fallback preserves decoder position");
        }
    }
    Check(!display.radar.owner, "closed radar releases decoder");
    display.radar.Release_Device();
    Check(SUCCEEDED(display.presenter.Initialize(MainWindow, driver)), "replace device after radar close");
    publish(Logical.cx - width, true, {583, 411});
    Begin_Radar_Movie(false);
    Check(!display.radar.visible, "radar transition clears last frame");

    {
        BinkHandle large("A01_F00E.BIK", SidebarSurface);
        large.Set_Position(13, 48);
        Check(large.Bink && large.Render_Frame() && display.radar.owner == large.Bink, "oversize radar");
        Copy_Radar_Movie(0, 0, width, Logical.cy, 0, 0);
        Check(display.radar.clip.top == 48 && display.radar.clip.bottom == 158
            && display.radar.clip.left == 13 && display.radar.clip.right == width, "full sidebar clips oversized movie");
        Clear_Radar_Movie();
    }
    SetEnvironmentVariableW(L"YR_X64_GPU_MOVIE", L"0");
    Check(sidebar->Fill(Base), "software sidebar");
    {
        BinkHandle player("A01_P01E.BIK", SidebarSurface);
        Check(player.Bink && player.Bink->Width == 140 && player.Bink->Height == 110, "radar movie");
        player.Set_Position(13, 48);
        Check(player.Render_Frame() && !display.fullscreen.owner && !display.movie.owner, "sidebar only");
        int pitch = 0;
        const auto* rgb = LegacyBink::Frame_Pixels(player.Bink, LegacyBink::rgb565, pitch);
        Check(rgb && sidebar->Get_Pixel({13, 48}) == *reinterpret_cast<const unsigned short*>(rgb)
            && sidebar->Get_Pixel({152, 157}) == reinterpret_cast<const unsigned short*>(rgb + 109 * pitch)[139]
            && sidebar->Get_Pixel({12, 48}) == Base && sidebar->Get_Pixel({153, 157}) == Base,
            "radar source boundaries");
    }
    // Radar can close its last player before tooltip drawing and the partial sidebar copy.
    SetEnvironmentVariableW(L"YR_X64_GPU_MOVIE", L"1");
    Check(sidebar->Fill_Rect(Rect(30, 50, 8, 4), Caption), "later tooltip");
    for (int x : {0, int(Logical.cx) - width}) {
        Check(VisibleSurface->Fill(0x634d) &&
            Blit_Sidebar_Hud(*VisibleSurface, Rect(x, 48, width, 110), *sidebar, dirty), "sidebar copy");
        Check(VisibleSurface->Get_Pixel({x + 30, 50}) == Caption
            && VisibleSurface->Get_Pixel({x + 13, 48}) == sidebar->Get_Pixel({13, 48})
            && VisibleSurface->Get_Pixel({x + 152, 157}) == sidebar->Get_Pixel({152, 157})
            && VisibleSurface->Get_Pixel({x, 47}) == 0x634d && VisibleSurface->Get_Pixel({x, 158}) == 0x634d,
            "partial blit boundaries and overlay order");
    }
    SidebarSurface = nullptr;
}

void Check_Captions(Dx11Driver driver)
{
    auto hidden = std::unique_ptr<DSurface>(DSurface::Create_Memory_Surface(Logical.cx, Logical.cy));
    Check(hidden && hidden->Fill(0x1234) && VisibleSurface->Fill(Base), "caption backdrop");
    HiddenSurface = hidden.get();
    BinkHandle player("A01_F00E.BIK");
    Check(player.Bink && player.Subtitles && !player.Subtitles->mSubTitles, "caption player");
    player.DrawSurface = HiddenSurface;
    auto& subs = *player.Subtitles;
    subs.mSubTitles = new DynamicVectorClass<SubTitle*>;
    subs.SubSurface = DSurface::Create_Memory_Surface(22, 18);
    Check(subs.SubSurface && subs.SubSurface->Fill(0), "cue canvas");
    // The production cue clock runs during playback. Supply the rasterized
    // glyphs directly to avoid requiring a desktop font or a language pack.
    SubTitle first, second;
    first.Set_Display_Duration(100000);
    second.Set_Display_Duration(100001);
    subs.mActiveSubTitle = &first;
    subs.CaptionRect = Rect(4, 3, 11, 7);
    Check(subs.SubSurface->Fill_Rect(subs.CaptionRect, Caption)
        && subs.SubSurface->Fill_Rect(Rect(6, 4, 4, 3), 0), "transparent caption");
    playing = &player;
    seen = false;
    Check(SetTimer(MainWindow, 1, 20, Inspect) != 0, "caption timer");
    player.FUN_00432C70();
    KillTimer(MainWindow, 1);
    playing = nullptr;
    Check(seen && !display.fullscreen.owner && hidden->Get_Pixel({432, 600}) == 0x1234,
        "blocking caption playback leaves hidden surface alone");
    Register_Fullscreen_Movie(player.Bink, &player);
    for (const unsigned frame : {1u, unsigned(player.Bink->Frames)}) {
        player.FUN_00432BD0(frame);
        player.Pause(false);
        Check(LegacyBink::BinkDoFrame(player.Bink) && player.Bink->LastFrameNum == frame, "decode endpoint");
        player.Pause(true);
        player.Redraw();
        Compare(player, Logical, 0x634d);
    }
    subs.mActiveSubTitle = &second;
    Check(subs.SubSurface->Fill_Rect(subs.CaptionRect, 0xf800), "next cue same bounds");
    player.Redraw();
    Compare(player, {1147, 803}, 0x634d);
    display.fullscreen.Release_Device();
    Check(SUCCEEDED(display.presenter.Initialize(MainWindow, driver)), "recreate subtitle device");
    Compare(player, Logical, 0x634d);
    Check(!subs.Process(100000) && subs.Process(100001), "expiration tick");
    player.Redraw();
    Compare(player, Logical, 0x634d);
    player.Close();
    HiddenSurface = nullptr;
}

void Check_Timed_Captions(BinkHandle& player, Dx11Driver driver)
{
    BitText text;
    BitText::Instance = &text;
    Check(BitFont::Instance && BitFont::Instance->InternalPTR, "original GAME.FNT");
    Check(player.Bink && player.FrameDelay > 0 && VisibleSurface->Fill(Base), "timed BIK");
    auto& subs = *player.Subtitles;
    Check(!subs.mSubTitles, "unmodified MIX player");
    subs.mSubTitles = new DynamicVectorClass<SubTitle*>;
    subs.SubSurface = new BSurface(640, 255, 2);
    Check(subs.SubSurface->Fill(0), "real caption canvas");
    wchar_t label[] = L"Signal 37";
    const auto cue = [&](unsigned frame, unsigned char green) {
        auto* title = new SubTitle;
        title->Set_Caption(label);
        title->Set_Line_Position(3);
        title->Set_Display_Time(frame * player.FrameDelay);
        title->Set_Display_Duration(10 * player.FrameDelay);
        title->Set_RGB_Color(255, green, 64);
        subs.mSubTitles->Add(title);
        return title;
    };
    auto* first = cue(10, 255);
    auto* second = cue(20, 0);
    Register_Fullscreen_Movie(player.Bink, &player);
    for (int frame : {1, 10, 20, 30, 10, 1}) {
        player.FUN_00432BD0(frame);
        player.Pause(false);
        Check(player.Render_Frame(), "decode timed frame");
        player.Pause(true);
        auto* expected = frame == 10 ? first : frame == 20 ? second : nullptr;
        Check(subs.mActiveSubTitle == expected && subs.CaptionRect.Is_Valid() == !!expected, "cue time");
        if (expected) {
            bool ink = false;
            const auto& area = subs.CaptionRect;
            for (int y = 0; y < area.Height && !ink; ++y)
                for (int x = 0; x < area.Width && !ink; ++x)
                    ink = subs.SubSurface->Get_Pixel({area.X + x, area.Y + y}) != 0;
            Check(ink, "original font rasterized a visible cue");
        }
        Compare(player, {1037, 723}, Base);
        if (frame == 20) {
            display.fullscreen.Release_Device();
            Check(SUCCEEDED(display.presenter.Initialize(MainWindow, driver)), "replace font cue device");
            Compare(player, Logical, Base);
        }
    }
    player.Close();
    BitText::Instance = nullptr;
    std::printf("PASS GAME.FNT: BIK caption onset, replacement, expiry, recovery and backward seek.\n");
}

void Check_Fallback(bool captions, bool hidden = false)
{
    SetEnvironmentVariableW(L"YR_X64_GPU_MOVIE", L"0");
    Check(VisibleSurface->Fill(Base), "clear for fallback");
    auto offscreen = std::unique_ptr<DSurface>(hidden ? DSurface::Create_Memory_Surface(Logical.cx, Logical.cy) : nullptr);
    BinkHandle player("A01_F00E.BIK");
    Check(player.Bink && player.Subtitles, "fallback player");
    if (captions) {
        if (hidden) {
            Check(offscreen != nullptr, "subtitle buffer");
            HiddenSurface = player.DrawSurface = offscreen.get();
        }
        // A pre-rendered subtitle tests composition without requiring the game font.
        auto& subs = *player.Subtitles;
        subs.mSubTitles = new DynamicVectorClass<SubTitle*>;
        subs.SubSurface = DSurface::Create_Memory_Surface(8, 4);
        Check(subs.SubSurface && subs.SubSurface->Fill(Caption), "caption surface");
        subs.CaptionRect = Rect(0, 0, 8, 4);
    }
    player.Bink->Frames = 1; // natural completion without waiting through the campaign movie
    player.FUN_00432C70();
    const Point2D p(player.DestRect.X + 396, player.DestRect.Y + 596);
    int pitch = 0;
    const auto* rgb = LegacyBink::Frame_Pixels(player.Bink, LegacyBink::rgb565, pitch);
    Check(rgb && !display.fullscreen.owner, "software frame");
    const auto expected = captions ? Caption : reinterpret_cast<const unsigned short*>(rgb + 596 * pitch)[396];
    Check(VisibleSurface->Get_Pixel(p) == expected, captions ? "subtitle overlay" : "GPU disabled");
    HiddenSurface = nullptr;
}
} // namespace

int main(int argc, char** argv)
{
    if (argc < 2 || argc > 4 || (std::strcmp(argv[1], "warp") && std::strcmp(argv[1], "hardware"))) return 2;
    if (!(av_get_cpu_flags() & AV_CPU_FLAG_SSSE3)) return 77;
    CD::Override_Swap(true);
    RAMFileClass keys(const_cast<char*>(Keys), static_cast<int>(std::strlen(Keys)));
    INIClass ini;
    ini.Load(keys);
    const auto key = ini.Get_PKey(true);
    std::optional<MixFileClass> movies;
    if (argc >= 3) movies.emplace(argv[2], &key);
    KeyboardClass keyboard;
    Keyboard = &keyboard;
    GameInFocus = true;
    // Only a hidden swap-chain host. No game startup, mouse capture or audio device.
    MainWindow = CreateWindowExW(0, L"STATIC", L"", WS_POPUP, 0, 0, 401, 301, nullptr, nullptr, nullptr, nullptr);
    Check(MainWindow != nullptr, "hidden window");
    const bool warp = std::strcmp(argv[1], "warp") == 0;
    const auto driver = warp ? Dx11Driver::WarpOnly : Dx11Driver::HardwareOnly;
    const auto hr = display.presenter.Initialize(MainWindow, driver);
    if (!warp && FAILED(hr)) return 77;
    Check(SUCCEEDED(hr), "presenter");
    display.window = MainWindow;
    auto primary = std::unique_ptr<DSurface>(DSurface::Create_Memory_Surface(Logical.cx, Logical.cy));
    Check(primary != nullptr, "primary");
    VisibleSurface = primary.get();
    primary->Set_As_Window_Surface();
    SetEnvironmentVariableW(L"YR_X64_GPU_MOVIE", L"1");
    Check_Vqa_Playback(driver);
    if (movies) {
        Run("A00_F00E.BIK");
        Run("A01_F00E.BIK");
        Check_Recovery(driver);
        Check_Menu_Ownership();
        Check_Radar(driver);
        Check_Captions(driver);
        Check_Fallback(false);
        Check_Fallback(true);
        Check_Fallback(true, true);
    }
    SetEnvironmentVariableW(L"YR_X64_GPU_MOVIE", L"1");
    if (argc == 4) {
        MixFileClass language(argv[3], &key);
        if (MixFileClass::Offset("EA_WWLOGO.BIK")) Run("EA_WWLOGO.BIK");
        const std::string path = argv[3];
        const auto dir = path.substr(0, path.find_last_of("/\\") + 1);
        if (GetFileAttributesA((dir + "RA2.MIX").c_str()) != INVALID_FILE_ATTRIBUTES) {
            BinkHandle timed("A01_F00E.BIK");
            MixFileClass baseLanguage((dir + "LANGUAGE.MIX").c_str(), &key);
            MixFileClass md((dir + "RA2MD.MIX").c_str(), &key), ra2((dir + "RA2.MIX").c_str(), &key);
            MixFileClass cachemd("CACHEMD.MIX", &key), cache("CACHE.MIX", &key);
            MixFileClass localmd("LOCALMD.MIX", &key), local("LOCAL.MIX", &key);
            Check_Timed_Captions(timed, driver);
            MixFileClass ntrlmd("NTRLMD.MIX", &key), neutral("NEUTRAL.MIX", &key);
            Check_Front_End_Copy(driver);
        }
    }
    Stop_Game_Display();
    VisibleSurface = nullptr;
    primary.reset();
    DestroyWindow(MainWindow);
    MainWindow = nullptr;
    Keyboard = nullptr;
    if (movies) std::printf("PASS %s: centered crop, device recovery and fallback, menu, radar, opt-out and captions.\n", argv[1]);
    else std::printf("PASS %s: synthetic fullscreen and radar VQA only.\n", argv[1]);
    return 0;
}
