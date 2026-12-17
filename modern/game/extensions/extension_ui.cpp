// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "geometry.h"
#include "extension_ui.h"
#include "banners.h"
#include "game/extensions/yard_ui.h"
#include "service_lookup.h"
#include "companion_ui.h"
#include "cinema.h"
#include "selected_display.h"
#include "production_lines.h"
#include "sw_sidebar.h"
#include "globals.h"
#include "game/common_house.h"
#include "_map.h"
#include "_keyboar.h"
#include "_rect.h"
#include "_surface.h"
#include "_tactica.h"
#include "keyboard.h"
#include "map.h"
#include "dsurface.h"
#include "tactical.h"
#include "game/battlefield_camera.h"
#include "display/battle_presentation.h"
#include "game/ares_ui.h"
#include "factory.h"
#include "conquer.h"
#include "draw.h"
#include "dialog.h"
#include "shapeset.h"
#include "_convert.h"
#include "color.hh"
#include <algorithm>

#include "line_cards.inc"

extern bool UserInputLocked, GameInFocus;

namespace GameExtensions {
const void* Service(const char* name, uint32_t version, uint32_t minimum)
{
    return GameModule().FindService(name, version, minimum);
}
uint64_t ServiceRevision() { return GameModule().ServiceRevision(); }

namespace {
const KaleidoscopeHudV1* Companion()
{
    auto* hud = Lookup<PhobosHudV1>("Phobos.HUD", 1);
    return hud && hud->companion ? hud->companion : Lookup<KaleidoscopeHudV1>("Kaleidoscope.HUD", 1);
}
enum class Panel { None, Selected, Special, Lines };
Panel captured[2]{};
bool Visible()
{
    if (!GameActive || !ScenarioActive || !TacticalActive || !TacticalMap || !PlayerPtr ||
        !Map.IsSidebarActive || Debug_Map || CinemaFrame.hide_hud) return false;
    auto* peer = Companion();
    return !peer || !peer->hidden || !peer->hidden(peer->context);
}
}
bool UIInteractive() { return GameInFocus && !SpecialDialog && !UserInputLocked && Visible(); }

int YardSkin(int fallback)
{
    auto* p = Companion();
    int32_t side = -1;
    return p && p->skin && p->skin(p->context, &side) && side >= 0 ? side : fallback;
}
bool ProtocolStatus(int* points, int* progress)
{
    auto* p = Companion();
    return p && p->open_protocol && p->protocol_status && p->protocol_status(p->context, points, progress);
}
bool OpenProtocol()
{
    auto* p = Companion();
    return p && p->open_protocol && p->open_protocol(p->context);
}

bool SeparateHud() { return YR::Display::Battle_Hud_Surface() != nullptr; }
Surface* HudSurface()
{
    if (auto* hud = YR::Display::Battle_Hud_Surface()) return hud;
    return CompositeSurface;
}
int HudWidth() { return YR::Display::Battlefield_Screen_Width(); }
int HudHeight() { return VisibleRect.Height; }
void PublishHud(int x, int y, int width, int height, unsigned slot)
{
    if (slot == 6 || slot == 8 || slot == 9) {
        if (auto* dst = HudSurface()) Yard::Decorate(*dst, x, y, width, height);
    }
    if (SeparateHud()) YR::Display::Publish_Battle_Hud(x, y, width, height, slot);
    else if (TacticalMap) {
        Rect r = Intersect(Rect(x,y,width,height), TacticalRect);
        if (r.Is_Valid()) TacticalMap->Register_Dirty_Area(r - TacticalRect.TopLeft, false);
    }
}
void DrawUI()
{
    Banners::Draw();
    if (!Visible()) { CancelUIInput(); LineCards::Reset(); return; }
    Yard::BeginFrame(GetTickCount(), HudHeight());
    SWBar::Draw();
    SelectedDisplay::Draw();
    LineCards::Draw();
}
void CancelUIInput()
{
    captured[0] = captured[1] = Panel::None;
    SelectedDisplay::CancelInput();
    SWBar::CancelInput();
}
void ResetUI()
{
    CancelUIInput();
    SelectedDisplay::Reset();
    SWBar::Reset();
    LineCards::Reset();
    YR::Display::battleHud.mask &= ~((1u<<6) | (1u<<8) | (1u<<9));
}
void SelectionChanged() {
    SelectedDisplay::Changed();
    Lines::SelectionChanged();
}
void SupersChanged() { SWBar::Changed(); }

bool UIWheel(int x, int y, bool up)
{
    return UIInteractive() && (LineCards::Wheel(x,y,up) || SelectedDisplay::Input(x, y, up ? 5 : 6, false, false) || SWBar::Hit(x, y));
}
bool UIInput(unsigned key, int x, int y)
{
    const auto code = key & 0xff;
    if (key && code != KN_LMOUSE && code != KN_RMOUSE) return false;
    if (!UIInteractive()) { CancelUIInput(); return false; }
    if (!key) {
        const bool selected = SelectedDisplay::Input(x,y,0,false,false);
        return captured[0] != Panel::None || captured[1] != Panel::None || LineCards::Hit(x,y) || selected || SWBar::Hit(x,y);
    }
    const int i = code == KN_RMOUSE;
    const bool down = !(key & KN_RLSE_BIT);
    auto& owner = captured[i];
    if (!down) {
        const auto panel = owner;
        owner = Panel::None;
        if (panel == Panel::Selected) SelectedDisplay::Input(x,y,2+i*2,false,false);
        if (panel == Panel::Special) SWBar::Mouse(x,y,i+1,false);
        return panel != Panel::None;
    }
    if (LineCards::Mouse(x,y,i == 0)) owner = Panel::Lines;
    else if (SelectedDisplay::Input(x,y,1+i*2,Keyboard->Down(KN_LSHIFT),Keyboard->Down(KN_LCTRL)))
        owner = Panel::Selected;
    else if (SWBar::Mouse(x,y,i+1,true)) owner = Panel::Special;
    else owner = Panel::None;
    return owner != Panel::None;
}
}
