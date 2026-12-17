// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

class BuildingClass;
class FootClass;
class TeamClass;

namespace GameExtensions::TeamRaidOrders {
FootClass* Leader(TeamClass& team, bool capture);
bool Reachable(FootClass& leader, BuildingClass& site);
bool Approach(TeamClass& team, BuildingClass& site, int radius);
bool Capture(TeamClass& team, BuildingClass& site, int radius);
void Stop(TeamClass& team, BuildingClass* site, bool capture);
}
