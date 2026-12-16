// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/common_economy.h"

// Settlement follows engine decisions, including startup before Running.
namespace YR::Common::Economy::Engine {
int AvailableCredits(const HouseClass& owner);
Change SettleCredits(HouseClass& owner, int amount);
Change CancelPayment(HouseClass& owner, int purchasePrice, int outstanding);
}
