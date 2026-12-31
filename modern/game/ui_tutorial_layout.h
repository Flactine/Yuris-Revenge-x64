// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ui_tutorial_model.h"
#include "sidebar_scale.h"
#include "display/battle_presentation.h"

namespace YR::Tutorial {
// Compare the requested name with the publisher's slot. Never guess a replay
// bar from slot 11: production line cards borrow the same slot outside replays.
inline constexpr unsigned HudSlot(Kind kind) noexcept {
    using Hud=Display::BattleHud;
    switch(kind) {
    case Kind::SelectedPanel:return 6;
    case Kind::Banner:return 7;
    case Kind::SuperWeapons:return 8;
    case Kind::SuperToggle:return 9;
    case Kind::Lines:return 11; // Only when published from the extension UI.
    case Kind::Protocol:return Hud::ProtocolSlot;
    case Kind::Observer:return Hud::ObserverSlot;
    case Kind::Upgrade:return Hud::UpgradeSlot;
    case Kind::Brief:return Hud::BriefSlot;
    case Kind::Tooltip:return Hud::TooltipSlot;
    case Kind::Subtitle:return Hud::SubtitleSlot;
    case Kind::Platform:return Hud::PlatformSlot;
    case Kind::PlatformSub:return Hud::PlatformSubSlot;
    case Kind::Controls:return Hud::ControlSlot;
    case Kind::Performance:return Hud::PerformanceSlot;
    case Kind::Lighting:return Hud::LightingSlot;
    case Kind::Mission:return Hud::MissionSlot;
    case Kind::Balance:return Hud::BalanceSlot;
    case Kind::SidebarBalance:return Hud::SidebarBalanceSlot;
    case Kind::Unique:return Hud::UniqueSlot;
    case Kind::Cinema:return Hud::CinemaPanelSlot;
    default:return Hud::Capacity;
    }
}
inline int Scale(int value,int dest,int size){
    return size>0?int((int64_t(value)*dest+size/2)/size):0;
}
// Map both edges, not just the size: the build grid has uneven columns and
// the middle radar band may be stretched separately from the command strip.
inline Box Fit(Box b,Box from,Box to){
    if(!b||!from||!to)return {};
    const auto x=[&](int n){return to.x+Scale(n-from.x,to.w,from.w);};
    const auto y=[&](int n){return to.y+Scale(n-from.y,to.h,from.h);};
    auto part=Clip(b,from);
    if(!part)return {};
    return {x(part.x),y(part.y),x(part.right())-x(part.x),y(part.bottom())-y(part.y)};
}
inline Box RectangleOf(RECT r){
    return {int(r.left),int(r.top),int(r.right-r.left),int(r.bottom-r.top)};
}
inline Box Docked(Box design,int left){
    using Display::Sidebar_To_Screen;
    const int x=Sidebar_To_Screen(design.x),y=Sidebar_To_Screen(design.y);
    return {left+x,y,Sidebar_To_Screen(design.right())-x,Sidebar_To_Screen(design.bottom())-y};
}
inline Box Floating(Box b,const Display::RadarPanelLayout& r,int lift){
    using namespace YR::Display;
    if(r.hidden||r.width<=0||r.sourceHeight<=0)return {};
    Box design{0,0,SidebarDesignWidth,r.sourceHeight};
    Box output{r.left,r.gauge-lift,r.width,r.ContentHeight()};
    if(!r.bandHeight)return Fit(b,design,output);
    if(b.y>=38&&b.y<38+r.bandSource){
        design.y=38;design.h=r.bandSource;
        output.y+=r.bandY;output.h=r.bandHeight;
    }else{
        output.w=Sidebar_Screen_Width();output.x=r.left+r.width-output.w;
        if(b.y<38){design.h=38;output.h=r.bandY;}
        else{
            design.y=38+r.bandSource;design.h-=design.y;
            output.y+=r.bandY+r.bandHeight;output.h-=r.bandY+r.bandHeight;
        }
    }
    return Fit(b,design,output);
}
inline Box Tab(Box b,const Display::BuildGrid& g,int index,int firstTabY){
    if(!g.columns||g.slide||g.header<=0||g.width<=0)return {};
    const int y=g.top+g.lower.y;
    if(g.six){
        if(unsigned(index)>=6)return {};
        const auto x=[&](int i){return g.left+(g.width*i+5)/6;};
        return {x(index),y,x(index+1)-x(index),g.header};
    }
    if(unsigned(index)>=4)return {};
    return Fit(b,{0,firstTabY,Display::SidebarDesignWidth,g.sourceY-firstTabY},{g.TabLeft(),y,g.TabWidth(),g.header});
}
inline Box Icon(const Display::BuildGrid& g,int slot){
    if(!g.columns||g.slide||slot<0||g.Entry(slot).tab<0)return {};
    const auto& pane=g.Pane(slot);
    const int item=slot-pane.first,col=item%g.columns;
    return {g.left+g.X(col),g.top+pane.y+(pane.tab<0?0:g.header)+item/g.columns*g.rowHeight+g.IconInset(),
        g.IconWidth(col),g.IconHeight()};
}
inline Box World(Box b,const Display::BattlePresentation& frame,Box native){
    Box source=RectangleOf(frame.sourceWorld),dest=RectangleOf(frame.logicalWorld);
    if(!source||!dest)return Clip(b,native);
    Box crop=RectangleOf(frame.crop),image=RectangleOf(frame.image);
    if(!crop)crop={0,0,source.w,source.h};
    if(!image)image={0,0,dest.w,dest.h};
    crop.x+=source.x;crop.y+=source.y;
    image.x+=dest.x-int(frame.shift)+frame.shake.x;
    image.y+=dest.y+frame.shake.y;
    return Clip(Fit(b,crop,image),dest);
}
} // namespace YR::Tutorial
