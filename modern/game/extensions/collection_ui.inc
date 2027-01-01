// SPDX-License-Identifier: GPL-3.0-or-later
// Included from sidebar.cpp to share native slot resolution and production.
namespace GameExtensions::Collections {
namespace {
using Strip = SidebarClass::StripClass;
using Box = YR::Tutorial::Box;
using Product = YR::Display::BattlefieldCameo;
struct Item {
    int index{-1};
    const TechnoTypeClass* type{};
    Product product{};
    bool operator==(const Item&) const = default;
};
struct Group {
    Item items[YR_COLLECTION_MAX]{};
    int count{};
    bool duplicate{};
    bool operator==(const Group&) const = default;
};
struct Focus {
    int tab{-1}, slot{-1};
    uint32_t group{};
    Box anchor{};
    bool operator==(const Focus&) const = default;
};
struct Panel {
    Focus focus{};
    Group group{};
    YR_CollectionViewV1 view{};
    Box bounds() const { return {view.x,view.y,view.w,view.h}; }
    Box cell(int n) const {
        return {view.x+5+(n%view.columns)*63,view.y+6+(n/view.columns)*view.stride,60,view.stride-3};
    }
};
struct State {
    uint64_t revision{};
    std::unordered_map<const TechnoTypeClass*,uint32_t> bindings;
    std::unordered_map<uint32_t,Group> tabs[SidebarClass::STRIPS];
    Focus focus{};
    YR_CollectionTimerV1 timer{};
    bool dismissed{};
    YR::Display::HudInputs<Panel> inputs;
    const TechnoTypeClass* tip{};
    Box area{};
} state;
const YR_CollectionsV1* Service() { return Lookup<YR_CollectionsV1>(YR_COLLECTION_SERVICE,1); }
bool Valid(const Item& item) {
    const auto& p=item.product;
    if (!PlayerPtr || p.viewer!=PlayerPtr->ID || unsigned(p.tab)>=SidebarClass::STRIPS) return false;
    const auto& strip=Map.Column[p.tab];
    if (unsigned(item.index)>=unsigned(strip.BuildableCount) || size_t(item.index)>=strip.Buildables.size()) return false;
    const auto& b=strip.Buildables[item.index];
    return b.BuildableType==p.kind && b.BuildableID==p.id && b.IsAlt==p.variant;
}
const Group* Find(int tab,uint32_t id) {
    if (unsigned(tab)>=SidebarClass::STRIPS) return nullptr;
    const auto& groups=state.tabs[tab];
    const auto it=groups.find(id);
    return it==groups.end() ? nullptr : &it->second;
}
int Queued(const Item& item) {
    if (!item.type || !Valid(item)) return 0;
    const auto* type=item.type;
    if (LineUI::Routed(type)) return Lines::Count(*PlayerPtr,*type);
    auto* factory=PlayerPtr->Fetch_Factory(Airport::Kind(*type),type->Naval,0);
    return factory ? factory->Total(type) : 0;
}
}

bool Available() {
    const auto* s=Service();
    return s && s->configure && s->member && s->layout;
}
bool Configure(const YR_SidebarConfigV2* cfg) {
    state={};
    if (!Available()) return false;
    state.revision=ServiceRevision();
    return Service()->configure(cfg)!=0;
}
void Bind(const TechnoTypeClass& type) {
    if (state.revision!=ServiceRevision()) return;
    const auto kind=type.Fetch_RTTI();
    if (kind!=RTTI_UNITTYPE && kind!=RTTI_AIRCRAFTTYPE && kind!=RTTI_INFANTRYTYPE) return;
    const auto key=Service()->member(type.Name());
    if (key>=YR_COLLECTION_MAX) state.bindings.emplace(&type,key);
}
bool Enabled() { return !state.bindings.empty() && state.revision==ServiceRevision(); }
void ClearTab(int tab) { state.tabs[tab].clear(); }

// Fold only icons surviving native reconciliation, SW routing and selected
// factory filters. Never erase Buildables or move a factory link. A missing
// primary, duplicate lane or lone icon keeps the ordinary strip untouched.
void GroupTab(Strip& strip) {
    if (!Enabled() || !PlayerPtr) return;
    const int tab=strip.ID, count=strip.BuildableCount;
    auto& groups=state.tabs[tab];
    auto& base=LineUI::views[tab];
    const int visible=base.Visible(count);
    for (int i=0;i<visible;++i) {
        const int index=base.Source(i,count);
        const auto& b=strip.Buildables[index];
        if (b.BuildableType==RTTI_SPECIAL) continue;
        auto* type=Fetch_Techno_Type(b.BuildableType,b.BuildableID);
        auto it=state.bindings.find(type);
        if (it==state.bindings.end()) continue;
        auto& g=groups[it->second/YR_COLLECTION_MAX];
        auto& item=g.items[it->second%YR_COLLECTION_MAX];
        if (item.type) g.duplicate=true;
        item={index,type,{PlayerPtr->ID,tab,int(b.BuildableType),b.BuildableID,b.IsAlt}};
        ++g.count;
    }
    std::erase_if(groups,[](const auto& pair){
        const auto& g=pair.second;
        return g.duplicate || !g.items[0].type || g.count<2;
    });
    const bool classify=tab==3 && Yard::Layout().six;
    if (groups.empty() && !classify) return;
    LineUI::StripView filtered;
    int next=0;
    for (int i=0;i<count;++i) {
        bool show=next<visible && base.Source(next,count)==i;
        if (show) {
            ++next;
            const auto& b=strip.Buildables[i];
            auto* t=b.BuildableType==RTTI_SPECIAL ? nullptr : Fetch_Techno_Type(b.BuildableType,b.BuildableID);
            const auto it=state.bindings.find(t);
            if (it!=state.bindings.end() && it->second%YR_COLLECTION_MAX && groups.contains(it->second/YR_COLLECTION_MAX))
                show=false;
            if (show && t && classify) YR::Display::vehiclePages.Add(YR::Display::VehiclePages::Classify(
                b.BuildableType==RTTI_AIRCRAFTTYPE,t->ConsideredAircraft,t->Naval));
        }
        filtered.Observe(i,show);
    }
    base=std::move(filtered);
}

namespace {
int Color(int r,int g,int b) { return DSurface::Build_Hicolor_Pixel(r,g,b); }
void Label(Surface& dst,int x,int y,int width,int height,const wchar_t* s,int color) {
    const auto clip=Intersect(dst.Get_Rect(),Rect(x,y,width,height));
    if (clip.Is_Valid()) YR::Common::LocalCanvas(&dst,clip).Text(s,Point2D(x+width/2-clip.X,y-clip.Y),color,TextPrintType(0x142));
}
void Number(Surface& dst,int x,int y,int n,bool gold) {
    wchar_t s[16];
    swprintf_s(s,L"%d",n);
    const int w=n<10 ? 15 : n<100 ? 21 : 28;
    const auto box=Intersect(Rect(x,y,w,15),dst.Get_Rect());
    if (!box.Is_Valid()) return;
    dst.Fill_Rect(dst.Get_Rect(),box,gold ? Color(255,222,114) : Color(8,51,87));
    Label(dst,x,y,w,15,s,gold ? Color(10,25,37) : Color(198,241,255));
}
const Group* Parent(int tab,int index,const TechnoTypeClass* type) {
    if (!Enabled() || state.tabs[tab].empty()) return nullptr;
    const auto it=state.bindings.find(type);
    if (it==state.bindings.end() || it->second%YR_COLLECTION_MAX) return nullptr;
    const auto* g=Find(tab,it->second/YR_COLLECTION_MAX);
    return g && g->items[0].index==index ? g : nullptr;
}
}
void Badge(Surface& dst,int tab,int index,const TechnoTypeClass& type,int x,int y) {
    const auto* g=Parent(tab,index,&type);
    if (!g) return;
    Number(dst,x+44,y+1,g->count,false);
    int total=0;
    for (auto& i:g->items) total+=Queued(i);
    if (total) Number(dst,x+1,y+1,total,true);
    for (int j=0;j<4;++j) dst.Fill_Rect(dst.Get_Rect(),Rect(x+48+j,y+42+j,8-j*2,1),Color(141,234,255));
}

namespace {
Focus Locate(int slot) {
    using namespace YR::Display;
    if (unsigned(slot)>=Strip::SELECT_STRIDE || !PlayerPtr) return {};
    const bool floating=Floating_Radar();
    if (floating && (!buildGrid.columns || buildGrid.slide || slot<buildGrid.upper.count)) return {};
    if (!floating && slot>=Map.GetVisibleCameoCount()) return {};
    auto entry=floating ? buildGrid.Entry(slot) : GridEntry{Map.ActiveTabIndex,slot};
    const int tab=entry.tab;
    if (unsigned(tab)>=SidebarClass::STRIPS || state.tabs[tab].empty()) return {};
    const auto& strip=Map.Column[tab];
    if (strip.IsScrolling) return {};
    const int index=LineUI::Source(tab,entry.index+(floating ? 0 : strip.TopIndex*Sidebar_Grid_Columns()),strip.BuildableCount);
    if (unsigned(index)>=unsigned(strip.BuildableCount)) return {};
    const auto& b=strip.Buildables[index];
    if (b.BuildableType==RTTI_SPECIAL) return {};
    const auto* type=Fetch_Techno_Type(b.BuildableType,b.BuildableID);
    const auto* group=Parent(tab,index,type);
    if (!group || !Valid(group->items[0]) || !Battlefield_Cameo_Allowed(slot,group->items[0].product)) return {};
    const auto& button=Strip::SelectButton[tab*Strip::SELECT_STRIDE+slot];
    const auto box=floating ? YR::Tutorial::Icon(buildGrid,slot) : YR::Tutorial::Docked(
        {button.X-SidebarRect.X,button.Y,button.Width,button.Height},Sidebar_Screen_Left());
    return {tab,slot,state.bindings.at(type)/YR_COLLECTION_MAX,box};
}

void DrawItem(Surface& dst,const Item& item,Box box,bool hot,bool price) {
    using namespace YR::Common::Production;
    const auto& type=*item.type;
    const auto& b=Map.Column[item.product.tab].Buildables[item.index];
    const bool line=LineUI::Routed(&type);
    const auto reason=line ? Reason::Allowed : Sidebar(*PlayerPtr,type,false);
    const bool locked=reason==Reason::Restricted || reason==Reason::MissingPrerequisite;
    const bool dim=reason!=Reason::Allowed || (!line && Core::Darken(*PlayerPtr,type));
    const bool alt=b.InitialVeteran || (type.Icon.veteran[0] && type.Use_Alternate_Icon());
    auto* shape=static_cast<const ShapeSet*>(b.InitialVeteran && type.AltCameoData ? type.AltCameoData : type.Get_Cameo_Data());
    const auto art=Battle::Cameo::Resolve(type.Icon.Image(alt),shape,PlayerPtr,item.product.kind,item.product.id,false,dim,locked);
    const int x=box.x,y=box.y;
    const Rect picture(x,y,60,48);
    const Point2D at(x,y);
    YR::Common::LocalCanvas canvas(&dst,Rect(0,0,x+60,y+48));
    if (art.picture) dst.Blit_From(picture,*art.picture,art.picture->Get_Rect(),false,true);
    else if (art.shape) canvas.Image(AresUI::Palette(type.Icon.palette,CameoDrawer),art.shape,art.frame,at,SHAPE_WIN_REL);
    if (dim) canvas.Image(SidebarDrawer,SWBar::Effect(false),0,at,ShapeFlags_Type(SHAPE_WIN_REL | SHAPE_DARKEN));
    auto* factory=line ? Lines::Current(*PlayerPtr,type) : b.Factory;
    if (factory && factory->Is_Currently_Producing(&type)) {
        auto* clock=SWBar::Effect(true);
        const int frame=factory->Completion()+1;
        if (clock && frame>0 && frame<clock->Get_Count())
            canvas.Image(SidebarDrawer,clock,frame,at,ShapeFlags_Type(SHAPE_WIN_REL | SHAPE_TRANSLUCENT50));
    }
    const int n=Queued(item);
    if (n) Number(dst,x+1,y+1,n,true);
    // The shared artwork can be identical. Prefer the localized variant
    // suffix ("Vehicle - Engineer") and keep the full name in the tooltip.
    const auto* name=type.UIName;
    if (name && *name) {
        if (const auto* split=wcsrchr(name,L'-'); split && split[1]) name=split+1;
        while (*name==L' ') ++name;
        dst.Fill_Rect(dst.Get_Rect(),Rect(x,y+32,60,16),Color(7,22,40));
        Label(dst,x,y+32,60,16,name,hot ? 0xffff : Color(177,218,239));
    }
    if (price) {
        wchar_t value[24];
        swprintf_s(value,L"$%d",int(type.Cost_Of(PlayerPtr)));
        Label(dst,x,y+48,60,16,value,dim ? Color(152,154,160) : Color(255,224,126));
    }
    dst.Draw_Rect(Rect(x-1,y-1,62,box.h+2),hot ? Color(211,253,255) : Color(67,108,141));
}
}
void Cancel() {
    state.focus={};
    state.timer={};
    state.dismissed=false;
    state.tip=nullptr;
    state.area={};
    state.inputs.Reset();
}
bool Escape() {
    if (!state.timer.open) return false;
    state.dismissed=true;
    state.timer={};
    return true;
}
bool Hit(int x,int y) {
    const auto* p=state.inputs.Shown();
    return p && p->bounds().contains(x,y);
}
bool Press(int x,int y,bool right,bool shift) {
    const auto* p=state.inputs.Shown();
    if (!p || !p->bounds().contains(x,y)) {
        if (!state.focus.anchor.contains(x,y)) Escape();
        return false;
    }
    // A stale HUD press is consumed, never forwarded to the map or a
    // different product occupying the same cell after a filter change.
    if (!Enabled() || state.dismissed || !state.timer.open || state.focus!=p->focus ||
        Locate(p->focus.slot)!=p->focus || !Scen || Scen->IsInputLocked || PlayerPtr->IsDefeated) return true;
    const auto* group=Find(p->focus.tab,p->focus.group);
    if (!group || *group!=p->group) return true;
    int n=0;
    for (int i=1;i<YR_COLLECTION_MAX;++i) {
        const auto& child=p->group.items[i];
        if (!child.type || !p->cell(n++).contains(x,y)) continue;
        if (Valid(child)) {
            unsigned flags=right ? GadgetClass::RIGHTPRESS : GadgetClass::LEFTPRESS;
            ActivateProduct(&Map.Column[p->focus.tab],child.index,flags,shift ? 1 : 0);
        }
        break;
    }
    return true;
}
bool Tip(const TechnoTypeClass*& type,int& left,int& right) {
    if (!Enabled() || !state.area) return false;
    type=state.tip;
    left=state.area.x;
    right=state.area.right();
    return true;
}
void Draw() {
    using namespace YR::Display;
    state.area={};
    state.tip=nullptr;
    if (!Enabled()) return;
    if (!MouseCursor || !UIInteractive() || UIModalShown() || PlayerPtr->IsDefeated) { Cancel(); return; }
    const auto mouse=MouseCursor->Get_Mouse_Point();
    const auto now=GetTickCount();
    auto& f=state.focus;
    if (f.group && Locate(f.slot)!=f) Cancel();
    const auto* last=state.inputs.Shown();
    const bool over=last && last->focus==f && last->bounds().contains(mouse.X,mouse.Y);
    if (!over && !f.anchor.contains(mouse.X,mouse.Y)) {
        state.dismissed=false;
        const bool floating=Floating_Radar();
        const int slots=floating ? buildGrid.lower.first+buildGrid.lower.count : Map.GetVisibleCameoCount();
        if (floating || (mouse.X>=Sidebar_Screen_Left() && mouse.X<Sidebar_Screen_Left()+Sidebar_Screen_Width())) {
            for (int i=floating ? buildGrid.upper.count : 0;i<slots && i<Strip::SELECT_STRIDE;++i) {
                const auto next=Locate(i);
                if (next.anchor.contains(mouse.X,mouse.Y)) {
                    f=next;
                    state.timer={now};
                    break;
                }
            }
        }
    }
    if (!f.group || state.dismissed) return;
    const auto* group=Find(f.tab,f.group);
    if (!group) { Cancel(); return; }
    for (auto& item:group->items) if (item.type && !Valid(item)) { Cancel(); return; }
    auto a=f.anchor;
    Panel panel{f,*group};
    const bool inside=over || a.contains(mouse.X,mouse.Y);
    if (!Service()->layout(&state.timer,now,inside,a.x,a.y,a.w,a.h,
        VisibleRect.Width,HudHeight()-32,
        Options.IsSidebarOnRight || Floating_Radar(),group->count-1,&panel.view)) {
        if (!inside) f={};
        return;
    }
    const auto area=panel.bounds();
    // A full-width HUD surface is optional at native zoom. Keep a compact
    // independent plane, including the part overlapping the docked sidebar.
    static thread_local std::unique_ptr<BSurface> dst;
    if (!dst || dst->Get_Width()!=area.w || dst->Get_Height()!=area.h) {
        try { dst=std::make_unique<BSurface>(area.w,area.h,2); }
        catch (const std::bad_alloc&) { Cancel(); return; }
    }
    const Rect border(0,0,area.w,area.h);
    dst->Fill_Rect(dst->Get_Rect(),border,Color(6,22,40));
    dst->Draw_Rect(border,Color(116,214,255));
    dst->Draw_Rect(Rect(1,1,area.w-2,area.h-2),Color(32,88,134));
    const bool below=area.y>=a.bottom();
    for (int r=0;r<4;++r)
        dst->Fill_Rect(border,Rect(a.x-area.x+a.w/2-5+r,below ? r : area.h-1-r,10-r*2,1),Color(157,237,255));
    if (area.contains(mouse.X,mouse.Y) || a.contains(mouse.X,mouse.Y)) {
        state.area=area;
        if (a.contains(mouse.X,mouse.Y)) state.tip=group->items[0].type;
    }
    int n=0;
    for (int i=1;i<YR_COLLECTION_MAX;++i) {
        const auto& item=panel.group.items[i];
        if (!item.type) continue;
        auto b=panel.cell(n++);
        const bool hot=b.contains(mouse.X,mouse.Y);
        if (hot) state.tip=item.type;
        b.x-=area.x;
        b.y-=area.y;
        DrawItem(*dst,item,b,hot,panel.view.price!=0);
    }
    const auto* pixels=static_cast<const unsigned short*>(dst->Lock(Point2D(0,0)));
    Set_Battle_Hud(pixels,dst->Stride(),{area.x,area.y,area.right(),area.bottom()},BattleHud::CollectionSlot);
    dst->Unlock();
    if (!(battleHud.mask & (1u<<BattleHud::CollectionSlot))) { Cancel(); return; }
    state.inputs.Begin()=panel;
}
}
