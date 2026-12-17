// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/extensions/condition_values.h"
#include "game/common_counts.h"
static void CheckConditionValues(HouseClass& player) {
    namespace Values = GameExtensions::ConditionValues;
    double value = -123;
    Verify(!Values::Resolve(0) && !Values::Resolve(-1) && !Values::Resolve(INT_MAX),
           "condition invalid techno keys");
    Verify(!Values::Count(player, 0, value) && value == -123, "condition invalid count preserves output");
    Verify(!Values::SuperWeapon(player, 0, value) && !Values::SuperWeapon(player, INT_MAX, value) && value == -123,
           "condition invalid superweapon preserves output");
    Verify(Values::Money(player) == player.Available_Money() &&
               Values::Surplus(player) == double(player.Power) - double(player.Drain) &&
               Values::LowPower(player) == (player.Power_Fraction() < 1.0),
           "condition native economy and power");
    Verify(!Values::Prerequisite(player, 0), "condition invalid prerequisite fails closed");
    UnitTypeClass type("CVTEST");
    const int key = YR::Common::TypeKey::From(type).UnscoredIndex() + 1;
    Verify(Values::Resolve(key) == &type && Values::Count(player, key, value) && value == 0,
           "condition registered absent unit count");
    Verify(Values::Prerequisite(player, key), "condition empty prerequisites");
    type.Prerequisite.Add(INT_MAX);
    Verify(!Values::Prerequisite(player, key), "condition missing prerequisite");
}
