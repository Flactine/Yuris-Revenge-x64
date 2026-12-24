// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>
#include <map>
#include <vector>

class CCINIClass;
class AircraftClass;
class AircraftTypeClass;
class BuildingClass;
class BuildingTypeClass;
class HouseClass;
class FactoryClass;
class UnitClass;
class Cell;
namespace GameExtensions::RuleViews {
int AutoBuildingGap(const BuildingTypeClass&);
}
namespace ProductionAdmission {
bool AutoPlace(FactoryClass&,bool independent);
bool Enabled();
bool DefenseReserved(const HouseClass& house,int type);
bool TryDefense(HouseClass& owner,int type);
void AdvanceDefense(HouseClass& owner);
bool StartExpansion(BuildingClass& yard);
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
        std::vector<const AircraftTypeClass*> assigned;
        unsigned visited{};
    };
    std::map<int,Pool> pools;
    std::map<int,int> demand;
    unsigned attempt{};
    bool prepared{};
    bool Assign(const AircraftTypeClass& type,bool reserve);
public:
    void Observe(const AircraftClass&);
    void Reserve(const AircraftTypeClass&,int count);
    void Add(const BuildingClass&);
    bool Accept(const AircraftTypeClass&);
    bool Allows(const HouseClass&,const AircraftTypeClass&);
};
}
namespace ProductionIndex {
void ReserveAircraft(const HouseClass&,ProductionAdmission::Docks&);
}
namespace BuildingIndex {
void AvailableDocks(const HouseClass&,ProductionAdmission::Docks&);
}
