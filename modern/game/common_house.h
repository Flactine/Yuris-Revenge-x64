// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "geometry.h"
#include "game/common_scenario.h"
#include "game/building_index.h"
#include "game/ares_radar_jam.h"
#include "globals.h"
#include "house.h"
#include "houstype.h"
#include "building.h"

namespace YR::Common::House {
// Direction is observer -> subject. Neutral means multiplayer passive for
// enemy selection. Defeat is independent of membership and diplomacy.
enum class Relation { Unknown, Self, Ally, Neutral, Enemy };
inline Relation Between(const HouseClass& observer, const HouseClass* subject) {
    if (!Detail::OnThread() || !subject || !subject->Class) return Relation::Unknown;
    if (&observer == subject) return Relation::Self;
    if (observer.Is_Ally(subject)) return Relation::Ally;
    return subject->Class->IsMultiplayPassive ? Relation::Neutral : Relation::Enemy;
}
// Presentation only. Alliance announcements include the viewer's own house.
inline bool FriendlyToViewer(const HouseClass& subject) {
    return Detail::OnThread() && PlayerPtr && PlayerPtr->Is_Ally(&subject);
}
inline bool Defeated(const HouseClass& house) {
    return Detail::OnThread() && house.IsDefeated;
}
inline const HouseClass* Owner(const TechnoClass& object) {
    return Detail::OnThread() ? object.House : nullptr;
}

struct Grid {
    int output, drain;
    bool blackout, drained;
    bool Low() const { return output < drain; }
    bool Outage() const { return blackout || drained; }
};
inline Grid Power(const HouseClass& house) {
    if (!Detail::OnThread()) return {};
    return {house.Power, house.Drain, int(house.PowerBlackoutTimer) != 0, house.IsBeingDrained};
}
// Manual switch only. EMP and automatic power loss have separate state.
inline bool SwitchedOn(const BuildingClass& site) {
    return Detail::OnThread() && site.IsOn;
}

// BuildingIndex owns presence, transfer, removal, clear and restore.
// Radar jam links are maintained by AresRadarJam. Never retain a candidate
// across a callback. Resume by token within the same scenario.
namespace Index {
inline bool Upgrade(const HouseClass& owner, int id) {
    return Detail::OnThread() && BuildingIndex::HasUpgrade(&owner, id);
}
inline bool Supplied(const HouseClass& owner, const TechnoTypeClass& unit) {
    return Detail::OnThread() && BuildingIndex::HasPower(&owner, unit);
}
inline bool Jammed(const TechnoClass& receiver) {
    return Detail::OnThread() && AresRadarJam::Jammed(&receiver);
}
struct Factory { const BuildingClass* site; std::uint64_t token; };
inline Factory NextFactory(const HouseClass& owner, RTTIType type, bool naval, std::uint64_t after) {
    if (!Detail::OnThread()) return {};
    const auto next = BuildingIndex::NextFactory(&owner, type, naval, after);
    return {next.Building, next.Token};
}
}
}
