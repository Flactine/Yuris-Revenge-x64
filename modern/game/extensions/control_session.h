// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "control_policy.h"
class HouseClass;
class AnimClass;
class TechnoClass;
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
long SaveRecords(IStream*);
long LoadRecords(IStream*);
}
