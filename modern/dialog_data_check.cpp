// SPDX-License-Identifier: GPL-3.0-or-later
#include "dialog_data.h"
#ifdef _WIN64
#include "dialog_escape.h"
#endif

#include <cstdio>
#include <new>
#include <stdexcept>

namespace {

constexpr UINT readResult = WM_APP + 2;
constexpr WORD cancelCommand = 0x401;

struct State {
    INT_PTR result{};
    bool receivedParameter{};
};

void Require(bool condition, const char* explanation)
{
    if (!condition) throw std::runtime_error(explanation);
}

INT_PTR CALLBACK Test_Proc(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam)
{
    auto* state = DialogData::Context<State>(dialog);
    if (!state) return FALSE;
    if (message == WM_INITDIALOG) {
        state->receivedParameter = reinterpret_cast<INT_PTR*>(lparam) == &state->result;
        return FALSE;
    }
    if (DialogData::Handle_Close_Command(dialog, message, wparam, cancelCommand)) return TRUE;
    if (message == WM_COMMAND) {
        switch (LOWORD(wparam)) {
        case IDOK:
            state->result = reinterpret_cast<INT_PTR>(state);
            return TRUE;
        case cancelCommand:
            state->result = -1;
            return TRUE;
        }
    }
    if (message == readResult) {
        SetWindowLongPtr(dialog, DWLP_MSGRESULT, state->result);
        return TRUE;
    }
    return FALSE;
}

struct State_Memory {
    void* address{};
    State_Memory()
    {
#ifdef _WIN64
        for (UINT_PTR high = 2; high < 8 && !address; ++high) {
            address = VirtualAlloc(reinterpret_cast<void*>(high << 32), sizeof(State),
                                   MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
        }
#else
        address = VirtualAlloc(nullptr, sizeof(State), MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
#endif
        Require(address != nullptr, "allocate the dialog state");
    }
    ~State_Memory() { VirtualFree(address, 0, MEM_RELEASE); }
};

#ifdef _WIN64
void Check_Escape()
{
    struct alignas(DWORD) {
        DLGTEMPLATE dialog;
        WORD menu, windowClass, title;
    } layout{};
    layout.dialog.style = WS_POPUP;
    layout.dialog.dwExtendedStyle = WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE;
    layout.dialog.cx = 40;
    layout.dialog.cy = 20;
    int result = 0;
    HWND dialog = DialogData::Create_With_Context(GetModuleHandle(nullptr), &layout.dialog, nullptr,
        [](HWND, UINT, WPARAM, LPARAM) -> INT_PTR { return FALSE; }, 0, &result);
    Require(dialog != nullptr, "create an in-game dialog");
    HWND main = GetDesktopWindow();
    MSG key{dialog, WM_KEYDOWN, VK_ESCAPE, 1};
    auto route = [&](int id) { return DialogEscape::Route(key, main, dialog, id); };
    auto button = [&](WORD id) {
        auto handle = CreateWindowExW(0, L"BUTTON", L"", WS_CHILD | WS_VISIBLE,
            0, 0, 20, 12, dialog, reinterpret_cast<HMENU>(UINT_PTR(id)), GetModuleHandle(nullptr), nullptr);
        Require(handle != nullptr, "add a dialog button");
        return handle;
    };
    HWND back = button(1670);
    Require(!route(181), "hidden dialog cannot own Escape");
    SetWindowPos(dialog, nullptr, -32000, -32000, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_SHOWWINDOW);
    Require(!route(226) && !route(268), "unknown resource or missing back button uses normal routing");
    EnableWindow(dialog, FALSE);
    Require(!route(181), "disabled dialog cannot own Escape");
    EnableWindow(dialog, TRUE);
    HWND cancel = button(IDCANCEL);
    Require(!route(163), "real Cancel keeps its normal command");
    key.lParam = 0x40000001;
    Require(route(163), "held Escape cannot cancel the next dialog");
    key.lParam = 1;
    ShowWindow(cancel, SW_HIDE);
    key.hwnd = back;
    key.message = WM_KEYUP;
    Require(!route(181), "leave releases to the normal keyboard path");
    key.message = WM_KEYDOWN;
    key.wParam = VK_RETURN;
    Require(!route(181), "other keys pass through");
    key.wParam = VK_ESCAPE;
    key.hwnd = nullptr;
    Require(!route(181), "unrelated thread message is ignored");
    key.hwnd = dialog;
    EnableWindow(back, FALSE);
    Require(route(181), "do not synthesize cancel when Back is disabled");
    EnableWindow(back, TRUE);
    key.lParam = 0x40000001;
    Require(route(182) && !result, "holding Escape does not dismiss the abort prompt");
    key.lParam = 1;
    Require(route(182) && result == DialogEscape::BackToOptions, "abort goes up one level without resuming");
    result = 2;
    Require(route(182) && result == 2, "late Escape cannot overwrite an explicit action");
    MSG command{};
    auto pending = [&] { return PeekMessage(&command, dialog, WM_COMMAND, WM_COMMAND, PM_REMOVE); };
    Require(!pending(), "ignored presses and abort generate no queued button actions");
    HWND ok = button(1059);
    HWND resume = button(1653);
    for (int id : {115, 268, 255, 163, 181, 183, 184, 692, 693, 3002, 3003}) {
        HWND expected = id == 255 ? resume : id == 115 || id == 268 ? ok : back;
        key.hwnd = id == 163 ? main : expected;
        Require(route(id) && pending() && command.hwnd == dialog &&
                command.wParam == MAKEWPARAM(GetDlgCtrlID(expected), BN_CLICKED) &&
                command.lParam == reinterpret_cast<LPARAM>(expected) && !pending(),
                "one real Back command from child or main-window focus");
    }
    Require(DestroyWindow(dialog), "destroy the Escape test dialog");
}
#endif

void Check_Dialog(State& state, UINT message, WPARAM command, INT_PTR expected)
{
    struct alignas(DWORD) {
        DLGTEMPLATE dialog;
        WORD menu, windowClass, title;
    } layout{};
    layout.dialog.style = WS_POPUP | WS_CAPTION | WS_SYSMENU;
    layout.dialog.cx = 40;
    layout.dialog.cy = 20;

    state = {};
    HWND dialog = DialogData::Create_With_Context(GetModuleHandle(nullptr), &layout.dialog, nullptr,
        Test_Proc, reinterpret_cast<LPARAM>(&state.result), &state);
    Require(dialog != nullptr, "create a hidden modeless dialog");
#ifdef _WIN64
    if (message == WM_CLOSE) {
        HWND leave = CreateWindowExW(0, L"BUTTON", L"Leave", WS_CHILD | WS_VISIBLE | WS_TABSTOP,
            0, 0, 20, 12, dialog, reinterpret_cast<HMENU>(IDCANCEL), GetModuleHandle(nullptr), nullptr);
        Require(leave != nullptr, "create the leave button");
        SetFocus(leave);
        Require(GetFocus() == leave, "set the initial focus on leave");
        DialogData::Defocus_Initial_Cancel(dialog);
        Require(GetFocus() == nullptr, "clear automatic focus on leave");
        SetFocus(leave);
        SendMessage(leave, BM_CLICK, 0, 0);
        Require(state.result == -1, "an explicit leave command remains available");
        state.result = 0;
    }
#endif
    const bool received = state.receivedParameter && DialogData::Context<State>(dialog) == &state;
    const bool storedProcedure = WindowData::Read_Pointer<DLGPROC>(dialog, DWLP_DLGPROC) == Test_Proc;
    SendMessage(dialog, message, command, 0);
    const auto result = SendMessage(dialog, readResult, 0, 0);
    const bool destroyed = DestroyWindow(dialog);
    Require(received && storedProcedure, "initialize the dialog with its full context and argument");
    Require(result == expected && state.result == expected, "return the expected confirm or cancel result");
    Require(destroyed && !IsWindow(dialog), "destroy the dialog");
}

} // namespace

int main()
{
    try {
#ifdef _WIN64
        Check_Escape();
#endif
        State_Memory memory;
        auto* state = new (memory.address) State{};
        Check_Dialog(*state, WM_COMMAND, MAKEWPARAM(IDOK, BN_CLICKED), reinterpret_cast<INT_PTR>(state));
        Check_Dialog(*state, WM_COMMAND, MAKEWPARAM(IDCANCEL, BN_CLICKED), -1);
        Check_Dialog(*state, WM_CLOSE, 0, -1);
        Check_Dialog(*state, WM_COMMAND, MAKEWPARAM(IDOK, BN_CLICKED), reinterpret_cast<INT_PTR>(state));
    } catch (const std::exception& error) {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
    std::puts("dialog initialization, confirm, cancel and close checks passed");
}
