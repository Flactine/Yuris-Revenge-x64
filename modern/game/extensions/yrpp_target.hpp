// SPDX-License-Identifier: GPL-3.0-or-later
// Adapted from Phobos-Mix Utilities/Enum.h and EnumFunctions.cpp.
// Callers supply normalized facts; no live engine objects or runtime scans.
#pragma once
#include <cstdint>
#include <type_traits>
namespace YRpp {
enum class AffectedHouse : std::uint8_t {
    None = 0,
    Owner = 1,
    Allies = 2,
    Enemies = 4,
    Neutral = 8,
    Team = 3,
    NotAllies = 5,
    NotOwner = 6,
    All = 15
};
enum class AffectedVeterancy : std::uint8_t { None = 0, Rookie = 1, Veteran = 2, Elite = 4, All = 7 };
enum class AffectedTarget : std::uint8_t {
    None = 0,
    Land = 1,
    Water = 2,
    NoContent = 4,
    Infantry = 8,
    Unit = 16,
    Building = 32,
    Aircraft = 64,
    AllCells = 3,
    AllTechnos = 120,
    AllContents = 124,
    All = 255
};
template <class E>
    requires(std::is_same_v<E, AffectedHouse> || std::is_same_v<E, AffectedVeterancy> ||
             std::is_same_v<E, AffectedTarget>)
constexpr E operator|(E a, E b) noexcept {
    return static_cast<E>(static_cast<unsigned>(a) | static_cast<unsigned>(b));
}
template <class E> constexpr bool TargetHas(E a, E b) noexcept {
    return (static_cast<unsigned>(a) & static_cast<unsigned>(b)) != 0;
}
struct HouseTargetFacts {
    bool sameOwner{};
    bool targetNeutral{};
    bool allied{};
};
enum class TargetVeterancy : std::uint8_t { Rookie, Veteran, Elite, Other };
struct CellTargetFacts {
    bool water{};
    bool bridge{};
    bool hasTechnoContent{};
};
enum class TargetTechnoKind : std::uint8_t { Empty, Infantry, Unit, Aircraft, Building, Other };
struct TechnoTargetFacts {
    TargetTechnoKind kind{TargetTechnoKind::Empty};
    bool strangeBuilding{};
};
constexpr bool CanTargetHouse(AffectedHouse flags, HouseTargetFacts f) noexcept {
    if (flags == AffectedHouse::All)
        return true;
    if (f.sameOwner)
        return TargetHas(flags, AffectedHouse::Owner);
    if (f.targetNeutral && TargetHas(flags, AffectedHouse::Neutral))
        return true;
    return TargetHas(flags, f.allied ? AffectedHouse::Allies : AffectedHouse::Enemies);
}
constexpr bool CanTargetVeterancy(AffectedVeterancy flags, TargetVeterancy rank) noexcept {
    if (flags == AffectedVeterancy::All)
        return true;
    return TargetHas(flags, rank == TargetVeterancy::Elite     ? AffectedVeterancy::Elite
                            : rank == TargetVeterancy::Veteran ? AffectedVeterancy::Veteran
                                                               : AffectedVeterancy::Rookie);
}
constexpr bool IsCellEligible(CellTargetFacts f, AffectedTarget allowed, bool explicitEmptyCells = false,
                              bool considerBridgesLand = false) noexcept {
    if (allowed == AffectedTarget::All)
        return true;
    if (explicitEmptyCells && !f.hasTechnoContent && !TargetHas(allowed, AffectedTarget::NoContent))
        return false;
    if (TargetHas(allowed, AffectedTarget::AllCells))
        return TargetHas(allowed, (f.water && (!considerBridgesLand || !f.bridge)) ? AffectedTarget::Water
                                                                                   : AffectedTarget::Land);
    return allowed != AffectedTarget::None;
}
constexpr bool IsTechnoEligible(TechnoTargetFacts f, AffectedTarget allowed,
                                bool considerAircraftSeparately = false) noexcept {
    if (allowed == AffectedTarget::All)
        return true;
    if (TargetHas(allowed, AffectedTarget::AllContents)) {
        switch (f.kind) {
        case TargetTechnoKind::Empty:
            return TargetHas(allowed, AffectedTarget::NoContent);
        case TargetTechnoKind::Infantry:
            return TargetHas(allowed, AffectedTarget::Infantry);
        case TargetTechnoKind::Unit:
            return TargetHas(allowed, AffectedTarget::Unit);
        case TargetTechnoKind::Aircraft:
            return TargetHas(allowed,
                             considerAircraftSeparately ? AffectedTarget::Aircraft : AffectedTarget::Unit);
        case TargetTechnoKind::Building:
            return TargetHas(allowed, f.strangeBuilding ? AffectedTarget::Unit : AffectedTarget::Building);
        default:
            break;
        }
    }
    return allowed != AffectedTarget::None;
}
// Preserve EnumFunctions:: call sites without another implementation.
namespace EnumFunctions {
using YRpp::CanTargetHouse;
using YRpp::CanTargetVeterancy;
using YRpp::IsCellEligible;
using YRpp::IsTechnoEligible;
} // namespace EnumFunctions

// Telescope src/Utilities/Enum{,Functions}. Its legacy All is 7, not 15.
// Keep the type distinct so Phobos masks cannot silently change meaning.
namespace Telescope {
enum class AffectedHouse : std::uint8_t {
    None = 0,
    Owner = 1,
    Allies = 2,
    Enemies = 4,
    Neutral = 8,
    Special = 16,
    Team = 3,
    NotAllies = 5,
    NotOwner = 6,
    All = 7,
    AllDetailed = 31
};
constexpr AffectedHouse operator|(AffectedHouse a, AffectedHouse b) noexcept {
    return static_cast<AffectedHouse>(static_cast<unsigned>(a) | static_cast<unsigned>(b));
}
struct HouseTargetFacts {
    bool bothPresent{};
    bool sameOwner{};
    bool allied{};
    bool special{}; // FindSpecial or type ID Special
    bool neutral{}; // IsNeutral or type ID Neutral
};
namespace EnumFunctions {
using YRpp::IsCellEligible;
using YRpp::IsTechnoEligible;
constexpr bool CanTargetHouse(AffectedHouse mask, HouseTargetFacts facts) noexcept {
    if (mask == AffectedHouse::All || mask == AffectedHouse::AllDetailed)
        return true;
    if (!facts.bothPresent)
        return false;
    if (facts.sameOwner)
        return TargetHas(mask, AffectedHouse::Owner);
    return TargetHas(mask, facts.allied ? AffectedHouse::Allies : AffectedHouse::Enemies);
}
constexpr bool CanTargetHouseDetailed(AffectedHouse mask, HouseTargetFacts facts) noexcept {
    if (mask == AffectedHouse::AllDetailed)
        return true;
    if (!facts.bothPresent)
        return false;
    if (facts.sameOwner)
        return TargetHas(mask, AffectedHouse::Owner);
    if (facts.allied)
        return TargetHas(mask, AffectedHouse::Allies);
    if (facts.special)
        return TargetHas(mask, AffectedHouse::Special);
    return TargetHas(mask, facts.neutral ? AffectedHouse::Neutral : AffectedHouse::Enemies);
}
} // namespace EnumFunctions
} // namespace Telescope
} // namespace YRpp
