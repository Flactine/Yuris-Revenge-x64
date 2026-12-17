// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
class TeamClass;
namespace GameExtensions::TeamOrders {
bool Available();
bool Step(TeamClass& team, int id, int argument, bool started);
}
