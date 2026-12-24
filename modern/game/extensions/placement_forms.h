// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
class BuildingClass;
class BuildingTypeClass;
class Cell;
class HouseClass;
class FactoryClass;
class TechnoClass;
namespace GameExtensions::RuleViews {
bool ToggleAutoBuilding(bool combat);
bool AutomaticEnabled(bool combat);
bool HasForms(const BuildingTypeClass*);
struct FormArt { const char* shape; const char* palette; int frame; };
FormArt DirectionArt(const BuildingTypeClass*,bool water,unsigned direction);
void FinalizeForms();
bool ActiveForm(const HouseClass&,const BuildingTypeClass*);
bool CountsAs(const BuildingTypeClass* main,const BuildingTypeClass* actual);
BuildingTypeClass* Form(const BuildingTypeClass*,bool water,unsigned direction);
bool AcceptForm(const BuildingTypeClass*,const BuildingTypeClass*);
}
namespace GameExtensions::Placing {
unsigned CursorDirection();
unsigned Facing(Cell from,Cell to,unsigned fallback);
void Press(const Cell&);
void ResetDrag(bool accepted);
Cell Cursor(const Cell&);
BuildingTypeClass* Selected(const BuildingClass&);
BuildingTypeClass* SelectAt(BuildingTypeClass&,Cell center);
bool CheckRange(HouseClass&,BuildingTypeClass&,Cell center);
bool Prepare(BuildingClass&,BuildingTypeClass*);
void Discard(TechnoClass*);
}
namespace GameExtensions::Lines {
bool ReplacePlacement(HouseClass&,int oldId,int nextId);
}
