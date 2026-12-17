// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
class TeamClass;

namespace GameExtensions::TeamRepair {
bool Available();
bool Step(TeamClass& team, int waypoint);
}
