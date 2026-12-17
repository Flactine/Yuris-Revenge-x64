// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "techno_policy_api.h"

class TechnoTypeClass;
namespace GameExtensions {
bool TechnoFlag(const TechnoTypeClass* type, unsigned any) noexcept;
struct TechnoRuleSummary {
    uint32_t semantics, types, features;
    uint64_t digest;
    bool operator==(const TechnoRuleSummary&) const = default;
};
TechnoRuleSummary TechnoRules() noexcept;

namespace TechnoPolicy {
bool Available();
bool Authorized() noexcept;
bool Begin();
void ConfirmNetwork() noexcept;
void Configure(const YR_SidebarConfigV2& config, const TechnoTypeClass& type);
void Finalize();
void Clear();
}
}
