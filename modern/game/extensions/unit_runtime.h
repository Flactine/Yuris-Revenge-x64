// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "rules_session.h"
#include "service_lookup.h"
#include "unit_policy.h"
#include <cstddef>
#include <cstring>
#include <vector>
class Coord;
class TechnoClass;
class UnitClass;
struct WeaponDataStruct;

namespace GameExtensions::Units {
// The former table ended after handoff. Use its complete prefix only,
// never a truncated pointer. Revoke the copy on a service epoch change.
inline const YR_UnitPolicyV1* Policy()
{
	if (auto* full=Lookup<YR_UnitPolicyV1>(YR_UNIT_POLICY_SERVICE,1)) return full;
	static uint64_t epoch=0;
	static YR_UnitPolicyV1 legacy{};
	auto& module=GameModule();
	if (module.ServiceRevision()!=epoch) {
		epoch=module.ServiceRevision();
		legacy={};
		constexpr auto bytes=offsetof(YR_UnitPolicyV1,dive);
		auto* p=static_cast<const YR_UnitPolicyV1*>(module.FindService(YR_UNIT_POLICY_SERVICE,1,bytes));
		if (p && p->struct_size>=bytes) std::memcpy(&legacy,p,bytes);
	}
	return legacy.struct_size ? &legacy : nullptr;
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
void RebuildPayloadIndex();
const std::vector<int>& PayloadBin(int bin);
void ArmPayload(UnitClass& carrier,UnitClass& payload);
void UpdatePayload(UnitClass& carrier);
bool IsPayload(const TechnoClass&);
bool UsesCabinRules(const TechnoClass&);
bool PayloadFireAllowed(const TechnoClass&);
bool PayloadSyncTarget(const TechnoClass&);
bool PayloadDamageImmune(const TechnoClass&,int damage);
void DetachDeadPayload(UnitClass&);
int PayloadSlot(const TechnoClass&);
const WeaponDataStruct* PayloadWeapon(const TechnoClass&);
LiftState LiftRules(const UnitClass& carrier);
bool CanPlanDeployment(const TechnoClass& actor);
const TechnoClass* DeploymentSelection(bool foundation);
inline bool Universal(const char* name)
{
	const auto* api=Units::Policy();
	return api && api->universal && RulesActive() && api->universal(name);
}
void Handoff(TechnoClass& firer,TechnoClass& target,int mode);
inline int WaypointDuration()
{
	const auto* api = Units::Policy();
	return api && api->deployment && RulesActive() ? api->deployment() : 0;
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
