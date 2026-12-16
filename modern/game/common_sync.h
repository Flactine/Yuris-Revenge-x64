// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/common_contract.h"
#include "game/ares_toggle_power.h"
#include "event.h"
#include "queue.h"
#include "globals.h"
#include "session.h"

namespace YR::Common {
// Local input only. Preserve submission order even for repeated clicks.
// Bind the original sender, building ID and simulation birth stamp.
// The local TechnoRef registration never crosses the network.
[[nodiscard]] inline CommandResult QueueTogglePower(HouseClass* sender, TechnoRef subject) {
    if (!CommandsAllowed()) return CommandResult::WrongPhase;
    if (!sender || sender != PlayerPtr || Session.MultiplayerObserver || Session.Play ||
        unsigned(sender->HeapID) >= unsigned(Houses.Count()) || Houses[sender->HeapID] != sender)
        return CommandResult::ConditionFailed;
    const auto lookup = Resolve(subject);
    if (!lookup.object || subject.kind != RTTI_BUILDING) return CommandResult::InvalidReference;
    auto* site = const_cast<BuildingClass*>(static_cast<const BuildingClass*>(lookup.object));
    if (!TogglePower::CanClick(sender, site, false)) return CommandResult::ConditionFailed;
    EventClass command(sender->HeapID, EventClass::TOGGLE_POWER, TargetClass(site));
    if (!command.Data.Power.Stamp) return CommandResult::InvalidReference;
    return OutList.Add(command) ? CommandResult::Queued : CommandResult::QueueFull;
}
}
