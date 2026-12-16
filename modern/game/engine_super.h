// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/common_super.h"

namespace YR::Common::SuperWeapons::Engine {
// Synchronous engine only, after command dispatch or from automatic AI.
Result ExecuteOrder(SuperClass &, Cell const &, bool player, bool automatic);
bool CancelSelection(SuperClass &);
bool End(SuperClass &);
}
