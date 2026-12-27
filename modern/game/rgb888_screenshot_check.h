// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ares_screenshot.h"

template <class Verify> static void CheckScreenshotColors(Verify check)
{
    using namespace AresScreenshot;
    // Production source selection and native BGRA channel/pitch handling.
    {
        Image shot;
        const unsigned colors[2][4] = {{0xff102808u, 0xff112909u, 0xff000000u, 0xdeadbeefu},
                                       {0xff123456u, 0xffabcdefu, 0xff010203u, 0xcafebabeu}};
        int preferredCalls = 0, fallbackCalls = 0;
        const auto high = [&](Image& output) {
            ++preferredCalls;
            return CopyBGRA(output, colors, 3, 2, sizeof(colors[0]));
        };
        const auto legacy = [&](Image& output) {
            ++fallbackCalls;
            const unsigned short pixel = 0x1234;
            return output.Prepare(1, 1, 2, 0xf800, 0x7e0, 0x1f) && output.Copy(&pixel, 2);
        };
        check(CapturePreferred(shot, high, legacy) && preferredCalls == 1 && !fallbackCalls &&
                  shot.header.info.biBitCount == 32 && shot.header.info.biWidth == 3 &&
                  shot.header.info.biHeight == -2 && shot.header.info.biSizeImage == 24 &&
                  !std::memcmp(shot.pixels.get(), colors[0], 12) &&
                  !std::memcmp(shot.pixels.get() + 12, colors[1], 12),
              "preferred BGRA screenshot preserves low bits, channel order and padded source rows");
        check(CapturePreferred(
                  shot,
                  [&](Image& output) {
                      high(output);
                      return false;
                  },
                  legacy) &&
                  fallbackCalls == 1 && shot.header.info.biBitCount == 16 &&
                  *reinterpret_cast<const unsigned short*>(shot.pixels.get()) == 0x1234,
              "failed readback discards partial BGRA and captures original RGB565");
        check(CapturePreferred(
                  shot, [](Image&) { return true; }, legacy) &&
                  fallbackCalls == 2 && shot.header.info.biBitCount == 16,
              "empty preferred output cannot reuse a prior screenshot");
        check(!CapturePreferred(
                  shot, [](Image&) { return false; }, [](Image&) { return false; }) &&
                  !shot.pixels,
              "double capture failure leaves no stale pixels");
        check(!CopyBGRA(shot, colors, 3, 2, 11) && !CopyBGRA(shot, nullptr, 3, 2, 16) &&
                  !CopyBGRA(shot, colors, unsigned(INT_MAX) + 1u, 2, 16),
              "invalid BGRA source bounds are rejected");
    }
}
