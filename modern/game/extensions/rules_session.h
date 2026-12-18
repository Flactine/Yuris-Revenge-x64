// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
class HouseClass;
class TechnoTypeClass;
struct YR_SidebarConfigV2;

namespace GameExtensions {
bool RulesActive() noexcept;
bool QueueBuildings() noexcept;
bool HaveRulesServices();
bool BeginRules(const YR_SidebarConfigV2&);
void ConfigureRuleType(const YR_SidebarConfigV2&, const TechnoTypeClass&);
void FinalizeRules(const YR_SidebarConfigV2&);
bool RecruitAliases(const HouseClass*);
bool SameRecruit(const TechnoTypeClass*, const TechnoTypeClass*);
void EndRules();
bool ProductionAllowed(const HouseClass&, const TechnoTypeClass&);
void ActiveBuildingChanged(HouseClass&, int index);
bool KeepEmptyRule(const char* key);
}
