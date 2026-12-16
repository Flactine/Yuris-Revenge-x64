// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

namespace SaveFormat {
// Native object images are specific to this x64 layout, not portable saves.
inline constexpr int Version = 2;
inline constexpr unsigned int Layout = 0x64000020;
inline constexpr bool Accepts(int version, unsigned int layout)
{
	return version == Version && layout == Layout;
}
}
