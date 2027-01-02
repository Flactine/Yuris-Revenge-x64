// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>
class HouseClass;
class TechnoTypeClass;
class HouseTypeClass;
class SuperWeaponTypeClass;
class ObjectClass;
class TechnoClass;
struct YR_SidebarConfigV2;
struct YR_IniKeysV1;

namespace GameExtensions {
// Session-local type keys shared with the range and unit type bindings.
int RuleTypeKey(const TechnoTypeClass&);
int RuleTypeKey(const char*);
const YR_IniKeysV1* IniKeys() noexcept;
int32_t __cdecl ConfigEntryExists(void*,uint32_t,const char*,const char*);
bool OfflineSession() noexcept;
// Rule access includes local YRRP playback. It does not authorize live input.
bool LocalRulesSession() noexcept;
bool RulesActive() noexcept;
bool SyncedRulesActive() noexcept;
// Only a synchronized AETypes provider, or the existing offline session.
bool ObservationRulesActive() noexcept;
bool AttachRulesActive() noexcept;
bool PendingSharedEffects() noexcept;
void StartSharedEffects(bool restored=false) noexcept;
bool LiftRulesActive() noexcept;
bool CounterReplayActive() noexcept;
bool QueueBuildings() noexcept;
namespace Preorder {
enum class Decision { Start, Wait, Reject };
bool Enabled(const HouseClass&,const TechnoTypeClass&);
Decision Check(HouseClass&,const TechnoTypeClass&);
}
bool HaveRulesServices();
bool BeginRules(const YR_SidebarConfigV2&);
void ConfigureRuleType(const YR_SidebarConfigV2&, const TechnoTypeClass&);
void ConfigureRuleHouse(const YR_SidebarConfigV2&, const HouseTypeClass&);
void FinalizeRules(const YR_SidebarConfigV2&);
bool HaveSuperActions();
void ConfigureSuperAction(const YR_SidebarConfigV2&, const SuperWeaponTypeClass&);
bool IsSaveAction(const SuperWeaponTypeClass&);
bool CreditHealthChange(TechnoClass*& source,ObjectClass& target,int oldHealth,HouseClass** credit=nullptr);
bool RecruitAliases(const HouseClass*);
bool SameRecruit(const TechnoTypeClass*, const TechnoTypeClass*);
void EndRules();
bool ProductionAllowed(const HouseClass&, const TechnoTypeClass&);
void ActiveBuildingChanged(HouseClass&, int index);
bool KeepEmptyRule(const char* key);
}
