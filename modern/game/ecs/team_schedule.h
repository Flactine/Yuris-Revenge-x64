// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ordered_pass.h"

namespace YR::ECS {
// A command can synchronously remove and rejoin a member or retire the
// whole team. Track the live call stack, not a persistent second roster.
// Recruitment can legitimately change the roster before coordination.
class TeamTurn final {
    inline static thread_local TeamTurn* active = nullptr;
    TeamTurn* const outer = active;
    const TeamClass* team;
    bool changed = false;
    bool interrupted = false;
public:
    explicit TeamTurn(const TeamClass& owner) : team(&owner) { active = this; }
    ~TeamTurn() { active = outer; }
    TeamTurn(const TeamTurn&) = delete;
    TeamTurn& operator=(const TeamTurn&) = delete;

    bool Live() const { return team != nullptr; }
    bool Continuing() const { return Live() && !interrupted; }
    bool Stable() const { return Continuing() && !changed; }

    // Void legacy entry points cannot report cancellation directly. Invalidate
    // only the commands nested inside this team's current simulation turn.
    void Interrupt() const {
        if (!team) return;
        for (auto* turn = active; turn; turn = turn->outer)
            if (turn->team == team) turn->interrupted = true;
    }
    static void RosterChanged(const TeamClass* owner) {
        for (auto* turn = active; turn; turn = turn->outer)
            if (turn->team == owner) turn->changed = true;
    }
    static void Retire(const TeamClass* owner) {
        for (auto* turn = active; turn; turn = turn->outer)
            if (turn->team == owner) turn->team = nullptr;
    }
};
}
