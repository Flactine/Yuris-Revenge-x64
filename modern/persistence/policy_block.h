// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "persiststream.h"
#include "../game/extensions/ai_conditions_api.h"
#include "../game/extensions/build_limits_api.h"
#include "../game/extensions/techno_policy_api.h"
#include <comdef.h>
#include <cstdint>
#include <cstring>
#include <vector>
#include <set>
#include <string_view>

namespace NativeSave {
// Separate mandatory stream in the native save format. A zero service version
// records an offline match without Phobos rules, even on a modded client.
inline constexpr wchar_t PolicyStream[] = L"YR.Phobos.TechnoPolicy";
// Bits 8..12 hold Powerup + 1. Zero preserves the no-drop default.
inline constexpr unsigned DropShift = 8, DropMask = 31u << DropShift;
struct PolicyEntry {
    char name[24]; // Fixed-width INI ID, no terminator when all 24 bytes are used.
    uint32_t flags;
    int32_t engineerRepairAmount;
};
// 0 local, 1 global, 2 global checkpoint inherited by campaign retries.
struct VariableEntry { int32_t index, value; };
struct VariableState { std::vector<VariableEntry> scope[3]; };
// Exclusive group ends and indices into the native ScriptTypes save vector.
// -1 preserves the probability of selecting a missing or empty script.
// Target groups use 4 * heap ID + category (I/U/A/B), with no missing slots.
struct ScriptListState {
    std::vector<uint32_t> ends;
    std::vector<int32_t> slots;
};
// Screen percentages and render clocks only. No resolved artwork or pointers.
struct BannerType {
    char name[32]{}, pcx[128]{}, shp[128]{}, palette[128]{}, csf[128]{};
    int32_t duration{-1}, delay{-1}, format{}, rgb{-1}, background{}, refresh{}, clamp{1}, horizontal{1}, vertical{1};
};
struct BannerRecord {
    int32_t type{}, id{}, x{}, y{}, variable{}, global{}, duration{}, delay{}, frame{};
};
static_assert(sizeof(BannerType)==580 && sizeof(BannerRecord)==36);
// Members then bonus providers in one contiguous table per product.
struct LimitGroup {
    int32_t product, factor, ceiling;
    uint32_t first, members, extras, flags;
};
static_assert(sizeof(LimitGroup)==28 && sizeof(PH_LimitTermV1)==12);
struct PolicyHeader {
    uint32_t magic = 0x31504850u; // PHP1
    uint32_t schema = 32, semantics{}, counts[4]{};
    uint32_t mapVersion{}, variables[3]{}, scriptGroups{}, scriptSlots{};
    uint32_t targetGroups{}, targetSlots{};
    int32_t chronoSphere{-1}, chronoWarp{-1};
    uint32_t raidFlags{}, conditionNodes{}, conditionEdges{}, routeWords{};
    uint32_t timerConfigured{}, timerMode{}, timerReverse{};
    int32_t timerBase{};
    uint32_t bannerTypes{}, banners{};
    uint32_t limitGroups{}, limitTerms{};
    uint32_t globalFeatures{};
    int32_t unitCrateVehicleCap{}, freeMcvCreditsThreshold{};
    int32_t adjacentWallDamage{};
    uint32_t warheads{};
    uint32_t weapons{};
    uint32_t unitCrateRerolls{};
    uint32_t powerPlantDamageFactors{};
    // Two words keep the header padding-free and the checksum last.
    // Preserve the high-water mark even if the newest layer was removed.
    uint32_t layerSerialLow{}, layerSerialHigh{};
    uint32_t weaponLeaseLow{}, weaponLeaseHigh{};
    uint32_t checksum{};
};
static_assert(sizeof(VariableEntry) == 8 && sizeof(PH_AIConditionNodeV1) == 32 && sizeof(PolicyHeader) == 168 && sizeof(PolicyEntry) == 32);
struct PolicyBlock {
    static constexpr uint64_t PayloadLimit=64ull<<20;
    PolicyHeader header{};
    std::vector<PolicyEntry> data;
    std::vector<PolicyEntry> warheads;
    std::vector<PolicyEntry> weapons;
    std::vector<uint32_t> unitCrateRerollValues;
    std::vector<uint32_t> powerPlantDamageFactors;
    VariableState variables;
    ScriptListState scripts, targets;
    std::vector<PH_AIConditionNodeV1> nodes;
    std::vector<uint32_t> edges, routes;
    std::vector<BannerType> bannerTypes;
    std::vector<BannerRecord> banners;
    std::vector<LimitGroup> limitGroups;
    std::vector<PH_LimitTermV1> limitTerms;

    uint64_t Bytes() const {
        const auto* sizes = header.variables;
        return (Count()+uint64_t(header.warheads)+header.weapons)*sizeof(PolicyEntry) +
            (uint64_t(header.unitCrateRerolls)+header.powerPlantDamageFactors)*sizeof(uint32_t) +
            (uint64_t(sizes[0])+sizes[1]+sizes[2])*sizeof(VariableEntry) +
            (uint64_t(header.scriptGroups)+header.targetGroups)*sizeof(uint32_t) +
            (uint64_t(header.scriptSlots)+header.targetSlots)*sizeof(int32_t) +
            uint64_t(header.conditionNodes)*sizeof(PH_AIConditionNodeV1) +
            (uint64_t(header.conditionEdges)+header.routeWords)*sizeof(uint32_t) +
            uint64_t(header.bannerTypes)*sizeof(BannerType) + uint64_t(header.banners)*sizeof(BannerRecord) +
            uint64_t(header.limitGroups)*sizeof(LimitGroup) + uint64_t(header.limitTerms)*sizeof(PH_LimitTermV1);
    }

    uint64_t Count() const {
        const auto* n = header.counts;
        return uint64_t(n[0])+n[1]+n[2]+n[3];
    }
    // Index within each native category is stable in the save. No raw
    // handles, addresses, object registration numbers or player UI state.
    size_t Offset(unsigned kind) const {
        const auto* n = header.counts;
        return (kind >= 1 ? n[0] : 0u) + (kind >= 2 ? n[1] : 0u) + (kind >= 3 ? n[2] : 0u);
    }
    bool ValidHeader(uint32_t available, uint32_t mapAvailable = 0) const {
        constexpr uint32_t globalKnown = PH_ALLOW_DEPLOY_CONTROLLED_MCV | PH_DISABLE_OVEROPTIMIZATION |
            PH_ATTACK_MOVE_IGNORE_WEAPON_CHECK | PH_APPROACH_STOP_IN_RANGE |
            PH_BERZERK_TARGETING | PH_BERZERK_TARGETING_MASK | PH_CRATE_ONLY_ON_LAND |
            PH_HEAL_BASE_NO_SCATTER | PH_CRATE_OPTIONS | PH_FREE_MCV |
            PH_NO_REARM_UNDER_EMP | PH_NO_REARM_TEMPORAL | PH_NO_RELOAD_UNDER_EMP |
            PH_NO_RELOAD_TEMPORAL | PH_BUILDING_WAYPOINTS | PH_ADJACENT_WALL_DAMAGE;
        if (header.globalFeatures & ~globalKnown) return false;
        if ((header.globalFeatures & PH_DISABLE_OVEROPTIMIZATION) && !(available & 2048u)) return false;
        if ((header.globalFeatures & (PH_NO_REARM_UNDER_EMP | PH_NO_REARM_TEMPORAL |
            PH_NO_RELOAD_UNDER_EMP | PH_NO_RELOAD_TEMPORAL)) && !(available & 16u)) return false;
        const bool crateOptions = (header.globalFeatures & PH_CRATE_OPTIONS) != 0;
        if (!crateOptions && ((header.globalFeatures & PH_FREE_MCV) ||
            header.unitCrateVehicleCap || header.freeMcvCreditsThreshold)) return false;
        if (crateOptions && !(available & 4u)) return false;
        const bool adjacentWall = (header.globalFeatures & PH_ADJACENT_WALL_DAMAGE) != 0;
        if (adjacentWall && !(available & 64u)) return false;
        if (!adjacentWall && header.adjacentWallDamage) return false;
        const bool berzerk = (header.globalFeatures & PH_BERZERK_TARGETING) != 0;
        if (berzerk ? (header.globalFeatures & PH_BERZERK_TARGETING_MASK) == PH_BERZERK_TARGETING_MASK :
            (header.globalFeatures & PH_BERZERK_TARGETING_MASK) != 0) return false;
        if (header.timerConfigured > 1 || header.timerMode > 4 || header.timerReverse > 1 ||
            (header.mapVersion < 18 && header.timerConfigured) ||
            (!header.timerConfigured && (header.timerMode || header.timerReverse || header.timerBase))) return false;
        if ((header.mapVersion < 22 && (header.bannerTypes || header.banners)) ||
            (!header.bannerTypes && header.banners)) return false;
        if ((header.mapVersion < 24 && header.limitGroups) || header.limitGroups>Count() ||
            (!header.limitGroups && header.limitTerms) || header.limitTerms<header.limitGroups) return false;
        if (header.warheads && !(available & 2u)) return false;
        if (header.weapons && !(available & 8u)) return false;
        if (header.unitCrateRerolls && (!(available & 32u) || header.unitCrateRerolls != header.counts[1])) return false;
        if (header.powerPlantDamageFactors && (!(available & 32768u) ||
            header.powerPlantDamageFactors != header.counts[3])) return false;
        if (header.mapVersion) {
            if ((header.mapVersion < 10 || header.mapVersion > 25) || !header.semantics || mapAvailable != header.mapVersion ||
                (!header.conditionNodes && header.conditionEdges) || header.raidFlags > 3 || header.chronoSphere < -1 || header.chronoWarp < -1 || (!header.scriptGroups && header.scriptSlots) ||
                (!header.targetGroups && header.targetSlots)) return false;
        } else if (header.conditionNodes || header.conditionEdges || header.routeWords || header.raidFlags || header.variables[0] || header.variables[1] || header.variables[2] ||
            header.scriptGroups || header.scriptSlots || header.targetGroups || header.targetSlots ||
            header.chronoSphere != -1 || header.chronoWarp != -1) return false;
        return header.magic == PolicyHeader{}.magic && header.schema == PolicyHeader{}.schema && Bytes() <= PayloadLimit &&
            (header.semantics ? header.semantics == 1 && (available & 1u) :
                Count() == 0 && !header.warheads && !header.weapons && !header.unitCrateRerolls &&
                !header.powerPlantDamageFactors && !header.globalFeatures);
    }
    uint32_t Checksum() const {
        // Guard the category boundaries too. Both structs are padding-free.
        uint32_t hash = 2166136261u;
        auto add = [&](const void* buffer, size_t size) {
            const auto* p = static_cast<const unsigned char*>(buffer);
            for (size_t i = 0; i < size; ++i) hash = (hash ^ p[i]) * 16777619u;
        };
        add(&header,sizeof(header)-sizeof(header.checksum));
        add(data.data(),data.size()*sizeof(PolicyEntry));
        add(warheads.data(),warheads.size()*sizeof(PolicyEntry));
        add(weapons.data(),weapons.size()*sizeof(PolicyEntry));
        add(unitCrateRerollValues.data(),unitCrateRerollValues.size()*sizeof(uint32_t));
        add(powerPlantDamageFactors.data(),powerPlantDamageFactors.size()*sizeof(uint32_t));
        for (const auto& list : variables.scope) add(list.data(),list.size()*sizeof(VariableEntry));
        auto groups = [&](const ScriptListState& list) {
            add(list.ends.data(),list.ends.size()*sizeof(uint32_t));
            add(list.slots.data(),list.slots.size()*sizeof(int32_t));
        };
        groups(scripts);
        groups(targets);
        add(nodes.data(),nodes.size()*sizeof(PH_AIConditionNodeV1));
        add(edges.data(),edges.size()*sizeof(uint32_t));
        add(routes.data(),routes.size()*sizeof(uint32_t));
        add(bannerTypes.data(),bannerTypes.size()*sizeof(BannerType));
        add(banners.data(),banners.size()*sizeof(BannerRecord));
        add(limitGroups.data(),limitGroups.size()*sizeof(LimitGroup));
        add(limitTerms.data(),limitTerms.size()*sizeof(PH_LimitTermV1));
        return hash;
    }
    bool ValidEntries(uint32_t available = ~0u) const {
        if (limitGroups.size()!=header.limitGroups || limitTerms.size()!=header.limitTerms) return false;
        if (warheads.size()!=header.warheads) return false;
        if (weapons.size()!=header.weapons) return false;
        bool warheadFeature=false;
        for (const auto& w : warheads) {
            constexpr unsigned mask = PH_NO_KILL | PH_ALLOW_DAMAGE_ON_SELF;
            if (!w.name[0] || (w.flags & ~uint32_t(mask))) return false;
            if ((w.flags & PH_ALLOW_DAMAGE_ON_SELF) && !(available & 512u)) return false;
            warheadFeature |= (w.flags & mask) != 0;
        }
        if (!warheads.empty() && !warheadFeature) return false;
        bool weaponFeature=false;
        for (const auto& w : weapons) {
            constexpr unsigned mask = PH_BURST_NO_DELAY | PH_NO_KICK_OUT_PASSENGERS;
            if (!w.name[0] || (w.flags & ~uint32_t(mask))) return false;
            if ((w.flags & PH_NO_KICK_OUT_PASSENGERS) && !(available & 256u)) return false;
            weaponFeature |= (w.flags & mask) != 0;
        }
        if (!weapons.empty() && !weaponFeature) return false;
        if (unitCrateRerollValues.size()!=header.unitCrateRerolls) return false;
        bool reroll=false;
        for (const auto bits : unitCrateRerollValues) {
            if (bits > 0x3f800000u) return false;
            reroll |= bits != 0;
        }
        if (!unitCrateRerollValues.empty() && !reroll) return false;
        if (powerPlantDamageFactors.size() != header.powerPlantDamageFactors) return false;
        bool powerPlantDamage = false;
        if (!powerPlantDamageFactors.empty()) {
            if (powerPlantDamageFactors.size() != header.counts[3] || !(available & 32768u)) return false;
            for (size_t i = 0; i < powerPlantDamageFactors.size(); ++i) {
                const auto bits = powerPlantDamageFactors[i];
                const auto exponent = (bits >> 23) & 0xffu;
                if (data[Offset(3) + i].flags & PH_POWER_PLANT_DAMAGE_FACTOR) {
                    if (exponent == 0xffu || bits == 0x3f800000u || bits == 0x80000000u) return false;
                    powerPlantDamage = true;
                } else if (bits != 0x3f800000u) return false;
            }
            if (!powerPlantDamage) return false;
        }
        const auto known = [&](int key){ return key>=0 && uint32_t(key/4)<header.counts[key%4]; };
        size_t nextTerm=0;
        int previousProduct=-1;
        for (const auto& g : limitGroups) {
            if (g.product<=previousProduct || !known(g.product) || g.flags>7 || g.factor<1 ||
                g.ceiling<0 || !g.members || g.first!=nextTerm ||
                nextTerm+g.members+g.extras>limitTerms.size()) return false;
            previousProduct=g.product;
            for (size_t j=0; j<size_t(g.members)+g.extras; ++j) {
                const auto& t=limitTerms[nextTerm++];
                if (!known(t.slot) || t.weight<1 || t.limit<0) return false;
            }
        }
        if (nextTerm!=limitTerms.size()) return false;
        if (bannerTypes.size()!=header.bannerTypes || banners.size()!=header.banners) return false;
        if (!bannerTypes.empty()) {
            std::set<std::string_view> names;
            std::set<int32_t> ids;
            for (const auto& t : bannerTypes) {
                if (!*t.name || t.name[31] || t.pcx[127] || t.shp[127] || t.palette[127] || t.csf[127] ||
                    unsigned(t.format)>3 || t.rgb < -1 || t.rgb > 0xffffff || unsigned(t.background)>1 ||
                    unsigned(t.refresh)>1 || unsigned(t.clamp)>1 || unsigned(t.horizontal)>2 || unsigned(t.vertical)>2 ||
                    !names.insert(t.name).second) return false;
                for (const char* c=t.name; *c; ++c) if (*c>='a' && *c<='z') return false;
            }
            for (const auto& b : banners)
                if (unsigned(b.type)>=header.bannerTypes || unsigned(b.global)>1 || b.frame<0 ||
                    !ids.insert(b.id).second) return false;
        }
        if (nodes.size()!=header.conditionNodes || edges.size()!=header.conditionEdges ||
            routes.size()!=header.routeWords) return false;
        const auto valid = [](const ScriptListState& list,uint32_t groups,uint32_t slots) {
            if (list.ends.size() != groups || list.slots.size() != slots) return false;
            uint32_t previous = 0;
            for (const auto limit : list.ends) {
                if (limit < previous || limit > slots) return false;
                previous = limit;
            }
            return previous == slots;
        };
        if (!valid(scripts,header.scriptGroups,header.scriptSlots) ||
            !valid(targets,header.targetGroups,header.targetSlots)) return false;
        for (const auto key : targets.slots)
            if (key < 0 || uint32_t(key/4) >= header.counts[key%4]) return false;
        for (const auto index : scripts.slots) if (index < -1) return false;
        for (unsigned n = 0; n != 3; ++n) {
            const auto& list = variables.scope[n];
            if (list.size() != header.variables[n]) return false;
            for (size_t i = 1; i < list.size(); ++i)
                if (list[i-1].index >= list[i].index) return false;
        }
        const size_t units = Offset(1), end = Offset(2), buildings = Offset(3);
        constexpr unsigned aircraftLoaner = PH_AIRCRAFT_IS_A_LOANER_SET | PH_AIRCRAFT_IS_A_LOANER;
        constexpr unsigned combatTargeting = PH_AUTO_TARGET_OWN_POSITION |
            PH_AUTO_TARGET_OWN_POSITION_SELF | PH_RATE_DOWN_RESET;
        constexpr unsigned facilityPower = PH_FACTORY_PLANT_POWERED | PH_ORE_PURIFIER_POWERED;
        constexpr unsigned timerValues = PH_NO_REARM_UNDER_EMP | PH_NO_REARM_TEMPORAL |
            PH_NO_RELOAD_UNDER_EMP | PH_NO_RELOAD_TEMPORAL;
        constexpr unsigned timerFlags = timerValues | PH_NO_REARM_UNDER_EMP_SET |
            PH_NO_REARM_TEMPORAL_SET | PH_NO_RELOAD_UNDER_EMP_SET | PH_NO_RELOAD_TEMPORAL_SET;
        for (size_t i = 0; i < data.size(); ++i) {
            const auto& e = data[i];
            // Non-vehicles accept two manual-control flags; vehicles also accept three auto-fire and deployment flags.
            constexpr unsigned approach = PH_APPROACH_STOP_IN_RANGE | PH_APPROACH_STOP_IN_RANGE_SET;
            const unsigned mask = (i >= units && i < end ? 31u : 5u) | approach;
            const unsigned drop = (e.flags & DropMask) >> DropShift;
            const bool aircraft = i >= end && i < buildings;
            const bool building = i >= buildings;
            if (e.flags & ~(mask | DropMask | timerFlags | uint32_t(PH_IGNORE_FOR_BASE_CENTER) |
                    combatTargeting | (aircraft ? aircraftLoaner : 0u) |
                    (building ? (facilityPower | PH_CLONING_POWERED_OFF | PH_POWER_PLANT_DAMAGE_FACTOR) : 0u)) || !e.name[0] ||
                ((e.flags & aircraftLoaner) && !aircraft) ||
                ((e.flags & PH_AIRCRAFT_IS_A_LOANER) && !(e.flags & PH_AIRCRAFT_IS_A_LOANER_SET)) ||
                ((e.flags & aircraftLoaner) && !(available & 2048u)) ||
                ((e.flags & PH_AUTO_TARGET_OWN_POSITION_SELF) && !(e.flags & PH_AUTO_TARGET_OWN_POSITION)) ||
                ((e.flags & combatTargeting) && !(available & 4096u)) ||
                ((e.flags & facilityPower) && !(available & 8192u)) ||
                ((e.flags & PH_CLONING_POWERED_OFF) && !(available & 16384u)) ||
                ((e.flags & PH_POWER_PLANT_DAMAGE_FACTOR) &&
                    (!(available & 32768u) || header.powerPlantDamageFactors != header.counts[3])) ||
                ((e.flags & PH_APPROACH_STOP_IN_RANGE) && !(e.flags & PH_APPROACH_STOP_IN_RANGE_SET)) ||
                ((e.flags & PH_NO_REARM_UNDER_EMP) && !(e.flags & PH_NO_REARM_UNDER_EMP_SET)) ||
                ((e.flags & PH_NO_REARM_TEMPORAL) && !(e.flags & PH_NO_REARM_TEMPORAL_SET)) ||
                ((e.flags & PH_NO_RELOAD_UNDER_EMP) && !(e.flags & PH_NO_RELOAD_UNDER_EMP_SET)) ||
                ((e.flags & PH_NO_RELOAD_TEMPORAL) && !(e.flags & PH_NO_RELOAD_TEMPORAL_SET)) ||
                ((e.flags & timerFlags) && !(available & 16u)) ||
                ((e.flags & PH_IGNORE_FOR_BASE_CENTER) && !(available & 1024u)) ||
                (e.engineerRepairAmount && (!(available & 128u) || (i >= units && i < buildings))) ||
                drop > 19 || (drop && header.mapVersion < 20)) return false;
        }
        return true;
    }
    bool Write(IStorage* storage) {
        if (!storage || !ValidHeader(1u | (header.warheads ? 2u : 0u) |
            (header.globalFeatures & PH_CRATE_OPTIONS ? 4u : 0u) | (header.weapons ? 8u : 0u) | 16u | 32u | 64u | 128u | 256u | 512u | 1024u | 2048u | 4096u | 8192u | 32768u,header.mapVersion) ||
            Count() != data.size() || !ValidEntries()) return false;
        IStreamPtr stream;
        header.checksum = Checksum();
        if (FAILED(storage->CreateStream(PolicyStream,STGM_CREATE|STGM_WRITE|STGM_SHARE_EXCLUSIVE,0,0,&stream)) ||
            FAILED(Write_Exact(stream,&header,sizeof(header))) ||
            (!data.empty() && FAILED(Write_Exact(stream,data.data(),ULONG(data.size()*sizeof(PolicyEntry))))) ||
            (!warheads.empty() && FAILED(Write_Exact(stream,warheads.data(),ULONG(warheads.size()*sizeof(PolicyEntry))))) ||
            (!weapons.empty() && FAILED(Write_Exact(stream,weapons.data(),ULONG(weapons.size()*sizeof(PolicyEntry))))) ||
            (!unitCrateRerollValues.empty() && FAILED(Write_Exact(stream,unitCrateRerollValues.data(),
                ULONG(unitCrateRerollValues.size()*sizeof(uint32_t))))) ||
            (!powerPlantDamageFactors.empty() && FAILED(Write_Exact(stream,powerPlantDamageFactors.data(),
                ULONG(powerPlantDamageFactors.size()*sizeof(uint32_t)))))) return false;
        for (const auto& list : variables.scope)
            if (!list.empty() && FAILED(Write_Exact(stream,list.data(),ULONG(list.size()*sizeof(VariableEntry))))) return false;
        const auto write = [&](const ScriptListState& list) {
            return (list.ends.empty() || SUCCEEDED(Write_Exact(stream,list.ends.data(),ULONG(list.ends.size()*sizeof(uint32_t))))) &&
                (list.slots.empty() || SUCCEEDED(Write_Exact(stream,list.slots.data(),ULONG(list.slots.size()*sizeof(int32_t)))));
        };
        const auto save = [&](const auto& list) {
            return list.empty() || SUCCEEDED(Write_Exact(stream,list.data(),ULONG(list.size()*sizeof(list[0]))));
        };
        return write(scripts) && write(targets) && save(nodes) && save(edges) && save(routes) && save(bannerTypes) && save(banners) &&
            save(limitGroups) && save(limitTerms);
    }
    bool Read(IStorage* storage, uint32_t available, uint32_t mapAvailable = 0) {
        IStreamPtr stream;
        STATSTG stat{};
        if (!storage || FAILED(storage->OpenStream(PolicyStream,nullptr,STGM_READ|STGM_SHARE_EXCLUSIVE,0,&stream)) ||
            FAILED(stream->Stat(&stat,STATFLAG_NONAME)) || FAILED(Read_Exact(stream,&header,sizeof(header))) ||
            !ValidHeader(available,mapAvailable) || stat.cbSize.QuadPart != sizeof(header)+Bytes()) return false;
        try {
            data.resize(size_t(Count()));
            warheads.resize(header.warheads);
            weapons.resize(header.weapons);
            unitCrateRerollValues.resize(header.unitCrateRerolls);
            powerPlantDamageFactors.resize(header.powerPlantDamageFactors);
            for (unsigned n = 0; n != 3; ++n) variables.scope[n].resize(header.variables[n]);
            scripts.ends.resize(header.scriptGroups);
            scripts.slots.resize(header.scriptSlots);
            targets.ends.resize(header.targetGroups);
            targets.slots.resize(header.targetSlots);
            nodes.resize(header.conditionNodes);
            edges.resize(header.conditionEdges);
            routes.resize(header.routeWords);
            bannerTypes.resize(header.bannerTypes);
            banners.resize(header.banners);
            limitGroups.resize(header.limitGroups);
            limitTerms.resize(header.limitTerms);
        } catch (const std::bad_alloc&) { return false; }
        if (!data.empty() && FAILED(Read_Exact(stream,data.data(),ULONG(data.size()*sizeof(PolicyEntry))))) return false;
        if (!warheads.empty() &&
            FAILED(Read_Exact(stream,warheads.data(),ULONG(warheads.size()*sizeof(PolicyEntry))))) return false;
        if (!weapons.empty() &&
            FAILED(Read_Exact(stream,weapons.data(),ULONG(weapons.size()*sizeof(PolicyEntry))))) return false;
        if (!unitCrateRerollValues.empty() &&
            FAILED(Read_Exact(stream,unitCrateRerollValues.data(),ULONG(unitCrateRerollValues.size()*sizeof(uint32_t))))) return false;
        if (!powerPlantDamageFactors.empty() &&
            FAILED(Read_Exact(stream,powerPlantDamageFactors.data(),ULONG(powerPlantDamageFactors.size()*sizeof(uint32_t))))) return false;
        for (auto& list : variables.scope)
            if (!list.empty() && FAILED(Read_Exact(stream,list.data(),ULONG(list.size()*sizeof(VariableEntry))))) return false;
        const auto read = [&](ScriptListState& list) {
            return (list.ends.empty() || SUCCEEDED(Read_Exact(stream,list.ends.data(),ULONG(list.ends.size()*sizeof(uint32_t))))) &&
                (list.slots.empty() || SUCCEEDED(Read_Exact(stream,list.slots.data(),ULONG(list.slots.size()*sizeof(int32_t)))));
        };
        const auto load = [&](auto& list) {
            return list.empty() || SUCCEEDED(Read_Exact(stream,list.data(),ULONG(list.size()*sizeof(list[0]))));
        };
        return read(scripts) && read(targets) && load(nodes) && load(edges) && load(routes) &&
            load(bannerTypes) && load(banners) && load(limitGroups) && load(limitTerms) &&
            header.checksum == Checksum() && ValidEntries(available);
    }
};

// Only bound during the synchronous post-fixup phase. Clear_Scenario and
// preflight failures never publish data from an uncommitted load.
inline thread_local PolicyBlock* restoringPolicy{};
struct PolicyRestore {
    PolicyBlock* prior;
    explicit PolicyRestore(PolicyBlock& block) : prior(restoringPolicy) { restoringPolicy = &block; }
    ~PolicyRestore() { restoringPolicy = prior; }
};
uint32_t PolicyVersion();
uint32_t VariableVersion();
bool CapturePolicy(PolicyBlock& block);
bool MatchesPolicyTypes(const PolicyBlock& block);
}
