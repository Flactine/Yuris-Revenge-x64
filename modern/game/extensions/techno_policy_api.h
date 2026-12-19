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
    PH_DISABLE_OVEROPTIMIZATION = 1u << 5, // Global policy word, separate from summary feature bits.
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
    PH_NO_RELOAD_TEMPORAL_SET = 1u << 15,
    PH_BUILDING_WAYPOINTS = 1u << 30, // Global; buildings can be selected for waypoint planning.
    PH_CRATE_REROLL = 1u << 31, // Unit policy: CrateGoodie can reroll random unit crates.
    PH_ADJACENT_WALL_DAMAGE = 1u << 15, // Global summary only; type values use PH_NO_RELOAD_TEMPORAL_SET.
    PH_ENGINEER_REPAIR = 1u << 9, // Global summary only; callback results use it below.
    PH_REPAIRED_SOUND_SET = 1u, // PhobosEngineerRepairV1.repairedSound overrides the global sound.
    PH_NO_KICK_OUT_PASSENGERS = 1u << 10, // Weapon policy: firing keeps carried passengers aboard.
    PH_ALLOW_DAMAGE_ON_SELF = 1u << 11, // Warhead policy: explosions damage their owner.
    PH_HAS_IGNORE_FOR_BASE_CENTER = 1u << 12, // Global summary only; type values use PH_FREE_MCV's bit.
    PH_IGNORE_FOR_BASE_CENTER = 1u << 24, // Type policy: omit this type from base-center calculations.
    PH_AIRCRAFT_IS_A_LOANER_SET = 1u << 16, // Aircraft type: explicit IsALoaner value follows.
    PH_AIRCRAFT_IS_A_LOANER = 1u << 17,
    PH_AUTO_TARGET_OWN_POSITION = 1u << 18, // Type policy: search from the own position instead of a nearby target.
    PH_AUTO_TARGET_OWN_POSITION_SELF = 1u << 19, // With the above: use the object itself rather than its cell.
    PH_RATE_DOWN_RESET = 1u << 20, // Gattling type policy: reset the rate-down stage on retargeting.
    PH_FACTORY_PLANT_POWERED = 1u << 21, // Building type: only powered factory plants provide cost bonuses.
    PH_ORE_PURIFIER_POWERED = 1u << 22, // Building type: only powered ore purifiers provide income bonuses.
    PH_CLONING_POWERED_OFF = 1u << 23, // Building type: Cloning.Powered=false allows clones without power.
    PH_POWER_PLANT_DAMAGE_FACTOR = 1u << 25, // Building type: a binary32 output factor follows in the policy data.
    PH_TECHNO_CAP_ENGINEER_REPAIR = 1u << 7,
    PH_TECHNO_CAP_NO_KICK_OUT_PASSENGERS = 1u << 8,
    PH_TECHNO_CAP_ALLOW_DAMAGE_ON_SELF = 1u << 9,
    PH_TECHNO_CAP_IGNORE_FOR_BASE_CENTER = 1u << 10,
    PH_TECHNO_CAP_TARGETING_OPTIONS = 1u << 11,
    PH_TECHNO_CAP_COMBAT_TARGETING = 1u << 12,
    PH_TECHNO_CAP_FACILITY_POWER = 1u << 13,
    PH_TECHNO_CAP_CLONING_POWER = 1u << 14,
    PH_TECHNO_CAP_POWER_PLANT_DAMAGE = 1u << 15
};
typedef struct PhobosCrateOptionsV1 {
    int32_t unitCrateVehicleCap;
    int32_t freeMcvCreditsThreshold;
} PhobosCrateOptionsV1;
typedef struct PhobosCrateRerollV1 {
    uint32_t chanceBits; // IEEE-754 binary32, in (0, 1], or zero when unused.
} PhobosCrateRerollV1;
typedef struct PhobosWallDamageV1 {
    int32_t adjacentWallDamage;
} PhobosWallDamageV1;
typedef struct PhobosEngineerRepairV1 {
    int32_t amount;
    int32_t repairedSound; // -1 is silent; otherwise a vocabulary index when PH_REPAIRED_SOUND_SET is set.
    uint32_t flags;
} PhobosEngineerRepairV1;
typedef struct PhobosPowerPlantDamageV1 {
    uint32_t factorBits; // Non-default finite IEEE-754 binary32 output scale.
} PhobosPowerPlantDamageV1;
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
    // Optional tail. Called once per unit type; returns PH_CRATE_REROLL when a chance is set.
    uint32_t (__cdecl *configure_crate_reroll)(const YR_SidebarConfigV2*, const char* section,
        PhobosCrateRerollV1* chance);
    // Optional tail. Called once per rules pass; returns PH_ADJACENT_WALL_DAMAGE with the recursive wall damage.
    uint32_t (__cdecl *configure_wall_damage)(const YR_SidebarConfigV2*, PhobosWallDamageV1* value);
    // Optional tail. Called once per infantry and building type; find_sound resolves a borrowed name.
    uint32_t (__cdecl *configure_engineer_repair)(const YR_SidebarConfigV2*, int32_t kind, const char* section,
        int32_t (__cdecl *find_sound)(const char*), PhobosEngineerRepairV1* value);
    // Optional tail. Capabilities not implied by the original callback layout.
    uint32_t capabilities;
    // Optional tail. Called once per building type; returns PH_POWER_PLANT_DAMAGE_FACTOR with a canonical scale.
    uint32_t (__cdecl *configure_power_plant_damage)(const YR_SidebarConfigV2*, const char* section,
        PhobosPowerPlantDamageV1* value);
} PhobosTechnoPolicyV1;
#pragma pack(pop)
#ifdef __cplusplus
}
#endif
