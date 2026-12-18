// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "extension.h"
#include "techno_ref_api.h"

#define PH_TECHNO_POLICY_SERVICE "Phobos.TechnoPolicy"
#ifdef __cplusplus
extern "C" {
#endif
#pragma pack(push, 8)
enum {
    PH_NO_MANUAL_MOVE = 1u, PH_NO_MANUAL_EJECT = 2u, PH_NO_AUTO_FIRE_AI = 4u,
    PH_DEPLOY_SKIP_PASSENGER_UNLOAD = 8u, PH_DEPLOY_NO_PASSENGER = 16u,
    PH_HAS_DROP_CRATE = 32u, // Summary only. Type values use Phobos.DropCrate.
    PH_ALLOW_DEPLOY_CONTROLLED_MCV = 64u, // Global; returns the enabled summary bits.
    PH_NO_KILL = 128u, // Warhead policy: CanKill=false.
    PH_ATTACK_MOVE_IGNORE_WEAPON_CHECK = 256u, // Global; unarmed types may attack-move.
    PH_APPROACH_STOP_IN_RANGE = 1u << 13, // Type: explicit value; global: enabled.
    PH_APPROACH_STOP_IN_RANGE_SET = 1u << 14, // Type: an explicit value overrides the global setting.
    PH_BERZERK_TARGETING = 1u << 16, // Global; a non-All target house mask follows.
    PH_BERZERK_TARGETING_SHIFT = 17, // Bits 17..20: owner 1, ally 2, enemy 4, neutral 8.
    PH_BERZERK_TARGETING_MASK = 15u << PH_BERZERK_TARGETING_SHIFT,
    PH_CRATE_ONLY_ON_LAND = 1u << 21, // Global; random crates spawn only on land.
    PH_HEAL_BASE_NO_SCATTER = 1u << 22, // Global; base-healing crates do not scatter healthy units.
    PH_CRATE_OPTIONS = 1u << 23, // Global; configure_crates supplies the crate options.
    PH_FREE_MCV = 1u << 24, // With PH_CRATE_OPTIONS: offer a free MCV above the credit threshold.
    PH_BURST_NO_DELAY = 1u << 25, // Weapon policy: fire every burst shot before the next frame.
    PH_NO_REARM_UNDER_EMP = 1u << 26, // Pause the rearm countdown while EMP-deactivated.
    PH_NO_REARM_TEMPORAL = 1u << 27, // Pause the rearm countdown while temporally locked.
    PH_NO_RELOAD_UNDER_EMP = 1u << 28, // Pause the reload countdown while EMP-deactivated.
    PH_NO_RELOAD_TEMPORAL = 1u << 29, // Pause the reload countdown while temporally locked.
    PH_NO_REARM_UNDER_EMP_SET = 1u << 5, // Type policy: an explicit value overrides General.
    PH_NO_REARM_TEMPORAL_SET = 1u << 6,
    PH_NO_RELOAD_UNDER_EMP_SET = 1u << 7,
    PH_NO_RELOAD_TEMPORAL_SET = 1u << 15
};
typedef struct PhobosCrateOptionsV1 {
    int32_t unitCrateVehicleCap;
    int32_t freeMcvCreditsThreshold;
} PhobosCrateOptionsV1;
typedef struct PhobosTechnoPolicyV1 {
    uint32_t struct_size;
    uint32_t semantics; // Bump when interpreting an existing configuration differently.
    // Called once per registered type. The borrowed reader exposes RULES and MAP only.
    uint32_t (__cdecl *configure_type)(const YR_SidebarConfigV2*, int32_t kind, const char* section);
    // Optional tail. Called once per rules pass; the reader has the same lifetime as configure_type.
    uint32_t (__cdecl *configure_global)(const YR_SidebarConfigV2*);
    // Optional tail. Called once per warhead type; returns the enabled policy flags.
    uint32_t (__cdecl *configure_warhead)(const YR_SidebarConfigV2*, const char* section);
    // Optional tail. Called once per rules pass; returns PH_CRATE_OPTIONS and optionally PH_FREE_MCV.
    uint32_t (__cdecl *configure_crates)(const YR_SidebarConfigV2*, PhobosCrateOptionsV1* options);
    // Optional tail. Called once per weapon type; returns the enabled policy flags.
    uint32_t (__cdecl *configure_weapon)(const YR_SidebarConfigV2*, const char* section);
    // Optional tail. Called once per rules pass (kind -1) and per techno type.
    uint32_t (__cdecl *configure_timers)(const YR_SidebarConfigV2*, int32_t kind, const char* section);
} PhobosTechnoPolicyV1;
#pragma pack(pop)
#ifdef __cplusplus
}
#endif
