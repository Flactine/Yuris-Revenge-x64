// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>

namespace YR::Display {
// Clock and simulation ownership stay with the local game loop. A ticket
// cannot be reused after another draw, window or display lifetime.
unsigned Battle_Sample_Rate() noexcept;
std::uint64_t Arm_Battle_Samples(unsigned tick) noexcept;
void Retire_Battle_Samples(std::uint64_t ticket) noexcept;
bool Battle_Samples_Ready(std::uint64_t ticket) noexcept;
bool Draw_Battle_Sample(std::uint64_t ticket, float fraction) noexcept;
} // namespace YR::Display
