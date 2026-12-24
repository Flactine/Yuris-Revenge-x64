// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_b_native.h"

namespace GameExtensions::Battle::Intent {
inline bool Stance(int kind,const HouseClass* owner,const AbstractClass* actor,
                   const AbstractClass* target,int method,int index) noexcept {
    const int fallback=kind==YR_B_STANCE_STRUCTURE ? 0 : 1;
    if (!Enabled(YR_B_STANCE)) return fallback!=0;
    auto e=Native(YR_B_STANCE,fallback,owner,actor,target);
    e.kind=kind;
    e.instance=method;
    e.type_index=index;
    return Reduce(e,0,1)!=0;
}

struct Probe {
    void* context{};
    int32_t (*test)(void*,const YR_TechnoRefV1*) noexcept{};
    unsigned remaining=64;
};
inline thread_local Probe* probing=nullptr;
inline int32_t __cdecl Test(const YR_TechnoRefV1* target) noexcept {
    auto* p=probing;
    if (!p || !target || !target->registration || !p->test || !p->remaining) return 0;
    --p->remaining;
    return p->test(p->context,target);
}
inline YR_BReplyV1 Choose(YR_BEventV1& event,Probe& query) noexcept {
    if (probing) return {};
    probing=&query;
    event.data.click.test=Test;
    const auto reply=Decide(event);
    event.data.click.test=nullptr;
    probing=nullptr;
    return reply;
}
constexpr bool Permit(bool offline,bool planning,bool observer,bool owned) noexcept {
    return offline && !planning && !observer && owned;
}
}
