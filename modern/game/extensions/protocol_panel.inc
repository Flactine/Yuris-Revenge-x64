// SPDX-License-Identifier: GPL-3.0-or-later
#include "protocol_grid.h"
#include "protocol_tree.h"
#include "../glb/model.h"
#include "ccfile.h"
#include "counter_runtime.h"
#include "rules_session.h"
#include "stringtable.h"
#include "house.h"
#include <cwchar>
#include "xmouse.h"
#include "_xmouse.h"

namespace GameExtensions::Modules { int PostChoice(int,int,const char*) noexcept; }
namespace GameExtensions::Choices {
namespace {
using Box=protocol_grid::Cell;
constexpr unsigned slot=YR::Display::BattleHud::ProtocolSlot;
struct Card {char id[64];int level;bool enabled,confirm;};
struct State {
    uint64_t revision{};
    int owner=-1,page=0,armed=-1,pending=-1;
    bool open{},visible{};
    char request[64]{};
    protocol_grid::Layout grid{};
    Card armedCard{};
} s;
// Only the visible page is retained. No row or string is borrowed from the
// provider, and a modal click always belongs to the page actually shown.
struct PanelInput {
    uint64_t revision{};
    int owner{},count{},armed{-1};
    bool open{};
    protocol_grid::Layout grid{};
    uint64_t tree{};
    int dx{},dy{};
    Card cards[48]{};
};
YR::Display::HudInputs<PanelInput> inputs;
bool SameCard(const Card& a,const Card& b) {
    return a.level==b.level && a.confirm==b.confirm && !std::strcmp(a.id,b.id);
}
bool Current(const PanelInput& p) {
    return PlayerPtr && !PlayerPtr->IsDefeated && p.owner==int(PlayerPtr->HeapID) &&
        s.owner==p.owner && s.visible && s.revision==p.revision && p.revision==ServiceRevision() &&
        p.open==s.open && (!p.open || p.grid.page==s.page);
}
bool Inside(Box r,int x,int y) {return x>=r.x && y>=r.y && x<r.x+r.w && y<r.y+r.h;}
int Color(int rgb) {return DSurface::Build_Hicolor_Pixel(rgb>>16,(rgb>>8)&255,rgb&255);}
void Fill(Surface& dst,Box b,int rgb) {
    dst.Fill_Rect(Rect(b.x,b.y,b.w,b.h),Color(rgb));
}
void Label(Surface& dst,Box b,int y,const wchar_t* label,int color) {
    const Rect area(b.x+2,b.y+y,b.w-4,17);
    const Point2D pt(area.Width/2,0);
    Simple_Text_Print_Wide(label,&dst,&area,&pt,Color(color),TBLACK,
        TextPrintType(TPF_8POINT|TPF_FULLSHADOW|TPF_CENTER),1);
}
// One native image lookup per configured layer, no object or registry scan.
void Background(Surface& dst,Box b,const char* name,const char* palette,bool bottom) {
    if (!name || !*name || strnlen(name,64)>=64 || std::strpbrk(name,"/\\:*?\"<>|")) return;
    const auto* ext=std::strrchr(name,'.');
    if (!ext) return;
    const Rect clip(b.x,b.y,b.w,b.h);
    if (!_stricmp(ext,".pcx")) {
        auto* image=AresUI::Picture(name);
        if (!image || image->Get_Width()<=0 || image->Get_Height()<=0) return;
        const int w=(std::min)(b.w,image->Get_Width()),h=(std::min)(b.h,image->Get_Height());
        dst.Blit_From(Rect(b.x,b.y+(bottom?b.h-h:0),w,h),*image,
            Rect(0,bottom?image->Get_Height()-h:0,w,h),false,true);
    } else if (!_stricmp(ext,".shp")) {
        if (palette && *palette && (strnlen(palette,64)>=64 || std::strpbrk(palette,"/\\:*?\"<>|"))) return;
        auto* shape=static_cast<const ShapeSet*>(AresUI::Shape(name));
        auto* pal=AresUI::Palette(palette?palette:"",CameoDrawer);
        if (!shape || !pal || shape->Get_Count()<=0) return;
        Draw_Shape(dst,*pal,shape,0,Point2D(0,bottom?b.h-shape->Get_Height():0),clip,SHAPE_WIN_REL);
    }
}
const wchar_t* Local(const char* key,const wchar_t* fallback) {
    if (!key || !*key) return fallback;
    const auto* text=StringTable::LoadString(key,nullptr,__FILE__,__LINE__);
    return text && *text && wcsncmp(text,L"MISSING:",8)?text:fallback;
}
bool Read(YR_CounterViewV1& view) {
    return Counters::Active(YR_CT_PANEL) && PlayerPtr && !PlayerPtr->IsDefeated &&
        (Counters::Run(YR_CT_PANEL,PlayerPtr,nullptr,nullptr,nullptr,0,nullptr,nullptr,-1,-1,&view)&YR_CT_HANDLED) &&
        view.count>0 && view.count<=4096;
}
}
void Reset();
bool Choose(int item,Card card);
#include "protocol_tree_panel.inc"
bool MatchesLayout(const PanelInput& p) {
    return Current(p) && (p.tree ? Tree::t.active && p.tree==Tree::t.revision &&
        p.dx==Tree::t.dx && p.dy==Tree::t.dy : !Tree::t.active);
}
bool TreeShown() {
    const auto* p=inputs.Shown();
    return p && p->tree && MatchesLayout(*p);
}
bool Choose(int item,Card card) {
    const auto* p=inputs.Shown();
    if (!p || !p->open || !MatchesLayout(*p)) return true;
    if (!card.enabled || !card.id[0] || s.pending>=0) return true;
    // A double click arriving before the confirmation label was presented
    // must never purchase the card. The ID and level also have to match.
    if (card.confirm && (p->armed!=item || s.armed!=item || !SameCard(card,s.armedCard))) {
        s.armed=item;
        s.armedCard=card;
        return true;
    }
    s.armed=-1;
    const auto audience=YR::Display::battleCapture.Input();
    const int owner=p->owner;
    const auto revision=p->revision;
    if (Modules::PostChoice(item,card.level,card.id)!=0) return true;
    if (!YR::Display::battleCapture.Accepts(audience) || !PlayerPtr || owner!=int(PlayerPtr->HeapID) ||
        s.owner!=owner || revision!=ServiceRevision() || s.revision!=revision) return true;
    s.pending=item;
    strcpy_s(s.request,card.id);
    return true;
}
void Reset() {
    Tree::t={};
    YR::Display::battleHud.mask&=~(1u<<slot);
    s={};
}
bool Status(int* points,int* progress) {
    YR_ProtocolViewV1 snapshot{{sizeof(snapshot)},0,0};
    auto& view=snapshot.base;
    if (!Read(view) || !view.button) return false;
    if (points) *points=view.points;
    if (progress) *progress=view.experience;
    return true;
}
bool Open() {
    if (!Status(nullptr,nullptr)) return false;
    s.open=true;
    s.owner=int(PlayerPtr->HeapID);s.revision=ServiceRevision();
    return true;
}
bool Hit(int x,int y) {
    return s.visible && (s.open || Inside(s.grid.button,x,y));
}
bool InputHit(int x,int y) {
    const auto* p=inputs.Shown();
    return p && (p->open || Inside(p->grid.button,x,y));
}
bool Wheel(bool up) {
    const auto* p=inputs.Shown();
    if (!p || !p->open) return false;
    if (MatchesLayout(*p)) {
        if (p->tree) {
            Tree::Cancel();
            Tree::Shift(0,up?-protocol_tree::stride/2:protocol_tree::stride/2);
            return true;
        }
        s.page=(std::clamp)(s.page+(up?-1:1),0,p->grid.pages-1);
        s.armed=-1;
    }
    return true;
}
bool Mouse(int x,int y,bool left) {
    const auto* p=inputs.Shown();
    if (!p || (!p->open && !Inside(p->grid.button,x,y))) return false;
    if (!MatchesLayout(*p)) return true;
    if (!left) {Tree::Close();return true;}
    if (!p->open) {Open();return true;}
    if (p->tree) {Tree::Press(x,y);return true;}
    const int item=p->grid.hit(x,y);
    if (item==-3 || item==-4) return Wheel(item==-3);
    if (item<0) {
        if (item!=-2) s.open=false;
        s.armed=-1;
        return true;
    }
    const int local=item-p->grid.page*p->grid.cols*p->grid.rows;
    if (unsigned(local)>=unsigned(p->count)) return true;
    return Choose(item,p->cards[local]);
}
void Draw() {
    if (!Counters::Active(YR_CT_PANEL)) {if (s.visible) Reset();return;}
    auto* dst=HudSurface();
    if (!dst || !PlayerPtr || TacticalRect.Width<320 || TacticalRect.Height<200) {Reset();return;}
    if (s.owner!=int(PlayerPtr->HeapID) || s.revision!=ServiceRevision()) {
        Reset();s.owner=PlayerPtr->HeapID;s.revision=ServiceRevision();
    }
    YR_ProtocolTreeV1 catalog{};
    auto& skin=catalog.base;
    auto& status=skin.base;
    status.base.base.struct_size=sizeof(catalog);
    status.base.draw=1;
    auto& snapshot=status.base;
    auto& view=snapshot.base;
    const auto source=YR::Display::battleCapture.Read();
    const auto revision=s.revision;
    const int owner=s.owner;
    const auto current=[&] {
        return source==YR::Display::battleCapture.Read() && revision==ServiceRevision() &&
            s.revision==revision && s.owner==owner && PlayerPtr && owner==int(PlayerPtr->HeapID);
    };
    const bool available=Read(view);
    if (!current()) return;
    if (!available || !view.button) {Reset();return;}
    if (snapshot.open_requested) s.open=true;
    s.grid=protocol_grid::make(TacticalRect.X,TacticalRect.Y,TacticalRect.Width,TacticalRect.Height,
        view.columns,view.lines,s.page,view.count);
    s.page=s.grid.page;
    s.visible=true;
    // A tree is modal too. Publish its viewport and identity through
    // the same receipt as the grid before accepting a pointer event.
    if (s.open && catalog.revision && catalog.nodes && Tree::Draw(*dst,catalog)) {
        if (!current() || !s.open) return;
        auto& picture=inputs.Begin();
        picture.revision=s.revision;
        picture.owner=s.owner;
        picture.grid=s.grid;
        picture.open=true;
        picture.tree=Tree::t.revision;
        picture.dx=Tree::t.dx;
        picture.dy=Tree::t.dy;
        picture.armed=s.armed;
        picture.count=0;
        return;
    }
    if (Tree::t.active) {Tree::Cancel();Tree::t.active=false;s.armed=-1;}
    const auto g=s.grid;
    const int first=g.cols*g.rows*g.page;
    YR_ChoiceV1 rows[48];
    if (s.open) {
        // Finish both provider calls before borrowing the candidate bank.
        // An inner page draw must not be overwritten by a superseded one.
        std::fill_n(rows,std::size(rows),YR_ChoiceV1{});
        view.first=first;
        view.capacity=g.cols*g.rows;
        view.rows=rows;
        const bool filled=Read(view);
        if (!current() || !s.open || s.page!=g.page) return;
        if (!filled || view.first!=first || view.rows!=rows || view.capacity!=g.cols*g.rows ||
            view.capacity>int(std::size(rows)) || view.count<first) {Reset();return;}
    }
    auto& picture=inputs.Begin();
    picture.revision=s.revision;
    picture.owner=s.owner;
    picture.grid=s.grid;
    picture.open=s.open;
    picture.armed=-1;
    picture.count=0;
    picture.tree=0;
    wchar_t label[128]{};
    const auto region=s.open ? g.body:g.button;
    Fill(*dst,region,0x112536);
    const int seconds=view.cooldown>0 ? protocol_grid::Seconds(view.cooldown,Tips::TimerRate()) : 0;
    auto progress=[&](Box b) {
        if (view.cooldown<=0 || status.cooldown_total<view.cooldown) return;
        b.y+=b.h-3;b.h=2;
        b.w=int(int64_t(b.w)*(status.cooldown_total-view.cooldown)/status.cooldown_total);
        if (b.w>0) Fill(*dst,b,0x42b8c9);
    };
    if (!s.open) {
        progress(g.button);
        if (view.cooldown>0) swprintf_s(label,L"\u534f\u8bae %d:%02d",seconds/60,seconds%60);
        else swprintf_s(label,L"\u534f\u8bae  %d",view.points);
        Label(*dst,g.button,3,label,0xffd77a);
    } else {
        Background(*dst,g.body,skin.main_background,skin.palette,false);
        Background(*dst,g.body,skin.bottom_background,skin.palette,true);
        Box title=g.body;title.w-=g.close.w;
        swprintf_s(label,L"%.36ls   %d",Local(view.title,L"\u534f\u8bae"),view.points);
        Label(*dst,title,5,label,0xffd77a);
        Label(*dst,g.close,4,L"\u5173\u95ed",0xe8edf2);
        Label(*dst,g.prev,3,L"<",0xffd77a);
        Label(*dst,g.next,3,L">",0xffd77a);
        Box foot{g.prev.x+g.prev.w,g.prev.y,g.body.w-g.prev.w-g.next.w,g.prev.h};
        progress(foot);
        if (view.cooldown) swprintf_s(label,L"\u51b7\u5374 %d:%02d",seconds/60,seconds%60);
        else swprintf_s(label,L"%d / %d",g.page+1,g.pages);
        const auto mouse=MouseCursor ? MouseCursor->Get_Mouse_Point() : Point2D(-1,-1);
        const int hover=g.hit(mouse.X,mouse.Y)-view.first;
        const auto* tip=hover>=0 && hover<view.capacity && hover<view.count-view.first ?
            Local(rows[hover].description,nullptr) : nullptr;
        Label(*dst,foot,3,tip ? tip : label,0xf1f6f7);
        // Rendering needs the visible rows only. Store IDs by value so an
        // unload between drawing and the input event never retains DLL data.
        const int count=picture.count=(std::min)(view.capacity,view.count-first);
        for (int i=0;i<count;++i) {
            auto b=g.item(i); b.x+=2;b.y+=2;b.w-=4;b.h-=4;
            auto& row=rows[i];
            auto& card=picture.cards[i];card={};
            if (!row.id || !*row.id || strnlen(row.id,64)>=64) continue;
            if (YR::Tutorial::Wants(YR::Tutorial::Kind::ProtocolOption) &&
                YR::Tutorial::observed.wanted->id==view.first+i+1)
                YR::Tutorial::Mark(YR::Tutorial::Kind::ProtocolOption,{b.x,b.y,b.w,b.h});
            strcpy_s(card.id,row.id);
            card.level=row.level;
            card.enabled=row.enabled!=0;card.confirm=row.confirm!=0;
            const bool armed=s.armed==view.first+i && SameCard(card,s.armedCard);
            if (armed) picture.armed=s.armed;
            if (hover==i) dst->Draw_Rect(Rect(b.x-1,b.y-1,b.w+2,b.h+2),Color(0xffd77a));
            Fill(*dst,b,armed?0x74542a:card.enabled?0x225464:0x263646);
            // Only the currently visible bounded rows. A single reusable scratch
            // surface scales SHP art; all resource ownership remains with AresUI.
            bool iconDrawn=false;
            if (row.icon && *row.icon && strnlen(row.icon,64)<64 &&
                !std::strpbrk(row.icon,"/\\:*?\"<>|")) {
                const char* ext=std::strrchr(row.icon,'.');
                const int side=(std::min)(32,b.h-4);
                const Rect into(b.x+2,b.y+(b.h-side)/2,side,side);
                if (side>0 && ext && !_stricmp(ext,".pcx")) {
                    if (auto* icon=AresUI::Picture(row.icon);icon && icon->Get_Width()>0 && icon->Get_Height()>0) {
                        const int scale=(std::max)(icon->Get_Width(),icon->Get_Height());
                        const int iw=(std::max)(1,icon->Get_Width()*side/scale),ih=(std::max)(1,icon->Get_Height()*side/scale);
                        dst->Blit_From(Rect(into.X+(side-iw)/2,into.Y+(side-ih)/2,iw,ih),*icon,icon->Get_Rect(),false,true);
                        iconDrawn=true;
                    }
                } else if (side>0 && ext && !_stricmp(ext,".shp")) {
                    const auto* icon=static_cast<const ShapeSet*>(AresUI::Shape(row.icon));
                    if (icon && CameoDrawer && icon->Get_Count()>0 && icon->Get_Width()>0 && icon->Get_Height()>0 &&
                        icon->Get_Width()<=128 && icon->Get_Height()<=128) {
                        static BSurface scratch(128,128,2);
                        scratch.Fill(Color(armed?0x74542a:card.enabled?0x225464:0x263646));
                        Draw_Shape(scratch,*CameoDrawer,icon,0,Point2D(0,0),scratch.Get_Rect(),SHAPE_WIN_REL);
                        const int scale=(std::max)(icon->Get_Width(),icon->Get_Height());
                        const int iw=(std::max)(1,icon->Get_Width()*side/scale),ih=(std::max)(1,icon->Get_Height()*side/scale);
                        dst->Blit_From(Rect(into.X+(side-iw)/2,into.Y+(side-ih)/2,iw,ih),scratch,
                            Rect(0,0,icon->Get_Width(),icon->Get_Height()),false,true);
                        iconDrawn=true;
                    }
                }
            }
            Box textBox=b;if (iconDrawn) {textBox.x+=36;textBox.w-=36;}
            swprintf_s(label,L"%hs",card.id);
            Label(*dst,textBox,2,armed?L"\u518d\u6b21\u70b9\u51fb\u786e\u8ba4":Local(row.title,label),card.enabled?0xffedbd:0x99adbc);
            if (status.used&(uint64_t(1)<<i)) swprintf_s(label,L"\u5df2\u4f7f\u7528");
            else swprintf_s(label,L"%d/%d  %d\u70b9  $%d",row.level,row.levels,row.points,row.cash);
            Label(*dst,textBox,b.h-19,label,card.enabled?0xd0f3ff:0x93a7b5);
        }
    }
    PublishHud(region.x,region.y,region.w,region.h,slot);
}
}
namespace GameExtensions::Counters {
void DispatchChoice(HouseClass& owner) {
    auto& s=Choices::s;
    if (s.pending<0 || &owner!=PlayerPtr) return;
    const int index=s.pending;
    s.pending=-1;
    if (s.owner==int(owner.HeapID) && s.revision==ServiceRevision() && !owner.IsDefeated)
        Run(YR_CT_PICK,&owner,s.request,nullptr,nullptr,index);
}
}
