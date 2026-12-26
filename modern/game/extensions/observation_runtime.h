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
struct VoxelDataStruct;
namespace GameExtensions {
namespace Obs {
// Per-unit stream. Load into an empty observation slot after pointer reset.
void ResetRateDown(TechnoClass&) noexcept;
HRESULT Save(const TechnoClass&, IStream*);
HRESULT Load(TechnoClass&, IStream*);
struct ShieldHit;
bool EvadeHull(TechnoClass&,ShieldHit&) noexcept;
}
const VoxelDataStruct* ChargeModel(const TechnoClass&) noexcept;
void ResetObservationWeapons() noexcept;
void BindExtraWeapon(const char* id,int index) noexcept;
void BindObservationWeapon(const YR_SidebarConfigV2*,const char* id,int index,bool indexWeapon) noexcept;
bool ApplyObservation(TechnoClass&,const char* id,int duration=0) noexcept;
bool RemoveObservation(TechnoClass&,const char* id) noexcept;
void TransferGiftObservations(TechnoClass& from,TechnoClass& to) noexcept;
void ObservationPassengers(TechnoClass&) noexcept;
bool PauseForObservation(TechnoClass&);
bool ObservationFrozen(const TechnoClass&) noexcept;
void SeedScenarioObservations();
bool GiftMarked(TechnoClass&) noexcept;
}
