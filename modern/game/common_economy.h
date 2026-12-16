// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/common_scenario.h"
#include <climits>
#include "house.h"

namespace YR::Common::Economy {
inline int Available(HouseClass& house) {
    return Detail::OnThread() ? house.Available_Money() : 0;
}
// Legacy storage UI truncates each slot. Physical deposits still use
// AresIncome's fractional capacity and intrusive space/supply lists.
struct Inventory { int capacity, used; int Free() const { return capacity - used; } };
inline Inventory Stock(const HouseClass& house) {
    if (!Detail::OnThread()) return {};
    return {house.Capacity, int(house.Tiberium.Get_Total_Amount())};
}
enum class Reason { Income, Expense, Refund };
struct Change { Reason reason; int actual; };
// Public adjustments require a running simulation and a writable caller.
Change Adjust(HouseClass& house, long long delta);
Change Refund(HouseClass& house, int amount);
}
