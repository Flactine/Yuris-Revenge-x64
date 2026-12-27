// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

namespace YR::Display {

inline constexpr char SceneEffectShader[] = R"(
// Split coefficients before scaling. INI values can be signed 32-bit, including
// cancelling terms. Beyond +/- 2^24 the channel saturates even at strength 1.
int WaveChannel(int input, int add, int scale, int strength) {
    int lo = (add & 65535) * 256 + (scale & 65535) * input;
    int hi = (add >> 16) * 256 + (scale >> 16) * input + (lo >> 16);
    int delta = clamp(hi, -256, 256) * strength + (((lo & 65535) * strength) >> 16);
    return clamp(input + delta, 0, 255);
}

uint CaptureEffect(Command cmd, uint2 pos, out uint detailed) {
    uint offset = (cmd.y + pos.y) * width + cmd.x + pos.x;
    uint packed = sceneForWarp[offset];
#ifdef YR_INDEXED_888
    detailed = result888[offset];
#else
    detailed = 0u;
#endif
    if (cmd.mode == RippleMode) {
        Row area = rows[cmd.firstRow];
        uint col = pos.x - area.firstColumn;
        if (col >= area.pixelCount || pos.y >= uint(area.leadSkip)) return packed;
        uint u = abs(int(cmd.tint & 65535u) + int(col) - 256);
        uint v = abs(int(cmd.tint >> 16) + int(pos.y) - 128);
        uint index = ReadByte(cmd.shadeOffset + v * (cmd.paletteOffset & 65535u) + u);
        uint delta = index == 4u ? 2u : index == 15u ? 4u : index == 34u ? 6u :
                     index == 61u ? 8u : index == 96u ? 10u : 0u;
        if (!delta || pos.y + delta >= uint(cmd.height)) return packed;
        // Destination is clip-relative, the depth ring starts at logical X zero.
        if ((sceneForWarp[offset - area.firstColumn] >> 16) <= ((uint(cmd.baseZ) - pos.y) & 65535u))
            return packed;
#ifdef YR_INDEXED_888
        detailed = result888[offset + delta * width];
#endif
        return (packed & 0xffff0000u) | (sceneForWarp[offset + delta * width] & 65535u);
    }
    Row span = rows[cmd.firstRow + pos.y];
    if (pos.x - span.firstColumn >= span.pixelCount ||
        (packed >> 16) <= ((uint(cmd.baseZ) - pos.y) & 65535u)) return packed;

    uint data = cmd.shadeOffset;
    int4 originStep = asint(spriteBytes.Load4(data));
    int strength = asint(spriteBytes.Load(data + 40u));
    int distance = 0;
    if (strength < 0) {
        int2 d = abs(int2(pos) - originStep.xy);
        if (any(d >= 300)) return packed;
        float squared = asfloat(asuint(float(d.x * d.x + d.y * d.y)) & ~1023u);
        uint radius = uint(sqrt(squared));
        // Correct possible +/-1 ulp around perfect squares on different drivers.
        if (float(radius * radius) > squared) --radius;
        if (float((radius + 1u) * (radius + 1u)) <= squared) ++radius;
        uint sampleBits = spriteBytes.Load(data + 44u + (radius >> 1u) * 4u);
        int wave = asint(sampleBits << ((1u - (radius & 1u)) * 16u)) >> 16;
        int amplitude = min(abs(wave), cmd.tint == 3u ? 9 : 12);
        strength = 110 + amplitude * 8;
        distance = int(amplitude >= 2) + int(amplitude >= 7) + int(amplitude >= 10);
    }
    int2 src = int2(pos) + originStep.zw * distance;
    if (cmd.paletteOffset != 0 && src.x >= cmd.width) { src.x -= cmd.width; ++src.y; }
    if (cmd.paletteOffset != 0 && src.x < 0) { src.x += cmd.width; --src.y; }
    src = clamp(src, int2(0,0), int2(cmd.width,cmd.height) - 1);
    uint source = (cmd.y + src.y) * width + cmd.x + src.x;
    uint pixel = sceneForWarp[source];
    int3 add = asint(spriteBytes.Load3(data + 16u));
    int3 scale = asint(spriteBytes.Load3(data + 28u));
#ifdef YR_INDEXED_888
    int3 hi = int3(UnpackBGRA8(result888[source]).rgb);
    detailed = OpaqueBGRA8(uint3(WaveChannel(hi.x, add.x, scale.x, strength),
        WaveChannel(hi.y, add.y, scale.y, strength), WaveChannel(hi.z, add.z, scale.z, strength)));
#endif
    int red = WaveChannel(int((pixel >> 8) & 248u), add.x, scale.x, strength);
    int green = WaveChannel(int((pixel >> 3) & 252u), add.y, scale.y, strength);
    int blue = WaveChannel(int((pixel << 3) & 248u), add.z, scale.z, strength);
    return (packed & 0xffff0000u) | ((red >> 3) << 11) | ((green >> 2) << 5) | (blue >> 3);
}
)";

} // namespace YR::Display
