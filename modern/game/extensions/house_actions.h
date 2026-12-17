// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
class TActionClass;
class HouseClass;

namespace GameExtensions::HouseActions {
bool Available();
void Execute(const TActionClass& entry, HouseClass* owner);
}
