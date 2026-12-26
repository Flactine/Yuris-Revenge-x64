// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "rtti.hh"
class TechnoTypeClass;
class BuildingTypeClass;
class BuildingClass;
namespace GameExtensions::Airport {
void Clear();
void Configure(const TechnoTypeClass&);
void AddIcons(BuildingClass&);
RTTIType Kind(const TechnoTypeClass&);
bool Native(const TechnoTypeClass&);
bool Restricted(const TechnoTypeClass&);
bool Allows(const BuildingTypeClass&,const TechnoTypeClass&);
bool Allows(const BuildingClass&,const TechnoTypeClass&);
bool NativeSite(const BuildingTypeClass&);
}
