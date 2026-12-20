// SPDX-License-Identifier: GPL-3.0-or-later
#include "yrpp_read.hpp"
#include "yrpp_target.hpp"
#include "yrpp_timer.hpp"
#include <cstdio>
#include <cstdlib>
#include <limits>

namespace {
int checks{};
void Verify(bool ok, const char* label) {
    if (!ok) {
        std::fprintf(stderr, "FAIL #%d %s\n", checks + 1, label);
        std::exit(EXIT_FAILURE);
    }
    ++checks;
}

#include "yrpp_coord_test.inc"
#include "yrpp_timer_test.inc"
#include "yrpp_target_test.inc"
}

int main() {
    CheckYRppCoords();
    CheckYRppTimer();
    CheckYRppTargets();
    using namespace YRpp;
    static_assert(EnumFunctions::IsTechnoEligible({TargetTechnoKind::Aircraft}, AffectedTarget::Unit));
    static_assert(EnumFunctions::IsCellEligible({false, false, false}, AffectedTarget::Land));
    // Original AdvancedDrive and Patrol compare squared distances. Exercise
    // S1 coordinate delivery and both policies without a live object.
    FootView unit{};
    unit.value.x = 768;
    unit.value.y = 1024;
    unit.value.z = 320;
    const auto pos = unit.GetCoords();
    Verify(pos.DistanceFromSquared({0, 0, 320}) == 1280.0 * 1280.0, "lepton distance at equal height");
    Verify(pos.DistanceFromSquared({0, 0, 0}) > 1280.0 * 1280.0, "3D distance retains elevation");
    // GiftBox copies a live ROF countdown. Pausing the source must not
    // change the destination's expiry or require another clock read.
    CDTimerClass rof{10, 90}, gift;
    if (rof.InProgress(93)) gift.Start(rof.GetTimeLeft(93), 93);
    rof.Pause(94);
    Verify(gift.InProgress(99) && gift.Completed(100) && !rof.Completed(100), "independent ROF transfer");
    std::printf("PASS %d SDK checks\n", checks);
}
