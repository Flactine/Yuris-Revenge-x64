// SPDX-License-Identifier: GPL-3.0-or-later
R"(
struct Command { uint4 rect; uint4 source; };
cbuffer DispatchSize : register(b0) { uint jobCount; uint3 padding; };
StructuredBuffer<uint4> jobs : register(t0);
StructuredBuffer<uint2> links : register(t1);
StructuredBuffer<Command> commands : register(t2);
Buffer<uint> pixels : register(t3);
RWTexture2D<uint> mask : register(u0);

[numthreads(16, 16, 1)]
void Main(uint3 group : SV_GroupID, uint3 thread : SV_GroupThreadID) {
    uint id = group.x + 1024 * group.y;
    if (id >= jobCount) return;

    uint4 job = jobs[id];
    uint2 position = job.xy + thread.xy;
    uint alpha = 0;
    bool changed = false;
    for (uint link = job.z; link != 0xffffffffu; link = links[link].y) {
        Command cmd = commands[links[link].x];
        uint2 local = position - cmd.rect.xy;
        if (any(local >= cmd.rect.zw)) continue;
        if (cmd.source.w == 2u) {
            alpha = cmd.source.z;
        } else {
            uint pixel = pixels[cmd.source.x + local.x + local.y * cmd.source.y];
            if (cmd.source.w == 0u || cmd.source.w == 3u) {
                if (cmd.source.w == 0u && pixel == 0xfeu) continue;
                alpha = pixel;
            } else if (cmd.source.w == 1u) {
                if (pixel > 127u) continue;
                if (!changed) alpha = mask[position];
                alpha = (uint)max((int)(alpha + pixel) - 127, 0);
            } else {
                if (cmd.source.w == 5u) {
                    uint x = cmd.source.z % 60u + local.x;
                    uint y = cmd.source.z / 60u + local.y;
                    uint radius = 2u * min(y, 30u - y);
                    if (x < 30u - radius || x >= 30u + radius) continue;
                }
                if (!changed) alpha = mask[position];
                alpha = min(255u, pixel * alpha / 127u);
            }
        }
        changed = true;
    }
    if (changed) mask[position] = alpha;
}
)"
