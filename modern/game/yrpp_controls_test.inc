// SPDX-License-Identifier: GPL-3.0-or-later
void CheckControls() {
    using namespace GameExtensions::Controls;
    {
        Scene native(nullptr);
        Client client;
        const auto& api=*native.Bind(client);
        YR_ControlDescV1 desc{sizeof(desc),YR_UI_BUTTON,0,0,20,20,L"native"};
        const auto button=api.create(&client,&desc);
        int calls=0;
        api.bind_input(&client,button,YR_UI_CLICK,65,
            [](void* p,YR_Control,uint32_t,int32_t) { ++*static_cast<int*>(p); },&calls);
        api.open(&client,button,0);
        Verify(!native.BattleInput(100,100,2,2,1,true) && !calls,
            "native controls require a draw before their first click");
        const auto draw=[&] {
            const auto& list=native.DrawList(100,100);
            native.BeginBattleDraw();
            for (auto* n:list) native.BattleDrawn(*n,n->clip);
        };
        native.DrawList(100,100);
        Verify(!native.BattleInput(100,100,2,2,1,true),"layout queries do not publish native hits");
        draw();
        Verify(native.BattleInput(100,100,2,2,1,true) && calls==1 &&
            native.BattleShortcut(100,100,65) && calls==2,"drawn native controls accept click and shortcut");
        YR_ControlViewV1 view{};
        view.struct_size=sizeof(view); view.mask=YR_UI_POS; view.x=40;
        api.set_view(&client,button,&view);
        native.DrawList(100,100);
        Verify(native.BattleInput(100,100,2,2,1,true) && !native.BattleInput(100,100,42,2,1,true) &&
            !native.BattleShortcut(100,100,65) && calls==2,
            "moving consumes the old painted hit without activating an undrawn layout");
        draw();
        Verify(api.set_view(&client,button,&view) && native.BattleShortcut(100,100,65) && calls==3,
            "an identical layout refresh retains the displayed shortcut");
        Verify(native.BattleInput(100,100,42,2,1,true) && calls==4,"redraw publishes the moved control");
        view.mask=YR_UI_VISIBLE; view.visible=0;
        api.set_view(&client,button,&view);
        Verify(native.BattleInput(100,100,42,2,0,true) &&
            native.BattleInput(100,100,42,2,1,true) && calls==4,
            "hidden controls consume old painted hover and clicks until redrawn");
        draw();
        Verify(!native.BattleInput(100,100,42,2,1,true),"hidden redraw clears the old footprint");
        view.visible=1;
        api.set_view(&client,button,&view);
        Verify(!native.BattleInput(100,100,42,2,1,true),"showing a control waits for a matching draw");
        draw();
        api.close(&client,button);
        Verify(native.BattleInput(100,100,42,2,1,true) && calls==4,
            "closed controls retain only their old painted occlusion without a dangling borrow");
        draw();
        Verify(!native.BattleInput(100,100,42,2,1,true),"drawing an empty scene retires old occlusion");
    }
    {
        auto& capture=YR::Display::battleCapture;
        capture.Reset();
        Scene native(nullptr);
        Client client;
        const auto& api=*native.Bind(client);
        YR_ControlDescV1 desc{sizeof(desc),YR_UI_BUTTON,0,0,20,20,L"handoff"};
        const auto button=api.create(&client,&desc);
        int calls=0;
        api.bind_input(&client,button,YR_UI_CLICK,0,
            [](void* p,YR_Control,uint32_t,int32_t) { ++*static_cast<int*>(p); },&calls);
        api.open(&client,button,0);
        const auto draw=[&] {
            const auto& list=native.DrawList(100,100);
            native.BeginBattleDraw();
            for (auto* n:list) native.BattleDrawn(*n,n->clip);
        };
        const auto* page=reinterpret_cast<const Surface*>(uintptr_t(1));
        const auto* primary=reinterpret_cast<const Surface*>(uintptr_t(2));
        auto stamp=capture.Begin();
        draw();
        Verify(!native.BattleInput(100,100,2,2,1,true),"first candidate has no shown native hit");
        Verify(capture.Complete(stamp,page),"complete first widget page");
        capture.Copied(page,primary);
        Verify(!native.BattleInput(100,100,2,2,1,true),"copy alone does not expose widget input");
        capture.Presented(capture.Output(),true);
        Verify(native.BattleInput(100,100,2,2,1,true) && calls==1,"presentation exposes first widget page");
        YR_ControlViewV1 view{};
        view.struct_size=sizeof(view); view.mask=YR_UI_POS; view.x=40;
        api.set_view(&client,button,&view);
        stamp=capture.Begin();
        draw();
        const auto oldOnly=[&] {
            return native.BattleInput(100,100,2,2,1,true) &&
                !native.BattleInput(100,100,42,2,1,true) && calls==1;
        };
        Verify(oldOnly(),"candidate draw preserves old painted occlusion");
        Verify(capture.Complete(stamp,page) && oldOnly(),"completion preserves old widget input");
        capture.Copied(page,primary);
        Verify(oldOnly(),"primary copy still waits for widget presentation");
        capture.Presented(capture.Output(),true);
        Verify(!native.BattleInput(100,100,2,2,1,true) &&
            native.BattleInput(100,100,42,2,1,true) && calls==2,"presentation atomically moves widget input");
        stamp=capture.Begin();
        draw();
        Verify(native.BattleInput(100,100,42,2,0,true),"ordinary redraw retains the shown hit");
        struct Reenter {
            Scene& scene;
            const YR_ControlsV1& api;
            Client& client;
            bool missed{};
        } reenter{native,api,client};
        api.bind_input(&client,button,YR_UI_CLICK,0,
            [](void* p,YR_Control id,uint32_t,int32_t) {
                auto& r=*static_cast<Reenter*>(p);
                r.api.close(&r.client,id);
                r.missed=!r.scene.BattleInput(100,100,90,90,0,true);
            },&reenter);
        Verify(native.BattleInput(100,100,42,2,1,true) && reenter.missed,
            "reentrant retirement preserves the actual press consumption");
        Verify(native.BattleInput(100,100,42,2,1,true) && calls==2,
            "waiting redraw cannot dereference a retired shown target");
        stamp=capture.Begin();
        draw();
        Verify(capture.Complete(stamp,page),"complete empty widget page");
        capture.Copied(page,primary);
        capture.Presented(capture.Output(),true);
        Verify(!native.BattleInput(100,100,42,2,1,true),"shown empty page retires old widget hit");
        capture.Reset();
    }
    Scene scene([](const YR_ControlSkinV1& d){ return !std::strcmp(d.file,"valid.shp"); });
    Client a,b;
    auto& ui=*scene.Bind(a);
    const auto& other=*scene.Bind(b);
    YR_ServicesV1 registry{sizeof(registry),1,&a.api,nullptr,
        [](void* ctx,const char* name,uint32_t v,uint32_t bytes)->const void* {
            return !std::strcmp(name,YR_CONTROLS_SERVICE) && v==1 && bytes<=sizeof(YR_ControlsV1)?ctx:nullptr;
        }};
    YRpp::Runtime sdk;
    sdk.Connect(&registry);
    Verify(sdk.Controls()==&ui,"optional controls service");
    YR_ControlsV1 bad=ui;
    bad.struct_size=offsetof(YR_ControlsV1,refresh);
    registry.context=&bad;
    sdk.Connect(&registry);
    Verify(!sdk.Controls(),"undersized control table");
    bad=ui; bad.set_parent=nullptr;
    sdk.Connect(&registry);
    Verify(!sdk.Controls(),"missing control method");
    sdk.Disconnect();
    Verify(!sdk.Controls(),"forget UI context");
    auto make=[&](unsigned kind,int size=20) {
        YR_ControlDescV1 d{sizeof(d),kind,0,0,size,size,L"copy"};
        return ui.create(&a,&d);
    };
    Verify(!make(10) && !make(YR_UI_DIALOG,-1) && !ui.create(nullptr,nullptr),"bad control description");
    const auto root=make(YR_UI_DIALOG,100),page=make(YR_UI_PAGES,80),button=make(YR_UI_BUTTON);
    const auto box=make(YR_UI_CHECKBOX),icon=make(YR_UI_ICON_BUTTON);
    Verify(root && page && button && box && icon,"control creation");
    Verify(ui.set_parent(&a,page,root) && !ui.set_parent(&a,root,page) &&
           ui.set_parent(&a,button,page) && ui.set_parent(&a,box,page) && ui.set_parent(&a,icon,page),
           "acyclic owned tree");
    Verify(!other.close(&b,root) && !other.open(&b,root,0) && !other.set_parent(&b,button,0),"foreign handles");
    Verify(!ui.open(&a,button,0) && ui.open(&a,root,YR_UI_TACTICAL) && !ui.open(&a,root,0),"root/modal");
    Verify(scene.Input(240,180,130,110,1,true) && !scene.Input(240,180,130,110,1,false),"modal boundary");
    YR_ControlLayoutV1 layout{sizeof(layout),YR_UI_GRID,2,1,24,24,1,2};
    Verify(ui.layout(&a,page,&layout),"page layout");
    int index=-1,count=-1;
    Verify(ui.page_info(&a,page,&index,&count) && !index && count==2,"page count");
    Verify(!ui.select_page(&a,page,-1,0) && !ui.select_page(&a,page,INT32_MAX,1),"bad page");
    YR_ControlSkinV1 skin{sizeof(skin),0,0,0,0,"valid.shp"};
    Verify(ui.set_skin(&a,root,&skin) && !ui.set_skin(&a,page,&skin),"typed skin");
    skin.file="absent.shp";
    Verify(!ui.set_skin(&a,root,&skin),"resource failure");
    skin.file="../valid.shp";
    Verify(!ui.set_skin(&a,root,&skin) && scene.DrawList(240,180)[0]->file=="valid.shp","retain prior skin");
    wchar_t label[]=L"Copy me";
    YR_ControlTextV1 text{sizeof(text),1,60,label,L"Title",L"Tip"};
    Verify(ui.set_text(&a,button,&text),"button text");
    label[0]=L'x';
    Verify(scene.DrawList(240,180).size()==4 && scene.DrawList(240,180)[2]->text==L"Copy me" &&
           scene.DrawList(240,180)[2]->tip==L"Title\nTip","copied UTF16, current page only");
    struct Events {
        const YR_ControlsV1* api;
        int clicks{},toggles{},closed{},right{};
        static void __cdecl Call(void* user,YR_Control control,uint32_t event,int32_t checked) {
            auto& e=*static_cast<Events*>(user);
            auto& v=*e.api;
            if (event==YR_UI_CLICK) {
                ++e.clicks;
                Verify(!v.activate(v.context,control,0),"reentrant activation blocked");
            } else if (event==YR_UI_TOGGLE) e.toggles+=checked?1:10;
            else if (event==YR_UI_RIGHT_CLICK) ++e.right;
            else if (event==YR_UI_CLOSE) {
                ++e.closed;
                Verify(v.close(v.context,control) && !v.open(v.context,control,0),"revoke during callback");
            }
        }
    } events{&ui};
    Verify(ui.bind_input(&a,button,YR_UI_CLICK,'X',Events::Call,&events) &&
           ui.bind_input(&a,button,YR_UI_RIGHT_CLICK,0,Events::Call,&events) &&
           ui.bind_input(&a,box,YR_UI_TOGGLE,0,Events::Call,&events) &&
           ui.bind_input(&a,root,YR_UI_CLOSE,0,Events::Call,&events) &&
           !ui.bind_input(&a,root,YR_UI_CLICK,0,Events::Call,&events),"typed events");
    Verify(scene.Input(240,180,5,5,1,true) && scene.Input(240,180,5,5,2,true) &&
           scene.Shortcut(240,180,'X') && ui.activate(&a,button,0) &&
           events.clicks==3 && events.right==1,"input and explicit activation");
    const auto modal=make(YR_UI_PANEL);
    Verify(ui.open(&a,modal,YR_UI_SCREEN) && !ui.activate(&a,button,0) &&
           !scene.Shortcut(240,180,'X') && scene.Input(240,180,5,5,1,true) &&
           events.clicks==3 && ui.close(&a,modal),"top modal shields lower actions");
    Verify(scene.Input(240,180,5,5,0,true) && scene.Hover() && scene.Hover()->id==button,
           "same-position hit updates after close");
    Verify(scene.Input(240,180,26,3,1,true) && ui.set_checked(&a,box,1) && events.toggles==1 &&
           ui.set_checked(&a,box,0) && events.toggles==11,"checkbox dispatch on change only");
    YR_ControlViewV1 v{sizeof(v),YR_UI_ENABLED};
    Verify(ui.set_view(&a,root,&v) && scene.Input(240,180,5,5,1,true) &&
           !scene.Shortcut(240,180,'X') && !ui.activate(&a,button,0) && events.clicks==3,"disabled ancestor");
    v.enabled=1; v.mask|=YR_UI_ANCHOR; v.anchor=YR_UI_CENTER;
    Verify(ui.set_view(&a,root,&v) && scene.DrawList(240,180)[0]->bounds.x==70 &&
           scene.DrawList(300,180)[0]->bounds.x==100,"anchor and resized viewport");
    Verify(ui.select_page(&a,page,1,1) && !ui.activate(&a,button,0) &&
           scene.DrawList(240,180).size()==3 && scene.DrawList(240,180).back()->id==icon,"inactive page");
    Verify(ui.set_parent(&a,icon,0) && ui.page_info(&a,page,&index,&count) &&
           count==1 && !index,"clamp after removal");
    Verify(scene.Shortcut(240,180,27) && events.closed==1 && scene.Empty() && scene.Count()==1 &&
           !ui.activate(&a,button,0) && !ui.close(&a,root),"close tree on escape, detached survives");
    const auto list=make(YR_UI_LIST,100),strip=make(YR_UI_STRIP),child=make(YR_UI_LABEL);
    int32_t widths[]={37,42};
    layout.widths=widths;
    Verify(ui.layout(&a,list,&layout) && ui.set_parent(&a,icon,list) && ui.set_parent(&a,child,list) &&
           ui.open(&a,list,0) && ui.refresh(&a,list) && !ui.refresh(&a,child),"list refresh");
    widths[0]=1;
    Verify(scene.DrawList(120,120).back()->bounds.x==38,"own list widths");
    Verify(ui.refresh(&a,list) && scene.DrawList(120,120).size()==3 &&
           scene.DrawList(120,120).back()->bounds.x==38,"local list refresh preserves paint order");
    layout.mode=YR_UI_ROW; layout.widths=nullptr;
    Verify(ui.layout(&a,strip,&layout) && ui.refresh(&a,strip),"icon strip");
    YR_ControlDescV1 d{sizeof(d),YR_UI_PANEL,0,0,40,40};
    const auto foreign=other.create(&b,&d);
    Verify(!ui.set_parent(&a,list,foreign) && !other.set_parent(&b,foreign,child) &&
           ui.close(&a,0) && scene.Count()==1 && other.open(&b,foreign,0),"owner close all");
    bool offThread=true;
    std::thread worker([&]{ offThread=other.close(&b,foreign)!=0; });
    worker.join();
    Verify(!offThread && scene.Count()==1,"wrong thread rejected");
    scene.Clear();
    Verify(!other.close(&b,foreign) && make(YR_UI_PANEL)!=foreign,"reset generation");
    const auto anchor=make(YR_UI_PANEL);
    auto leaf=anchor;
    for (int level=1;level<24;++level) {
        auto item=make(YR_UI_PANEL);
        Verify(item && ui.set_parent(&a,item,leaf),"bounded depth");
        leaf=item;
    }
    Verify(!ui.set_parent(&a,make(YR_UI_PANEL),leaf) && !ui.set_parent(&a,anchor,leaf),"depth and cycle limit");
    scene.Shutdown();
    Verify(!ui.close(&a,0) && !make(YR_UI_LABEL) && !scene.Count(),"disconnect revokes all");
}
