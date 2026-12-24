// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "client_plans.h"
#include "service_lookup.h"
#include "yrpp_a_guard.h"

namespace GameExtensions::Client {
inline const YR_ClientPresentationV1* Presentation() {
    return Lookup<YR_ClientPresentationV1>(YR_CLIENT_PRESENTATION_SERVICE,1);
}
// Both extents must cover the requested tail. A replacement always
// rechecks registry identity even when the old table had the same size.
template<class T>
inline const T* PresentationTail() noexcept {
    static uint64_t revision{};
    static const T* tail{};
    auto& module=GameModule();
    if (revision!=module.ServiceRevision()) {
        revision=module.ServiceRevision();
        const auto* prefix=Presentation();
        tail=prefix && prefix->struct_size>=sizeof(T) &&
            module.FindService(YR_CLIENT_PRESENTATION_SERVICE,1,sizeof(T))==prefix ?
            reinterpret_cast<const T*>(prefix) : nullptr;
    }
    return tail;
}
inline const YR_ClientLayoutV1* LayoutPolicy() noexcept {
    return PresentationTail<YR_ClientLayoutV1>();
}
inline const YR_ClientVisualsV1* Visuals() noexcept {
    const auto* p=PresentationTail<YR_ClientVisualsV1>();
    return p && p->choose ? p : nullptr;
}
template<class Callback,class... Args>
inline int32_t InvokeChoice(Callback fn,int32_t fallback,Args... args) noexcept {
    ReadOnlyScope guard;
    try { return fn(args...); }
    catch (...) { return fallback; }
}
inline int Visual(int kind,int legacy,int high,int a=0,int b=0,int c=0) noexcept {
    const auto* api=Visuals();
    if (!api || ReadOnlyScope::Active()) return legacy;
    const int result=InvokeChoice(api->choose,legacy,kind,a,b,c,legacy);
    return result>=0 && result<=high ? result : legacy;
}
inline bool WorkingChoice(const YR_ClientLayoutV1& api,const char* type,int mission,uint32_t flags,bool legacy) {
    // A hotkey query can already be inside the read-only battle dispatcher.
    static thread_local bool busy{};
    if (busy || !api.working) return legacy;
    busy=true;
    const int answer=InvokeChoice(api.working,legacy,type,mission,flags,legacy);
    busy=false;
    return unsigned(answer)<=1 ? answer!=0 : legacy;
}
inline int Wipe(int from,int to,int progress,int height,int legacy) {
    const auto* p=LayoutPolicy();
    if (!p || !p->wipe || ReadOnlyScope::Active()) return legacy;
    const int y=InvokeChoice(p->wipe,legacy,from,to,progress,height);
    return unsigned(y)<=unsigned(height) ? y : legacy;
}
inline void PauseOrigin(int w,int h,int aw,int ah,int& x,int& y) {
    const auto* p=LayoutPolicy();
    if (!p || !p->pause_origin || ReadOnlyScope::Active() || w<=0 || h<=0 || aw<=0 || ah<=0) return;
    int32_t a=w,b=h;
    if (InvokeChoice(p->pause_origin,0,w,h,aw,ah,&a,&b)==1 && a> -aw && a<w && b> -ah && b<h) {
        x=a;
        y=b;
    }
}
inline int Intel(bool observer,const char* type) noexcept {
    const auto* api=Presentation();
    if (!api || !api->intel || !type || ReadOnlyScope::Active()) return YR_INTEL_DEFAULT;
    const auto choice=InvokeChoice(api->intel,YR_INTEL_DEFAULT,observer,type);
    return choice==YR_INTEL_TEXT || choice==YR_INTEL_HIDE ? choice : YR_INTEL_DEFAULT;
}
}
