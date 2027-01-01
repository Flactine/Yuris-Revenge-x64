// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "techno_policy_api.h"
#include <algorithm>
#include <cmath>

class TechnoTypeClass;
class WarheadTypeClass;
class WeaponTypeClass;
class HouseClass;
class TechnoClass;
class AbstractClass;
class BuildingClass;
class AircraftTypeClass;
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
inline bool CrateRerollKeeps(float chance, int roll) noexcept
{
    return double(chance) < double(roll) / 2147483648.0;
}
inline int EngineerRepairHealth(int health, int maximum, int amount) noexcept
{
    if (maximum <= 0) return 0;
    if (amount == 0) return maximum;
    if (amount > 0) {
        const long long repaired = static_cast<long long>(health) + amount;
        return repaired >= maximum ? maximum : repaired <= 0 ? 0 : static_cast<int>(repaired);
    }
    const double fraction = std::clamp(double(health) / maximum - double(amount) / 100.0,0.0,1.0);
    return static_cast<int>(std::round(double(maximum) * fraction));
}
inline bool AreaDamageAllowsSelf(bool typeAllows, bool warheadAllows, bool crush) noexcept
{
    return typeAllows || warheadAllows || crush;
}

namespace TechnoPolicy {
bool Available();
uint32_t CapabilityMask(uint32_t tableSize, uint32_t advertised) noexcept;
uint32_t Capabilities();
bool Authorized() noexcept;
bool Begin();
void ConfirmNetwork() noexcept;
void Configure(const YR_SidebarConfigV2& config, const TechnoTypeClass& type);
void ConfigureWarheads(const YR_SidebarConfigV2& config,
    void (__cdecl *visit)(const YR_SidebarConfigV2*,const char*,int32_t) = nullptr);
void ConfigureWeapons(const YR_SidebarConfigV2& config,
    void (__cdecl *visit)(const YR_SidebarConfigV2*,const char*,int32_t,int32_t) = nullptr);
void Finalize();
void Clear();
bool StopWhenInRange(const TechnoTypeClass* type) noexcept;
unsigned BerzerkTargeting() noexcept;
bool BerzerkTargetAllowed(const HouseClass* owner, const HouseClass* target) noexcept;
bool CrateFreeMCVEnabled(bool legacy) noexcept;
int CrateVehicleCap(int legacy) noexcept;
int FreeMCVCreditsThreshold(int legacy) noexcept;
int AdjacentWallDamage(int legacy) noexcept;
float CrateGoodieRerollChance(const TechnoTypeClass* type) noexcept;
bool IgnoreForBaseCenter(const TechnoTypeClass* type) noexcept;
bool DisableOveroptimizationInTargeting() noexcept;
int AircraftIsALoaner(const AircraftTypeClass* type) noexcept;
bool AutoTargetOwnPosition(const TechnoTypeClass* type) noexcept;
bool AutoTargetOwnPositionSelf(const TechnoTypeClass* type) noexcept;
void ResetGattlingOnRetarget(TechnoClass& techno) noexcept;
float FactoryPlantCostMultiplier(const HouseClass& house, const TechnoTypeClass& type,
    float nativeMultiplier) noexcept;
int OrePurifierCount(const HouseClass& house, int nativeCount) noexcept;
bool CloningPowerRequired(const TechnoTypeClass* type) noexcept;
bool PowerPlantDamageFactor(const TechnoTypeClass* type, uint32_t& bits) noexcept;
int PowerPlantDamageOutput(int power, double healthRatio, uint32_t bits) noexcept;
void FireBurstNoDelay(TechnoClass& shooter, AbstractClass* target, int which);
void FreezeTimers(TechnoClass& techno, bool underEMP, bool underTemporal) noexcept;
bool EngineerRenovate(BuildingClass& building, const TechnoTypeClass* engineer) noexcept;
}

namespace WarheadPolicy {
bool Available();
bool SuppressKill(const WarheadTypeClass* type) noexcept;
bool AllowDamageOnSelf(const WarheadTypeClass* type) noexcept;
}

namespace WeaponPolicy {
bool Available();
bool BurstNoDelay(const WeaponTypeClass* type) noexcept;
bool KickOutPassengers(const WeaponTypeClass* type) noexcept;
}
}
