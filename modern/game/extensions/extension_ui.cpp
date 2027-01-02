// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "geometry.h"
#include "extension_ui.h"
#include "heading.h"
#include "../ui_controls.h"
#include "tooltip_ui.h"
#include "collection_ui.h"
#include "banners.h"
#include "game/extensions/yard_ui.h"
#include "game/extensions/client_presentation.h"
#include "service_lookup.h"
#include "companion_ui.h"
#include "presentation_policy.h"
#include "cinema.h"
#include "selected_display.h"
#include "yrpp_b2_labels.inc"
#include "yrpp_b2_widget.inc"
#include "production_lines.h"
#include "upgrade_work.h"
#include "building.h"
#include "builtype.h"
#include "sw_sidebar.h"
#include "globals.h"
#include "game/common_house.h"
#include "_map.h"
#include "_keyboar.h"
#include "_rect.h"
#include "rect.h"
#include "planning.h"
#include "_surface.h"
#include "_tactica.h"
#include "keyboard.h"
#include "map.h"
#include "dsurface.h"
#include "tactical.h"
#include "game/battlefield_camera.h"
#include "game/battle_capture.h"
#include "game/hud_input.h"
#include "display/battle_presentation.h"
#include "game/ares_ui.h"
#include "game/extensions/cameo_fallback.h"
#include "factory.h"
#include "conquer.h"
#include "draw.h"
#include "dialog.h"
#include "shapeset.h"
#include "_convert.h"
#include "color.hh"
#include <algorithm>
#include <cmath>
#include "game/sidebar_scale.h"
#include "game/ui_tutorial.h"
#include "game/ui_tutorial_layout.h"
#include "bitfont.h"
#include "bsurface.h"
#include <memory>
#undef DrawText

extern bool GameInFocus;
#include "session.h"
#include "protocol_panel.inc"
#include "platform_menu.inc"
#include "line_cards.inc"
#include "upgrade_cards.inc"
#include "observer_sidebar.inc"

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
    if (auto* peer = Presentation::Companion(hud)) return peer;
    return Lookup<KaleidoscopeHudV1>("Kaleidoscope.HUD", 1);
}
enum class Panel { None, Selected, Special, Lines, Observer, Choices, Upgrade, Widget, Platform, Collection };
Panel captured[2]{};
struct TipAudience {
    YR::Display::BattleCapture::InputStamp input{};
    std::uint64_t services{};
    int player{};
    bool painted{}, observer{};
} tipAudience;
bool Visible()
{
    if (!GameActive || !ScenarioActive || !TacticalActive || !TacticalMap || !PlayerPtr ||
        !Map.IsSidebarActive || Debug_Map || CinemaFrame.hide_hud) return false;
    auto* peer = Companion();
    return !peer || !peer->hidden || !peer->hidden(peer->context);
}
}
bool UIInteractive() { return GameInFocus && !SpecialDialog && !UserInputLocked && Visible(); }
bool ProtocolPanelOpen() { return Choices::s.open && Choices::s.visible && Visible(); }

int YardSkin(int fallback)
{
    auto* p = Companion();
    int32_t side = -1;
    return p && p->skin && p->skin(p->context, &side) && side >= 0 ? Yard::Effective(side) : fallback;
}
bool ProtocolStatus(int* points, int* progress)
{
    auto* p = Companion();
    if (Counters::Active(YR_CT_PANEL)) {
        if (!Choices::Status(points,progress)) return false;
        // Prefer the companion's matching snapshot. Older providers have
        // no HUD hooks and keep using the host's read-only view.
        if (p && p->open_protocol && p->protocol_status && !Client::Visual(YR_UI_PROTOCOL_SOURCE,0,1))
            p->protocol_status(p->context,points,progress);
        return true;
    }
    return p && p->open_protocol && p->protocol_status && p->protocol_status(p->context,points,progress);
}
bool OpenProtocol()
{
    auto* p = Companion();
    if (Counters::Active(YR_CT_PANEL)) {
        if (!Choices::Status(nullptr,nullptr)) return false;
        if (p && p->protocol_status && p->open_protocol && !Client::Visual(YR_UI_PROTOCOL_SOURCE,0,1) &&
            p->open_protocol(p->context)) return true;
        return Choices::Open();
    }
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
    if (const auto* target=YR::Tutorial::observed.wanted;
        target && slot<YR::Display::BattleHud::Capacity && YR::Tutorial::HudSlot(target->kind)==slot)
        YR::Tutorial::Mark(target->kind,{x,y,width,height});
    if (slot == 6 || slot == 8 || slot == 9) {
        if (auto* dst = HudSurface()) Yard::Decorate(*dst, x, y, width, height);
    }
    if (SeparateHud()) YR::Display::Publish_Battle_Hud(x, y, width, height, slot);
    else if (TacticalMap) {
        Rect r = Intersect(Rect(x,y,width,height), TacticalRect);
        if (r.Is_Valid()) TacticalMap->Register_Dirty_Area(r - TacticalRect.TopLeft, false);
    }
}
namespace {
using BattleLayer=YR::Display::BattleHud;
constexpr unsigned balanceMask=(1u<<BattleLayer::BalanceSlot)|(1u<<BattleLayer::SidebarBalanceSlot);
struct DirtyBalance {
    Rect area{0,0,0,0};
    void include(const Rect& r) {
        if (!area.Is_Valid()) {area=r;return;}
        const int x=(std::min)(area.X,r.X), y=(std::min)(area.Y,r.Y);
        area=Rect(x,y,(std::max)(area.X+area.Width,r.X+r.Width)-x,(std::max)(area.Y+area.Height,r.Y+r.Height)-y);
    }
    void publish(unsigned slot) const {
        if (area.Is_Valid()) PublishHud(area.X,area.Y,area.Width,area.Height,slot);
    }
};
// A native composite can be narrower than the screen. Keep sidebar rows
// off the tactical surface, including at 100% zoom. Reuse only pixels,
// never balances or owner pointers. Clear the previous dirty bounds once.
struct BalanceStrip {
    std::unique_ptr<BSurface> image;
    Rect dirty{0,0,0,0};
    bool begin(int width,int height) noexcept {
        if (width<=0 || height<=0) return false;
        if (!image || image->Get_Width()!=width || image->Get_Height()!=height) {
            try { image=std::make_unique<BSurface>(width,height,2); }
            catch (...) { return false; }
            dirty=image->Get_Rect();
        }
        if (dirty.Is_Valid()) image->Fill_Rect(dirty,0xf81f);
        dirty=Rect(0,0,0,0);
        return true;
    }
};
struct BalanceCanvas {
    Surface& surface;
    YR_BalanceStyleV1 style{};
    DirtyBalance field{},side{};
    BalanceStrip* strip{};
    int origin{};
    void publishSide() const {
        const auto r=side.area;
        if (!strip || !r.Is_Valid()) return;
        strip->dirty=r;
        auto& src=*strip->image;
        const auto* data=static_cast<const unsigned short*>(src.Lock(r.Top_Left()));
        YR::Display::Set_Battle_Hud(data,src.Stride(),
            {origin+r.X,r.Y,origin+r.X+r.Width,r.Y+r.Height},BattleLayer::SidebarBalanceSlot);
        src.Unlock();
    }
    static void __cdecl line(void* ctx,const char*,const char*,double limit,double amount) {
        auto& canvas=*static_cast<BalanceCanvas*>(ctx);
        const auto& s=canvas.style;
        if (!s.title || !std::isfinite(limit) || !std::isfinite(amount)) return;
        const auto dx=std::clamp(s.x,-32768,32768),dy=std::clamp(s.y,-32768,32768);
        const int sw=YR::Display::Sidebar_Screen_Width();
        Rect box(TacticalRect.X,TacticalRect.Y,HudWidth(),TacticalRect.Height);
        if (s.sidebar) {
            if (YR::Display::Floating_Radar()) {
                const auto& radar=YR::Display::floatingRadar;
                if (radar.hidden) return;
                const auto& grid=YR::Display::buildGrid;
                const int left=grid.columns && grid.width>0 ? (std::min)(radar.left,grid.left) : radar.left;
                box=Rect(left,0,radar.left+radar.width-left,HudHeight());
            } else {
                box=Rect(YR::Display::Sidebar_Screen_Left(),0,sw,HudHeight());
            }
            if (!canvas.strip) {
                static thread_local BalanceStrip rows;
                if (!rows.begin(box.Width,box.Height)) return;
                canvas.strip=&rows;
                canvas.origin=box.X;
            }
            box.X=0;
        }
        const int x=box.X+(s.sidebar==2 ? (box.Width-168)/2 : 0)+
            (s.sidebar?YR::Display::Sidebar_To_Screen(dx):dx);
        const int y=box.Y+(s.sidebar?YR::Display::Sidebar_To_Screen(dy):dy);
        Surface& dst=s.sidebar ? static_cast<Surface&>(*canvas.strip->image) : canvas.surface;
        const Rect area=Intersect(Rect(x,y,168,16),Intersect(box,dst.Get_Rect()));
        if (!area.Is_Valid()) return;
        dst.Fill_Rect(area,Choices::Color(0x141814));
        wchar_t text[160]{};
        _snwprintf_s(text,_countof(text),_TRUNCATE,L"%.120ls %.8g",s.title,amount);
        const Point2D pt(x-area.X,y-area.Y);
        Simple_Text_Print_Wide(text,&dst,&area,&pt,Choices::Color(int(s.color&0xffffff)),TBLACK,TPF_8POINT,1);
        if (s.bar && limit>0) {
            const int width=(std::min)(120,box.X+box.Width-x);
            const auto bar=Intersect(area,Rect(x,y+12,width,3));
            if (bar.Is_Valid()) {
                dst.Fill_Rect(bar,Choices::Color(0x373737));
                const int progress=int(width*std::clamp(amount/limit,0.,1.));
                const auto filled=Intersect(bar,Rect(x,y+12,progress,3));
                if (filled.Is_Valid()) dst.Fill_Rect(filled,Choices::Color(0x64c878));
            }
        }
        (s.sidebar?canvas.side:canvas.field).include(area);
    }
};
void DrawBalances() {
    if (!Counters::Active(YR_CT_BALANCE) || PlayerPtr->IsDefeated) return;
    auto* surface=HudSurface();
    if (!surface) return;
    BalanceCanvas canvas{*surface};
    YR_BalanceViewV1 view{{sizeof(view),&canvas,BalanceCanvas::line},&canvas.style};
    Counters::Run(YR_CT_BALANCE,PlayerPtr,nullptr,nullptr,nullptr,0,nullptr,nullptr,
        -1,-1,nullptr,nullptr,nullptr,nullptr,nullptr,1.,&view.base);
    canvas.field.publish(BattleLayer::BalanceSlot);
    canvas.publishSide();
}
}
#include "controls_hud.inc"
void DrawUI()
{
    tipAudience.painted = false;
    YR::Display::battleHud.mask &= ~(balanceMask | (1u<<BattleLayer::ControlSlot) | (1u<<BattleLayer::UniqueSlot) |
        (1u<<BattleLayer::CollectionSlot));
    UpgradeCards::Hide();
    Banners::Draw();
    if (!Visible()) { CancelUIInput(); ObserverCards::Hide(); LineCards::Hide(); return; }
    const auto input = YR::Display::battleCapture.Input();
    const auto services = ServiceRevision();
    const int viewer = PlayerPtr->ID;
    SWBar::Draw();
    SelectedDisplay::UniqueDraw(BattleLayer::UniqueSlot);
    SelectedDisplay::Draw();
    // Local production controls and spectator cards share one HUD slot.
    const bool observer = ObserverCards::Draw();
    if (!observer) {
        UpgradeCards::Draw();
        DrawBalances();
        LineCards::Draw();
        if (Choices::s.open) { DrawWidgets(); Choices::Draw(); }
        else { Choices::Draw(); DrawWidgets(); }
    } else DrawWidgets();
    if (!observer) {
        PlatformMenu::Draw();
        Collections::Draw();
    } else Collections::Cancel();
    tipAudience = {input, services, viewer, true, observer};
}
void CancelUIInput()
{
    tipAudience.painted = false;
    Choices::Tree::Cancel();
    captured[0] = captured[1] = Panel::None;
    SelectedDisplay::CancelInput();
    SWBar::CancelInput();
    Collections::Cancel();
}
void ResetUI()
{
    if (auto* s=GameModule().Widgets()) s->Clear();
    UpgradeCards::inputs.Reset();
    Choices::inputs.Reset();
    PlatformMenu::inputs.Reset();
    ObserverCards::inputs.Reset();
    UpgradeCards::Hide();
    CancelUIInput();
    Choices::Reset();
    PlatformMenu::Close();
    SelectedDisplay::Reset();
    SWBar::Reset();
    ObserverCards::Hide();
    LineCards::Reset();
    YR::Display::battleHud.mask &= ~(balanceMask | (1u<<BattleLayer::ControlSlot) | (1u<<BattleLayer::UniqueSlot) | (1u<<6) | (1u<<8) | (1u<<9));
}
void SelectionChanged() {
    PlanningNodeClass::HoverDirty = true;
    UpgradeCards::Hide();
    SelectedDisplay::Changed();
    Lines::SelectionChanged();
    Heading::FormationSelectionChanged();
}
void SupersChanged() { SWBar::Changed(); }

bool UIBlocksBattleTip(int x, int y)
{
    // Do not call UIInteractive/Visible here: companion visibility can enter
    // a DLL. Reuse the visibility decision made by the HUD draw instead.
    if (!tipAudience.painted || !GameInFocus || SpecialDialog || UserInputLocked ||
        !GameActive || !ScenarioActive || !TacticalActive || !TacticalMap || !PlayerPtr ||
        !Map.IsSidebarActive || Debug_Map || CinemaFrame.hide_hud) return false;
    if (tipAudience.player != PlayerPtr->ID || tipAudience.services != ServiceRevision() ||
        !YR::Display::battleCapture.Accepts(tipAudience.input)) return false;
    // Only local geometry and existing hit results. Never prepare a panel,
    // fire input, walk widgets or enter a provider a second time here.
    if (tipAudience.observer ? ObserverCards::Hit(x,y) :
        (PlatformMenuOpen() || Choices::Hit(x,y) || UpgradeCards::Hit(x,y) || LineCards::PaintedHit(x,y))) return true;
    if (Collections::Hit(x,y) || SelectedDisplay::BlocksBattleTip(x,y) || SWBar::BlocksBattleTip(x,y)) return true;
    const auto* widgets = GameModule().Widgets();
    return widgets && widgets->BlocksTip(VisibleRect.Width,HudHeight(),x,y,
        x>=TacticalRect.X && x<TacticalRect.X+TacticalRect.Width &&
        y>=TacticalRect.Y && y<TacticalRect.Y+TacticalRect.Height);
}

bool UIModalShown() noexcept
{
    const auto* choices=Choices::inputs.Shown();
    return PlatformMenu::inputs.Shown() || (choices && choices->open);
}

bool UIWheel(int x, int y, bool up)
{
    const YR::Display::HudEvent event;
    if (!YR::Display::battleCapture.InputReady()) return true;
    if (!UIInteractive()) return !event.Current() || UIModalShown();
    if (!event.Current() || PlatformMenu::inputs.Shown()) return true;
    if (Choices::TreeShown()) return Choices::Wheel(up);
    if (Collections::Hit(x,y)) return true;
    return Battle::Labels::Pointer(x,y,up ? 1 : -1) || !event.Current() ||
        WidgetInput(x,y,0) || Choices::Wheel(up) || ObserverCards::Wheel(x,y,up) ||
        LineCards::Wheel(x,y,up) || SelectedDisplay::Input(x,y,up ? 5 : 6,false,false) ||
        !event.Current() || SWBar::Hit(x,y);
}
bool UIInput(unsigned key, int x, int y, bool* overSWBar)
{
    if (overSWBar) *overSWBar = false;
    const auto code = key & 0xff;
    if (key && code != KN_LMOUSE && code != KN_RMOUSE) return false;
    const YR::Display::HudEvent event;
    if (!YR::Display::battleCapture.InputReady() || !UIInteractive() || !event.Current()) {
        const bool consume = !event.Current() || UIModalShown();
        CancelUIInput();
        return consume;
    }
    if (!key) {
        if (PlatformMenu::Pointer(x,y,0)) return true;
        if (Choices::TreeShown()) {Choices::Tree::Move(x,y);return true;}
        if (Collections::Hit(x,y)) return true;
        Battle::Labels::Pointer(x,y,0);
        if (!event.Current() || WidgetInput(x,y,0) || Choices::InputHit(x,y) ||
            ObserverCards::InputHit(x,y) || UpgradeCards::InputHit(x,y)) return true;
        const bool selected = SelectedDisplay::Input(x,y,0,false,false);
        if (captured[0] != Panel::None || captured[1] != Panel::None || LineCards::Hit(x,y) ||
            selected || !event.Current()) return true;
        const bool hit = SWBar::Hit(x,y);
        if (overSWBar) *overSWBar = hit;
        return hit;
    }
    const int i = code == KN_RMOUSE;
    const bool down = !(key & KN_RLSE_BIT);
    auto& owner = captured[i];
    if (!down) {
        const auto panel = owner;
        owner = Panel::None;
        if (panel == Panel::Choices && !i) {
            if (Choices::TreeShown()) Choices::Tree::Release(x,y);
            else Choices::Tree::Cancel();
        }
        if (panel == Panel::Widget) Battle::Widget::Release(x,y,i+1);
        if (panel == Panel::Selected) SelectedDisplay::Input(x,y,2+i*2,false,false);
        if (panel == Panel::Special) SWBar::Mouse(x,y,i+1,false);
        return panel != Panel::None;
    }
    if (PlatformMenu::Pointer(x,y,i+1)) owner=Panel::Platform;
    else if (Choices::TreeShown() && Choices::Mouse(x,y,i == 0)) owner=Panel::Choices;
    else if (Collections::Press(x,y,i!=0,Keyboard->Down(KN_LSHIFT) || Keyboard->Down(KN_RSHIFT))) owner=Panel::Collection;
    else if (WidgetInput(x,y,i+1)) owner=Panel::Widget;
    else if (Choices::Mouse(x,y,i == 0)) owner=Panel::Choices;
    else if (ObserverCards::Mouse(x,y,i == 0)) owner = Panel::Observer;
    else if (LineCards::Mouse(x,y,i == 0)) owner = Panel::Lines;
    else if (UpgradeCards::Mouse(x,y,i!=0)) owner = Panel::Upgrade;
    else if (SelectedDisplay::Input(x,y,1+i*2,Keyboard->Down(KN_LSHIFT),Keyboard->Down(KN_LCTRL)))
        owner = Panel::Selected;
    else if (event.Current() && SWBar::Mouse(x,y,i+1,true)) owner = Panel::Special;
    else owner = Panel::None;
    if (!event.Current()) { CancelUIInput(); return true; }
    return owner != Panel::None;
}
}
