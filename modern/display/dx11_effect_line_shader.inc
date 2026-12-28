// SPDX-License-Identifier: GPL-3.0-or-later
#include "dx11_color_shader.inc"
R"(
static const uint DepthGlowLineMode = 0x302u;
static const uint DepthShadedLineMode = 0x303u;
static const uint TrailLineMode = 0x305u;
static const uint LaserMode = 0x308u;
static const uint RgbMultiplyingLineMode = 0x306u;

// Match Replay_Depth_Line. Measure perpendicular distance in sixteenths of
// a pixel, so turning the weapon does not change its apparent thickness.
void DrawLaser(Command c, uint row, uint firstX, uint end, uint scanline) {
    const Row s = rows[c.firstRow];
    const int radius = int(c.shadeOffset)*16, rim = 2 + min(7, int(c.shadeOffset)/3);
    // Coverage approximates (1-u)*exp(-u), with u the normalized
    // perpendicular distance. Q8 polynomial, one reciprocal per strip row.
    // Fade alpha, not RGB: even a black beam fades into the background.
    const int extent = radius + (s.depthOffset ? (rim-1)*16 : 0);
    const int inverse = (16777216 + extent/2)/extent;
    const int3 inner = int3(c.tint >> 16, (c.tint >> 8) & 255u, c.tint & 255u);
    const int3 outer = int3(s.depthOffset >> 16, (s.depthOffset >> 8) & 255u, s.depthOffset & 255u);
    const int py = int(row) - asint(s.rleSize);
    for (uint col = max(firstX, uint(c.x)); col < end; ++col) {
        const int px = int(col) - c.x - asint(s.rleOffset);
        const int along = (px*s.baseZ + py*s.leadSkip + 256) >> 9;
        const int cap = clamp((16 + min(along, int(s.firstColumn) - along))*16, 0, 256);
        if (!cap) continue;
        const int d = (abs(px*s.leadSkip - py*s.baseZ) + 256) >> 9;
        if (d >= extent) continue;
        const int q = max(0, 256 - ((d*inverse + 32768) >> 16));
        const int curve = 96 + ((q*(80 + ((q*80 + 128) >> 8)) + 128) >> 8);
        const int coverage = radius == 16 ? q : (q*curve + 128) >> 8;
        const int core = !s.depthOffset ? coverage : radius == 16 ? max(0, (16-d)*16)
            : (coverage*clamp(2*q-128, 0, 256) + 128) >> 8;
        if (!coverage) continue;
        const uint offset = scanline + col;
        const uint packed = colorDepth[offset];
        const int len = int(s.firstColumn);
        const int t = (clamp(along, 0, len)*1024 + len/2)/len;
        const uint z = uint(c.baseZ - int(row) + asint(s.pixelCount)*t/1024) & 65535u;
        if (z >= (packed >> 16)) continue;
        const int opacity = (int(c.paletteOffset)*min(127, int(SceneAlpha(offset)))*cap + 16256)/32512;
        const int weight = (coverage*opacity + 128) >> 8;
        if (!weight) continue;
        const int k = (core*opacity + 128) >> 8;
        const int3 ink = inner*k + outer*(weight-k);
        const int3 rgb = (ExpandLine565(packed)*(256-weight) + ink + 128) >> 8;
        BlockReceiver(offset);
        colorDepth[offset] = (packed & 0xffff0000u) | PackLine565(rgb);
#ifdef YR_INDEXED_888
        const int3 detailed = int3(UnpackBGRA8(result888[offset]).rgb);
        result888[offset] = OpaqueBGRA8(uint3(clamp((detailed*(256-weight) + ink + 128) >> 8, 0, 255)));
#endif
        if (nativePlanes & 16u) waterPlane[offset] = 0;
        if (nativePlanes & 8u) {
            const float alpha = float(weight)/256.0;
            uint glow = 0u;
#ifdef YR_INDEXED_888
            glow = OpaqueBGRA8(uint3(clamp((ink+weight/2)/weight,0,255)));
#endif
            Emission(offset, PackLine565(ink/weight), c.emission*alpha, 1.0-alpha, false, glow);
        }
    }
}

// First strict Bresenham step at this coordinate. Delta zero spans every step.
uint FirstLineStep(uint level, uint delta, uint d, uint bias) {
    if (!level) return 0u;
    if (!delta || level > delta) return d;
    return (level * d - bias + delta - 1u) / delta;
}

void DrawDepthLine(Command c, uint row, uint firstX, uint end, uint scanline) {
    const Row slope = rows[c.firstRow];
    const uint first = c.shadeOffset & 65535u, past = c.shadeOffset >> 16;
    const uint d = uint(slope.leadSkip), bias = (d - 1u) >> 1u;
    const uint dx = slope.firstColumn, dy = slope.pixelCount;
    const uint x0 = (first * dx + bias) / d;
    const bool up = c.paletteOffset != 0u;
    const uint y = (first * dy + bias) / d + (up ? uint(c.height) - 1u - row : row);
    const uint left = x0 + max(uint(c.x), firstX) - uint(c.x);
    const uint right = x0 + end - uint(c.x);
    const uint begin = max(first, max(FirstLineStep(left, dx, d, bias), FirstLineStep(y, dy, d, bias)));
    const uint limit = min(past, min(FirstLineStep(right, dx, d, bias), FirstLineStep(y + 1u, dy, d, bias)));
    // The thread owning this span processes repeated Z-major hits in order.
    for (uint i = begin; i < limit; ++i) {
        const uint offset = scanline + uint(c.x) + (i * dx + bias) / d - x0;
        const uint packed = colorDepth[offset];
        const uint dz = (i * uint(abs(slope.baseZ)) + bias) / d;
        const uint z = (uint(c.baseZ) + (up ? y : -y) + (slope.baseZ < 0 ? -dz : dz)) & 65535u;
        if (z >= (packed >> 16)) continue;
        uint color;
#ifdef YR_INDEXED_888
        int3 detailed = int3(UnpackBGRA8(result888[offset]).rgb);
#endif
        if (c.mode == DepthGlowLineMode) {
            const int3 rgb = ExpandLine565(packed);
            color = PackLine565(min(255, rgb + ((asint(c.tint) * rgb) >> 8)));
#ifdef YR_INDEXED_888
            detailed += (asint(c.tint) * detailed + 128) >> 8;
#endif
        } else if (c.mode == RgbMultiplyingLineMode) {
            const int alpha = int(SceneAlpha(scanline + uint(c.x) - x0));
            const int3 ink = int3(c.tint >> 16, c.tint & 65535u, slope.depthOffset);
            const int3 rgb = ExpandLine565(packed) + ((ink * alpha) >> 7);
            const int3 full = int3(rgb >= 255);
            const int3 excess = max(rgb - 255, 0);
            const int spill = (excess.r + excess.g + excess.b) >> int(full.r + full.g + full.b == 1);
            color = PackLine565(min(255, rgb + spill));
#ifdef YR_INDEXED_888
            // Preserve the authored spill between channels, with one rounding
            // for the RGB addition instead of quantizing the receiver to 565.
            detailed += (ink * alpha + 64) >> 7;
            const int3 highFull = int3(detailed >= 255);
            const int3 highExcess = max(detailed - 255, 0);
            const int highSpill = (highExcess.r + highExcess.g + highExcess.b) >>
                int(highFull.r + highFull.g + highFull.b == 1);
            detailed += highSpill;
#endif
        } else {
            const int v = int(SceneAlpha(offset));
            if (!v) continue;
            if (c.mode == TrailLineMode) {
                const int fade = int(slope.depthOffset);
                const int3 ink = int3((c.tint >> 16) & 255u, (c.tint >> 8) & 255u, c.tint & 255u);
                // Truncate both terms separately, then apply shroud brightness.
                const int3 rgb = ((ExpandLine565(packed) * (256 - fade)) >> 8) + ((ink * fade) >> 8);
                color = PackLine565((rgb * v) >> 7);
#ifdef YR_INDEXED_888
                // Combine both blend terms and shroud brightness before the
                // sole rounding; the legacy branch above stays unchanged.
                detailed = ((detailed*(256-fade) + ink*fade)*v + 16384) >> 15;
#endif
            } else {
                color = v == 127 ? c.tint : PackLine565((ExpandLine565(c.tint) * v) >> 7);
#ifdef YR_INDEXED_888
                // This command has only a packed ink. Beam lighting uses
                // zero-filled channels, not display high-bit replication.
                detailed = ExpandLine565(c.tint);
                if (v != 127) detailed = (detailed*v + 64) >> 7;
#endif
            }
        }
        BlockReceiver(offset);
        colorDepth[offset] = (c.depthWrite ? z << 16 : packed & 0xffff0000u) | color;
#ifdef YR_INDEXED_888
        result888[offset] = OpaqueBGRA8(uint3(clamp(detailed, 0, 255)));
#endif
        if (nativePlanes & 16u) waterPlane[offset] = 0;
        if (c.mode == RgbMultiplyingLineMode) {
            [branch] if ((nativePlanes & 8u) && c.emission > 0) {
                float3 ink = float3(c.tint >> 16, c.tint & 65535u, slope.depthOffset) / 255.0;
                float alpha = saturate(SceneAlpha(offset) / 127.0);
                float4 prior = UnpackEmission(emissionPlane[offset]);
                prior.rgb += BloomLimit(BloomDecode(ink) * alpha * c.emission, bloomMaximum);
                emissionPlane[offset] = PackEmission(prior);
            }
        } else {
            uint glow = 0u;
#ifdef YR_INDEXED_888
            glow = OpaqueBGRA8(uint3(clamp(detailed,0,255)));
#endif
            Emission(offset, color, c.emission * saturate(SceneAlpha(offset) / 127.0), 0, false, glow);
        }
    }
}
int AntialiasGradient(int k) {
    const int t = k - 128;
    return 128 + ((t * t * t) >> 14);
}

uint AntialiasColor(uint before, Command c, int cov, uint weight) {
    // Truncate double(weight)*float(intensity) exactly without shader doubles.
    // The 24-bit mantissa times 256 fits in uint, smaller exponents yield zero.
    const uint exponent = c.shadeOffset >> 23;
    const uint mantissa = (c.shadeOffset & 0x7fffffu) | 0x800000u;
    const int k = exponent < 119u ? 0 : int((weight * mantissa) >> (150u - exponent));
    const int3 ink = int3((c.tint >> 16) & 255u, (c.tint >> 8) & 255u, c.tint & 255u);
    const int3 back = ExpandLine565(before);
    const int3 result = min(255, (cov * (ink * AntialiasGradient(k) + back * AntialiasGradient(256 - k))) >> 15);
    return PackLine565((c.paletteOffset & uint3(8, 4, 2)) != 0u ? result : back);
}

#ifdef YR_INDEXED_888
uint AntialiasColor888(uint before, Command c, int cov, uint weight) {
    // Keep the legacy intensity/coverage curve and enabled channels; only
    // the receiver and the final rounding retain full channel precision.
    const uint exponent = c.shadeOffset >> 23;
    const uint mantissa = (c.shadeOffset & 0x7fffffu) | 0x800000u;
    const int k = exponent < 119u ? 0 : int((weight * mantissa) >> (150u - exponent));
    const int3 ink = int3((c.tint >> 16) & 255u, (c.tint >> 8) & 255u, c.tint & 255u);
    const int3 back = int3(UnpackBGRA8(before).rgb);
    const int3 result = clamp((cov * (ink * AntialiasGradient(k) +
        back * AntialiasGradient(256 - k)) + 16384) >> 15, 0, 255);
    return OpaqueBGRA8(uint3((c.paletteOffset & uint3(8,4,2)) != 0u ? result : back));
}
#endif

// No raster thread may read its neighbor while the neighbor is drawing.
// This ordered pass assigns each disjoint pair to one lane. In the legacy
// shallow Z-major case color advances twice while Z advances once, so one
// lane preserves the overlapping packed color/Z sequence for that line.
[numthreads(64, 1, 1)]
#ifdef YR_INDEXED_888
void RasterAntialias888(uint3 thread : SV_DispatchThreadID) {
#else
void RasterAntialias(uint3 thread : SV_DispatchThreadID) {
#endif
    const Command c = commands[commandBegin];
    const Row s = rows[c.firstRow];
    const uint d = uint(s.leadSkip), dz = uint(abs(s.baseZ));
    const bool steep = s.firstColumn <= s.pixelCount, up = (c.paletteOffset & 1u) != 0u;
    const bool doubled = !steep && dz > d;
    if (thread.x >= d || (doubled && thread.x != 0u)) return;
    const uint grad = (min(s.firstColumn, s.pixelCount) << 8) / d;
    const uint past = doubled ? (d + 1u) / 2u : thread.x + 1u;
    for (uint i = thread.x; i < past; ++i) {
        const uint t = i * grad, minor = t ? (t - 1u) >> 8 : 0u;
        const uint x = steep ? minor : i, y = steep ? i : minor;
        const uint row = up ? uint(c.height) - 1u - y : y;
        const uint origin = (uint(c.y) + row) * width + uint(c.x);
        const uint offset = origin + x;
        const uint delta = (i * min(dz, d) + ((d - 1u) >> 1)) / d;
        const uint z = (uint(c.baseZ) + (up ? y : -y) + (s.baseZ < 0 ? -delta : delta)) & 65535u;
        if (z >= (colorDepth[offset] >> 16)) continue;
        const int cov = int(SceneAlpha(offset - s.depthOffset));
        if (!cov) continue;
        const uint primary = doubled ? origin + 2u * i : offset;
        const uint neighbor = primary + (steep ? 1u : up ? -width : width);
        const uint a = colorDepth[primary], b = colorDepth[neighbor];
        const uint w = t - (minor << 8);
        const uint ca = AntialiasColor(steep ? a : b, c, cov, 256u - w);
        const uint cb = AntialiasColor(steep ? b : a, c, cov, w);
#ifdef YR_INDEXED_888
        // Snapshot both colors before either write. Shallow lines intentionally
        // exchange the receiver samples; the Z-major lane stays serial.
        const uint a888 = result888[primary], b888 = result888[neighbor];
        const uint ca888 = AntialiasColor888(steep ? a888 : b888, c, cov, 256u - w);
        const uint cb888 = AntialiasColor888(steep ? b888 : a888, c, cov, w);
#endif
        const bool write = c.depthWrite != 0u;
        BlockReceiver(primary);
        BlockReceiver(neighbor);
        colorDepth[primary] = ((write && primary == offset) ? z << 16 : a & 0xffff0000u) | ca;
        colorDepth[neighbor] = (b & 0xffff0000u) | cb;
#ifdef YR_INDEXED_888
        result888[primary] = ca888;
        result888[neighbor] = cb888;
#endif
        if (nativePlanes & 16u) {
            waterPlane[primary] = 0;
            waterPlane[neighbor] = 0;
        }
        uint glowA = 0u, glowB = 0u;
#ifdef YR_INDEXED_888
        if (c.emission > 0 && (nativePlanes & 8u)) {
            glowA = AntialiasColor888(0, c, cov, 256u-w);
            glowB = AntialiasColor888(0, c, cov, w);
        }
#endif
        Emission(primary, AntialiasColor(0, c, cov, 256u-w), c.emission, w / 256.0, false, glowA);
        Emission(neighbor, AntialiasColor(0, c, cov, w), c.emission, (256u-w) / 256.0, false, glowB);
        if (write && primary != offset) colorDepth[offset] = (z << 16) | (colorDepth[offset] & 65535u);
    }
}
)"
