// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

namespace YR::ECS::Country {
// Every playable country must have an unambiguous bit in the native owner masks.
inline constexpr int Slots = 32;
constexpr unsigned Bit(int id) noexcept {
    return unsigned(id) < Slots ? 1u << id : 0u;
}

// Preserve all original command bytes (low nibble 1..8). The other eight
// nibbles 9..15,0 carry the extra bank, including country 16 / taunt 8 = 0.
constexpr int Taunt(int id, int number) noexcept {
    if (!Bit(id) || number < 1 || number > 8) return -1;
    return ((id & 15) << 4) | ((number + (id >= 16 ? 8 : 0)) & 15);
}
constexpr int Voice(unsigned char code) noexcept {
    const int nibble = code & 15;
    return (code >> 4) + (nibble == 0 || nibble > 8 ? 16 : 0);
}
constexpr int Line(unsigned char code) noexcept {
    return ((int(code) + 7) & 7) + 1;
}
static_assert(Slots == 32 && Taunt(15, 8) == 0xf8 && Taunt(16, 8) == 0);
}
