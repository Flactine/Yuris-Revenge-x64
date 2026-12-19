// SPDX-License-Identifier: GPL-3.0-or-later
R"(
float3 BloomDecode(float3 c) {
    c = saturate(c);
    return lerp(c / 12.92, pow((c + 0.055) / 1.055, 2.4), step(0.04045, c));
}
float3 BloomEncode(float3 c) {
    c = saturate(c);
    return lerp(c * 12.92, 1.055 * pow(c, 1.0 / 2.4) - 0.055, step(0.0031308, c));
}
float3 BloomLimit(float3 c, float maximum) {
    float peak = max(c.r, max(c.g, c.b));
    return c * min(1.0, maximum / max(peak, 0.00001));
}
float3 BloomTone(float3 c) {
    return c / (1 + c);
}
)"
