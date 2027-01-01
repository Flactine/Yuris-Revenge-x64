// SPDX-License-Identifier: GPL-3.0-or-later
// Included by the pointer-only HUD fixture. No extension DLL is required.
void Check_Pointer_Tip_UI()
{
    const auto restore = battleCapture;
    battleCapture.Reset();
    GameExtensions::Tips::TipPixel special;
    special.Record(16,85,true);
    Require(special.Covers(16,85) && !special.Covers(17,85), "SW hit does not consume a gap");
    special.Record(16,85,false);
    Require(!special.Covers(16,85), "an empty SW hit clears the old decoration");
    special.Record(16,85,true);
    PhobosSelectedView view{};
    PhobosSelectedLayout layout{};
    view.width=240; view.height=180; view.selected=3;
    layout.bottom=180; layout.width=176; layout.height=80; layout.visible=2;
    const GameExtensions::Tips::SelectedTip selected(94,134,view,layout);
    Require(selected.Covers(94,134,view,layout) && !selected.Covers(95,134,view,layout),
        "only the provider-tested pixel belongs to the bottom panel");
    ++layout.first;
    Require(!selected.Covers(94,134,view,layout), "selected page invalidates a hit at the same point");
    --layout.first;
    ++view.selected;
    Require(!selected.Covers(94,134,view,layout), "selected roster changes the provider arguments");
    --view.selected;
    battleCapture.ChangeViewport();
    battleCapture.Presented(battleCapture.Output(),true);
    Require(!special.Covers(16,85) && !selected.Covers(94,134,view,layout),
        "completed resize cannot restore stale panel hits");
    battleCapture = restore;

    namespace UI = GameExtensions::Controls;
    UI::Scene scene(nullptr);
    UI::Client client;
    auto& api = *scene.Bind(client);
    const YR_ControlDescV1 left{sizeof(left),YR_UI_BUTTON,0,0,20,20,L"A"};
    const YR_ControlDescV1 right{sizeof(right),YR_UI_BUTTON,30,0,20,20,L"B"};
    const auto a=api.create(&client,&left), b=api.create(&client,&right);
    Require(a && b && api.open(&client,a,0) && api.open(&client,b,0), "two separated button widgets");
    Require(!scene.BlocksTip(240,180,5,5,true), "unresolved widgets do not claim the cursor");
    Require(scene.Input(240,180,5,5,0,true) && scene.BlocksTip(240,180,5,5,true) &&
        scene.BlocksTip(240,180,5,5,true) && !scene.BlocksTip(240,180,6,5,true) &&
        !scene.BlocksTip(241,180,5,5,true), "widget ownership is a pure read of exact input");
    Require(!scene.Input(240,180,23,5,0,true) && !scene.BlocksTip(240,180,23,5,true),
        "empty gap between widgets remains over the map");
    Require(scene.Input(240,180,35,5,0,true) && scene.BlocksTip(240,180,35,5,true) &&
        api.close(&client,b) && !scene.BlocksTip(240,180,35,5,true), "removal invalidates a widget hit");
    const auto overlay = api.create(&client,&right);
    Require(overlay && api.open(&client,overlay,YR_UI_TACTICAL) && scene.Input(240,180,100,100,0,true) &&
        scene.BlocksTip(240,180,100,100,true) && !scene.BlocksTip(240,180,100,100,false),
        "modal widget covers only the matching audience");
    scene.Clear();
    Require(!scene.BlocksTip(240,180,100,100,true), "closed scene does not retain modal ownership");
    std::puts("PASS HUD tooltip ownership: precise widget gaps, modal panels, SW pixels, selected pages and completed resize.");
}
