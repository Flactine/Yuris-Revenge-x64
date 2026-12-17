// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

class TeamClass;
class FootClass;
class TechnoClass;

namespace GameExtensions::TeamCombatOrders {
FootClass* Leader(TeamClass& team, bool attack);
bool CanAttack(FootClass& leader, TechnoClass& candidate);
bool CanMoveTo(FootClass& leader, TechnoClass& target);
bool Attack(TeamClass& team, TechnoClass& target);
bool Move(TeamClass& team, FootClass& leader, TechnoClass& target, int distanceCells, int mode);
void Stop(TeamClass& team, TechnoClass* oldTarget);
}
