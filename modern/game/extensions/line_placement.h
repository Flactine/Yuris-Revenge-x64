// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <limits>
namespace GameExtensions::Lines {
// PLACE.ID is a signed int; -1 remains the native sentinel.
inline int EncodePlacement(int objectId) {
    return objectId >= 0 && objectId <= (std::numeric_limits<int>::max)() - 2 ? -objectId - 2 : -1;
}
inline int DecodePlacement(int id) { return id <= -2 ? -(id + 2) : -1; }
}
