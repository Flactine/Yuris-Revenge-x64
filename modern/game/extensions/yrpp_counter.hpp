// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "counter_policy.h"
#include <cstddef>

namespace YRpp {
// Borrow only for the synchronous counter callback. A preflight and a
// settlement can share the same rule without granting the same permissions.
class CounterEvent final {
    const YR_CounterEventV1& event_;
    bool queued_{};
public:
    explicit CounterEvent(const YR_CounterEventV1& event) noexcept : event_(event) {}
    CounterEvent(YR_CounterEventV1&&)=delete;
    CounterEvent(const CounterEvent&)=delete;
    CounterEvent& operator=(const CounterEvent&)=delete;

    bool Preflight() const noexcept {
        if (event_.struct_size<offsetof(YR_CounterEventV1,event)+sizeof(event_.event)) return false;
        return event_.event==YR_CT_CAN_FIRE || event_.event==YR_CT_SUPER_CHECK;
    }
    uint32_t RuleKind() const noexcept {
        if (event_.struct_size<offsetof(YR_CounterEventV1,event)+sizeof(event_.event)) return UINT32_MAX;
        if (event_.event==YR_CT_CAN_FIRE) return YR_CT_SHOT;
        if (event_.event==YR_CT_SUPER_CHECK) return YR_CT_SUPER;
        return event_.event;
    }
    bool ChargesResources() const noexcept {
        return RuleKind()==YR_CT_SHOT || RuleKind()==YR_CT_SUPER;
    }
    // Only after explicit map actions have been handled by the caller.
    double CombatQuantity() const noexcept {
        if (event_.struct_size<offsetof(YR_CounterEventV1,amount)+sizeof(event_.amount)) return 0.;
        return event_.event==YR_CT_DAMAGE || event_.event==YR_CT_HEAL ? event_.amount : 0.;
    }
    int32_t Sample(uint32_t object,uint32_t field,const char* id,int32_t slot,double& out) const noexcept {
        if (event_.struct_size<offsetof(YR_CounterEventV1,sample)+sizeof(event_.sample) ||
            !event_.sample) return 0;
        double value{};
        const auto result=event_.sample(event_.context,object,field,id,slot,&value);
        if (result>0) out=value;
        return result;
    }
    // 0 still means busy; leave the caller's request pending in that case.
    // The native event also arbitrates independent requests from other layers.
    int32_t Reply(int32_t attacker,int32_t owner,int32_t weapon,int32_t damage,const char* gun) noexcept {
        if (event_.struct_size<offsetof(YR_CounterEventV1,reply)+sizeof(event_.reply) ||
            event_.event!=YR_CT_RECOVER || !event_.reply) return -1;
        if (queued_) return 0;
        const auto result=event_.reply(event_.context,attacker,owner,weapon,damage,gun);
        queued_=result==1;
        return result;
    }
};
} // namespace YRpp
