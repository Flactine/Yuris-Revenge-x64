// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ui_tutorial.h"
#include "ui_tutorial_paint.h"

namespace YR::Tutorial {
struct Scene {
    HWND window{},dialog{};
    int dialogId{};
    Box screen{};
    bool focused{},loading{},movie{},battle{},repair{},sell{};
    Control (*lookup)(const Target&,Box){};
    PopupFor popup{};
};

class Guide {
    Config cfg;
    State state;
    Canvas image;
    Input input;
    HWND owner{},top{},origin{};
    int lastStep{-1},page{},lastPage{-1};
    Box lastScreen{}, lastRing{};
    bool lastMissing{},automatic{},keyHeld{};
    bool wasLoading{},published{},inBattle{};
    void set(int index);
    void advance();
    void hide();
    Caption caption(const Step&,bool missing) const;
    bool eligible(const Scene&,const Target&) const;
public:
    // Configuration is immutable while a step is watched.
    void configure(Config value);
    void stop() noexcept;
    Display::BattleHudView prepare(const Scene& scene);
    bool mouse(const Scene&,UINT message,POINT point);
    bool key(const Scene&,UINT message,UINT vk,bool chord,bool repeated);
    int shortcut() const { return VK_F1+cfg.shortcut-1; }
    int index() const { return state.index; }
    bool observing() const { return automatic || state.index>=0 || Input::takes(input.captured); }
    const Canvas& canvas() const { return image; }
    const Input& controls() const { return input; }
};
} // namespace YR::Tutorial
