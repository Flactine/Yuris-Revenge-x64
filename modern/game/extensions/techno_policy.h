// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "techno_policy_api.h"

class TechnoTypeClass;
class WarheadTypeClass;
class WeaponTypeClass;
class HouseClass;
class TechnoClass;
class AbstractClass;
namespace GameExtensions {
bool TechnoFlag(const TechnoTypeClass* type, unsigned any) noexcept;
struct TechnoRuleSummary {
    uint32_t semantics, types, features;
    uint64_t digest;
    bool operator==(const TechnoRuleSummary&) const = default;
};
TechnoRuleSummary TechnoRules() noexcept;
bool TechnoFeatures(unsigned any) noexcept;
inline int CrateHealDamage(int strength, int maximum, bool noScatter) noexcept
{
    return noScatter && strength >= maximum ? -1 : strength - maximum;
}

namespace TechnoPolicy {
bool Available();
uint32_t Capabilities();
bool Authorized() noexcept;
bool Begin();
void ConfirmNetwork() noexcept;
void Configure(const YR_SidebarConfigV2& config, const TechnoTypeClass& type);
void ConfigureWarheads(const YR_SidebarConfigV2& config);
void ConfigureWeapons(const YR_SidebarConfigV2& config);
void Finalize();
void Clear();
bool StopWhenInRange(const TechnoTypeClass* type) noexcept;
unsigned BerzerkTargeting() noexcept;
bool BerzerkTargetAllowed(const HouseClass* owner, const HouseClass* target) noexcept;
bool CrateFreeMCVEnabled(bool legacy) noexcept;
int CrateVehicleCap(int legacy) noexcept;
int FreeMCVCreditsThreshold(int legacy) noexcept;
void FireBurstNoDelay(TechnoClass& shooter, AbstractClass* target, int which);
void FreezeTimers(TechnoClass& techno, bool underEMP) noexcept;
}

namespace WarheadPolicy {
bool Available();
bool SuppressKill(const WarheadTypeClass* type) noexcept;
}

namespace WeaponPolicy {
bool Available();
bool BurstNoDelay(const WeaponTypeClass* type) noexcept;
}
}
