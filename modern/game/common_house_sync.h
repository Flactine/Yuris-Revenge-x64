// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "geometry.h"
#include "game/common_scenario.h"
#include "network/protocol.h"
#include "crc.h"
#include "house.h"
#include "techno.h"
#include "building.h"

namespace YR::Common::HouseSync {
// New gameplay fields go in their owner's ordered CRC as simulation
// values or stable IDs, never UI selections, local viewer or addresses.
// Revisit the handshake revision for changed deterministic rules or wire
// layouts. Existing events use the same exact build gate as spawn and LAN.
static_assert(NetworkProtocol::Version == 0x6401000c);
namespace Detail {
// One word per existing techno. Keep the original pose contribution,
// including vehicle turret facing. Use unsigned arithmetic for wrapping.
inline unsigned TechnoWord(const TechnoClass& object) {
    const auto kind = object.Fetch_RTTI();
    unsigned word = unsigned(object.PositionCoord.As_Int()) + unsigned(object.PrimaryFacing.Current().As_Dir256());
    if (kind == RTTI_UNIT) word += unsigned(object.SecondaryFacing.Current().As_Dir256());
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
        if (site.IsGoingToBlow) word ^= unsigned(site.CountDown.Value()) * 0xdb4f0b91u;
    }
    word ^= unsigned(object.Strength) * 0xc2b2ae35u;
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
