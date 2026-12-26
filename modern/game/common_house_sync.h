// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "geometry.h"
#include "game/common_scenario.h"
#include "network/protocol.h"
#include "crc.h"
#include "house.h"
#include "techno.h"
#include "foot.h"
#include "building.h"

namespace YR::Common::HouseSync {
// New gameplay fields go in their owner's ordered CRC as simulation
// values or stable IDs, never UI selections, local viewer or addresses.
// Revisit the handshake revision for changed deterministic rules or wire
// layouts. Existing events use the same exact build gate as spawn and LAN.
static_assert(NetworkProtocol::Version == 0x640700B1);
namespace Detail {
// A root can have a gift countdown and a roster at once. Fold both halves
// of its occupancy mask and stable links, excluding the cosmetic marker.
inline unsigned SpawnWord(const TechnoClass& o) {
    if (o.AutoDeathType==-1 && o.SpawnParent==-1 && o.SpawnSlot==-1 && o.SpawnDelay==-1 && !o.SpawnRounds &&
        !o.SpawnMask && o.SquadHead==-1 && o.SquadNext==-1 && o.SquadPlan==-1) return 0;
    unsigned value=unsigned(o.ID);
    auto add=[&](unsigned field) { value=(value ^ field)*0x9e3779b1u; value^=value>>16; };
    if (o.AutoDeathType!=-1) { add(unsigned(o.AutoDeathType)); add(unsigned(o.AutoDeathSince)); }
    add(unsigned(o.SpawnParent)); add(unsigned(o.SpawnSlot)); add(unsigned(o.SpawnDelay));
    add(unsigned(o.SpawnRounds)); add(unsigned(o.SpawnMask)); add(unsigned(o.SpawnMask>>32));
    add(unsigned(o.SquadHead)); add(unsigned(o.SquadNext)); add(unsigned(o.SquadPlan));
    return value;
}
// One word per existing techno. Keep the original pose contribution,
// including vehicle turret facing. Use unsigned arithmetic for wrapping.
inline unsigned TechnoWord(const TechnoClass& object) {
    const auto kind = object.Fetch_RTTI();
    unsigned word = unsigned(object.PositionCoord.As_Int()) + unsigned(object.PrimaryFacing.Current().As_Dir256());
    if (kind == RTTI_UNIT) word += unsigned(object.SecondaryFacing.Current().As_Dir256());
    if (object.Is_Foot()) {
        const auto& foot=static_cast<const FootClass&>(object);
        if (foot.Is_Yielding()) word ^= foot.YieldDeadline * 0x7feb352du;
    }
    // Simulation IDs survive a load. Never use tracker registrations,
    // local discovery/selection, viewer identity or pointer values.
    word ^= unsigned(object.ID) * 0x85ebca77u;
    word ^= (object.House ? unsigned(object.House->ID) : 0u) * 0x165667b1u;
    word ^= unsigned(object.CurrentMission) * 0x9e3779b1u;
    word ^= unsigned(object.MissionQueue) * 0x27d4eb2fu;
    word ^= unsigned(object.SuspendedMission) * 0xd3a2646du;
    word ^= unsigned(object.EMPLockRemaining) * 0x94d049bbu;
    word ^= (unsigned(object.IsInLimbo) | (unsigned(object.IsActive) << 1)) * 0x369dea0fu;
    if (kind == RTTI_BUILDING) {
        // Equal grid totals can hide different disabled sites. Bind both
        // switch and effective power state to the stable simulation ID.
        const auto& site = static_cast<const BuildingClass&>(object);
        const unsigned power = unsigned(site.IsOn) | (unsigned(site.IsPoweredOn) << 1) |
            (unsigned(site.IsGoingToBlow) << 2);
        word ^= power * (2u * unsigned(site.ID) + 1u) * 0x27d4eb2du;
        if (site.PaveRetry) word ^= unsigned(site.PaveRetry)*0xa24baed5u;
        if (site.IsGoingToBlow) word ^= unsigned(site.CountDown.Value()) * 0xdb4f0b91u;
    }
    word ^= SpawnWord(object);
    word ^= unsigned(object.Strength) * 0xc2b2ae35u;
    word ^= unsigned(object.StanceOverride)*0x9e3779b9u ^ unsigned(object.StanceActive)*0x85ebca6bu;
    return word ^ (unsigned(kind) * 0x9e3779b9u) ^ (object.DestructionSettled ? 0x85ebca6bu : 0u);
}
}
inline unsigned TechnoWord(const TechnoClass& object) {
    return OnSimulationThread() ? Detail::TechnoWord(object) : 0u;
}
inline void AddPower(CRCEngine& crc, const HouseClass& house) {
    if (!OnSimulationThread()) return;
    crc(house.Power);
    crc(house.Drain);
}
}
