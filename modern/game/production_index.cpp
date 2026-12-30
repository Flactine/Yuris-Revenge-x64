// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "geometry.h"
#include "production_index.h"
#include "ecs/factory_schedule.h"
#include "ecs/factory_turn.h"
#include "extensions/rules_session.h"
#include "production_admission.h"
#include "extensions/airport_exit.h"
#include "extensions/core_delivery.h"
#include "extensions/site.h"
#include "extensions/upgrade_work.h"
#include "engine_production.h"
#include "globals.h"
#include "_rules.h"
#include "rules.h"
#include "house.h"
#include "houstype.h"
#include "factory.h"
#include "unit.h"
#include "airctype.h"
#include "builtype.h"
#include <map>
#include <optional>
#include <unordered_map>
#include <tuple>

namespace ProductionIndex {
namespace {
using Order = std::uint64_t;
using Schedule = YR::ECS::FactorySchedule;
namespace Turns = YR::ECS::FactoryTurn;
using Orders = YR::Common::Production::Engine::Orders;
using Key = std::tuple<HouseClass const *, ObjectTypeClass const *, Order>;
struct Record {
    Schedule::Slot clock;
    // Survives a gap between products, unlike the product key below.
    HouseClass const *bound{};
    TechnoClass const *product{};
    HouseClass const *owner{};
    TechnoTypeClass const *type{};
    bool gatherer{},defense{};
    // MSVC allocates buckets even for a default-constructed empty table.
    // Factories without a waiting list need no such allocation.
    std::optional<std::unordered_map<TechnoTypeClass const *, int>> waiting;
    std::int64_t queuedPads{};
    Order padRevision{};
    Order coreRevision{};
    int coreSide{-1}, queuedCores{};
};
Order lastOrder{};
Schedule clocks;
bool rulesActive{};
using OwnerOrder = std::pair<HouseClass const*, Order>;
std::map<OwnerOrder, FactoryClass*> lanes;

void Bind(Record& record, const HouseClass* owner) {
    if (record.bound == owner) return;
    if (record.bound) {
        Turns::Erase(record.clock.factory);
        lanes.erase({record.bound,record.clock.order});
    }
    record.bound = owner;
    if (owner) lanes.emplace(OwnerOrder{owner,record.clock.order},record.clock.factory);
}
std::unordered_map<HouseClass const*,int> defenses;
// Only active independent orders. Stable house IDs also define teardown order.
std::map<int,FactoryClass*> independent;
bool badIndependent{};
std::unordered_map<FactoryClass const *, Record> records;
// Factories is append-only except for stable erases. The ordinal breaks
// ties exactly as that vector does, even if a later factory starts first.
// Pointers partition keys only. No decision depends on address order.
std::map<Key, FactoryClass *> products;
std::unordered_map<TechnoClass const *, FactoryClass *> byProduct;
std::unordered_map<HouseClass const *, std::unordered_map<int, int>> hidden;

// Rule policy survives a rebuild of the derived per-factory records.
bool preorderDocks{};
struct PadRules {
    RulesClass const *rules{};
    int count{};
    Order revision{};
    std::unordered_map<int, int> weights;
    std::unordered_map<CounterClass const *, std::int64_t> active;
    int Weight(int id) const {
        auto it = weights.find(id);
        return it == weights.end() ? 0 : it->second;
    }
    int Weight(TechnoTypeClass const *type) const {
        return type && type->Fetch_RTTI() == RTTI_AIRCRAFTTYPE ? Weight(type->Fetch_Heap_ID()) : 0;
    }
    void Ensure() {
        if (rules == Rule && count == Rule->PadAircraft.Count()) return;
        rules = Rule;
        count = rules->PadAircraft.Count();
        ++revision;
        active.clear();
        weights.clear();
        if (preorderDocks) {
            // Mix reserves one slot per physical AirportBound aircraft,
            // including types absent from PadAircraft. Build once after rule
            // binding/restore, not by scanning aircraft for every order.
            for (int i=0;i<AircraftTypes.Count();++i) {
                const auto* type=AircraftTypes[i];
                if (type && type->IsAirportBound && !GameExtensions::AirportExit::Proxy(type))
                    weights.emplace(type->Fetch_Heap_ID(),1);
            }
            return;
        }
        // Once per rule revision. Preserve duplicate INI entries, which
        // multiply both the active and the reserved count in the old sum.
        for (int i = 0; i < count; ++i)
            if (auto *type = rules->PadAircraft[i]; type && !GameExtensions::AirportExit::Proxy(type)) ++weights[type->Fetch_Heap_ID()];
    }
    void Adjust(CounterClass const *counts, int id, int delta) {
        if (auto it = active.find(counts); it != active.end())
            it->second += std::int64_t(delta) * Weight(id);
    }
} pads;

void Unlink(Record &r) {
    if (!r.product) return;
    products.erase({r.owner, r.type, r.clock.order});
    if (r.gatherer) products.erase({r.owner, nullptr, r.clock.order});
    if (r.defense) {
        auto it=defenses.find(r.owner);
        if (it!=defenses.end() && !--it->second) defenses.erase(it);
        r.defense=false;
    }
    byProduct.erase(r.product);
    r.product = nullptr;
    r.owner = nullptr;
    r.type = nullptr;
}
FactoryClass *First(HouseClass const *owner, ObjectTypeClass const *type) {
    auto it = products.lower_bound({owner, type, 0});
    if (it == products.end() || std::get<0>(it->first) != owner || std::get<1>(it->first) != type) return nullptr;
    return it->second;
}
void AddThief(HouseClass const *owner, int id) {
    if (owner && id >= 0) ++hidden[owner][id];
}
void RemoveThief(HouseClass const *owner, int id) {
    auto house = hidden.find(owner);
    if (house == hidden.end()) return;
    auto &counts = house->second;
    auto it = counts.find(id);
    if (it != counts.end() && !--it->second) counts.erase(it);
    if (counts.empty()) hidden.erase(house);
}
}

int Hidden(HouseClass const &owner, int id) {
    auto house = hidden.find(&owner);
    if (house == hidden.end()) return 0;
    auto it = house->second.find(id);
    return it == house->second.end() ? 0 : it->second;
}
bool DefenseBusy(HouseClass const& owner) {
    return defenses.contains(&owner) || GameExtensions::UpgradeWork::DefenseProduct(owner);
}
FactoryClass* Independent(const HouseClass& h) noexcept {
    const auto it=independent.find(h.Fetch_ID());
    return it==independent.end() ? nullptr : it->second;
}
static bool Separate(const HouseClass& h,const FactoryClass* f) noexcept {
    // Fixed native queue slots. A malformed restored alias must never let a
    // provider claim or delete a house queue, even on failed-load teardown.
    return h.Primary_ForDefenses!=f && h.BuildingFactory!=f && h.AircraftFactory!=f &&
        h.InfantryFactory!=f && h.UnitFactory!=f && h.Primary_ForShips!=f &&
        h.Primary_Unused1!=f && h.Primary_Unused2!=f && h.Primary_Unused3!=f &&
        h.AIProduction[0]!=f && h.AIProduction[1]!=f && h.AIProduction[2]!=f &&
        h.AIProduction[3]!=f && h.AIProduction[4]!=f;
}
bool BindIndependent(FactoryClass& f) noexcept try {
    auto* h=f.Get_House();
    return h && h->Fetch_ID()>0 && f.ModuleProvider && Separate(*h,&f) && independent.emplace(h->Fetch_ID(),&f).second;
} catch (...) { return false; }
void CancelIndependent(const HouseClass& h) {
    auto* f=Independent(h);
    if (!f || f->Get_House()!=&h) return;
    independent.erase(h.Fetch_ID());
    if (!Separate(h,f)) return;
    if (f->Get_Object()) f->Abandon();
    delete f;
}
void StopIndependent() {
    // On disconnect visit only the outstanding module orders, once.
    while (!independent.empty()) {
        auto* f=independent.begin()->second;
        independent.erase(independent.begin());
        if (!f->Get_House() || !Separate(*f->Get_House(),f)) continue;
        if (f->Get_Object()) f->Abandon();
        delete f;
    }
}
bool ValidateIndependent(bool (*registered)(std::uint64_t)) noexcept {
    if (badIndependent) return false;
    // Save/restore barrier only. Check both endpoints after reference fixup.
    for (const auto& [id,f]:independent) {
        auto* h=f->Get_House();
        auto* p=f->Get_Object();
        if (!h || h->Fetch_ID()!=id || h->IsDefeated || h->Is_Human_Player() || h->Is_Player_Control() ||
            !registered(f->ModuleProvider) || !p || p->Fetch_RTTI()!=RTTI_BUILDING ||
            p->House!=h || !p->IsActive || !p->IsInLimbo || p->Strength<=0 || !p->TClass ||
            p->Fetch_ID()<=0 || f->PendingCount() || f->Is_AI_Site() ||
            ProductFactory(*p)!=f || !Separate(*h,f) ||
            static_cast<const BuildingTypeClass*>(p->Techno_Type_Class())->BuildCat!=5) return false;
    }
    return true;
}
void Register(FactoryClass &factory) {
    auto [it,created] = records.try_emplace(&factory);
    if (created) it->second.clock = {&factory,++lastOrder};
}
void ClockChanged(FactoryClass& factory) {
    Turns::Rate::Retire(&factory);
    const auto it = records.find(&factory);
    if (it != records.end() && it->second.bound)
        clocks.Set(it->second.clock,Frame,Orders::ClockDelay(factory));
}
void AwaitChange(FactoryClass& factory) {
    const auto it = records.find(&factory);
    if (it == records.end() || !it->second.bound) return;
    if (!clocks.HasWaiters()) rulesActive = GameExtensions::RulesActive();
    clocks.Set(it->second.clock,Frame,Schedule::AwaitRuleOrPlacement);
}
void RulesChanged() {
    clocks.RulesChanged(Frame);
}
int Advance() {
    if (clocks.HasWaiters() && rulesActive != GameExtensions::RulesActive()) RulesChanged();
    return clocks.Run(Frame,
        [](Schedule::Slot& slot) { slot.factory->AI(); },
        [](const Schedule::Slot& slot) { return Orders::ClockDelay(*slot.factory,true); });
}
void Retime(const HouseClass& owner) {
    // Speed queries run in native registration order. No other house or
    // secondary gatherer key participates in this power-change pass.
    Turns::Retime pass(&owner);
    if (!pass.Live()) return;
    const auto end=lastOrder;
    auto it=lanes.lower_bound({&owner,0});
    while (it!=lanes.end() && it->first.first==&owner && it->first.second<=end) {
        const auto order=it->first.second;
        Turns::Lane lane(it->second);
        Orders::AdjustRate(*it->second);
        if (!pass.Live()) return;
        if (lane.Live()) ++it;
        else it=lanes.upper_bound({&owner,order});
    }
}
void CancelOwner(HouseClass& owner) {
    // AI takeover and emergency liquidation cancel from the tail. Abandon
    // can remove a queue or add a new one, so no iterator crosses it.
    Turns::Cancel pass(&owner);
    if (!pass.Live()) return;
    Order before = lastOrder;
    while (before) {
        auto it = lanes.upper_bound({&owner,before});
        if (it == lanes.begin() || (--it)->first.first != &owner) break;
        const Order order = it->first.second;
        before = order-1;
        auto* f = it->second;
        Turns::Lane lane(f);
        f->Suspend();
        f->Abandon();
        if (!pass.Live()) return;
        if (lane.Live()) delete f;
        if (!pass.Live()) return;
    }
}
void Remove(FactoryClass &factory) {
    Turns::Erase(&factory);
    if (factory.ModuleProvider && !independent.empty()) {
        auto* h=factory.Get_House();
        if (h && Independent(*h)==&factory) independent.erase(h->Fetch_ID());
    }
    auto it = records.find(&factory);
    if (it == records.end()) return;
    auto& r = it->second;
    clocks.Remove(r.clock);
    Bind(r,nullptr);
    Unlink(r);
    records.erase(it);
}
void ProductChanged(FactoryClass &factory) {
    Turns::Changed(&factory);
    if (!factory.Get_Object() && GameExtensions::Core::AwaitingExit(factory))
        GameExtensions::Core::Forget(factory);
    else if (!factory.Get_Object() && (GameExtensions::Core::Delivery(factory) || GameExtensions::Core::Fabricating(factory)))
        GameExtensions::Core::Released(factory);
    auto it = records.find(&factory);
    if (it == records.end()) return;
    auto &r = it->second;
    Bind(r,factory.Get_House());
    clocks.Set(r.clock,Frame,Orders::ClockDelay(factory));
    Unlink(r);
    auto *product = factory.Get_Object();
    if (!product || !factory.Get_House()) return;
    auto *type = product->TClass;
    if (!type) return;
    r.product = product;
    r.type = type;
    r.owner = factory.Get_House();
    // Reuse normal product install, transfer, removal and load reconstruction.
    // No per-upgrade walk of AI yards or independent factories.
    r.defense=type->Fetch_RTTI()==RTTI_BUILDINGTYPE && static_cast<const BuildingTypeClass*>(type)->BuildCat==5;
    if (r.defense) ++defenses[r.owner];
    r.gatherer = product->Fetch_RTTI() == RTTI_UNIT && r.type->ResourceGatherer;
    products.emplace(Key{r.owner, r.type, r.clock.order}, &factory);
    if (r.gatherer) products.emplace(Key{r.owner, nullptr, r.clock.order}, &factory);
    byProduct[product] = &factory;
}
void Converted(TechnoClass &product) {
    if (auto it = byProduct.find(&product); it != byProduct.end()) ProductChanged(*it->second);
}
FactoryClass *Producing(HouseClass const &owner, ObjectTypeClass const *type) {
    return type ? First(&owner, type) : nullptr;
}
FactoryClass *Gatherer(HouseClass const &owner) { return First(&owner, nullptr); }
FactoryClass *ProductFactory(TechnoClass const &product) {
    auto it = byProduct.find(&product);
    return it != byProduct.end() ? it->second : nullptr;
}
// Dispatch releases the clickable lane. Only inspect concurrent orders for
// this owner and icon, using the same index maintained on conversion/load.
// The most advanced landed site wins. No borrowed factory survives drawing.
int DeploymentStage(HouseClass const &owner, TechnoTypeClass const &type) {
    int best=-1;
    auto it=products.lower_bound({&owner,&type,0});
    for (; it!=products.end() && std::get<0>(it->first)==&owner && std::get<1>(it->first)==&type; ++it) {
        auto* f=it->second;
        if (!GameExtensions::Core::Delivery(*f)) continue;
        const int step=GameExtensions::Core::DeliveryStage(*f);
        if (step>best && step<FactoryClass::STEP_COUNT && GameExtensions::Site::SidebarClock(f))
            best=step;
    }
    return best;
}
void VisitProgress(HouseClass const &owner, void (*visit)(TechnoTypeClass const &, int)) {
    int pluginStage=-1;
    if (const auto* type=GameExtensions::UpgradeWork::DefenseProduct(owner,&pluginStage);
        type && pluginStage<FactoryClass::STEP_COUNT) visit(*type,pluginStage);
    // Once per displayed spectator frame. Multiple independent orders can
    // contribute to the same icon. Read only this house's occupied slots;
    // maintaining stage buckets for every house would also tax normal play.
    auto it = products.lower_bound({&owner, nullptr, 0});
    for (; it != products.end() && std::get<0>(it->first) == &owner; ++it) {
        if (!std::get<1>(it->first)) continue; // secondary gatherer alias
        auto &factory = *it->second;
        const auto *item = factory.Get_Object();
        if (!item || !item->TClass || item->House != &owner || factory.Is_Suspended()) continue;
        if (GameExtensions::Site::Waiting(&factory)) continue;
        const int stage = GameExtensions::Core::Delivery(factory)
            ? GameExtensions::Core::DeliveryStage(factory) : factory.Completion();
        if (stage >= 0 && stage < FactoryClass::STEP_COUNT) visit(*item->TClass, stage);
    }
}
bool InProduction(TechnoClass const &product) {
    auto *f = ProductFactory(product);
    return f && f->Is_Building();
}
void ReserveAircraft(const HouseClass& owner,ProductionAdmission::Docks& docks) {
    // Accepted orders share factory pointers across sites. Enumerate occupied
    // orders once per owner, not the sites. Skip the gatherer alias.
    auto it=products.lower_bound({&owner,nullptr,0});
    for (;it!=products.end() && std::get<0>(it->first)==&owner;++it) {
        if (!std::get<1>(it->first)) continue;
        const auto& r=records.at(it->second);
        if (r.product && r.product->IsInLimbo && r.type) docks.Reserve(*r.type,1);
        if (r.waiting) for (const auto& [type,count]:*r.waiting) if (type) docks.Reserve(*type,count);
    }
}

void AdjustQueue(FactoryClass &factory, TechnoTypeClass const &type, int delta) {
    // Teardown can remove queued entries after the indexes are retired.
    auto it = records.find(&factory);
    if (it == records.end()) return;
    auto &r = it->second;
    const bool wasEmpty = !r.waiting || r.waiting->empty();
    if (!r.waiting) r.waiting.emplace();
    auto &value = (*r.waiting)[&type];
    value += delta;
    if (!value) r.waiting->erase(&type);
    // The first preorder may bind a brand-new lane without ever creating
    // a product. The final cancellation must retire its retry deadline.
    if (!factory.Get_Object() && (wasEmpty != r.waiting->empty() || r.bound != factory.Get_House())) {
        Bind(r,factory.Get_House());
        clocks.Set(r.clock,Frame,Orders::ClockDelay(factory));
    }
    if (r.padRevision == pads.revision && pads.rules)
        r.queuedPads += std::int64_t(delta) * pads.Weight(&type);
    if (r.coreRevision && r.coreRevision==GameExtensions::Core::RuleRevision()) {
        auto* owner=factory.Get_House();
        if (!owner || !owner->Class || r.coreSide!=int(owner->Class->Side) || !owner->Is_Human_Player())
            r.coreRevision=0;
        else if (GameExtensions::Core::Limited(*owner,type)) r.queuedCores+=delta;
    }
}
int QueuedCores(FactoryClass &factory) {
    const auto it=records.find(&factory);
    auto* owner=factory.Get_House();
    if (it==records.end() || !it->second.waiting || !owner || !owner->Class) return 0;
    auto& r=it->second;
    const auto revision=GameExtensions::Core::RuleRevision();
    if (r.coreRevision!=revision || r.coreSide!=int(owner->Class->Side)) {
        // One pass over distinct waiting types in this shared lane on first
        // demand after rule change or restore. No saved quota, and a map may
        // have replaced the carrier policy. Further queue edits apply deltas.
        r.coreRevision=revision;
        r.coreSide=int(owner->Class->Side);
        r.queuedCores=0;
        for (const auto& [type,n]:*r.waiting)
            if (GameExtensions::Core::Limited(*owner,*type)) r.queuedCores+=n;
    }
    return r.queuedCores;
}
int Waiting(FactoryClass const &factory, TechnoTypeClass const *type) {
    auto it = records.find(&factory);
    if (it == records.end() || !it->second.waiting) return 0;
    auto &waiting = *it->second.waiting;
    auto count = waiting.find(type);
    return count == waiting.end() ? 0 : count->second;
}
void InvalidatePads() { pads.rules = nullptr; }
void ConfigurePreorderDocks(bool enabled) {
    if (preorderDocks==enabled) return;
    preorderDocks=enabled;
    InvalidatePads();
}
std::int64_t Pads(HouseClass const &owner, FactoryClass const *factory) {
    pads.Ensure();
    auto [it, inserted] = pads.active.try_emplace(&owner.AAQuantity);
    // First use per house after rule change or restore. No events exist
    // for a restored counter image. Later edits use the per-type delta.
    if (inserted) for (auto [id, weight] : pads.weights)
        it->second += std::int64_t(owner.AAQuantity.Peek(id)) * weight;
    auto found = records.find(factory);
    if (found == records.end()) return it->second;
    auto &r = found->second;
    if (r.padRevision != pads.revision) {
        r.queuedPads = 0;
        // Once per factory/rule revision, distinct waiting types only.
        if (r.waiting) for (auto [type, n] : *r.waiting)
            r.queuedPads += std::int64_t(n) * pads.Weight(type);
        r.padRevision = pads.revision;
    }
    return it->second + r.queuedPads + pads.Weight(r.type);
}
void Forget(HouseClass const &owner) {
    Turns::Forget(&owner);
    if (!independent.empty()) independent.erase(owner.Fetch_ID());
    GameExtensions::Core::Forget(owner);
    hidden.erase(&owner);
    pads.active.erase(&owner.AAQuantity);
    // Include empty queues between products as well as paid orders.
    for (auto it = lanes.lower_bound({&owner,0}); it != lanes.end() && it->first.first == &owner;) {
        auto* f = it->second;
        auto& r = records.at(f);
        Turns::Erase(f);
        clocks.Remove(r.clock);
        GameExtensions::Core::Forget(*f);
        Unlink(r);
        r.bound = nullptr;
        it = lanes.erase(it);
    }
}
void Clear() {
    Turns::Clear();
    GameExtensions::Core::Clear();
    independent.clear();
    badIndependent=false;
    defenses.clear();
    clocks.Clear();
    lanes.clear();
    records.clear();
    products.clear();
    byProduct.clear();
    hidden.clear();
    pads = {};
    lastOrder = 0;
}
void Rebuild() {
    Clear();
    // Only after the swizzle barrier. The save contains neither hidden
    // counts nor reverse product links. Read each source exactly once.

    for (int i = 0; i < Factories.Count(); ++i) {
        auto &f = *Factories[i];
        Register(f);
        ProductChanged(f);
        if (f.ModuleProvider && !BindIndependent(f)) badIndependent=true;
        GameExtensions::Core::Restore(f);
        for (int n = 0; auto *type = YR::Common::Production::Engine::Orders::Queued(f, n); ++n)
            AdjustQueue(f, *type, 1);
    }
    for (int i = 0; i < Units.Count(); ++i) {
        AddThief(Units[i]->House, Units[i]->EnteredByInfType);
        GameExtensions::Core::Reconnect(*Units[i]);
    }
}
}

void TechnoClass::Change_Hidden_Infantry(HouseClass *owner, InfantryType type) {
    // Original ownership counts include vehicles temporarily in limbo,
    // but not aircraft or buildings carrying the same passenger field.
    if (Fetch_RTTI() != RTTI_UNIT) return;
    ProductionIndex::RemoveThief(House, EnteredByInfType);
    ProductionIndex::AddThief(owner, type);
}
int HouseClass::AircraftCounter::Increment(int id) {
    const int before = Peek(id);
    const int result = CounterClass::Increment(id);
    ProductionIndex::pads.Adjust(this, id, Peek(id) - before);
    return result;
}
int HouseClass::AircraftCounter::Decrement(int id) {
    const int before = Peek(id);
    const int result = CounterClass::Decrement(id);
    ProductionIndex::pads.Adjust(this, id, Peek(id) - before);
    return result;
}
void HouseClass::AircraftCounter::Clear() {
    ProductionIndex::pads.active.erase(this);
    CounterClass::Clear();
}
void HouseClass::AircraftCounter::ReleaseStorage() {
    ProductionIndex::pads.active.erase(this);
    CounterClass::ReleaseStorage();
}
HRESULT HouseClass::AircraftCounter::Load(IStream *stream) {
    ProductionIndex::pads.active.erase(this);
    return CounterClass::Load(stream);
}
