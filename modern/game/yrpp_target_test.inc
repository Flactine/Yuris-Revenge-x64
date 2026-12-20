// SPDX-License-Identifier: GPL-3.0-or-later
// Independent integer oracle for Phobos-Mix EnumFunctions.cpp normalized inputs.
#include "yrpp_target.hpp"
void CheckYRppTargets() {
    using namespace YRpp;
    for (unsigned mask = 0; mask < 256; ++mask) {
        for (unsigned bits = 0; bits < 8; ++bits) {
            const bool same = (bits & 1) != 0, neutral = (bits & 2) != 0, allied = (bits & 4) != 0;
            const bool expected = mask == 15 || (same                    ? (mask & 1) != 0
                                                 : neutral && (mask & 8) ? true
                                                                         : (mask & (allied ? 2 : 4)) != 0);
            Verify(CanTargetHouse(static_cast<AffectedHouse>(mask), {same, neutral, allied}) == expected,
                   "YRpp house differential");
        }
        for (unsigned rank = 0; rank < 4; ++rank) {
            const bool expected = mask == 7 || (mask & (rank == 2 ? 4 : rank == 1 ? 2 : 1)) != 0;
            Verify(CanTargetVeterancy(static_cast<AffectedVeterancy>(mask),
                                      static_cast<TargetVeterancy>(rank)) == expected,
                   "YRpp veterancy differential");
        }
        for (unsigned bits = 0; bits < 32; ++bits) {
            const bool water = (bits & 1) != 0, bridge = (bits & 2) != 0, content = (bits & 4) != 0,
                       explicitEmpty = (bits & 8) != 0, bridgesLand = (bits & 16) != 0;
            bool expected = true;
            if (mask != 255) {
                if (explicitEmpty && !content && !(mask & 4))
                    expected = false;
                else if (mask & 3)
                    expected = (mask & ((water && (!bridgesLand || !bridge)) ? 2 : 1)) != 0;
                else
                    expected = mask != 0;
            }
            Verify(IsCellEligible({water, bridge, content}, static_cast<AffectedTarget>(mask), explicitEmpty,
                                  bridgesLand) == expected,
                   "YRpp cell differential");
        }
        for (unsigned kind = 0; kind < 6; ++kind)
            for (unsigned bits = 0; bits < 4; ++bits) {
                const bool strange = (bits & 1) != 0, separate = (bits & 2) != 0;
                bool expected = mask != 0;
                if (mask == 255)
                    expected = true;
                else if (mask & 124) {
                    unsigned selected = 0;
                    switch (kind) {
                    case 0:
                        selected = 4;
                        break;
                    case 1:
                        selected = 8;
                        break;
                    case 2:
                        selected = 16;
                        break;
                    case 3:
                        selected = separate ? 64 : 16;
                        break;
                    case 4:
                        selected = strange ? 16 : 32;
                        break;
                    default:
                        break;
                    }
                    if (selected)
                        expected = (mask & selected) != 0;
                }
                Verify(IsTechnoEligible({static_cast<TargetTechnoKind>(kind), strange},
                                        static_cast<AffectedTarget>(mask), separate) == expected,
                       "YRpp techno differential");
            }
    }
    static_assert(static_cast<unsigned>(AffectedTarget::All) == 255);
    for (unsigned bits = 0; bits < 32; ++bits) {
        const Telescope::HouseTargetFacts f{bool(bits & 1), bool(bits & 2), bool(bits & 4), bool(bits & 8),
                                            bool(bits & 16)};
        const unsigned basic = (bits & 2) ? 1 : (bits & 4) ? 2 : 4;
        const unsigned detail = basic != 4 ? basic : (bits & 8) ? 16 : (bits & 16) ? 8 : 4;
        for (unsigned mask = 0; mask < 256; ++mask) {
            const auto flags = static_cast<Telescope::AffectedHouse>(mask);
            const bool legacy = mask == 7 || mask == 31 || ((bits & 1) && (mask & basic));
            const bool detailed = mask == 31 || ((bits & 1) && (mask & detail));
            Verify(Telescope::EnumFunctions::CanTargetHouse(flags, f) == legacy, "Telescope legacy house");
            Verify(Telescope::EnumFunctions::CanTargetHouseDetailed(flags, f) == detailed,
                   "Telescope detailed house");
        }
    }
    static_assert(CanTargetHouse(AffectedHouse::Enemies, {false, true, false}));
    static_assert(!CanTargetHouse(AffectedHouse::Neutral, {true, true, false}));
}
