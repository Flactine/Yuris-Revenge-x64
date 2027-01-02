// SPDX-License-Identifier: GPL-3.0-or-later
// Identical integer rounding for the normal resolve and the sampled frame.
// The host alone decides whether a pixel is a visible receiver.
R"(
uint WorldInk(uint base, uint ink, bool high) {
    uint a = ink >> 24u;
    if (!a) return base;
    uint3 rgb = (ink >> uint3(16, 8, 0)) & 255u;
    if (high) {
        uint3 full = (base >> uint3(16,8,0)) & 255u;
        full = (full * (255u-a) + rgb*a + 127u) / 255u;
        return (base & 0xff000000u) | (full.r<<16) | (full.g<<8) | full.b;
    }
    uint3 limits = uint3(31,63,31);
    uint3 before = (base >> uint3(11,5,0)) & limits;
    uint3 outRGB = (before * (255u-a) * 255u + rgb * limits * a + 32512u) / 65025u;
    return (base & 0xffff0000u) | (outRGB.r<<11) | (outRGB.g<<5) | outRGB.b;
}
)"
