// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>
#include <map>
#include <vector>

class CCINIClass;
class AircraftClass;
class AircraftTypeClass;
class FootClass;
class TechnoTypeClass;
class BuildingClass;
class BuildingTypeClass;
class HouseClass;
class FactoryClass;
class UnitClass;
class Cell;
template<class T> class DynamicVectorClass;
namespace GameExtensions::RuleViews {
int AutoBuildingGap(const BuildingTypeClass&);
}
namespace ProductionAdmission {
bool AutoPlace(FactoryClass&,bool independent);
bool Enabled();
bool FinalDock(const HouseClass&,const TechnoTypeClass&);
bool DefenseReserved(const HouseClass& house,int type);
bool TryDefense(HouseClass& owner,int type,int ordinal=-1);
void AdvanceDefense(HouseClass& owner);
bool StartExpansion(BuildingClass& yard);
// Eligibility for one expansion order pass, never retained by the house.
class ExpansionOptions {
    const HouseClass& house;
    unsigned owners;
public:
    explicit ExpansionOptions(const HouseClass&);
    bool Allows(const BuildingTypeClass&) const;
    const BuildingTypeClass* Cheapest(const DynamicVectorClass<const BuildingTypeClass*>&,bool defense=false) const;
};
bool PlanExpansion(UnitClass&,bool scripted);
void LostYard(HouseClass&,int id);
void ResetPlanning();
void ConfigurePlanning(CCINIClass*,CCINIClass*);
void AdvanceExpansion(HouseClass&);
void AddSuper(const BuildingTypeClass&);
bool TakeProbe(int frame,int limit);
Cell ProbeCell(const Cell& origin,int index);
bool AutoDeployAllowed();

// Scratch for one native AI aircraft selection. No retained game pointers.
class Docks {
    struct Pool {
        std::int64_t capacity{};
        std::vector<const TechnoTypeClass*> assigned;
        unsigned visited{};
    };
    std::map<int,Pool> pools;
    struct Demand {const TechnoTypeClass* type{};int count{};};
    std::map<std::uint64_t,Demand> demand;
    unsigned attempt{};
    bool prepared{},observedUnits{};
    bool Assign(const TechnoTypeClass& type,bool reserve);
public:
    void Observe(const AircraftClass&);
    void Reserve(const TechnoTypeClass&,int count);
    void Observe(const FootClass&);
    void Add(const BuildingClass&);
    bool Accept(const TechnoTypeClass&);
    bool Allows(const HouseClass&,const TechnoTypeClass&);
};
}
namespace ProductionIndex {
void ReserveAircraft(const HouseClass&,ProductionAdmission::Docks&);
}
namespace BuildingIndex {
void AvailableDocks(const HouseClass&,ProductionAdmission::Docks&);
}
