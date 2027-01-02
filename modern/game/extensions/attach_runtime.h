// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>
class TechnoClass;
class HouseClass;
class TechnoTypeClass;
class WarheadTypeClass;
class ObjectClass;
struct YR_EffectItemV1;
namespace GameExtensions {
int CommandAttach(TechnoClass&,TechnoClass*,const YR_EffectItemV1*,uint32_t) noexcept;
int CommandDetach(TechnoClass&,bool,const char* const*,uint32_t) noexcept;
int CommandTransfer(TechnoClass&,TechnoClass&) noexcept;
void ConvertedObservations(TechnoClass&,const TechnoTypeClass& previous) noexcept;
int ActivePhobosTypes(const TechnoClass&) noexcept;
bool UnifiedEffect(const char* id) noexcept;
bool CanGrantEffect(const char* id,int duration) noexcept;
// Host-only. 0 uses the configured duration, negative lasts indefinitely.
// A zero removal channel selects all non-passenger sources by effect ID.
bool ApplyPhobosEffect(TechnoClass&,const char* id,int duration=0,TechnoClass* source=nullptr,uint32_t channel=0) noexcept;
bool RemovePhobosEffect(TechnoClass&,const char* id,uint32_t channel=0) noexcept;
bool RetireCounterEffect(TechnoClass&,const char* id,uint32_t channel) noexcept;
bool HasPhobosEffect(const TechnoClass&,const char* id) noexcept;
// Consume derived state only. Drawing never updates a lease or dispatches events.
void PhobosTint(const TechnoClass&,unsigned view,unsigned short& color,int& delta) noexcept;
double PhobosFirepower(const TechnoClass&) noexcept;
double PhobosCritChance(const TechnoClass&,const char* warhead,double base) noexcept;
bool PhobosUnkillable(const TechnoClass&) noexcept;
// Called once with actual hull loss, before any trigger can change either endpoint.
bool CreditDamage(TechnoClass*&,ObjectClass&,int,const WarheadTypeClass*,HouseClass*&);
double PhobosSpeed(const TechnoClass&) noexcept;
double PhobosROF(const TechnoClass&) noexcept;
}
