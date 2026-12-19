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

// P14
typedef struct PH_FactoryRulesV1 {
    uint32_t present;
    char barracks_exit_cell[128]; // bit 0  BarracksExitCell
    uint32_t exclude_from_multiple_factory_bonus; // bit 1  ExcludeFromMultipleFactoryBonus
    int32_t factory_plant_max_count; // bit 2  FactoryPlant.MaxCount
} PH_FactoryRulesV1;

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

// V12
typedef struct PH_EntryStyleV1 {
    uint32_t present;
    uint32_t unique_techno; // bit 0  UniqueTechno
    uint32_t low_selection_priority; // bit 1  LowSelectionPriority
} PH_EntryStyleV1;

typedef struct PhobosShieldRulesV1 {
    YR_ShieldPolicyV1 base;
    int32_t (__cdecl *bind_defense)(const YR_SidebarConfigV2*, const char*, PH_BindDefenseV1* out, uint32_t bytes);
} PhobosShieldRulesV1;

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
} PhobosTypeRulesV1;
#pragma pack(pop)
