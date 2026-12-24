// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>
class CCINIClass;
class BuildingClass;
class ScenarioClass;
class TechnoClass;
class SuperClass;
class HouseClass;
class TechnoTypeClass;
namespace GameExtensions::Battle {
void SuperDependency(HouseClass&,const TechnoTypeClass&,int delta) noexcept;
bool SuperBlocked(const SuperClass&) noexcept;
bool SuperSchedule(HouseClass&,bool expert) noexcept;
int EngineerEntry(const BuildingClass&) noexcept;
void LoadSettings(ScenarioClass&,CCINIClass&,const char*) noexcept;
int Campaign(ScenarioClass*,int,int,bool retry=false) noexcept;
bool AllowCharge(SuperClass&) noexcept;
int RadarOrigin(int side,int style,int x,int width) noexcept;
bool LocalKey(uint32_t key,uint32_t modifiers) noexcept;
class SequenceScope final {
    static inline thread_local const TechnoClass* preserved{};
    const TechnoClass* previous=preserved;
public:
    SequenceScope(const TechnoClass*,int weapon) noexcept;
    SequenceScope(const SequenceScope&)=delete;
    ~SequenceScope() { preserved=previous; }
    static bool reset(const TechnoClass* actor) noexcept { return preserved!=actor; }
};
class SightAudience final {
    static inline thread_local int choice=-1;
    int previous;
public:
    SightAudience(const TechnoClass&,int phase,bool explicitHouse) noexcept;
    ~SightAudience() { choice=previous; }
    SightAudience(const SightAudience&)=delete;
    SightAudience& operator=(const SightAudience&)=delete;
    static int Choice() noexcept { return choice; }
};
}
