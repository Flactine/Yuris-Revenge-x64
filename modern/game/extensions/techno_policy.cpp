// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "geometry.h"
#include "techno_policy.h"
#include "sea_coverage.h"
#include "ordered_layers.h"
#include "observation_runtime.h"
#include "drop_crate.h"
#include "yrpp_b2_access.h"
#include "yrpp_b2_followup_access.h"
#include "yrpp_b2_build.h"
#include "build_limits.h"
#include "map_rules.h"
#include "ai_conditions.h"
#include "script_lists.h"
#include "service_lookup.h"
#include "game/recording_rules.h"
#include "game/spawn.h"
#include "persistence/policy_block.h"
#include "session.h"
#include "infatype.h"
#include "unittype.h"
#include "airctype.h"
#include "builtype.h"
#include "building.h"
#include "partsys.h"
#include "rules.h"
#include "_rules.h"
#include "voc.h"
#include "game/engine_combat.h"
#include "game/ecs/ammunition.h"
#include "warhead.h"
#include "_warhead.h"
#include "weapon.h"
#include "_weapon.h"
#include "techno.h"
#include "house.h"
#include "houstype.h"
#include "game/common_counts.h"
#include "globals.h"
#include <cstddef>
#include <unordered_map>
#include <vector>

#include "yrpp_b3_delay.inc"
namespace GameExtensions {
namespace {
struct Entry {
    int id;
    unsigned flags;
    uint32_t crateRerollBits;
    int32_t engineerRepairAmount;
    int32_t repairedSound;
    uint32_t powerPlantDamageBits;
};
struct Catalog {
    std::vector<Entry> types[4];
    struct WarheadEntry {
        const WarheadTypeClass* type;
        unsigned flags;
    };
    std::vector<WarheadEntry> warheads;
    std::unordered_map<const WarheadTypeClass*, unsigned> warheadFlags;
    struct WeaponEntry {
        const WeaponTypeClass* type;
        unsigned flags;
    };
    std::vector<WeaponEntry> weapons;
    std::unordered_map<const WeaponTypeClass*, unsigned> weaponFlags;
    TechnoRuleSummary summary{};
    uint64_t revision{};
    uint32_t globalFlags{};
    int32_t crateVehicleCap{}, freeMcvCreditsThreshold{};
    int32_t adjacentWallDamage{};
    bool building{}, ready{}, network{}, confirmed{}, playback{}, crates{}, globalPending{};
    bool warheadsDone{}, warheadsValid{true}, weaponsDone{}, weaponsValid{true}, typesValid{true};
    bool engineerSimulation{}, engineerRepair{};
    bool factoryPlantPower{}, orePurifierPower{};
    bool powerPlantDamage{};
};
constexpr uint32_t policyPrefix = offsetof(PhobosTechnoPolicyV1, configure_global);
constexpr uint32_t globalPrefix = offsetof(PhobosTechnoPolicyV1, configure_warhead);
constexpr uint32_t warheadPrefix = offsetof(PhobosTechnoPolicyV1, configure_crates);
constexpr uint32_t cratesPrefix = offsetof(PhobosTechnoPolicyV1, configure_weapon);
constexpr uint32_t weaponPrefix = offsetof(PhobosTechnoPolicyV1, configure_timers);
constexpr uint32_t timerPrefix = offsetof(PhobosTechnoPolicyV1, configure_crate_reroll);
constexpr uint32_t rerollPrefix = offsetof(PhobosTechnoPolicyV1, configure_wall_damage);
constexpr uint32_t wallDamagePrefix = offsetof(PhobosTechnoPolicyV1, configure_engineer_repair);
constexpr uint32_t engineerRepairPrefix = offsetof(PhobosTechnoPolicyV1, capabilities);
constexpr uint32_t capabilitiesPrefix = offsetof(PhobosTechnoPolicyV1, configure_power_plant_damage);
constexpr uint32_t powerPlantDamagePrefix = sizeof(PhobosTechnoPolicyV1);
constexpr uint32_t timerValues = PH_NO_REARM_UNDER_EMP | PH_NO_REARM_TEMPORAL |
    PH_NO_RELOAD_UNDER_EMP | PH_NO_RELOAD_TEMPORAL;
constexpr uint32_t timerFlags = timerValues | PH_NO_REARM_UNDER_EMP_SET | PH_NO_REARM_TEMPORAL_SET |
    PH_NO_RELOAD_UNDER_EMP_SET | PH_NO_RELOAD_TEMPORAL_SET;
static_assert(policyPrefix == 16 && globalPrefix == 24 && warheadPrefix == 32 &&
    cratesPrefix == 40 && weaponPrefix == 48 && timerPrefix == 56 &&
    rerollPrefix == 64 && wallDamagePrefix == 72 && engineerRepairPrefix == 80 &&
    capabilitiesPrefix == 88 && powerPlantDamagePrefix == 96);
Catalog rules;
bool Current() noexcept
{
    return rules.ready && rules.revision == GameModule().ServiceRevision();
}

bool Enabled() noexcept
{
    if (!Current()) return false;
    if (rules.network) return rules.confirmed && Session.Type == GAME_IPX && !Session.Play;
    if (Session.Type != GAME_NORMAL && Session.Type != GAME_SKIRMISH) return false;
    if (Session.Play || rules.playback) return Session.Play && rules.playback && YR::Recording::Accept(rules.summary);
    return !Session.Record || YR::Recording::Capturing();
}
constexpr uint32_t supported = PH_NO_MANUAL_MOVE | PH_NO_MANUAL_EJECT | PH_NO_AUTO_FIRE_AI |
    PH_DEPLOY_SKIP_PASSENGER_UNLOAD | PH_DEPLOY_NO_PASSENGER |
    PH_APPROACH_STOP_IN_RANGE | PH_APPROACH_STOP_IN_RANGE_SET | timerValues;
constexpr uint32_t aircraftLoaner = PH_AIRCRAFT_IS_A_LOANER_SET | PH_AIRCRAFT_IS_A_LOANER;
constexpr uint32_t autoTargetOwnPosition = PH_AUTO_TARGET_OWN_POSITION | PH_AUTO_TARGET_OWN_POSITION_SELF;
constexpr uint32_t facilityPowerFlags = PH_FACTORY_PLANT_POWERED | PH_ORE_PURIFIER_POWERED;
constexpr uint32_t buildingPolicyFlags = facilityPowerFlags | PH_CLONING_POWERED_OFF |
    PH_POWER_PLANT_DAMAGE_FACTOR;
constexpr uint32_t acceptedTypeFlags = supported | PH_IGNORE_FOR_BASE_CENTER | aircraftLoaner |
    autoTargetOwnPosition | PH_RATE_DOWN_RESET | buildingPolicyFlags;
constexpr uint32_t globalFeatures = PH_ALLOW_DEPLOY_CONTROLLED_MCV |
    PH_DISABLE_OVEROPTIMIZATION |
    PH_ATTACK_MOVE_IGNORE_WEAPON_CHECK | PH_APPROACH_STOP_IN_RANGE |
    PH_BERZERK_TARGETING | PH_BERZERK_TARGETING_MASK | PH_CRATE_ONLY_ON_LAND |
    PH_HEAL_BASE_NO_SCATTER | PH_CRATE_OPTIONS | PH_FREE_MCV | timerValues |
    PH_BUILDING_WAYPOINTS | PH_ADJACENT_WALL_DAMAGE;

uint32_t CanonicalGlobal(uint32_t flags) noexcept
{
    flags &= globalFeatures;
    if (!(flags & PH_CRATE_OPTIONS))
        flags &= ~uint32_t(PH_FREE_MCV);
    if (!(flags & PH_BERZERK_TARGETING))
        return flags & ~uint32_t(PH_BERZERK_TARGETING_MASK);
    if (((flags & PH_BERZERK_TARGETING_MASK) >> PH_BERZERK_TARGETING_SHIFT) == 15u)
        flags &= ~uint32_t(PH_BERZERK_TARGETING | PH_BERZERK_TARGETING_MASK);
    return flags;
}

bool CanonicalPowerPlantDamage(uint32_t bits) noexcept
{
    float factor{};
    memcpy(&factor,&bits,sizeof(factor));
    return std::isfinite(factor) && factor != 1.0f && !(factor == 0.0f && std::signbit(factor));
}

const PhobosTechnoPolicyV1* Api()
{
    static uint64_t revision{};
    static PhobosTechnoPolicyV1 table{};
    auto& module = GameModule();
    if (revision != module.ServiceRevision()) {
        revision = module.ServiceRevision();
        table = {};
        const auto* api = static_cast<const PhobosTechnoPolicyV1*>(
            module.FindService(PH_TECHNO_POLICY_SERVICE,1,policyPrefix));
        if (api && api->struct_size >= policyPrefix) {
            table = {};
            table.struct_size = policyPrefix;
            table.semantics = api->semantics;
            table.configure_type = api->configure_type;
            if (api->struct_size >= globalPrefix &&
                module.FindService(PH_TECHNO_POLICY_SERVICE,1,globalPrefix) == api) {
                table.struct_size = globalPrefix;
                table.configure_global = api->configure_global;
            }
            if (api->struct_size >= warheadPrefix &&
                module.FindService(PH_TECHNO_POLICY_SERVICE,1,warheadPrefix) == api) {
                table.struct_size = warheadPrefix;
                table.configure_warhead = api->configure_warhead;
            }
            if (table.configure_warhead && api->struct_size >= cratesPrefix &&
                module.FindService(PH_TECHNO_POLICY_SERVICE,1,cratesPrefix) == api) {
                table.struct_size = cratesPrefix;
                table.configure_crates = api->configure_crates;
            }
            if (table.configure_crates && api->struct_size >= weaponPrefix &&
                module.FindService(PH_TECHNO_POLICY_SERVICE,1,weaponPrefix) == api) {
                table.struct_size = weaponPrefix;
                table.configure_weapon = api->configure_weapon;
            }
            if (table.configure_weapon && api->struct_size >= timerPrefix &&
                module.FindService(PH_TECHNO_POLICY_SERVICE,1,timerPrefix) == api) {
                table.struct_size = timerPrefix;
                table.configure_timers = api->configure_timers;
            }
            if (table.configure_timers && api->struct_size >= rerollPrefix &&
                module.FindService(PH_TECHNO_POLICY_SERVICE,1,rerollPrefix) == api) {
                table.struct_size = rerollPrefix;
                table.configure_crate_reroll = api->configure_crate_reroll;
            }
            if (table.configure_crate_reroll && api->struct_size >= wallDamagePrefix &&
                module.FindService(PH_TECHNO_POLICY_SERVICE,1,wallDamagePrefix) == api) {
                table.struct_size = wallDamagePrefix;
                table.configure_wall_damage = api->configure_wall_damage;
            }
            if (table.configure_wall_damage && api->struct_size >= engineerRepairPrefix &&
                module.FindService(PH_TECHNO_POLICY_SERVICE,1,engineerRepairPrefix) == api) {
                table.struct_size = engineerRepairPrefix;
                table.configure_engineer_repair = api->configure_engineer_repair;
            }
            if (table.configure_engineer_repair && api->struct_size >= capabilitiesPrefix &&
                module.FindService(PH_TECHNO_POLICY_SERVICE,1,capabilitiesPrefix) == api) {
                table.struct_size = capabilitiesPrefix;
                table.capabilities = api->capabilities;
            }
            if (table.configure_engineer_repair && api->struct_size >= powerPlantDamagePrefix &&
                module.FindService(PH_TECHNO_POLICY_SERVICE,1,powerPlantDamagePrefix) == api) {
                table.struct_size = powerPlantDamagePrefix;
                table.configure_power_plant_damage = api->configure_power_plant_damage;
            }
        }
    }
    return table.configure_type ? &table : nullptr;
}

// Do not expose local UIMD/RA2MD, translated strings, player side or art to
// simulation rules. The original reader and its map live only for this pass.
int32_t __cdecl Read(void* context, uint32_t source, const char* section, const char* key,
    char* buffer, uint32_t length)
{
    if (buffer && length) buffer[0] = 0;
    if (source != YR_INI_RULES && source != YR_INI_MAP) return 0;
    const auto& cfg = *static_cast<const YR_SidebarConfigV2*>(context);
    return cfg.read(cfg.context,source,section,key,buffer,length);
}
int32_t __cdecl ResolveSound(const char* name)
{
    return name ? VocClass::FindIndex(name) : -1;
}

// Canonical little-endian bytes, not struct padding, transient object IDs or
// pointers. TechnoTypes order is native registration order for a new match.
void Byte(uint8_t value)
{
    rules.summary.digest = (rules.summary.digest ^ value) * 1099511628211ull;
}
void Word(uint32_t value)
{
    Byte(uint8_t(value)); Byte(uint8_t(value >> 8)); Byte(uint8_t(value >> 16)); Byte(uint8_t(value >> 24));
}
}

namespace TechnoPolicy {
bool Available()
{
    const auto* api = Api();
    return api && api->semantics == 1 && api->configure_type;
}
uint32_t CapabilityMask(uint32_t tableSize, uint32_t advertised) noexcept
{
    if (tableSize < capabilitiesPrefix) return 0;
    uint32_t known = PH_TECHNO_CAP_ENGINEER_REPAIR | PH_TECHNO_CAP_NO_KICK_OUT_PASSENGERS |
        PH_TECHNO_CAP_ALLOW_DAMAGE_ON_SELF | PH_TECHNO_CAP_IGNORE_FOR_BASE_CENTER |
        PH_TECHNO_CAP_TARGETING_OPTIONS | PH_TECHNO_CAP_COMBAT_TARGETING |
        PH_TECHNO_CAP_FACILITY_POWER | PH_TECHNO_CAP_CLONING_POWER;
    if (tableSize >= powerPlantDamagePrefix) known |= PH_TECHNO_CAP_POWER_PLANT_DAMAGE;
    return advertised & known;
}
uint32_t Capabilities()
{
    const auto* api = Api();
    if (!api || api->semantics != 1 || !api->configure_type) return 0;
    uint32_t capabilities = 1u | (api->configure_warhead ? 2u : 0u) | (api->configure_crates ? 4u : 0u) |
        (api->configure_weapon ? 8u : 0u) | (api->configure_timers ? 16u : 0u) |
        (api->configure_crate_reroll ? 32u : 0u) | (api->configure_wall_damage ? 64u : 0u);
    capabilities |= CapabilityMask(api->struct_size,api->capabilities);
    if (!api->configure_power_plant_damage) capabilities &= ~uint32_t(PH_TECHNO_CAP_POWER_PLANT_DAMAGE);
    return capabilities;
}
bool Authorized() noexcept { return Enabled(); }
void Clear() { MapRules::Clear(); rules = {}; }

bool Begin()
{
    if (!Available()) return false;
    if (NativeSave::restoringPolicy && !NativeSave::restoringPolicy->header.semantics) return false;
    rules.network = Session.Type == GAME_IPX && YR::Spawn::NetworkConfig() && !Session.Play;
    if (!rules.network) {
        if (Session.Type != GAME_NORMAL && Session.Type != GAME_SKIRMISH) return false;
        rules.playback = Session.Play;
        if (Session.Play ? !YR::Recording::Preparing() : Session.Record && !YR::Recording::Capturing())
            return false;
    }
    rules.revision = GameModule().ServiceRevision();
    rules.types[YR_TECHNO_INFANTRY].resize(InfantryTypes.Count());
    rules.types[YR_TECHNO_UNIT].resize(UnitTypes.Count());
    rules.types[YR_TECHNO_AIRCRAFT].resize(AircraftTypes.Count());
    rules.types[YR_TECHNO_BUILDING].resize(BuildingTypes.Count());
    rules.summary = {Api()->semantics,0,0,14695981039346656037ull};
    Word(rules.summary.semantics);
    rules.globalFlags = 0;
    rules.crateVehicleCap = 50;
    rules.freeMcvCreditsThreshold = 1500;
    rules.adjacentWallDamage = 200;
    rules.engineerSimulation = false;
    rules.engineerRepair = false;
    rules.factoryPlantPower = false;
    rules.orePurifierPower = false;
    rules.powerPlantDamage = false;
    rules.crates = NativeSave::VariableVersion() >= 20;
    rules.warheads.clear();
    rules.warheadFlags.clear();
    rules.warheadsDone = false;
    rules.warheadsValid = true;
    rules.weapons.clear();
    rules.weaponFlags.clear();
    rules.weaponsDone = false;
    rules.weaponsValid = true;
    rules.typesValid = true;
    rules.building = true;
    rules.globalPending = true;
    return true;
}

void ConfirmNetwork() noexcept
{
    if (Current() && rules.network && Session.Type == GAME_IPX) rules.confirmed = true;
}

void Configure(const YR_SidebarConfigV2& config, const TechnoTypeClass& type)
{
    if (!rules.building) return;
    const auto key = YR::Common::TypeKey::From(type);
    const int slot = key.UnscoredIndex();
    if (slot < 0 || !config.read) return;
    const int kind = slot % 4;
    auto& list = rules.types[kind];
    if (unsigned(key.id) >= list.size()) return;
    auto view = config;
    const YR_SidebarConfigV2 input{"",&view,Read,nullptr};
    const auto* snapshot = NativeSave::restoringPolicy;
    if (rules.globalPending) {
        const auto* api = Api();
        uint32_t feature = snapshot ? snapshot->header.globalFeatures :
            (api->configure_global ? api->configure_global(&input) : 0);
        if (!snapshot) {
            feature &= ~timerValues;
            if (api->configure_timers) feature |= api->configure_timers(&input,-1,nullptr) & timerValues;
            feature = CanonicalGlobal(feature);
        }
        if (!snapshot) {
            PhobosCrateOptionsV1 options{};
            const uint32_t crateFeature = api->configure_crates ? api->configure_crates(&input,&options) : 0;
            if (crateFeature & PH_CRATE_OPTIONS) {
                feature |= PH_CRATE_OPTIONS | (crateFeature & PH_FREE_MCV);
                rules.crateVehicleCap = options.unitCrateVehicleCap;
                rules.freeMcvCreditsThreshold = options.freeMcvCreditsThreshold;
            }
            if (api->configure_wall_damage) {
                PhobosWallDamageV1 wall{};
                if (api->configure_wall_damage(&input,&wall) & PH_ADJACENT_WALL_DAMAGE) {
                    feature |= PH_ADJACENT_WALL_DAMAGE;
                    rules.adjacentWallDamage = wall.adjacentWallDamage;
                }
            }
        } else {
            if (feature & PH_CRATE_OPTIONS) {
                rules.crateVehicleCap = snapshot->header.unitCrateVehicleCap;
                rules.freeMcvCreditsThreshold = snapshot->header.freeMcvCreditsThreshold;
            }
            if (feature & PH_ADJACENT_WALL_DAMAGE)
                rules.adjacentWallDamage = snapshot->header.adjacentWallDamage;
        }
        rules.globalFlags = feature;
        rules.summary.features |= feature & ~uint32_t(PH_DISABLE_OVEROPTIMIZATION);
        Word(feature);
        if (feature & PH_CRATE_OPTIONS) {
            Word(uint32_t(rules.crateVehicleCap));
            Word(uint32_t(rules.freeMcvCreditsThreshold));
        }
        if (feature & PH_ADJACENT_WALL_DAMAGE) Word(uint32_t(rules.adjacentWallDamage));
        rules.globalPending = false;
    }
    auto flags = snapshot ? snapshot->data[snapshot->Offset(kind) + key.id].flags :
        Api()->configure_type(&input,kind,type.Name()) & (acceptedTypeFlags & ~timerFlags);
    if (kind != YR_TECHNO_AIRCRAFT) flags &= ~aircraftLoaner;
    if (kind != YR_TECHNO_BUILDING) flags &= ~buildingPolicyFlags;
    if (!(flags & PH_AUTO_TARGET_OWN_POSITION)) flags &= ~PH_AUTO_TARGET_OWN_POSITION_SELF;
    if (!snapshot && Api()->configure_timers)
        flags |= Api()->configure_timers(&input,kind,type.Name()) & timerFlags;
    if (!snapshot && rules.crates) {
        int drop = -1;
        if (!B2::Crate(B2::Build(),input,type.Name(),drop)) {
            char value[48]{};
            if (input.read(input.context,YR_INI_MAP,type.Name(),"DropCrate",value,sizeof(value)) > 0)
                drop = DropCrate::Parse(value);
            if (drop < 0 && input.read(input.context,YR_INI_RULES,type.Name(),"DropCrate",value,sizeof(value)) > 0)
                drop = DropCrate::Parse(value);
        }
        if (drop >= 0) flags |= unsigned(drop + 1) << NativeSave::DropShift;
    }
    uint32_t crateRerollBits = 0;
    if (kind == YR_TECHNO_UNIT) {
        if (snapshot) {
            if (snapshot->header.unitCrateRerolls) {
                if (snapshot->unitCrateRerollValues.size() != list.size()) return;
                crateRerollBits = snapshot->unitCrateRerollValues[key.id];
                if (crateRerollBits > 0x3f800000u) { rules.typesValid = false; return; }
            }
        } else if (const auto* rerollApi = Api(); rerollApi->configure_crate_reroll) {
            PhobosCrateRerollV1 chance{};
            if ((rerollApi->configure_crate_reroll(&input,type.Name(),&chance) & PH_CRATE_REROLL) &&
                chance.chanceBits <= 0x3f800000u)
                crateRerollBits = chance.chanceBits;
        }
    }
    int32_t engineerRepairAmount = 0;
    int32_t repairedSound = -2;
    uint32_t powerPlantDamageBits = 0;
    if (kind == YR_TECHNO_INFANTRY || kind == YR_TECHNO_BUILDING) {
        if (snapshot) engineerRepairAmount = snapshot->data[snapshot->Offset(kind) + key.id].engineerRepairAmount;
        if (const auto* repairApi = Api(); repairApi->configure_engineer_repair) {
            PhobosEngineerRepairV1 repair{};
            const uint32_t repairFlags = repairApi->configure_engineer_repair(
                &input,kind,type.Name(),ResolveSound,&repair);
            if (!snapshot && (repairFlags & PH_ENGINEER_REPAIR) && repair.amount != 0)
                engineerRepairAmount = repair.amount;
            if (kind == YR_TECHNO_BUILDING && (repairFlags & PH_REPAIRED_SOUND_SET)) {
                if (repair.repairedSound == -1) repairedSound = -1;
                else if (repair.repairedSound >= 0 && repair.repairedSound < VocArray.Count())
                    repairedSound = repair.repairedSound;
            }
        }
        if (engineerRepairAmount != 0) {
            rules.engineerSimulation = rules.engineerRepair = true;
            rules.summary.features |= PH_ENGINEER_REPAIR;
        }
        if (repairedSound != -2) rules.engineerRepair = true;
    }
    if (kind == YR_TECHNO_BUILDING) {
        if (flags & PH_FACTORY_PLANT_POWERED) rules.factoryPlantPower = true;
        if (flags & PH_ORE_PURIFIER_POWERED) rules.orePurifierPower = true;
        if (snapshot) {
            if (snapshot->header.powerPlantDamageFactors) {
                if (snapshot->powerPlantDamageFactors.size() != list.size() ||
                    snapshot->header.powerPlantDamageFactors != list.size()) {
                    rules.typesValid = false;
                    return;
                }
                powerPlantDamageBits = snapshot->powerPlantDamageFactors[key.id];
                if (flags & PH_POWER_PLANT_DAMAGE_FACTOR) {
                    if (!CanonicalPowerPlantDamage(powerPlantDamageBits)) {
                        rules.typesValid = false;
                        return;
                    }
                } else if (powerPlantDamageBits != 0x3f800000u) {
                    rules.typesValid = false;
                    return;
                }
            } else if (flags & PH_POWER_PLANT_DAMAGE_FACTOR) {
                rules.typesValid = false;
                return;
            }
        } else if (flags & PH_POWER_PLANT_DAMAGE_FACTOR) {
            const auto* api = Api();
            PhobosPowerPlantDamageV1 damage{};
            if (api->configure_power_plant_damage &&
                (api->configure_power_plant_damage(&input,type.Name(),&damage) &
                    PH_POWER_PLANT_DAMAGE_FACTOR) &&
                CanonicalPowerPlantDamage(damage.factorBits)) {
                powerPlantDamageBits = damage.factorBits;
            } else {
                flags &= ~uint32_t(PH_POWER_PLANT_DAMAGE_FACTOR);
            }
        }
        if (flags & PH_POWER_PLANT_DAMAGE_FACTOR) rules.powerPlantDamage = true;
    }
    BuildLimits::Register(type,slot);
    list[key.id] = {type.Fetch_ID(),flags,crateRerollBits,engineerRepairAmount,repairedSound,
        powerPlantDamageBits};
    ++rules.summary.types;
    rules.summary.features |= flags & supported;
    if (flags & PH_IGNORE_FOR_BASE_CENTER) rules.summary.features |= PH_HAS_IGNORE_FOR_BASE_CENTER;
    if (crateRerollBits) rules.summary.features |= PH_CRATE_REROLL;
    if (flags & NativeSave::DropMask) rules.summary.features |= PH_HAS_DROP_CRATE;
    Word(uint32_t(slot));
    // One pass over each type ID during configuration only.
    for (const char* p = type.Name(); *p; ++p)
        Byte(uint8_t(*p >= 'a' && *p <= 'z' ? *p - 'a' + 'A' : *p));
    Byte(0);
    Word(flags);
}

void ConfigureWarheads(const YR_SidebarConfigV2& config,
    void (__cdecl *visit)(const YR_SidebarConfigV2*,const char*,int32_t))
{
    const bool build = rules.building && !rules.warheadsDone;
    if (!build && !visit) return;
    if (build) rules.warheadsDone = true;
    if (!config.read) { rules.warheadsValid = false; return; }
    const auto* snapshot = NativeSave::restoringPolicy;
    const auto* api = Api();
    const int count = Warheads.Count();
    const uint32_t saved = snapshot ? snapshot->header.warheads : 0;
    const bool capture = build && (snapshot ? saved != 0 : api && api->configure_warhead);
    if (!capture && !visit) return;
    if (capture && snapshot && (uint64_t(count) != saved || snapshot->warheads.size() != size_t(count))) {
        rules.warheadsValid = false;
        return;
    }
    auto view = config;
    const YR_SidebarConfigV2 input{"",&view,Read,nullptr};
    try {
        if (capture && count) {
            rules.warheads.reserve(size_t(count));
            rules.warheadFlags.reserve(size_t(count));
        }
        for (int i = 0; i < count; ++i) {
            const auto* type = Warheads[i];
            if (!type) { rules.warheadsValid = false; return; }
            const char* name = type->Name();
            if (!name || !*name) { rules.warheadsValid = false; return; }
            if (visit && Sea::unified) Sea::Warhead(config,*type);
            if (visit) visit(&config,name,i);
            if (!capture) continue;
            if (snapshot && strncmp(name,snapshot->warheads[i].name,sizeof(NativeSave::PolicyEntry::name))) {
                rules.warheadsValid = false;
                return;
            }
            constexpr unsigned mask = PH_NO_KILL | PH_ALLOW_DAMAGE_ON_SELF;
            const unsigned flags = (snapshot ? snapshot->warheads[i].flags :
                api->configure_warhead(&input,name)) & mask;
            rules.warheads.push_back({type,flags});
            if (flags) {
                rules.summary.features |= flags;
                rules.warheadFlags.emplace(type,flags);
            }
        }
    } catch (const std::bad_alloc&) {
        rules.warheadsValid = false;
        return;
    }
    if (!capture) return;
    // Warhead sections are independent, so each type is configured once here.
    // Runtime queries only probe the resulting O(1) index.
    if (!(rules.summary.features & (PH_NO_KILL | PH_ALLOW_DAMAGE_ON_SELF))) {
        rules.warheads.clear();
        rules.warheadFlags.clear();
    }
}

void ConfigureWeapons(const YR_SidebarConfigV2& config,
    void (__cdecl *visit)(const YR_SidebarConfigV2*,const char*,int32_t,int32_t))
{
    const bool build = rules.building && !rules.weaponsDone;
    if (!build && !visit) return;
    if (build) rules.weaponsDone = true;
    if (!config.read) { rules.weaponsValid = false; return; }
    const auto* snapshot = NativeSave::restoringPolicy;
    const auto* api = Api();
    const int count = Weapons.Count();
    const uint32_t saved = snapshot ? snapshot->header.weapons : 0;
    const bool capture = build && (snapshot ? saved != 0 : api && api->configure_weapon);
    if (!capture && !visit) return;
    if (capture && snapshot && (uint64_t(count) != saved || snapshot->weapons.size() != size_t(count))) {
        rules.weaponsValid = false;
        return;
    }
    auto view = config;
    const YR_SidebarConfigV2 input{"",&view,Read,nullptr};
    try {
        if (capture && count) {
            rules.weapons.reserve(size_t(count));
            rules.weaponFlags.reserve(size_t(count));
        }
        for (int i = 0; i < count; ++i) {
            const auto* type = Weapons[i];
            if (!type) { rules.weaponsValid = false; return; }
            const char* name = type->Name();
            if (!name || !*name) { rules.weaponsValid = false; return; }
            if (visit) visit(&config,name,type->Range,i);
            if (!capture) continue;
            if (snapshot && strncmp(name,snapshot->weapons[i].name,sizeof(NativeSave::PolicyEntry::name))) {
                rules.weaponsValid = false;
                return;
            }
            constexpr unsigned mask = PH_BURST_NO_DELAY | PH_NO_KICK_OUT_PASSENGERS;
            const unsigned flags = (snapshot ? snapshot->weapons[i].flags :
                api->configure_weapon(&input,name)) & mask;
            rules.weapons.push_back({type,flags});
            if (flags) {
                rules.summary.features |= flags;
                rules.weaponFlags.emplace(type,flags);
            }
        }
    } catch (const std::bad_alloc&) {
        rules.weaponsValid = false;
        rules.weapons.clear();
        rules.weaponFlags.clear();
        return;
    }
    if (!capture) return;
    // Weapon sections are independent, so each type is configured once here.
    // The firing path only probes the resulting O(1) set.
    if (!(rules.summary.features & (PH_BURST_NO_DELAY | PH_NO_KICK_OUT_PASSENGERS))) {
        rules.weapons.clear();
        rules.weaponFlags.clear();
    }
}

static void MeasureTypes(NativeSave::PolicyHeader& h)
{
    h.warheads=uint32_t(rules.warheads.size());
    h.weapons=uint32_t(rules.weapons.size());
    for (unsigned i=0;i<4;++i) h.counts[i]=uint32_t(rules.types[i].size());
    if (rules.summary.features & PH_CRATE_REROLL)
        h.unitCrateRerolls=h.counts[YR_TECHNO_UNIT];
    if (rules.powerPlantDamage)
        h.powerPlantDamageFactors=h.counts[YR_TECHNO_BUILDING];
}
void Finalize()
{
    if (!rules.building) return;
    if (rules.globalPending) {
        Word(0);
        rules.globalPending = false;
    }
    if (const uint64_t groups=BuildLimits::Finalize()) {
        Word(uint32_t(groups));
        Word(uint32_t(groups>>32));
    }
    Word(rules.summary.types);
    Word(uint32_t(rules.warheads.size()));
    if (!rules.warheads.empty()) {
        for (size_t i = 0; i < rules.warheads.size(); ++i) {
            const auto& entry = rules.warheads[i];
            Word(uint32_t(i));
            for (const char* p = entry.type->Name(); *p; ++p)
                Byte(uint8_t(*p >= 'a' && *p <= 'z' ? *p - 'a' + 'A' : *p));
            Byte(0);
            Word(entry.flags);
        }
    }
    Word(uint32_t(rules.weapons.size()));
    if (!rules.weapons.empty()) {
        for (size_t i = 0; i < rules.weapons.size(); ++i) {
            const auto& entry = rules.weapons[i];
            Word(uint32_t(i));
            for (const char* p = entry.type->Name(); *p; ++p)
                Byte(uint8_t(*p >= 'a' && *p <= 'z' ? *p - 'a' + 'A' : *p));
            Byte(0);
            Word(entry.flags);
        }
    }
    if (rules.summary.features & PH_CRATE_REROLL) {
        Word(uint32_t(rules.types[YR_TECHNO_UNIT].size()));
        for (const auto& entry : rules.types[YR_TECHNO_UNIT]) Word(entry.crateRerollBits);
    }
    if (rules.engineerSimulation) {
        for (const auto kind : {YR_TECHNO_INFANTRY,YR_TECHNO_BUILDING}) {
            Word(uint32_t(rules.types[kind].size()));
            for (const auto& entry : rules.types[kind]) Word(uint32_t(entry.engineerRepairAmount));
        }
    }
    if (rules.powerPlantDamage) {
        Word(uint32_t(rules.types[YR_TECHNO_BUILDING].size()));
        for (const auto& entry : rules.types[YR_TECHNO_BUILDING])
            Word((entry.flags & PH_POWER_PLANT_DAMAGE_FACTOR) ? entry.powerPlantDamageBits : 0x3f800000u);
    }
    const uint64_t digest = MapRules::Digest();
    Word(uint32_t(digest));
    Word(uint32_t(digest >> 32));
    rules.building = false;
    rules.ready = rules.typesValid && rules.warheadsDone && rules.warheadsValid &&
        rules.weaponsDone && rules.weaponsValid;
    if (rules.ready) {
        NativeSave::PolicyHeader sizes{};
        MeasureTypes(sizes);
        MapRules::SetBudget(sizes);
    }
}
}

namespace WeaponPolicy {
bool Available()
{
    const auto* api = Api();
    return api && api->semantics == 1 && api->configure_weapon;
}
bool BurstNoDelay(const WeaponTypeClass* type) noexcept
{
    if (!type || !rules.ready || !(rules.summary.features & PH_BURST_NO_DELAY) || !Enabled()) return false;
    const auto found = rules.weaponFlags.find(type);
    return found != rules.weaponFlags.end() && (found->second & PH_BURST_NO_DELAY) != 0;
}
bool KickOutPassengers(const WeaponTypeClass* type) noexcept
{
    if (!type || !rules.ready || !(rules.summary.features & PH_NO_KICK_OUT_PASSENGERS) || !Enabled()) return true;
    const auto found = rules.weaponFlags.find(type);
    return found == rules.weaponFlags.end() || !(found->second & PH_NO_KICK_OUT_PASSENGERS);
}
}

namespace WarheadPolicy {
bool Available()
{
    const auto* api = Api();
    return api && api->semantics == 1 && api->configure_warhead;
}
bool SuppressKill(const WarheadTypeClass* type) noexcept
{
    if (!type || !rules.ready || !(rules.summary.features & PH_NO_KILL) || !Enabled()) return false;
    const auto found = rules.warheadFlags.find(type);
    return found != rules.warheadFlags.end() && (found->second & PH_NO_KILL) != 0;
}
bool AllowDamageOnSelf(const WarheadTypeClass* type) noexcept
{
    if (!type || !rules.ready || !(rules.summary.features & PH_ALLOW_DAMAGE_ON_SELF) || !Enabled()) return false;
    const auto found = rules.warheadFlags.find(type);
    return found != rules.warheadFlags.end() && (found->second & PH_ALLOW_DAMAGE_ON_SELF) != 0;
}
}

static const Entry* FindEntry(const TechnoTypeClass* type, int expectedKind) noexcept
{
    if (!type) return nullptr;
    const auto key = YR::Common::TypeKey::From(*type);
    const int slot = key.UnscoredIndex();
    if (slot < 0 || (expectedKind >= 0 && slot % 4 != expectedKind)) return nullptr;
    const auto& list = rules.types[slot % 4];
    if (unsigned(key.id) >= list.size()) return nullptr;
    const auto& entry = list[key.id];
    return entry.id == type->Fetch_ID() ? &entry : nullptr;
}

static unsigned TypeFlags(const TechnoTypeClass* type, unsigned any) noexcept
{
    if (!rules.ready || !Enabled()) return 0;
    const auto* entry = FindEntry(type,-1);
    return entry ? entry->flags : 0;
}

bool TechnoFlag(const TechnoTypeClass* type, unsigned any) noexcept
{
    return (TypeFlags(type,any) & any) != 0;
}

bool TechnoPolicy::StopWhenInRange(const TechnoTypeClass* type) noexcept
{
    constexpr unsigned flags = PH_APPROACH_STOP_IN_RANGE | PH_APPROACH_STOP_IN_RANGE_SET;
    const unsigned configured = TypeFlags(type,flags);
    if (configured & PH_APPROACH_STOP_IN_RANGE_SET)
        return (configured & PH_APPROACH_STOP_IN_RANGE) != 0;
    return (rules.globalFlags & PH_APPROACH_STOP_IN_RANGE) != 0 && Enabled();
}

unsigned TechnoPolicy::BerzerkTargeting() noexcept
{
    if (!rules.ready || !(rules.summary.features & PH_BERZERK_TARGETING) || !Enabled()) return 15u;
    return (rules.globalFlags & PH_BERZERK_TARGETING_MASK) >> PH_BERZERK_TARGETING_SHIFT;
}

bool TechnoPolicy::BerzerkTargetAllowed(const HouseClass* owner, const HouseClass* target) noexcept
{
    const unsigned allowed = BerzerkTargeting();
    if (allowed == 15u) return true;
    if (!owner || !target) return false;
    if (owner == target) return (allowed & 1u) != 0;
    if (target->Class && target->Class->IsMultiplayPassive) {
        const bool ally=owner->Is_Ally(target);
        return B2::Choose(YR_B2_PASSIVE_TARGET,int(allowed),owner->HeapID,target->HeapID,ally,
            (allowed & (8u | (ally ? 2u : 4u)))!=0)!=0;
    }
    if (owner->Is_Ally(target)) return (allowed & 2u) != 0;
    return (allowed & 4u) != 0;
}

bool TechnoPolicy::CrateFreeMCVEnabled(bool legacy) noexcept
{
    if (!rules.ready || !(rules.summary.features & PH_CRATE_OPTIONS) || !Enabled()) return legacy;
    return (rules.globalFlags & PH_FREE_MCV) != 0;
}

int TechnoPolicy::CrateVehicleCap(int legacy) noexcept
{
    return rules.ready && (rules.summary.features & PH_CRATE_OPTIONS) && Enabled() ?
        rules.crateVehicleCap : legacy;
}

int TechnoPolicy::FreeMCVCreditsThreshold(int legacy) noexcept
{
    return rules.ready && (rules.summary.features & PH_CRATE_OPTIONS) && Enabled() ?
        rules.freeMcvCreditsThreshold : legacy;
}

int TechnoPolicy::AdjacentWallDamage(int legacy) noexcept
{
    return rules.ready && (rules.summary.features & PH_ADJACENT_WALL_DAMAGE) && Enabled() ?
        rules.adjacentWallDamage : legacy;
}

float TechnoPolicy::CrateGoodieRerollChance(const TechnoTypeClass* type) noexcept
{
    if (!type || !rules.ready || !(rules.summary.features & PH_CRATE_REROLL) || !Enabled()) return 0.f;
    const auto key = YR::Common::TypeKey::From(*type);
    const int slot = key.UnscoredIndex();
    if (slot < 0 || slot % 4 != YR_TECHNO_UNIT) return 0.f;
    const auto& list = rules.types[YR_TECHNO_UNIT];
    if (unsigned(key.id) >= list.size()) return 0.f;
    const auto& entry = list[key.id];
    if (entry.id != type->Fetch_ID()) return 0.f;
    float chance{};
    memcpy(&chance,&entry.crateRerollBits,sizeof(chance));
    return chance;
}

bool TechnoPolicy::IgnoreForBaseCenter(const TechnoTypeClass* type) noexcept
{
    return (TypeFlags(type,PH_IGNORE_FOR_BASE_CENTER) & PH_IGNORE_FOR_BASE_CENTER) != 0;
}

bool TechnoPolicy::DisableOveroptimizationInTargeting() noexcept
{
    return rules.ready && (rules.globalFlags & PH_DISABLE_OVEROPTIMIZATION) && Enabled();
}

int TechnoPolicy::AircraftIsALoaner(const AircraftTypeClass* type) noexcept
{
    if (!rules.ready || !Enabled()) return -1;
    const auto* entry = FindEntry(type,YR_TECHNO_AIRCRAFT);
    if (!entry || !(entry->flags & PH_AIRCRAFT_IS_A_LOANER_SET)) return -1;
    return (entry->flags & PH_AIRCRAFT_IS_A_LOANER) != 0;
}

bool TechnoPolicy::AutoTargetOwnPosition(const TechnoTypeClass* type) noexcept
{
    return (TypeFlags(type,PH_AUTO_TARGET_OWN_POSITION) & PH_AUTO_TARGET_OWN_POSITION) != 0;
}

bool TechnoPolicy::AutoTargetOwnPositionSelf(const TechnoTypeClass* type) noexcept
{
    const unsigned flags = TypeFlags(type,autoTargetOwnPosition);
    return (flags & autoTargetOwnPosition) == autoTargetOwnPosition;
}

void TechnoPolicy::ResetGattlingOnRetarget(TechnoClass& techno) noexcept
{
    if (!rules.ready || !Enabled()) return;
    const auto* type = techno.Techno_Type_Class();
    if (!type || !type->IsGattling || !(TypeFlags(type,PH_RATE_DOWN_RESET) & PH_RATE_DOWN_RESET)) return;
    Obs::ResetRateDown(techno);
    const int oldStage = techno.CurrentGattlingStage;
    techno.GattlingValue = 0;
    techno.CurrentGattlingStage = 0;
    if (oldStage != 0) techno.GattlingRateDown(0);
}

namespace {
bool FacilityPowered(const BuildingClass& building) noexcept
{
    const auto* owner = building.House;
    return owner && owner->Power_Fraction() >= 1.0 && int(owner->PowerBlackoutTimer) == 0 &&
        building.IsPoweredOn && building.IsPowerOnline();
}

float FactoryPlantBonus(const BuildingTypeClass& plant, const TechnoTypeClass& product) noexcept
{
    switch (product.Fetch_RTTI()) {
    case RTTI_INFANTRYTYPE:
        return plant.InfantryCostBonus;
    case RTTI_UNITTYPE:
        return plant.UnitsCostBonus;
    case RTTI_AIRCRAFTTYPE:
        return plant.AircraftCostBonus;
    case RTTI_BUILDINGTYPE:
        return static_cast<const BuildingTypeClass&>(product).BuildCat == 5 ?
            plant.DefensesCostBonus : plant.BuildingsCostBonus;
    default:
        return 1.0f;
    }
}
}

float TechnoPolicy::FactoryPlantCostMultiplier(const HouseClass& house, const TechnoTypeClass& type,
    float nativeMultiplier) noexcept
{
    if (!rules.ready || !rules.factoryPlantPower || !Enabled()) return nativeMultiplier;
    bool offline = false;
    for (int i = 0; i < house.FactoryPlants.Count(); ++i) {
        const auto* plant = house.FactoryPlants[i];
        if (plant && (TypeFlags(plant->Class,PH_FACTORY_PLANT_POWERED) & PH_FACTORY_PLANT_POWERED) &&
            !FacilityPowered(*plant)) {
            offline = true;
            break;
        }
    }
    if (!offline) return nativeMultiplier;
    float multiplier = 1.0f;
    for (int i = 0; i < house.FactoryPlants.Count(); ++i) {
        const auto* plant = house.FactoryPlants[i];
        if (!plant) continue;
        if ((TypeFlags(plant->Class,PH_FACTORY_PLANT_POWERED) & PH_FACTORY_PLANT_POWERED) &&
            !FacilityPowered(*plant)) continue;
        multiplier *= FactoryPlantBonus(*plant->Class,type);
    }
    return multiplier;
}

int TechnoPolicy::OrePurifierCount(const HouseClass& house, int nativeCount) noexcept
{
    if (!rules.ready || !rules.orePurifierPower || !Enabled() || nativeCount <= 0) return nativeCount;
    int count = nativeCount;
    for (int i = 0; i < house.Buildings.Count() && count > 0; ++i) {
        const auto* building = house.Buildings[i];
        if (building && building->Class->OrePurifier &&
            (TypeFlags(building->Class,PH_ORE_PURIFIER_POWERED) & PH_ORE_PURIFIER_POWERED) &&
            !FacilityPowered(*building)) --count;
    }
    return count;
}

bool TechnoPolicy::PowerPlantDamageFactor(const TechnoTypeClass* type, uint32_t& bits) noexcept
{
    if (!rules.ready || !rules.powerPlantDamage || !Enabled()) return false;
    const auto* entry = FindEntry(type,YR_TECHNO_BUILDING);
    if (!entry || !(entry->flags & PH_POWER_PLANT_DAMAGE_FACTOR)) return false;
    bits = entry->powerPlantDamageBits;
    return true;
}

int TechnoPolicy::PowerPlantDamageOutput(int power, double healthRatio, uint32_t bits) noexcept
{
    float factor{};
    memcpy(&factor,&bits,sizeof(factor));
    if (factor == 1.0f) return static_cast<int>(power * healthRatio);
    if (factor == 0.0f) return power;
    const double scale = 1.0 - double(factor) + double(factor) * healthRatio;
    if (!std::isfinite(scale) || !(scale > 0.0)) return 0;
    const double output = double(power) * scale;
    if (!(output > 0.0)) return 0;
    constexpr int maximum = 2147483647;
    return output >= double(maximum) ? maximum : static_cast<int>(output);
}

bool TechnoPolicy::CloningPowerRequired(const TechnoTypeClass* type) noexcept
{
    return !(TypeFlags(type,PH_CLONING_POWERED_OFF) & PH_CLONING_POWERED_OFF);
}

void TechnoPolicy::FireBurstNoDelay(TechnoClass& shooter, AbstractClass* target, int which)
{
    const Battle::PreFire::NativeAction action(shooter);
    const auto* data = (rules.summary.features & PH_BURST_NO_DELAY)
        ? shooter.Get_Class_Weapon_Data(which) : nullptr;
    const auto* weapon = data ? data->Weapon : nullptr;
    if (!WeaponPolicy::BurstNoDelay(weapon)) {
        shooter.Fire_At(target,which);
        return;
    }
    const int burst = weapon->Burst;
    const bool tracked = target && shooter.TarCom == target;
    if (!shooter.Fire_At(target,which)) return;
    // Instant hits can destroy the target, and FireOnce clears TarCom.
    // Never pass the old pointer to Can_Fire after native detachment.
    for (int i = shooter.BurstIndex; i < burst && shooter.BurstIndex > 0; ++i) {
        if (tracked && shooter.TarCom != target) return;
        const auto* current = shooter.Get_Class_Weapon_Data(which);
        if (!current || current->Weapon != weapon) return;
        const auto delay = shooter.Arm;
        shooter.Arm = 0;
        if (shooter.Can_Fire(target,which,true) != FIRE_OK || !shooter.Fire_At(target,which)) {
            shooter.Arm = delay;
            return;
        }
    }
}

void TechnoPolicy::FreezeTimers(TechnoClass& techno, bool underEMP, bool underTemporal) noexcept
{
    if ((!underEMP && !underTemporal) || !rules.ready || !Enabled()) return;
    const YR::ECS::WeaponTimers clocks(techno);
    if (!clocks.Running()) return;
    const auto* type = techno.Techno_Type_Class();
    if (!type) return;
    // Read this unit's flags once. Explicit false overrides the global bit.
    const auto* entry = FindEntry(type,-1);
    const unsigned configured = entry ? entry->flags & timerFlags : 0;
    const auto pauses = [&](unsigned set, unsigned value) noexcept {
        return ((configured & set ? configured : rules.globalFlags) & value) != 0;
    };
    clocks.Pause(
        (underEMP && pauses(PH_NO_REARM_UNDER_EMP_SET,PH_NO_REARM_UNDER_EMP)) ||
        (underTemporal && pauses(PH_NO_REARM_TEMPORAL_SET,PH_NO_REARM_TEMPORAL)),
        (underEMP && pauses(PH_NO_RELOAD_UNDER_EMP_SET,PH_NO_RELOAD_UNDER_EMP)) ||
        (underTemporal && pauses(PH_NO_RELOAD_TEMPORAL_SET,PH_NO_RELOAD_TEMPORAL)));
}

bool TechnoPolicy::EngineerRenovate(BuildingClass& building, const TechnoTypeClass* engineer) noexcept
{
    if (!rules.ready || !rules.engineerRepair || !Enabled()) return false;
    const auto* buildingType = building.Techno_Type_Class();
    const auto* buildingEntry = FindEntry(buildingType,YR_TECHNO_BUILDING);
    const auto* engineerEntry = FindEntry(engineer,YR_TECHNO_INFANTRY);
    if (!buildingEntry || !engineerEntry) return false;
    if (!engineerEntry->engineerRepairAmount && !buildingEntry->engineerRepairAmount &&
        buildingEntry->repairedSound == -2) return false;
    const bool wasDamaged = building.HealthRatio <= Rule->ConditionYellow;
    building.Mark(MARK_CHANGE);
    const int maximum = buildingType->MaxStrength;
    const int byUnit=EngineerRepairHealth(building.Strength,maximum,engineerEntry->engineerRepairAmount);
    const int bySite=EngineerRepairHealth(building.Strength,maximum,buildingEntry->engineerRepairAmount);
    const int health=B2::Choose(YR_B2_REPAIR_LEVEL,building.Strength,maximum,byUnit,bySite,
        (std::min)(byUnit,bySite),building.Strength,maximum);
    YR::Common::Combat::Engine::SetHealth(building,health,YR::Common::Combat::Change::Repair);
    building.EstimatedHealth = health;
    building.Repair(0);
    const bool damaged = building.HealthRatio <= Rule->ConditionYellow;
    if (damaged != wasDamaged) {
        building.Set_Anim_Damage_State(damaged);
        if (wasDamaged && building.ParticleSystems[ATTACHED_PARTICLE_DAMAGE])
            building.ParticleSystems[ATTACHED_PARTICLE_DAMAGE]->Delete_Me();
    }
    const int sound = buildingEntry->repairedSound == -2 ? Rule->BuildingRepairedSound :
        buildingEntry->repairedSound;
    VocClass::PlayAt(sound,building.Center_Coord(),nullptr);
    return true;
}

bool TechnoFeatures(unsigned any) noexcept
{
    return (rules.summary.features & any) != 0 && Enabled();
}

int DropCrate::Default(const TechnoTypeClass* type) noexcept
{
    return int((TypeFlags(type,PH_HAS_DROP_CRATE) & NativeSave::DropMask) >> NativeSave::DropShift) - 1;
}

TechnoRuleSummary TechnoRules() noexcept
{
    // Pending rules may be compared but cannot be executed until confirmed.
    return Current() ? rules.summary : TechnoRuleSummary{};
}
}
// The category arrays are the saved type registries. They can be restored
// in a different order from the combined TechnoTypes list.
namespace NativeSave {
uint32_t PolicyVersion()
{
    return GameExtensions::TechnoPolicy::Capabilities();
}

namespace {
template<class F> bool VisitPolicyTypes(F&& visit)
{
    return visit(YR_TECHNO_INFANTRY,InfantryTypes) && visit(YR_TECHNO_UNIT,UnitTypes) &&
        visit(YR_TECHNO_AIRCRAFT,AircraftTypes) && visit(YR_TECHNO_BUILDING,BuildingTypes);
}
}

bool CapturePolicy(PolicyBlock& block)
{
    block = {};
    const auto order=GameExtensions::LayerOrder::Watermark();
    block.header.layerSerialLow=uint32_t(order);
    block.header.layerSerialHigh=uint32_t(order>>32);
    const auto leases=GameExtensions::LayerOrder::WeaponWatermark();
    block.header.weaponLeaseLow=uint32_t(leases);
    block.header.weaponLeaseHigh=uint32_t(leases>>32);
    const auto& catalog = GameExtensions::rules;
    if (!catalog.ready) return true; // No rules were enabled for this scenario.
    if (!GameExtensions::Enabled()) return false;
    block.header.semantics = catalog.summary.semantics;
    block.header.globalFeatures = catalog.globalFlags;
    if (catalog.globalFlags & PH_CRATE_OPTIONS) {
        block.header.unitCrateVehicleCap = catalog.crateVehicleCap;
        block.header.freeMcvCreditsThreshold = catalog.freeMcvCreditsThreshold;
    }
    if (catalog.globalFlags & PH_ADJACENT_WALL_DAMAGE)
        block.header.adjacentWallDamage = catalog.adjacentWallDamage;
    GameExtensions::TechnoPolicy::MeasureTypes(block.header);
    if (!block.ValidHeader(PolicyVersion()) || block.Count() != catalog.summary.types) return false;
    try {
        GameExtensions::MapRules::Capture(block);
        if (!block.ValidHeader(PolicyVersion(),VariableVersion())) return false;
        block.data.resize(size_t(block.Count()));
        block.warheads.resize(size_t(block.header.warheads));
        block.weapons.resize(size_t(block.header.weapons));
        block.unitCrateRerollValues.resize(size_t(block.header.unitCrateRerolls));
        block.powerPlantDamageFactors.resize(size_t(block.header.powerPlantDamageFactors));
    }
    catch (const std::bad_alloc&) { return false; }
    if (!VisitPolicyTypes([&](unsigned kind, const auto& list) {
        if (unsigned(list.Count()) != block.header.counts[kind]) return false;
        const size_t first = block.Offset(kind);
        for (int i = 0; i < list.Count(); ++i) {
            const auto* type = list[i];
            const auto& entry = catalog.types[kind][i];
            auto& saved = block.data[first+i];
            if (!type || type->Fetch_Heap_ID() != i || type->Fetch_ID() != entry.id) return false;
            // TStringID<24> has room for 24 characters plus its own NUL.
            memcpy(saved.name,type->Name(),strnlen(type->Name(),sizeof(saved.name)));
            saved.flags = entry.flags;
            saved.engineerRepairAmount = entry.engineerRepairAmount;
            if (kind == YR_TECHNO_UNIT && block.header.unitCrateRerolls)
                block.unitCrateRerollValues[size_t(i)] = entry.crateRerollBits;
            if (kind == YR_TECHNO_BUILDING && block.header.powerPlantDamageFactors)
                block.powerPlantDamageFactors[size_t(i)] =
                    (entry.flags & PH_POWER_PLANT_DAMAGE_FACTOR) ? entry.powerPlantDamageBits : 0x3f800000u;
        }
        return true;
    })) return false;
    const bool protectedWarheads =
        (catalog.summary.features & (PH_NO_KILL | PH_ALLOW_DAMAGE_ON_SELF)) != 0;
    if (!protectedWarheads) {
        if (!catalog.warheads.empty()) return false;
    } else {
        if (Warheads.Count() != int(catalog.warheads.size())) return false;
        for (int i = 0; i < Warheads.Count(); ++i) {
            const auto* type = Warheads[i];
            const auto& entry = catalog.warheads[size_t(i)];
            if (!type || type != entry.type || !type->Name() || !*type->Name()) return false;
            auto& saved = block.warheads[size_t(i)];
            memcpy(saved.name,type->Name(),strnlen(type->Name(),sizeof(saved.name)));
            saved.flags = entry.flags;
        }
    }
    if (!(catalog.summary.features & (PH_BURST_NO_DELAY | PH_NO_KICK_OUT_PASSENGERS)))
        return catalog.weapons.empty();
    if (Weapons.Count() != int(catalog.weapons.size())) return false;
    for (int i = 0; i < Weapons.Count(); ++i) {
        const auto* type = Weapons[i];
        const auto& entry = catalog.weapons[size_t(i)];
        if (!type || type != entry.type || !type->Name() || !*type->Name()) return false;
        auto& saved = block.weapons[size_t(i)];
        memcpy(saved.name,type->Name(),strnlen(type->Name(),sizeof(saved.name)));
        saved.flags = entry.flags;
    }
    return true;
}

bool MatchesPolicyTypes(const PolicyBlock& block)
{
    if (!block.header.semantics) return true;
    if (block.header.mapVersion && (!GameExtensions::ScriptLists::Matches(block) ||
        !GameExtensions::AIConditions::Matches(block))) return false;
    if (block.Count() != block.data.size() || block.Count() != uint64_t(TechnoTypes.Count())) return false;
    if (!block.ValidEntries(PolicyVersion()) || block.warheads.size() != size_t(block.header.warheads) ||
        block.weapons.size() != size_t(block.header.weapons)) return false;
    if (block.header.warheads) {
        if (Warheads.Count() != int(block.warheads.size())) return false;
        for (int i = 0; i < Warheads.Count(); ++i) {
            const auto* type = Warheads[i];
            if (!type || strncmp(type->Name(),block.warheads[size_t(i)].name,sizeof(PolicyEntry::name))) return false;
        }
    }
    if (block.header.weapons) {
        if (Weapons.Count() != int(block.weapons.size())) return false;
        for (int i = 0; i < Weapons.Count(); ++i) {
            const auto* type = Weapons[i];
            if (!type || strncmp(type->Name(),block.weapons[size_t(i)].name,sizeof(PolicyEntry::name))) return false;
        }
    }
    return VisitPolicyTypes([&](unsigned kind, const auto& list) {
        if (unsigned(list.Count()) != block.header.counts[kind]) return false;
        const size_t first = block.Offset(kind);
        for (int i = 0; i < list.Count(); ++i) {
            const auto* type = list[i];
            if (!type || type->Fetch_Heap_ID() != i ||
                strncmp(type->Name(),block.data[first+i].name,sizeof(PolicyEntry::name))) return false;
        }
        return true;
    });
}
}
