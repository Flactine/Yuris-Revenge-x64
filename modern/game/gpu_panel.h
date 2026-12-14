// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "game/gpu_hud_shape.h"
#include "game/sidebar_scale.h"

namespace YR::Display {

// The first gadget pass can paint buttons before Render starts the tactical
// frame. A successful sidebar copy takes ownership of this input artwork.
class SidebarInputScope {
public:
    explicit SidebarInputScope(bool eligible);
    ~SidebarInputScope();
    SidebarInputScope(const SidebarInputScope&) = delete;
    SidebarInputScope& operator=(const SidebarInputScope&) = delete;
};

bool Try_Queue_Input_Button(Surface& target, ConvertClass& convert, const ShapeSet* shape, int frame,
    const Point2D& point, const Rect& window);

class SidebarPanelScope {
public:
    // Match the 60 on-screen SelectButton positions per strip. Production
    // updates only touch the specific visible slot chosen by Draw_It.
    enum Part : unsigned { Credits, Head, Body, Tabs, Observer, CommandBar, TacticalMarker, Tooltip, FirstCameo,
        InputButtons = FirstCameo + SidebarCameoHudSlots, Count };
    static Part Cameo(unsigned position) { return static_cast<Part>(FirstCameo + position % SidebarCameoHudSlots); }
    explicit SidebarPanelScope(Part part) : previous(current), part(part) { current = this; }
    ~SidebarPanelScope() { current = previous; }
    SidebarPanelScope(const SidebarPanelScope&) = delete;
    SidebarPanelScope& operator=(const SidebarPanelScope&) = delete;

    static inline thread_local SidebarPanelScope* current = nullptr;
    SidebarPanelScope* previous;
    Part part;
    bool started = false;
};

bool Try_Queue_Panel_Art(Surface& target, ConvertClass& convert, const ShapeSet* shape, int frame,
    const Point2D& point, const Rect& window, ShapeFlags_Type flags);
bool Try_Queue_Panel_Image(Surface& target, const Surface& image, Rect dest, bool transparent);
bool Try_Queue_Cameo_Backdrop(Surface& target, Rect box);

} // namespace YR::Display
