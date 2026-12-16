// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/common_object.h"
#include "game/common_counts.h"
#include <optional>

namespace YR::Common {
enum class ObjectEvent { Created, Removed, EnteredWorld, LeftWorld, OwnerChanged };
enum class OwnerReason { None, Capture, Control, Release, PermanentControl, Dependent };
enum class WorldReason { None, Placement, Boarding, Unload, Withdrawal, Removal };
enum class RemovalReason { None, FactoryAbandoned, Unspecified, Sold };

struct ObjectNotice {
    ObjectEvent event;
    TechnoRef subject;
    int frame;
    TypeKey type;
    int ownerId;
    RemovalReason reason;
    Coord position;
    WorldReason world = WorldReason::None;
    int previousOwnerId = -1;
    OwnerReason ownership = OwnerReason::None;
};

using ObjectObserver = void (*)(const ObjectNotice&) noexcept;

inline bool ObserveSimulationObjects(unsigned priority, ObjectObserver observer) noexcept {
    return Detail::objects.Add(priority, observer, true);
}
inline bool StopObservingSimulationObjects(unsigned priority, ObjectObserver observer) noexcept {
    return Detail::objects.Remove(priority, observer, true);
}
inline bool ObserveObjects(unsigned priority, ObjectObserver observer) noexcept {
    return Detail::objects.Add(priority, observer);
}
inline bool StopObservingObjects(unsigned priority, ObjectObserver observer) noexcept {
    return Detail::objects.Remove(priority, observer);
}
} // namespace YR::Common
