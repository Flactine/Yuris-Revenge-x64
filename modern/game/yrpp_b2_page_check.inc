// SPDX-License-Identifier: GPL-3.0-or-later
{
    namespace UI = GameExtensions::Battle::LocalUI;
    CHECK(UI::ShowRoutes(true,false) && !UI::ShowRoutes(true,true) && !UI::ShowRoutes(false,false));
    CHECK(UI::Flag(YR_B_UI_CENTER_PAUSE) && UI::CenterOffset(1280,168,640)==236 &&
        UI::CenterOffset(720,32,480)==104 && UI::CenterOffset(640,168,480)==-4);
    CHECK(UI::Flag(YR_B_UI_HIDE_EMPTY) && !UI::ClearStart(true,true,false) &&
        UI::ClearStart(true,true,true) && UI::ClearStart(true,false,false) && !UI::ClearStart(false,false,true));
    YR_SidebarConfigV2 cfg{};
    CHECK(!UI::StageNote("B2:NOTE",500,2));
    const auto note = UI::RequestNote(cfg,nullptr,false,true,640,480);
    CHECK(!strcmp(note.key,"B2:NOTE") && note.width==500 && note.lines==2);
    CHECK(!UI::StageNote("B2:NOTE",500,2));
    CHECK(!UI::RequestNote(cfg,nullptr,true,false,640,480).lines &&
        !UI::RequestNote(cfg,nullptr,false,true,640,1).lines);
}
