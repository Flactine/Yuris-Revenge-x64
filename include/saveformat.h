// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

namespace SaveFormat {
// Native object images are specific to this x64 layout, not portable saves.
// Scheduled lists store their remaining delays. Campaigns now include game options.
// Radar saves the recall ring and growth queues store only live indices.
inline constexpr int Version = 5;
inline constexpr unsigned int Layout = 0x64000024;
inline constexpr bool Accepts(int version, unsigned int layout)
{
	return version == Version && layout == Layout;
}
}
