// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "geometry.h"
#include "game/common_scenario.h"
#include "target.h"
#include "index.h"
#include "techno.h"

namespace YR::Common {
// Runtime-only. Registration distinguishes reuse even at the same address.
struct TechnoRef {
    std::uint64_t generation{};
    int id{};
    RTTIType kind = RTTI_NONE;
    std::uint64_t registration{};
};

enum class LookupStatus { Found, WrongPhase, Expired, Invalid, NotRegistered, WrongKind };
struct TechnoLookup {
    LookupStatus status;
    const TechnoClass* object = nullptr; // Borrow only until the next engine mutation.
};

inline TechnoLookup Resolve(TechnoRef ref) {
    const auto state = Scenario();
    if (state.phase != Phase::Running) return {LookupStatus::WrongPhase};
    if (!ref.generation || !ref.registration || ref.id <= 0) return {LookupStatus::Invalid};
    if (ref.generation != state.generation) return {LookupStatus::Expired};
    switch (ref.kind) {
    case RTTI_UNIT: case RTTI_INFANTRY: case RTTI_AIRCRAFT: case RTTI_BUILDING: break;
    default: return {LookupStatus::Invalid};
    }
    const auto* node = TargetTracker.Find_Index(ref.id);
    const auto* entry = node ? node->Data : nullptr;
    if (!entry || entry->Fetch_ID() != ref.id) return {LookupStatus::NotRegistered};
    if (node->Registration != ref.registration) return {LookupStatus::Expired};
    // TechnoClass sets this native class bit independently of the RTTI tag.
    // Keep both checks. A matching kind alone cannot authorize the downcast.
    if (entry->Fetch_RTTI() != ref.kind || !entry->Is_Techno()) return {LookupStatus::WrongKind};
#ifdef _DEBUG
    assert(dynamic_cast<const TechnoClass*>(entry));
#endif
    return {LookupStatus::Found, static_cast<const TechnoClass*>(entry)};
}

inline TechnoRef Reference(const TechnoClass& object) {
    const auto state = Scenario();
    if (state.phase != Phase::Running) return {};
    const int id = object.Fetch_ID();
    if (id <= 0) return {};
    const auto kind = object.Fetch_RTTI();
    if (kind != RTTI_UNIT && kind != RTTI_INFANTRY && kind != RTTI_AIRCRAFT && kind != RTTI_BUILDING) return {};
    const auto* node = TargetTracker.Find_Index(id);
    return node && node->Data == &object ? TechnoRef{state.generation, id, kind, node->Registration} : TechnoRef{};
}
} // namespace YR::Common
