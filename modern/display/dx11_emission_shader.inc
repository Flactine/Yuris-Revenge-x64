// SPDX-License-Identifier: GPL-3.0-or-later
R"(
// Two DWORDs per pixel, half floats in RGBA order. Structured UAVs allow
// both reads and writes on FL11_0 without optional typed UAV loads.
// Keep all shading in float32 and saturate additive lights before storage.
uint2 PackEmission(float4 value) {
    uint4 h = f32tof16(clamp(value, 0, 65504));
    return h.xz | (h.yw << 16u);
}
float4 UnpackEmission(uint2 value) {
    return f16tof32(uint4(value.x, value.x >> 16u, value.y, value.y >> 16u));
}
)"
