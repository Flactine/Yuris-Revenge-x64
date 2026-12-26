// SPDX-License-Identifier: GPL-3.0-or-later
// Payload bytes in EventClass enum order. Shared by the native constexpr
// table and the legacy out-of-line definition.
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	0, 9, 9, 4, 23, 24, 5, 5,
#else
	0, 5, 5, 4, 23, 24, 5, 5,
#endif
	0, 5, 5, 16, 0, 4, 12, 12,
	12, 5, 8, 0, 16, 5, 5, 4,
	4, 0, 0, 1, 7, 0, 10, 4,
	5, 2, 0, 4, 4, 104, 64, 0,
	4, 5, 10, 0, 5, 4, 12,
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	9, // TOGGLE_POWER
	104, // MODULE_INPUT (canonical provider, sender, sequence and bounded bytes)
	10, // SECONDARY_RALLY (two packed xTargetClass values)
#endif
