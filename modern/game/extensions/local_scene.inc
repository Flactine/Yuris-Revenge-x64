// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "phase3_rules.h"
#include "voc.h"
#include <cwchar>
#include <cstdio>
#include <cstdlib>
#include <algorithm>
#include <string_view>
#include <cstring>
#include <climits>
#include "dsurface.h"
#include "audioctl.h"
#include "local_scene.h"
#include <vector>
#include "_map.h"
#include "yrpp_a.h"
#include "foot.h"
#include "cell.h"
namespace GameExtensions::LocalScene {
#include "local_weather.inc"
#include "weather_menu.inc"
#include "debug_viewer.inc"
namespace { AudioController ambientAudio[2]{}; int ambientSound[2]{-1,-1},ambientIndex[2]{-1,-1},thunderIndex[16]{},thunderCount{}; bool audioReady{}; int nextThunder=-1,lastTick=-1; wchar_t gameTimeLabel[48]{L"Time:"}; }
void ResetAudio() noexcept { if (audioReady) {ambientAudio[0].Stop();ambientAudio[1].Stop();} ambientSound[0]=ambientSound[1]=-1;nextThunder=lastTick=-1;Weather::Reset();WeatherMenu::Reset(); }
static void PrepareScene(const YR_SceneRulesDataV1* scene) noexcept {
    Weather::Prepare(scene);WeatherMenu::Bind(scene);
    ambientIndex[0]=scene && *scene->rain_sound ? VocClass::FindIndex(scene->rain_sound):-1;
    ambientIndex[1]=scene && *scene->snow_sound ? VocClass::FindIndex(scene->snow_sound):-1;
    thunderCount=0;
    if(scene){std::string_view list(scene->thunder_sound,strnlen(scene->thunder_sound,sizeof(scene->thunder_sound)));
        while(!list.empty() && thunderCount<16){auto token=list.substr(0,list.find(','));
            while(!token.empty() && token.front()==' ')token.remove_prefix(1);while(!token.empty() && token.back()==' ')token.remove_suffix(1);
            if(!token.empty() && token.size()<96){char name[96]{};memcpy(name,token.data(),token.size());const int index=VocClass::FindIndex(name);if(index>=0)thunderIndex[thunderCount++]=index;}
            const auto comma=list.find(',');if(comma==list.npos)break;list.remove_prefix(comma+1);}}

    const auto* label=StringTable::LoadString("TXT_GAMETIME",nullptr,__FILE__,__LINE__);
    wcsncpy_s(gameTimeLabel,label && *label && wcsncmp(label,L"MISSING:",8) ? label:L"Time:",_TRUNCATE);
}
struct Install {Install() noexcept {prepareRendering=PrepareScene;stopRendering=ResetAudio;keyRendering=WeatherMenu::Key;}};
static Install install;
inline uint32_t Mix(uint32_t n) noexcept {
    n^=n>>16;n*=0x7feb352du;n^=n>>15;n*=0x846ca68bu;return n^(n>>16);
}
inline void Draw() {
    stopRendering=ResetAudio;
    const auto* base=Phase3Rules::Scene();
    YR_SceneRulesDataV1 current{};if(base){current=*base;WeatherMenu::Apply(current);}
    const auto* c=base ? &current:nullptr;
    if (!c || !LogicalSurface || !TacticalMap || !Scen || !PlayerPtr || TacticalRect.Width<=0 || TacticalRect.Height<=0) {Stop();return;}
    const int tick=int(Frame),w=TacticalRect.Width,h=TacticalRect.Height;
    const bool rain=(c->present&YR_SCENE_RAIN) && c->rain;
    const bool snow=(c->present&YR_SCENE_SNOW) && c->snow;
    const bool fire=(c->present&YR_SCENE_FIRE) && c->fire;
    if (!audioReady) {ambientAudio[0].Init();ambientAudio[1].Init();audioReady=true;}
    const bool config=(c->present&YR_SCENE_WEATHER_CONFIG)!=0;
    for(int kind=0;kind<2;++kind) {
        const bool enabled=kind==0 ? rain && (!config || c->rain_sound_enable):snow && (!config || c->snow_sound_enable);
        const int sound=enabled ? ambientIndex[kind]:-1;
        if(sound!=ambientSound[kind]) {ambientAudio[kind].Stop();ambientSound[kind]=sound;
            if(sound>=0)VocClass::PlayGlobal(sound,config?float(kind==0?c->rain_volume:c->snow_volume)/100.f:1.f,0x2000,&ambientAudio[kind]);}
    }
    Weather::Draw(*c,tick,w,h,rain,snow,fire);
    if ((c->present&YR_SCENE_THUNDER) && c->thunder) {
        const int lo=config ? (std::max)(1,c->thunder_min):300;
        const int hi=config ? (std::max)(lo,c->thunder_max):900;
        if (nextThunder<0 || tick<lastTick) nextThunder=int((std::min<int64_t>)(INT_MAX,int64_t(tick)+lo+Mix(uint32_t(tick))%uint32_t(hi-lo+1)));
        if (tick>=nextThunder) {
            const auto rgb=config ? c->thunder_color:0xdce6ffu;
            const RGBClass color((rgb>>16)&255,(rgb>>8)&255,rgb&255);
            if (!config || c->thunder_flash) LogicalSurface->Fill_Rect_Trans(TacticalRect,color,config ? unsigned(c->thunder_flash)*100u/255u:43u);
            if (!config || c->thunder_bolt) {
                const int x=int(Mix(uint32_t(tick))%unsigned(w));
                const int ink=DSurface::Build_Hicolor_Pixel(color);
                const Point2D top(TacticalRect.X+x,TacticalRect.Y),middle(TacticalRect.X+(x+37)%w,TacticalRect.Y+h/3);
                LogicalSurface->Draw_Line(TacticalRect,top,middle,ink);
                LogicalSurface->Draw_Line(TacticalRect,middle,Point2D(TacticalRect.X+x,TacticalRect.Y+h*2/3),ink);
            }
            if(config && thunderCount>0)VocClass::PlayGlobal(thunderIndex[Mix(uint32_t(tick)^0x1979u)%unsigned(thunderCount)],float(c->thunder_volume)/100.f,0x2000);
            nextThunder=int((std::min<int64_t>)(INT_MAX,int64_t(tick)+lo+Mix(uint32_t(tick)^0xa3u)%uint32_t(hi-lo+1)));
        }
        lastTick=tick;
    } else nextThunder=lastTick=-1;
    DebugViewer::Draw();
    WeatherMenu::Draw();
    if ((c->present&YR_SCENE_GAME_TIME) && c->game_time && !Session.MultiplayerObserver) {
        wchar_t text[96]{};
        const int seconds=int(Scen->ElapsedTimer()/60);
        if (seconds>=3600) swprintf_s(text,L"%ls %d:%02d:%02d",gameTimeLabel,seconds/3600,seconds/60%60,seconds%60);
        else swprintf_s(text,L"%ls %02d:%02d",gameTimeLabel,seconds/60,seconds%60);
        const Rect box(TacticalRect.X+(std::max)(0,w-166),TacticalRect.Y+4,162,24);
        LogicalSurface->Fill_Rect_Trans(box,RGBClass(0,0,0),(std::clamp)(c->game_time_opacity,0,100));
        Point2D at(box.X+5,box.Y+5);
        Simple_Text_Print_Wide(text,LogicalSurface,&TacticalRect,&at,ColorSchemes[0],0,TextPrintType(TPF_8POINT|TPF_FULLSHADOW),1);
    }
}
}
