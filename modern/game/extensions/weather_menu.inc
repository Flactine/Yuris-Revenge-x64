// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
namespace WeatherMenu {
static bool open{},ready{};static int row{},rain{},snow{},fire{},thunder{},cloud{},mode{},style{},opacity{};
static void Reset() noexcept {open=ready=false;}
static void Bind(const YR_SceneRulesDataV1* scene) noexcept {
    Reset();if(!scene || !(scene->present&YR_SCENE_WEATHER_DETAIL))return;
    rain=scene->rain;snow=scene->snow;fire=scene->fire;thunder=scene->thunder;cloud=scene->cloud_mode;
    mode=scene->weather.draw_mode;opacity=scene->weather.cfg.cloudOpacity;style=0;
    for(int i=0;i<8;++i)if(scene->weather.cloud_styles&(1u<<i)){style=i;break;}
    ready=true;
}
static bool Key(unsigned key,bool ctrl,bool shift,bool down,bool repeat) noexcept {
    if(!ready)return false;
    if(key=='W'&&ctrl&&shift){if(down&&!repeat)open=!open;return true;}
    if(!open)return false;
    if(key==VK_ESCAPE){if(down)open=false;return true;}
    if(key<VK_LEFT||key>VK_DOWN)return false;
    if(!down)return true;
    if(key==VK_UP||key==VK_DOWN){row=(row+(key==VK_UP?-1:1)+8)%8;return true;}
    const int delta=key==VK_LEFT?-1:1;
    int* values[]={&rain,&snow,&fire,&thunder,&cloud,&mode,&style,&opacity};
    const int ranges[]={2,2,2,2,3,2,8,256};
    *values[row]=row==7?(std::clamp)(opacity+delta*8,0,255):(*values[row]+delta+ranges[row])%ranges[row];return true;
}
static void Apply(YR_SceneRulesDataV1& scene) noexcept {
    if(!ready)return;scene.rain=rain;scene.snow=snow;scene.fire=fire;scene.thunder=thunder;scene.cloud_mode=cloud;
    scene.present|=YR_SCENE_RAIN|YR_SCENE_SNOW|YR_SCENE_FIRE|YR_SCENE_THUNDER|YR_SCENE_CLOUD_MODE;
    scene.weather.draw_mode=mode;scene.weather.cloud_styles=1u<<style;scene.weather.cfg.cloudOpacity=opacity;
}
static void Draw() {
    if(!open)return;
    const int x=TacticalRect.X+(std::max)(4,TacticalRect.Width-310),y=TacticalRect.Y+12;
    const Rect box(x,y,302,210);LogicalSurface->Fill_Rect_Trans(box,RGBClass(0,0,0),75);
    const auto text=[&](int line,const wchar_t* value){const Point2D at(x+8,y+7+line*19);
        Simple_Text_Print_Wide(value,LogicalSurface,&TacticalRect,&at,ColorSchemes[0],0,TextPrintType(TPF_8POINT|TPF_FULLSHADOW),1);};
    text(0,L"Weather (Ctrl+Shift+W / Esc)");
    const wchar_t* labels[]={L"Rain",L"Snow",L"Fire",L"Thunder",L"Clouds",L"Draw mode",L"Cloud style",L"Cloud opacity"};
    const wchar_t* clouds[]={L"Off",L"Shadow",L"Fog"};const wchar_t* styles[]={L"Cumulus",L"Big",L"Small",L"Sheet",L"Overcast",L"Patchy",L"Streak",L"Cirrus"};
    const int enabled[]={rain,snow,fire,thunder};
    for(int i=0;i<8;++i){wchar_t line[96]{},value[32]{};
        if(i<4)wcscpy_s(value,enabled[i]?L"On":L"Off");else if(i==4)wcscpy_s(value,clouds[cloud]);else if(i==5)wcscpy_s(value,mode?L"Particle":L"Image");else if(i==6)wcscpy_s(value,styles[style]);else swprintf_s(value,L"%d",opacity);
        swprintf_s(line,L"%s %s: %s",i==row?L">":L" ",labels[i],value);text(i+1,line);}
    text(9,L"Up/Down: select   Left/Right: change");
}
}
