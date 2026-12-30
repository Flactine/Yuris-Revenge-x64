// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>

namespace YR::VehicleShape {
// SHP banks begin one eighth of a turn before north. Round the full engine
// heading before wrapping, so sub-Dir8 rotations survive on 16/32-way art.
constexpr int BodyFacing(int heading, int facings) noexcept
{
    if (facings < 8 || facings > 65536 || (facings & (facings - 1))) return 0;
    const auto rounded = (std::uint32_t(std::uint16_t(heading)) * unsigned(facings) + 0x8000u) >> 16;
    return int((rounded + unsigned(facings / 8)) & unsigned(facings - 1));
}
}
