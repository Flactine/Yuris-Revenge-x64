// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "geometry.h"
#include <cstdint>
#include <span>
class HouseClass;
namespace GameExtensions::RuleViews {
std::uint64_t EnhancerPreviewRevision();
}
namespace BuildingIndex {
struct Ring { Coord origin; int radius; };
// Borrow until the next placement query or building index mutation.
std::span<const Ring> EnhancerPreview(const HouseClass*,int plant,Cell center);
}
