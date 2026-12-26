// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "weather_config.h"
#include "extension.h"

#ifdef __cplusplus
extern "C" {
#endif
#pragma pack(push, 8)

// Synchronous rule-load calls only. All strings and callbacks are borrowed.
// section names a rules type, art_section its resolved art ID (null uses section).
// Global queries ignore these names. Map presence, even an empty override,
// suppresses the rules baseline. Art data never falls through to rules.
typedef struct YR_RuleSourceV1 {
    uint32_t struct_size;
    const YR_SidebarConfigV2* config;
    int32_t (__cdecl *has)(void*, uint32_t, const char*, const char*);
    const char* section;
    const char* art_section;
} YR_RuleSourceV1;

// Supply caller-owned storage and its byte capacity. No pointer is retained.
// 1 = valid fields, 0 = absent or unsupported (output untouched).
// Only set mask bits carry data. Booleans are 0 or 1. List strings are bounded
// comma-separated IDs or numbers for native resolution at type binding.
// Real values are finite doubles; 50% becomes 0.5. Colours are RGB bytes
// represented as three integers. No save or network representation is implied.

enum {
    YR_TRAJECTORY_KIND = 1u << 0,
    YR_TRAJECTORY_GRAVITY = 1u << 1,
    YR_TRAJECTORY_ELEVATION_INACCURACY = 1u << 2,
    YR_TRAJECTORY_AFFECT_GROUND = 1u << 3,
    YR_TRAJECTORY_PASS_THROUGH = 1u << 4,
    YR_TRAJECTORY_BOMBARD_HEIGHT = 1u << 5,
    YR_TRAJECTORY_IGNORE_WATER = 1u << 6,
    YR_TRAJECTORY_SOURCE_COORD = 1u << 7,
    YR_TRAJECTORY_FIRE_MODE = 1u << 8,
    YR_TRAJECTORY_TRACE_MODE = 1u << 9,
    YR_TRAJECTORY_SUBJECT_TO_LAND = 1u << 10,
    YR_TRAJECTORY_SCALE_SCATTER = 1u << 11,
    YR_TRAJECTORY_SCATTER_MIN = 1u << 12,
    YR_TRAJECTORY_SCATTER_MAX = 1u << 13,
    YR_TRAJECTORY_CLUSTER_MIN = 1u << 14,
    YR_TRAJECTORY_CLUSTER_MAX = 1u << 15,
    YR_TRAJECTORY_Z_ADJUST = 1u << 16,
};
typedef struct YR_TrajectoryDataV1 {
    uint32_t present;
    char kind[96]; // Trajectory
    double gravity; // Gravity
    int32_t elevation_inaccuracy; // Arcing.AllowElevationInaccuracy
    int32_t affect_ground; // Shrapnel.AffectsGround
    int32_t pass_through; // Trajectory.Straight.PassThrough
    double bombard_height; // Trajectory.Bombard.Height
    int32_t ignore_water; // Trajectory.Missile.IgnoreWaterSurface
    char source_coord[512]; // Trajectory.Engrave.SourceCoord
    char fire_mode[96]; // Trajectory.Parabola.OpenFireMode
    char trace_mode[96]; // Trajectory.Tracing.TraceMode
    int32_t subject_to_land; // SubjectToLand
    int32_t scale_scatter; // BallisticScatter.IncreaseByRange
    double scatter_min; // BallisticScatter.Min
    double scatter_max; // BallisticScatter.Max
    double cluster_min; // ClusterScatter.Min
    double cluster_max; // ClusterScatter.Max
    int32_t z_adjust; // ZAdjust
} YR_TrajectoryDataV1;

enum {
    YR_PAYLOAD_LIFETIME = 1u << 0,
    YR_PAYLOAD_PASS_DETONATE = 1u << 1,
    YR_PAYLOAD_WARHEAD = 1u << 2,
    YR_PAYLOAD_DAMAGE = 1u << 3,
    YR_PAYLOAD_INTERVAL = 1u << 4,
    YR_PAYLOAD_INITIAL_DELAY = 1u << 5,
    YR_PAYLOAD_LOCAL = 1u << 6,
    YR_PAYLOAD_DISPERSE_COORD = 1u << 7,
    YR_PAYLOAD_WEAPONS = 1u << 8,
    YR_PAYLOAD_BURSTS = 1u << 9,
    YR_PAYLOAD_DELAYS = 1u << 10,
    YR_PAYLOAD_RETARGET_INTERVAL = 1u << 11,
    YR_PAYLOAD_RETARGET_RADIUS = 1u << 12,
    YR_PAYLOAD_RETARGET_HOUSES = 1u << 13,
    YR_PAYLOAD_AA_ONLY = 1u << 14, // effective true, AA projectiles only
};
typedef struct YR_ProjectilePayloadDataV1 {
    uint32_t present;
    int32_t lifetime; // LifeDuration
    int32_t pass_detonate; // PassDetonate
    char warhead[96]; // PassDetonateWarhead
    int32_t damage; // PassDetonateDamage
    int32_t interval; // PassDetonateDelay
    int32_t initial_delay; // PassDetonateInitialDelay
    int32_t local; // PassDetonateLocal
    int32_t disperse_coord; // UseDisperseCoord
    char weapons[512]; // DisperseWeapons
    char bursts[512]; // DisperseBursts
    char delays[512]; // DisperseDelays
    int32_t retarget_interval; // RetargetInterval
    double retarget_radius; // RetargetRadius
    char retarget_houses[512]; // RetargetHouses
} YR_ProjectilePayloadDataV1;
// Optional payload tail. The existing callback receives &base and the full
// writable byte count. Providers must still serve callers with only the base.
typedef struct YR_ProjectileTravelV1 {
    YR_ProjectilePayloadDataV1 base;
    uint32_t travel_bytes;
    int32_t capacity, impacts, radius, damage;
    int32_t direct, medial, allies, flight, sphere, vehicles, buildings;
    double attenuation, edge;
    char warhead[96];
} YR_ProjectileTravelV1;

enum {
    YR_DELIVERY_USE_WEEDS = 1u << 0,
    YR_DELIVERY_AMOUNT = 1u << 1,
    YR_DELIVERY_STORAGE_TIMER = 1u << 2,
    YR_DELIVERY_READINESS = 1u << 3,
    YR_DELIVERY_TYPES = 1u << 4,
    YR_DELIVERY_IDS = 1u << 5,
    YR_DELIVERY_NEXT = 1u << 6,
    YR_DELIVERY_REAL_LAUNCH = 1u << 7,
    YR_DELIVERY_IGNORE_INHIBITORS = 1u << 8,
    YR_DELIVERY_IGNORE_DESIGNATORS = 1u << 9,
    YR_DELIVERY_MIN_RANGE = 1u << 10,
    YR_DELIVERY_MAX_RANGE = 1u << 11,
    YR_DELIVERY_DESIGNATORS = 1u << 12,
    YR_DELIVERY_INHIBITORS = 1u << 13,
};
typedef struct YR_SuperDeliveryDataV1 {
    uint32_t present;
    int32_t use_weeds; // UseWeeds
    int32_t amount; // UseWeeds.Amount
    int32_t storage_timer; // UseWeeds.StorageTimer
    double readiness; // UseWeeds.ReadinessAnimationPercentage
    char types[512]; // LimboDelivery.Types
    char ids[512]; // LimboDelivery.IDs
    char next[512]; // SW.Next
    int32_t real_launch; // SW.Next.RealLaunch
    int32_t ignore_inhibitors; // SW.Next.IgnoreInhibitors
    int32_t ignore_designators; // SW.Next.IgnoreDesignators
    double min_range; // SW.RangeMinimum
    double max_range; // SW.RangeMaximum
    char designators[512]; // SW.Designators
    char inhibitors[512]; // SW.Inhibitors
} YR_SuperDeliveryDataV1;

enum {
    YR_SCENARIO_KEEP_BUILDINGS = 1u << 0,
    YR_SCENARIO_FIRE_SALE = 1u << 1,
    YR_SCENARIO_DESTROY_ORE = 1u << 2,
    YR_SCENARIO_IGNORE_TARGET = 1u << 3,
    YR_SCENARIO_INSTANT_INVISIBLE = 1u << 4,
    YR_SCENARIO_VEIN_WARHEAD = 1u << 5,
    YR_SCENARIO_BATTLE_ADVANTAGE = 1u << 6,
    YR_SCENARIO_SHRAPNEL_GROUND = 1u << 7,
    YR_SCENARIO_KEEP_DEFENSES = 1u << 8,
    YR_SCENARIO_KEEP_INFANTRY = 1u << 9,
    YR_SCENARIO_KEEP_UNITS = 1u << 10,
    YR_SCENARIO_KEEP_AIRCRAFT = 1u << 11,
    YR_SCENARIO_FIRE_SALE_DELAY = 1u << 12,
    YR_SCENARIO_GATHER_MCV = 1u << 13,
};
typedef struct YR_ScenarioRulesDataV1 {
    uint32_t present;
    int32_t keep_buildings; // KeepAlive.Buildings
    int32_t fire_sale; // AIFireSale
    int32_t destroy_ore; // AnimCraterDestroyTiberium
    int32_t ignore_target; // AmbientDamage.IgnoreTarget
    int32_t instant_invisible; // InvisoLatencyFix
    char vein_warhead[96]; // VeinholeWarhead
    int32_t battle_advantage; // BattleAdvantage.Enabled
    int32_t shrapnel_ground; // Shrapnel.AffectsGround
    // Optional 32-bit booleans after the original 128-byte prefix. Publish
    // only fields fully inside the caller's capacity. Absent preserves native.
    int32_t keep_defenses,keep_infantry,keep_units,keep_aircraft;
    int32_t fire_sale_delay,gather_mcv; // optional: frames; GatherWhenMCVDeploy boolean
} YR_ScenarioRulesDataV1;

enum {
    YR_TERRAIN_ANIMATION_LENGTH = 1u << 0,
    YR_TERRAIN_RESOURCE_TYPE = 1u << 1,
    YR_TERRAIN_RESOURCE_RANGE = 1u << 2,
    YR_TERRAIN_DESTROY_ANIM = 1u << 3,
    YR_TERRAIN_DESTROY_SOUND = 1u << 4,
    YR_TERRAIN_RADAR = 1u << 5,
    YR_TERRAIN_PALETTE = 1u << 6,
    YR_TERRAIN_PALETTE_REMAP = 1u << 7,
};
typedef struct YR_TerrainRulesDataV1 {
    uint32_t present;
    int32_t animation_length; // AnimationLength
    int32_t resource_type; // SpawnsTiberium.Type
    int32_t resource_range; // SpawnsTiberium.Range
    char destroy_anim[512]; // DestroyAnim
    char destroy_sound[96]; // DestroySound
    int32_t radar[3]; // MinimapColor
    char palette[96]; // Palette
    int32_t palette_remap; // PaletteRemap
} YR_TerrainRulesDataV1;

enum {
    YR_OVERLAY_Z_ADJUST = 1u << 0,
    YR_OVERLAY_PALETTE = 1u << 1,
    YR_OVERLAY_PALETTE_REMAP = 1u << 2,
    YR_OVERLAY_IGNORE_MOUSE = 1u << 3,
};
typedef struct YR_OverlayRulesDataV1 {
    uint32_t present;
    int32_t z_adjust; // ZAdjust
    char palette[96]; // Palette
    int32_t palette_remap; // PaletteRemap
    int32_t ignore_mouse; // IgnoredByMouse
} YR_OverlayRulesDataV1;

enum {
    YR_BASE_RULES_PLANNER = 1u << 0,
    YR_BASE_RULES_EXPAND = 1u << 1,
    YR_BASE_RULES_EXPANSION_BUDGET = 1u << 2,
    YR_BASE_RULES_PLACEMENT_TIMEOUT = 1u << 3,
    YR_BASE_RULES_RETRY_DELAY = 1u << 4,
    YR_BASE_RULES_REACTIVE_DEFENSE = 1u << 5,
    YR_BASE_RULES_AUTO_DEPLOY = 1u << 6,
    YR_BASE_RULES_REBUILD = 1u << 7,
    YR_BASE_RULES_ENHANCERS = 1u << 8,
    YR_BASE_RULES_ADJACENT_MAX = 1u << 9,
    YR_BASE_RULES_DOCK_GATE = 1u << 10,
};
typedef struct YR_BaseRulesDataV1 {
    uint32_t present;
    int32_t planner; // AI.BuildingPlanner
    int32_t expand; // AI.BuildingPlanner.Expand
    int32_t expansion_budget; // AI.BuildingPlanner.ExpansionBudget
    int32_t placement_timeout; // AI.BuildingPlanner.PlacementTimeout
    int32_t retry_delay; // AI.BuildingPlanner.ExpansionRetryDelay
    int32_t reactive_defense; // AI.ReactiveDefense
    int32_t auto_deploy; // AIAutoDeployMCV
    int32_t rebuild; // AI.BasePlan.Rebuild
    int32_t enhancers; // AI.Power.AffectedByEnhancers
    int32_t adjacent_max; // AIAdjacentMax
    int32_t dock_gate; // AI.AircraftDockGate
} YR_BaseRulesDataV1;
// Optional base_rules output extension. Both names belong to [AI].
enum { YR_BASE_RULES_SELL_HEALTH=1u<<11, YR_BASE_RULES_ASSISTED=1u<<12,
    YR_BASE_RULES_SPAWN_BIAS=1u<<13, YR_BASE_RULES_FORBID_YARD=1u<<14,
    YR_BASE_RULES_NODE_WALLS=1u<<15, YR_BASE_RULES_CLEAN_WALL=1u<<16 };
typedef struct YR_BaseSiegeRulesV1 {
    YR_BaseRulesDataV1 base;
    int32_t assisted, sell_health_percent;
    int32_t spawn_bias,forbid_yard,node_walls,clean_wall; // optional [AI] booleans
} YR_BaseSiegeRulesV1;

enum {
    YR_TASK_BUDGET_ARBITRATION = 1u << 0,
    YR_TASK_BUDGET_DIAGNOSTICS = 1u << 1,
    YR_TASK_BUDGET_INTERVAL = 1u << 2,
    YR_TASK_BUDGET_CANDIDATES = 1u << 3,
    YR_TASK_BUDGET_SUBMIT = 1u << 4,
    YR_TASK_BUDGET_FACTORIES = 1u << 5,
    YR_TASK_BUDGET_RESERVE = 1u << 6,
    YR_TASK_BUDGET_AGE_STEP = 1u << 7,
    YR_TASK_BUDGET_AGE_LIMIT = 1u << 8,
};
typedef struct YR_TaskBudgetDataV1 {
    uint32_t present;
    int32_t arbitration; // AI.System.Arbitration
    int32_t diagnostics; // AI.System.Diagnostics
    int32_t interval; // AI.System.Arbitration.Interval
    int32_t candidates; // AI.System.Arbitration.CandidateBudget
    int32_t submit; // AI.System.Arbitration.SubmitBudget
    int32_t factories; // AI.System.Arbitration.FactoryBudget
    int32_t reserve; // AI.System.ReserveMoney
    int32_t age_step; // AI.System.Arbitration.AgeStep
    int32_t age_limit; // AI.System.Arbitration.AgeLimit
} YR_TaskBudgetDataV1;

enum {
    YR_SUPPORT_RULES_SUPPORT = 1u << 0,
    YR_SUPPORT_RULES_RETARGET = 1u << 1,
    YR_SUPPORT_RULES_CAPTURE_RAIDS = 1u << 2,
    YR_SUPPORT_RULES_MAP_ADAPTATION = 1u << 3,
    YR_SUPPORT_RULES_GARRISON = 1u << 4,
    YR_SUPPORT_RULES_INTERVAL = 1u << 5,
    YR_SUPPORT_RULES_SCAN_BUDGET = 1u << 6,
    YR_SUPPORT_RULES_PAIR_BUDGET = 1u << 7,
    YR_SUPPORT_RULES_ORDER_BUDGET = 1u << 8,
    YR_SUPPORT_RULES_RADIUS = 1u << 9,
    YR_SUPPORT_RULES_CHASE_RADIUS = 1u << 10,
    YR_SUPPORT_RULES_QUIET_FRAMES = 1u << 11,
    YR_SUPPORT_RULES_MAX_DURATION = 1u << 12,
    YR_SUPPORT_RULES_RESPONDERS = 1u << 13,
};
typedef struct YR_SupportRulesDataV1 {
    uint32_t present;
    int32_t support; // AI.System.Support
    int32_t retarget; // AI.Retarget
    int32_t capture_raids; // AI.Strategy.CaptureRaids
    int32_t map_adaptation; // AI.MapAdaptation
    int32_t garrison; // AI.GarrisonDefense
    int32_t interval; // AI.System.Support.Interval
    int32_t scan_budget; // AI.System.Support.ScanBudget
    int32_t pair_budget; // AI.System.Support.PairBudget
    int32_t order_budget; // AI.System.Support.OrderBudget
    int32_t radius; // AI.System.Support.Radius
    int32_t chase_radius; // AI.System.Support.ChaseRadius
    int32_t quiet_frames; // AI.System.Support.QuietFrames
    int32_t max_duration; // AI.System.Support.MaxDuration
    int32_t responders; // AI.System.Support.Responders
} YR_SupportRulesDataV1;

enum {
    YR_TYPE_ART_YELLOW = 1u << 0,
    YR_TYPE_ART_RED = 1u << 1,
    YR_TYPE_ART_INSIGNIA_FRAMES = 1u << 2,
    YR_TYPE_ART_VOXEL_SCALE = 1u << 3,
    YR_TYPE_ART_SHP_SCALE = 1u << 4,
    YR_TYPE_ART_SHADOW_INDICES = 1u << 5,
};
typedef struct YR_TechnoArtDataV1 {
    uint32_t present;
    char yellow[96]; // Image.ConditionYellow
    char red[96]; // Image.ConditionRed
    char insignia_frames[512]; // InsigniaFrames
    double voxel_scale; // Voxel.Scale
    double shp_scale; // SHP.Scale
    char shadow_indices[512]; // ShadowIndices
} YR_TechnoArtDataV1;

enum {
    YR_ANIMATION_X_OFFSET = 1u << 0,
    YR_ANIMATION_OBJECT_LAYER = 1u << 1,
    YR_ANIMATION_EXPLODE_WATER = 1u << 2,
    YR_ANIMATION_DAMAGE_DELAY = 1u << 3,
    YR_ANIMATION_VISIBLE_TO = 1u << 4,
    YR_ANIMATION_OBSERVER = 1u << 5,
};
typedef struct YR_AnimationRulesDataV1 {
    uint32_t present;
    int32_t x_offset; // XDrawOffset
    int32_t object_layer; // Layer.UseObjectLayer
    int32_t explode_water; // ExplodeOnWater
    int32_t damage_delay; // Damage.Delay
    char visible_to[512]; // VisibleTo
    int32_t observer; // VisibleToObserver
} YR_AnimationRulesDataV1;

enum {
    YR_PARTICLE_ADJUST_ROTATION = 1u << 0,
    YR_PARTICLE_DRIFT_SPEED = 1u << 1,
    YR_PARTICLE_TRAILS = 1u << 2,
};
typedef struct YR_ParticleRulesDataV1 {
    uint32_t present;
    int32_t adjust_rotation; // AdjustTargetCoordsOnRotation
    int32_t drift_speed; // Gas.MaxDriftSpeed
    char trails[512]; // LaserTrail.Types
} YR_ParticleRulesDataV1;

enum {
    YR_BEAM_RADIUS = 1u << 0,
    YR_BEAM_RESET_SEQUENCE = 1u << 1,
    YR_BEAM_ARCS = 1u << 2,
    YR_BEAM_BOLT_Z = 1u << 3,
    YR_BEAM_LASER_Z = 1u << 4,
    YR_BEAM_SINGLE_COLOR = 1u << 5,
    YR_BEAM_LASER_UPDATE = 1u << 6,
    YR_BEAM_STOP_CONVERT = 1u << 7,
    YR_BEAM_ANIM_UPDATE = 1u << 8, // effective Anim.Update with AudioVisual fallback
    // Building EBolt only. Preserve a positive starting depth before
    // adding BOLT_Z once. Absent means clamp to zero as in the engine.
    YR_BEAM_UNCLAMP_BOLT = 1u << 9,
};
typedef struct YR_BeamRulesDataV1 {
    uint32_t present;
    double radius; // DiskLaser.Radius
    int32_t reset_sequence; // FireOnce.ResetSequence
    int32_t arcs; // Bolt.Arcs
    int32_t bolt_z; // EBoltZAdjust
    int32_t laser_z; // LaserZAdjust
    int32_t single_color; // IsSingleColor
    char laser_update[96]; // LaserPositionUpdate
    int32_t stop_convert; // LaserPositionUpdate.StopOnFirerConvert
} YR_BeamRulesDataV1;

enum {
    YR_AUDIO_PICKUP = 1u << 0,
    YR_AUDIO_DISABLE_DAMAGE = 1u << 1,
    YR_AUDIO_GRINDER = 1u << 2,
    YR_AUDIO_SOLD = 1u << 3,
    YR_AUDIO_COMBAT_ALERT = 1u << 4,
};
typedef struct YR_AudioRulesDataV1 {
    uint32_t present;
    char pickup[96]; // VoicePickup
    int32_t disable_damage; // DisableDamageSound
    char grinder[96]; // VoiceEnterGrinder
    char sold[96]; // EVA.Sold
    int32_t combat_alert; // CombatAlert
} YR_AudioRulesDataV1;

enum {
    YR_SCENE_LIGHT_FIX = 1u << 0,
    YR_SCENE_SPARKLE_DELAY = 1u << 1,
    YR_SCENE_GLOBAL_VOICE = 1u << 2,
    YR_SCENE_TURRET_SHADOW = 1u << 3,
    YR_SCENE_COLOR_RGB8 = 1u << 4,
    YR_SCENE_PARTICLE_FLASH = 1u << 5,
    YR_SCENE_RAIN = 1u << 6,
    YR_SCENE_SNOW = 1u << 7,
    YR_SCENE_FIRE = 1u << 8,
    YR_SCENE_THUNDER = 1u << 9,
    YR_SCENE_CLOUD_MODE = 1u << 10,
    YR_SCENE_RAIN_SOUND = 1u << 11,
    YR_SCENE_SNOW_SOUND = 1u << 12,
    YR_SCENE_GAME_TIME = 1u << 13,
    YR_SCENE_WEATHER_CONFIG = 1u << 14,
    YR_SCENE_WEATHER_DETAIL = 1u << 15,
};
typedef struct YR_SceneRulesDataV1 {
    uint32_t present;
    int32_t light_fix; // LightConvert.AutoFix
    int32_t sparkle_delay; // ChronoSparkleDisplayDelay
    int32_t global_voice; // IsVoiceCreatedGlobal
    int32_t turret_shadow; // DrawTurretShadow
    int32_t color_rgb8; // ColorAddUse8BitRGB
    int32_t particle_flash; // WarheadParticleAlphaImageIsLightFlash
    int32_t rain; // Rain
    int32_t snow; // Snow
    int32_t fire; // Fire
    int32_t thunder; // Thunder
    int32_t cloud_mode; // CloudMode
    char rain_sound[96]; // RainSound
    char snow_sound[96]; // SnowSound
    int32_t game_time,game_time_opacity; // optional tail, GAME_TIME
    int32_t rain_volume,snow_volume,rain_sound_enable,snow_sound_enable;
    int32_t cloud_opacity,thunder_flash,thunder_bolt,thunder_volume,thunder_min,thunder_max;
    uint32_t rain_color,snow_color,thunder_color;
    char thunder_sound[512]; // comma separated sound.ini entries; local selection only
    YR_WeatherDetailV1 weather;
} YR_SceneRulesDataV1;

#define YR_PROJECTILE_RULES_SERVICE "yr.projectile.rules"
typedef struct YR_ProjectileRulesV1 {
    uint32_t struct_size, semantics;
    int32_t (__cdecl *trajectory)(const YR_RuleSourceV1*, YR_TrajectoryDataV1*, uint32_t);
    int32_t (__cdecl *payload)(const YR_RuleSourceV1*, YR_ProjectilePayloadDataV1*, uint32_t);
} YR_ProjectileRulesV1;

#define YR_SUPER_RULES_SERVICE "yr.super.rules"
enum { YR_LIMBO_KILL_MAX_GROUPS = 512 };
// Owned snapshot; first ID wins; missing/negative counts use INT32_MAX, zero skips.
// House bits follow Owner=1, Allies=2, Enemies=4, Neutral=8 (legacy targeting).
typedef struct YR_LimboKillDataV1 {
    uint32_t present, affects_house, count;
    int32_t groups[YR_LIMBO_KILL_MAX_GROUPS], amounts[YR_LIMBO_KILL_MAX_GROUPS];
} YR_LimboKillDataV1;
typedef struct YR_SuperRulesV1 {
    uint32_t struct_size, semantics;
    int32_t (__cdecl *delivery)(const YR_RuleSourceV1*, YR_SuperDeliveryDataV1*, uint32_t);
    int32_t (__cdecl *limbo_kill)(const YR_RuleSourceV1*, YR_LimboKillDataV1*, uint32_t);
    // Optional. Evaluate current relations once per house on successful launch.
    int32_t (__cdecl *accepts)(uint32_t mask,int32_t same,int32_t allied,int32_t neutral);
    int32_t (__cdecl *keep_empty)(const char* key);
} YR_SuperRulesV1;

#define YR_WORLD_RULES_SERVICE "yr.world.rules"
typedef struct YR_WorldRulesV1 {
    uint32_t struct_size, semantics;
    int32_t (__cdecl *scenario)(const YR_RuleSourceV1*, YR_ScenarioRulesDataV1*, uint32_t);
    int32_t (__cdecl *terrain)(const YR_RuleSourceV1*, YR_TerrainRulesDataV1*, uint32_t);
    int32_t (__cdecl *overlay)(const YR_RuleSourceV1*, YR_OverlayRulesDataV1*, uint32_t);
} YR_WorldRulesV1;

#define YR_AI_PLANNING_SERVICE "yr.ai.planning"
typedef struct YR_AIPlanningV1 {
    uint32_t struct_size, semantics;
    int32_t (__cdecl *base_rules)(const YR_RuleSourceV1*, YR_BaseRulesDataV1*, uint32_t);
    int32_t (__cdecl *task_budget)(const YR_RuleSourceV1*, YR_TaskBudgetDataV1*, uint32_t);
    int32_t (__cdecl *support_rules)(const YR_RuleSourceV1*, YR_SupportRulesDataV1*, uint32_t);
} YR_AIPlanningV1;

// Offline planning only. A sorted, non-overlapping run of local cells
// [x,end) at row y. The host validates all bounds before calling.
typedef struct YR_PlotSpanV1 {
    int32_t y,x,end;
} YR_PlotSpanV1;
typedef struct YR_PlotV1 {
    int32_t x,y,width,height,bib; // dimensions 1..64, height already includes any bib
    uint32_t count; // <=4096. Zero with null spans means a solid rectangle.
    const YR_PlotSpanV1* spans;
} YR_PlotV1;
typedef struct YR_AIPlacementV1 {
    YR_AIPlanningV1 base;
    // Borrow both views for this call only. Ordered by (y,x), bib is 0/1.
    // Ask only for overlapping bounds with at least one nonrectangular
    // footprint. Apply the 0..4 cell gap once. 0 separate, 1 overlap,
    // otherwise keep the rectangle result. Never bypass native legality.
    int32_t (__cdecl *overlap)(const YR_PlotV1* candidate, const YR_PlotV1* reserved, int32_t gap);
} YR_AIPlacementV1;

#define YR_ART_RULES_SERVICE "yr.art.rules"
typedef struct YR_ArtRulesV1 {
    uint32_t struct_size, semantics;
    int32_t (__cdecl *type_art)(const YR_RuleSourceV1*, YR_TechnoArtDataV1*, uint32_t);
    int32_t (__cdecl *animation)(const YR_RuleSourceV1*, YR_AnimationRulesDataV1*, uint32_t);
    int32_t (__cdecl *particle)(const YR_RuleSourceV1*, YR_ParticleRulesDataV1*, uint32_t);
    int32_t (__cdecl *beam)(const YR_RuleSourceV1*, YR_BeamRulesDataV1*, uint32_t);
    int32_t (__cdecl *audio)(const YR_RuleSourceV1*, YR_AudioRulesDataV1*, uint32_t);
    int32_t (__cdecl *scene)(const YR_RuleSourceV1*, YR_SceneRulesDataV1*, uint32_t);
} YR_ArtRulesV1;

#pragma pack(pop)
#ifdef __cplusplus
}
#endif
