// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
class TechnoClass;
class HouseClass;
class WarheadTypeClass;

namespace GameExtensions::Shield {
bool ProbesBreak(const WarheadTypeClass&,bool receipt=false,bool otherEffects=false);
// Engine-owned bursts retain the read-only guard on public SDK reentry.
inline thread_local const WarheadTypeClass* burstWarhead{};
bool DetonationBreak(TechnoClass&,TechnoClass*&,const WarheadTypeClass&,int,int,HouseClass* owner=nullptr,bool receipt=false);
bool FinishBreak(TechnoClass&,TechnoClass*&,const WarheadTypeClass*,const char* planned=nullptr);
int BreakArt(const TechnoClass&,const WarheadTypeClass*);
void BrokenWeapon(const TechnoClass&,const WarheadTypeClass*,char (&weapon)[128]);
}
namespace GameExtensions::Battle {
bool PassengerHit(const TechnoClass&) noexcept;
bool RegisteredShieldWeapon(const char*) noexcept;
bool EmitShieldWeapon(TechnoClass&,const char*) noexcept;
}
