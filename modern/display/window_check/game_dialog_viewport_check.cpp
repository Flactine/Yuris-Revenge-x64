// SPDX-License-Identifier: GPL-3.0-or-later
#include "../game_dialog_viewport.h"

#include <cstdio>
#include <memory>
#include <stdexcept>
#include <type_traits>

namespace {
void Require(bool condition, const char* message)
{
    if (!condition) throw std::runtime_error(message);
}

void Check()
{
    const auto instance = GetModuleHandleW(nullptr);
    const std::unique_ptr<std::remove_pointer_t<HWND>, decltype(&DestroyWindow)> host(
        CreateWindowExW(WS_EX_NOACTIVATE, L"STATIC", L"", WS_POPUP, -120, 75, 1001, 620,
            nullptr, nullptr, instance, nullptr), DestroyWindow);
    const HWND window = host.get();
    Require(window != nullptr, "create hidden game window");
    const HWND dialog = CreateWindowW(L"STATIC", L"", WS_CHILD | WS_VISIBLE,
        0, 0, 800, 600, window, nullptr, instance, nullptr);
    const HWND button = CreateWindowW(L"BUTTON", L"Resume", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
        640, 160, 160, 48, dialog, nullptr, instance, nullptr);
    Require(dialog && button, "create logical dialog and button");
    RECT initial{}, current{};
    Require(GetWindowRect(window, &initial), "read original window placement");
    WindowPresentation::Prepare_Dialog_Client(window, {800, 600}, true);
    Require(GetWindowRect(window, &current) && EqualRect(&initial, &current), "opening pause preserves placement");
    auto route = [&](MSG& msg) {
        return WindowPresentation::Route_Dialog_Mouse(window, dialog, {800, 600}, msg);
    };
    auto mouse = [&](HWND source, UINT message, int x, int y) {
        MSG msg{};
        msg.hwnd = source;
        msg.message = message;
        msg.pt = {x, y};
        Require(ClientToScreen(window, &msg.pt), "convert physical click to screen");
        POINT local = msg.pt;
        Require(ScreenToClient(source, &local), "convert physical click to source client");
        msg.lParam = MAKELPARAM(local.x, local.y);
        return msg;
    };

    // Viewport [87,913) x [0,620). The button extends beyond the native dialog.
    auto center = mouse(window, WM_LBUTTONDOWN, 830, 190);
    Require(route(center) && center.hwnd == button && center.lParam == MAKELPARAM(80, 24),
        "center press must reach the visible button");
    auto first = mouse(button, WM_LBUTTONDOWN, 748, 165);
    auto last = mouse(window, WM_LBUTTONUP, 912, 214);
    Require(route(first) && first.hwnd == button && first.lParam == 0, "first button pixel");
    Require(route(last) && last.hwnd == button && last.lParam == MAKELPARAM(159, 47), "last button pixel");
    auto before = mouse(button, WM_LBUTTONDOWN, 747, 165);
    Require(!route(before) || before.hwnd != button, "do not click the unscaled button");
    auto bar = mouse(window, WM_LBUTTONDOWN, 913, 190);
    Require(!route(bar), "right black bar cannot click the button");

    SetCapture(button);
    Require(GetCapture() == button, "capture in the fixture thread");
    auto drag = mouse(button, WM_MOUSEMOVE, 500, 190);
    drag.wParam = MK_LBUTTON;
    Require(route(drag) && drag.hwnd == button && MAKEPOINTS(drag.lParam).x < 0 && drag.wParam == MK_LBUTTON,
        "drag stays with captured control and preserves signed coordinates");
    auto release = mouse(button, WM_LBUTTONUP, 913, 190);
    RECT bounds{};
    Require(GetClientRect(button, &bounds) && route(release) && release.hwnd == button,
        "black-bar release must reach capture owner");
    const POINTS outside = MAKEPOINTS(release.lParam);
    Require(!PtInRect(&bounds, {outside.x, outside.y}), "black-bar release must not click the edge");
    ReleaseCapture();

    MSG key{button, WM_KEYDOWN, VK_ESCAPE, 1};
    Require(route(key) && key.hwnd == button && key.message == WM_KEYDOWN && key.wParam == VK_ESCAPE
        && key.lParam == 1, "leave Escape to IsDialogMessage");
    MSG command{dialog, WM_COMMAND, 1670, reinterpret_cast<LPARAM>(button)};
    Require(route(command) && command.hwnd == dialog && command.lParam == reinterpret_cast<LPARAM>(button),
        "do not interpret command data as coordinates");
    MSG unrelated{nullptr, WM_MOUSEMOVE, 0, MAKELPARAM(830, 190)};
    Require(route(unrelated) && !unrelated.hwnd && unrelated.lParam == MAKELPARAM(830, 190),
        "ignore mouse messages not addressed to the game");
    Require(GetWindowRect(window, &current) && EqualRect(&initial, &current), "preserve window position and size");

    Require(SetWindowPos(window, nullptr, 0, 0, 640, 520, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE),
        "shrink the hidden window");
    WindowPresentation::Prepare_Dialog_Client(window, {800, 600}, true);
    auto small = mouse(dialog, WM_LBUTTONDOWN, 576, 167);
    auto top = mouse(dialog, WM_LBUTTONDOWN, 576, 19);
    Require(route(small) && small.hwnd == button && small.lParam == MAKELPARAM(80, 24),
        "downscaled viewport and top inset");
    Require(!route(top), "reject a click in the top bar");

    WindowPresentation::Prepare_Dialog_Client(window, {800, 600}, false);
    Require(GetClientRect(window, &bounds) && bounds.right == 800 && bounds.bottom == 600,
        "the front end still uses native resolution");
    auto native = mouse(button, WM_LBUTTONDOWN, 715, 184);
    Require(route(native) && native.hwnd == button && native.lParam == MAKELPARAM(75, 24),
        "no double scaling for a native button");

    MONITORINFO info{};
    info.cbSize = sizeof(info);
    Require(GetMonitorInfoW(MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST), &info) &&
        WindowData::Cover_Monitor(window) && GetWindowRect(window, &current) && EqualRect(&current, &info.rcMonitor),
        "desktop fullscreen covers the entire monitor, even at a lower game resolution");
    Require((GetWindowLongW(window, GWL_EXSTYLE) & WS_EX_TOPMOST) == 0 && !IsWindowVisible(window),
        "fullscreen does not force the host above other applications or activate a hidden window");
    WindowPresentation::Prepare_Dialog_Client(window, {800, 600}, true);
    Require(WindowData::Cover_Monitor(window, &info.rcMonitor) && GetWindowRect(window, &current)
        && EqualRect(&current, &info.rcMonitor), "a DPI update preserves the full monitor");
}
} // namespace

int main()
{
    try {
        Check();
        std::puts("PASS: scaled game dialog buttons, capture, black bars and keyboard routing");
    } catch (const std::exception& error) {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
}
