// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>

// Private to present_queue_check and its companion DLL, never an engine service.
struct FrameObserverProbe {
    static constexpr const char* Name = "test.frame_observer";
    using Read = void (__cdecl *)(void*, std::uint32_t);
    void (__cdecl *bind)(Read, void*);
};
