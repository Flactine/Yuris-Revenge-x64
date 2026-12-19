// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
class HouseClass;
class TechnoTypeClass;
class SuperWeaponTypeClass;
class ObjectClass;
class TechnoClass;
struct YR_SidebarConfigV2;
struct YR_IniKeysV1;

namespace GameExtensions {
const YR_IniKeysV1* IniKeys() noexcept;
bool RulesActive() noexcept;
bool QueueBuildings() noexcept;
bool HaveRulesServices();
bool BeginRules(const YR_SidebarConfigV2&);
void ConfigureRuleType(const YR_SidebarConfigV2&, const TechnoTypeClass&);
void FinalizeRules(const YR_SidebarConfigV2&);
bool HaveSuperActions();
void ConfigureSuperAction(const YR_SidebarConfigV2&, const SuperWeaponTypeClass&);
bool IsSaveAction(const SuperWeaponTypeClass&);
void CreditHealthChange(TechnoClass* source,ObjectClass& target,int oldHealth);
bool RecruitAliases(const HouseClass*);
bool SameRecruit(const TechnoTypeClass*, const TechnoTypeClass*);
void EndRules();
bool ProductionAllowed(const HouseClass&, const TechnoTypeClass&);
void ActiveBuildingChanged(HouseClass&, int index);
bool KeepEmptyRule(const char* key);
}
