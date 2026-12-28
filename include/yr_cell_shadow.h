// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).
#pragma once

// Bit 7 is north. Bit 0 starts at the north-east neighbour, clockwise.
// Shared with Tactical::Cell_Shadow, including the two sentinel frames.
namespace CellShadow {
static const signed char Frames[256] = {
	-1,33, 2, 2,34,37, 2, 2,
	 4,26, 6, 6, 4,26, 6, 6,
	35,45,17,17,38,41,17,17,
	 4,26, 6, 6, 4,26, 6, 6,
	 8,21,10,10,27,31,10,10,
	12,23,14,14,12,23,14,14,
	 8,21,10,10,27,31,10,10,
	12,23,14,14,12,23,14,14,

	32,36,25,25,44,40,25,25,
	19,30,20,20,19,30,20,20,
	39,43,29,29,42,46,29,29,
	19,30,20,20,19,30,20,20,
	 8,21,10,10,27,31,10,10,
	12,23,14,14,12,23,14,14,
	 8,21,10,10,27,31,10,10,
	12,23,14,14,12,23,14,14,

	 1, 1, 3, 3,16,16, 3, 3,
	 5, 5, 7, 7, 5, 5, 7, 7,
	24,24,18,18,28,28,18,18,
	 5, 5, 7, 7, 5, 5, 7, 7,
	 9, 9,11,11,22,22,11,11,
	13,13,-2,-2,13,13,-2,-2,
	 9, 9,11,11,22,22,11,11,
	13,13,-2,-2,13,13,-2,-2,

	 1, 1, 3, 3,16,16, 3, 3,
	 5, 5, 7, 7, 5, 5, 7, 7,
	24,24,18,18,28,28,18,18,
	 5, 5, 7, 7, 5, 5, 7, 7,
	 9, 9,11,11,22,22,11,11,
	13,13,-2,-2,13,13,-2,-2,
	 9, 9,11,11,22,22,11,11,
	13,13,-2,-2,13,13,-2,-2
};
}
