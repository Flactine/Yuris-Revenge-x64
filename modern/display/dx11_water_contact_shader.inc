// SPDX-License-Identifier: GPL-3.0-or-later
R"(
struct WaterContact {
    uint4 bounds;
    uint first, end;
};
StructuredBuffer<WaterContact> waterContacts : register(t21);
groupshared uint lowerHull[512];
groupshared uint chest;
groupshared int shoulder;

bool ContactPixel(uint tag, WaterContact actor) {
    uint id = (tag & 0x07ffffffu) >> 2u;
    return (tag & 0xf0000000u) == 0x10000000u && id >= actor.first && id < actor.end;
}

// One group owns one object. Its visible body, turret and other attachments
// may occupy multiple commands, with shadows and other passes between them.
// No group ever replaces another object's tags.
[numthreads(64, 1, 1)]
void ProjectWaterContacts(uint3 group : SV_GroupID, uint lane : SV_GroupIndex) {
    WaterContact actor = waterContacts[commandBegin + group.x];
    uint4 box = actor.bounds;
    uint span = box.z - box.x;
    uint profile = commands[actor.first].tint;
    bool wet = (profile & 0x20000000u) != 0u;
    bool stroke = (profile & 0x10000000u) != 0u;
    // HumanShape order is N, NW, W, SW, S, SE, E, NE. Compensate for
    // vertical foreshortening when measuring along a diagonal swimmer.
    uint face = (profile >> 25u) & 7u;
    int2 forward = int2(face == 0u || face == 4u ? 0 : (face < 4u ? -1 : 1),
                        face == 2u || face == 6u ? 0 : (face > 2u && face < 6u ? 2 : -2));
    if (lane == 0u) { chest = 0u; shoulder = 0x7fffffff; }
    GroupMemoryBarrierWithGroupSync();
    uint remapEdge = 0u;
    int rear = 0x7fffffff;
    uint scanWidth = wet ? span : min(span, 512u);
    [loop] for (uint i = lane; i < scanWidth; i += 64u) {
        uint bottom = 0u;
        [loop] for (uint row = box.w; row > box.y; --row) {
            uint tag = waterPlane[(row - 1u) * width + box.x + i];
            if (!ContactPixel(tag, actor)) continue;
            if (!wet) { bottom = row; break; }
            // In the original wet sequences the player ramp ends at the
            // chest. The legs and the concentric rings are in the same SHP.
            if ((tag & 3u) == 1u) {
                remapEdge = max(remapEdge, row);
                if (!stroke) break;
                rear = min(rear, int(i) * forward.x + int(row) * forward.y);
            }
        }
        if (!wet) lowerHull[i] = bottom;
    }
    if (remapEdge) InterlockedMax(chest, remapEdge);
    if (stroke && remapEdge) InterlockedMin(shoulder, rear);
    GroupMemoryBarrierWithGroupSync();

    [loop] for (uint col = lane; col < span; col += 64u) {
        uint edge = 0u; // first row below the contact pixel
        uint first = box.w;
        if (wet) {
            // Unremappable art still uses a shallow, partially immersed pose.
            edge = chest ? chest : box.y + (box.w - box.y + 1u) / 2u;
        } else if (col < 512u) {
            edge = lowerHull[col];
            if (!edge) continue;
            first = edge; // rows below the hull were already checked
            // Bridge isolated holes under a gun or crane without flattening
            // the natural 2:1 slope of a diagonal hull. VXL slots are 256 wide.
            [unroll] for (uint r = 1u; r <= 8u; r *= 2u) {
                uint l = lowerHull[col - min(col, r)];
                uint h = lowerHull[min(col + r, min(span, 512u) - 1u)];
                uint support = max(l, h);
                edge = max(edge, support - min(support, (r + 1u) / 2u + 1u));
            }
        }
        uint x = box.x + col;
        [loop] for (uint sourceRow = first; sourceRow > box.y; --sourceRow) {
            uint at = (sourceRow - 1u) * width + x;
            uint src = waterPlane[at];
            if (!ContactPixel(src, actor)) continue;
            if (!edge) edge = sourceRow; // unusually wide SHP, beyond shared storage
            uint d = edge - sourceRow;
            uint tag = 0u;
            // Legs trail the torso horizontally or even above it. A single
            // Y cutoff works only for treading water and firing in place.
            bool submerged = stroke && chest && int(col) * forward.x + int(sourceRow) * forward.y <
                shoulder - abs(forward.x) - abs(forward.y);
            if (sourceRow <= edge && d < (wet ? 24u : 132u) && !submerged && (!wet || (src & 3u) != 2u)) {
                // Keep the contact edge, compress the upper silhouette and
                // use the same reach-based water shading as the shipyard.
                uint reach = wet ? (d * 2u + 1u) / 3u : (d * 3u + 2u) / 4u;
                uint mirror = edge + reach;
                if (mirror < height) {
                    tag = (mirror + 1u) | ((reach + 1u) << 16u) |
                        (wet ? 0x02000000u : 0x01000000u) | (src & 0x08000000u);
                    InterlockedMax(reflectionRows[mirror * width + x], sourceRow);
                }
            }
            waterPlane[at] = tag;
        }
    }
}
)"
