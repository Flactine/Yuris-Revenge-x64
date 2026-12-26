// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "phase3_rules_api.h"
#include "production_gate.h"

class TechnoTypeClass;
class BulletTypeClass;
class TerrainTypeClass;
class OverlayTypeClass;
class AnimTypeClass;
class ObjectTypeClass;
class SuperWeaponTypeClass;
class WeaponTypeClass;
class WarheadTypeClass;
class HouseClass;

namespace GameExtensions::Phase3Rules {
bool Available();
bool HasDelivery();
int SuperTab(const SuperWeaponTypeClass*);
bool HasLimboKill();
bool KeepEmptyLimboKill(const char* key);
bool HasBeam();
void Clear();
void Begin(const YR_SidebarConfigV2&, YR_EntryExistsV1);
void Type(const YR_SidebarConfigV2&, YR_EntryExistsV1, const TechnoTypeClass&);
void Super(const YR_SidebarConfigV2&, YR_EntryExistsV1, const SuperWeaponTypeClass&);
void Weapon(const YR_SidebarConfigV2&, YR_EntryExistsV1, const char* name, int32_t index);

// Game thread, current session only. Consumers must check the field's
// present bit. Null means use native behaviour, including during disconnect.
// Never hold a result over reload, service revision change or Clear().
const YR_TrajectoryDataV1* Trajectory(const BulletTypeClass*);
struct BoundTravel : YR_ProjectileTravelV1 { WarheadTypeClass* impactWarhead{}; };
const BoundTravel* Travel(const BulletTypeClass*);
const YR_ProjectilePayloadDataV1* Payload(const BulletTypeClass*);
const YR_SuperDeliveryDataV1* Delivery(const SuperWeaponTypeClass*);
const YR_LimboKillDataV1* LimboKill(const SuperWeaponTypeClass*);
void ApplyLimboKill(HouseClass&, const SuperWeaponTypeClass&);
const YR_ScenarioRulesDataV1* Scenario();
bool KeepsAlive(const TechnoTypeClass&,bool native) noexcept;
const YR_TerrainRulesDataV1* Terrain(const TerrainTypeClass*);
const YR_OverlayRulesDataV1* Overlay(const OverlayTypeClass*);
const YR_BaseRulesDataV1* Base();
int NodeRange(bool campaign);
int SiegeThreshold();
bool BaseOption(uint32_t bit);
const YR_TaskBudgetDataV1* Budget();
const YR_SupportRulesDataV1* Support();
const YR_TechnoArtDataV1* Art(const TechnoTypeClass*);
const YR_AnimationRulesDataV1* Animation(const AnimTypeClass*);
int DefaultAnimScheme();
int UnownedAnimScheme(const AnimTypeClass*,const HouseClass* invoker);
const YR_ParticleRulesDataV1* Particle(const ObjectTypeClass*);
const YR_BeamRulesDataV1* Beam(int32_t index);
int LaserDepth(const WeaponTypeClass*,int64_t buildingOffset);
int BoltDepth(const WeaponTypeClass*,int64_t buildingOffset);
const YR_AudioRulesDataV1* Audio(const TechnoTypeClass*);
const YR_SceneRulesDataV1* Scene();
inline int SparkleDelay() {
    const auto* r=Scene();
    return r && (r->present & YR_SCENE_SPARKLE_DELAY) && r->sparkle_delay>0 ? r->sparkle_delay : 24;
}
}
