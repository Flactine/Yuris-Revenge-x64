// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "window_data.h"

namespace DialogData {

template<class T>
T* Context(HWND window)
{
    return WindowData::Read_Pointer<T*>(window, DWLP_USER);
}

inline bool Handle_Close_Command(HWND window, UINT message, WPARAM wparam, WORD cancelCommand)
{
    const bool remapCancel = message == WM_COMMAND && LOWORD(wparam) == IDCANCEL && cancelCommand != IDCANCEL;
    if (message != WM_CLOSE && !remapCancel) return false;

    SendMessage(window, WM_COMMAND, MAKEWPARAM(cancelCommand, BN_CLICKED), 0);
    return true;
}

#ifdef _WIN64
// A newly shown wait dialog may inherit Space intended for the battlefield.
// Move focus only once and only if Windows selected Leave automatically.
inline void Defocus_Initial_Cancel(HWND dialog)
{
    HWND cancel = GetDlgItem(dialog, IDCANCEL);
    if (cancel && GetFocus() == cancel) SetFocus(nullptr);
}
#endif

struct Dialog_Start {
    DLGPROC procedure;
    LPARAM parameter;
    void* context;
    bool installed = false;
};

inline INT_PTR CALLBACK Initialize_Context(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message != WM_INITDIALOG) return FALSE;

    auto& start = *reinterpret_cast<Dialog_Start*>(lparam);
    SetLastError(ERROR_SUCCESS);
    if (!WindowData::Write_Pointer(window, DWLP_USER, start.context) && GetLastError() != ERROR_SUCCESS)
        return FALSE;
    if (!WindowData::Write_Pointer(window, DWLP_DLGPROC, start.procedure))
        return FALSE;

    start.installed = true;
    return start.procedure(window, message, wparam, start.parameter);
}

inline HWND Create_With_Context(HINSTANCE instance, LPCDLGTEMPLATE layout, HWND parent, DLGPROC procedure,
                               LPARAM parameter, void* context)
{
    Dialog_Start start{procedure, parameter, context};
    const auto dialog = CreateDialogIndirectParam(instance, layout, parent, Initialize_Context,
                                                  reinterpret_cast<LPARAM>(&start));
    if (dialog && !start.installed) {
        DestroyWindow(dialog);
        return nullptr;
    }
    return dialog;
}

} // namespace DialogData

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
namespace UI {
HWND __fastcall BeginDialogWithContext(int resource, DLGPROC proc, int param, void* context);
INT_PTR __fastcall StandardDialogProc(HWND window, UINT message, WPARAM wparam, LPARAM lparam);
}
INT_PTR __fastcall FUN_0060D380(int resource, DLGPROC proc, bool focus);
#endif
