// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_b_native.h"

namespace GameExtensions::Battle::Schedule {
template<class House>
bool Eligible(House* owner,bool skirmish) noexcept {
    return skirmish && owner && owner->IsStarted && !owner->IsDefeated &&
        !owner->Is_Human_Player() && !owner->Is_Player_Control();
}

// Fold priority into the same native candidate pass. A newly winning
// tier discards lower tickets once, without a second list or RNG call.
template<class Distribution>
bool Admit(Distribution& choices,int& best,bool& special,int priority) {
    if (priority<best) return false;
    if (priority>best) {
        choices.Clear();
        best=priority;
        special=false;
    }
    return true;
}

template<class Trigger,class House,class Enemy>
int Candidate(Trigger& trigger,House* owner,Enemy* enemy,int index,int weight) noexcept {
    auto e=Native(YR_B_SCHEDULE,0,owner);
    e.kind=index<0 ? YR_B_SCHED_PICKED : YR_B_SCHED_PRIORITY;
    e.instance=index;
    e.type_index=weight;
    auto* first=trigger.Get_First_TeamType();
    auto* second=trigger.Get_Second_TeamType();
    e.data.trigger={trigger.Name(),first ? first->Fetch_Heap_ID() : -1,
        second ? second->Fetch_Heap_ID() : -1,enemy ? enemy->Fetch_ID() : -1};
    return Reduce(e,0,32767);
}

template<class T>
bool Preparing(const T& team) noexcept {
    return !team.IsHasBeen && !team.IsMoving && !team.IsFullStrength &&
        !team.IsForcedActive && !team.IsLeaveMap;
}

template<class T,class Unit>
bool Apply(T& team,int action,Unit* first) {
    if (!Preparing(team)) return false;
    if (action==1) return true;
    if (action!=2) return false;
    // No team walk here. Native Remove owns the row debit, linked list,
    // tag, member and recruitment notifications. Recheck after it returns.
    if (first) {
        if (first->Team!=&team) return false;
        first->IsAutocreateRecruitable=true;
        team.Remove(first);
    }
    if (!team.Member && team.Total==0 && Preparing(team)) {
        team.IsHasBeen=true;
        team.IsAltered=true; // next native Recalc_Strength retires the team
    }
    return true;
}

template<class T>
bool Notify(T& team,int kind,bool live) {
    if (!Enabled(YR_B_SCHEDULE) || !Eligible(team.House,live) || team.ID<=0 ||
        !team.Class || !team.Class->TaskForce || team.CreationFrame<0) return false;
    const int type=team.Class->Fetch_Heap_ID();
    if (type<0) return false;
    auto e=Native(YR_B_SCHEDULE,0,team.House,team.Member);
    e.kind=kind;
    e.instance=team.ID;
    e.type_index=type;
    e.data.schedule={team.CreationFrame,team.Total,team.Class->TaskForce->Required_Object_Count(),
        int(team.IsFullStrength),int(team.IsMoving),int(team.IsReforming),
        int(team.IsForcedActive),int(team.Class->IsBaseDefense)};
    const int action=Reduce(e,0,2);
    return kind==YR_B_SCHED_UPDATE && action && team.ID==e.instance && team.Class &&
        team.Class->Fetch_Heap_ID()==type && team.House && team.House->Fetch_ID()==e.owner.id &&
        team.Total==e.data.schedule.total && Apply(team,action,static_cast<FootClass*>(team.Member));
}
}
