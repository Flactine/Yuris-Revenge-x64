// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "extension.h"
#include "shield_policy.h"
#include "placing_api.h"
#include "ai_conditions_api.h"
#include "companion_ui.h"
#include "selected_display_api.h"
#include "techno_policy_api.h"

// Optional ABI 1 tails. Query the complete prefix through the desired member.
// Game thread, configuration phase only. Section and config are borrowed for
// this call. The caller owns out and passes its byte capacity explicitly.
// -1 invalid input or undersized buffer (untouched), 0 absent, 1 present.
// A set bit distinguishes an explicit zero from a missing or malformed key.
// Read rules first, then a valid map override. Local controls use player INI.
// String values are bounded INI tokens or lists, never engine pointers.
#pragma pack(push,8)

// A05
typedef struct PH_TriggerRulesV1 {
    uint32_t present;
    uint32_t ai_scheduler; // bit 0  AI.Scheduler
    char group[128]; // bit 1  AI.Group
    int32_t priority; // bit 2  AI.Priority
    int32_t max_preparing; // bit 3  AI.MaxPreparing
    int32_t prepare_timeout; // bit 4  AI.PrepareTimeout
} PH_TriggerRulesV1;

// P01
typedef struct PH_BindDefenseV1 {
    uint32_t present;
    double condition_yellow; // bit 0  ConditionYellow
    double condition_red; // bit 1  ConditionRed
    char armor[128]; // bit 2  Armor
    uint32_t inherit_armor_from_techno; // bit 3  InheritArmorFromTechno
    uint32_t powered; // bit 4  Powered
    char inherit_from[128]; // bit 5  InheritArmor.From
} PH_BindDefenseV1;

// P06
typedef struct PH_CombatRulesV1 {
    uint32_t present;
    uint32_t psychic_detectable; // bit 0  PsychicDetectable
    uint32_t aggressive_stance; // bit 1  AggressiveStance
    double extra_threat_is_threat; // bit 2  ExtraThreat.IsThreat
    uint32_t engineer_can_auto_fire; // bit 3  Engineer.CanAutoFire
} PH_CombatRulesV1;

// P07
typedef struct PH_LifeRulesV1 {
    uint32_t present;
    uint32_t iron_curtain_kept_on_deploy; // bit 0  IronCurtain.KeptOnDeploy
    int32_t ammo_auto_convert_minimum_amount; // bit 1  Ammo.AutoConvertMinimumAmount
    uint32_t cloak_kick_out_parasite; // bit 2  Cloak.KickOutParasite
    uint32_t auto_death_allow_limboed; // bit 3  AutoDeath.AllowLimboed
    uint32_t mind_control_ignore_size; // bit 4  MindControl.IgnoreSize
    uint32_t convert_reset_mind_control; // bit 5  Convert.ResetMindControl
} PH_LifeRulesV1;

// P08
typedef struct PH_MovementRulesV1 {
    uint32_t present;
    double damaged_speed; // bit 0  DamagedSpeed
    uint32_t approach_target_pursuit_target; // bit 1  ApproachTarget.PursuitTarget
    int32_t subterranean_height; // bit 2  SubterraneanHeight
    uint32_t keep_target_on_move; // bit 3  KeepTargetOnMove
    uint32_t attack_move_follow; // bit 4  AttackMove.Follow
    uint32_t firing_by_pass_moving_check; // bit 5  FiringByPassMovingCheck
    uint32_t keep_warping; // bit 6  KeepWarping
} PH_MovementRulesV1;

// P09
typedef struct PH_TransportRulesV1 {
    uint32_t present;
    uint32_t parasite_allow_water_exit; // bit 0  Parasite.AllowWaterExit
    uint32_t passengers_sync_owner; // bit 1  Passengers.SyncOwner
    uint32_t open_topped_ignore_rangefinding; // bit 2  OpenTopped.IgnoreRangefinding
    uint32_t no_queue_up_to_enter; // bit 3  NoQueueUpToEnter
    uint32_t amphibious_enter; // bit 4  AmphibiousEnter
    uint32_t no_queue_up_to_unload; // bit 5  NoQueueUpToUnload (optional)
} PH_TransportRulesV1;

// P10
typedef struct PH_MountRulesV1 {
    uint32_t present;
    int32_t rate_down_delay; // bit 0  RateDown.Delay
    uint32_t force_weapon_in_range_techno_only; // bit 1  ForceWeapon.InRange.TechnoOnly
    uint32_t can_manual_reload; // bit 2  CanManualReload
    uint32_t recount_burst; // bit 3  RecountBurst
    uint32_t ammo_shared; // bit 4  Ammo.Shared
} PH_MountRulesV1;

// P11
typedef struct PH_SpawnRulesV1 {
    uint32_t present;
    uint32_t spawner_attack_immediately; // bit 0  Spawner.AttackImmediately
    char spawns_queue[128]; // bit 1  Spawns.Queue
    int32_t initial_spawns_number; // bit 2  InitialSpawnsNumber
    uint32_t promote_include_spawns; // bit 3  Promote.IncludeSpawns
    uint32_t missile_spawn_use_other_flhs; // bit 4  MissileSpawnUseOtherFLHs
} PH_SpawnRulesV1;

// P12
typedef struct PH_FacilityRulesV1 {
    uint32_t present;
    double power_plant_damage_factor; // bit 0  PowerPlant.DamageFactor
    uint32_t grinding_allow_allies; // bit 1  Grinding.AllowAllies
    uint32_t grinding_allow_owner; // bit 2  Grinding.AllowOwner
    double units_repair_rate; // bit 3  Units.RepairRate
    int32_t units_repair_step; // bit 4  Units.RepairStep
    double units_repair_percent; // bit 5  Units.RepairPercent
    uint32_t units_use_repair_cost; // bit 6  Units.UseRepairCost
    uint32_t reserved_v1; // old tail padding, never read
    int32_t engineer_capture_delay; // bit 7. Explicit zero disables the type default.
    uint32_t engineer_ignore_neutral; // bit 8
    char engineer_progress_offset[128]; // bit 9
} PH_FacilityRulesV1;

// Optional facility_rules output. The caller owns this buffer. The prefix
// and its mask are unchanged. Bits below apply only to the complete tail.
typedef struct PH_FacilityOptionsV1 {
    PH_FacilityRulesV1 base;
    uint32_t fields;
    char guard[64]; // bit 0  GuardRetryDelay
    int32_t bunker_delay; // bit 1  BunkerStateUpdateDelay
    uint32_t bunker_any; // bit 2  BunkerableAnyway
    double occupy_damage; // bit 3  OccupyDamageMultiplier
    double occupy_rof; // bit 4  OccupyROFMultiplier
    double bunker_damage; // bit 5  BunkerDamageMultiplier
    double bunker_rof; // bit 6  BunkerROFMultMultiplier
    double extra_damage; // bit 7  ExtraBunkerDamageMultiplier
    double extra_rof; // bit 8  ExtraBunkerROFMultiplier
    char walls_up[96]; // bit 9  BunkerWallsUpSound
    char walls_down[96]; // bit 10  BunkerWallsDownSound
    char sell[96]; // bit 11  SellSound
    int32_t online; // bit 12  Overpower.KeepOnline
    int32_t charge; // bit 13  Overpower.ChargeWeapon
    uint32_t satellite; // bit 14  SpySat.Powered
    uint32_t drown; // bit 15  HoverDrownable
    int32_t power; // bit 16  Power
    int32_t ai_power; // bit 17  AI.Power
    uint32_t ai_enhancers; // bit 18  AI.Power.AffectedByEnhancers
    int32_t radar_jam; // bit 19  SpyEffect.RadarJamDuration
    char gain[32]; // bit 20  SelfHealGainType
} PH_FacilityOptionsV1;

// P14
typedef struct PH_FactoryRulesV1 {
    uint32_t present;
    char barracks_exit_cell[128]; // bit 0  BarracksExitCell
    uint32_t exclude_from_multiple_factory_bonus; // bit 1  ExcludeFromMultipleFactoryBonus
    int32_t factory_plant_max_count; // bit 2  FactoryPlant.MaxCount
} PH_FactoryRulesV1;

// Optional complete output for factory_rules. The host owns the storage.
// Only access fields with the corresponding bit after a full-size read.
typedef struct PH_BuildingOptionsV1 {
    PH_FactoryRulesV1 base;
    uint32_t fields;
    uint32_t vehicle; // bit 0  ConsideredVehicle
    int32_t face; // bit 1  StartFacing
    uint32_t random; // bit 2  StartFacing.Random
    int32_t sell; // bit 3  SellBuildupLength
    uint32_t hide_alpha; // bit 4  NoAlphaImageOnBuildup
    int32_t fire_delay; // bit 5  DeployFireDelay
    int32_t idle; // bit 6  TurretAnim.IdleFrames
    int32_t off_idle; // bit 7  TurretAnim.LowPowerIdleFrames
    int32_t fire; // bit 8  TurretAnim.FiringFrames
    int32_t off_fire; // bit 9  TurretAnim.LowPowerFiringFrames
    int32_t idle_rate; // bit 10  TurretAnim.IdleRate
    int32_t fire_rate; // bit 11  TurretAnim.FiringRate
    uint32_t obstacle; // bit 12  IsDestroyableObstacle
    uint32_t rally; // bit 13  RallyPointIgnoreReachability
    char rally_speed[48]; // bit 14  RallySpeedType
    int32_t air_barrier; // bit 15  CleanUpAirBarrier
} PH_BuildingOptionsV1;

// P15
typedef struct PH_PlacementRulesV1 {
    uint32_t present;
    uint32_t can_be_built_on; // bit 0  CanBeBuiltOn
    uint32_t extra_base_normal; // bit 1  ExtraBaseNormal
    uint32_t extra_base_for_ally_building; // bit 2  ExtraBaseForAllyBuilding
} PH_PlacementRulesV1;
// Optional transient output for building types. Hosts that only need the
// old flags may continue supplying exactly sizeof(PH_PlacementRulesV1).
typedef struct PH_DeployFormsV1 {
    PH_PlacementRulesV1 base;
    uint32_t extra; // bit 3
    char land[512], water[512]; // bits 4,5
} PH_DeployFormsV1;
// Optional placement_rules output, never an input table. Both sides must
// check bytes >= sizeof(PH_DeployViewV1) before accessing the extension.
// Use base.base.present. An absent bit preserves the old behavior.
// Offline active-type relationships never alter physical totals or limits.
// Resource names are NUL-terminated copies. No borrowed handle is returned.
typedef struct PH_DeployViewV1 {
    PH_DeployFormsV1 base;
    uint32_t count_as_main; // bit 6, 0 or 1
    char direction_shape[128]; // bit 7
    char direction_palette[128]; // bit 8
} PH_DeployViewV1;
// Optional placement output tail. Underlying mobile objects remain alive.
typedef struct PH_DeployPlacementV1 {
    PH_DeployViewV1 base;
    uint32_t can_build_under_units; // bit 9
    uint32_t limbo_build; // bit 10: complete into the native hidden-delivery ledger
    int32_t limbo_build_id; // bit 11, -1 default; also the LimboKill group
} PH_DeployPlacementV1;

// P19
typedef struct PH_FireRulesV1 {
    uint32_t present;
    uint32_t attack_no_threat_buildings; // bit 0  AttackNoThreatBuildings
    uint32_t cylinder_rangefinding; // bit 1  CylinderRangefinding
    char area_fire_target[128]; // bit 2  AreaFire.Target
    char rof_random_delay[128]; // bit 3  ROF.RandomDelay
    char burst_delays[128]; // bit 4  Burst.Delays
} PH_FireRulesV1;

// P20
typedef struct PH_DamageRulesV1 {
    uint32_t present;
    uint32_t temporal_apply_versus; // bit 0  Temporal.ApplyVersus
    uint32_t create_anims_on_zero_damage; // bit 1  CreateAnimsOnZeroDamage
    uint32_t merge_building_damage; // bit 2  MergeBuildingDamage
    uint32_t affects_underground; // bit 3  AffectsUnderground
    uint32_t detonate_on_all_map_objects; // bit 4  DetonateOnAllMapObjects
    uint32_t no_cell_spread; // bit 5  NoCellSpread
    uint32_t affects_harmless; // bit 6  AffectsHarmless
} PH_DamageRulesV1;

// P21
typedef struct PH_ImpactRulesV1 {
    uint32_t present;
    uint32_t remove_mind_control_silent; // bit 0  RemoveMindControl.Silent
    uint32_t remove_mind_control_on_victim; // bit 1  RemoveMindControl.OnVictim
    int32_t transact_money; // bit 2  TransactMoney
    uint32_t remove_parasite; // bit 3  RemoveParasite
    uint32_t remove_disguise; // bit 4  RemoveDisguise
    uint32_t building_sell; // bit 5  BuildingSell
    double voxel_scale_factor; // bit 6  VoxelScale.Factor
} PH_ImpactRulesV1;

// P25
typedef struct PH_AttachmentRulesV1 {
    uint32_t present;
    char flh[128]; // bit 0  FLH
    uint32_t is_on_turret; // bit 1  IsOnTurret
    uint32_t respawn_at_creation; // bit 2  RespawnAtCreation
    int32_t respawn_delay; // bit 3  RespawnDelay
    uint32_t inherit_commands; // bit 4  InheritCommands
    uint32_t inherit_commands_stop_command; // bit 5  InheritCommands.StopCommand
    uint32_t inherit_commands_deploy_command; // bit 6  InheritCommands.DeployCommand
} PH_AttachmentRulesV1;

// P26
typedef struct PH_VisibilityRulesV1 {
    uint32_t present;
    char radar_jam_houses[128]; // bit 0  RadarJamHouses
    char radar_invisible_to_house[128]; // bit 1  RadarInvisibleToHouse
} PH_VisibilityRulesV1;

// P30
typedef struct PH_RelationRulesV1 {
    uint32_t present;
    uint32_t building_radio_link_sync_owner; // bit 0  BuildingRadioLink.SyncOwner
} PH_RelationRulesV1;

// V07
typedef struct PH_DisplayOptionsV1 {
    uint32_t present;
    int32_t selection_flash_duration; // bit 0  SelectionFlashDuration
    uint32_t show_designator_range; // bit 1  ShowDesignatorRange
    uint32_t placement_preview; // bit 2  PlacementPreview
    int32_t placement_preview_translucency; // bit 3  PlacementPreview.Translucency
    uint32_t build_range_fill; // bit 4  BuildRange.Fill
    uint32_t build_range_disable_yellow; // bit 5  BuildRange.DisableYellow
    uint32_t build_range_disable_red; // bit 6  BuildRange.DisableRed
} PH_DisplayOptionsV1;

// V08
typedef struct PH_InputOptionsV1 {
    uint32_t present;
    uint32_t scroll_sidebar_strip_in_tactical; // bit 0  ScrollSidebarStripInTactical
    uint32_t hold_alt; // bit 1  ScrollSidebarStripWhenHoldAlt
    uint32_t hold_ctrl; // bit 2  ScrollSidebarStripWhenHoldCtrl
    uint32_t hold_shift; // bit 3  ScrollSidebarStripWhenHoldShift
    uint32_t select_captured; // bit 4  SelectCapturedKeyEnabled
    uint32_t switch_no_move; // bit 5  AllowSwitchNoMoveCommand
} PH_InputOptionsV1;

// V08 extended output, enabled by default. A v1-sized buffer still
// receives only the original six bits.
typedef struct PH_InputFiltersV1 {
    PH_InputOptionsV1 base;
    uint32_t box;    // bit 6  PrioritySelectionFiltering (player INI)
    uint32_t deploy; // bit 7  PriorityDeployFiltering (player INI)
    uint32_t buildings; // bit 8  General.BuildingTypeSelectable (default off)
} PH_InputFiltersV1;

// V12
typedef struct PH_EntryStyleV1 {
    uint32_t present;
    uint32_t unique_techno; // bit 0  UniqueTechno
    uint32_t low_selection_priority; // bit 1  LowSelectionPriority
} PH_EntryStyleV1;

// V12 extended output, configuration only. Independent flags are retained
// even when both are true. The list is copied, never borrowed by the host.
typedef struct PH_EntryFiltersV1 {
    PH_EntryStyleV1 base;
    uint32_t low_deploy;  // bit 2  LowDeployPriority
    uint32_t high_deploy; // bit 3  HighDeployPriority
    char forbid[4096];    // bit 4  DeployForbidTypes
} PH_EntryFiltersV1;
// Optional bounded cameo continuation; base flags 5..7.
typedef struct PH_EntryCameoV1 {
    PH_EntryFiltersV1 filters;
    uint32_t always_exist,should_count,statistics;
    char override_types[1024],count_types[1024],count_water_types[1024];
} PH_EntryCameoV1;

typedef struct PhobosShieldRulesV1 {
    YR_ShieldPolicyV1 base;
    int32_t (__cdecl *bind_defense)(const YR_SidebarConfigV2*, const char*, PH_BindDefenseV1* out, uint32_t bytes);
} PhobosShieldRulesV1;
// Optional continuation on yr.shield.policy, ABI 1. Resolve at bind time.
// Pure impact callback shared by target preview, inspection and damage.
// The cookie is a provider-local integer valid only during this rule session.
enum { PH_SHIELD_COVER, PH_SHIELD_PIERCE, PH_SHIELD_BREAK };
typedef struct PH_ShieldPlansV1 {
    PhobosShieldRulesV1 base;
    int32_t (__cdecl *warhead)(const YR_SidebarConfigV2*,const char*,int32_t* cookie);
    int32_t (__cdecl *impact)(int32_t cookie,const char* shield);
} PH_ShieldPlansV1;
// Offline, once per carrier binding. Both canonical names are borrowed for
// this call only. current is the type-wide inheritance flag. Return 0 or 1
// to override, any other value retains current. A valid explicit armor
// source always has priority. No native pointers, storage or reentry.
typedef struct PH_ShieldCarrierV1 {
    PH_ShieldPlansV1 base;
    int32_t (__cdecl *inherit)(const char* shield,const char* carrier,int32_t current);
} PH_ShieldCarrierV1;
// Pure offline policy, scoped to this rules session. No callback may
// mutate game state, retain a pointer, consume RNG or issue weapons.
// PROBE: warhead only, shield/out null and bytes=0. 1 admits a possible
// shield action, never an unrelated damage or effect path.
// DETONATE: once for an eligible, live shield. 1 proposes a break.
// BROKEN: only after an ordinary hit actually depleted a shield. 1
// selects the follow-up. Do not call BROKEN for a DETONATE break.
// A 0 skips the action. Unknown values, missing or short tables and
// malformed replies preserve native handling. No cancellation of a hit.
enum { PH_SHIELD_PROBE=1, PH_SHIELD_DETONATE=2, PH_SHIELD_BROKEN=3 };
typedef struct PH_ShieldBreakV1 {
    // Caller-zeroed. NUL-terminated INI name, empty means no weapon.
    // After a real positive-to-zero commit, the host validates identity
    // and performs at most one self-targeted emission outside the callback.
    char weapon[128];
} PH_ShieldBreakV1;
typedef struct PH_ShieldBreakPlansV1 {
    PH_ShieldCarrierV1 base;
    int32_t (__cdecl *fracture)(int32_t stage,const char* warhead,const char* shield,
        PH_ShieldBreakV1* out,uint32_t bytes);
} PH_ShieldBreakPlansV1;
// Optional offline suffix. Once per committed positive-to-zero transition,
// including active breaks. No second fracture or weapon dispatch. The host
// validates all names before drawing and rechecks identity before creation.
// Input warhead may be null. Return 1 with 1..256 ordered, nonempty INI
// names (NUL within 128 bytes) borrowed until the next provider call.
// Decline, invalid or short: native handling. No RNG or state mutation.
typedef struct PH_ShieldArtV1 {
    PH_ShieldBreakPlansV1 base;
    int32_t (__cdecl *break_art)(const char* warhead,const char* shield,
        const char* const** names,uint32_t* count);
} PH_ShieldArtV1;
// Optional, same offline binding window as bind. Only this callback can
// supply negative heal. Other constraints (including respawn >= 0) stay.
// Missing tail uses legacy bind. Never merge two replies for one type.
typedef struct PH_ShieldSignedV1 {
    PH_ShieldArtV1 base;
    int32_t (__cdecl *bind_signed)(const YR_SidebarConfigV2*,const char* type,YR_ShieldRuleV1*);
} PH_ShieldSignedV1;

// Optional offline shield configuration tail. All returned strings/arrays
// remain borrowed until the next provider call. No native pointers or runtime writes.
typedef struct PH_ShieldEditV1 {
    const char* const* attach;
    const char* const* remove;
    uint32_t attach_count,remove_count;
    int32_t remove_all,replace_only,replace_nonrespawning,inherit_state,minimum_delay;
} PH_ShieldEditV1;
typedef struct PH_ShieldIdleV1 {
    char animation[128];
    int32_t temporal_action; // 0 none, 1 hides, 2 temporal, 3 paused, 4 pausedtemporal
} PH_ShieldIdleV1;
typedef struct PH_ShieldRuntimeV1 {
    PH_ShieldSignedV1 base;
    int32_t (__cdecl *edit)(const YR_SidebarConfigV2*,const char*,PH_ShieldEditV1*);
    int32_t (__cdecl *named)(const YR_SidebarConfigV2*,const char*,YR_ShieldRuleV1*);
    int32_t (__cdecl *idle)(const YR_SidebarConfigV2*,const char*,PH_ShieldIdleV1*);
} PH_ShieldRuntimeV1;

// Mix-ECpack 314a8b2. Optional offline suffix. Bind once per registered shield
// and warhead during configuration. Results are caller-owned, except for the
// name lists which are borrowed until the next provider call. Copy them first.
// Cookies expire at begin(), including scenario shutdown. No mutation or RNG
// during matches(). A zero return from type/effects means no applicable rule.
typedef struct PH_ShieldNamesV1 {
    const char* const* names;
    uint32_t count;
} PH_ShieldNamesV1;
typedef struct PH_ShieldClockV1 {
    double amount; // |amount| <= 1 means a proportion of Strength
    int32_t rate,restart,delay,duration,reset,has_amount;
    // Times in frames. For a warhead -1 inherits rate/restart/delay.
} PH_ShieldClockV1;
typedef struct PH_ShieldFXV1 {
    PH_ShieldNamesV1 hit_anim,break_anim,respawn_anim;
    char break_weapon[128],respawn_weapon[128];
    int32_t skip_hit,flash,flash_size,flash_red,flash_green,flash_blue,flash_black;
} PH_ShieldFXV1;
typedef struct PH_ShieldVisualV1 {
    double yellow,red; // -1 selects the engine thresholds
    int32_t pips[3],building[3],empty,hide;
    char background[128],idle[6][128]; // green, yellow, red then damaged variants
    int32_t offline_action,temporal_action; // none=0, hides=1, temporal=2, paused=3, both=4
    int32_t tint[3]; // RGB, -1 per component when unset
    double tint_intensity;
    int32_t tint_houses; // owner=1, allies=2, enemies=4, neutral=8
    PH_ShieldFXV1 fx;
} PH_ShieldVisualV1;
typedef struct PH_ShieldTypeV1 {
    YR_ShieldRuleV1 rule; // signed heal. minimum/maximum below are per-hit clamps
    double absorb,pass;
    int32_t minimum,maximum,apply_armor,transfer,convert,immune_crit,immune_berserk,powered;
    // transfer/convert = -1 when omitted, otherwise boolean
    char armor[128],inherit_from[128];
    int32_t inherit;
    PH_ShieldClockV1 heal,respawn;
    PH_ShieldNamesV1 enabled_by;
    PH_ShieldVisualV1 visual;
} PH_ShieldTypeV1;
typedef struct PH_ShieldEffectsV1 {
    int32_t cookie,detonate,require_verses,shatter;
    double absorb,pass,min_multiplier,max_multiplier;
    int32_t minimum,maximum,has_absorb,has_pass,has_min,has_max;
    PH_ShieldClockV1 heal,respawn;
    PH_ShieldFXV1 fx;
    PH_ShieldEditV1 edits; // same ordered lists as edit(), copied before the next call
} PH_ShieldEffectsV1;
// PIERCE and BREAK are independent eligibility decisions. ABSORB selects both
// percentage overrides. HEAL and RESPAWN only test the matching type filters.
enum { PH_SHIELD_MATCH_PIERCE=1, PH_SHIELD_MATCH_BREAK=2, PH_SHIELD_MATCH_ABSORB=4,
       PH_SHIELD_MATCH_HEAL=8, PH_SHIELD_MATCH_RESPAWN=16 };
typedef struct PH_ShieldFullV1 {
    PH_ShieldRuntimeV1 base;
    int32_t (__cdecl *type)(const YR_SidebarConfigV2*,const char* shield,PH_ShieldTypeV1*);
    int32_t (__cdecl *effects)(const YR_SidebarConfigV2*,const char* wh,PH_ShieldEffectsV1*);
    int32_t (__cdecl *matches)(int32_t cookie,const char* shield); // mask, -1 on invalid input
} PH_ShieldFullV1;

// Optional ABI 1 continuation. Call resolve once after begin, before binding
// types. exists returns 1 for registered techno names and is borrowed only
// for that call. Without it the original string-based inheritance applies.
// carrier writes a registered NUL-terminated name to caller-owned storage,
// returning 1 on success, 0 on missing/unregistered names or short output.
// The host uses the existing type() result. No retained pointers or runtime I/O.
typedef struct PH_ShieldBindingV1 {
    PH_ShieldFullV1 base;
    int32_t (__cdecl *carrier)(const YR_SidebarConfigV2*,const char* techno,char* shield,uint32_t bytes);
    void (__cdecl *resolve)(int32_t (__cdecl *exists)(const char* techno));
} PH_ShieldBindingV1;

typedef struct PhobosSiteRulesV1 {
    PhobosPlacingAutoV1 base;
    int32_t (__cdecl *placement_rules)(const YR_SidebarConfigV2*, const char*, PH_PlacementRulesV1* out, uint32_t bytes);
} PhobosSiteRulesV1;

typedef struct PhobosTriggerRulesV1 {
    PhobosAIConditionsV1 base;
    int32_t (__cdecl *trigger_rules)(const YR_SidebarConfigV2*, const char*, PH_TriggerRulesV1* out, uint32_t bytes);
} PhobosTriggerRulesV1;

typedef struct PhobosHudRulesV1 {
    PhobosFactoryHudV1 base;
    int32_t (__cdecl *display_options)(const YR_SidebarConfigV2*, const char*, PH_DisplayOptionsV1* out, uint32_t bytes);
    int32_t (__cdecl *input_options)(const YR_SidebarConfigV2*, const char*, PH_InputOptionsV1* out, uint32_t bytes);
} PhobosHudRulesV1;

typedef struct PhobosEntryRulesV1 {
    PhobosSelectedV1 base;
    int32_t (__cdecl *entry_style)(const YR_SidebarConfigV2*, const char*, PH_EntryStyleV1* out, uint32_t bytes);
} PhobosEntryRulesV1;

#include "yrpp_building.h"
typedef struct PhobosTypeRulesV1 {
    PhobosTechnoPolicyV1 base;
    int32_t (__cdecl *combat_rules)(const YR_SidebarConfigV2*, const char*, PH_CombatRulesV1* out, uint32_t bytes);
    int32_t (__cdecl *life_rules)(const YR_SidebarConfigV2*, const char*, PH_LifeRulesV1* out, uint32_t bytes);
    int32_t (__cdecl *movement_rules)(const YR_SidebarConfigV2*, const char*, PH_MovementRulesV1* out, uint32_t bytes);
    int32_t (__cdecl *transport_rules)(const YR_SidebarConfigV2*, const char*, PH_TransportRulesV1* out, uint32_t bytes);
    int32_t (__cdecl *mount_rules)(const YR_SidebarConfigV2*, const char*, PH_MountRulesV1* out, uint32_t bytes);
    int32_t (__cdecl *spawn_rules)(const YR_SidebarConfigV2*, const char*, PH_SpawnRulesV1* out, uint32_t bytes);
    int32_t (__cdecl *facility_rules)(const YR_SidebarConfigV2*, const char*, PH_FacilityRulesV1* out, uint32_t bytes);
    int32_t (__cdecl *factory_rules)(const YR_SidebarConfigV2*, const char*, PH_FactoryRulesV1* out, uint32_t bytes);
    int32_t (__cdecl *fire_rules)(const YR_SidebarConfigV2*, const char*, PH_FireRulesV1* out, uint32_t bytes);
    int32_t (__cdecl *damage_rules)(const YR_SidebarConfigV2*, const char*, PH_DamageRulesV1* out, uint32_t bytes);
    int32_t (__cdecl *impact_rules)(const YR_SidebarConfigV2*, const char*, PH_ImpactRulesV1* out, uint32_t bytes);
    int32_t (__cdecl *attachment_rules)(const YR_SidebarConfigV2*, const char*, PH_AttachmentRulesV1* out, uint32_t bytes);
    int32_t (__cdecl *visibility_rules)(const YR_SidebarConfigV2*, const char*, PH_VisibilityRulesV1* out, uint32_t bytes);
    int32_t (__cdecl *relation_rules)(const YR_SidebarConfigV2*, const char*, PH_RelationRulesV1* out, uint32_t bytes);
    const YR_BuildingPolicyV1* buildings;
} PhobosTypeRulesV1;

// Optional continuation of PH_TECHNO_POLICY_SERVICE, ABI 1, semantics 1.
// Offline only. Both table lengths must cover the callback used. Synchronous,
// borrowed inputs, host-owned outputs initialized with struct_size. Return 1
// with complete groups in present. Failure or omission keeps the old path.
// Resolve defaults, section and map precedence in the provider. Do not use
// player/art settings for simulation. No retained names, objects or INI views.
enum {
    PH_PLAN_SHARE=1u, PH_PLAN_DECAY=2u, PH_PLAN_DUMP=4u, PH_PLAN_OWNER=8u,
    PH_PLAN_PROTECTION=16u, PH_PLAN_ORE=32u, PH_PLAN_DROP=64u,
    PH_PLAN_PRONE=128u, PH_PLAN_AUTO=256u, PH_PLAN_SPIN=512u,
    PH_PLAN_TARGET=1024u, PH_PLAN_AMMO=2048u, PH_PLAN_LAND=4096u
};
enum { PH_FACT_CRAWLS=1, PH_FACT_SIMPLE=2, PH_FACT_GATTLING=4 };
enum { PH_RESEARCH_NONE, PH_RESEARCH_ATTACKER, PH_RESEARCH_HOUSE,
       PH_RESEARCH_ATTACKER_OR_HOUSE };
typedef struct PH_TypePlanV1 {
    uint32_t struct_size,present;
    int32_t shared,group,decay_key,delay; // opaque keys for share and decay
    float dump_limit; // zero = no cap
    int32_t sync_owner,revert_owner,keep_iron,keep_force,empty_hold;
    int32_t drop,drop_end; // frames, -1 for no end
    double prone; // negative = native
    int32_t auto_deploy;
    float spin;
    int32_t keep_target,weapon,distance,no_pursuit; // -1 default slot, leptons
    int32_t auto_min,auto_max,unlock_min,unlock_max,delta; // -1 unbounded
    int32_t check_path,block_buildings,custom_land;
    uint32_t blocked_land; // native land ordinals, zero explicitly allows all
} PH_TypePlanV1;
// Optional type_plan output tail. The base layout remains ABI 1 compatible.
typedef struct PH_DeployArtPlanV1 {
    PH_TypePlanV1 base;
    uint32_t deploy_art_present;
    int32_t keep_visible,reverse_undeploy,use_unit_drawer;
    char deploying_anims[4096];
} PH_DeployArtPlanV1;
typedef struct PH_DisplayPlanV1 {
    uint32_t struct_size;
    int32_t flash_frames,enhancer_preview;
} PH_DisplayPlanV1;
enum { PH_LAYER_UPDATES=1, PH_LAYER_TRAFFIC=2, PH_LAYER_SIGHT=3, PH_LAYER_ROTATION=4 };
// One INI layer, before object initialization. No retained context.
// UPDATES bits 1 occupier, 2 passenger, 4 parasite. TRAFFIC 0/1. SIGHT
// signed delta from base. ROTATION bit 0 enabled, bit 1 explicit type
// override (section is the type). previous is the preceding layer's value.
typedef struct PH_LayerInputV1 {
    uint32_t struct_size,operation;
    int32_t previous;
    void* context;
    int32_t (__cdecl *read)(void*,const char* section,const char* key,int32_t fallback,int32_t boolean);
    const char* section;
} PH_LayerInputV1;
typedef struct PH_TypePlanRulesV1 {
    PhobosTypeRulesV1 base;
    int32_t (__cdecl *type_plan)(const YR_BindSourceV1*,const char*,int32_t /* YR_TECHNO_* */,
        uint32_t /* PH_FACT_* */,PH_TypePlanV1*);
    // Both endpoints must opt in. Return 0/1, otherwise decline transfer.
    int32_t (__cdecl *share)(int32_t carrier_group,int32_t passenger_group);
    // Return 1 for a rate override, 0 for normal decay.
    int32_t (__cdecl *decay)(int32_t key,int32_t ammo,int32_t native_rate,int32_t* rate);
    int32_t (__cdecl *research)(const YR_BindSourceV1*,const char* warhead,int32_t* mode);
    int32_t (__cdecl *display)(const YR_BindSourceV1*,PH_DisplayPlanV1*);
    int32_t (__cdecl *stop_planning)(const YR_BindSourceV1*,int32_t* stop);
    int32_t (__cdecl *layer)(const PH_LayerInputV1*,int32_t* result);
} PH_TypePlanRulesV1;
#pragma pack(pop)
