// SPDX-License-Identifier: GPL-3.0-or-later
// Local presentation only. No simulation command or object collection traversal.
#include "client_plans.h"
#include "optional_policies.h"
namespace GameExtensions {
namespace PlatformMenu {
static int page=-1;
static Choices::Box box{};
constexpr unsigned slot=YR::Display::BattleHud::PlatformSlot;
constexpr unsigned subSlot=YR::Display::BattleHud::PlatformSubSlot;
static int category=-1;
static bool external{};
struct Input {
    int page{-1},category{-1};
    bool external{};
    Choices::Box box{},buttons[4]{},rows[4]{};
    uint64_t services{};
};
static YR::Display::HudInputs<Input> inputs;
constexpr int RowCount(int c) {return c==0 ? 3 : c==1 ? 1 : c==2 ? 4 : 0;}
void Close() {
    page=category=-1;external=false;
    YR::Display::battleHud.mask&=~((1u<<slot)|(1u<<subSlot));
}
void Select(int row) {
    if (page==0) {
        if (row==0) page=1;
        else if (row==1) {Close();OpenProtocol();}
        else if (row==2) page=2;
        else Close();
    } else if (page==1) {
        if (row<3) {YR::Display::Select_Overlay_State(row);Close();}
        else page=0;
    } else {
        using YR::Display::ZoomKey;
        const auto key=row==0?ZoomKey::In:row==1?ZoomKey::Out:row==2?ZoomKey::Reset:ZoomKey::Fit;
        Close();YR::Display::Battlefield_Zoom_Command(key);
    }
}
void SelectExternal(int row) {
    if (category<0) {
        if (row==3) Close(); else category=row;
    } else if (row<RowCount(category)) {
        if (category==1) {Close();OpenProtocol();}
        else {page=category==0 ? 1 : 2;Select(row);}
    }
}
bool Pointer(int x,int y,int button) {
    const auto* shown=inputs.Shown();
    if (!shown) return false;
    // The visible menu remains modal until the replacement really appears.
    // No input can select a row on a page which has not been displayed.
    if (page!=shown->page || category!=shown->category || external!=shown->external ||
        shown->services!=ServiceRevision()) return true;
    const auto& box=shown->box;
    if (button && shown->external) {
        if (button==2) {Close();return true;}
        for (int i=0;i<4;++i) if (Choices::Inside(shown->buttons[i],x,y)) {
            category=-1;SelectExternal(i);return true;
        }
        for (int i=0;i<RowCount(category);++i) if (Choices::Inside(shown->rows[i],x,y)) {
            SelectExternal(i);return true;
        }
        Close();return true;
    }
    if (button) {
        if (button==2 || !Choices::Inside(box,x,y)) Close();
        else {const int row=(y-box.y-27)/27;if (y>=box.y+27 && unsigned(row)<4) Select(row);}
    }
    return true; // The open menu blocks map/sidebar input, including outside clicks.
}
bool External(Surface& dst,Input& picture) {
    using namespace YR::Display;
    if (!Yard::ExternalPlatformMenu()) return false;
    const auto* provider=Policies::Tail<YR_PlatformHudV1>("Phobos.HUD");
    if (!provider || !provider->menu_layout) return false;
    const auto& radar=floatingRadar;
    const int w=std::min(HudWidth(),dst.Get_Width()),h=std::min(HudHeight(),dst.Get_Height());
    const int grip=radar.hidden && radar.width ? radar.left+radar.width-radar.GripWidth() : -1;
    YR_MenuLayoutV1 a{};
    const auto source=battleCapture.Read();
    if (provider->menu_layout(w,h,grip,radar.GripHeight()/2,category,&a,sizeof(a))!=1 ||
        source!=battleCapture.Read() || picture.services!=ServiceRevision() ||
        picture.page!=page || picture.category!=category) return false;
    if (a.button<24 || a.button>80 || a.row<20 || a.row>64 || a.gap<2 || a.gap>16 ||
        a.width<96 || a.width>512) return false;
    const int n=RowCount(category);
    box={a.x,a.y,a.button+2*a.gap,4*a.button+5*a.gap};
    const Choices::Box sub{a.sub_x,a.sub_y,a.width,n*(a.row+a.gap)+a.gap};
    auto valid=[&](Choices::Box b) {return b.x>=0 && b.y>=0 && b.x<=w-b.w && b.y<=h-b.h;};
    if (!valid(box) || (n && !valid(sub))) return false;
    const auto mouse=MouseCursor ? MouseCursor->Get_Mouse_Point() : Point2D(-1,-1);
    auto frame=[&](Choices::Box b,int edge,int fill) {
        Choices::Fill(dst,b,edge);
        Choices::Fill(dst,{b.x+1,b.y+1,b.w-2,b.h-2},fill);
    };
    auto paint=[&](Choices::Box b,bool active) {
        const bool hot=active || Choices::Inside(b,mouse.X,mouse.Y);
        frame(b,hot ? a.accent : a.edge,hot ? a.highlight : a.normal);
    };
    frame(box,a.edge,a.panel);
    static const wchar_t* labels[]={L"\u663e\u793a",L"\u534f\u8bae",L"\u7f29\u653e",L"X"};
    // Only four buttons plus the active submenu. No service or art retained.
    for (int i=0;i<4;++i) {
        auto& b=picture.buttons[i];
        b={box.x+a.gap,box.y+a.gap+i*(a.button+a.gap),a.button,a.button};
        paint(b,i==category);
        Surface* art=nullptr;
        if (i<3 && a.icons[i][0] && memchr(a.icons[i],0,sizeof(a.icons[i])))
            art=AresUI::Picture(a.icons[i]);
        if (art && art->Get_Width()>0 && art->Get_Height()>0)
            dst.Blit_From(Rect(b.x+2,b.y+2,b.w-4,b.h-4),*art,art->Get_Rect(),false,true);
        else Choices::Label(dst,b,(b.h-17)/2,labels[i],i==category ? a.accent : a.text);
    }
    PublishHud(box.x,box.y,box.w,box.h,slot);
    if (n) {
        static const wchar_t* items[3][4]={
            {L"1  \u5b8c\u6574\u663e\u793a",L"2  \u4ec5\u4fdd\u7559\u5c0f\u5730\u56fe",L"3  \u5b8c\u5168\u9690\u85cf"},
            {L"1  \u6253\u5f00\u534f\u8bae\u9762\u677f"},
            {L"1  \u653e\u5927",L"2  \u7f29\u5c0f",L"3  \u590d\u4f4d",L"4  \u5168\u56fe"}};
        frame(sub,a.edge,a.panel);
        for (int i=0;i<n;++i) {
            auto& b=picture.rows[i];
            b={sub.x+a.gap,sub.y+a.gap+i*(a.row+a.gap),sub.w-2*a.gap,a.row};
            paint(b,false);
            Choices::Label(dst,b,(b.h-17)/2,items[category][i],a.text);
        }
        PublishHud(sub.x,sub.y,sub.w,sub.h,subSlot);
    }
    return true;
}
void Draw() {
    if (page<0) return;
    if (!GameInFocus || !UIInteractive() ||
        !Yard::Layout().enabled || Session.Messages.Is_Edit()) {Close();return;}
    auto* dst=HudSurface();if (!dst) {Close();return;}
    YR::Display::battleHud.mask&=~(1u<<subSlot);
    // A provider can post a menu change or reenter the screen. Do not
    // keep a writable reference to a publication slot across that call.
    const auto source=YR::Display::battleCapture.Read();
    Input frame;
    frame.services=ServiceRevision();
    frame.page=page;
    frame.category=category;
    frame.external=External(*dst,frame);
    if (source!=YR::Display::battleCapture.Read() || frame.services!=ServiceRevision() ||
        frame.page!=page || frame.category!=category) return;
    external=frame.external;
    if (external) {frame.box=box;inputs.Begin()=frame;return;}
    category=-1;
    box={std::max(0,HudWidth()-260),std::max(0,(HudHeight()-144)/2),240,140};
    frame.category=-1;
    frame.box=box;
    Choices::Fill(*dst,box,0x112536);
    Choices::Label(*dst,box,4,L"\u5e73\u53f0\u83dc\u5355",0xffd77a);
    static const wchar_t* rows[3][4]={{L"1  \u4fa7\u8fb9\u680f\u663e\u793a",L"2  \u6307\u6325\u534f\u8bae",L"3  \u89c6\u91ce\u7f29\u653e",L"4  \u5173\u95ed"},
        {L"1  \u5b8c\u6574\u4fa7\u8fb9\u680f",L"2  \u4ec5\u96f7\u8fbe",L"3  \u5168\u90e8\u9690\u85cf",L"4  \u8fd4\u56de"},
        {L"1  \u653e\u5927",L"2  \u7f29\u5c0f",L"3  \u6062\u590d 100%",L"4  \u9002\u5e94\u5730\u56fe"}};
    for (int i=0;i<4;++i) Choices::Label(*dst,box,30+27*i,rows[page][i],0xe8edf2);
    PublishHud(box.x,box.y,box.w,box.h,slot);
    inputs.Begin()=frame;
}
}
bool PlatformMenuOpen() {return PlatformMenu::page>=0;}
bool TogglePlatformMenu() {
    if (!UIInteractive() || !Yard::Layout().enabled || Session.Messages.Is_Edit()) return false;
    if (PlatformMenuOpen()) PlatformMenu::Close();else PlatformMenu::page=0;
    return true;
}
bool PlatformMenuKey(unsigned key) {
    if (Session.Messages.Is_Edit()) return false;
    const bool menuKey=key==VK_ESCAPE || (key>='1' && key<='4');
    // Closing the producer does not clear the still-visible menu. Its
    // number keys must not leak through to a control group on the map.
    if (!PlatformMenuOpen()) return menuKey && PlatformMenu::inputs.Shown();
    const YR::Display::HudEvent event;
    if (!UIInteractive()) {PlatformMenu::Close();return menuKey && PlatformMenu::inputs.Shown();}
    if (!event.Current()) return menuKey;
    if (PlatformMenu::external && key==VK_ESCAPE && PlatformMenu::category>=0) {PlatformMenu::category=-1;return true;}
    if (key==VK_ESCAPE) {PlatformMenu::Close();return true;}
    const auto* shown=PlatformMenu::inputs.Shown();
    if (key>='1' && key<='4' && (!shown || shown->page!=PlatformMenu::page ||
        shown->category!=PlatformMenu::category || shown->external!=PlatformMenu::external ||
        shown->services!=ServiceRevision())) return true;
    if (PlatformMenu::external && key>='1' && key<='4') {PlatformMenu::SelectExternal(int(key-'1'));return true;}
    if (key>='1' && key<='4') {PlatformMenu::Select(int(key-'1'));return true;}
    return false;
}
}
