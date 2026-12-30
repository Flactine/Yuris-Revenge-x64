// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#pragma once
#include <cstdint>
#include <map>
#include "rtti.hh"
#include "ecs/buildable_slots.h"

class Coord;
class TechnoClass;
class BuildingClass;
class BuildingTypeClass;
class HouseClass;
class TechnoTypeClass;

namespace BuildingIndex {
bool IsEnhancer(int id);
int CountGridAt(const HouseClass*,const Coord&,int source,int radius,int footprint);
int CountGrid(const HouseClass*,const TechnoClass*,int source,int radius);
int32_t __cdecl CountEnhancers(void* context,int32_t source,int32_t radius);
std::map<int, BuildingClass*> const& Forwarders();
struct Candidate {
    BuildingClass* Building = nullptr;
    std::uint64_t Token = 0;
    explicit operator bool() const { return Building != nullptr; }
};
BuildingClass* TunnelHost(BuildingClass const& entrance);
void Synchronize(BuildingClass* building);
void RegisterSources(TechnoTypeClass const& unit);
bool HasPower(HouseClass const* owner, TechnoTypeClass const& unit);
void Remove(BuildingClass const* building);
void Forget(HouseClass const* owner);
void Clear();
void Rebuild();
void InvalidateBuildables();
void InvalidateRadarSlots();
void RadarTypeChanged(HouseClass const& owner, BuildingTypeClass const& before, BuildingTypeClass const& after);
int NextRadarSlot(HouseClass const& owner, YR::ECS::BuildableSlots::Cursor& cursor);
int NextBuildableSlot(HouseClass const& owner, YR::ECS::BuildableSlots::Cursor& cursor);
int BonusFactories(HouseClass const* owner, RTTIType type, bool naval, int active);
unsigned FactoryCountries(HouseClass const* owner, RTTIType type, bool naval);
unsigned UnscoredCount(HouseClass const* owner, int type);
bool HasUnscored(HouseClass const* owner, int type);
bool HasUpgrade(HouseClass const* owner, int type);
unsigned UpgradeCount(HouseClass const* owner, int type);
bool HasBoon(HouseClass const* owner, TechnoTypeClass const* type);
// Merge live physical providers into caller-owned states (0 absent, 1 offline,
// 2 online). Existing online states win; virtual/Always grants stay with caller.
void SuperProviders(HouseClass const& owner, unsigned char* states, int count);
// Follow actual House::Buildings membership separately from generic roles.
// An unenrollment needs no live type; enrollment rechecks all three upgrades.
void SuperMembership(HouseClass const& owner, BuildingClass const& site, bool enrolled);
Candidate NextProvider(HouseClass const* owner, bool academy, std::uint64_t after);
Candidate NextWall(HouseClass const* owner, std::uint64_t after);
std::uint64_t LastToken();
Candidate NextFactory(HouseClass const* owner, RTTIType type, bool naval, std::uint64_t after);
Candidate NextCoreExit(HouseClass const* owner,int type,std::uint64_t after);
}
