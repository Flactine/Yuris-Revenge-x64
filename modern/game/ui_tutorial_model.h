// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <algorithm>
#include <array>
#include <charconv>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace YR::Tutorial {
using View = std::string_view;

struct Box {
    int x{}, y{}, w{}, h{};
    int right() const { return x+w; }
    int bottom() const { return y+h; }
    explicit operator bool() const { return w>0 && h>0; }
    bool contains(int a,int b) const { return a>=x && b>=y && a<right() && b<bottom(); }
    bool operator==(const Box&) const = default;
};
inline Box Clip(Box a, Box b) {
    int x=(std::max)(a.x,b.x),y=(std::max)(a.y,b.y);
    return {x,y,(std::min)(a.right(),b.right())-x,(std::min)(a.bottom(),b.bottom())-y};
}
inline Box Within(Box base, Box permille) {
    auto pos=[](int n,int k){return int((int64_t(n)*k+500)/1000);};
    const int x=pos(base.w,permille.x), y=pos(base.h,permille.y);
    return {base.x+x,base.y+y,pos(base.w,permille.right())-x,pos(base.h,permille.bottom())-y};
}
inline Box Highlight(Box area,Box screen,int pad) {
    return Clip({area.x-pad,area.y-pad,area.w+pad*2,area.h+pad*2},screen);
}
// Prefer the side with more room. Never make the hint steal its own target.
inline Box Place(Box screen, Box target, int w, int h, int gap=18) {
    const int margin=8;
    if (w<=0 || h<=0 || w+2*margin>screen.w || h+2*margin>screen.h) return {};
    const int x=std::clamp(target.x+(target.w-w)/2,margin,screen.w-w-margin);
    const int y=std::clamp(target.y+(target.h-h)/2,margin,screen.h-h-margin);
    Box right{target.right()+gap,y,w,h},left{target.x-w-gap,y,w,h};
    Box top{x,target.y-h-gap,w,h},bottom{x,target.bottom()+gap,w,h};
    if(target.x>screen.w-target.right()) std::swap(left,right);
    if(target.y>screen.h-target.bottom()) std::swap(top,bottom);
    for(auto b:{right,left,bottom,top})
        if(b.x>=margin && b.y>=margin && b.right()<=screen.w-margin && b.bottom()<=screen.h-margin) return b;
    return {};
}

inline bool Equal(View a,View b){
    if(a.size()!=b.size()) return false;
    auto lower=[](char c){return c>='A' && c<='Z'?int(c)+32:int(c);};
    for(size_t i=0;i<a.size();++i) if(lower(a[i])!=lower(b[i]))return false;
    return true;
}
inline View Trim(View t){
    const auto i=t.find_first_not_of(" \r\t\n");
    return i==View::npos ? View{} : t.substr(i,t.find_last_not_of(" \r\t\n")-i+1);
}
inline View Take(View& v,char separator) {
    auto i=v.find(separator);auto part=Trim(v.substr(0,i));
    v=i==View::npos ? View{} : v.substr(i+1);
    return part;
}
inline bool Number(View v,int& n,int lo,int hi) {
    if(v.empty())return false;
    const auto r=std::from_chars(v.data(),v.data()+v.size(),n);
    return r.ec==std::errc{} && r.ptr==v.data()+v.size() && n>=lo && n<=hi;
}
inline bool Boolean(View v,bool& result) {
    if(Equal(v,"yes")||Equal(v,"true")||v=="1"){result=true;return true;}
    if(Equal(v,"no")||Equal(v,"false")||v=="0"){result=false;return true;}
    return false;
}
enum class Kind { None, Screen, Loading, Dialog, Battle, Sidebar, Radar, Repair, Sell, Power, Credits, Tab, Cameo,
    SelectedHealth, SelectedPanel, Protocol, ProtocolOption, SuperWeapon, Observer, Upgrade, Replay, Brief,
    Tooltip, Subtitle, Platform, Widget, Mission, Banner, PlatformSub, Controls, Performance, Lighting,
    SuperWeapons, SuperToggle, Lines, Balance, SidebarBalance, Unique, Cinema };
enum class Advance { Next, Click, Change, RepairOn, RepairOff, SellOn, SellOff, Dialog, Close };
enum class Shape { Frame, Ellipse, Corners };
struct Target {
    Kind kind{};
    int id{}, control{}, row{-1};
    bool thumb{};
    std::string key;
    bool battle() const { return kind>=Kind::Battle; }
};
struct Step {
    Target target;
    Box area{0,0,1000,1000};
    std::string title,text,hint;
    Advance advance{};
    int dialog{},padding{6};
    Shape shape{Shape::Frame};
    bool optional{};
};
struct Config {
    bool enabled{},autoStart{};
    int shortcut{1};
    std::string speaker, next, skip, finish, waiting, missing, bypass, more;
    std::vector<Step> steps;
};

inline bool ParseTarget(View value,Target& out) {
    struct Binding { View name; Kind kind; };
    for(const auto b:std::array{
        Binding{"Screen",Kind::Screen},Binding{"Battle",Kind::Battle},Binding{"Loading",Kind::Loading},
        Binding{"Sidebar",Kind::Sidebar},Binding{"Radar",Kind::Radar},Binding{"Sidebar.Repair",Kind::Repair},
        Binding{"Sidebar.Sell",Kind::Sell},Binding{"Sidebar.Power",Kind::Power},Binding{"Sidebar.Credits",Kind::Credits},
        Binding{"Selected.Health",Kind::SelectedHealth},Binding{"HUD.Selected",Kind::SelectedPanel},
        Binding{"HUD.Protocol",Kind::Protocol},Binding{"HUD.Observer",Kind::Observer},Binding{"HUD.Upgrade",Kind::Upgrade},
        Binding{"HUD.Replay",Kind::Replay},Binding{"HUD.Brief",Kind::Brief},Binding{"HUD.Tooltip",Kind::Tooltip},
        Binding{"HUD.Subtitle",Kind::Subtitle},Binding{"HUD.Platform",Kind::Platform},
        Binding{"HUD.Mission",Kind::Mission},Binding{"HUD.Banner",Kind::Banner},
        Binding{"HUD.PlatformSub",Kind::PlatformSub},Binding{"HUD.Controls",Kind::Controls},
        Binding{"HUD.Performance",Kind::Performance},Binding{"HUD.Lighting",Kind::Lighting},
        Binding{"HUD.SuperWeapons",Kind::SuperWeapons},Binding{"HUD.SuperToggle",Kind::SuperToggle},
        Binding{"HUD.Lines",Kind::Lines},Binding{"HUD.Balance",Kind::Balance},
        Binding{"HUD.SidebarBalance",Kind::SidebarBalance},Binding{"HUD.Unique",Kind::Unique},
        Binding{"HUD.Cinema",Kind::Cinema}}) {
        if(Equal(value,b.name)){out.kind=b.kind;return true;}
    }
    if(value.empty()||value.size()>192||value.back()=='.') return false;
    const auto name=Take(value,'.');
    if(Equal(name,"Dialog")){
        out.kind=Kind::Dialog;
        if(!Number(Take(value,'.'),out.id,0,65535))return false;
        if(value.empty())return true;
        if(!Number(Take(value,'.'),out.control,1,65535))return false;
        if(value.empty())return true;
        if(Equal(value,"Thumb")){out.thumb=true;return true;}
        return Equal(Take(value,'.'),"Row") && Number(value,out.row,0,65535);
    }
    if(Equal(name,"Sidebar")){
        const auto type=Take(value,'.');
        if(Equal(type,"Tab")){out.kind=Kind::Tab;return Number(value,out.id,0,5);}
        if(!Equal(type,"Cameo"))return false;
        out.kind=Kind::Cameo;
    }else if(Equal(name,"Protocol")){
        out.kind=Kind::ProtocolOption;return Number(value,out.id,1,128);
    }else if(Equal(name,"SuperWeapon"))out.kind=Kind::SuperWeapon;
    else if(Equal(name,"Widget"))out.kind=Kind::Widget;
    else return false;
    out.key=Trim(value);
    return !out.key.empty();
}
inline bool ParseStep(Step& step, View k,View v) {
    if(Equal(k,"Target"))return step.target.kind==Kind::None && ParseTarget(v,step.target);
    if(Equal(k,"Title")){step.title=v;return v.size()<=192;}
    if(Equal(k,"Text")){step.text=v;return v.size()<=1400;}
    if(Equal(k,"Hint")){step.hint=v;return v.size()<=600;}
    if(Equal(k,"Padding"))return Number(v,step.padding,0,40);
    if(Equal(k,"Optional"))return Boolean(v,step.optional);
    if(Equal(k,"Shape")){
        if(Equal(v,"Frame"))step.shape=Shape::Frame;
        else if(Equal(v,"Ellipse"))step.shape=Shape::Ellipse;
        else if(Equal(v,"Corners"))step.shape=Shape::Corners;
        else return false;
        return true;
    }
    if(Equal(k,"Area")){
        auto& a=step.area;
        return Number(Take(v,','),a.x,0,999)&&Number(Take(v,','),a.y,0,999)&&
            Number(Take(v,','),a.w,1,1000)&&Number(Trim(v),a.h,1,1000)&&a.right()<=1000&&a.bottom()<=1000;
    }
    if(Equal(k,"Advance")){
        constexpr View names[]{"Next","Click","Change","RepairOn","RepairOff","SellOn","SellOff"};
        for(int i=0;i<7;++i)if(Equal(names[i],v)){step.advance=Advance(i);return true;}
        if(Equal(v,"Close")){step.advance=Advance::Close;return true;}
        if(!Equal(Take(v,'.'),"Dialog"))return false;
        step.advance=Advance::Dialog;
        return Number(v,step.dialog,0,65535);
    }
    return false;
}
inline bool ParseGeneral(Config& c,View k,View v) {
    if(Equal(k,"Enabled"))return Boolean(v,c.enabled);
    if(Equal(k,"AutoStart"))return Boolean(v,c.autoStart);
    if(Equal(k,"Shortcut"))return Number(v,c.shortcut,1,12);
    if(v.size()>180)return false;
    if(Equal(k,"Speaker"))c.speaker=v;
    else if(Equal(k,"Next"))c.next=v;
    else if(Equal(k,"Skip"))c.skip=v;
    else if(Equal(k,"Finish"))c.finish=v;
    else if(Equal(k,"Waiting"))c.waiting=v;
    else if(Equal(k,"Missing"))c.missing=v;
    else if(Equal(k,"Bypass"))c.bypass=v;
    else if(Equal(k,"More"))c.more=v;
    else return false;
    return true;
}
inline bool Valid(const Step& s) {
    if(s.target.kind==Kind::None||s.text.empty())return false;
    if(s.advance==Advance::Change)return s.target.kind==Kind::Dialog&&s.target.control;
    if(s.advance==Advance::Close)return s.target.kind==Kind::Dialog;
    if(s.advance>=Advance::RepairOn&&s.advance<=Advance::SellOff)return s.target.battle();
    return s.target.kind!=Kind::Loading || s.advance==Advance::Next;
}
// Entire file or nothing. Unknown keys and gaps do not silently turn an
// interaction step into a manual one. No INI command executes a game action.
inline bool Parse(View data,Config& output,unsigned& line) {
    Config c;
    line=0;
    if(data.starts_with("\xef\xbb\xbf"))data.remove_prefix(3);
    if(data.size()>128*1024 || data.find('\0')!=View::npos)return false;
    bool general=false;
    while(!data.empty()){
        ++line;
        auto row=Take(data,'\n');
        if(row.empty()||row.front()==';'||row.front()=='#')continue;
        if(row.front()=='['){
            if(row.size()<3||row.back()!=']')return false;
            const auto sec=Trim(row.substr(1,row.size()-2));
            if(!general){if(!Equal(sec,"UITutorial"))return false;general=true;continue;}
            int id=0;
            if(sec.size()<5||!Equal(sec.substr(0,4),"Step")||!Number(sec.substr(4),id,1,128)||
                size_t(id)!=c.steps.size()+1||(!c.steps.empty()&&!Valid(c.steps.back())))return false;
            c.steps.emplace_back();
        }else{
            if(!general||row.find('=')==View::npos)return false;
            const auto key=Take(row,'='),v=Trim(row);
            if(!(c.steps.empty()?ParseGeneral(c,key,v):ParseStep(c.steps.back(),key,v)))return false;
        }
    }
    if(!general || (c.steps.empty()?c.enabled:!Valid(c.steps.back())))return false;
    output=std::move(c);return true;
}

struct State {
    int index{-1},initial{};
    bool appeared{},hasInitial{};
    void reset(int n=-1) { *this=State{};index=n; }
    void advance(const Config& c) { reset(size_t(index+1)<c.steps.size()?index+1:-1); }
    // Process one observed change at a time, even when the next step is
    // already satisfied. A hidden/different dialog cannot stand in for it.
    bool ready(const Step& s,bool visible,int dialog,bool repair,bool sell,bool sampled,int value) {
        if(visible)appeared=true;
        if(!appeared)return false;
        switch(s.advance){
        case Advance::Dialog:return dialog && (!s.dialog||s.dialog==dialog);
        case Advance::Close:return !dialog;
        case Advance::Change:
            if(!visible||!sampled){hasInitial=false;return false;}
            if(!hasInitial){initial=value;hasInitial=true;}
            return value!=initial&&(s.target.row<0||value==s.target.row);
        case Advance::RepairOn:return visible&&repair;
        case Advance::RepairOff:return visible&&!repair;
        case Advance::SellOn:return visible&&sell;
        case Advance::SellOff:return visible&&!sell;
        default:return false;
        }
    }
};

enum class Press { None, Panel, Next, Skip, Target };
struct Input {
    Box target,card,next,skip;
    Press captured{};
    bool clickable{};
    Press hit(int x,int y) const {
        if(skip.contains(x,y))return Press::Skip;
        if(next.contains(x,y))return Press::Next;
        if(card.contains(x,y))return Press::Panel;
        return clickable&&target.contains(x,y)?Press::Target:Press::None;
    }
    Press release(int x,int y) {
        const auto before=captured;captured=Press::None;
        return before==hit(x,y)?before:Press::None;
    }
    static bool takes(Press p){return p!=Press::None&&p!=Press::Target;}
};
} // namespace YR::Tutorial
