// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>

namespace YR::Common {
// WM_KEYDOWN / WM_SYSKEYDOWN bit 30 records the previous key state.
constexpr bool InitialKeyPress(std::intptr_t flags) noexcept {
    return !(flags & (1u << 30));
}
}
