// SPDX-License-Identifier: GPL-3.0-or-later
#include "dialog_data.h"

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
