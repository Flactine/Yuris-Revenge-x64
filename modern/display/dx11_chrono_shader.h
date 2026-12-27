// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

namespace YR::Display {

inline constexpr char ChronoShader[] = R"(
StructuredBuffer<uint> chronoSource : register(t15);
StructuredBuffer<float> chronoSine : register(t16);
#ifdef YR_INDEXED_888
StructuredBuffer<uint> chronoSource888 : register(t19);
#define Chrono Chrono888
#endif

// Match the individual binary32 operations in FUN_0053C0A0. Under _RC_CHOP
// a nearest result that overshot in magnitude moves one ULP toward zero.
// Dekker's split keeps the low product on feature-level 11 hardware
// without requiring optional double instructions. All operands are normal
// binary32 in this transform (zero included).
float ChronoProductError(float a, float b, float product) {
    precise float ta = a * 4097.0f;
    precise float tb = b * 4097.0f;
    precise float ah = ta - (ta - a);
    precise float bh = tb - (tb - b);
    precise float al = a - ah;
    precise float bl = b - bh;
    precise float error = (((product - ah * bh) - al * bh) - ah * bl) - al * bl;
    return error;
}

float ChronoMul(float a, float b, bool chop) {
    precise float product = a * b;
    if (!chop) return product;
    float error = ChronoProductError(a, b, product);
    bool overshot = (product > 0.0f && error > 0.0f) || (product < 0.0f && error < 0.0f);
    return asfloat(asuint(product) - uint(overshot));
}

float ChronoAdd(float a, float b, bool chop) {
    precise float sum = a + b;
    if (!chop) return sum;
    // TwoSum retains the residual even at sin_tab[4096], where adding
    // the tiny sine term to a large coordinate can round away in double.
    // Avoid ordering the signed operands (invalid swapc on older FXC).
    precise float part = sum - a;
    precise float error = ((sum - part) - a) + (part - b);
    bool overshot = (sum > 0.0f && error > 0.0f) || (sum < 0.0f && error < 0.0f);
    return asfloat(asuint(sum) - uint(overshot));
}

float ChronoRatio(float n, float d, bool chop) {
    if (n == 0.0f) return 0.0f;
    // Refine the hardware quotient, then test the signed residual against
    // half the spacing to its neighbor. The spacing is an exact power of two.
    precise float estimate = n / d;
    precise float approx = estimate * d;
    precise float correction = (n - approx) + ChronoProductError(estimate, d, approx);
    precise float candidate = estimate + correction / d;
    precise float product = candidate * d;
    precise float residue = (n - product) + ChronoProductError(candidate, d, product);
    uint bits = asuint(candidate);
    if (chop) return asfloat(bits - uint(residue < 0.0f));
    uint neighbor = residue < 0.0f ? bits - 1u : bits + 1u;
    precise float step = abs(candidate - asfloat(neighbor)) * d;
    precise float twice = abs(residue) * 2.0f;
    bool adjust = twice > step || (twice == step && (bits & 1u) != 0u);
    return asfloat(adjust ? neighbor : bits);
}

float ChronoSquared(float2 v, bool chop) {
    return ChronoAdd(ChronoMul(v.x, v.x, chop), ChronoMul(v.y, v.y, chop), chop);
}

uint2 ChronoSample(uint2 pos, int2 size, float factor, bool chop) {
    if (factor == 0.0f) return pos;
    float2 center = float2(size >> 1);
    float2 p = float2(pos) - center;
    // At these dimensions both squares and their sum are exact integers.
    bool correctSquares = chop && (size.x > 4096 || size.y > 4096);
    float ratio = ChronoRatio(ChronoSquared(p, correctSquares), ChronoSquared(center, correctSquares), chop);
    float falloff = ChronoMul(ChronoAdd(1.0f, -ratio, chop), 5.0f, chop);
    float angle = ChronoMul(ChronoMul(factor, falloff, chop), falloff, chop);

    // fastmath::sinf/cosf use binary32(8192 / M_PI), truncate and then
    // round odd half-steps up, except at the last entry of each period.
    float scaled = ChronoMul(angle, asfloat(0x4522f983u), chop);
    uint tick = scaled < 2147483648.0f ? uint(scaled) : 0u;
    uint index = min(((tick >> 1u) & 8191u) + (tick & 1u), 8191u);
    float s = chronoSine[index];
    float c = chronoSine[index + 2048u];
    float sx = ChronoAdd(ChronoMul(c, p.x, chop), ChronoMul(s, p.y, chop), chop);
    float sy = ChronoAdd(ChronoMul(c, p.y, chop), -ChronoMul(s, p.x, chop), chop);
    int2 samplePos = int2(ChronoAdd(sx, center.x, chop), ChronoAdd(sy, center.y, chop));
    return uint2(clamp(samplePos, int2(0, 0), size - 1));
}

[numthreads(8, 8, 1)]
void Chrono(uint3 thread : SV_DispatchThreadID) {
    Command cmd = commands[commandBegin];
    int2 size = int2(cmd.width, cmd.height);
    if (any(thread.xy >= uint2(size))) return;
    uint2 src = ChronoSample(thread.xy, size, asfloat(cmd.shadeOffset), (cmd.paletteOffset & 1u) != 0u);
    uint pixel = chronoSource[src.y * uint(cmd.width) + src.x];
    uint3 limit = uint3(31u, 63u, 31u);
    uint3 rgb = (pixel >> uint3(11u, 5u, 0u)) & limit;
    rgb += ((limit - rgb) * cmd.tint) >> 8u;
    uint offset = (uint(cmd.y) + thread.y) * width + uint(cmd.x) + thread.x;
    colorDepth[offset] = (colorDepth[offset] & 0xffff0000u) | (rgb.x << 11u) | (rgb.y << 5u) | rgb.z;
#ifdef YR_INDEXED_888
    // Both outputs use the identical rounded source coordinate. Never
    // feed a previous rotation or the just-whitened 565 word back in.
    result888[offset] = MixScene8(chronoSource888[src.y * uint(cmd.width) + src.x], 0xffffffffu, cmd.tint);
#endif
    BlockBloom(offset, 0);
}
)";

} // namespace YR::Display
