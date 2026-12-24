// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
namespace GameExtensions::Units {
// Offline MegaMission tags. Network and replay validators retain native 0..2.
inline constexpr int PlanMove=3, ExecuteMove=4, MarkSite=5;
template<class Move>
bool UpgradeDeployMove(Move& old,const Move& next,int move,int cell) {
    if (next.IsPlanningEvent!=PlanMove || next.Mission!=move || next.Target.Is_Valid() ||
        next.Follow.Is_Valid() || next.Destination.RTTI!=cell || old.Mission!=move ||
        (old.IsPlanningEvent!=1 && old.IsPlanningEvent!=PlanMove) ||
        old.Destination.RTTI!=cell || old.Destination.ID!=next.Destination.ID ||
        old.Whom.RTTI!=next.Whom.RTTI || old.Whom.ID!=next.Whom.ID) return false;
    const auto other=[&](const auto& target) {
        return target.Is_Valid() && (target.RTTI!=cell || target.ID!=next.Destination.ID);
    };
    // Ground clicks in this host can carry a second copy of the clicked cell.
    if (other(old.Target) || other(old.Follow)) return false;
    old.Target=next.Target;
    old.Follow=next.Follow;
    old.IsPlanningEvent=PlanMove;
    return true;
}

}
