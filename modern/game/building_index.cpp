// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#include "always.h"
#include "geometry.h"
#include "building_index.h"
#include "extensions/shields.h"
#include "extensions/yrpp_b2_followup_access.h"
#include "enhancer_preview.h"
#include "production_admission.h"
#if defined(YR_X64_DX11)
#include "water_animation.h"
#include "extensions/production_art.h"
#include "anim.h"
#include "animtype.h"
#include "display/water_settings.h"
#endif
#include "extensions/power_enhancer.h"
#include "extensions/service_lookup.h"
#include "extensions/rule_views.h"
#include "extensions/rules_session.h"
#include "extensions/core_policy.h"
#include "extensions/counter_runtime.h"
#include "ares_firestorm.h"
#include "ares_requirements.h"
#include "building.h"
#include "builtype.h"
#include "house.h"
#include "rules.h"
#include "_rules.h"
#include "super.h"
#include "suprtype.h"
#include "globals.h"
#include <array>
#include <bit>
#include <map>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace BuildingIndex {
namespace {
struct Record {
    HouseClass* Owner = nullptr;
    TechnoTypeClass const* Boon = nullptr;
    std::array<int, BUILDING_UPGRADE_MAX> Upgrades{-1, -1, -1};
    AresRequirements::Provider Plans;
    bool Academy = false, Cloner = false, Forwarder = false;
    int Unscored = -1;
    int FactorySlot = -1;
    bool ExcludeBonus = false;
    int CoreExit = -1;
    int Source = -1, Tunnel = 0, Enhancer = -1, ShieldProvider = -1;
    bool FirestormWall = false, Station = false, Dock = false;
    std::uint64_t Token = 0, FactoryToken = 0;
};
struct OwnerState {
    AresRequirements::OwnerPlans Plans;
    std::array<int, 8> ExcludedFactories{};
    std::vector<unsigned> Upgrades;
    std::unordered_map<int, unsigned> Unscored;
    std::unordered_map<int,std::map<int,BuildingClass*>> Enhancers;
    std::unordered_map<int,std::map<std::uint64_t,BuildingClass*>> CoreExits;
    RingPreview preview;
    struct Supply { std::uint64_t Revision = 0; bool Online = false; };
    std::uint64_t PowerRevision = 0;
    std::vector<unsigned> SourceCounts, OnlineSources;
    std::vector<Supply> SupplyByUnit;
    std::unordered_map<int, std::map<int, BuildingClass*>> Tunnels;
    std::unordered_map<TechnoTypeClass const*, unsigned> Boons;
    std::array<std::map<std::uint64_t, BuildingClass*>, 8> Factories;
    std::map<std::uint64_t, BuildingClass*> Academies, Cloners, Docks;
    std::map<std::uint64_t, BuildingClass*> Walls;
    std::unordered_set<BuildingClass const*> Buildings;
};
struct Index {
    YR::ECS::BuildableSlots buildables;
    YR::ECS::BuildableSlots placement;
    int placementType = -1;
    std::unordered_map<HouseClass const*,YR::ECS::BuildableSlots> receivers;
    std::uint64_t receiverGeneration = 1;
    std::map<int, BuildingClass*> Forwarders;
    std::unordered_map<BuildingClass const*, Record> Buildings;
    std::unordered_map<HouseClass const*, OwnerState> Owners;
    std::unordered_map<HouseClass const*, std::map<int, BuildingClass const*>> SuperOwners;
    std::uint64_t Sequence = 0, Revision = 1, PowerConfig = 1;
};
Index& State() { static Index state; return state; }
bool PotentialReceiver(BuildingTypeClass const& type)
{
    // Upgrades can be installed inside a callback, before Synchronize.
    return type.IsRadar || type.SpySat || type.Upgrades || (Rule && Rule->WallTower == &type);
}
bool SuppliesSuper(BuildingTypeClass const* type)
{
    return type && (type->SuperWeapon != SUPER_NONE || type->SuperWeapon2 != SUPER_NONE || type->ExtraSupers.Count());
}
int FactorySlot(RTTIType type, bool naval)
{
    int slot;
    switch (type) {
    case RTTI_UNITTYPE: slot = 0; break;
    case RTTI_INFANTRYTYPE: slot = 2; break;
    case RTTI_AIRCRAFTTYPE: slot = 4; break;
    case RTTI_BUILDINGTYPE: slot = 6; break;
    default: return -1;
    }
    return slot + (naval ? 1 : 0);
}
void Adjust(OwnerState& state, Record const& record, bool add,BuildingClass const* building)
{
    if (record.ShieldProvider>=0)
        GameExtensions::Shield::RegisterProvider(record.Owner->Fetch_ID(),record.ShieldProvider,building,add);
    if (record.ExcludeBonus) state.ExcludedFactories[record.FactorySlot] += add ? 1 : -1;
    if (record.Unscored >= 0) {
        if (add) ++state.Unscored[record.Unscored];
        else if (auto it = state.Unscored.find(record.Unscored); it != state.Unscored.end() && !--it->second)
            state.Unscored.erase(it);
    }
    if (record.Source >= 0) {
        const auto id = unsigned(record.Source);
        if (state.SourceCounts.size() <= id) {
            state.SourceCounts.resize(id + 1);
            state.OnlineSources.resize(id / 32 + 1);
        }
        auto& count = state.SourceCounts[id];
        if (add ? ++count == 1 : --count == 0) {
            state.OnlineSources[id / 32] ^= 1u << (id % 32);
            state.PowerRevision = ++State().Revision;
        }
    }
    if (record.Boon) {
        if (add) ++state.Boons[record.Boon];
        else if (auto it = state.Boons.find(record.Boon); it != state.Boons.end() && !--it->second)
            state.Boons.erase(it);
        record.Owner->Production_Status_Changed();
    }
    if (record.Plans.Country >= 0) {
        state.Plans.Adjust(record.Plans, record.FactorySlot, add);
        record.Owner->Production_Status_Changed();
    }
    // Every installed slot contributes once; the engine has exactly three slots.
    for (int type : record.Upgrades) {
        if (type < 0) continue;
        if (add) {
            if (state.Upgrades.size() <= static_cast<std::size_t>(type)) state.Upgrades.resize(type + 1);
            ++state.Upgrades[type];
        } else if (static_cast<std::size_t>(type) < state.Upgrades.size() && state.Upgrades[type]) {
            --state.Upgrades[type];
        }
        record.Owner->Production_Status_Changed();
    }
}
}

std::map<int, BuildingClass*> const& Forwarders() { return State().Forwarders; }
bool IsEnhancer(int id)
{
    const auto* e=GameExtensions::Lookup<YR_PowerEnhancerV1>(YR_POWER_ENHANCER_SERVICE,1);
    return e && e->source && e->source(id)!=0;
}
int32_t __cdecl CountEnhancers(void* context,int32_t source,int32_t radius)
{
    auto* plant=static_cast<TechnoClass const*>(context);
    if (!plant || !plant->House) return 0;
    return CountGrid(plant->House,plant,source,radius);
}
struct RingRequest {
    const HouseClass* house;
    std::uint64_t key;
};
static OwnerState* RingOwner(const HouseClass* house) noexcept
{
    auto& owners = State().Owners;
    const auto it = owners.find(house);
    return it == owners.end() ? nullptr : &it->second;
}
static int32_t __cdecl CollectRings(void* context,int32_t source,int32_t radius) noexcept
{
    const auto range=radius/CELL_LEPTON;
    if (range<=0) return 0;
    const auto& request = *static_cast<const RingRequest*>(context);
    auto* owner = RingOwner(request.house);
    if (!owner || owner->preview.collecting != request.key) return 0;
    auto& preview = owner->preview;
    const auto group = owner->Enhancers.find(source);
    if (!preview.revision || group == owner->Enhancers.end()) return 0;
    // Only when the cursor, recipient, rules or membership changes. Each
    // powered source of a matching type has an independent distance test.
    try {
        for (auto [id,building]:group->second) {
            const Coord at=building->Get_Coord();
            const auto cell=at.As_Cell();
            const int64_t dx=cell.X-preview.center.X,dy=cell.Y-preview.center.Y;
            if (4*(dx*dx+dy*dy)<=9LL*range*range) preview.rings.push_back({at,range});
        }
    } catch (...) {
        preview.rings.clear();
        preview.revision=0;
    }
    return 0; // Discover matching types without applying any power modifier.
}
std::span<const Ring> EnhancerPreview(const HouseClass* house,int plant,Cell center)
{
    const auto rev=GameExtensions::RuleViews::EnhancerPreviewRevision();
    if (!rev || !house || plant<0) return {};
    auto* owner = RingOwner(house);
    if (!owner || owner->Enhancers.empty()) return {};
    return RingPreview::Collect(owner->preview, plant, center, rev, [&]() -> RingPreview* {
        auto* current = RingOwner(house);
        return current ? &current->preview : nullptr;
    }, [&](std::uint64_t key) {
        const auto* e = GameExtensions::Lookup<YR_PowerEnhancerV1>(YR_POWER_ENHANCER_SERVICE,1);
        if (!e || !e->adjust || !e->source || !e->reset || !e->configure) return false;
        RingRequest request{house, key};
        double factor = 1.;
        int64_t bonus = 0;
        // This is a source discovery request. CollectRings intentionally
        // reports zero bonuses, so no power modifier is a valid outcome.
        e->adjust(plant, &request, CollectRings, &factor, &bonus);
        return rev == GameExtensions::RuleViews::EnhancerPreviewRevision();
    });
}
static int GridSources(const HouseClass* house,const TechnoClass* plant,
    const Coord* center,int source,int radius,int footprint)
{
    if (!house || (radius>0 && !plant && !center)) return 0;
    // Virtual grants have no origin. Never use them for a local radius.
    int hidden=0;
    if (radius<=0 && house->CounterData) {
        const bool powered=house->Power_Fraction()>=1.;
        const bool outage=int(house->PowerBlackoutTimer)!=0;
        if (GameExtensions::B2::Choose(YR_B2_VIRTUAL_GRID,house->HeapID,source,powered,outage,powered && !outage))
            hidden=GameExtensions::Counters::VirtualCount(*house,source);
    }
    auto& owners=State().Owners;
    auto owner=owners.find(house);
    if (owner==owners.end()) return hidden;
    auto group=owner->second.Enhancers.find(source);
    if (group==owner->second.Enhancers.end()) return hidden;
    if (radius<=0) return hidden+int((std::min)(size_t(INT_MAX-hidden),group->second.size()));
    // Existing plants use ObjectClass::Distance(target). A hypothetical
    // plant supplies the identical foundation deduction without inserting
    // a temporary object, updating ownership or changing the power grid.
    // A nonzero range depends on the queried plant's exact center. Only
    // test this owner's live sources of this specific configured type on
    // a power query. A per-plant cache would need cascading invalidation.
    int count=0;
    for (const auto& entry:group->second)
        if (plant ? entry.second->Distance(plant)<=radius :
            entry.second->Distance(*center)-footprint<=radius) ++count;
    return count;
}
int CountGrid(const HouseClass* house,const TechnoClass* plant,int source,int radius)
{
    return GridSources(house,plant,nullptr,source,radius,0);
}
int CountGridAt(const HouseClass* house,const Coord& center,int source,int radius,int footprint)
{
    return GridSources(house,nullptr,&center,source,radius,footprint);
}

// The lowest live ID owns the one serialized Cargo chain. Moving the head
// and count together avoids re-limboing occupants or reversing their order.
static void MoveCargo(BuildingClass* from, BuildingClass* to)
{
    if (from != to) from->Cargo.TransferTo(to->Cargo);
}
BuildingClass* TunnelHost(BuildingClass const& entrance)
{
    auto& owners = State().Owners;
    auto found = owners.find(entrance.House);
    if (found == owners.end()) return nullptr;
    auto& networks = found->second.Tunnels;
    auto it = networks.find(entrance.Class->Tunnel.ID);
    return it == networks.end() ? nullptr : it->second.begin()->second;
}

void Remove(BuildingClass const* building)
{
    auto& index = State();
    auto record = index.Buildings.find(building);
    if (record == index.Buildings.end()) return;
    if (record->second.Forwarder) index.Forwarders.erase(building->Fetch_ID());
    if (record->second.Station) GameExtensions::Counters::DropStation(*building);
    auto owner = index.Owners.find(record->second.Owner);
    if (owner != index.Owners.end()) {
        if (int id=record->second.Enhancer; id>=0) {
            record->second.Owner->RecalcPower=true;
            owner->second.preview.revision=0;
            auto& groups=owner->second.Enhancers;
            if (auto it=groups.find(id);it!=groups.end()) {
                it->second.erase(building->Fetch_ID());
                if (it->second.empty()) groups.erase(it);
            }
        }
        if (int id = record->second.Tunnel) {
            auto& networks = owner->second.Tunnels;
            auto it = networks.find(id);
            if (it != networks.end()) {
                auto& entries = it->second;
                auto* previous = entries.begin()->second;
                entries.erase(building->Fetch_ID());
                if (entries.empty()) networks.erase(it);
                else MoveCargo(previous, entries.begin()->second);
            }
        }
        Adjust(owner->second, record->second, false,building);
        if (record->second.FactorySlot >= 0) owner->second.Factories[record->second.FactorySlot].erase(record->second.FactoryToken);
        if (record->second.CoreExit>=0) {
            auto& groups=owner->second.CoreExits;
            if (auto it=groups.find(record->second.CoreExit);it!=groups.end()) {
                it->second.erase(record->second.Token);
                if (it->second.empty()) groups.erase(it);
            }
        }
        if (record->second.Academy) owner->second.Academies.erase(record->second.Token);
        if (record->second.Dock) owner->second.Docks.erase(record->second.Token);
        if (record->second.Cloner) owner->second.Cloners.erase(record->second.Token);
        if (record->second.FirestormWall) owner->second.Walls.erase(record->second.Token);
        owner->second.Buildings.erase(building);
        if (owner->second.Buildings.empty()) index.Owners.erase(owner);
    }
    index.Buildings.erase(record);
}

void Synchronize(BuildingClass* building)
{
    if (!building || !building->Class || !building->House || building->IsInLimbo || !building->IsActive) {
        Remove(building);
        return;
    }
    Record next;
    next.Owner = building->House;
    if (GameExtensions::Shield::WatchBuilding(building->Class->HeapID))
        next.ShieldProvider=building->Class->HeapID;
    next.Dock = building->Class->NumberOfDocks>0;
    if (const auto* core=GameExtensions::Lookup<YR_CorePolicyV1>(YR_CORE_POLICY_SERVICE,1);
        core && core->is_exit && core->is_exit(building->Class->HeapID))
        next.CoreExit=building->Class->HeapID;
    if (building->WasOnline && building->IsOn && building->IsPoweredOn && building->IsDown &&
        building->Strength>0 && !building->EMPLockRemaining && !building->IsBeingWarpedOut() &&
        IsEnhancer(building->Class->HeapID)) next.Enhancer=building->Class->HeapID;
    // ABQuantity skips DontScore. Include only these types in the extra index.
    if (building->Class->DontScore && building->Strength > 0)
        next.Unscored = building->Class->Fetch_Heap_ID();
    if (building->Class->Tunnel.ID && building->Strength > 0 && building->Get_Mission() != MISSION_DECONSTRUCTION)
        next.Tunnel = building->Class->Tunnel.ID;
    if (building->Class->IsPowerProvider && building->WasOnline && building->IsOn &&
        building->IsPoweredOn && building->IsDown && building->Strength > 0 &&
        unsigned(building->Class->HeapID) < unsigned(BuildingTypes.Count()))
        next.Source = building->Class->HeapID;
    if (building->Class->SecretLab) next.Boon = building->FUN_00459840();
    next.FactorySlot = FactorySlot(building->Class->ToBuild, building->Class->Naval);
    if (next.FactorySlot >= 0) {
        const auto* v = GameExtensions::RuleViews::Type(building->Class);
        next.ExcludeBonus = v && (v->factory_rules.present & 2u) && v->factory_rules.exclude_from_multiple_factory_bonus;
    }
    next.Plans = AresRequirements::Source(*building, next.FactorySlot);
    next.Academy = building->Class->FactoryRules.IsAcademy();
    next.Cloner = AresFactories::IsCloner(*building->Class);
    next.FirestormWall = building->Class->IsFirestormWall;
    next.Forwarder = AresPrism::CanForward(*building->Class);
    next.Station=GameExtensions::Counters::IsStation(*building);
    bool upgraded = false;
    // Read only the installed slots when an upgrade or presence event changes them.
    for (int slot = 0; slot < BUILDING_UPGRADE_MAX && slot < building->UpgradeLevel; ++slot) {
        if (auto* type = building->Upgrades[slot]) {
            const int id = type->Fetch_Heap_ID();
            if (id >= 0 && id < BuildingTypes.Count()) { next.Upgrades[slot] = id; upgraded = true; }
        }
    }
    if (next.ShieldProvider<0 && !next.Dock && !next.Station && next.CoreExit<0 && next.Enhancer<0 && next.Unscored < 0 && !next.Tunnel && next.Source < 0 && !next.Boon && !next.FirestormWall && !next.Academy && !next.Cloner && !next.Forwarder && next.FactorySlot < 0 && !upgraded && next.Plans.Country < 0) { Remove(building); return; }
    auto& index = State();
    auto previous = index.Buildings.find(building);
    if (previous != index.Buildings.end() && previous->second.Owner == next.Owner &&
        previous->second.CoreExit == next.CoreExit && previous->second.Enhancer == next.Enhancer &&
        previous->second.Unscored == next.Unscored && previous->second.Tunnel == next.Tunnel &&
        previous->second.Academy == next.Academy && previous->second.Cloner == next.Cloner &&
        previous->second.FirestormWall == next.FirestormWall &&
        previous->second.ExcludeBonus == next.ExcludeBonus &&
        previous->second.Dock == next.Dock && previous->second.Station == next.Station && previous->second.Forwarder == next.Forwarder && previous->second.FactorySlot == next.FactorySlot) {
        if (previous->second.Upgrades == next.Upgrades && previous->second.Plans == next.Plans &&
            previous->second.ShieldProvider==next.ShieldProvider && previous->second.Source == next.Source && previous->second.Boon == next.Boon) return;
        auto& owner = index.Owners.at(next.Owner);
        Adjust(owner, previous->second, false,building);
        Adjust(owner, next, true,building);
        previous->second.Source = next.Source;
        previous->second.ShieldProvider=next.ShieldProvider;
        previous->second.Upgrades = next.Upgrades;
        previous->second.Boon = next.Boon;
        previous->second.Plans = next.Plans;
        return;
    }
    // Other roles can change without removing this factory from its owner's
    // Buildings order. Keep its existing lane position, but let newly added
    // providers/exits receive a fresh Token for their bounded enumerations.
    if (previous != index.Buildings.end() && previous->second.Owner == next.Owner &&
        previous->second.FactorySlot == next.FactorySlot)
        next.FactoryToken = previous->second.FactoryToken;
    Remove(building);
    auto& owner = index.Owners[next.Owner];
    if (next.Enhancer>=0) {
        owner.preview.revision=0;
        owner.Enhancers[next.Enhancer].emplace(building->Fetch_ID(),building);
        next.Owner->RecalcPower=true;
    }
    Adjust(owner, next, true,building);
    if (next.Tunnel) {
        auto& entries = owner.Tunnels[next.Tunnel];
        auto* old = entries.empty() ? building : entries.begin()->second;
        entries.emplace(building->Fetch_ID(), building);
        auto* first = entries.begin()->second;
        MoveCargo(old, first);
        MoveCargo(building, first); // Restored occupants may register after an empty entrance.
    }
    if (next.Dock || next.CoreExit>=0 || next.FirestormWall || next.FactorySlot >= 0 || next.Academy || next.Cloner)
        next.Token = ++index.Sequence;
    if (next.FirestormWall) owner.Walls.emplace(next.Token, building);
    if (next.Academy) owner.Academies.emplace(next.Token, building);
    if (next.Dock) owner.Docks.emplace(next.Token,building);
    if (next.Cloner) owner.Cloners.emplace(next.Token, building);
    if (next.Forwarder) index.Forwarders.emplace(building->Fetch_ID(), building);
    if (next.Station) GameExtensions::Counters::TrackStation(*building);
    if (next.CoreExit>=0) owner.CoreExits[next.CoreExit].emplace(next.Token,building);
    if (next.FactorySlot >= 0) {
        if (!next.FactoryToken) next.FactoryToken = next.Token;
        owner.Factories[next.FactorySlot].emplace(next.FactoryToken, building);
    }
    owner.Buildings.insert(building);
    index.Buildings.emplace(building, next);
}

int BonusFactories(HouseClass const* owner, RTTIType type, bool naval, int active)
{
    // The physical count still determines prerequisites, exits and queue admission.
    if (active <= 0 || !GameExtensions::RulesActive()) return active;
    const int slot = FactorySlot(type, naval);
    const auto& owners = State().Owners;
    const auto found = owners.find(owner);
    if (slot < 0 || found == owners.end()) return active;
    const auto& counts = found->second.ExcludedFactories;
    const int excluded = type == RTTI_UNITTYPE ? counts[slot] : counts[slot & ~1] + counts[slot | 1];
    return active > excluded ? active - excluded : 0;
}

unsigned FactoryCountries(HouseClass const* owner, RTTIType type, bool naval)
{
    const int slot = FactorySlot(type, naval);
    auto found = State().Owners.find(owner);
    return found == State().Owners.end() || slot < 0 ? 0u : found->second.Plans.Countries(slot);
}

void RegisterSources(TechnoTypeClass const& unit)
{
    // Only mark referenced types while parsing rules. A later map override can
    // leave an unused provider marked, but only the current mask grants power.
    State().PowerConfig = ++State().Revision;
    auto const& mask = unit.PoweredBy.Words;
    for (int word = 0; word < mask.Count(); ++word) {
        for (unsigned bits = mask[word]; bits; bits &= bits - 1) {
            const int id = word * 32 + std::countr_zero(bits);
            if (id < BuildingTypes.Count() && BuildingTypes[id]) BuildingTypes[id]->IsPowerProvider = true;
        }
    }
}

bool HasPower(HouseClass const* owner, TechnoTypeClass const& unit)
{
    auto& index = State();
    auto found = index.Owners.find(owner);
    if (found == index.Owners.end()) return false;
    auto& state = found->second;
    const auto id = unsigned(unit.Fetch_Heap_ID());
    if (id >= unsigned(UnitTypes.Count())) return false;
    if (state.SupplyByUnit.size() <= id) state.SupplyByUnit.resize(id + 1);
    auto& cached = state.SupplyByUnit[id];
    // Changes in another house do not invalidate this owner's answers.
    const auto revision = (std::max)(state.PowerRevision, index.PowerConfig);
    if (cached.Revision != revision) {
        cached = {revision, false};
        auto const& mask = unit.PoweredBy.Words;
        const int words = (std::min)(mask.Count(), int(state.OnlineSources.size()));
        for (int i = 0; i < words; ++i) {
            if (mask[i] & state.OnlineSources[i]) {
                cached.Online = true;
                break;
            }
        }
    }
    return cached.Online;
}

bool HasBoon(HouseClass const* owner, TechnoTypeClass const* type)
{
    auto found = State().Owners.find(owner);
    return found != State().Owners.end() && found->second.Boons.contains(type);
}

void SuperMembership(HouseClass const& owner, BuildingClass const& site, bool enrolled)
{
    // This identity follows the owner's actual building list. A foundation is
    // visible there before generic economic roles are registered; a selling
    // tunnel may retire those roles before leaving that list.
    bool supplies = enrolled && SuppliesSuper(site.Class);
    if (enrolled && !supplies)
        for (int slot = 0; slot < BUILDING_UPGRADE_MAX; ++slot)
            if (SuppliesSuper(site.Upgrades[slot])) { supplies = true; break; }
    auto& owners = State().SuperOwners;
    if (supplies) {
        owners[&owner].insert_or_assign(site.Fetch_ID(), &site);
    } else if (auto found = owners.find(&owner); found != owners.end()) {
        found->second.erase(site.Fetch_ID());
        if (found->second.empty()) owners.erase(found);
    }
}

void SuperProviders(HouseClass const& owner, unsigned char* states, int count)
{
    if (!states || count <= 0) return;
    const int limit = (std::min)(count, owner.SuperWeapon.Count());
    if (!limit) return;
    const auto found = State().SuperOwners.find(&owner);
    if (found == State().SuperOwners.end()) return;
    // Sidebar/power refresh needs current IsOn, EMP and Firestorm power, not a
    // cached readiness answer. Visit only this owner's physical suppliers;
    // maintaining every power/EMP dependency would cost more events/storage.
    // The pure 0/1/2 fold is commutative: stable IDs never choose a game action.
    for (const auto& [id, site] : found->second) {
        if (!site->IsActive || site->IsInLimbo || site->House != &owner) continue;
        const auto provide = [&](int slot) {
            if (unsigned(slot) >= unsigned(limit) || states[slot] == 2) return;
            const bool online = site->IsOn && !site->EMPLockRemaining &&
                (owner.SuperWeapon[slot]->Class->Type != SUPER_FIRESTORM ||
                    (site->Class && site->IsPoweredOn && site->IsPowerOnline()));
            states[slot] = online ? 2 : 1;
        };
        const auto slots = [&](BuildingTypeClass const* type) {
            if (!type) return;
            provide(type->SuperWeapon);
            provide(type->SuperWeapon2);
            for (int n = 0; n < type->ExtraSupers.Count(); ++n) provide(type->ExtraSupers[n]);
        };
        slots(site->Class);
        for (int n = 0; n < BUILDING_UPGRADE_MAX; ++n) slots(site->Upgrades[n]);
    }
}

unsigned UnscoredCount(HouseClass const* owner, int type)
{
    const auto& owners = State().Owners;
    const auto it = owners.find(owner);
    if (it == owners.end()) return 0;
    const auto count = it->second.Unscored.find(type);
    return count != it->second.Unscored.end() ? count->second : 0;
}

bool HasUnscored(HouseClass const* owner, int type)
{
    return UnscoredCount(owner, type) != 0;
}

bool HasUpgrade(HouseClass const* owner, int type)
{
    return UpgradeCount(owner, type) != 0;
}

unsigned UpgradeCount(HouseClass const* owner, int type)
{
    auto found = State().Owners.find(owner);
    return found != State().Owners.end() && type >= 0 &&
        static_cast<std::size_t>(type) < found->second.Upgrades.size() ? found->second.Upgrades[type] : 0;
}

void AvailableDocks(const HouseClass& owner,ProductionAdmission::Docks& docks)
{
    const auto found=State().Owners.find(&owner);
    if (found==State().Owners.end()) return;
    // One aircraft admission pass. Selling and construction change between
    // registry events, so consult live missions of this owner's docks only.
    for (const auto& [token,building]:found->second.Docks) docks.Add(*building);
}

Candidate NextFactory(HouseClass const* owner, RTTIType type, bool naval, std::uint64_t after)
{
    const int slot = FactorySlot(type, naval);
    auto found = State().Owners.find(owner);
    if (found == State().Owners.end() || slot < 0) return {};
    auto const& factories = found->second.Factories[slot];
    auto next = factories.upper_bound(after);
    return next == factories.end() ? Candidate{} : Candidate{next->second, next->first};
}
Candidate NextCoreExit(HouseClass const* owner,int type,std::uint64_t after)
{
    auto found=State().Owners.find(owner);
    if (found==State().Owners.end()) return {};
    auto it=found->second.CoreExits.find(type);
    if (it==found->second.CoreExits.end()) return {};
    auto next=it->second.upper_bound(after);
    return next==it->second.end() ? Candidate{} : Candidate{next->second,next->first};
}
Candidate NextProvider(HouseClass const* owner, bool academy, std::uint64_t after)
{
    auto found = State().Owners.find(owner);
    if (found == State().Owners.end()) return {};
    auto const& providers = academy ? found->second.Academies : found->second.Cloners;
    auto next = providers.upper_bound(after);
    return next == providers.end() ? Candidate{} : Candidate{next->second, next->first};
}
std::uint64_t LastToken() { return State().Sequence; }
Candidate NextWall(HouseClass const* owner, std::uint64_t after)
{
    auto found = State().Owners.find(owner);
    if (found == State().Owners.end()) return {};
    auto const& walls = found->second.Walls;
    auto next = walls.upper_bound(after);
    return next == walls.end() ? Candidate{} : Candidate{next->second, next->first};
}

void EditBuildableSlots(HouseClass const* owner, int first, bool erased)
{
    auto& index = State();
    index.buildables.Edit(owner, first, erased);
    // Drop the affected suffix lazily. No shifting a second list of slots
    // while the player is no longer placing this type.
    index.placement.Edit(owner, first, false);
    const auto it = index.receivers.find(owner);
    if (it != index.receivers.end()) it->second.Edit(owner, first, erased);
}
void InvalidateBuildables() { State().buildables.Reset(); }
void InvalidateRadarSlots()
{
    auto& index = State();
    if (index.receivers.empty()) return;
    ++index.receiverGeneration;
    index.receivers.clear();
}

void RadarTypeChanged(HouseClass const& owner, BuildingTypeClass const& before, BuildingTypeClass const& after)
{
    // In-place conversion keeps the physical list intact. Only a change of
    // eligibility needs a new projection; radar <-> satellite is a live read.
    auto& index = State();
    if (index.placementType == before.HeapID || index.placementType == after.HeapID)
        index.placement.Forget(&owner);
    if (PotentialReceiver(before) == PotentialReceiver(after)) return;
    auto& rows = State().receivers;
    if (const auto it = rows.find(&owner); it != rows.end()) it->second.Reset(&owner);
}

int NextRadarSlot(HouseClass const& owner, YR::ECS::BuildableSlots::Cursor& cursor)
{
    auto& index = State();
    if (cursor.roster != index.receiverGeneration) {
        // A rebuilt row can have the same local revision. Resume by numeric
        // position, never by an offset from the discarded list.
        cursor.revision = 0;
        cursor.roster = index.receiverGeneration;
    }
    if (!owner.Buildings.Count()) return -1;
    return index.receivers[&owner].Next(owner, owner.Buildings.Count(), cursor, [&](int slot) {
        const auto* site = owner.Buildings[slot];
        const auto* type = site ? site->Class : nullptr;
        // Keep all possible hosts. Each consumer tests the live slot contents.
        return type && (site->UpgradeLevel || PotentialReceiver(*type));
    });
}

int NextPlacementSlot(const HouseClass& owner, int type, YR::ECS::BuildableSlots::Cursor& cursor)
{
    auto& index = State();
    if (index.placementType != type) {
        index.placementType = type;
        index.placement.Reset(&owner);
    }
    return index.placement.Next(owner, owner.Buildings.Count(), cursor, [&](int slot) {
        const auto* site = owner.Buildings[slot];
        return site && site->Class && site->Class->HeapID == type;
    });
}

bool PlacementCurrent(const HouseClass& owner, const YR::ECS::BuildableSlots::Cursor& cursor)
{
    return State().placement.Current(owner, cursor);
}

int NextBuildableSlot(HouseClass const& owner, YR::ECS::BuildableSlots::Cursor& cursor)
{
    return State().buildables.Next(owner, owner.Buildings.Count(), cursor, [&](int slot) {
        const auto* site = owner.Buildings[slot];
        return site && site->Class && FactorySlot(site->Class->ToBuild, false) >= 0;
    });
}

void Forget(HouseClass const* owner)
{
    AresFirestorm::Forget(owner);
    auto& index = State();
    index.buildables.Forget(owner);
    index.placement.Forget(owner);
    if (index.receivers.erase(owner)) ++index.receiverGeneration;
    index.SuperOwners.erase(owner);
    auto found = index.Owners.find(owner);
    if (found == index.Owners.end()) return;
    // Drop only this owner's indexed records before its address can be reused.
    for (auto* building : found->second.Buildings) {
        index.Forwarders.erase(building->Fetch_ID());
        GameExtensions::Counters::DropStation(*building);
        index.Buildings.erase(building);
    }
    index.Owners.erase(found);
}
void Clear()
{
    GameExtensions::Shield::ResetOnline();
    GameExtensions::Counters::ClearStations();
    auto& index = State();
    index.buildables.Reset();
    index.placement.Reset();
    index.placementType = -1;
    InvalidateRadarSlots();
    index.Forwarders.clear();
    index.Buildings.clear();
    index.Owners.clear();
    index.SuperOwners.clear();
    index.Sequence = 0;
    AresFirestorm::Clear();
}
void Rebuild()
{
    Clear();
#if defined(YR_X64_DX11)
    YR::Display::buildingWaterLines.Clear();
#endif
    // Restored objects contain the authoritative slots and owner-relative factory order.
    for (int house = 0; house < Houses.Count(); ++house) {
        if (auto* owner = Houses[house]) {
            GameExtensions::Counters::RebuildVirtualProduction(*owner);
            if (owner->FirestormDefenseActivated) AresFirestorm::Restore(owner);
            for (int n = 0; n < owner->Buildings.Count(); ++n) {
                auto* building = owner->Buildings[n];
                Synchronize(building);
                if (building) SuperMembership(*owner, *building, true);
#if defined(YR_X64_DX11)
                if (!building || !building->Class || !YR::Display::waterSettings.Reflecting()) continue;
                const auto* type = building->Class;
                for (int slot = 0; slot < BANIM_COUNT; ++slot) {
                    if (auto* anim = building->Anims[slot]) {
                        const auto* roof = slot == BANIM_PRODUCTION && anim->Type
                            ? GameExtensions::RuleViews::RoofArt(type, anim->Type->Name()) : nullptr;
                        const auto& location = (roof ? *roof : type->AnimData[slot]).Location;
                        YR::Display::buildingWaterLines.Bind(anim, YR::Display::Building_Profile(*type),
                            location.X, location.Y);
                    }
                }
#endif
            }
        }
    }
}
}
