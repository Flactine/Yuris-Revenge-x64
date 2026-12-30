// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "rtti.hh"

namespace NativeSave {
// Internal request predicates. Serialized records announce an actual RTTI,
// never a category. Test the tag before publishing even one pointer.
inline constexpr int TechnoReference = -2;
inline constexpr int SceneReference = -3;
// Only requests carry this negative tag. No on-disk ID or object image
// changes. Owners delete the record, while ordinary references may alias it.
inline constexpr int OwnedReference(RTTIType type) noexcept { return -4 - int(type); }
inline constexpr int RadiationCenter = OwnedReference(RTTI_RADSITE);
inline constexpr int RadiationLamp = OwnedReference(RTTI_LIGHTSOURCE);
inline constexpr bool ExclusiveReference(int expected) noexcept {
    return expected < OwnedReference(RTTI_NONE) && expected > OwnedReference(RTTI_COUNT);
}
inline bool AcceptsReference(int expected,int actual) noexcept {
    if (expected == -1) return true;
    if (ExclusiveReference(expected)) return actual == -4 - expected;
    if (expected != TechnoReference && expected != SceneReference) return expected == actual;
    switch (actual) {
    case RTTI_UNIT: case RTTI_AIRCRAFT: case RTTI_BUILDING: case RTTI_INFANTRY:
        return true;
    case RTTI_CELL: case RTTI_TERRAIN: case RTTI_BULLET: case RTTI_ANIM:
    case RTTI_WAVE: case RTTI_PARTICLE: case RTTI_PARTICLESYSTEM: case RTTI_VOXELANIM:
    case RTTI_ISOTILE: case RTTI_OVERLAY: case RTTI_SMUDGE: case RTTI_LIGHT:
        return expected == SceneReference;
    default:
        return false;
    }
}
}
