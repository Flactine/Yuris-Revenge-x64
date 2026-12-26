// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>
#include "production_gate.h"
class BuildingClass;
class FactoryClass;
class FootClass;
class HouseClass;
class TechnoClass;
class TechnoTypeClass;
class UnitClass;
class Cell;
struct YR_SidebarConfigV2;
class BuildingTypeClass;
namespace GameExtensions::Core {
struct Admission {
    inline static thread_local const TechnoClass* producer{};
    const TechnoClass* previous=producer;
    explicit Admission(const TechnoClass* p) { producer=p; }
    ~Admission() { producer=previous; }
};
bool Blocked(const HouseClass&,const TechnoTypeClass&,const TechnoClass* producer=nullptr);
struct Capacity {
    int used{}, limit{};
    bool full() const { return limit>0 && used>=limit; }
};
Capacity Slots(HouseClass&,const TechnoTypeClass&);
bool Full(HouseClass&,const TechnoTypeClass&,bool notify=false);
bool Darken(HouseClass&,const TechnoTypeClass&);
void ResetRules();
void BindEffects(const YR_SidebarConfigV2&,const BuildingTypeClass&,YR_EntryExistsV1);
std::uint64_t RuleRevision();
bool UsesCarrier(HouseClass&,const TechnoTypeClass&);
bool Limited(HouseClass&,const TechnoTypeClass&);
void Released(FactoryClass&);
void Forget(const HouseClass&);
// Only a live, paid carrier can be held by the delivery order.
bool Carrier(const TechnoClass&);
bool HoldFlight(const FootClass&);
bool CanDeploy(const TechnoClass&);
bool Deploy(TechnoClass&,HouseClass*);
void Commanded(TechnoClass&,HouseClass*);
void Bind(FactoryClass&);
bool BindLine(FactoryClass&);
void BindYard(FactoryClass&);
bool Yard(const FactoryClass&);
bool PendingYard(const HouseClass&,int);
bool ReservedNode(const HouseClass&,int,Cell);
int LaunchAI(FactoryClass&,BuildingClass&);
bool Fabricating(const FactoryClass&);
bool NeedsPlacement(const FactoryClass&);
// Copy the order state for host diagnostics without lending any live factory data.
struct OrderState {
    int phase, target, elapsed, balance;
    bool operator==(const OrderState&) const = default;
};
OrderState InspectOrder(const FactoryClass&);
bool AwaitingExit(const FactoryClass&);
void Producer(FactoryClass&,const BuildingClass&);
void ProducerProgress(const BuildingClass&,bool independent,int& first,int& second);
bool Advance(FactoryClass&);
bool Delivery(const FactoryClass&);
// Active deployment stage; a core in transit has no visible clock.
int DeliveryStage(const FactoryClass&);
bool Launch(FactoryClass&,BuildingClass*,Cell);
void Tick(HouseClass&);
void Removed(const TechnoClass&);
void Forget(FactoryClass&);
void Clear();
void Restore(FactoryClass&);
void Reconnect(UnitClass&);
}
