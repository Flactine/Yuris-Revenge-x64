// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "rules_session.h"
#include "service_lookup.h"
#include "unit_policy.h"
#include <cstddef>
#include <cstring>
#include <vector>
class Coord;
class Cell;
class FootClass;
class TechnoClass;
class UnitClass;
struct WeaponDataStruct;

namespace GameExtensions::RuleViews { bool ExtendedUpgrade(const char*); }
namespace GameExtensions::Units {
// Earlier tables ended after handoff or universal. Use complete slots only,
// never a truncated pointer. Revoke the copy on a service epoch change.
inline void CopyLegacyPolicy(YR_UnitPolicyV1& dest,const YR_UnitPolicyV1* source,size_t registered)
{
	dest={};
	constexpr auto minimum=offsetof(YR_UnitPolicyV1,dive);
	constexpr auto prior=offsetof(YR_UnitPolicyV1,plan);
	if (!source || registered<minimum || source->struct_size<minimum) return;
	constexpr auto planned=offsetof(YR_UnitPolicyV1,roster);
	const auto n=registered>=planned && source->struct_size>=planned ? planned : registered>=prior && source->struct_size>=prior ? prior : minimum;
	std::memcpy(&dest,source,n);
	dest.struct_size=uint32_t(n);
}
inline const YR_UnitPolicyV1* Policy()
{
	if (auto* full=Lookup<YR_UnitPolicyV1>(YR_UNIT_POLICY_SERVICE,1)) return full;
	static uint64_t epoch=0;
	static YR_UnitPolicyV1 legacy{};
	auto& module=GameModule();
	if (module.ServiceRevision()!=epoch) {
		epoch=module.ServiceRevision();
		constexpr auto bytes=offsetof(YR_UnitPolicyV1,dive);
		constexpr auto prior=offsetof(YR_UnitPolicyV1,plan);
		auto* p=static_cast<const YR_UnitPolicyV1*>(module.FindService(YR_UNIT_POLICY_SERVICE,1,bytes));
		constexpr auto planned=offsetof(YR_UnitPolicyV1,roster);
		const auto registered=p && module.FindService(YR_UNIT_POLICY_SERVICE,1,planned)==p ? planned : p && module.FindService(YR_UNIT_POLICY_SERVICE,1,prior)==p ? prior : bytes;
		CopyLegacyPolicy(legacy,p,registered);
	}
	return legacy.struct_size ? &legacy : nullptr;
}
inline const YR_RosterPolicyV1* Roster() {
    if (!RulesActive()) return nullptr;
    const auto* p=Policy();
    const auto* r=p && p->struct_size>=sizeof(*p) ? p->roster : nullptr;
    return r && r->struct_size>=sizeof(*r) && r->contest && r->independent &&
        r->command && r->admit && r->prefer && r->scan ? r : nullptr;
}
struct LiftState { bool fire=true; double speed=1.; };
struct SlingOptions {
	int forward{},lateral{},height{};
	bool verified{},destroy=true;
	signed char shield=-1,armed=-1,sync=-1;
	int slot=0;
};
SlingOptions Sling(const UnitClass&);
Coord SlingPosition(const UnitClass&);
void RefreshPayloadIndex(const UnitClass&);
bool HasIndexedPayloads();
void ForgetPayloadIndex(int carrier);
void RebuildActorIndexes();
const std::vector<int>& PayloadBin(int bin);
void ArmPayload(UnitClass& carrier,FootClass& payload);
void UpdatePayload(UnitClass& carrier);
bool IsPayload(const TechnoClass&);
bool UsesCabinRules(const TechnoClass&);
bool PayloadFireAllowed(const TechnoClass&);
bool PayloadSyncTarget(const TechnoClass&);
bool PayloadDamageImmune(const TechnoClass&,int damage);
void DetachDeadPayload(FootClass&);
int PayloadSlot(const TechnoClass&);
const WeaponDataStruct* PayloadWeapon(const TechnoClass&);
LiftState LiftRules(const UnitClass& carrier);
bool CanPlanDeployment(const TechnoClass& actor);
bool ClickDeployment(const Cell& cell);
const TechnoClass* DeploymentSelection(bool foundation);
inline bool Universal(const char* name)
{
	const auto* api=Units::Policy();
	return (api && api->universal && RulesActive() && api->universal(name)) || RuleViews::ExtendedUpgrade(name);
}
void Handoff(TechnoClass& firer,TechnoClass& target,int mode);
inline int WaypointDuration()
{
	const auto* api = Units::Policy();
	return api && api->deployment && RulesActive() ? api->deployment() : 0;
}
inline const YR_UnitTraitsV1* LiftTraits(const char* name)
{
	const auto* api=Policy();
	return api && api->traits && LiftRulesActive() ? api->traits(name,sizeof(YR_UnitTraitsV1)) : nullptr;
}
inline const YR_UnitTraitsV1* Traits(const char* name)
{
	const auto* api = Units::Policy();
	return api && api->traits && RulesActive() ? api->traits(name,sizeof(YR_UnitTraitsV1)) : nullptr;
}
inline bool KeepControl()
{
	const auto* cfg = Traits(nullptr);
	return cfg && (cfg->flags & YR_CONTROL_BOARD);
}
}
