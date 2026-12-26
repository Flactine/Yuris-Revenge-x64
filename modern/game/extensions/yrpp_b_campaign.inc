// SPDX-License-Identifier: GPL-3.0-or-later
namespace {
ScenarioClass* currentMission;
char* rankingKey;
int32_t __cdecl ReadFlag(int global,int index,int* value) noexcept {
    if (!currentMission || !InCallback() || !value || unsigned(global)>1 ||
        unsigned(index)>=unsigned(global ? SCEN_GLOBAL_COUNT : SCEN_LOCAL_COUNT)) return 0;
    *value=global ? currentMission->GlobalFlags[index].Value : currentMission->LocalFlags[index].Value;
    return 1;
}
int32_t __cdecl RankingKey(const char* text) noexcept {
    if (!currentMission || !InCallback() || !rankingKey || !text || !*text) return 0;
    const auto n=strnlen(text,31);
    if (n>=31) return 0;
    std::memcpy(rankingKey,text,n+1);
    return 1;
}
int32_t __cdecl Waypoint(int id,YR_BPointV1* out) noexcept {
    if (!out || !Scen || !YR::Common::OnSimulationThread() ||
        YR::Common::Scenario().phase!=YR::Common::Phase::Running) return 0;
    Cell c;
    if (!Scen->WaypointAt(id,c) || !Map.Is_Valid(c)) return 0;
    *out={c.X,c.Y,0};
    return 1;
}
}
int Campaign(ScenarioClass* s,int phase,int value,bool retry) noexcept {
    if (!s || Session.Type!=GAME_NORMAL || !Enabled(YR_B_CAMPAIGN)) return value;
    currentMission=s;
    const auto send=[&](int item,int initial,int high,char* text=nullptr) {
        auto e=Event(YR_B_CAMPAIGN,initial);
        e.kind=phase;
        e.instance=item;
        e.data.campaign={s->ScenarioName,s->BriefingCSF,s->NextScenarioName,s->AltNextScenarioName,text,
            retry,ReadFlag,text ? RankingKey : nullptr};
        rankingKey=text;
        int answer=Reduce(e,0,high);
        rankingKey=nullptr;
        return answer;
    };
    if (phase==1) {
        s->ParTimeEasy=send(0,s->ParTimeEasy,INT_MAX);
        s->ParTimeMedium=send(1,s->ParTimeMedium,INT_MAX);
        s->ParTimeDifficult=send(2,s->ParTimeDifficult,INT_MAX);
        send(3,0,0,s->UnderParTitle);
        send(4,0,0,s->UnderParMessage);
        send(5,0,0,s->OverParTitle);
        send(6,0,0,s->OverParMessage);
    } else {
        value=send(-1,value,phase==2 ? 1 : 2);
        if (phase==3 && ((value==2 && !s->AltNextScenarioName[0]) || (value==1 && !s->NextScenarioName[0]))) value=0;
    }
    currentMission=nullptr;
    return value;
}

int MapSeat(const char* name) noexcept {
    if (!name || !*name) return -1;
    if (Session.Type==GAME_NORMAL || *name!='<' || strncmp(name,"<Player @ ",10) ||
        name[10]<'A' || name[10]>'H' || name[11]!='>' || name[12]) return -2;
    if (!Scen) return -1;
    const int slot=Scen->FUN_0068C030(name[10]-'A');
    if (unsigned(slot)>=unsigned(Houses.Count()) || !Houses[slot] || Houses[slot]->IsDefeated) return -1;
    const auto* lobby=YR::Spawn::Current();
    return lobby && lobby->Observer(unsigned(slot)) ? -1 : slot;
}
namespace {
CCINIClass* loadingIni;
const char* loadingSection;
int missionBriefingTheme=-1;
int32_t __cdecl ReadSetting(int scope,const char* key,char* out,uint32_t capacity) noexcept {
    if (!loadingIni || !InCallback() || unsigned(scope)>1 || !key || !*key || strnlen(key,96)>=96 ||
        !out || !capacity || capacity>4096) return 0;
    const char* section=scope ? "Defaults" : loadingSection;
    if (!loadingIni->Is_Present(section,key)) return 0;
    loadingIni->Get_String(section,key,"",out,int(capacity));
    out[capacity-1]=0;
    return 1;
}
template<size_t N> void CopyAssetName(char (&dest)[N],const char* text) noexcept {
    if (!text || !*text || strnlen(text,N)>=N || strstr(text,"..") || strpbrk(text,"/\\\\:")) return;
    strcpy_s(dest,text);
}
}
void LoadSettings(ScenarioClass& s,CCINIClass& ini,const char* mission) noexcept {
    if (!mission || !Enabled(YR_B_LOAD_SETTINGS) || Session.Type!=GAME_NORMAL) return;
    missionBriefingTheme=int(ini.Get_ThemeType(mission,"BriefingTheme",THEME_NONE));
    loadingIni=&ini;
    loadingSection=mission;
    auto choose=[&](int width,int& x,int& y,auto& background) {
        auto e=Event(YR_B_LOAD_SETTINGS,0);
        e.kind=width;
        e.data.load={mission,background,s.LS800BkgdPal,x,y,ReadSetting};
        auto r=Decide(e);
        if (r.value!=1) return;
        x=r.dx; y=r.dy;
        if (r.layout) {
            CopyAssetName(background,r.layout->background);
            if (width==800) CopyAssetName(s.LS800BkgdPal,r.layout->palette);
        }
    };
    choose(640,s.LS640BriefLocX,s.LS640BriefLocY,s.LS640BkgdName);
    choose(800,s.LS800BriefLocX,s.LS800BriefLocY,s.LS800BkgdName);
    loadingIni=nullptr;
    loadingSection=nullptr;
}

int BriefingMusic() noexcept { return missionBriefingTheme; }
