// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui_tutorial_runtime.h"
#include "ui_tutorial_layout.h"
#include "pause_footer.h"
#include "display/cpu_presenter.h"
#include <commctrl.h>
#include <cstdio>
#include <cstdlib>
using namespace YR::Tutorial;

namespace {
void check(bool ok, int line) {
    if(!ok){std::fprintf(stderr,"tutorial check failed on line %d, Win32 %lu\n",line,GetLastError());std::exit(2);}
}
#define REQUIRE(...) check(!!(__VA_ARGS__),__LINE__)
POINT center(Box b){return {b.x+b.w/2,b.y+b.h/2};}
Config parse(const char* data) {
    Config cfg;
    unsigned line=0;
    REQUIRE(Parse(data,cfg,line));
    return cfg;
}
Control lookup(const Target& t,Box) {
    if(t.kind==Kind::Credits)return {{1112,0,168,38},0,false,true};
    if(t.kind==Kind::Battle)return {{0,0,1112,720},0,false,true};
    if(t.kind==Kind::Repair)return {{20,230,45,30},0,false,true};
    if(t.kind==Kind::Sell)return {{78,230,45,30},0,false,true};
    if(!observed.ambiguous&&observed.drawn)return {observed.drawn,0,false,true};
    return {};
}
Scene scene(HWND window) {
    return {window,nullptr,0,{0,0,1280,720},true,false,false,true,false,false,lookup};
}
void click(Guide& guide,Scene s,Box b,bool take) {
    REQUIRE(b);
    REQUIRE(guide.mouse(s,WM_LBUTTONDOWN,center(b))==take);
    REQUIRE(guide.mouse(s,WM_LBUTTONUP,center(b))==take);
}
void parser() {
    for(const auto key:{"HUD.Selected","HUD.Banner","HUD.SuperWeapons","HUD.SuperToggle","HUD.Tooltip",
        "HUD.Lines","HUD.Mission","HUD.Upgrade","HUD.Lighting","HUD.Observer","HUD.Unique","HUD.Balance",
        "HUD.Platform","HUD.PlatformSub","HUD.Performance","HUD.Cinema","HUD.Controls","HUD.SidebarBalance",
        "HUD.Subtitle","HUD.Brief","HUD.Protocol"}){
        Target parsed;
        REQUIRE(ParseTarget(key,parsed) && HudSlot(parsed.kind)<YR::Display::BattleHud::TutorialSlot);
    }
    REQUIRE(HudSlot(Kind::Replay)!=HudSlot(Kind::Lines));
    auto c=parse("[UITutorial]\nEnabled=yes\n[Step1]\nTarget=Screen\nText=Testing\n");
    unsigned line=0;
    for(auto line2:{"Target=Fake","Target=Sidebar.Tab.6","Target=Dialog.181.0","Target=Protocol.-2",
        "Target=Sidebar\nAdvance=Close","Target=Dialog.245\nAdvance=Change","Target=Screen\nArea=0,500,1000,501",
        "Target=Battle\n[Step3]","Target=Sidebar\nText=","Target=Sidebar\nAdvance=Kill","Target=Sidebar\nUnknown=1"}){
        const auto data=std::string("[UITutorial]\nEnabled=yes\n[Step1]\nText=invalid\n")+line2;
        REQUIRE(!Parse(data,c,line)&&line>=5&&c.enabled&&c.steps[0].text=="Testing");
    }
    REQUIRE(!parse("[UITutorial]\nEnabled=no").enabled);
    REQUIRE(Wide("\xff").empty());
    REQUIRE(Wide("曙光") == L"曙光");
    REQUIRE(Within({11,30,300,100},{100,50,300,450})==Box{41,35,90,45});
    REQUIRE(!Clip({0,0,10,10},{10,0,10,10}));
}
void battle(HWND window) {
    Guide guide;
    auto s=scene(window);
    guide.configure(parse("[UITutorial]\nEnabled=1\n[Step1]\nTarget=Sidebar.Repair\nText=Click\nAdvance=RepairOn\n"
        "[Step2]\nTarget=Sidebar.Sell\nText=Sell\nAdvance=Click\n[Step3]\nTarget=Screen\nText=Done\n"));
    REQUIRE(!guide.prepare(s).mask&&!guide.key(s,WM_KEYDOWN,VK_F1,false,false));
    REQUIRE(guide.key(s,WM_KEYDOWN,VK_F1,true,false));
    REQUIRE(guide.key(s,WM_KEYDOWN,VK_F1,true,true));
    REQUIRE(guide.key(s,WM_KEYUP,VK_F1,false,false));
    REQUIRE(guide.prepare(s).mask&&guide.index()==0);
    auto& img=guide.canvas();
    auto revision=img.revision;
    REQUIRE(guide.prepare(s).mask&&img.revision==revision&&!img.next);
    REQUIRE(!Clip(img.card,img.ring));
    click(guide,s,guide.controls().target,false);
    REQUIRE(guide.prepare(s).mask&&guide.index()==0);
    s.repair=true;
    REQUIRE(guide.prepare(s).mask&&guide.index()==1);
    auto target=guide.controls().target;
    REQUIRE(!guide.mouse(s,WM_LBUTTONDOWN,center(target)));
    REQUIRE(!guide.mouse(s,WM_LBUTTONUP,{20,10})&&guide.index()==1);
    click(guide,s,target,false);
    REQUIRE(guide.index()==2&&guide.prepare(s).mask);
    auto button=img.next;
    REQUIRE(guide.mouse(s,WM_LBUTTONDOWN,center(button)));
    s.focused=false;
    REQUIRE(!guide.prepare(s).mask&&guide.mouse(s,WM_LBUTTONUP,center(button)));
    s.focused=true;
    REQUIRE(guide.prepare(s).mask&&guide.index()==2);
    click(guide,s,img.next,true);
    REQUIRE(!guide.prepare(s).mask&&guide.index()<0&&!observed.wanted);
    REQUIRE(!guide.mouse(s,WM_LBUTTONDOWN,center(button)));
    REQUIRE(!guide.key(s,WM_KEYDOWN,VK_ESCAPE,true,false));
}
void lifecycle(HWND host) {
    Guide g;
    auto s=scene(host);
    g.configure(parse("[UITutorial]\nEnabled=1\nAutoStart=1\n[Step1]\nTarget=Loading\nText=Loading\n"
        "[Step2]\nTarget=Widget.Launch\nText=Launch\n[Step3]\nTarget=Selected.Health\nOptional=1\nText=Health\n"));
    REQUIRE(!g.prepare(s).mask && g.index()<0);
    s.loading=true;
    REQUIRE(g.prepare(s).mask && g.index()==0 && !g.canvas().skip && !g.canvas().next);
    click(g,s,g.canvas().card,false);
    s.loading=false;
    REQUIRE(!g.prepare(s).mask && g.index()==1);
    BeginFrame();
    Widget(L"Launch",{110,80,77,40});
    Widget(L"Launch",{310,80,77,40});
    REQUIRE(g.prepare(s).mask && !g.canvas().ring);
    BeginFrame();
    Widget(L"Launch",{110,80,77,40});
    REQUIRE(g.prepare(s).mask && g.canvas().ring.contains(130,100));
    s.movie=true;
    REQUIRE(!g.prepare(s).mask);
    s.movie=false;
    REQUIRE(g.prepare(s).mask && g.index()==1);
    click(g,s,g.canvas().next,true);
    REQUIRE(!g.prepare(s).mask && g.index()==2);
    BeginFrame();
    REQUIRE(!g.prepare(s).mask && g.index()<0 && !g.observing());
    REQUIRE(!g.prepare(s).mask);
    Step row;
    REQUIRE(ParseTarget("Dialog.42.107.Row.2",row.target));
    row.advance=Advance::Change;
    State state;
    REQUIRE(!state.ready(row,true,42,false,false,true,0));
    REQUIRE(!state.ready(row,true,42,false,false,true,1));
    REQUIRE(state.ready(row,true,42,false,false,true,2));
    g.configure(parse("[UITutorial]\nEnabled=1\nAutoStart=1\n[Step1]\nTarget=Battle\nText=Demo\n"));
    REQUIRE(g.prepare(s).mask && g.index()==0);
    s.battle=false;
    REQUIRE(!g.prepare(s).mask && g.index()<0 && !observed.wanted);
}

void geometry(){
    using namespace YR::Display;
    unsigned tested=0;
    for(int w:{1280,1920,2560})for(int scale:{100,125,150,175,200}){
        const int h=w*9/16;
        Set_Sidebar_Scale_Percent(Fit_Sidebar_Scale(scale,w,h));
        for(int left:{0,w-Sidebar_Screen_Width()}){
            for(Box original:{Box{20,166,60,24},Box{90,166,60,24},Box{0,0,168,38},Box{14,38,140,120}}){
                const auto p=center(Docked(original,left));
                REQUIRE(original.contains(Sidebar_To_Design(p.x-left),Sidebar_To_Design(p.y)));
                ++tested;
            }
        }
        for(int cols=1;cols<=7;++cols){
            BuildGrid g{};
            g.nativeCells=true;g.pitch=63;g.sourceY=228;g.columns=cols;
            g.width=Modular_Grid_Width(g.pitch,cols);g.left=w-g.width;
            g.top=Sidebar_To_Screen(197);g.rowHeight=g.RowHeight();
            g.header=Sidebar_To_Screen(31);g.height=g.header+2*g.rowHeight;
            g.lower={0,0,2,0,2*cols,0};
            for(int slot=0;slot<2*cols;++slot){
                auto b=Icon(g,slot);
                REQUIRE(b&&g.SlotAt(center(b).x,center(b).y)==slot);
                REQUIRE(g.SlotAt(b.x,b.y)==slot&&g.SlotAt(b.right()-1,b.bottom()-1)==slot);
                ++tested;
            }
            auto before=Icon(g,cols);
            g.lower.offset=cols;
            REQUIRE(g.Entry(0).index==cols&&Icon(g,0).y+g.rowHeight==before.y);
            g.slide=1;
            REQUIRE(!Icon(g,0));
            g.slide=0;g.six=true;
            for(int tab=0;tab<6;++tab){
                auto p=center(Tab({},g,tab,197));
                REQUIRE(g.CategoryAt(p.x,p.y)==tab);
            }
            for(bool shell:{false,true}){
                auto r=Fit_Radar_Layout(Floating_Radar_Layout(w,197),h,63,cols,shell,true);
                for(Box original:{Box{0,0,168,38},Box{14,38,140,120},Box{20,166,60,24}}){
                    int x=-1,y=-1;
                    auto p=center(Floating(original,r,r.gauge));
                    REQUIRE(r.ToDesign(p.x,p.y+r.gauge,0,x,y)&&original.contains(x,y));
                    ++tested;
                }
                r.hidden=true;
                REQUIRE(!Floating({0,0,168,38},r,0));
            }
        }
    }
    Set_Sidebar_Scale_Percent(100);
    BattlePresentation layout{};
    layout.sourceWorld={0,10,1600,910};layout.logicalWorld={0,10,800,460};
    REQUIRE(World({400,110,100,10},layout,{})==Box{200,60,50,5});
    layout.crop={400,30,1200,430};layout.image={0,25,800,425};
    layout.shift=12;layout.shake={1,-1};
    REQUIRE(World({440,50,100,10},layout,{})==Box{29,44,100,10});
    REQUIRE(!World({40,50,100,10},layout,{}));
    std::printf("%u sidebar and floating-panel hit tests passed\n",tested);
}

void layers(HWND mainWindow){
    using namespace YR::Display;
    Guide g;
    g.configure(parse("[UITutorial]\nEnabled=yes\nAutoStart=yes\n[Step1]\nTarget=Sidebar.Repair\nShape=Ellipse\n"
        "Title=进入维修模式\nText=点击扳手，进入维修模式。\n"));
    auto s=scene(mainWindow);
    CpuFrame frame;
    for(SIZE size:{SIZE{640,480},SIZE{1280,720},SIZE{1920,1080},SIZE{3840,2160}}){
        s.screen={0,0,int(size.cx),int(size.cy)};
        auto hud=g.prepare(s);
        REQUIRE(TutorialFits(hud,size)&&!TutorialFits(hud,{size.cx+1,size.cy}));
        auto& c=g.canvas();
        REQUIRE(c.card&&Clip(c.card,s.screen)==c.card&&c.next&&c.skip&&c.pages==1);
        std::vector<unsigned short> src(size.cx*size.cy,0x2123);
        WindowPresentation::FrameView view{src.data(),int(size.cx),int(size.cy),size_t(size.cx)*2};
        REQUIRE(frame.Compose(view,size,{}, {},FrameDamage::Full(),true)==S_OK);
        auto pixel=[&](POINT p){return static_cast<const std::uint32_t*>(frame.View().pixels)[p.y*size.cx+p.x];};
        const auto original=pixel({0,0});
        frame.Overlay_Guide(hud);
        REQUIRE(pixel(center(c.ring))==original&&pixel(center(c.card))!=original);
        REQUIRE(pixel({c.next.x+1,c.next.y+1})!=original);
        REQUIRE(frame.Compose(view,size,{}, {},{},true)==S_OK);
        REQUIRE(pixel(center(c.card))==original);
    }
    g.stop();
    auto c=parse("[UITutorial]\nEnabled=yes\nAutoStart=yes\n[Step1]\nTarget=Screen\nText=P\n");
    c.steps.front().text=std::string(1100,'A');
    s.screen={0,0,640,480};
    g.configure(std::move(c));
    REQUIRE(g.prepare(s).mask&&g.canvas().pages>1);
    int n=g.canvas().pages;
    for(int i=0;i<n;++i){
        REQUIRE(g.prepare(s).mask&&g.index()==0);
        click(g,s,g.canvas().next,true);
    }
    REQUIRE(!g.prepare(s).mask);
}
INT_PTR CALLBACK testDialog(HWND,UINT msg,WPARAM,LPARAM) {return msg==WM_INITDIALOG;}
HWND createDialog(HMODULE data,HWND host,int id){
    HWND dialog{};
    if(data){
        auto resource=FindResourceW(data,MAKEINTRESOURCEW(id),RT_DIALOG);
        REQUIRE(resource);
        auto templ=static_cast<LPCDLGTEMPLATE>(LockResource(LoadResource(data,resource)));
        REQUIRE(templ);
        dialog=CreateDialogIndirectParamW(GetModuleHandleW(nullptr),templ,host,testDialog,0);
    }else{
        dialog=CreateWindowExW(0,L"STATIC",L"",WS_CHILD,0,0,800,554,host,nullptr,nullptr,nullptr);
        auto child=[&](int item,const wchar_t* klass,int x,int y,int w){
            REQUIRE(CreateWindowExW(0,klass,L"",WS_CHILD|WS_VISIBLE,x,y,w,30,dialog,
                reinterpret_cast<HMENU>(INT_PTR(item)),GetModuleHandleW(nullptr),nullptr));
        };
        if(id==181)child(1313,L"BUTTON",610,200,110);
        if(id==3003)child(1322,TRACKBAR_CLASSW,210,90,180);
        child(1670,L"BUTTON",610,430,110);
    }
    REQUIRE(dialog&&!IsWindowVisible(dialog));
    ShowWindow(dialog,SW_SHOWNOACTIVATE);
    REQUIRE(!IsWindowVisible(dialog)); // hidden parent
    return dialog;
}
void pauseFooter(HWND host,HMODULE data) {
    using namespace YR::PauseFooter;
    const YR_PauseInfoV1 info{sizeof(YR_PauseInfoV1),L"Test v1",L"About",L"Test credits",L"Back"};
    for(int id:{181,255,3002}) {
        HWND dialog=createDialog(data,host,id);
        Add(dialog,nullptr);
        auto invalid=info;
        --invalid.struct_size;
        Add(dialog,&invalid);
        invalid=info;
        for(auto& c:invalid.title)c=L'x';
        Add(dialog,&invalid);
        REQUIRE(!Button(dialog)&&!GetDlgItem(dialog,Version));
        Add(dialog,&info);
        HWND button=Button(dialog),label=GetDlgItem(dialog,Version);
        REQUIRE(button&&label&&button==GetDlgItem(dialog,About));
        Add(dialog,&info);
        REQUIRE(button==Button(dialog)&&label==GetDlgItem(dialog,Version));
        for(int width:{640,800,1920}) {
            int height=width==640?480:width==800?600:1080;
            REQUIRE(MoveWindow(dialog,0,0,width,height,FALSE));
            REQUIRE(MoveWindow(GetDlgItem(dialog,Help),8,height-25,360,18,FALSE));
            REQUIRE(MoveWindow(GetDlgItem(dialog,Controls),width-162,100,160,34,FALSE));
            Finish(dialog,&info);
            RECT a{},b{},h{},c{};
            REQUIRE(Button(dialog)&&GetWindowRect(label,&a)&&GetWindowRect(button,&b));
            REQUIRE(GetWindowRect(GetDlgItem(dialog,Help),&h)&&GetWindowRect(GetDlgItem(dialog,Controls),&c));
            REQUIRE(a.left>=h.left&&a.right<b.left&&a.top==b.top&&a.bottom==b.bottom&&
                b.bottom<h.top&&b.right<=c.left&&b.right-b.left==c.right-c.left&&b.bottom-b.top==34);
        }
        REQUIRE(Click(dialog,MAKEWPARAM(About,BN_CLICKED),LPARAM(button)));
        REQUIRE(!Click(dialog,MAKEWPARAM(About,BN_CLICKED),LPARAM(label)));
        REQUIRE(!Click(dialog,MAKEWPARAM(About,BN_CLICKED),0));
        EnableWindow(dialog,FALSE);
        REQUIRE(!Click(dialog,MAKEWPARAM(About,BN_CLICKED),LPARAM(button)));
        RemovePropA(dialog,Property);
        REQUIRE(DestroyWindow(dialog));
    }
    std::puts("PASS pause footer on SP, internet and MP templates, 640/800/1920, validation and command routing");
}

void walkthrough(HWND host,const wchar_t* file,HMODULE data){
    Guide g;
    Config config;
    unsigned line=0;
    REQUIRE(Load(file,config,line)&&config.enabled&&!config.autoStart&&config.steps.size()==10);
    g.configure(std::move(config));
    auto s=scene(host);
    REQUIRE(!g.prepare(s).mask);
    REQUIRE(g.key(s,WM_KEYDOWN,VK_F1,true,false));
    REQUIRE(g.prepare(s).mask&&g.index()==0);
    click(g,s,g.canvas().next,true);
    REQUIRE(g.prepare(s).mask&&g.index()==1&&!g.canvas().next);
    s.repair=true;
    REQUIRE(g.prepare(s).mask&&g.index()==2);
    s.repair=false;
    REQUIRE(!g.prepare(s).mask&&g.index()==3);
    BeginFrame();
    REQUIRE(g.prepare(s).mask&&!g.canvas().ring&&g.canvas().next);
    Mark(Kind::SelectedHealth,{510,280,35,5});
    REQUIRE(g.prepare(s).mask&&g.canvas().ring.contains(510,280));
    BeginFrame();
    REQUIRE(g.prepare(s).mask&&!g.canvas().ring);
    Mark(Kind::SelectedHealth,{525,260,35,5});
    REQUIRE(g.prepare(s).mask&&g.canvas().ring.contains(540,260));
    const auto revision=g.canvas().revision;
    const auto card=g.canvas().card;
    BeginFrame();
    Mark(Kind::SelectedHealth,{566,277,35,5});
    REQUIRE(g.prepare(s).mask && g.canvas().revision==revision &&
        g.canvas().card.x==card.x+41 && g.controls().card.y==card.y+17);
    click(g,s,g.canvas().next,true);
    REQUIRE(g.prepare(s).mask&&g.index()==4);
    REQUIRE(!g.key(s,WM_KEYDOWN,VK_ESCAPE,false,false));
    auto change=[&](int id){
        if(s.dialog)REQUIRE(DestroyWindow(s.dialog));
        s.dialog=id?createDialog(data,host,id):nullptr;
        s.dialogId=id;
    };
    change(181);
    REQUIRE(g.prepare(s).mask&&g.index()==5&&g.canvas().ring);
    auto before=g.controls().target;
    REQUIRE(SetWindowPos(s.dialog,nullptr,43,38,0,0,SWP_NOSIZE|SWP_NOACTIVATE|SWP_NOZORDER));
    REQUIRE(g.prepare(s).mask&&g.controls().target.x==before.x+43);
    auto button=GetDlgItem(s.dialog,1313);
    ShowWindow(button,SW_HIDE);
    REQUIRE(g.prepare(s).mask&&!g.canvas().ring);
    ShowWindow(button,SW_SHOWNOACTIVATE);
    REQUIRE(g.prepare(s).mask&&g.canvas().ring);
    click(g,s,g.controls().target,false);
    REQUIRE(g.index()==5);
    change(0);
    REQUIRE(!g.prepare(s).mask&&g.index()==5);
    change(3003);
    HWND track=GetDlgItem(s.dialog,1322);
    REQUIRE(track);
    SendMessageW(track,TBM_SETRANGE,FALSE,MAKELONG(0,6));
    SendMessageW(track,TBM_SETPOS,TRUE,1);
    REQUIRE(g.prepare(s).mask&&g.index()==6&&g.canvas().ring&&!g.canvas().next);
    auto thumb=g.controls().target;
    REQUIRE(g.prepare(s).mask&&g.index()==6);
    SendMessageW(track,TBM_SETPOS,TRUE,5);
    Target query{};
    REQUIRE(ParseTarget("Dialog.3003.1322.Thumb",query));
    auto moved=Locate(host,s.dialog,query);
    REQUIRE(moved.sampled&&moved.value==5&&moved.rect.x>thumb.x);
    REQUIRE(g.prepare(s).mask&&g.index()==7&&g.canvas().ring);
    change(181);
    REQUIRE(g.prepare(s).mask&&g.index()==8&&g.canvas().ring);
    change(0);
    REQUIRE(g.prepare(s).mask&&g.index()==9);
    click(g,s,g.canvas().next,true);
    REQUIRE(!g.prepare(s).mask&&g.index()==-1);
    REQUIRE(g.key(s,WM_KEYDOWN,VK_F1,true,false));
    REQUIRE(g.prepare(s).mask);
    click(g,s,g.canvas().skip,true);
    REQUIRE(!g.prepare(s).mask);
    std::puts(data?"10-step lesson passed with game EXE dialog resources":"10-step lesson passed with hidden Win32 controls");
}
} // namespace

int wmain(int count,wchar_t** args) {
    INITCOMMONCONTROLSEX init{sizeof(init),ICC_BAR_CLASSES};
    REQUIRE(InitCommonControlsEx(&init));
    HWND window=CreateWindowExW(0,L"STATIC",L"",WS_POPUP,0,0,1280,720,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
    REQUIRE(window&&!IsWindowVisible(window));
    parser();geometry();battle(window);lifecycle(window);layers(window);
    REQUIRE(count==2||count==3);
    HMODULE data{};
    if(count==3) {
        data=LoadLibraryExW(args[2],nullptr,LOAD_LIBRARY_AS_DATAFILE|LOAD_LIBRARY_AS_IMAGE_RESOURCE);
        REQUIRE(data);
    }
    if(data) pauseFooter(window,data);
    walkthrough(window,args[1],data);
    if(data)REQUIRE(FreeLibrary(data));
    REQUIRE(DestroyWindow(window));
    std::puts("UI tutorial checks passed");
}
