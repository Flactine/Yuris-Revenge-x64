// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <map>

class HouseClass;
class FootClass;
class TechnoClass;
class BuildingClass;

namespace GameExtensions::AIField {
// Internal simulation entry. The caller selects the enemy and owns the
// controller index. Individual waves and team orders share this decision.
BuildingClass* ChooseObjective(HouseClass& house,HouseClass& enemy,FootClass& unit,
    const std::map<int,TechnoClass*>& controllers,int budget,bool avoid,bool planned);
}
