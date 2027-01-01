// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "geometry.h"

class TechnoClass;
class CellClass;
namespace YR::View {
// One pointer query only. The native virtual sensing center may be offset
// from both the clicked pixel and the object's base cell. Never call it a
// second time to validate an extension's reply.
struct PointerSight {
    const TechnoClass* subject{};
    const CellClass* sensed{};
    Cell at{};
    bool Read(const TechnoClass& object);
    // Check the object registration and viewer first.
    bool Current() const noexcept;
};
}
