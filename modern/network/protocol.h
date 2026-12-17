// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>

namespace NetworkProtocol {
// Bump the revision when the x64 event format or deterministic rules change.
inline constexpr std::int32_t Version = 0x64010017;

inline constexpr bool Matches_Build(std::uint32_t build)
{
    return build == static_cast<std::uint32_t>(Version);
}
}
int Channel_Version(void);
