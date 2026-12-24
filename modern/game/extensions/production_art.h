// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "builtype.h"
namespace GameExtensions::RuleViews {
// Borrowed for the current rules session. A null name selects the roof variant.
const BuildingTypeClass::AnimDataType* UpgradeArt(const BuildingTypeClass*,int slot);
const BuildingTypeClass::AnimDataType* RoofArt(const BuildingTypeClass*,const char* current=nullptr);
}
