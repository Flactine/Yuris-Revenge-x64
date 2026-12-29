// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stddef.h>
#include <stdint.h>
#define YR_WEAPON_POLICY_SERVICE "yr.weapon.policy"
#ifdef __cplusplus
extern "C" {
#endif
#pragma pack(push,8)
struct YR_SidebarConfigV2;
// ABI 1. All calls are synchronous on the simulation thread, offline only.
// Names are borrowed during lookup. Rules are immutable until the next
// configuration/reset or disconnect. Never persist a returned pointer.
typedef struct YR_WeaponRuleV1 {
    uint32_t struct_size;
    int32_t switch_slot;       // -1 disabled, 0 or 1. Host checks weapon existence.
    double distance_cells;     // horizontal distance, inclusive
    uint32_t moving_half_arc;  // direction units 0..32768, cannot narrow vanilla arc
    uint32_t scatter_enabled;  // includes positive radii below one lepton
    int32_t scatter_min, scatter_max; // inclusive leptons, host owns RNG
    int32_t follow_buffer; // -1 disabled, otherwise in leptons
    uint32_t walk_fire; // retain an eligible infantry movement order
    int32_t walking_slot[2]; // normal/elite. -1 keeps the native selector
    int32_t walk_start, walk_count, walk_stride, walk_facing; // count=0 uses stock art
    int32_t follow_hysteresis; // leptons, -1 disables speed matching
} YR_WeaponRuleV1;
// Borrowed for bind_infantry only. Returns the currently configured weapon
// ID or NULL. Elite slots here are raw (no fallback to normal).
typedef const char* (__cdecl *YR_WeaponNameV1)(const void* context, int32_t slot, int32_t elite);
// A value copy per enabled weapon. No module-owned data escapes the call.
typedef struct YR_WeaponBehaviorV1 {
    uint32_t struct_size, coordination_group, tracking;
    uint32_t ribbons, intensity_rgb, end_rgb, outer_rgb, spread_rgb, ribbon2_rgb, ribbon3_rgb;
    int32_t duration, jitter_interval, generations, thickness, z_adjust;
    double intensity, spread, sharpness, decay, start_intensity, end_intensity;
    // Optional tail. A missing Color.End returns to the main color even for
    // alternate ribbons. An explicit identical RGB still uses the 85% blend.
    uint32_t arc_inherit_end;
} YR_WeaponBehaviorV1;
#define YR_WEAPON_BEHAVIOR_V1_PREFIX offsetof(YR_WeaponBehaviorV1, arc_inherit_end)
typedef struct YR_WeaponPolicyV1 {
    uint32_t struct_size;
    const YR_WeaponRuleV1* (__cdecl *by_type)(const char* id);
    // -1 keeps native selection. No range, ammo or target mutations.
    int32_t (__cdecl *select_slot)(const YR_WeaponRuleV1*, int32_t x, int32_t y,
                                  int32_t target_x, int32_t target_y);
    // Configuration and section names are borrowed only for this call.
    void (__cdecl *warhead)(const struct YR_SidebarConfigV2*, const char* id);
    int32_t (__cdecl *infiltrates)(const char* warhead_id);
    // Called only for a moving Foot target. Returns 0 to retain native
    // approach, otherwise a radius in leptons. May only narrow proximity.
    int32_t (__cdecl *follow_radius)(const YR_WeaponRuleV1*, int32_t range,
                                    int32_t x, int32_t y, int32_t tx, int32_t ty,
                                    int32_t* close_enough);
    void (__cdecl *bind_infantry)(const struct YR_SidebarConfigV2*, const char* id,
                                  const char* image, int32_t count, const void* context,
                                  YR_WeaponNameV1 weapon_name);
    // Return -1 for the native frame. Facing is the native 0..7 image slot.
    int32_t (__cdecl *walk_frame)(const YR_WeaponRuleV1*, int32_t phase,
                                 int32_t fire_frames, int32_t facing, int32_t shape_frames);
    // Once per pursuit tick. Returns the requested throttle in [0,original].
    // in_band is the previous hysteresis state, updated synchronously.
    double (__cdecl *follow_speed)(const YR_WeaponRuleV1*, int32_t desired, int32_t distance,
                                  int32_t target_speed, int32_t maximum, double original,
                                  double applied, int32_t* in_band);
    int32_t (__cdecl *configure_weapon)(const struct YR_SidebarConfigV2*, const char* id, int32_t index,
                                       YR_WeaponBehaviorV1* output);
} YR_WeaponPolicyV1;
#pragma pack(pop)
#ifdef __cplusplus
}
#endif
