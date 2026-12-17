// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
class TActionClass;

namespace GameExtensions::MapStrike {
bool Available();
void Execute(const TActionClass& entry);
}
