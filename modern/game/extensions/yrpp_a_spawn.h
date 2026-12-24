// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_a_actions_api.h"
#include <unordered_map>
#include <vector>

class TechnoTypeClass;
class AircraftTypeClass;
class SpawnManagerClass;
class TechnoClass;
class BuildingClass;
class AircraftClass;


namespace GameExtensions::Modules {
struct SpawnPlan {
    int initial=-1,delay=-1,normalRange{},eliteRange{};
    unsigned flags{};
    int forward{},lateral{},height{},range=-1;
    bool recovery{};
    std::vector<int32_t> animations;
    std::vector<int32_t> aircraft;
    // Preallocated scratch. Only touched synchronously on the simulation
    // thread, never held across a factory call or an extension callback.
    std::unordered_map<int,int> live;
    AircraftTypeClass* Select(const SpawnManagerClass&,int slot) noexcept;
};
bool LostCarrierPower(BuildingClass&);
bool InterceptDeath(const AircraftTypeClass*) noexcept;
void RecoveryOffset(const TechnoClass&,int& x,int& y,int& z) noexcept;
SpawnPlan* Spawns(const TechnoTypeClass*) noexcept;
int32_t __cdecl BindSpawnSlots(const YR_SpawnSlotsV1*) noexcept;
}
