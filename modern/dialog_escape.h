// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "dialog_data.h"
#include "game/common_input.h"

namespace DialogEscape {

constexpr int AbortMission = 182;
// Abort_Dialog returns 1 for Resume and 2..5 for match actions.
constexpr int BackToOptions = 6;

constexpr WORD BackButton(int resource)
{
    switch (resource) {
    case 115:  // Diplomacy
    case 268:  // Briefing
        return 1059;
    case 255:  // Internet options
        return 1653;
    case 163:  // Hotkeys
    case 181:  // Single-player options
    case AbortMission:
    case 183:  // Load
    case 184:  // Sound
    case 692:  // Save
    case 693:  // Delete
    case 3002: // Multiplayer options
    case 3003: // Game controls
        return 1670;
    default:
        return 0;
    }
}

// Only the top game dialog owns this press. Focus can temporarily return to
// the main window while a nested dialog is being shown or closed.
inline bool Route(const MSG& msg, HWND main, HWND dialog, int resource)
{
    const WORD id = BackButton(resource);
    if (!id || !dialog || msg.message != WM_KEYDOWN || msg.wParam != VK_ESCAPE ||
        (msg.hwnd != main && msg.hwnd != dialog && !IsChild(dialog, msg.hwnd)) ||
        !IsWindowVisible(dialog) || !IsWindowEnabled(dialog)) return false;

    // A held key must not continue into a parent dialog, even one with Cancel.
    if (!YR::Common::InitialKeyPress(msg.lParam)) return true;
    HWND cancel = GetDlgItem(dialog, IDCANCEL);
    if (cancel && IsWindowVisible(cancel) && IsWindowEnabled(cancel)) return false;
    HWND back = GetDlgItem(dialog, id);
    if (!back) return false;
    // IsDialogMessage would otherwise generate IDCANCEL, bypassing a disabled Back.
    if (!IsWindowVisible(back) || !IsWindowEnabled(back)) return true;

    if (resource == AbortMission) {
        // The visible Resume button leaves both menus. Escape goes up one level.
        auto* result = DialogData::Context<int>(dialog);
        if (!result) return false;
        if (!*result) *result = BackToOptions;
        return true;
    }

    // The button handler may open a nested dialog. Defer to the existing pump.
    return PostMessage(dialog, WM_COMMAND, MAKEWPARAM(id, BN_CLICKED), reinterpret_cast<LPARAM>(back)) != FALSE;
}

} // namespace DialogEscape
