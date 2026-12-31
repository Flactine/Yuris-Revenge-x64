// SPDX-License-Identifier: GPL-3.0-or-later
#include "../dx11_presenter.h"
#include "../window_presentation.h"
#include "../chat_ime.h"

#include <cstdio>
#include <latch>
#include <memory>
#include <stdexcept>
#include <thread>
#include <vector>

using WindowPresentation::Fit_Viewport;
using WindowPresentation::FrameConsumer;
using WindowPresentation::FrameMutex;
using WindowPresentation::FrameSource;
using WindowPresentation::FrameIntent;
using WindowPresentation::DispatchResult;
using WindowPresentation::FrameView;
using WindowPresentation::Host;
using WindowPresentation::MappedPoint;
using YR::Display::Dx11Driver;
using YR::Display::Dx11Presenter;

namespace {

void Require(bool condition, const char* message)
{
    if (!condition) throw std::runtime_error(message);
}

bool Is_Rect(RECT actual, LONG left, LONG top, LONG right, LONG bottom)
{
    return actual.left == left && actual.top == top && actual.right == right && actual.bottom == bottom;
}

struct BackingSurface {
    void Set_Frame(SIZE size, int padding, std::uint16_t first)
    {
        width = size.cx;
        height = size.cy;
        pitch = (width + padding) * sizeof(std::uint16_t);
        pixels.assign(static_cast<std::size_t>(width + padding) * height, 0xdead);
        pixels.front() = first;
        pixels[static_cast<std::size_t>(width + padding) * (height - 1) + width - 1] = 0x07e0;
    }

    bool Is_Locked() const { return locked; }
    int Get_Width() const { return width; }
    int Get_Height() const { return height; }
    int Bytes_Per_Pixel() const { return bytes_per_pixel; }
    int Stride() const { return pitch; }

    const void* Lock() const
    {
        ++lock_attempts;
        if (!can_lock) return nullptr;
        locked = true;
        return pixels.data();
    }

    bool Unlock_Region(const RECT* unchanged) const
    {
        locked = false;
        read_only_unlock = unchanged && IsRectEmpty(unchanged);
        ++unlocks;
        return can_unlock;
    }

    std::vector<std::uint16_t> pixels;
    int width{};
    int height{};
    int pitch{};
    int bytes_per_pixel{2};
    bool can_lock{true};
    bool can_unlock{true};
    mutable bool locked{};
    mutable bool read_only_unlock{};
    mutable unsigned lock_attempts{};
    mutable unsigned unlocks{};
};

struct Interrupt_Paint {};

bool Mouse_Can_Lock(HANDLE mouse)
{
    bool acquired = false;
    std::thread worker([&] { acquired = bool(FrameMutex(mouse)); });
    worker.join();
    return acquired;
}

struct Fixture {
    bool Read(const FrameConsumer& consume)
    {
        ++captures;
        const FrameMutex lock(mouse);
        return lock && WindowPresentation::Read_Surface_Frame(surface, RECT{}, consume);
    }

    Host host;
    BackingSurface surface;
    HWND window{};
    HANDLE mouse{};
    unsigned captures{};
    unsigned presents{};
    FrameIntent lastIntent{};
    bool presented{true};
    bool interrupt{};
    bool reattach{};
    bool resizeDuringPresent{};
    RECT viewport{};
};

SIZE Present(void* context, HWND window, SIZE client, const FrameSource& source, FrameIntent intent)
{
    auto& fixture = *static_cast<Fixture*>(context);
    fixture.lastIntent = intent;
    Require(window == fixture.window, "present uses the attached HWND");
    Require(!GetUpdateRect(window, nullptr, FALSE), "consume WM_PAINT before drawing");
    SIZE logical{};
    if (!source([&](const FrameView& frame) {
        const auto& surface = fixture.surface;
        Require(surface.locked && !Mouse_Can_Lock(fixture.mouse), "upload excludes the mouse worker");
        const std::size_t stride = frame.pitch / sizeof(*frame.pixels);
        Require(frame.pixels == surface.pixels.data() && frame.width == surface.width
            && frame.height == surface.height && frame.pitch == static_cast<std::size_t>(surface.pitch)
            && frame.pixels[0] == surface.pixels.front()
            && frame.pixels[stride * (frame.height - 1) + frame.width - 1] == 0x07e0,
            "draw borrows the original RGB565 rows at the original pitch");
        logical = {frame.width, frame.height};
        SendMessageW(window, WM_PAINT, 0, 0);
        if (fixture.interrupt) throw Interrupt_Paint{};
    })) return {};

    Require(!fixture.surface.locked && fixture.surface.read_only_unlock && Mouse_Can_Lock(fixture.mouse),
        "display phase can run with the surface and mouse released");
    fixture.viewport = Fit_Viewport(client, logical);
    ++fixture.presents;
    SendMessageW(window, WM_PAINT, 0, 0);
    if (fixture.resizeDuringPresent) {
        fixture.resizeDuringPresent = false;
        // SetWindowPos synchronously routes real WM_SIZE through Procedure.
        // Both changes happen before the old callback returns its logical fit.
        Require(SetWindowPos(window, nullptr, 0, 0, client.cx + 37, client.cy + 11,
            SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE), "pump a changed client during Present");
        Require(SetWindowPos(window, nullptr, 0, 0, client.cx, client.cy,
            SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE), "pump the original client during Present");
    }
    if (fixture.reattach) {
        fixture.host.Detach(window);
        Require(fixture.host.Attach(window, {160, 100}, Present, &fixture), "reattach during display");
    }
    return fixture.presented ? logical : SIZE{};
}

LRESULT CALLBACK Procedure(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_NCCREATE) {
        const auto* create = reinterpret_cast<CREATESTRUCTW*>(lparam);
        SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(create->lpCreateParams));
    }
    auto* fixture = reinterpret_cast<Fixture*>(GetWindowLongPtrW(window, GWLP_USERDATA));
    if (fixture) {
        if (message == WM_SIZE) fixture->host.On_Size(window, wparam);
        if (message == WM_DESTROY) fixture->host.Detach(window);
        if (message == WM_PAINT && fixture->host.On_Paint(window,
                [&](const FrameConsumer& consume) { return fixture->Read(consume); })) return 0;
    }
    return DefWindowProcW(window, message, wparam, lparam);
}

void Check_Viewport()
{
    Require(Is_Rect(Fit_Viewport({800, 480}, {320, 200}), 16, 0, 784, 480), "horizontal bars fit");
    Require(Is_Rect(Fit_Viewport({800, 640}, {320, 200}), 0, 70, 800, 570), "vertical bars fit");
    Require(Is_Rect(Fit_Viewport({801, 640}, {320, 200}), 0, 70, 801, 570), "odd remainder fit");
    Require(Is_Rect(Fit_Viewport({1, 1}, {320, 200}), 0, 0, 1, 1), "thin clients retain a pixel");
    const RECT empty = Fit_Viewport({0, 480}, {320, 200});
    Require(IsRectEmpty(&empty), "no viewport for empty client");
    Require(Is_Rect(Fit_Viewport({1920,1080},{800,600},false),560,240,1360,840), "native loading page centered at 1080p");
    Require(Is_Rect(Fit_Viewport({2560,1440},{800,600},false),880,420,1680,1020), "native loading page centered at 1440p");
    Require(Is_Rect(Fit_Viewport({1921,1081},{800,600},false),560,240,1360,840), "odd client preserves native pixel size");
    Require(Is_Rect(Fit_Viewport({640,480},{800,600},false),0,0,640,480), "smaller clients may downscale");
}

void Check_Chat_Ime()
{
    WindowPresentation::ChatImeSession session;
    Require(session.Begin(7) && !session.Begin(7), "anchor once on chat entry");
    for (const UINT event : {WM_SETFOCUS, WM_KILLFOCUS, WM_IME_SETCONTEXT, WM_INPUTLANGCHANGE,
                             WM_IME_STARTCOMPOSITION, WM_SIZE, WM_DPICHANGED}) {
        session.Message(event, 0);
        session.Message(event, 1);
        Require(session.Begin(7) && !session.Begin(7), "coalesce context changes at a stationary caret");
    }
    session.Message(WM_IME_NOTIFY, IMN_OPENCANDIDATE);
    Require(session.Begin(7), "new candidate popup requires position");
    session.Message(WM_IME_NOTIFY, IMN_SETCANDIDATEPOS);
    session.Message(WM_IME_NOTIFY, IMN_CHANGECANDIDATE);
    session.Message(WM_IME_COMPOSITION, 0);
    Require(!session.Begin(7), "position notifications and choosing candidates must not restart IME");
    session.Invalidate();
    Require(session.Begin(7) && session.Begin(8) && !session.Begin(8),
            "empty viewport and service replacement invalidate stationary anchor");
}

void Check_Dx11(HWND window, Fixture& fixture)
{
    Dx11Presenter presenter;
    Require(presenter.Initialize(window, Dx11Driver::WarpOnly) == S_OK, "initialize WARP on the off-screen window");
    ID3D11Device* originalDevice{};
    ID3D11DeviceContext* originalContext{};
    Require(presenter.Get_Device(originalDevice, originalContext), "owner can borrow the device");
    bool foreignRejected = false, foreignDraw = false;
    std::thread foreign([&] {
        ID3D11Device* device = originalDevice;
        ID3D11DeviceContext* context = originalContext;
        const bool hidden = !presenter.Get_Device(device, context) && !device && !context;
        const auto resize = presenter.Resize(640, 480);
        const auto present = presenter.Draw_Then_Present([&] { foreignDraw = true; return S_OK; });
        const auto initialize = presenter.Initialize(window, Dx11Driver::WarpOnly);
        presenter.Reset();
        foreignRejected = hidden && resize == RPC_E_WRONG_THREAD && present == RPC_E_WRONG_THREAD
            && initialize == RPC_E_WRONG_THREAD;
    });
    foreign.join();
    ID3D11Device* retainedDevice{};
    ID3D11DeviceContext* retainedContext{};
    Require(foreignRejected && !foreignDraw && presenter.Get_Device(retainedDevice, retainedContext)
        && retainedDevice == originalDevice && retainedContext == originalContext,
        "foreign operations cannot invoke drawing, expose or release the device");
    const auto draw = [&]() -> HRESULT {
        HRESULT result = E_FAIL;
        const bool read = fixture.Read([&](const FrameView& frame) {
            result = presenter.Submit({frame.pixels, static_cast<unsigned>(frame.width),
                static_cast<unsigned>(frame.height), frame.pitch});
        });
        Require(!fixture.surface.locked && Mouse_Can_Lock(fixture.mouse), "release the borrow before the DXGI call");
        return read ? result : S_FALSE;
    };

    Require(presenter.Draw_Then_Present([] { return S_OK; }) == S_FALSE, "skip DXGI without a draw");
    Require(presenter.Draw_Then_Present([&] {
        Require(presenter.Draw_Then_Present(draw) == E_UNEXPECTED, "reject nested DXGI staging");
        return draw() == S_OK ? E_ABORT : E_FAIL;
    }) == E_ABORT, "cancel the staged draw on failure");
    try {
        presenter.Draw_Then_Present([&]() -> HRESULT {
            Require(draw() == S_OK, "stage a draw before unwinding");
            throw Interrupt_Paint{};
        });
        Require(false, "propagate draw exception");
    } catch (const Interrupt_Paint&) {
    }

    for (const int padding : {0, 5}) {
        fixture.surface.Set_Frame({3, 2}, padding, 0x001f);
        const HRESULT result = presenter.Draw_Then_Present(draw);
        Require(SUCCEEDED(result) && result != S_FALSE, "submit a borrowed frame to WARP");
    }
    Require(presenter.Resize(0, 0) == S_FALSE && presenter.Draw_Then_Present(draw) == S_FALSE,
        "skip an unavailable swap-chain target");
    Require(presenter.Resize(640, 480) == S_OK, "restore the swap-chain target");
    const HRESULT redraw = presenter.Draw_Then_Present([&] { return presenter.Redraw(); });
    Require(SUCCEEDED(redraw) && redraw != S_FALSE, "present the retained frame after resize");

    Require(presenter.Draw_Then_Present([&] {
        Require(draw() == S_OK, "draw before reentrant reset");
        presenter.Reset();
        ID3D11Device* device{};
        ID3D11DeviceContext* context{};
        Require(!presenter.Get_Device(device, context) && !device && !context,
            "reentrant reset immediately revokes device borrowing");
        Require(presenter.Initialize(window, Dx11Driver::WarpOnly) == E_UNEXPECTED,
            "cannot replace the device while an old draw is unwinding");
        return S_OK;
    }) == E_UNEXPECTED, "a revoked draw cannot present");
    Require(presenter.Draw_Then_Present(draw) == E_UNEXPECTED, "reject a draw after reset");
    Require(presenter.Initialize(window, Dx11Driver::WarpOnly) == S_OK, "reinitialize WARP on the same HWND");
    const HRESULT restored = presenter.Draw_Then_Present(draw);
    Require(SUCCEEDED(restored) && restored != S_FALSE, "submit a fresh view after reset");
}

void Check_Size_Publication(HWND window, Fixture& fixture)
{
    MappedPoint mapped{};
    const auto input = [&](bool ready, LONG x, LONG y) {
        RECT client{};
        Require(GetClientRect(window, &client), "read resized input client");
        const POINT center{client.right / 2, client.bottom / 2};
        Require(fixture.host.Map_Client_Point(window, center, mapped) && mapped.inside == ready &&
            mapped.logical.x == x && mapped.logical.y == y,
            "attached resize input waits for a successfully published fit");
        POINT hover = center;
        Require(ClientToScreen(window, &hover), "convert resize hover to screen");
        const bool accepted = fixture.host.Map_Hover_Point(window, hover);
        Require(accepted == ready && (!ready || (hover.x == x && hover.y == y)),
            "hover waits with presses and resumes with the published logical coordinates");
    };
    fixture.surface.Set_Frame({320, 200}, 7, 0x001f);
    SendMessageW(window, WM_PAINT, 0, 0);
    input(true, 160, 100);
    const auto beforeResize = fixture.presents;
    Require(SetWindowPos(window, nullptr, 0, 0, 700, 500,
        SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE), "send real WM_SIZE before the next fit");
    Require(GetUpdateRect(window, nullptr, FALSE), "real WM_SIZE requests a new fit");
    input(false, 160, 100);
    fixture.surface.can_lock = false;
    SendMessageW(window, WM_PAINT, 0, 0);
    Require(fixture.presents == beforeResize && !fixture.surface.locked && Mouse_Can_Lock(fixture.mouse),
        "failed resized source cannot display and releases its loans");
    input(false, 160, 100);
    fixture.surface.can_lock = true;
    SendMessageW(window, WM_PAINT, 0, 0);
    Require(fixture.presents == beforeResize + 1 && Is_Rect(fixture.viewport, 0, 31, 700, 468),
        "successful resized fit uses the current client aspect ratio");
    input(true, 160, 100);

    // Return a different, nonzero logical size from a callback whose client
    // went A -> B -> A. Matching final dimensions cannot revive that result.
    fixture.surface.Set_Frame({640, 480}, 4, 0xffff);
    fixture.resizeDuringPresent = true;
    const auto beforeABA = fixture.presents;
    SendMessageW(window, WM_PAINT, 0, 0);
    Require(!fixture.resizeDuringPresent && fixture.presents == beforeABA + 1,
        "the nonzero old callback completed after pumping both size messages");
    input(false, 160, 100);
    SendMessageW(window, WM_PAINT, 0, 0);
    Require(fixture.presents == beforeABA + 2, "unchanged successor publishes one fresh fit");
    input(true, 320, 240);
    Require(SetWindowPos(window, nullptr, 0, 0, 640, 480,
        SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE), "restore the existing DX11 fixture client");
    SendMessageW(window, WM_PAINT, 0, 0);
    input(true, 320, 240);
}

void Check_Window()
{
    constexpr wchar_t class_name[] = L"YRWindowPresentationCheck";
    const auto instance = GetModuleHandleW(nullptr);
    WNDCLASSW wc{};
    wc.hInstance = instance;
    wc.lpfnWndProc = Procedure;
    wc.lpszClassName = class_name;
    Require(RegisterClassW(&wc) != 0, "register window class");

    const std::unique_ptr<void, decltype(&CloseHandle)> mouse(CreateMutexW(nullptr, FALSE, nullptr), CloseHandle);
    Require(mouse != nullptr, "create the frame's mouse mutex");
    Fixture fixture;
    fixture.mouse = mouse.get();
    fixture.surface.Set_Frame({320, 200}, 0, 0xf800);
    // A visible window is needed for update-region checks. Keep it outside
    // the virtual screen and out of the taskbar without activating it.
    const int beyond_screen = GetSystemMetrics(SM_XVIRTUALSCREEN) + GetSystemMetrics(SM_CXVIRTUALSCREEN) + 1;
    fixture.window = CreateWindowExW(WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW, class_name, L"",
        WS_POPUP | WS_VISIBLE, beyond_screen, 0, 800, 480, nullptr, nullptr, instance, &fixture);
    const auto window = fixture.window;
    Require(window != nullptr, "create off-screen window");
    SendMessageW(window, WM_PAINT, 0, 0);
    Require(fixture.captures == 0, "unattached window does not capture");

    bool cross_thread_attached = true;
    std::thread wrong_thread([&] { cross_thread_attached = fixture.host.Attach(window, {320, 200}, Present, &fixture); });
    wrong_thread.join();
    Require(!cross_thread_attached, "only the window owner can attach");
    Require(fixture.host.Attach(window, {320, 200}, Present, &fixture), "attach window");
    bool foreignPaint = true, foreignSource = false;
    std::thread foreign_paint([&] {
        foreignPaint = fixture.host.On_Paint(window, [&](const FrameConsumer&) { foreignSource = true; return false; });
        fixture.host.Detach(window);
    });
    foreign_paint.join();
    Require(!foreignPaint && !foreignSource && fixture.host.Is_Attached(window),
        "foreign paint and detach cannot enter the callback or retire its attachment");
    Require(GetUpdateRect(window, nullptr, FALSE), "attach schedules a paint");
    Require(!fixture.host.Attach(window, {320, 200}, Present, &fixture), "avoid duplicate attachment");
    SendMessageW(window, WM_PAINT, 0, 0);
    Require(fixture.captures == 1 && fixture.presents == 1, "present once through reentrant paint");
    Require(!GetUpdateRect(window, nullptr, FALSE), "painting does not requeue itself");
    Require(Is_Rect(fixture.viewport, 16, 0, 784, 480), "present uses a fitted viewport");

    MappedPoint mapped{};
    fixture.host.Allow_Upscale(window,false);
    Require(fixture.host.Map_Client_Point(window,{240,140},mapped) && mapped.inside
        && mapped.logical.x==0 && mapped.logical.y==0, "native loading input shares the centered origin");
    Require(fixture.host.Map_Client_Point(window,{239,140},mapped) && !mapped.inside,
        "native loading margin cannot target page controls");
    fixture.host.Allow_Upscale(window,true);
    Require(fixture.host.Map_Client_Point(window, {-10, 500}, mapped) && !mapped.inside
        && mapped.client.x == 16 && mapped.client.y == 479 && mapped.logical.x == 0 && mapped.logical.y == 199,
        "letterbox and captured mouse clamp to the last logical pixel");
    POINT screen{783, 479};
    Require(ClientToScreen(window, &screen) && fixture.host.Map_Screen_Point(window, screen)
        && screen.x == 319 && screen.y == 199, "screen polling reaches the last logical pixel");

    POINT hover{783, 479};
    Require(ClientToScreen(window, &hover) && fixture.host.Map_Hover_Point(window, hover)
        && hover.x == 319 && hover.y == 199, "tooltips share the scaled mouse coordinates");
    POINT border{15, 100};
    Require(ClientToScreen(window, &border) && !fixture.host.Map_Hover_Point(window, border),
        "black bars do not trigger tooltips");
    SendMessageW(window, WM_SIZE, SIZE_MINIMIZED, 0);
    Require(!GetUpdateRect(window, nullptr, FALSE), "minimizing does not schedule a redraw");
    Require(SetWindowPos(window, nullptr, 0, 0, 640, 480, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE),
        "resize off-screen window");
    SendMessageW(window, WM_SIZE, SIZE_RESTORED, MAKELPARAM(640, 480));
    Require(GetUpdateRect(window, nullptr, FALSE), "restoring schedules a redraw");
    fixture.surface.Set_Frame({320, 200}, 7, 0x001f);
    SendMessageW(window, WM_PAINT, 0, 0);
    Require(fixture.presents == 2 && Is_Rect(fixture.viewport, 0, 40, 640, 440), "present uses resized viewport");

    auto& surface = fixture.surface;
    surface.can_lock = false;
    InvalidateRect(window, nullptr, FALSE);
    const auto original_unlocks = surface.unlocks;
    SendMessageW(window, WM_PAINT, 0, 0);
    Require(fixture.presents == 2 && !GetUpdateRect(window, nullptr, FALSE)
        && surface.unlocks == original_unlocks && Mouse_Can_Lock(fixture.mouse),
        "failed source lock skips display and releases the mouse");
    surface.can_lock = true;

    const auto current_pitch = surface.pitch;
    for (const int invalid_pitch : {0, 1, surface.width * 2 - 2, surface.width * 2 + 1}) {
        surface.pitch = invalid_pitch;
        SendMessageW(window, WM_PAINT, 0, 0);
    }
    surface.pitch = current_pitch;
    surface.bytes_per_pixel = 4;
    SendMessageW(window, WM_PAINT, 0, 0);
    surface.bytes_per_pixel = 2;
    Require(fixture.presents == 2 && surface.unlocks == original_unlocks + 5 && !surface.locked,
        "invalid layouts are rejected and unlocked");

    surface.locked = true;
    const auto old_attempts = surface.lock_attempts;
    SendMessageW(window, WM_PAINT, 0, 0);
    Require(fixture.presents == 2 && surface.lock_attempts == old_attempts, "skip a surface with an active writer");
    surface.locked = false;

    std::latch held{1}, release{1};
    std::thread polling([&] {
        const FrameMutex lock(fixture.mouse, INFINITE);
        held.count_down();
        release.wait();
    });
    held.wait();
    SendMessageW(window, WM_PAINT, 0, 0);
    {
        FrameMutex borrow(fixture.mouse);
        const bool busy = borrow.Busy();
        release.count_down();
        polling.join();
        Require(busy && borrow.Retry(1) && !borrow.Busy() && !Mouse_Can_Lock(fixture.mouse),
            "retry after the worker releases owns the mouse");
    }
    Require(Mouse_Can_Lock(fixture.mouse), "successful retry releases the mouse");
    Require(fixture.presents == 2 && surface.lock_attempts == old_attempts, "contended paint skips borrowing");

    surface.can_unlock = false;
    SendMessageW(window, WM_PAINT, 0, 0);
    Require(fixture.presents == 2 && Mouse_Can_Lock(fixture.mouse), "failed source unlock skips DXGI");
    surface.can_unlock = true;

    fixture.interrupt = true;
    try {
        fixture.host.On_Paint(window, [&](const FrameConsumer& consume) { return fixture.Read(consume); });
        Require(false, "propagate paint exception outside the window procedure");
    } catch (const Interrupt_Paint&) {
    }
    fixture.interrupt = false;
    Require(!surface.locked && Mouse_Can_Lock(fixture.mouse) && fixture.presents == 2,
        "an exception releases the source and the mouse");

    surface.Set_Frame({640, 480}, 4, 0xffff);
    fixture.presented = false;
    SendMessageW(window, WM_PAINT, 0, 0);
    Require(fixture.host.Map_Client_Point(window, {639, 439}, mapped) && mapped.logical.x == 319,
        "a failed Present preserves input coordinates of the previous frame");
    fixture.presented = true;
    SendMessageW(window, WM_PAINT, 0, 0);
    Require(fixture.host.Map_Client_Point(window, {639, 479}, mapped) && mapped.logical.x == 639 && mapped.logical.y == 479,
        "the next frame updates the logical dimensions");

    fixture.reattach = true;
    SendMessageW(window, WM_PAINT, 0, 0);
    fixture.reattach = false;
    Require(fixture.host.Map_Client_Point(window, {639, 439}, mapped) && mapped.logical.x == 159,
        "an in-flight frame cannot change the replacement attachment's dimensions");
    Require(fixture.lastIntent == FrameIntent::Repaint &&
        fixture.host.Submit(window, FrameIntent::Immediate) == DispatchResult::NoReader,
        "a paint-only attachment must not consume engine submissions");
    fixture.host.Detach(window);
    static Fixture* active;
    active = &fixture;
    Require(fixture.host.Attach(window, {320, 200}, Present, &fixture,
        [](const FrameConsumer& consume) { return active->Read(consume); }), "bind engine reader");
    const auto before = fixture.captures;
    auto other = DispatchResult::Dispatched;
    std::thread foreign([&] { other = fixture.host.Submit(window, FrameIntent::Deferred); });
    foreign.join();
    Require(other == DispatchResult::Unattached && fixture.captures == before &&
        GetUpdateRect(window, nullptr, FALSE), "wrong thread leaves pending redraw intact");
    Require(fixture.host.Submit(window, FrameIntent::Deferred) == DispatchResult::Dispatched &&
        fixture.captures == before + 1 && fixture.lastIntent == FrameIntent::Deferred &&
        !GetUpdateRect(window, nullptr, FALSE), "submit without posting paint, suppress nested WM_PAINT");
    Require(fixture.host.On_Paint(window) && fixture.lastIntent == FrameIntent::Repaint &&
        fixture.captures == before + 2, "a real repaint cannot inherit the previous deferred intent");
    Check_Size_Publication(window, fixture);
    Check_Dx11(window, fixture);

    SendMessageW(window, WM_CLOSE, 0, 0);
    Require(!IsWindow(window) && !fixture.host.Is_Attached(window), "normal close destroys the window and detaches");
    Require(UnregisterClassW(class_name, instance), "unregister window class");
}

} // namespace

int main()
{
    static_assert(sizeof(void*) == 8);
    try {
        Check_Viewport();
        Check_Chat_Ime();
        Check_Window();
        std::puts("Borrowed window frames, mouse exclusion, deferred DXGI presentation and viewport mapping passed.");
    } catch (const std::exception& failure) {
        std::fprintf(stderr, "%s\n", failure.what());
        return 1;
    }
}
