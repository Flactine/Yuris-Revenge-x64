// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// Optional YR_B_SPECIAL_RULE decisions. Same event/reply ABI; older providers
// return PASS for unknown kinds. Borrowed actor identity is current-call only.
// Simulation use requires the host's coordinated extension handshake.
enum {
    YR_B_COMBAT_WALL_SELECT=30, // 0 native, 1 select, 2 disallow ordinary secondary fallback
    YR_B_COMBAT_CONTROL_RANGE=31, // positive leptons; 0 disables distance release
    YR_B_COMBAT_ATTACK_MOVE_REFRESH=32, // boolean
    YR_B_COMBAT_INTERCEPT_CYLINDRICAL=33, // reserved for guard acquisition
    YR_B_COMBAT_ARC_FOUNDATION=35, // scene.frame=projectile runtime ID, reply=boolean
    YR_B_COMBAT_AMBIENT_WARHEAD=34 // scene.resource=weapon runtime ID; reply=warhead runtime ID
};

// YR_B_SHRAPNEL optional return bits: bit 0 spawn, bit 1 deduplicate
// successfully hit buildings, bit 2 choose via weapon rules instead of hostility.
