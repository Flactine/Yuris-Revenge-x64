// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
class TeamClass;

namespace GameExtensions::TeamLoad {
bool Available();
bool BoardingAvailable();
bool Step(TeamClass& team);
}
