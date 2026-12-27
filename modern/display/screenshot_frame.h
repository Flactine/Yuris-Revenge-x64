// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstddef>
#include <functional>
namespace YR::Display {
// Borrowed, top-down BGRA8. Only valid during the synchronous callback.
struct ScreenshotFrame {
    const void* pixels;
    unsigned width, height;
    std::size_t pitch;
};
using ScreenshotConsumer = std::function<bool(const ScreenshotFrame&)>;
} // namespace YR::Display
