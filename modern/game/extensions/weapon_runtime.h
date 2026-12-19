// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "service_lookup.h"
#include "rules_session.h"
#include "weapon_policy.h"

class TechnoTypeClass;
namespace GameExtensions::WeaponPolicy {
void BindInfantry(const YR_SidebarConfigV2&,const TechnoTypeClass&) noexcept;
void ResetPursuit() noexcept;
inline const YR_WeaponPolicyV1* Service() noexcept
{
    return Lookup<YR_WeaponPolicyV1>(YR_WEAPON_POLICY_SERVICE,1);
}

inline const YR_WeaponRuleV1* ForType(const char* id) noexcept
{
    const auto* api = Service();
    if (!api || !api->by_type || !RulesActive()) return nullptr;
    const auto* rule = api->by_type(id);
    return rule && rule->struct_size >= sizeof(*rule) ? rule : nullptr;
}
}
