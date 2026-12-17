// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
class TechnoTypeClass;
class HouseClass;
namespace GameExtensions::ConditionValues {
const TechnoTypeClass* Resolve(int object);
const HouseClass* Neutral();
bool Count(const HouseClass& owner,int object,double& value);
bool SuperWeapon(const HouseClass& owner,int object,double& value);
double Money(const HouseClass& owner);
double Surplus(const HouseClass& owner);
bool LowPower(const HouseClass& owner);
bool Prerequisite(const HouseClass& owner,int object);
}
