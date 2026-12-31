// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "geometry.h"
#include "ui_tutorial_runtime.h"
#include "ui_tutorial_layout.h"
#include "display/game_display.h"
#include "dbgprint.h"
#include "globals.h"
#include "_map.h"
#include "map.h"
#include "windlg.h"

extern bool GameInFocus;
namespace OwnerDraw { HWND Active_Combo_Popup(HWND) noexcept; }

namespace YR::Tutorial {
namespace {
Guide guide;
bool loading{},movie{};
HWND mainWindow{};

Control lookup(const Target& t,Box screen) {
    using namespace YR::Display;
    using Hud=BattleHud;
    if(t.kind>=Kind::Sidebar&&t.kind<=Kind::Cameo){
        Control out{};
        out.rect=SidebarTarget(t,screen,out.enabled);
        return out;
    }
    Box result=observed.ambiguous?Box{}:observed.drawn;
    const unsigned slot=HudSlot(t.kind);
    const auto& frame=Frame_Layout();
    switch(t.kind){
    case Kind::Battle:
        result=RectangleOf(frame.logicalWorld);
        if(!result)result=screen;
        break;
    case Kind::SelectedHealth:result=World(result,frame,screen);break;
    default:break;
    }
    if(!result&&t.kind!=Kind::Lines&&slot<Hud::Capacity&&(battleHud.mask&(1u<<slot)))
        result=RectangleOf(battleHud.layers[slot].bounds);
    return {result,0,false,true};
}

Scene scene() {
    const bool battle=GameActive&&ScenarioActive&&TacticalActive&&!loading&&!movie;
    HWND top=WS_Top_Window();
    return {mainWindow,top,top?WS_Top_Window_ID():0,{},GameInFocus,loading,movie,battle,
        battle&&Map.IsRepairMode,battle&&Map.IsSellMode,lookup,OwnerDraw::Active_Combo_Popup};
}
Display::BattleHudView prepare(HWND window,SIZE last,bool isLoading,bool isMovie) noexcept {
    mainWindow=window;
    loading=isLoading;movie=isMovie;
    if(!guide.observing())return {};
    try {
        auto s=scene();
        s.screen={0,0,int(last.cx),int(last.cy)};
        return guide.prepare(s);
    }catch(...){
        guide.stop();
        return {};
    }
}
bool message(const MSG& msg) noexcept {
    const UINT m=msg.message;
    if(m!=WM_LBUTTONDOWN&&m!=WM_LBUTTONDBLCLK&&m!=WM_LBUTTONUP&&m!=WM_KEYDOWN&&m!=WM_KEYUP)return false;
    if(m==WM_KEYDOWN||m==WM_KEYUP) {
        if(msg.wParam!=guide.shortcut())return false;
    }else if(!guide.observing())return false;
    if(!mainWindow||!msg.hwnd||(msg.hwnd!=mainWindow&&!IsChild(mainWindow,msg.hwnd)))return false;
    try {
        const auto s=scene();
        const int previous=guide.index();
        bool consumed=false;
        if(m==WM_KEYDOWN||m==WM_KEYUP){
            bool chord=(GetKeyState(VK_CONTROL)&0x8000)&&(GetKeyState(VK_SHIFT)&0x8000)&&!(GetKeyState(VK_MENU)&0x8000);
            consumed=guide.key(s,m,UINT(msg.wParam),chord,(msg.lParam&(1u<<30))!=0);
        }else{
            POINT p=msg.pt;
            if(!WindowPresentation::GameWindow.Map_Hover_Point(mainWindow,p))p={-1,-1};
            consumed=guide.mouse(s,m,p);
        }
        if(consumed||previous!=guide.index())Display::Request_Cursor_Present();
        return consumed;
    }catch(...){
        guide.stop();return false;
    }
}
}
void Initialize(const wchar_t* path) noexcept {
    Display::prepareTutorial=nullptr;
    route=nullptr;
    guide.stop();
    if(!path||GetFileAttributesW(path)==INVALID_FILE_ATTRIBUTES)return;
    try {
        Config cfg;unsigned line{};
        if(!Load(path,cfg,line)){
            DebugString("UITutorial.ini: invalid file at line %u. Tutorial disabled.\n",line);
            return;
        }
        if(!cfg.enabled)return;
        DebugString("UITutorial.ini: %u steps, Ctrl+Shift+F%d\n",unsigned(cfg.steps.size()),cfg.shortcut);
        guide.configure(std::move(cfg));
        route=message;
        Display::prepareTutorial=prepare;
    }catch(...){
        DebugString("UITutorial.ini: could not initialize. Tutorial disabled.\n");
    }
}
} // namespace YR::Tutorial
