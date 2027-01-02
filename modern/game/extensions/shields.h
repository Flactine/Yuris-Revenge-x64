// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "shield_policy.h"
#include "shield_class.h"
#include "health_bar.h"
#include <algorithm>
#include <climits>
#include <cmath>
class BuildingClass;
class TechnoClass;
class TechnoTypeClass;
class WarheadTypeClass;
class HouseClass;
struct YR_BShieldV1;
namespace GameExtensions::Shield {
struct Sample { int points,maximum,offset; YR_HealthBarStyleV1 style; };
extern bool enabled;
bool BlocksCritical(const TechnoClass&) noexcept;
// Register an armor source before the per-type binding pass.
void RequireArmor(const char* name);
bool Tick(TechnoClass&);
void Temporal(TechnoClass&,bool);
void OverlayTint(const TechnoClass&,unsigned,unsigned short&,int&) noexcept;
bool WatchesBuildings() noexcept;
bool WatchBuilding(int);
void RegisterProvider(int owner,int type,const BuildingClass*,bool add);
void ResetOnline();
bool Restore(TechnoClass&);
bool HasCatalog();
void ActivateProfiles() noexcept;
// Resolve a raw receipt once, including dynamic profile removal. Receive
// consumes this binding after directional and generic incoming callbacks.
bool PrepareReceipt(TechnoClass&);

double HitArmor(TechnoClass&,const WarheadTypeClass&,HouseClass*);
bool Receive(TechnoClass&,TechnoClass*&,const WarheadTypeClass&,int& hit,int distance,HouseClass* owner,bool blocked=false);
bool Repairable(const TechnoClass&,const WarheadTypeClass*);
bool CanRepair(const TechnoClass& healer,const TechnoClass& target,int slot=-1);
int Armor(const TechnoClass&,const WarheadTypeClass&);
int Armor(const TechnoClass&,const WarheadTypeClass*);
void Release(TechnoClass&);
void Convert(const TechnoClass&,TechnoClass&,const TechnoTypeClass&);
bool Read(const TechnoClass&,Sample&);
bool Inspect(const TechnoClass&,const WarheadTypeClass*,YR_BShieldV1&);
// Preview only. Match active, non-pierced shields without invoking Update.
bool TargetArmor(const TechnoClass&,const WarheadTypeClass&,int& armor);
}
