// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ui_tutorial_model.h"
#include "display/tutorial_layer.h"
#include <string>

namespace YR::Tutorial {
struct Caption {
    std::wstring speaker, title, body, action, skip, more;
};
struct Canvas {
    // Pixels are owned here; only the display thread borrows a cropped layer.
    std::vector<unsigned short> pixels;
    Display::BattleHud::Layer layers[Display::BattleHud::Capacity]{};
    uint64_t revision{};
    Box card{},next{},skip{},ring{};
    int pages{};
    bool translate(Box screen,Box highlight) noexcept;
    bool paint(Box screen,Box highlight,const Caption& caption,Shape shape,bool button,int page,bool passive=false);
    Display::BattleHudView view(Box screen) const noexcept {
        return {layers,1u<<Display::BattleHud::TutorialSlot,{screen.w,screen.h}};
    }
};
struct Control {
    Box rect{};
    int value{};
    bool sampled{},enabled{};
};
using PopupFor = HWND (*)(HWND) noexcept;
Control Locate(HWND window, HWND dialog, const Target& target, PopupFor popup = nullptr);
std::wstring Wide(View utf8);
bool Load(const wchar_t* path,Config& config,unsigned& line);
} // namespace YR::Tutorial
