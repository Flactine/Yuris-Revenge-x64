// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ui_tutorial_model.h"
#include <windows.h>

// The engine owns one optional, local lesson on the presentation thread.
// Publishers expose only the requested geometry, never game object pointers.
namespace YR::Tutorial {
void Initialize(const wchar_t* path=L"UITutorial.ini") noexcept;
Box SidebarTarget(const Target& target,Box screen,bool& enabled) noexcept;
using Route = bool (*)(const MSG&) noexcept;
inline thread_local Route route{};
inline bool Intercept(const MSG& msg) noexcept { return route && route(msg); }

struct Observation {
    const Target* wanted{};
    Box drawn{};
    std::wstring label;
    unsigned frames{};
    bool ambiguous{};
    int lastSlot{-1};
    bool searched{};
};
inline thread_local Observation observed{};
inline bool Wants(Kind kind) noexcept { return observed.wanted && observed.wanted->kind == kind; }
inline void BeginFrame() noexcept {
    if(!observed.wanted)return;
    observed.drawn={};
    observed.ambiguous=false;
    observed.searched=false;
    if(observed.frames<2)++observed.frames;
}
inline void Mark(Kind kind,Box box) noexcept {
    if(Wants(kind) && box && !observed.drawn)observed.drawn=box;
}
inline void Widget(std::wstring_view label,Box box) noexcept {
    if(!Wants(Kind::Widget)||!box||label!=observed.label)return;
    if(observed.drawn&&observed.drawn!=box)observed.ambiguous=true;
    observed.drawn=box;
}
} // namespace YR::Tutorial
