// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "control_policy.h"
class HouseClass;
class AnimClass;
class TechnoClass;
class BuildingClass;
class BuildingTypeClass;
struct IStream;
struct YR_SidebarConfigV2;
namespace GameExtensions::Control {
void Register();
bool Execute(int action,int index=-1);
bool FocusTest(HouseClass* target);
bool Validate();
void Defeated(HouseClass&);
void ConfigureRecords(const YR_SidebarConfigV2*);
void Record(const char* id,int owner,int parameter);
void SpawnSource(const AnimClass&,const TechnoClass*);
void SpawnLanded(const AnimClass&,const TechnoClass&);
void PlanSpawn(const AnimClass&,const TechnoClass*,int owner);
void SpawnPlaced(int animation,const TechnoClass&);
void ReleaseSpawn(const AnimClass&);
void Produced(const TechnoClass&,const HouseClass*);
void EnemyKilled(const TechnoClass& victim,const TechnoClass& attacker);
// Read after both native effect updates. -1 disables the hot-path sample.
inline int observedBuffPeak=-1;
void ObserveBuffs(const TechnoClass&,int count);
void FinishRecords(bool won);
void AbortRecords(bool restarted);
void ScoreRecords(const HouseClass&,int score);
void SetRecordFlag(const char*,int owner,int64_t value);
void SetOutcomeTag(const char*,int owner);
bool TrackingEvents();
bool EventTypeInGroup(const char* group,const char* id);
int64_t ReadEventFlag(const char*);
void AddEventFlag(const char*,int64_t amount=1);
void SetEventFlag(const char*,int64_t value=1);
bool EventBaseMissing();
void Diplomacy(const HouseClass& actor,const HouseClass& other,bool wasAlly);
void EventIncome(const HouseClass&,const char* metric,int64_t amount);
void EventPower(const HouseClass&);
void EngineerEntered(const HouseClass* actor,const HouseClass* previous,const BuildingTypeClass*,bool captured,bool repaired,bool baseMissing);
void EventInfiltrated(const BuildingTypeClass&,const HouseClass&,const HouseClass* previous,int64_t income);
void EventUpgrade(const HouseClass&,const BuildingTypeClass&);
void ConfirmedDeath(const TechnoClass&,const HouseClass* killer,const TechnoClass* attacker=nullptr);
long SaveRecords(IStream*);
long LoadRecords(IStream*);
}
