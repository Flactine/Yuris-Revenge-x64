// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/common_relations.h"
#include "game/engine_lifetime.h"

namespace YR::Common::Relations::Engine {
// Only lives across a single building capture. Re-resolve the registration
// after each radio/capture callback, including before restoring the tether.
class DockTransfer {
    int id;
    std::uint64_t registration{};
    bool tethered{};
public:
    explicit DockTransfer(const TechnoClass& unit) : id(unit.Fetch_ID()) {
        const auto* node = TargetTracker.Find_Index(id);
        if (node && node->Data == &unit) registration = node->Registration;
    }
    TechnoClass* ResolveContact() const {
        const auto* node = registration ? TargetTracker.Find_Index(id) : nullptr;
        if (!node || node->Registration != registration || !node->Data || !node->Data->Is_Techno()) return nullptr;
        return static_cast<TechnoClass*>(node->Data);
    }
    bool Capture(HouseClass* owner) {
        auto* unit = ResolveContact();
        if (!unit || !owner) return false;
        tethered = unit->IsTethered;
        if (unit->House != owner) YR::Common::Engine::CaptureDependent(*unit, owner, true);
        unit = ResolveContact();
        return unit && unit->House == owner;
    }
    bool Reconnect(TechnoClass& site, HouseClass* owner) const {
        auto* unit = ResolveContact();
        if (!unit || !owner || unit->House != owner || site.House != owner || !site.RadioLinkCount() ||
            site.Transmit_Message(RADIO_HELLO, unit) != RADIO_ROGER) return false;
        unit = ResolveContact();
        if (!unit || unit->House != owner || site.House != owner) return false;
        if (tethered) site.IsTethered = unit->IsTethered = true;
        return true;
    }
};

inline bool Join(TeamClass& team, FootClass& member, bool forced = false) {
    return team.Class && team.Class->TaskForce && team.AddMember(&member, forced);
}
inline bool Leave(FootClass& member) {
    return member.Team && member.Team->Remove(&member);
}
}
