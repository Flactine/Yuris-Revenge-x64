// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "client_plans.h"
#include <cstring>
#include "../sidebar_effects.h"

namespace GameExtensions::Client {
// Bind once, copy only scalars. Neither the registry nor a config view
// is read while painting. Rebinding also invalidates a failed prior plan.
struct Binding {
    YR_ClientPlanV1 plan{};
    uint64_t revision{};
    void Bind(uint64_t epoch,const YR_ClientHudV1* api,const YR_SidebarConfigV2& config) {
        *this={};
        if (!epoch || !api || api->base.struct_size<sizeof(*api) || !api->client) return;
        YR_ClientPlanV1 pending{};
        try {
            if (api->client(&config,&pending,sizeof(pending))!=1) return;
        } catch (...) { return; }
        plan=pending;
        const auto& p=plan.panel;
        if (p.flags>65535 || p.mode>YR_PANEL_RATIO || p.columns<1 || p.columns>7 ||
            unsigned(p.rows)>40 || !(p.ratio>0 && p.ratio<=1) ||
            p.show_ms<0 || p.hide_ms<0 || p.progress_x< -192 || p.progress_x>192 ||
            p.progress_y< -192 || p.progress_y>192 || p.period_ms<200 || p.period_ms>5000 ||
            p.pulses<1 || p.pulses>6 || unsigned(p.boost)>100 ||
            p.width<16 || p.width>120 || p.height<16 || p.height>120)
            plan.present&=~YR_CLIENT_SIDEBAR;
        if (plan.observer>15) plan.present&=~YR_CLIENT_OBSERVER;
        if (plan.logging>3) plan.present&=~YR_CLIENT_LOG;
        if (unsigned(plan.radius)>24 || unsigned(plan.fade_in)>60 || unsigned(plan.fade_out)>60)
            plan.present&=~YR_CLIENT_TIPS;
        revision=epoch;
    }
    const YR_ClientPlanV1* Get(uint64_t epoch,uint32_t group) const {
        return revision && revision==epoch && (plan.present&group) ? &plan : nullptr;
    }
};
inline Binding current;
inline void Apply(const YR_PanelPlanV1& p,YR::Display::SidebarFlash& f,YR::Display::ModularSidebar& l) {
    const auto has=[&](uint32_t bit){ return (p.flags&bit)!=0; };
    f={};
    f.cameos=has(YR_PANEL_CAMEOS);
    f.supers=has(YR_PANEL_SUPERS);
    f.debug=has(YR_PANEL_DEBUG);
    f.calibrated=has(YR_PANEL_CALIBRATED);
    f.period=p.period_ms; f.pulses=p.pulses; f.boost=p.boost;
    f.x=p.x; f.y=p.y; f.width=p.width; f.height=p.height;
    l={};
    l.enabled=has(YR_PANEL_ENABLED);
    l.overlay=has(YR_PANEL_OVERLAY);
    l.edgePan=has(YR_PANEL_EDGE);
    l.radarOnly=has(YR_PANEL_RADAR_ONLY);
    l.keepRadar=has(YR_PANEL_KEEP_RADAR);
    l.cycle=has(YR_PANEL_CYCLE);
    l.autoHide=has(YR_PANEL_AUTO_HIDE);
    l.support=has(YR_PANEL_SUPPORT);
    l.radarFit=has(YR_PANEL_RADAR_FIT);
    l.shellFit=has(YR_PANEL_SHELL_FIT);
    l.six=has(YR_PANEL_SIX);
    l.progress=has(YR_PANEL_PROGRESS);
    l.progressX=p.progress_x; l.progressY=p.progress_y;
    l.columns=p.columns; l.rows=p.rows;
    l.mode=static_cast<YR::Display::ModularSidebar::Mode>(p.mode);
    l.ratio=p.ratio; l.showDelay=p.show_ms; l.hideDelay=p.hide_ms;
    l.Normalize();
}
inline bool Group(const YR_ClientHudV1* api,const YR_SidebarConfigV2& cfg,const char* name,
                  YR_ObserverGroupV1& out) {
    return api && api->base.struct_size>=sizeof(*api) && api->group &&
        api->group(&cfg,name,&out,sizeof(out))==1 && unsigned(out.hidden)<=1 &&
        std::memchr(out.alias,0,sizeof(out.alias));
}
inline bool Factory(const YR_ClientFactoryV1* api,const YR_SidebarConfigV2& cfg,const char* name,int32_t& value) {
    return api && api->base.base.base.struct_size>=sizeof(*api) && api->factory &&
        api->factory(&cfg,name,&value)==1 && (name ? value>=-1 && value<=5 : unsigned(value)<=1);
}
inline bool SaveShot(const YR_ClientFactoryV1* api,const YR_SidebarConfigV2& cfg,YR_SaveShotPlanV1& out) {
    return api && api->base.base.base.struct_size>=sizeof(*api) && api->save_shot &&
        api->save_shot(&cfg,&out,sizeof(out))==1 && unsigned(out.enabled)<=1 &&
        out.width>=96 && out.width<=640 && out.preview>=120 && out.preview<=420;
}
inline bool ControlOptions(const YR_ControlOptionsV1* api,const YR_SidebarConfigV2& cfg,uint32_t& flags) {
    uint32_t bits{};
    if (!api || api->base.struct_size<sizeof(*api) || !api->options || api->options(&cfg,&bits)!=1 ||
        (bits&~(YR_TEST_ENABLED|YR_TAKE_ENABLED))) return false;
    flags|=bits;
    return true;
}
inline bool Alert(const YR_EngineerAlertV1* api,const YR_SidebarConfigV2& cfg,YR_EntryExistsV1 has,
                  YR_AlertPlanV1& out) {
    return api && api->base.struct_size>=sizeof(*api) && api->alert &&
        api->alert(api->base.state,&cfg,has,&out,sizeof(out))==1 && out.interval>=0 &&
        std::memchr(out.voice,0,sizeof(out.voice));
}
}
