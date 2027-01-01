// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <objidl.h>
class TechnoClass;
class BulletClass;
namespace ObjectLinks {
bool HasIncomingShot(const BulletClass&);
void RedirectIncoming(TechnoClass&,BulletClass&);
}
struct YR_SidebarConfigV2;
struct WeaponDataStruct;
struct VoxelDataStruct;
namespace GameExtensions {
namespace Obs {
// Per-unit stream. Load into an empty observation slot after pointer reset.
void ResetRateDown(TechnoClass&) noexcept;
HRESULT Save(const TechnoClass&, IStream*);
HRESULT Load(TechnoClass&, IStream*);
const WeaponDataStruct* FinalWeapon(const TechnoClass&,int,const WeaponDataStruct*);
struct ShieldHit;
int HullDamage(TechnoClass&,ShieldHit&,int damage) noexcept;
}
const VoxelDataStruct* ChargeModel(const TechnoClass&) noexcept;
void ResetObservationWeapons() noexcept;
void BindExtraWeapon(const char* id,int index) noexcept;
void BindObservationWeapon(const YR_SidebarConfigV2*,const char* id,int index,bool indexWeapon) noexcept;
bool ApplyObservation(TechnoClass&,const char* id,int duration=0) noexcept;
bool RemoveObservation(TechnoClass&,const char* id,bool missingOK=false) noexcept;
void TransferGiftObservations(TechnoClass& from,TechnoClass& to) noexcept;
void ObservationPassengers(TechnoClass&) noexcept;
bool PauseForObservation(TechnoClass&);
bool ObservationFrozen(const TechnoClass&) noexcept;
void SeedScenarioObservations();
bool GiftMarked(TechnoClass&) noexcept;
}
