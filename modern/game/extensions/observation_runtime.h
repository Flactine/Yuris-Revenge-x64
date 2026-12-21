// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <objidl.h>
class TechnoClass;
class BulletClass;
namespace ObjectLinks {
void RedirectIncoming(TechnoClass&,BulletClass&);
}
struct YR_SidebarConfigV2;
struct VoxelDataStruct;
namespace GameExtensions {
// Internal engine stream section. Load requires a fresh recipient.
namespace Obs {
HRESULT Save(const TechnoClass&,IStream*);
HRESULT Load(TechnoClass&,IStream*);
}
const VoxelDataStruct* ChargeModel(const TechnoClass&) noexcept;
void ResetObservationWeapons() noexcept;
void BindObservationWeapon(const YR_SidebarConfigV2*,const char* id,int index,bool indexWeapon) noexcept;
bool ApplyObservation(TechnoClass&,const char* id,int duration=0) noexcept;
bool RemoveObservation(TechnoClass&,const char* id) noexcept;
void TransferGiftObservations(TechnoClass& from,TechnoClass& to) noexcept;
void ObservationPassengers(TechnoClass&) noexcept;
bool PauseForObservation(TechnoClass&);
bool ObservationFrozen(const TechnoClass&) noexcept;
bool GiftMarked(const TechnoClass&) noexcept;
}
