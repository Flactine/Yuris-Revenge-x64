// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "display/pixel_color.h"
#include <cstddef>
class Surface;
template <class T> class TRect;
namespace AresUI {
// Only an owner identity proof, never permission to upload unchecked pixels.
bool HasPictureColors(const Surface& owner);
struct PictureColorsView {
    const YR::Display::BGRA8* pixels{};
    unsigned stride{}; // BGRA8 entries, including columns outside the clip
};
// current is already locked at source.Top_Left(), with pitch in bytes. The
// caller must append these verified rows before releasing the source. The
// original 565 rows always determine transparency, even for a valid view.
PictureColorsView BorrowPictureColors(const Surface& owner, const TRect<int>& source, const void* current,
                                      std::size_t pitchBytes);
} // namespace AresUI
