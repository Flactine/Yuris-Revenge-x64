// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <windows.h>
#include <imm.h>
#include <cstdint>

namespace WindowPresentation {
// No borrowed service pointer or HIMC survives a frame. IMM may recreate its
// windows when composition starts even though the caret did not move.
struct ChatImeSession {
    bool pending{true};
    std::uint64_t revision{};

    void Invalidate() noexcept { pending = true; }
    void Message(UINT message, WPARAM param) noexcept {
        switch (message) {
        case WM_SETFOCUS: case WM_KILLFOCUS: case WM_IME_SETCONTEXT:
        case WM_INPUTLANGCHANGE: case WM_IME_STARTCOMPOSITION:
        case WM_SIZE: case WM_DPICHANGED:
            Invalidate();
            break;
        case WM_IME_NOTIFY:
            if (param == IMN_OPENCANDIDATE) Invalidate();
            break;
        }
    }
    bool Begin(std::uint64_t current) noexcept {
        if (!pending && current == revision) return false;
        pending = false;
        revision = current;
        return true;
    }
};
inline ChatImeSession chatIme;
}
