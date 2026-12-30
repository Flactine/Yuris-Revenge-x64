// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#pragma once

#include "game/ares_income.h"
#include "building.h"
#include "builtype.h"
#include "globals.h"

namespace AresIncome {
// Building AI owns the time-stop and limbo gates. Keep its object order and
// native countdown, with no second clock or list of all income producers.
void Settle(BuildingClass& building, bool baseDue, bool upgradesDue);
inline bool Tick(BuildingClass& building)
{
    auto const& cash = building.Cash;
    const bool base = building.Class->ProduceCashDelay > 0 && building.CashProductionTimer == 0;
    const bool upgrades = cash.Next && Frame >= cash.Next;
    // A visible label moves until the frame that erases it. An accrued delta
    // without a label can sleep until the display cooldown has elapsed.
    if (!base && !upgrades && !cash.Shown && !(cash.Pending && Frame >= cash.NextDisplay)) return false;
    Settle(building, base, upgrades);
    return true;
}
}
