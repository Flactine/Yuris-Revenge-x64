// SPDX-License-Identifier: GPL-3.0-or-later
// Build this TU against the extracted SDK only.
#include <client_plans.h>
#include <cstring>

static int mode;
static int32_t __cdecl Plan(const YR_SidebarConfigV2*,YR_ClientPlanV1* out,uint32_t bytes) {
    if (bytes<sizeof(*out)) return 0;
    out->present=YR_CLIENT_SIDEBAR|YR_CLIENT_OBSERVER|YR_CLIENT_LOG|YR_CLIENT_TIPS;
    out->observer=YR_WATCH_PANEL|YR_WATCH_SIGHT;
    out->logging=YR_LOG_RECORD|YR_LOG_PLAIN_NAMES;
    out->radius=7; out->fade_in=9;
    out->panel={YR_PANEL_ENABLED|YR_PANEL_OVERLAY|YR_PANEL_SIX|YR_PANEL_PROGRESS|
                YR_PANEL_SUPERS|YR_PANEL_AUTO_HIDE,YR_PANEL_RATIO,4,0,.5,20,30,6,-4,400,3,80,2,3,50,40};
    if (mode==2) out->panel.period_ms=0;
    if (mode==3) out->panel.columns=2;
    if (mode==4) out->observer=16;
    if (mode==5) out->radius=25;
    return mode!=1;
}
static int32_t __cdecl Group(const YR_SidebarConfigV2*,const char*,YR_ObserverGroupV1* out,uint32_t n) {
    if (n<sizeof(*out)) return 0;
    if (mode==2) std::memset(out->alias,'x',sizeof(out->alias));
    else std::memcpy(out->alias,"TANK",5);
    return 1;
}
YR_ClientHudV1 Hud(int value) {
    mode=value;
    return {{sizeof(YR_ClientHudV1)},Plan,Group};
}
YR_ClientFactoryV1 FactoryHud() {
    YR_ClientFactoryV1 api{};
    api.base.base.base.struct_size=sizeof(api);
    api.factory=[](const YR_SidebarConfigV2*,const char* type,int32_t* out) {
        *out=type ? (mode==2 ? 6 : 5) : 1;
        return 1;
    };
    api.save_shot=[](const YR_SidebarConfigV2*,YR_SaveShotPlanV1* out,uint32_t n) {
        if (n<sizeof(*out)) return 0;
        *out={0,mode==2 ? 641 : 480,208};
        return 1;
    };
    return api;
}
#include <environment_policy.h>
YR_EnvironmentV1 EnvironmentPolicy() {
    YR_EnvironmentV1 api{};
    api.struct_size=sizeof(api);
    api.bind=[](const YR_SidebarConfigV2* cfg,YR_EntryExistsV1 has,const char* name,int unit,YR_EnvBindingV1* out) {
        if (has(cfg->context,YR_INI_RULES,name,"Private") || mode==1) return 0;
        if (unit) { out->cone=mode==2 ? 0 : 32; out->distance=100; }
        else out->duration=900;
        return 1;
    };
    return api;
}
YR_ControlOptionsV1 ControlPolicy() {
    YR_ControlOptionsV1 api{};
    api.base.struct_size=sizeof(api);
    api.options=[](const YR_SidebarConfigV2*,uint32_t* flags) {
        *flags=mode==2 ? YR_CONTROL_CAMPAIGN : YR_TEST_ENABLED;
        return 1;
    };
    return api;
}
YR_EngineerAlertV1 AlertPolicy() {
    YR_EngineerAlertV1 api{};
    api.base.struct_size=sizeof(api);
    api.alert=[](void*,const YR_SidebarConfigV2*,YR_EntryExistsV1,YR_AlertPlanV1* out,uint32_t n) {
        if (n<sizeof(*out)) return 0;
        if (mode==2) std::memset(out->voice,'v',sizeof(out->voice));
        else if (mode!=3) std::memcpy(out->voice,"EVA",4);
        out->interval=75;
        return 1;
    };
    return api;
}
