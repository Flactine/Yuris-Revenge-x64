// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
class TechnoClass;
class InfantryClass;
class HouseClass;
class AbstractClass;
class WeaponTypeClass;
class BuildingClass;
class TechnoTypeClass;
class WarheadTypeClass;
namespace GameExtensions::Battle {
bool SkipPresentation() noexcept;
void Outcome(const HouseClass&,bool won) noexcept;
void MusicTick() noexcept;
void ForgetMusic() noexcept;
bool BuildingSparkles(BuildingClass&,int delay);
void InfantryRate(InfantryClass&,int weapon,int reason) noexcept;
int WaterSequence(const InfantryClass&,int original,int mapped,int land) noexcept;
int ParallelLine(const BuildingClass&,const TechnoTypeClass&,bool busy) noexcept;
bool InitialGuard(const TechnoClass&) noexcept;
bool AllowFallback(const TechnoClass&,const AbstractClass&,const WeaponTypeClass&,const WeaponTypeClass&) noexcept;
void ContactAmmo(TechnoClass&,const TechnoClass*,const HouseClass*,const WarheadTypeClass*,int amount,int distance) noexcept;
int ReloadDuration(const TechnoClass&,int native,bool empty) noexcept;
// Local input only. The first two calls are made at beacon mode entry,
// never in capacity probes, network packet handling or replay rendering.
bool BeaconKey(bool nativeAllowed) noexcept;
bool OpenBeaconSlot(int house) noexcept;
bool SidebarWheel(bool up,int x,int y) noexcept;
bool KeyHeld(unsigned plain) noexcept;
void ReleaseKey(unsigned plain) noexcept; // zero cancels on focus loss
}
