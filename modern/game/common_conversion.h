// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "geometry.h"
#include "techno.h"

namespace YR::Common::Conversion {
namespace Engine {
void LimboForPacking(TechnoClass& source);
bool RetainsControlDuringPacking(const TechnoClass& source);
}

// Borrowed only during commit. An in-place conversion retains registration.
// A replacement already has its own registration and independent counters.
struct Change {
    TechnoClass& source;
    TechnoClass& result;
    const TechnoTypeClass& previous;
    bool RetainsIdentity() const { return &source == &result; }
};
} // namespace YR::Common::Conversion
