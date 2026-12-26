// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
class CommandClass;
namespace GameExtensions::Distribution {
// Client-only state, reset on rule rebinding. Only standard unit orders
// enter the simulation; the shortcut and voice cues never do.
struct Settings {
    bool enabled{},allies{},enemies{},wheel{},changeSpread{},changeFilter{},held{};
    int spread=2,filter=2,start=-1,end=-1,add=-1;
};
inline Settings mode;
inline const CommandClass* holdCommand{};
bool Poll();
bool Scroll(int delta);
}
