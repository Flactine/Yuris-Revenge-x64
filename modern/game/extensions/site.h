// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
class BuildingClass;
class BuildingTypeClass;
class HouseClass;
class TechnoTypeClass;
class FactoryClass;
namespace GameExtensions::Lines {
FactoryClass* FoundationFactory(const BuildingClass&);
}
namespace GameExtensions::Site {
// Native ready buildings briefly share the same product link during
// Unlimbo. Exclude only that transaction, including nested callbacks.
struct ReadyPlacement {
    inline static thread_local FactoryClass* current{};
    inline static thread_local const BuildingClass* product{};
    FactoryClass* previous=current;
    const BuildingClass* previousProduct=product;
    ReadyPlacement(FactoryClass* f,const BuildingClass* placed) {
        if (f) current=f;
        product=f ? placed : nullptr;
    }
    ~ReadyPlacement() { product=previousProduct; current=previous; }
};
// The lane is unlinked before deleting a cancelled product. Keep the
// unpaid foundation recognizable throughout the synchronous destructor.
struct Cancelling {
    inline static thread_local FactoryClass* current{};
    FactoryClass* previous=current;
    explicit Cancelling(FactoryClass* f) { current=f; }
    ~Cancelling() { current=previous; }
};
bool Enabled(const HouseClass&, const BuildingTypeClass&);
bool UsesSiteClock(HouseClass&,const TechnoTypeClass&);
void BindAI(FactoryClass&);
bool DeathWeapon(const BuildingClass&);
bool ContinuousParticles(const BuildingClass&);
void UpdateParticles(BuildingClass&, FactoryClass&);
bool SidebarClock(FactoryClass*);
int BuildingClock(const BuildingClass&);
BuildingClass* Waiting(FactoryClass*);
BuildingClass* ForTab(const HouseClass&, FactoryClass*, bool defense);
bool RecallTab(bool defense);
FactoryClass* Order(const BuildingClass&);
bool Finish(BuildingClass&, FactoryClass&);
void Lost(BuildingClass&, FactoryClass&);
bool Prompt(FactoryClass*, int id);
}
