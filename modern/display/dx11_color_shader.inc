// SPDX-License-Identifier: GPL-3.0-or-later
R"(
// Inputs may contain Z or another palette entry in the upper half.
uint3 Channels565(uint word) {
    return uint3((word >> 11) & 31u, (word >> 5) & 63u, word & 31u);
}
uint3 DisplayChannels565(uint3 channels) {
    return (channels << uint3(3, 2, 3)) | (channels >> uint3(2, 4, 2));
}
float3 Display565(uint3 channels) {
    return float3(DisplayChannels565(channels)) / 255.0f;
}
float3 Unpack565(uint word) {
    return Display565(Channels565(word));
}
// DSurface expands with zero fill for lighting and CPU replay.
int3 ExpandLine565(uint pixel) {
    return int3(Channels565(pixel) << uint3(3, 2, 3));
}
uint PackLine565(int3 rgb) {
    return uint(((rgb.r >> 3) << 11) | ((rgb.g >> 2) << 5) | (rgb.b >> 3)) & 65535u;
}
// Straight alpha, little-endian BGRA bytes, returned in shader RGBA order.
uint4 UnpackBGRA8(uint pixel) {
    return (pixel >> uint4(16, 8, 0, 24)) & 255u;
}
uint OpaqueBGRA8(uint3 value) {
    return 0xff000000u | (value.r << 16) | (value.g << 8) | value.b;
}
uint Promote565(uint pixel) {
    return OpaqueBGRA8(DisplayChannels565(Channels565(pixel)));
}
// Same display-space weights and single rounding as MixScene8.
uint MixScene8(uint foreground, uint background, uint backgroundWeight) {
    uint w = min(backgroundWeight, 256u);
    uint3 a = UnpackBGRA8(foreground).rgb;
    uint3 b = UnpackBGRA8(background).rgb;
    return OpaqueBGRA8((a * (256u - w) + b * w + 128u) >> 8u);
}
)"
