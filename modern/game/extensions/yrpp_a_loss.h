// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_a_actions_api.h"
class TechnoTypeClass;
class WarheadTypeClass;
class BuildingClass;
namespace GameExtensions::Modules {
int32_t __cdecl BindLossRules(uint32_t,const YR_LossRuleV1*,uint32_t) noexcept;
inline bool hitRulesActive{};
struct HitRule {
    uint32_t duration{};
    bool keepCloak{};
    int Duration(int current,int incoming) const noexcept;
};
int32_t __cdecl BindHitRule(int32_t,uint32_t,uint32_t) noexcept;
HitRule HitFor(const TechnoTypeClass&,const WarheadTypeClass&) noexcept;
struct Loss {
    unsigned flags{};
    int sequence{};
    int DeathSequence() const noexcept;
};
Loss LossFor(const TechnoTypeClass*,const WarheadTypeClass*) noexcept;
// Applies only while this building emits debris. A nested kill must not
// inherit another building's pilot restriction or suppress passengers.
struct CrewScope final {
    inline static thread_local const BuildingClass* blocked{};
    const BuildingClass* previous;
    CrewScope(const BuildingClass& site,unsigned flags) noexcept : previous(blocked) {
        blocked=(flags & YR_LOSS_NO_CREW) ? &site : nullptr;
    }
    ~CrewScope() { blocked=previous; }
    CrewScope(const CrewScope&)=delete;
    CrewScope& operator=(const CrewScope&)=delete;
};
}
