// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_b_native.h"

namespace GameExtensions::B3 {
// Caller already determined whether capture is permitted and the recipient.
// False means either participant has retired. Do not continue loading cargo.
template<class Alive>
bool TransferCaptive(TechnoClass& carrier, FootClass& passenger, HouseClass* recipient,
                     const WeaponTypeClass& weapon, Alive live)
{
    if (!recipient || passenger.House == recipient) return true;
    bool reset = false;
    if (passenger.DriverKilled) {
        const int fallback = (weapon.AbductorResetDriver ? 1 : 0) | (weapon.AbductorIgnoreDriver ? 2 : 0);
        const int policy = Battle::UnitRule(YR_B_RULE_ABDUCT_DRIVER, carrier, &passenger,
                                            fallback, 0, 3, weapon.Fetch_ID());
        if (!live()) return false;
        if (policy & 2) return true;
        reset = (policy & 1) != 0;
    }
    const bool accepted = passenger.Captured(recipient, false);
    if (!live()) return false;
    if (accepted && reset && passenger.House == recipient && recipient->Class)
        passenger.DriverKilled = recipient->Class->IsMultiplayPassive;
    return true;
}
}
