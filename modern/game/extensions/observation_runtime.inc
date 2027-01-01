// SPDX-License-Identifier: GPL-3.0-or-later
// Included by techno.cpp after the native combat types.
#include "observation_runtime.h"
#include "game/attached_visual.h"
#include "ordered_layers.h"
#include "team.h"
#include "techno_ref.h"
#include "layer_rank.h"
#include "burst_guard.h"
#include "unit_spawn.h"
#include "phase3_rules.h"
#include "attach_runtime.h"
#include "attach_shp.h"
#include "map_events.h"
#include "scenario_commands_api.h"
#include "yrpp_state.hpp"
#include "yrpp_target.hpp"
#include <string_view>
#include "attach_effect.h"
#include "game/ecs/effect_inputs.h"
#ifdef YR_ECS_EFFECT_PROBE
#include "game/ecs/effect_probe.h"
#endif
#include "interceptor_policy.h"
#include "weapon_visual.h"
#include "observation_policy.h"
#include "optional_policies.h"
#include "game/common_object.h"
#include "jumpjet.h"
#include "ccfile.h"
#include "animtype.h"
#include "unit_nearby.h"
#include <memory>
#include "_weapon.h"
#include "crc.h"
#include <optional>
#include <unordered_map>
#include <map>
#include <set>
#include <algorithm>
#include <vector>
#include <string>
#include <limits>

struct ObservationBook {
    struct Attached {
        char id[64]{};
        int64_t start{},end{};
        int32_t invoker{},origin{},duration{},delay=-1,recreate=-1,shots{},hits{};
        uint32_t channel{},applied{},viewIndex{};
        int32_t sourceHouseId{};
        uint32_t sourceKind{};
        uint64_t serial{};
        int32_t renewal{}; // legacy initial duration, independent of a one-cycle override
        uint32_t claim{};  // pending conversion priority within one publication
        // Mix AttachEffectClass advances only at the recipient's AI entry.
        // start/end remain the public projection, never a second clock.
        int32_t remaining{},initialDelay{},currentDelay{};
        uint32_t reapply{};
        uint8_t initialized{},refresh{},discard{},sourceSlot{}; // one-based house slot, validated against sourceHouseId
        uint8_t boarding{},masked{}; // K passenger grant, then 1 pending / 2 previously activated
        int32_t animation{},resetAnimation{};
        int64_t reflectReady{},vampireReady{},armorReady{};
        int32_t lastDiscardSequence=-1,cumulativeVisual{};
    };
    struct Shade { unsigned short color{}; int64_t delta{}; };
    struct Factors {
        Shade shades[4]{}; // owner, ally, enemy, unrestricted observer
        double speed=1.,firepower=1.,armor=1.,rof=1.,experience=1.;
        bool cloak=false,blocked=false,frozen=false,unkillable=false,forceDecloak=false;
    };
    struct Slot;
    struct VisualGroup {
        uint64_t stamp{};
        uint32_t holder=UINT32_MAX,candidate=UINT32_MAX;
        int64_t remaining{};
        bool present=false;
    };
    struct Phobos {
        std::vector<uint32_t> visualEffects;
        std::map<std::string,VisualGroup,std::less<>> visualGroups;
        uint64_t visualEpoch{};
        int visualOwnerId{};
        bool visualHidden{},visualCloak{},rebuilding{};
        int checkedRange=INT_MIN;
        uint32_t readCursor{};
        GameExtensions::AttachSHPTween shp{};
        std::vector<Slot*> views; // derived, owned by the same book's stable slot map
        std::vector<Attached> effects;
        // Derived indices, never serialized. Rebuilt with the existing active pass.
        std::vector<uint32_t> critEffects,rangeEffects,armorEffects,defenseEffects,vampireEffects;
        std::vector<uint64_t> published; // derived, recipient order only
        std::vector<uint8_t> low;
        std::map<std::string,int,std::less<>> active;
        int activeTypes{}; // derived with active, never serialized
        Factors factors{};
        YR::ECS::EffectInputs inputs{};
        int64_t due=0;
        int32_t seeded{},health=-1,maximum=-1;
        uint32_t watch{};
        std::vector<int32_t> claims; // one house per pending conversion grant
        bool publishLayers=true; // derived, rebuilt on restore, never stored in a lease
        bool visualTemporal=false; // derived; updated with the recipient
        bool hasAnimation=false; // derived; only animated leases poll temporal state
        bool previewed=false; // derived cache only; the next simulation rebuild commits
        bool converted=false; // conversion can precede the first type seed
        bool boarding=false; // derived from shared K passenger grants
        // Derived only. Recheck the restored roster on its first live AI.
        enum class PassengerCheck : uint8_t { None, Occupied, Vacant, Iron, Force };
        PassengerCheck passenger=PassengerCheck::None;
        void LayerRemoved() {
            if (passenger!=PassengerCheck::None) passenger=PassengerCheck::Vacant;
        }
        bool dirty=true;
    };
    std::unique_ptr<Phobos> ph;
    struct Control {
        // Heap indices only. -1 denotes no assignment. -2 permanently
        // relinquishes this conversion after an independent takeover.
        int32_t original=-1,assigned=-1,target=-1;
        uint64_t order=0;
        bool active=false,busy=false,pending=false;
    };
    std::unique_ptr<Control> control;
    struct Spin {
        char warhead[64]{};
        int32_t base{},from{},body{},turret{},jet=-1,damage{},owner=-1,attacker{};
        uint32_t start{},lastPulse{},lastUpdate{},phase{};
    };
    struct Flare {
        int64_t ready{};
        int32_t left=-2,reserved{};
    } flare;
    std::unique_ptr<Spin> spin;
    YR_ChargeStateV1 charge{};
    const WarheadTypeClass* pulseWarhead=nullptr;
    YR::Common::TechnoRef attackerRef{};
    // Per object, only the named effects actually encountered. Carrier source
    // IDs are stable game IDs, never process addresses. -1 innate, -2 occupied
    // cabin, 0 dynamic. Expired cabin entries survive until disembarkation.
    struct Lease {
        // SharedDamage::AttachedAE has two independent clocks. next is
        // training (-1 on immediate attachment, INT64_MAX after a one-shot).
        int64_t start{}, expiry{}, next{}, nextPulse{};
        uint64_t order{};
        int32_t source{}, layers{}, hits{}, beneficiary=-1;
        uint32_t clockFirst{},clockCount{};
        uint64_t layer{}; // nonzero only for a shared AE view
        uint64_t ownerOrder{}; // ownership priority is independent of weapon selection
        uint64_t weaponLease{};
        uint64_t insertion{}; // SharedDamage::g_attached vector order, stable across reapplication
    };
    struct Clock { int64_t time{}; uint64_t serial{}; };
    // AttachWeapon::Automatic belongs to a single lease layer. Registrations
    // guard ID reuse in memory. Persist only the effective ID, never a pointer
    // or the registration number assigned by this particular process.
    struct MountTarget {
        int32_t id{},owner=-1,score{};
        uint64_t registration{};
        int32_t savedOwner() const {
            if (id<=0 || !registration) return owner;
            const auto* node=TargetTracker.Find_Index(id);
            return node && node->Registration==registration ? owner : -1;
        }
    };
    struct Automatic {
        int64_t scanAt{};
        int32_t shooterHouse=-1;
        uint32_t previous{};
        MountTarget target;
        std::vector<MountTarget> candidates;
    };
    struct Record {
        char name[64]{};
        int64_t evadeAt{}, lockedUntil{}, unlockAt{};
        Clock mount{};
        int64_t updated{}; // Frame+1 at the last ordinary mount update
        int32_t reserved{},pulse{};
        int32_t indicator{},cooling{};
        uint32_t epoch{},reserved2{};
        int32_t remaining{};
        uint32_t count{};
    };
    struct Slot {
        Record state{};
        bool collected{}; // scratch during the local application rebuild
        std::vector<Lease> leases;
        // GrantKEffects on a shared ID outlives its compacted view until
        // disembarkation. -2 represents the carrier's occupied cabin.
        std::unique_ptr<std::vector<int32_t>> boarding;
        // The first mount uses the inline clock. Only additive layers
        // allocate more clocks, and a duration refresh keeps those clocks.
        std::vector<Clock> clocks;
        // Empty until this slot actually searches. Move with corresponding
        // clocks on a lease removal so a new layer cannot inherit a target.
        std::vector<Automatic> automatic;
        Clock& clock(unsigned layer) { return layer ? clocks[layer-1] : state.mount; }
        int64_t& ready(unsigned layer) { return clock(layer).time; }
        unsigned firstMount{},endMount{}; // this definition's active lease ranges
        bool locate(unsigned& layer,uint64_t serial) {
            if (!serial) return false;
            if (layer<=clocks.size() && clock(layer).serial==serial) return true;
            // A passenger left or an earlier lease expired. Only a queued
            // shot with a stale index needs this recipient-local fallback.
            for (unsigned i=0;i<=clocks.size();++i)
                if (clock(i).serial==serial) {layer=i; return true;}
            return false;
        }
        bool resolve(unsigned& layer,uint64_t serial) {
            // Refresh keeps waiting leases after the active prefix. A queued
            // shot can only follow its original, still active instance.
            return active && locate(layer,serial) && layer<unsigned(active);
        }
        int active{};
        int indexed{};
        int passengerLimit=INT_MAX; // highest effective passenger ID, rebuilt with active
        bool refreshed{},managed{};
        // Bound is a property of this type. The old detached and adjusted
        // records belong to the unit and effect even across A -> B -> A.
        enum : uint8_t { Bound=1, Detached=2, Adjusted=4 };
        uint8_t innate{};
        uint32_t written{};
    };
    struct Replacement {
        WeaponDataStruct data{};
        int index=-1;
        int64_t start=-1;
        uint64_t order{};
    };
    std::map<std::string,Slot,std::less<>> slots;
    std::map<unsigned,Replacement> guns;
    std::map<int32_t,int64_t> extraReady;
    struct Round {
        char effect[64]{};
        uint32_t epoch{};
        uint32_t layer{};
        uint64_t serial{};
        int32_t gun{},slot{},target{},cell=-1,x{},y{},z{},body{},delay{},mode{},next{},total{};
        int32_t shooterHouse=-1,targetHouse=-1;
    };
    std::multimap<int64_t,Round> bursts;
    // Derived only from the queue, counting every target of a pending round.
    std::unordered_map<uint64_t,unsigned> pendingMounts;
    // Positive = elapsed waiting ticks. -1 = already decaying until next spin-up.
    int32_t rateDownElapsed{};
    struct HitBy { int32_t owner; uint32_t frame; };
    std::map<int32_t,HitBy> contributors;
    int32_t manualTarget=0;
    // Derived on rebuild, never persisted. Reuse the former pair's alignment gap.
    struct ActiveSlot { uint32_t id,priority; Slot* slot; };
    static_assert(sizeof(ActiveSlot)==sizeof(std::pair<uint32_t,Slot*>));
    std::vector<ActiveSlot> active;
    // SharedDamage collects innate applications before dynamically attached
    // ones. A definition can have several independent sources. Retain this
    // derived order only for consumers whose outcome depends on the sequence.
    struct Application {
        Slot* slot;
        uint64_t order;
        uint32_t id,position;
        int layers;
        bool innate,first;
    };
    std::vector<Application> applications;
    // ExtraFire::UpdateMounts iterates the std::map keyed by EffectKey,
    // independently of the registration and SharedDamage application orders.
    // One entry per active lease, even for a million additive layers.
    struct MountBinding {
        Slot* slot;
        uint32_t id,first,count;
        std::string prefix;
    };
    std::vector<MountBinding> mountOrder;
    int legacyActiveTypes{}; // exclude projected shared leases
    int64_t maintainUntil{};
    int64_t due=0;
    int64_t clockDue=INT64_MAX; // derived from the active leases on refresh
    uint64_t sequence=0;
    bool frozen=false,legacyFrozen=false,invulnerable=false,experience=false,translucent=false,giftMarked=false;
    uint8_t seeded{}; // 2 = type-dependent grants pending after a type change
    bool mounts=false;
    int32_t innateBorn=-1; // SharedDamage::RecordInnateBorn, only for timed innate effects
    int64_t mountDue=INT64_MAX;
    bool dirty=true;
    bool retireDynamic=false; // derived when a pre-update query sees an expired dynamic lease
};

namespace GameExtensions {
namespace LayerOrder {
void Forget(TechnoClass&) noexcept;
void Commit(TechnoClass&,ObservationBook::Phobos&,TechnoClass* from=nullptr) noexcept;
}
namespace Counters { void TraceLedger(std::FILE*,const TechnoClass&); }
namespace Obs {
void TraceLeases(std::FILE* file,const ObjectClass& object)
{
    const auto& u=static_cast<const TechnoClass&>(object);
    std::fprintf(file,"U %d %s %d %d %d %d %d %d %d\n",u.Fetch_ID(),
        u.TClass ? u.TClass->Name() : "-",u.Strength,u.House ? u.House->Fetch_ID() : -1,
        u.MindControlledBy ? u.MindControlledBy->Fetch_ID() : -1,u.Cargo.How_Many(),u.IsIronCurtained(),int(u.CurrentMission),int(u.Ammo));
    // Optional frame-state log only. Exercise the real hover formatter on
    // the carrier's current roster without recording localized text.
    if (u.Cargo.How_Many() && u.TClass) {
        int shown=0;
        Tips::CargoText(u,u.TClass->UIName,&shown);
        std::fprintf(file,"cargo-tip %d %d %d\n",u.Fetch_ID(),u.Cargo.How_Many(),shown);
    }
    if (u.Fetch_RTTI()==RTTI_UNIT) {
        const auto& carrier=static_cast<const UnitClass&>(u);
        if (carrier.Class && carrier.Class->BalloonHover) {
            const auto* team=carrier.Team;
            std::fprintf(file,"S %d %d %d %d %d %d %d\n",u.Fetch_ID(),carrier.LiftedUnit,
                carrier.LiftRequest,u.TarCom!=nullptr,carrier.NavCom!=nullptr,
                team && team->MissionTarget,team && team->Target);
        }
    }
    if (u.Fetch_RTTI()==RTTI_UNIT) {
        const auto& mover=static_cast<const UnitClass&>(u);
        if (mover.AutoDeployCell)
            std::fprintf(file,"deploy %d %u %u %d\n",u.Fetch_ID(),unsigned(mover.AutoDeployCell),
                unsigned(mover.AutoDeployDeadline),int(mover.DeploySiteOnly));
        if (mover.Class && mover.Class->Underwater) {
            const auto* cell=mover.Get_Cell_Ptr();
            std::fprintf(file,"dive %d %d %d %d %d %d %d\n",u.Fetch_ID(),int(mover.DiveDepth),
                int(mover.DiveDirection),int(mover.IsOnBridge),int(mover.TarCom!=nullptr),
                int(cell && cell->IsUnderBridge),int(cell && cell->Land_Type()==LAND_WATER));
        }
    }
    if (u.Fetch_RTTI()==RTTI_AIRCRAFT) {
        const auto& air=static_cast<const AircraftClass&>(u);
        if (air.DirectionalExit.X || air.DirectionalExit.Y)
            std::fprintf(file,"route %d %d %d %d %d %d\n",u.Fetch_ID(),air.DirectionalStart.X,air.DirectionalStart.Y,
                air.DirectionalExit.X,air.DirectionalExit.Y,air.DirectionalRounds);
    }
    Counters::TraceLedger(file,u);
    if (!u.Observations) return;
    const auto& b=*u.Observations;
    for (const auto& [name,slot]:b.slots) for (const auto& l:slot.leases)
        std::fprintf(file,"L %d %s %d %d %lld %lld %d\n",u.Fetch_ID(),name.c_str(),l.source,l.layers,l.start,l.expiry,slot.active);
    for (const auto& [due,r]:b.bursts)
        std::fprintf(file,"B %d %s %d %d %lld %d %d %d\n",u.Fetch_ID(),*r.effect?r.effect:"-",r.gun,r.target,due,r.next,r.shooterHouse,r.targetHouse);
}
using Api=YR_ObservationPolicyV1;
using Def=YR_ObservationRuleV1;
using Book=ObservationBook;
struct Compare {
    using is_transparent=void;
    bool operator()(const std::string& a,const std::string& b) const { return _stricmp(a.c_str(),b.c_str())<0; }
    bool operator()(const std::string& a,const char* b) const { return _stricmp(a.c_str(),b)<0; }
    bool operator()(const char* a,const std::string& b) const { return _stricmp(a,b.c_str())<0; }
};
static std::map<std::string,int,Compare> weaponIDs;
static std::unordered_map<const WeaponTypeClass*,int> movingAnims;
enum BeamOption : unsigned { MoveMuzzle=1, MoveTarget=2, StopOnConvert=4, SingleColor=8 };
static std::unordered_map<const WeaponTypeClass*,unsigned> laserOptions;
static unsigned LaserOptions(const YR_BeamRulesDataV1& r) noexcept {
    unsigned mode=0;
    if ((r.present&YR_BEAM_LASER_UPDATE) && std::memchr(r.laser_update,0,sizeof(r.laser_update))) {
        if (!_stricmp(r.laser_update,"all")) mode=MoveMuzzle|MoveTarget;
        else if (!_stricmp(r.laser_update,"firer")) mode=MoveMuzzle;
        else if (!_stricmp(r.laser_update,"target")) mode=MoveTarget;
    }
    if ((mode&MoveMuzzle) && (r.present&YR_BEAM_STOP_CONVERT) && r.stop_convert) mode|=StopOnConvert;
    if ((r.present&YR_BEAM_SINGLE_COLOR) && r.single_color) mode|=SingleColor;
    return mode;
}
static std::map<std::string,int,Compare> animationIDs;
// Start may synchronously detonate a resource and erase/reallocate the very
// leases that requested this art. Finish the local fold before starting it.
// Keep only attachment IDs and expected types, never a lease or live anim.
struct VisualStarts {
    struct Entry { int id;const AnimTypeClass* type; };
    Entry first{};
    std::vector<Entry> rest;
    void Queue(AnimClass& anim) {
        const Entry entry{anim.Fetch_ID(),anim.Type};
        // The ordinary AI tick is a fallback if staging runs out of memory.
        anim.LoopDelay=1;
        if (!first.id) first=entry;
        else rest.push_back(entry);
    }
    bool Flush(TechnoClass& unit,TechnoClass** source=nullptr) const {
        if (!first.id) return true;
        const YR::Common::Combat::Engine::Identity receiver(&unit);
        const YR::Common::Combat::Engine::HitSource attacker(source ? *source : nullptr);
        const auto start=[&](const Entry& entry) {
            auto* anim=YR::Visuals::Attached(entry.id);
            if (!anim || anim->OwnerObject!=&unit || anim->TimeToDie || anim->Type!=entry.type ||
                anim->LoopDelay!=1) return true;
            anim->LoopDelay=0;
            anim->Start();
            if (!receiver.Matches(&unit) || !unit.IsActive || unit.DestructionSettled ||
                unit.IsInLimbo || unit.Strength<=0) return false;
            if (source) attacker.Refresh(*source,unit);
            return true;
        };
        if (!start(first)) return false;
        for (const auto& entry:rest) if (!start(entry)) return false;
        return true;
    }
};
static int EvadeVisual(TechnoClass& unit,const char* name,bool loop=false,VisualStarts* starts=nullptr)
{
    if (!name || !*name || unit.IsInLimbo || !unit.IsActive || unit.Strength<=0) return 0;
    auto found=animationIDs.find(name);
    if (found==animationIDs.end()) found=animationIDs.emplace(name,int(AnimTypeClass::From_Name(name))).first;
    if (unsigned(found->second)>=unsigned(AnimTypes.Count()) || !AnimTypes[found->second]) return 0;
    auto* anim=new AnimClass(AnimTypes[found->second],unit.Center_Coord(),starts ? 1 : 0);
    if (!anim) return 0;
    if (loop) anim->RemainingIterations=UCHAR_MAX;
    anim->Owner=unit.House;
    anim->Attach_To(&unit);
    if (starts) starts->Queue(*anim);
    return anim->Fetch_ID();
}
static std::set<int> attachedVisuals; // owning IDs only; reset never scans all technos
static AnimClass* AttachedAnimation(int id) {
    return YR::Visuals::Attached(id);
}
static void EndAttached(Book::Attached& item) {
    attachedVisuals.erase(item.animation);
    if (auto* anim=AttachedAnimation(item.animation)) {
        anim->Invisible=true;
        anim->TimeToDie=true;
        anim->RemainingIterations=1;
    }
    item.animation=0;
    item.resetAnimation=0;
}
static void EndIndicator(TechnoClass& unit,Book::Record& state)
{
    if (!state.indicator) return;
    if (auto* anim=AttachedAnimation(state.indicator)) {
        if (anim->OwnerObject==&unit) {
            anim->RemainingIterations=1;
            anim->Invisible=true;
            anim->TimeToDie=true;
        }
    }
    state.indicator=0;
}
static std::unordered_map<const WeaponTypeClass*,YR_WeaponBehaviorV1> behavior;
static bool distributed=false,arcEnabled=false;
static const YR_WeaponBehaviorV1* Behavior(const WeaponTypeClass* weapon)
{
    if (behavior.empty() || !weapon || !RulesActive()) return nullptr;
    auto it=behavior.find(weapon);
    return it==behavior.end() ? nullptr : &it->second;
}
static const Api* Policy(bool extra=false) noexcept
{
    if (!ObservationRulesActive() && !(extra && SyncedRulesActive())) return nullptr;
    // The optional firing filter follows the original service prefix.
    // Query the announced byte size before reading even a provider's
    // struct_size, including truncated registration tables.
    static const Api* api=nullptr;
    static uint64_t revision=0;
    auto& module=GameModule();
    if (module.ServiceRevision()!=revision) {
        revision=module.ServiceRevision();
        constexpr auto minimum=offsetof(Api,filter);
        api=static_cast<const Api*>(module.FindService(YR_OBSERVATION_POLICY_SERVICE,1,minimum));
        if (api && (api->struct_size<minimum || (api->struct_size>=sizeof(Api) &&
            !module.FindService(YR_OBSERVATION_POLICY_SERVICE,1,sizeof(Api))))) api=nullptr;
    }
    return api && api->index && api->rule && api->source && api->advance ? api : nullptr;
}
static const YR_ObservationPlansV1* Decisions() noexcept {
    return ObservationRulesActive() ? Policies::Tail<YR_ObservationPlansV1>(YR_OBSERVATION_POLICY_SERVICE) : nullptr;
}
static const Def* RuleAt(const Api& api,uint32_t id)
{
    const auto* r=api.rule(id);
    return r && r->struct_size>=offsetof(Def,convert_owner) && r->name && *r->name && std::strlen(r->name)<64 ? r : nullptr;
}
static const YR_ObservationSourceV1* Source(const Api& api,const char* id,bool warhead)
{
    const auto* s=api.source(id,warhead);
    return s && s->struct_size>=offsetof(YR_ObservationSourceV1,low_count) ? s : nullptr;
}
static Book& Ensure(TechnoClass& unit)
{
    if (!unit.Observations) unit.Observations=new Book;
    return *unit.Observations;
}
// Owners of maps never move. Every delete and failed restore removes the
// reverse links first, so a long-lived target cannot retain dead attackers.
static std::map<int,std::set<Book*>> hitTargets;
static std::map<std::string,std::set<int>,std::less<>> holders;
// Shared recipients enter the normal damage path with a share that
// already has the original relative hit converted into hit points.
static const int* echo=nullptr;
static void IndexHolder(Book::Slot& slot,int id)
{
    if (id==slot.indexed) return;
    if (slot.indexed) {
        auto it=holders.find(slot.state.name);
        if (it!=holders.end()) {
            it->second.erase(slot.indexed);
            if (it->second.empty()) holders.erase(it);
        }
        slot.indexed=0;
    }
    if (id>0) {
        holders[slot.state.name].insert(id);
        slot.indexed=id;
    }
}
static void UnlinkHolders(Book& book)
{
    for (auto& item:book.slots) if (item.second.indexed) IndexHolder(item.second,0);
}
static void UnlinkHits(Book& book)
{
    for (const auto& item:book.contributors) {
        auto found=hitTargets.find(item.first);
        if (found==hitTargets.end()) continue;
        found->second.erase(&book);
        if (found->second.empty()) hitTargets.erase(found);
    }
    book.contributors.clear();
}
static void RetireContributor(const TechnoClass& unit)
{
    if (hitTargets.empty()) return;
    const int id=unit.Fetch_ID();
    const auto found=hitTargets.find(id);
    if (found==hitTargets.end()) return;
    for (auto* victim:found->second) victim->contributors.erase(id);
    hitTargets.erase(found);
}
static void Clear(TechnoClass& unit)
{
    // Destruction visits only this recipient's leases, once, to retire owned art.
    if (unit.Observations && unit.Observations->ph)
        for (auto& item:unit.Observations->ph->effects) EndAttached(item);
    if (unit.Observations) for (auto& item:unit.Observations->slots) EndIndicator(unit,item.second.state);
    if (unit.Observations) LayerOrder::Forget(unit);
    if (unit.Observations) UnlinkHolders(*unit.Observations);
    if (unit.Observations) UnlinkHits(*unit.Observations);
    delete unit.Observations;
    unit.Observations=nullptr;
}
static bool Active(const Book::Lease& l) {
    return l.layers && l.start<=Frame && (!l.expiry || Frame<l.expiry);
}
// SharedDamage::EffectiveSource / EffectiveLayers. Each passenger occupies
// one stack. Dynamic stacks take precedence, then the lowest source IDs.
// Compute a cutoff once per changed definition, never compare every pair.
struct PassengerBudget {
    int64_t occupied=0;
    int first=INT_MAX;
    std::vector<int> sources;
    void Add(int source,int layers,int cap) {
        if (!source) occupied+=layers;
        else if (cap==1) first=(std::min)(first,source);
        else if (cap>1 && cap<INT_MAX) sources.push_back(source);
    }
    int Cutoff(int cap) {
        if (cap<0 || cap==INT_MAX) return INT_MAX;
        const auto room=cap-occupied;
        if (room<=0) return 0;
        if (cap==1) return first;
        if (size_t(room)>=sources.size()) return INT_MAX;
        auto last=sources.begin()+size_t(room)-1;
        std::nth_element(sources.begin(),last,sources.end());
        return *last;
    }
};
static int PassengerID(int source,const TechnoClass& u) {
    return source==-2 ? u.Fetch_ID() : (std::max)(0,source);
}
// SharedDamage::MergeExpire. A zero deadline is permanent.
static int64_t MergeExpire(int64_t current,int64_t incoming) {
    if (!current || !incoming) return 0;
    return incoming>current ? incoming : current;
}
static bool Converts(const Def& r) {
    return r.struct_size>=offsetof(Def,translucent) && r.convert_owner;
}
static int OwnerIndex(HouseClass* house) { return house ? house->Fetch_Heap_ID() : -1; }
static bool TakenOver(const Book::Control& c,int current,bool controlled) {
    return (c.assigned>=0 && (current!=c.assigned || controlled)) ||
        (c.assigned==-1 && current!=c.original);
}
// A retiring box can pass both shared and legacy leases to the same gift.
// Keep their common priority order, including refreshes that did not change
// insertion order. No claim is imported for a filtered or rejected layer.
struct GiftTransfer {
    uint64_t offset{};
    bool inherited=false;
    void Inherit(const TechnoClass& from,Book& gift,Book::Lease& lease,uint64_t priority) {
        const auto* box=from.Observations;
        if (!priority || !box || !box->control || !gift.control) return;
        if (!inherited) {
            const auto& old=*box->control;
            auto& next=*gift.control;
            next.original=old.original;
            next.assigned=TakenOver(old,OwnerIndex(from.House),from.IsMindControlled() || from.MindControlledByHouse)
                ? -2 : old.assigned;
            // Reserve the donor's order range once. Reuse the existing
            // projection/transfer passes without sorting or walking leases.
            offset=gift.sequence;
            gift.sequence+=box->sequence;
            inherited=true;
        }
        lease.ownerOrder=offset+priority;
    }
};
static void ClaimOwner(TechnoClass& unit,const Def& r,Book::Lease& lease,int target,uint64_t order) {
    if (!Converts(r) || !unit.Is_Foot() || !unit.House) return;
    auto& book=*unit.Observations;
    if (!book.control) {
        book.control=std::make_unique<Book::Control>();
        book.control->original=unit.House->Fetch_Heap_ID();
    }
    lease.ownerOrder=order;
    lease.beneficiary=r.to_neutral ? -1 : target;
}
static void Disable(Book& book,Book::Slot& slot)
{
    ++slot.state.epoch;
    const bool detached=slot.innate&Book::Slot::Detached;
    if (slot.innate&Book::Slot::Bound) slot.innate|=Book::Slot::Detached;
    for (auto& l:slot.leases) {
        l.layers=0;
        // MarkInnateDetached erases training, not the native pulse schedule.
        if (l.source==-1 && (slot.innate&Book::Slot::Bound)) {
            l.next=0;
            if (!detached) {
                const auto* api=Policy();
                const int id=api ? api->index(slot.state.name) : -1;
                const auto* r=id>=0 ? RuleAt(*api,id) : nullptr;
                if (r && r->mount) l.weaponLease=LayerOrder::NextWeaponLease();
            }
        }
    }
    slot.state.lockedUntil=slot.state.unlockAt=0;
    book.dirty=true;
}
namespace PAE {
static bool Grant(TechnoClass&,const Def&,int,int,int,TechnoClass*,const WarheadTypeClass*,HouseClass*,bool);
}
static void Refresh(TechnoClass&,const Api&,bool update=false);
static bool Attach(TechnoClass& unit,const Def& r,int source,int duration,int adjust=0,
                   HouseClass* instigator=nullptr,bool publishPassenger=true)
{
    if (UnifiedEffect(r.name))
        return source && PAE::Grant(unit,r,source,duration,adjust,nullptr,nullptr,instigator,publishPassenger);
    if (!duration) duration=r.duration;
    if (!duration && !adjust) return false;
    // A rejected first grant cannot leave a book or an empty serialized slot.
    // Use the insertion hint to avoid a second search for a new effect.
    auto* prior=unit.Observations;
    decltype(Book::slots)::iterator hint{};
    Book::Slot* current=nullptr;
    if (prior) {
        hint=prior->slots.lower_bound(r.name);
        if (hint!=prior->slots.end() && hint->first==r.name) current=&hint->second;
    }
    Book::Lease* existing=nullptr;
    Book::Lease* innate=nullptr;
    bool present=false;
    if (current) for (auto& l:current->leases) {
        if (l.source==-1) innate=&l;
        if (l.source==source) existing=&l;
        if (l.layers && (!l.expiry || l.expiry>Frame)) present=true;
    }
    // AdjustDuration uses the original deadline even after native expiry.
    // It runs after AEAttach, including restoration and the immediate grant.
    auto adjustTime=[&](Book::Slot& slot) {
        for (auto& l:slot.leases) {
            if (!l.expiry) continue;
            if (l.source==-1) {
                if (!(slot.innate&Book::Slot::Bound) || (slot.innate&Book::Slot::Detached)) continue;
                slot.innate|=Book::Slot::Adjusted;
            }
            l.expiry=(std::max)(int64_t(Frame),l.expiry+adjust);
            if (l.source==-1) l.layers=l.expiry>Frame;
        }
    };
    if (adjust && present) {
        adjustTime(*current);
        if (existing && existing->layers && Converts(r))
            ClaimOwner(unit,r,*existing,OwnerIndex(instigator),++prior->sequence);
        prior->dirty=true;
        current->refreshed=true;
        return true;
    }
    if (!duration || (source && source!=-1 && existing)) return false;
    // SharedDamage::RecordInnateBorn / InnateActive. Source -1 rebinds the
    // existing native lease instead of going through AEAttach as a new hit.
    if (source==-1) {
        auto& book=Ensure(unit);
        auto& slot=current ? *current : book.slots.try_emplace(prior ? hint : book.slots.end(),r.name)->second;
        auto& state=slot.state;
        if (!*state.name) strcpy_s(state.name,r.name);
        if (book.innateBorn<0 && (duration>0 || r.initial>0 || r.period>0)) book.innateBorn=Frame;
        auto& layer=existing ? *existing : slot.leases.emplace_back();
        slot.innate|=Book::Slot::Bound;
        if (!existing) {
            layer.source=-1;
            layer.insertion=layer.order=++book.sequence;
            layer.start=layer.next=int64_t(book.innateBorn<0 ? Frame : book.innateBorn)+r.initial;
            state.remaining=r.attempts;
            ClaimOwner(unit,r,layer,OwnerIndex(instigator),layer.order);
        }
        if (!(slot.innate&Book::Slot::Adjusted))
            layer.expiry=duration>0 ? int64_t(book.innateBorn)+duration : 0;
        layer.layers=!(slot.innate&Book::Slot::Detached) && (!layer.expiry || Frame<layer.expiry);
        if (r.evasion && !state.remaining) Disable(book,slot);
        book.dirty=true;
        return true;
    }
    bool add=true;
    if (auto* p=Decisions(); p && p->attach) {
        const int choice=p->attach(r.name,unit.TClass ? unit.TClass->Name() : nullptr,source,
            existing && Active(*existing) ? existing->layers : 0,r.limit,duration);
        if (!choice) return false;
        add=choice!=1;
    }
    auto& book=Ensure(unit);
    auto& slot=current ? *current : book.slots.try_emplace(prior ? hint : book.slots.end(),r.name)->second;
    auto& state=slot.state;
    if (!*state.name) strcpy_s(state.name,r.name);
    // AEAttach restores a detached type only on a successful non-passenger
    // grant. The dynamic grant has its own lifetime and cannot renew the native.
    if (!source && innate) {
        slot.innate&=~Book::Slot::Detached;
        if (slot.innate&Book::Slot::Bound)
            innate->layers=!innate->expiry || Frame<innate->expiry;
    }
    auto& lease=existing ? *existing : slot.leases.emplace_back();
    const int64_t end=duration<0 ? 0 : int64_t(Frame)+duration;
    const bool fresh=!lease.layers || (lease.expiry && Frame>=lease.expiry);
    // AEAttach replaces an expired weapon lease in place. A refresh
    // advances activation order even when it keeps the same weapon key.
    const bool retained=lease.layers!=0;
    if (fresh) {
        lease.clockCount=0;
        lease.weaponLease=LayerOrder::NextWeaponLease();
    }
    if (retained) LayerOrder::NextWeaponLease();
    if (!Active(lease)) lease.layers=1;
    else if (add && lease.layers<r.limit) ++lease.layers;
    lease.source=source;
    lease.expiry=fresh ? end : MergeExpire(lease.expiry,end);
    lease.start=int64_t(Frame)+r.initial;
    lease.next=r.initial ? lease.start : -1;
    lease.nextPulse=r.period>0 ? lease.start : 0;
    lease.hits=0;
    lease.order=++book.sequence;
    if (!retained) lease.insertion=lease.order;
    ClaimOwner(unit,r,lease,OwnerIndex(instigator),lease.order);
    state.remaining=r.attempts;
    state.evadeAt=0;
    if (r.evasion && !state.remaining) Disable(book,slot);
    slot.refreshed=true;
    book.dirty=true;
    // GrantOnAttach sees the contribution just inserted, before the next
    // ID in the list. ProcessClocks consumes its existing immediate sentinel.
    if (!source && !r.initial && r.grant>0)
        if (auto* api=Policy()) Refresh(unit,*api);
    if (adjust) {
        adjustTime(slot);
        book.dirty=true;
    }
    return true;
}
static void AttachList(TechnoClass& unit,const Api& api,const YR_ObservationListV1& list,
                       int source,int duration=0,int adjust=0,HouseClass* instigator=nullptr)
{
    if (!list.ids) return;
    for (uint32_t i=0;i<list.count;++i)
        if (auto* rule=RuleAt(api,list.ids[i])) Attach(unit,*rule,source,duration,adjust,instigator);
}
static bool Remove(TechnoClass& unit,const char* id)
{
    if (!unit.Observations || !id) return false;
    auto& book=*unit.Observations;
    auto it=book.slots.find(id);
    if (it==book.slots.end()) return false;
    Disable(book,it->second);
    return true;
}
static double Sat(double n) { return std::isfinite(n) ? n : (std::numeric_limits<double>::max)(); }
static double Scale(double a,double b) { return Sat(a*b); }
#include "attach_runtime.inc"

static const YR_ObservationGrowthV1* GrowthOrder() noexcept {
    const auto* p=Policies::Tail<YR_ObservationGrowthV1>(YR_OBSERVATION_POLICY_SERVICE);
    return p && p->type_modifiers && p->advance_total && p->share_total ? p : nullptr;
}
static YR_ObservationXPV1 Modifiers(TechnoClass& unit,const Api& api,const YR_GrowthInputV1& input,
                                     const YR_ObservationGrowthV1* order)
{
    YR_ObservationXPV1 xp{1.,1.,0.,0.,0.,0,0};
    if (order) order->type_modifiers(&input,&xp);
    if (!unit.Observations) return xp;
    auto& b=*unit.Observations;
    // Only active types on this recipient contribute. The relation is per
    // event, so folding it into cached global multipliers would change XP.
    for (const auto& a:b.applications) {
        const auto* r=RuleAt(api,a.id);
        if (!r) continue;
        const auto& x=r->xp;
        const int n=a.layers;
        // ExperienceGrowth::Accumulate. Preserve multiplication order,
        // including the rounding of every square for multiple layers.
        const auto power=[&](double multiplier) {
            double result=1.;
            for(unsigned count=unsigned(n);count;count>>=1) {
                if(count&1) result=Scale(result,multiplier);
                if(count>1) multiplier=Scale(multiplier,multiplier);
            }
            return result;
        };
        xp.gain=Scale(xp.gain,power(x.gain));
        xp.kill=Scale(xp.kill,power(x.kill));
        xp.bonus=Sat(xp.bonus+x.bonus*n);
        if (x.damage_to & input.relation) xp.damage=Sat(xp.damage+x.damage*n);
        if (x.repair_to & input.relation) xp.repair=Sat(xp.repair+x.repair*n);
    }
    return xp;
}
static bool Advance(TechnoClass& unit,const Api& api,const YR_GrowthInputV1& input,int layers=1)
{
    const auto* order=GrowthOrder();
    const auto xp=Modifiers(unit,api,input,order);
    const double value=order ? order->advance_total(&input,&xp,layers) : api.advance(&input,&xp);
    if (!std::isfinite(value) || value<input.progress || value>input.cap || value<0) return false;
    unit.Veterancy.Experience=float(value);
    return true;
}
static void Offer(Book& book,const Def& rule,const Book::Lease& lease)
{
    if (!rule.replacements) return;
    for (uint32_t i=0;i<rule.replacement_count;++i) {
        const auto& gun=rule.replacements[i];
        if (unsigned(gun.slot)>=TechnoTypeClass::MAX_WEAPONS) continue;
        for (unsigned rank:{0u,1u}) {
            const char* id=rank ? gun.elite : gun.normal;
            if (!id || !*id) continue;
            auto found=weaponIDs.find(id);
            if (found==weaponIDs.end()) continue;
            auto& win=book.guns[2u*unsigned(gun.slot)+rank];
            bool take=lease.start>win.start || (lease.start==win.start && lease.order>=win.order);
            if (win.index>=0) {
                if (auto* p=Decisions(); p && p->replace) {
                    const int decision=p->replace(rule.name,gun.slot,rank,win.index,found->second,
                        win.start,lease.start,win.order,lease.order);
                    if (unsigned(decision)<=1) take=decision!=0;
                }
            }
            if (!take) continue;
            win.start=lease.start;
            win.order=lease.order;
            win.index=found->second;
        }
    }
}
static int HealthFloor(const Def& r,const TechnoClass& unit)
{
    const auto hp=(std::max)(1,unit.TClass->MaxStrength);
    // SharedDamage.cpp:1612. Keep the normalized ABI prefix for older providers.
    const double value=!r.threshold_percent ? r.threshold : r.struct_size>=sizeof(YR_ObservationLockRuleV1)
        ? hp*reinterpret_cast<const YR_ObservationLockRuleV1*>(&r)->threshold_value/100. : hp*r.threshold;
    return int((std::max)(1.,(std::min)(double(hp),value+.5)));
}
// SharedDamage::MaintainLocks runs even between pulses. The existing active
// index has one entry per type. Only visit it during a live lock interval.
static void MaintainLocks(TechnoClass& unit,const Api& api)
{
    auto& b=*unit.Observations;
    if (Frame>=b.maintainUntil || unit.Strength<=0 || unit.IsInLimbo) return;
    for (const auto& a:b.active) {
        if (Frame>=a.slot->state.lockedUntil) continue;
        if (const auto* r=RuleAt(api,a.id); r && r->lock_health)
            YR::Common::Combat::Engine::SetHealth(unit,(std::max)(int(unit.Strength),HealthFloor(*r,unit)));
    }
}
// SharedDamage::PulseLock ignores cooldown. A zero-duration lock still
// handles a crossing hit, but never raises health on its periodic update.
static void PulseLock(TechnoClass& unit,Book& b,Book::Slot& slot,const Def& r)
{
    if (!r.lock_health || r.lock_duration<=0 || unit.Strength<=0) return;
    auto& state=slot.state;
    state.lockedUntil=int64_t(Frame)+r.lock_duration;
    state.unlockAt=state.lockedUntil+r.lock_cooldown;
    b.maintainUntil=(std::max)(b.maintainUntil,state.lockedUntil);
    YR::Common::Combat::Engine::SetHealth(unit,(std::max)(int(unit.Strength),HealthFloor(r,unit)));
}
// Ownership changes are simulation events. Never run Captured inside a
// weapon lookup, in a render query, or while iterating the lease vectors.
static bool ControlOwner(TechnoClass& unit)
{
    auto* book=unit.Observations;
    if (!book || !book->control || book->control->busy || !unit.House || !unit.Is_Foot() || !Policy()) return true;
    auto& c=*book->control;
    const int current=unit.House->Fetch_Heap_ID();
    auto release=[&] {
        if (!c.pending) book->control.reset();
        else {
            c={};
            c.pending=true;
            c.original=unit.House->Fetch_Heap_ID();
        }
    };
    const bool controlled=unit.IsMindControlled() || unit.MindControlledByHouse;
    if (TakenOver(c,current,controlled)) c.assigned=-2;
    if (!c.active && c.assigned<0) {
        if (!c.order || (c.pending && c.assigned==-2)) return true;
        release();
        return true;
    }
    if (c.assigned==-2 || controlled) return true;
    const int id=c.active ? c.target : c.original;
    auto* next=unsigned(id)<unsigned(Houses.Count()) ? Houses[id] : nullptr;
    if (!next || next==unit.House || next->IsDefeated) {
        if (!c.active) release();
        return true;
    }
    const YR::Common::Combat::Engine::Identity self(&unit);
    c.busy=true;
    const bool changed=unit.Captured(next,true);
    if (!self.Matches(&unit)) return false;
    if (unit.Observations!=book || book->control.get()!=&c) return true;
    c.busy=false;
    if (changed && unit.House==next) {
        if (!c.active) release();
        else c.assigned=id;
    }
    return unit.IsActive && unit.Strength>0 && !unit.IsInLimbo;
}
static void Train(TechnoClass& unit,const Api& api,const YR_ObservationPlansV1* plans,const Def* r,Book::Lease& l)
{
    // The old service accepts an already scaled amount. The extended one
    // needs the layer count separately, after the percent conversion.
    const bool ordered=GrowthOrder()!=nullptr;
    const int count=ordered ? 1 : l.layers;
    double grant=Scale(r->grant,count);
    int32_t period=r->period;
    if (plans && plans->training) {
        double amount=grant;
        int32_t interval=period;
        if (plans->training(r->name,count,unit.Veterancy.Experience,&amount,&interval)==1 &&
            std::isfinite(amount) && amount>=0 && interval>=0) {
            grant=amount;
            period=interval;
        }
    }
    l.next=period>0 ? int64_t(Frame)+period : INT64_MAX;
    if (grant>0 && unit.House && Rule && unit.TClass && unit.TClass->IsTrainable) {
        const double cap=(std::min)(double(r->max_rank),double(Rule->VeteranCap));
        const YR_GrowthInputV1 input{sizeof(input),uint32_t(r->percent ? YR_OBS_TRAIN_PERCENT : YR_OBS_TRAIN),
            0,unit.TClass->Cost_Of(unit.House),unit.TClass->Name(),unit.Veterancy.Experience,
            grant,Rule->VeteranRatio,cap};
        Advance(unit,api,input,ordered ? l.layers : 1);
    }
}
static bool PulseMount(TechnoClass&,uint32_t);
static void Tick(TechnoClass&,bool) noexcept;
// SharedDamage::ProcessPulses. Innate weapons can synchronously change
// dynamic membership, so the second snapshot is taken only after they fire.
static bool ProcessClocks(TechnoClass& unit,const Api& api,const YR_ObservationPlansV1* plans,bool update)
{
    auto& b=*unit.Observations;
    b.clockDue=INT64_MAX;
    std::vector<uint32_t> due;
    // SharedDamage::Update completes training on both sets before any shot.
    // Keep one ordered pass in the common case, refreshing only the dynamic
    // suffix when an innate weapon could have changed membership.
    size_t cursor=0;
    for (bool innate:{true,false}) {
        due.clear();
        while (cursor<b.applications.size() && b.applications[cursor].innate==innate) {
            const auto& a=b.applications[cursor++];
            const auto* r=RuleAt(api,a.id);
            if (!r) continue;
            auto& l=a.slot->leases[a.position];
            if (r->grant>0) {
                if (l.next<=Frame && (update || l.layer || l.next<0)) Train(unit,api,plans,r,l);
                b.clockDue=(std::min)(b.clockDue,l.next);
            }
            if (r->period<=0 || (!r->mount && !r->lock_health)) continue;
            if (update && innate && !l.nextPulse && b.innateBorn!=Frame)
                l.nextPulse=int64_t(Frame)+r->period;
            if (!update || l.nextPulse>Frame) {
                b.clockDue=(std::min)(b.clockDue,l.nextPulse);
                continue;
            }
            if (innate || std::find(due.begin(),due.end(),a.id)==due.end()) due.push_back(a.id);
        }
        if (innate && !due.empty()) {
            for (size_t i=cursor;i<b.applications.size();++i) {
                const auto& a=b.applications[i];
                auto& l=a.slot->leases[a.position];
                if (l.next>Frame) continue;
                const auto* r=RuleAt(api,a.id);
                if (r && r->grant>0) Train(unit,api,plans,r,l);
            }
        }
        bool fired=false;
        for (const auto id:due) {
            const auto* r=RuleAt(api,id);
            if (!r || !unit.IsActive || unit.IsInLimbo || unit.Strength<=0) break;
            if (r->mount) {
                const auto* type=unit.TClass;
                if (!PulseMount(unit,id)) return false;
                if (unit.Observations!=&b || unit.TClass!=type || Policy()!=&api) return true;
                fired=true;
            }
            auto at=b.slots.find(r->name);
            if (at==b.slots.end()) continue;
            auto& slot=at->second;
            PulseLock(unit,b,slot,*r);
            // Reacquire all matching leases after the pulse. A new dynamic
            // source reschedules its whole definition without moving the innate clock.
            const auto next=int64_t(Frame)+r->period;
            for (auto& l:slot.leases) if ((l.source==-1)==innate) l.nextPulse=next;
            b.clockDue=(std::min)(b.clockDue,next);
        }
        if (innate && fired) {
            Tick(unit,false);
            if (unit.Observations!=&b) return true;
            cursor=std::partition_point(b.applications.begin(),b.applications.end(),
                [](const auto& a){return a.innate;})-b.applications.begin();
        }
    }
    return true;
}
static void Refresh(TechnoClass& unit,const Api& api,bool update)
{
    if (!unit.Observations) return;
    auto& b=*unit.Observations;
    if (!b.dirty && b.due>Frame && !(update && b.retireDynamic)) return;
    b.retireDynamic=false;
    b.due=INT64_MAX;
    b.active.clear();
    b.legacyActiveTypes=0;
    b.applications.clear();
    b.mountOrder.clear();
    b.maintainUntil=0;
    b.frozen=b.legacyFrozen=b.invulnerable=b.experience=b.translucent=b.giftMarked=false;
    b.mounts=false;
    b.mountDue=INT64_MAX;
    if (b.control) b.control->active=false;
    bool pendingOwner=false;
    const auto* plans=Decisions();
    uint64_t newestOwner=0;
    int newestTarget=-1;
    for (auto& entry:b.guns) entry.second.index=-1,entry.second.start=-1;
    for (auto& [name,slot]:b.slots) {
        const bool wasActive=slot.active!=0;
        slot.active=0;
        slot.collected=false;
        const auto id=api.index(name.c_str());
        if (id<0) continue;
        const auto* r=RuleAt(api,uint32_t(id));
        if (!r) continue;
        const bool conversion=b.control && Converts(*r);
        int innate=0, dynamic=0;
        bool pending=false;
        std::vector<Book::Clock> compact;
        std::vector<Book::Automatic> moved;
        std::vector<Book::Lease*> waiting;
        unsigned clocks=0;
        // A non-cumulative innate effect suppresses passenger shots even
        // when a passenger (earlier in insertion order) supplied one first.
        // Old providers did not distinguish a cap of one from a
        // non-cumulative grant. Preserve that fallback for their prefix.
        const bool cumulative=r->struct_size>=sizeof(YR_ObservationStackRuleV1)
            ? reinterpret_cast<const YR_ObservationStackRuleV1*>(r)->cumulative!=0 : r->limit!=1;
        bool innateOnly=false;
        slot.passengerLimit=INT_MAX;
        if (!slot.managed && slot.leases.size()>1) {
            PassengerBudget budget;
            for (const auto& l:slot.leases) if (Active(l)) {
                if (l.source==-1) innateOnly=!cumulative;
                else budget.Add(PassengerID(l.source,unit),l.layers,r->limit);
            }
            slot.passengerLimit=innateOnly ? 0 : budget.Cutoff(r->limit);
        }
        // Preserve each still-active lease's clock range. The common case
        // has unchanged offsets and does not allocate or copy any clocks.
        auto retain=[&](Book::Lease& l,unsigned count) {
            if (!r->mount) return;
            const unsigned start=clocks;
            clocks+=count;
            const unsigned keep=(std::min)(count,l.clockCount);
            const bool relocate=(keep && start!=l.clockFirst) ||
                (count>keep && start+keep<=slot.clocks.size() && slot.clock(start+keep).serial);
            if (relocate && compact.empty()) {
                compact.reserve(clocks);
                for (unsigned i=0;i<start;++i) compact.push_back(slot.clock(i));
                if (!slot.automatic.empty()) {
                    moved.reserve(clocks);
                    for (unsigned i=0;i<start;++i) moved.push_back(std::move(slot.automatic[i]));
                }
            }
            if (!compact.empty() || relocate) {
                for (unsigned i=0;i<keep;++i) compact.push_back(slot.clock(l.clockFirst+i));
                for (unsigned i=keep;i<count;++i) compact.push_back({0,++b.sequence});
                if (!slot.automatic.empty()) {
                    for (unsigned i=0;i<keep;++i)
                        moved.push_back(std::move(slot.automatic[l.clockFirst+i]));
                    moved.resize(clocks);
                }
            } else if (count>keep) {
                if (clocks>slot.clocks.size()+1) slot.clocks.resize(clocks-1);
                if (!slot.automatic.empty() && clocks>slot.automatic.size()) slot.automatic.resize(clocks);
                for (unsigned i=keep;i<count;++i) slot.clock(start+i)={0,++b.sequence};
            }
            l.clockFirst=start;
            l.clockCount=count;
        };
        for (auto& l:slot.leases) {
            if (!l.layers) {
                pendingOwner|=conversion && slot.managed && l.ownerOrder && (!l.expiry || l.expiry>Frame);
                l.clockCount=0;
                continue;
            }
            if (l.expiry && l.expiry<=Frame) {
                // SharedDamage_OnUpdate removes a dynamic grant only after
                // its start. Earlier damage queries may still extend it.
                l.clockCount=0;
                if (!l.source && !l.layer && l.start>Frame) b.due=(std::min)(b.due,l.start);
                else if (!l.source && !l.layer && !update) b.retireDynamic=true;
                else l.layers=0;
                continue;
            }
            if (l.expiry) b.due=(std::min)(b.due,l.expiry);
            if (l.start>Frame) {
                // SharedDamage::Observation_WeaponBindings publishes an
                // unexpired dynamic lease as present but inactive on reapply.
                // A first activation has no previous Automatic to preserve.
                if (r->mount && !l.layer && l.source!=-1 && l.clockCount &&
                    PassengerID(l.source,unit)<=slot.passengerLimit) {
                    waiting.push_back(&l);
                    // SyncEffects invalidates unfinished bursts. Retire only
                    // their dispatch tokens, keeping the lease, ROF and scan.
                    if (!b.pendingMounts.empty()) {
                        for (unsigned i=0;i<l.clockCount;++i) {
                            auto& c=slot.clock(l.clockFirst+i);
                            if (b.pendingMounts.contains(c.serial)) c.serial=++b.sequence;
                        }
                    }
                } else l.clockCount=0;
                pendingOwner|=conversion;
                pending=true;
                b.due=(std::min)(b.due,l.start);
                continue;
            }
            if (PassengerID(l.source,unit)>slot.passengerLimit) { l.clockCount=0; continue; }
            if (conversion) {
                auto& c=*b.control;
                c.active=true;
                // A newer lease can expire while an earlier grant remains.
                // Choose from current leases, never the expired winner.
                if (l.ownerOrder>newestOwner) {
                    newestOwner=l.ownerOrder;
                    newestTarget=l.beneficiary;
                }
            }
            int count=1;
            if (l.source==-1) innate=1;
            else {
                // SharedDamage::EffectiveSource suppresses passenger sources
                // only. The recipient's own dynamic grant coexists with innate.
                count=(std::min)(l.layers,(std::max)(0,r->limit-dynamic));
                dynamic+=count;
            }
            retain(l,count);
            if (count) b.applications.push_back({&slot,l.insertion,uint32_t(id),
                uint32_t(&l-slot.leases.data()),count,l.source==-1,false});
            if (r->replacement_count) Offer(b,*r,l);
        }
        if (r->mount) {
            // Append dormant clocks only after every live range. They are
            // serialized in the same lease/clock stream but never dispatched.
            for (auto* l:waiting)
                retain(*l,(std::min)(unsigned(l->layers),l->clockCount));
            if (!clocks) {
                slot.state.mount={};
                slot.state.updated=0;
                slot.automatic.clear();
                slot.clocks.clear();
            } else {
                slot.clocks.resize(clocks-1);
                if (compact.empty() && !slot.automatic.empty()) slot.automatic.resize(clocks);
                if (!compact.empty()) {
                    slot.state.mount=compact.front();
                    if (!slot.automatic.empty()) slot.automatic=std::move(moved);
                    std::copy(compact.begin()+1,compact.end(),slot.clocks.begin());
                }
            }
        }
        slot.active=dynamic==INT_MAX ? dynamic : innate+dynamic;
        IndexHolder(slot,r->shared_damage && (pending || slot.active) ? unit.Fetch_ID() : 0);
        if (!slot.active) {
            if (wasActive) ++slot.state.epoch;
            EndIndicator(unit,slot.state);
            slot.state.unlockAt=slot.state.lockedUntil=0;
            continue;
        }
        if (r->evasion && slot.state.remaining && !unit.IsInLimbo) {
            auto& state=slot.state;
            const bool cooling=Frame<state.evadeAt;
            if (state.cooling!=int(cooling)) EndIndicator(unit,state);
            state.cooling=int(cooling);
            if (cooling) b.due=(std::min)(b.due,state.evadeAt);
            if (!state.indicator) state.indicator=EvadeVisual(unit,cooling ? r->evade_delay : r->evade_ready,true);
        }
        if (r->lock_health) b.maintainUntil=(std::max)(b.maintainUntil,slot.state.lockedUntil);
        if (r->mount) {
            b.mounts=true;
            if (r->mount->mode!=YR_MOUNT_FIRE) b.mountDue=0;
        }
        b.frozen|=r->freeze!=0;
        if (!slot.managed) ++b.legacyActiveTypes;
        b.legacyFrozen|=!slot.managed && r->freeze;
        b.translucent|=r->struct_size>=offsetof(Def,mark_count) && r->translucent!=0;
        // Only during the existing effect rebuild. Opening a waiting
        // gift is then a direct read, even if it has many active effects.
        if (!b.giftMarked && r->struct_size>=sizeof(*r) && r->mark_count<=2048 && r->marks)
            for (unsigned i=0;i<r->mark_count && !b.giftMarked;++i)
                b.giftMarked=Units::MatchesGiftMark(unit.TClass,r->marks[i]);
        b.invulnerable|=r->invulnerable!=0;
        const auto& x=r->xp;
        b.experience|=x.gain!=1. || x.kill!=1. || x.bonus || x.damage || x.repair;
    }
    std::sort(b.applications.begin(),b.applications.end(),[](const auto& a,const auto& c) {
        if (a.innate!=c.innate) return a.innate;
        return a.order!=c.order ? a.order<c.order : a.id<c.id;
    });
    const auto* ordering=Policies::Tail<YR_ObservationGrowthV1>(YR_OBSERVATION_POLICY_SERVICE);
    const bool customPriority=plans && plans->priority && !(ordering && ordering->source_order);
    for (auto& a:b.applications) {
        a.first=!a.slot->collected;
        if (a.first) {
            const auto key=customPriority ? plans->priority(a.slot->state.name,a.id) : a.id;
            b.active.push_back({a.id,key,a.slot});
        }
        a.slot->collected=true;
        const auto* rule=RuleAt(api,a.id);
        // SharedDamage::EvasionToken also consumes the innate lease,
        // even when this definition has no weapon of its own.
        if (!rule || (!rule->mount && !rule->replacement_count && !rule->evasion)) continue;
        auto& l=a.slot->leases[a.position];
        if (!l.weaponLease) l.weaponLease=LayerOrder::NextWeaponLease();
        if (rule->mount) {
            // AttachWeapon::EffectKey compares the decimal lease, including
            // its trailing colon. "10:" precedes "9:" across an object save.
            const auto* name=a.slot->state.name;
            b.mountOrder.push_back({a.slot,a.id,l.clockFirst,l.clockCount,
                std::to_string(std::strlen(name))+":"+name+":"+std::to_string(l.weaponLease)+":"});
        }
    }
    // A policy may override the default order (PlansV1, lower keys first).
    // Otherwise reuse the first occurrence in CollectVictimTypes above.
    if (customPriority) std::sort(b.active.begin(),b.active.end(),[](const auto& a,const auto& c){
        return a.priority!=c.priority ? a.priority<c.priority : a.id<c.id;
    });
    // Only rebuild the mount order when effect membership is rebuilt.
    // Each range is contiguous, allowing a pulse to visit just its own ID.
    std::sort(b.mountOrder.begin(),b.mountOrder.end(),[](const auto& a,const auto& c){
        return a.prefix<c.prefix;
    });
    for (unsigned i=0;i<b.mountOrder.size();++i) {
        auto* slot=b.mountOrder[i].slot;
        if (!i || slot!=b.mountOrder[i-1].slot) slot->firstMount=i;
        slot->endMount=i+1;
    }
    ProcessClocks(unit,api,plans,false);
    if (b.control) {
        auto& c=*b.control;
        if (c.active && c.order!=newestOwner) {
            c.order=newestOwner;
            c.target=newestTarget;
            // Only resolve a neutral recipient on activation. Several
            // passive houses can coexist; the first live Neutral wins.
            if (c.target<0) for (int j=0;j<Houses.Count();++j) {
                auto* h=Houses[j];
                if (h && h->Class && !h->IsDefeated && !_stricmp(h->Class->IniName,"Neutral")) {
                    c.target=j;
                    break;
                }
            }
        }
        b.control->pending=pendingOwner;
        if (!b.control->busy && !b.control->active && !pendingOwner && !b.control->order) b.control.reset();
    }
    b.dirty=false;
}
static void Tick(TechnoClass& unit,bool update=false) noexcept
{
    auto* b=unit.Observations;
    if (!b || (!b->dirty && b->due>Frame && !(update && b->retireDynamic))) return;
    try { if (auto* api=Policy()) Refresh(unit,*api,update); }
    catch (...) { Clear(unit); }
}
static void Contribution(TechnoClass& victim,TechnoClass& source)
{
    const auto* api=Policy();
    if (!api || !api->share_window || !api->share || api->share_window()<0 || !source.House ||
        source.Fetch_ID()<=0 || &victim==&source) return;
    auto& book=Ensure(victim);
    const int id=source.Fetch_ID();
    auto [it,created]=book.contributors.try_emplace(id);
    it->second={source.House->Fetch_ID(),uint32_t(Frame)};
    if (created) hitTargets[id].insert(&book);
}
static bool Share(TechnoClass& victim,TechnoClass& killer,int points)
{
    const auto* api=Policy();
    if (!api || !api->share_window || !api->share || !Rule || !killer.House) return false;
    const int window=api->share_window();
    if (window<0) return false;
    auto* book=victim.Observations;
    if (!book || book->contributors.empty()) return true;
    std::vector<TechnoClass*> units;
    std::vector<YR_SharedRecipientV1> inputs;
    const auto* order=GrowthOrder();
    const auto cap=(std::min)(2.,double(Rule->VeteranCap));
    // Every distinct attacker can change the equal share. Look up only
    // this victim's damage records, once at its actual kill settlement.
    for (const auto& [id,hit]:book->contributors) {
        if (points<=0 || hit.owner!=killer.House->Fetch_ID() ||
            (window && uint32_t(Frame)-hit.frame>uint32_t(window))) continue;
        const auto* node=TargetTracker.Find_Index(id);
        if (!node || !node->Data || !node->Data->Is_Techno()) continue;
        auto* u=static_cast<TechnoClass*>(node->Data);
        if (!u->IsActive || u->Strength<=0 || !u->TClass || !u->TClass->IsTrainable ||
            u->House!=killer.House || u->Veterancy.Is_Elite()) continue;
        if (u->Observations) Tick(*u);
        if (!std::isfinite(u->Veterancy.Experience) || u->Veterancy.Experience>=cap) continue;
        YR_GrowthInputV1 input{sizeof(input),YR_XP_KILL,0,u->TClass->Cost_Of(victim.House),
            u->TClass->Name(),u->Veterancy.Experience,0.,Rule->VeteranRatio,cap};
        if (input.cost<0) continue;
        units.push_back(u);
        auto xp=Modifiers(*u,*api,input,order);
        xp.gain=Scale(xp.gain,PAE::Stats(*u).experience);
        inputs.push_back({input,xp});
    }
    UnlinkHits(*book);
    if (inputs.empty()) return true;
    std::vector<double> result(inputs.size());
    const auto share=order ? order->share_total : api->share;
    if (!share(inputs.data(),uint32_t(inputs.size()),points,result.data())) return false;
    for (size_t i=0;i<inputs.size();++i) {
        if (std::isfinite(result[i]) && result[i]>=inputs[i].input.progress && result[i]<=cap)
            units[i]->Veterancy.Experience=float(result[i]);
    }
    return true;
}
static void Seed(TechnoClass& unit) noexcept
{
    if (unit.Observations && unit.Observations->seeded) return;
    const auto* api=Policy();
    if (!api || !unit.TClass) return;
    try {
        const auto* s=Source(*api,unit.TClass->Name(),false);
        if (s && s->attach.count) {
            Ensure(unit).seeded=true;
            AttachList(unit,*api,s->attach,-1,s->duration);
            Refresh(unit,*api);
        }
    } catch (...) { Clear(unit); }
}
static bool Frozen(const TechnoClass& unit) noexcept
{
    const auto* b=unit.Observations;
    if (!b || unit.DestructionSettled) return false;
    if (!b->ph || b->ph->views.empty()) return b->frozen && Policy();
    // A weapon or factory may query before the recipient ticks. Use the
    // same pure preview as speed and damage, without committing a pulse.
    return Policy() && (b->legacyFrozen || PAE::Stats(unit).frozen);
}
// A borrowed slot exists only during one synchronous shot. Never rewrite
// the shared type or its weapon's burst count.
struct Borrow {
    TechnoClass* actor;
    int number;
    WeaponDataStruct slot;
    bool extra=false,onBody=false,reflected=false;
    bool assignedSpawn=false,assignedDisk=false,allSlots=false;
    int power=0;
    static inline Borrow* current=nullptr;
    Borrow(TechnoClass& u,int n,const WeaponDataStruct& original,WeaponTypeClass* weapon)
        :actor(&u),number(n),slot(original)
    {
        slot.Weapon=weapon;
        current=this;
    }
    ~Borrow() { current=nullptr; }
    static bool Matches(const TechnoClass& u,int n) {
        return current && current->actor==&u && (current->number==n ||
            (current->allSlots && unsigned(n)<unsigned((std::max)(2,int(u.TClass->WeaponCount)))));
    }
    static bool Reflected(const TechnoClass& u,int n) { return Matches(u,n) && current->reflected; }
    static bool Independent(const TechnoClass& u,int n) { return Matches(u,n) && current->extra; }
};
static std::map<std::string,std::unique_ptr<VoxelDataStruct>,Compare> stages;
static bool Charging(TechnoClass& u,unsigned event,AbstractClass* target=nullptr,const WeaponTypeClass* gun=nullptr)
{
    if (u.Fetch_RTTI()!=RTTI_UNIT || !u.TClass || !u.TClass->IsVoxel || Borrow::current) return true;
    const auto* api=Policy();
    if (!api || !api->charge) return true;
    YR_ChargeStateV1 state=u.Observations ? u.Observations->charge : YR_ChargeStateV1{};
    const auto old=state.model;
    YR_ChargeStepV1 step{event,uint32_t(Frame),int(u.Arm),u.House ? u.House->Fetch_ID() : -1,
        u.TClass->Fetch_ID(),target ? target->Fetch_ID() : 0,u.TarCom ? u.TarCom->Fetch_ID() : 0,
        gun ? gun->Fetch_ID() : 0};
    const bool fire=api->charge(u.TClass->Name(),&step,&state)!=0;
    if (GameTrace::effectEvents && event==YR_CHARGE_PREPARE && state.phase==1 &&
        (state.start==step.frame || fire))
        std::fprintf(GameTrace::effectEvents,"prepare %d %d %d %d %d %d\n",Frame,u.Fetch_ID(),
            state.target,int(state.start),int(fire),int(u.Ammo));
    if (state.phase || u.Observations) Ensure(u).charge=state;
    if (old!=state.model) u.Mark(MARK_CHANGE);
    return fire;
}
static const YR_ExtraListV1* Extras(TechnoClass& unit,int which)
{
    if (Borrow::current || !unit.TClass || unsigned(which)>=TechnoTypeClass::MAX_WEAPONS) return nullptr;
    const auto* api=Policy(true);
    if (!api || !api->extra) return nullptr;
    // Match TechnoTypeClass::Read_INI. A count alone can survive a map
    // override disabling MultiWeapon and does not select the WeaponN keys.
    const auto& type=*unit.TClass;
    const bool numbered=type.NumberedWeapons || type.HasMultipleTurrets();
    return api->extra(type.Name(),which,numbered,unit.Veterancy.Is_Elite());
}
static int RoundHouse(const AbstractClass* object)
{
    if (!object || !object->Is_Techno()) return -1;
    auto* house=static_cast<const TechnoClass*>(object)->House;
    return house ? house->Fetch_Heap_ID() : -1;
}
static AbstractClass* RoundTarget(const Book::Round& r)
{
    if (r.cell>=0) return r.cell<Map.Array.Length() ? Map.Array[r.cell] : nullptr;
    const auto* node=TargetTracker.Find_Index(r.target);
    auto* obj=node ? node->Data : nullptr;
    if (!obj || !(obj->AbstractFlags&2)) return nullptr;
    auto* target=static_cast<ObjectClass*>(obj);
    return target->IsActive && !target->IsInLimbo ? target : nullptr;
}
// -1 when the shooter was lost; otherwise cooldown plus one, zero if denied.
static bool FilterShot(const TechnoClass& unit,const char* effect,const char* gun,AbstractClass* dest,
                       Borrow& borrow,int allowed=1023)
{
    if (!dest) return false;
    int mask=dest->Fetch_RTTI()==RTTI_CELL ? 16 : dest->Fetch_RTTI()==RTTI_TERRAIN ? 32 : 0;
    const char* type=nullptr;
    double hp=1.;
    if (dest->Is_Techno()) {
        auto& victim=*static_cast<TechnoClass*>(dest);
        if (!victim.IsActive || victim.IsInLimbo || victim.Strength<=0 || !victim.TClass) return false;
        const auto kind=victim.Fetch_RTTI();
        mask=kind==RTTI_BUILDING ? 1 : kind==RTTI_INFANTRY ? 2 : kind==RTTI_UNIT ? 4 : 8;
        if (unit.House && victim.House)
            mask|=victim.House==unit.House ? 64 :
                (effect ? victim.House->IsDefeated || !victim.House->Class || victim.House->Class->IsMultiplayPassive :
                    victim.House->Class && victim.House->Class->IsMultiplayPassive) ? 512 :
                (effect ? victim.House->Is_Ally(unit.House) : unit.House->Is_Ally(victim.House)) ? 128 : 256;
        type=victim.TClass->Name();
        if (victim.TClass->MaxStrength>0) hp=double(victim.Strength)/victim.TClass->MaxStrength;
    }
    if ((mask&allowed)!=mask) return false;
    const auto* api=Policy(!effect);
    if (!api || api->struct_size<sizeof(*api) || !api->filter) return true;
    const double own=unit.TClass && unit.TClass->MaxStrength>0 ? double(unit.Strength)/unit.TClass->MaxStrength : 1.;
    const int result=api->filter(effect,gun,type,own,hp,mask);
    if (!result) return false;
    if ((result&2) && !borrow.slot.Weapon->OmniFire && &unit!=dest) {
        const DirType towards=::Direction(unit.Center_Coord(),dest->Center_Coord());
        const auto facing=unit.Is_Turret_Equipped() ? unit.SecondaryFacing.Current() : unit.PrimaryFacing.Current();
        const int difference=std::abs(int(int16_t(towards.As_Int()-facing.As_Int())));
        if (difference>GameExtensions::Battle::UnitRule(YR_B_RULE_EXTRA_ARC,unit,
            dest->Is_Techno() ? static_cast<const TechnoClass*>(dest) : nullptr,
            2048,0,32768,difference)) return false;
    }
    if ((result&4) && unit.Fetch_RTTI()==RTTI_INFANTRY && unit.Transporter && unit.Transporter->TClass) {
        // The transport owns five positional offsets. Stop at its last
        // defined offset even if the transport carries more passengers.
        auto* p=unit.Transporter->Cargo.Attached_Object();
        for (int i=0;p && i<5;++i) {
            if (p==&unit) {
                const auto xyz=unit.Transporter->TClass->AlternativeFLH[i];
                borrow.slot.FireFLH=Point3D(xyz.X,xyz.Y,xyz.Z);
                break;
            }
            p=static_cast<FootClass*>(p->Next);
        }
    }
    return true;
}
static bool CanMount(TechnoClass& unit,const WeaponTypeClass* gun)
{
    if (!gun || !gun->Bullet || !gun->WarheadPtr) return false;
    if (gun->Suicide) return Rule && Rule->C4Warhead && unit.TClass;
    if (gun->Spawner) return unit.SpawnManager && !unit.Is_Z_Fudge_Bridge() &&
        !unit.IsParalyzed() && unit.SpawnManager->CountAliveSpawns();
    return true;
}
static bool ProjectileAllowed(const TechnoClass& unit,const WeaponTypeClass& gun,bool air,
                              bool aa,bool aaOnly,bool ag)
{
    const auto* bullet=gun.Bullet;
    if (air) return !aa || bullet->IsAntiAircraft;
    if (ag && !bullet->IsAntiGround) return false;
    if (!aaOnly || !bullet->IsAntiAircraft || unit.TClass->LandTargeting==1) return true;
    const auto* rule=Phase3Rules::Payload(bullet);
    return bullet->IsAntiGround && !(rule && (rule->present&YR_PAYLOAD_AA_ONLY));
}
// K 2a4ce83b Modules/AttachWeapon/Selection.h. The host must still
// build without a checkout of the extension.
namespace MountSelection {
enum class Selection { Single, All, Limited, RoundRobin, Self, Position };
struct Candidate {
    std::uint32_t id;
    int score;
};
// IDs, never pointer values, make selection deterministic across clients.
inline std::vector<std::uint32_t> Select(std::vector<Candidate> candidates, Selection mode,
    int maximum, std::uint32_t previous) {
    std::sort(candidates.begin(),candidates.end(),[](auto a,auto b){return a.id<b.id;});
    candidates.erase(std::unique(candidates.begin(),candidates.end(),[](auto a,auto b){return a.id==b.id;}),candidates.end());
    if(mode==Selection::RoundRobin && !candidates.empty()) {
        auto next=std::find_if(candidates.begin(),candidates.end(),[&](auto c){return c.id>previous;});
        return {(next==candidates.end() ? candidates.front() : *next).id};
    }
    std::sort(candidates.begin(),candidates.end(),[](auto a,auto b){return a.score!=b.score ? a.score>b.score : a.id<b.id;});
    const auto count=mode==Selection::All ? candidates.size() : (std::min)(candidates.size(),static_cast<size_t>((std::max)(1,maximum)));
    std::vector<std::uint32_t> result;
    for(size_t i=0;i<count;++i) result.push_back(candidates[i].id);
    return result;
}
}

static bool NativeMountRelation(const TechnoClass& u,const TechnoClass& target)
{
    if (!u.House->Is_Ally(target.House)) return true;
    const bool controlled=u.Transporter && u.Transporter->TClass->OpenTopped && u.Transporter->MindControlledBy;
    return u.TClass->AttackFriendlies || u.Berzerk || controlled || u.Combat_Damage(-1)<0;
}
static bool MountFilter(const TechnoClass& u,const YR_MountV1& m,int rank,const char* effect,
                        AbstractClass* dest,Borrow& borrow)
{
    const auto& gun=*borrow.slot.Weapon;
    const int mask=m.mask[rank];
    if (!FilterShot(u,effect,gun.Name(),dest,borrow,mask)) return false;
    if ((mask&YR_MOUNT_VERSUS) && dest->Is_Techno() &&
        gun.WarheadPtr->Versus(static_cast<TechnoClass*>(dest)->TClass->Armor)==0.) return false;
    const bool air=dest->In_Air();
    if (!ProjectileAllowed(u,gun,air,mask&YR_MOUNT_AA,mask&YR_MOUNT_AA_ONLY,mask&YR_MOUNT_AG)) return false;
    if (mask&YR_MOUNT_RANGE) {
        const int distance=u.Distance(dest);
        if (distance<gun.MinimumRange || distance>int64_t(gun.Range)+(air?u.TClass->AirRangeBonus:0)) return false;
    }
    return true;
}
static bool MountAllowed(TechnoClass& u,const YR_MountV1& m,int rank,const char* effect,
                         AbstractClass* dest,Borrow& borrow)
{
    if (!u.TClass || m.slot>=(std::max)(2,int(u.TClass->WeaponCount)) ||
        (m.aboard[rank] && !u.Transporter) || u.Deactivated || u.IsUnderEMP() || u.IsImmobilized ||
        u.IsBeingWarpedOut() || u.TemporalTargetingMe ||
        (u.Fetch_RTTI()==RTTI_BUILDING && u.CurrentMission==MISSION_CONSTRUCTION) ||
        !MountFilter(u,m,rank,effect,dest,borrow)) return false;
    if (m.target==YR_MOUNT_SELF || m.target==YR_MOUNT_POSITION ||
        ((m.mask[rank]&YR_MOUNT_FEEDBACK) && dest==&u)) {
        // ExtraFire::HostDisabledWeapons checks REARM without imposing
        // enemy acquisition on the firer's own cell.
        auto* cell=u.Get_Cell_Ptr();
        return !cell || u.Can_Fire(cell,m.slot,false)!=FIRE_REARM;
    }
    if (m.target!=YR_MOUNT_SINGLE && dest->Is_Techno()) {
        borrow.allSlots=true;
        const bool allowed=NativeMountRelation(u,*static_cast<TechnoClass*>(dest));
        borrow.allSlots=false;
        if (!allowed) return false;
    }
    // YRpp GetFireError(...,ignoreRange=false) is check_range=true here.
    return u.Can_Fire(dest,m.slot,true)==FIRE_OK;
}
static Book::MountTarget MountTargetOf(AbstractClass* dest,int score=0)
{
    if (!dest) return {};
    if (dest->Fetch_RTTI()==RTTI_CELL) {
        const auto cell=dest->Center_Coord().As_Cell();
        return {-1-int32_t(cell.Y*MAP_CELL_W+cell.X),-1,0};
    }
    const auto* node=TargetTracker.Find_Index(dest->Fetch_ID());
    if (!node || node->Data!=dest || !dest->Is_Techno()) return {};
    return {dest->Fetch_ID(),RoundHouse(dest),score,node->Registration};
}
static AbstractClass* MountTarget(Book::MountTarget& ref)
{
    if (ref.id<0) {
        const int cell=-1-ref.id;
        return cell<Map.Array.Length() ? Map.Array[cell] : nullptr;
    }
    if (!ref.id || ref.owner<0) return nullptr;
    const auto* node=TargetTracker.Find_Index(ref.id);
    if (!node || !node->Data || !node->Data->Is_Techno() ||
        (ref.registration && ref.registration!=node->Registration) || RoundHouse(node->Data)!=ref.owner) {
        // ID remains the binary-search key until the next scan. A discarded
        // entry must not become eligible again on a later recapture.
        ref.owner=-1;
        return nullptr;
    }
    ref.registration=node->Registration;
    return node->Data;
}
// ExtraFire::FindMountTarget, Hooks::Kaleidoscope_CanAutoTarget and
// Distributed_EvaluateObjectScore. Expose the mount across native slots
// only for this synchronous range scan. Ordinary threat scans are unchanged.
struct MountScan {
    static inline MountScan* current=nullptr;
    MountScan* prior=current;
    TechnoClass& u;
    const YR_MountV1& m;
    Borrow& borrow;
    int rank;
    const char* effect;
    std::vector<Book::MountTarget>* candidates;
    MountScan(TechnoClass& shooter,const YR_MountV1& config,Borrow& gun,int r,const char* name,
              std::vector<Book::MountTarget>* list)
        :u(shooter),m(config),borrow(gun),rank(r),effect(name),candidates(list) {
        current=this;
        borrow.allSlots=true;
    }
    ~MountScan() {
        borrow.allSlots=false;
        current=prior;
    }
    static MountScan* Find(const TechnoClass& unit) {
        return current && &current->u==&unit ? current : nullptr;
    }
    bool Allow(const TechnoClass& target) const {
        return MountFilter(u,m,rank,effect,const_cast<TechnoClass*>(&target),borrow);
    }
    bool Special(const TechnoClass& target) const {
        return m.mode==YR_MOUNT_AUTO && (m.mask[rank]&YR_MOUNT_SPECIAL) && (m.mask[rank]&512) &&
            target.House && target.House->Class && !_stricmp(target.House->Class->IniName,"Special");
    }
    void Observe(const TechnoClass& target,int score) const {
        if (!candidates || !score || !NativeMountRelation(u,target)) return;
        auto item=MountTargetOf(const_cast<TechnoClass*>(&target),(std::max)(1,score));
        if (item.id) candidates->push_back(item);
    }
    AbstractClass* Acquire() const {
        const auto threats=borrow.slot.Weapon->Allowed_Threats();
        auto* target=u.TechnoClass::Greatest_Threat(ThreatType(threats|THREAT_RANGE),u.Get_Coord(),false);
        if (candidates && candidates->size()>1) {
            // Keep the first score for an ID, even on multi-cell buildings.
            // The same ID order gives logarithmic lookup after each shot.
            std::stable_sort(candidates->begin(),candidates->end(),[](const auto& a,const auto& b) {
                return a.id<b.id;
            });
            candidates->erase(std::unique(candidates->begin(),candidates->end(),[](const auto& a,const auto& b){
                return a.id==b.id;
            }),candidates->end());
        }
        return target;
    }
};
static bool RoundActive(Book& book,Book::Round& round)
{
    if (!*round.effect) return true;
    auto it=book.slots.find(round.effect);
    return it!=book.slots.end() && it->second.state.epoch==round.epoch &&
        it->second.resolve(round.layer,round.serial);
}
static int BurstTick(TechnoClass& u,Borrow& borrow,Book::Round& r,AbstractClass* dest)
{
    const auto ref=YR::Common::Reference(u);
    if (!ref.id || !dest) return 0;
    const auto* obj=As_Object(dest);
    const BurstTarget aim(obj);
    const auto firingHouse=u.House;
    const auto arm=u.Arm;
    const int charge=u.ChargeTurretDelay,burst=u.BurstIndex;
    auto* book=u.Observations;
    int result=0;
    for (int i=0;i<(r.mode==3 ? 2 : 1);++i) {
        borrow.assignedSpawn=borrow.assignedDisk=false;
        u.BurstIndex=!r.delay && *r.effect ? r.next : r.mode==3 ? i : r.mode==1 ? r.next%2 :
            r.mode==2 ? int(r.next>=(r.total/2+r.total%2)) : 0;
        if (GameTrace::effectEvents)
            std::fprintf(GameTrace::effectEvents,"A %d %d %s %d %d %d %d\n",Frame,u.Fetch_ID(),
                borrow.slot.Weapon->Name(),dest->Fetch_ID(),borrow.slot.Weapon->Spawner,
                borrow.slot.Weapon->Suicide,borrow.slot.Weapon->LimboLaunch);
        const ShotAttempt attempt(u);
        auto* bullet=u.TechnoClass::Fire_At(dest,borrow.number);
        if (GameTrace::effectEvents)
            std::fprintf(GameTrace::effectEvents,"R %d %d %d %d\n",Frame,borrow.assignedSpawn,bullet!=nullptr,
                YR::Common::Resolve(ref).object!=&u ? -1 : u.IsInLimbo ? 1 : u.Strength<=0 ? 2 : 0);
        if (YR::Common::Resolve(ref).object!=&u) return -1;
        const bool launched=attempt.Finish(u,bullet!=nullptr || (*r.effect && borrow.assignedDisk));
        // A spawner still needs its manager assignment. Ordinary instant
        // impacts use the arm delay from this shot before restoring the slot.
        if (!result) result=ShotReceipt(borrow.assignedSpawn,launched,int(borrow.slot.Weapon->ROF),int(u.Arm));
        u.Arm=arm;
        u.ChargeTurretDelay=charge;
        u.BurstIndex=burst;
        if (!u.IsActive || u.Strength<=0 || u.IsInLimbo) return -1;
        if (borrow.assignedSpawn || borrow.slot.Weapon->Suicide || borrow.slot.Weapon->LimboLaunch) break;
        if (!aim.Live() || u.House!=firingHouse) {
            // Keep the successful shot receipt, but retire both the paired
            // barrel and any delayed continuation, including recycled IDs.
            r.next=r.total-1;
            break;
        }
        if (*r.effect && (u.Observations!=book || !RoundActive(*book,r))) break;
    }
    ++r.next;
    return result;
}
static int StartBurst(TechnoClass& u,AbstractClass* dest,Borrow& borrow,int index,const char* name,Book::Slot* effect,unsigned layer=0)
{
    auto* api=Policy(!effect);
    if (!api || !dest || !borrow.slot.Weapon) return 0;
    Book::Round r;
    r.gun=index;
    r.slot=borrow.number;
    r.total=(std::max)(1,int(borrow.slot.Weapon->Burst));
    // One native launch owns the shooter or its spawn manager. Further
    // rounds must not retarget a manager or re-enter a released shooter.
    if (borrow.slot.Weapon->Spawner || borrow.slot.Weapon->Suicide || borrow.slot.Weapon->LimboLaunch)
        r.total=1;
    if (effect) {
        strcpy_s(r.effect,effect->state.name);
        r.epoch=effect->state.epoch;
        r.layer=layer;
        r.serial=effect->clock(layer).serial;
    }
    if (r.total>1 && api->burst) r.delay=api->burst(effect ? r.effect : nullptr,name,&r.mode);
    if (r.delay>0) {
        r.shooterHouse=RoundHouse(&u);
        r.targetHouse=RoundHouse(dest);
        if (dest->Fetch_RTTI()==RTTI_CELL) {
            const auto cell=dest->Center_Coord().As_Cell();
            r.cell=cell.Y*MAP_CELL_W+cell.X;
        } else r.target=dest->Fetch_ID();
        auto f=borrow.slot.FireFLH;
        r.x=f.X; r.y=f.Y; r.z=f.Z;
        r.body=borrow.onBody;
    }
    auto* current=u.Observations;
    if (effect && r.delay<=0 && r.total>1) {
        // Each entry is an actual shot. Impacts and feedback can remove
        // the source or the recipient before the next synchronous round.
        const auto* aim=As_Object(dest);
        const YR::Common::Combat::Engine::Identity target(aim);
        int result=0;
        while (r.next<r.total) {
            int fired=BurstTick(u,borrow,r,dest);
            if (fired<0) return -1;
            if (!fired) break;
            result=fired;
            if (r.next>=r.total || current!=u.Observations || !target.Matches(aim) || !effect->active ||
                !effect->resolve(layer,r.serial) || effect->state.epoch!=r.epoch || !FilterShot(u,r.effect,name,dest,borrow)) break;
        }
        return result;
    }
    const int result=BurstTick(u,borrow,r,dest);
    if (result<=0 || r.delay<=0 || r.next>=r.total || current!=u.Observations) return result;
    if (effect && (effect->state.epoch!=r.epoch || !effect->resolve(layer,r.serial))) return result;
    r.layer=layer;
    auto& b=Ensure(u);
    b.bursts.emplace(int64_t(Frame)+r.delay,r);
    // Keep a successful surfacing burst above water through its scheduled
    // gaps. Failed or cancelled first rounds never create a lease.
    if (Sea::Unified(u) && Sea::NeedsSurface(borrow.slot.Weapon))
        Sea::Hold(static_cast<UnitClass&>(u),int((std::min)(int64_t(INT_MAX),int64_t(r.total-1)*r.delay+1)));
    if (effect) {
        ++b.pendingMounts[r.serial];
        return result;
    }
    auto& ready=b.extraReady[index];
    ready=(std::max)(ready,int64_t(Frame)+int64_t(r.total-1)*r.delay+1);
    return result;
}
static bool ContinueBursts(TechnoClass& u)
{
    auto* book=u.Observations;
    if (!book || book->bursts.empty() || Borrow::current || !Policy(true)) return true;
    // Only due ticks are extracted. Revalidate both endpoints and effect
    // lifetime before every shot, including the first tick after load.
    while (!book->bursts.empty() && book->bursts.begin()->first<=Frame) {
        auto task=book->bursts.extract(book->bursts.begin());
        auto& r=task.mapped();
        if (*r.effect) {
            auto pending=book->pendingMounts.find(r.serial);
            if (!--pending->second) book->pendingMounts.erase(pending);
        }
        if ((*r.effect && !ObservationRulesActive()) || !RoundActive(*book,r)) continue;
        auto* target=RoundTarget(r);
        if (!target || unsigned(r.gun)>=unsigned(Weapons.Count()) ||
            RoundHouse(&u)!=r.shooterHouse || RoundHouse(target)!=r.targetHouse) continue;
        auto* gun=Weapons[r.gun];
        auto* slot=u.Get_Class_Weapon_Data(r.slot);
        if (!slot || !CanMount(u,gun)) continue;
        Borrow borrow(u,r.slot,*slot,gun);
        borrow.extra=true;
        borrow.onBody=r.body!=0;
        borrow.slot.FireFLH=Point3D(r.x,r.y,r.z);
        if (*r.effect) {
            const auto* api=Policy();
            const int id=api ? api->index(r.effect) : -1;
            const auto* def=id>=0 ? RuleAt(*api,id) : nullptr;
            auto* m=def ? def->mount : nullptr;
            if (!m || m->slot!=r.slot) continue;
            const int rank=m->weapon[0] && !_stricmp(m->weapon[0],gun->Name()) ? 0 : 1;
            if (!m->weapon[rank] || _stricmp(m->weapon[rank],gun->Name()) ||
                !MountAllowed(u,*m,rank,r.effect,target,borrow)) continue;
        } else if (!FilterShot(u,nullptr,gun->Name(),target,borrow)) continue;
        int result=BurstTick(u,borrow,r,target);
        if (result<0 || u.Observations!=book) return false;
        if (!RoundActive(*book,r)) continue;
        if (result && r.next<r.total) {
            if (*r.effect) ++book->pendingMounts[r.serial];
            task.key()=int64_t(Frame)+r.delay;
            book->bursts.insert(std::move(task));
        }
    }
    return true;
}
static bool FireExtras(TechnoClass& unit,AbstractClass* target,int which,const YR_ExtraListV1& list,bool preview=false)
{
    if (!list.shots || !list.count || !target || !unit.IsActive || unit.Strength<=0) return false;
    const auto ref=YR::Common::Reference(unit);
    if (!ref.id) return false;
    const auto* aim=As_Object(target);
    const BurstTarget originalAim(aim);
    // Only the configured list for the current rank and fired slot is
    // enumerated. Expirations use absolute deadlines, no per-frame walk.
    for (uint32_t i=0;i<list.count;++i) {
        const auto& shot=list.shots[i];
        if (!shot.weapon || !*shot.weapon || (shot.only_aboard && !unit.Transporter)) continue;
        const auto it=weaponIDs.find(shot.weapon);
        if (it==weaponIDs.end() || unsigned(it->second)>=unsigned(Weapons.Count())) continue;
        auto* gun=Weapons[it->second];
        if ((preview && !Sea::NeedsSurface(gun)) || !CanMount(unit,gun)) continue;
        auto* dest=shot.feedback ? &unit : target;
        if (dest->Is_Techno()) {
            auto* victim=static_cast<TechnoClass*>(dest);
            if (!victim->IsActive || victim->Strength<=0 || !victim->TClass ||
                (shot.check_versus && gun->WarheadPtr->Versus(victim->TClass->Armor)==0.)) continue;
        }
        if (!ProjectileAllowed(unit,*gun,dest->In_Air(),shot.check_aa,shot.check_aa_only,shot.check_ag)) continue;
        const auto* data=unit.Get_Class_Weapon_Data(which);
        if (!data) continue;
        Borrow scope(unit,which,*data,gun);
        scope.extra=true;
        scope.onBody=shot.on_body!=0;
        if (shot.has_flh) scope.slot.FireFLH=Point3D(shot.f,shot.l,shot.h);
        if (!FilterShot(unit,nullptr,shot.weapon,dest,scope)) continue;
        if (shot.check_range && !unit.In_Range(dest,which)) continue;
        if (unit.Observations) {
            auto next=unit.Observations->extraReady.find(it->second);
            if (next!=unit.Observations->extraReady.end() && Frame<next->second) continue;
        }
        if (preview) {
            if (dest!=&unit && dest->Is_Techno() &&
                !Sea::CanAim(unit,*static_cast<TechnoClass*>(dest),gun)) continue;
            return true;
        }
        const int result=StartBurst(unit,dest,scope,it->second,shot.weapon,nullptr);
        if (result<0) return false;
        if (shot.check_rof && result>0) {
            // The real shot includes native multipliers. A failed launch
            // cannot consume a cooldown or shorten an unfinished burst.
            auto& next=Ensure(unit).extraReady[it->second];
            next=(std::max)(next,int64_t(Frame)+result-1);
        }
        if (!originalAim.Live() || unit.Strength<=0 || !unit.IsActive) return false;
    }
    return false;
}
// K AttachWeapon/Rearm.h. Query the completed-round branch once before
// the first target. Native per-shot rearm and the primary clock are separate.
static int MountCooldown(TechnoClass& u,const WeaponTypeClass& gun,int slot)
{
    const int burst=u.BurstIndex;
    u.BurstIndex=(std::max)(1,int(gun.Burst));
    const int delay=(std::max)(1,u.Rearm_Delay(slot));
    u.BurstIndex=burst;
    return delay;
}
static bool UpdateMounts(TechnoClass& u,int fired,AbstractClass* aim,const Def* pulse)
{
    auto* b=u.Observations;
    const bool force=pulse!=nullptr;
    const bool tick=!force && fired<0;
    if (!b || !b->mounts || Borrow::current || (tick && b->mountDue>Frame) ||
        b->frozen || b->spin || !u.House || !u.TClass || !u.IsActive || u.IsInLimbo || u.Strength<=0 ||
        u.Deactivated || u.IsUnderEMP() || u.IsImmobilized || u.IsBeingWarpedOut() || u.TemporalTargetingMe ||
        (u.Fetch_RTTI()==RTTI_BUILDING && u.CurrentMission==MISSION_CONSTRUCTION)) return true;
    const auto* api=Policy();
    if (!api) return true;
    const auto shooter=YR::Common::Reference(u);
    if (!shooter.id) return true;
    const BurstTarget original(As_Object(aim));
    const auto* shootingHouse=u.House;
    // ExtraFire::UpdateMounts snapshots the active instances before firing.
    // A hit may expire a lease, compact clocks, or re-grant the same type.
    struct PendingShot {
        const YR_MountV1* mount;
        Book::Slot* slot;
        uint32_t epoch;
        unsigned layer;
        uint64_t serial;
    };
    std::vector<PendingShot> due;
    const auto queue=[&](const YR_MountV1* m,Book::Slot* slot) {
        if (!m || !slot->active || unsigned(m->slot)>=TechnoTypeClass::MAX_WEAPONS ||
            m->slot>=(std::max)(2,int(u.TClass->WeaponCount))) return;
        if (!force) {
            if (m->mode==YR_MOUNT_FIRE ? m->slot!=fired : fired>=0) return;
            if (m->mode!=YR_MOUNT_AUTO && m->target>=YR_MOUNT_ALL && m->target<=YR_MOUNT_ROUND) return;
        }
        if (tick) {
            if (slot->state.updated==int64_t(Frame)+1) {
                b->mountDue=(std::min)(b->mountDue,slot->state.updated);
                return;
            }
            slot->state.updated=int64_t(Frame)+1;
        }
        for (unsigned i=slot->firstMount;i<slot->endMount;++i) {
            const auto& binding=b->mountOrder[i];
            // Last part of EffectKey is the decimal layer with no separator.
            // Enumerate 0,1,10,100,...,11,...,2 without per-frame key strings,
            // sorting or a second per-layer array.
            unsigned suffix=0;
            for (unsigned n=0;n<binding.count;++n) {
                const unsigned layer=binding.first+suffix;
                const auto& clock=slot->clock(layer);
                const bool cooling=m->rof[0] && m->rof[1] && Frame<clock.time;
                if (tick) b->mountDue=(std::min)(b->mountDue,cooling ? clock.time : int64_t(Frame)+1);
                if (force || (!cooling && !b->pendingMounts.contains(clock.serial)))
                    due.push_back({m,slot,slot->state.epoch,layer,clock.serial});
                if (binding.count<=10) ++suffix;
                else if (suffix && uint64_t(suffix)*10<binding.count) suffix*=10;
                else {
                    while (suffix%10==9 || suffix+1>=binding.count) suffix/=10;
                    ++suffix;
                }
            }
        }
    };
    if (force) {
        const auto found=b->slots.find(pulse->name);
        if (found!=b->slots.end()) queue(pulse->mount,&found->second);
    } else {
        if (tick) b->mountDue=INT64_MAX;
        for (unsigned i=0;i<b->mountOrder.size();) {
            const auto& binding=b->mountOrder[i];
            const auto* r=RuleAt(*api,binding.id);
            if (r) queue(r->mount,binding.slot);
            i=binding.slot->endMount;
        }
    }
    for (auto [m,slot,epoch,layer,serial]:due) {
        if (slot->state.epoch!=epoch || !slot->resolve(layer,serial)) continue;
        const auto* name=slot->state.name;
        int rank=u.Veterancy.Is_Elite() ? 1 : 0;
        if (rank && (!m->weapon[1] || !weaponIDs.contains(m->weapon[1]))) rank=0;
        if (auto* p=Decisions(); p && p->mount_rank) {
            const int selected=p->mount_rank(name,rank,u.Transporter!=nullptr,layer);
            if (selected==-1) continue;
            if (unsigned(selected)<=1) rank=selected;
        }
        if (!m->weapon[rank] || (m->aboard[rank] && !u.Transporter) ||
            (!force && m->rof[rank] && Frame<slot->ready(layer))) continue;
        const auto found=weaponIDs.find(m->weapon[rank]);
        if (found==weaponIDs.end() || unsigned(found->second)>=unsigned(Weapons.Count())) continue;
        auto* gun=Weapons[found->second];
        const auto* native=u.Get_Class_Weapon_Data(m->slot);
        if (!native || !CanMount(u,gun)) continue;
        Borrow borrow(u,m->slot,*native,gun);
        borrow.extra=true;
        borrow.onBody=m->body[rank]!=0;
        const int* xyz=m->flh[rank];
        if (m->has_flh[rank]) borrow.slot.FireFLH=Point3D(xyz[0],xyz[1],xyz[2]);
        const auto valid=[&](AbstractClass* target) {
            return MountAllowed(u,*m,rank,name,target,borrow);
        };
        // ExtraFire::FireMount. Only the first target owns the independent
        // rearm query. Pulses bypass both the cooldown and the pending burst.
        bool continuing=force;
        const auto fire=[&](AbstractClass* destination) {
            const bool start=!continuing && m->rof[rank];
            const int cooldown=start ? MountCooldown(u,*gun,m->slot) : 0;
            const int result=StartBurst(u,destination,borrow,found->second,m->weapon[rank],slot,layer);
            if (result<0 || u.Observations!=b || !u.IsActive || u.Strength<=0 || u.IsInLimbo ||
                !original.Live() || u.House!=shootingHouse) return -1;
            // The shot itself can reapply Delay.Init. ExtraFire charges
            // cooldown before the shot. Commit its receipt to the retained
            // serial even after that serial moved into the waiting suffix.
            if (!slot->locate(layer,serial)) return 0;
            if (start && (!gun->Spawner || result)) {
                const YR_MountCycleV1 shot{sizeof(shot),shooter.id,m->slot,int32_t(Frame),
                    1,cooldown,1,slot->ready(layer),name,m->weapon[rank]};
                slot->ready(layer)=Policies::MountReady(shot);
            }
            if (slot->state.epoch!=epoch || layer>=unsigned(slot->active)) return 0;
            continuing=true;
            return result ? 1 : 0;
        };
        AbstractClass* target=fired>=0 ? aim : u.TarCom;
        if (m->target==YR_MOUNT_SELF || m->target==YR_MOUNT_POSITION) {
            if (!force && m->mode==YR_MOUNT_TARGET && !target) continue;
            target=m->target==YR_MOUNT_SELF ? static_cast<AbstractClass*>(&u) : u.Get_Cell_Ptr();
            if (valid(target) && fire(target)<0) return false;
            continue;
        }
        const bool feedback=(m->mask[rank]&YR_MOUNT_FEEDBACK)!=0;
        if (m->target!=YR_MOUNT_SINGLE) {
            if (slot->automatic.empty()) slot->automatic.resize(slot->clocks.size()+1);
            auto& state=slot->automatic[layer];
            if (force || Frame>=state.scanAt || state.shooterHouse!=RoundHouse(&u)) {
                state.scanAt=int64_t(Frame)+m->interval;
                state.shooterHouse=RoundHouse(&u);
                state.candidates.clear();
                MountScan(u,*m,borrow,rank,name,&state.candidates).Acquire();
            }
            std::vector<MountSelection::Candidate> eligible;
            eligible.reserve(state.candidates.size());
            for (auto& candidate:state.candidates)
                if (auto* object=MountTarget(candidate); object && valid(object))
                    eligible.push_back({uint32_t(candidate.id),candidate.score});
            const auto selected=MountSelection::Select(std::move(eligible),
                MountSelection::Selection(m->target),m->limit,state.previous);
            for (auto id:selected) {
                // Reacquire the vector on every shot. A nested callback can
                // move this serial to a different layer in the same slot.
                auto& candidates=slot->automatic[layer].candidates;
                auto it=std::lower_bound(candidates.begin(),candidates.end(),id,
                    [](const auto& entry,uint32_t key){return uint32_t(entry.id)<key;});
                if (it==candidates.end() || uint32_t(it->id)!=id) continue;
                auto* candidate=MountTarget(*it);
                if (!valid(candidate)) continue;
                AbstractClass* destination=feedback ? static_cast<AbstractClass*>(&u) : candidate;
                if (!valid(destination)) continue;
                const int result=fire(destination);
                if (result<0) return false;
                if (slot->state.epoch!=epoch || !slot->resolve(layer,serial)) break;
                if (m->target==YR_MOUNT_ROUND) slot->automatic[layer].previous=id;
                if (result && gun->Spawner) break;
            }
            continue;
        }
        if (m->mode==YR_MOUNT_AUTO) {
            if (slot->automatic.empty()) slot->automatic.resize(slot->clocks.size()+1);
            auto& state=slot->automatic[layer];
            target=MountTarget(state.target);
            if ((target && target->Is_Techno() && state.shooterHouse!=RoundHouse(&u)) ||
                (target && !valid(target))) target=nullptr;
            if (!target) {
                state.target={};
                if (force || Frame>=state.scanAt) {
                    state.scanAt=int64_t(Frame)+m->interval;
                    target=MountScan(u,*m,borrow,rank,name,nullptr).Acquire();
                    state.shooterHouse=RoundHouse(&u);
                    state.target=MountTargetOf(target);
                }
            }
        }
        if (feedback) target=&u;
        if (valid(target) && fire(target)<0) return false;
    }
    return true;
}
static bool Mounts(TechnoClass& u,int fired=-1,AbstractClass* aim=nullptr)
{
    return UpdateMounts(u,fired,aim,nullptr);
}
static bool PulseMount(TechnoClass& u,uint32_t id)
{
    const auto* api=Policy();
    const auto* r=api ? RuleAt(*api,id) : nullptr;
    return !r || !r->mount || UpdateMounts(u,-1,nullptr,r);
}
static const YR_InterceptorV1* Interception() {
    const auto* a=RulesActive()?Lookup<YR_InterceptorV1>(YR_INTERCEPTOR_SERVICE,1):nullptr;
    return a && a->reset && a->configure && a->weapon ? a : nullptr;
}
static void Flare(TechnoClass& attacker,AbstractClass* target)
{
    if (!target || Borrow::current || !target->Is_Techno() || target==&attacker || !attacker.House) return;
    const auto* api=Policy();
    if (!api || !api->has_flares || !api->has_flares()) return;
    auto& victim=*static_cast<TechnoClass*>(target);
    if (!victim.TClass || !victim.House || attacker.House->Is_Ally(victim.House) ||
        !victim.IsActive || victim.IsInLimbo || victim.Strength<=0) return;
    const auto* data=Source(*api,victim.TClass->Name(),false);
    if (!data || !data->flare || !*data->flare || !data->flare_count) return;
    const auto* old=victim.Observations;
    if (old && (!old->flare.left || Frame<old->flare.ready)) return;
    const auto it=weaponIDs.find(data->flare);
    if (it==weaponIDs.end() || unsigned(it->second)>=unsigned(Weapons.Count())) return;
    auto* gun=Weapons[it->second];
    auto* original=victim.Get_Class_Weapon_Data(0);
    // Borrow owns a copy of the slot. A suicide or limbo launch may remove
    // the shooter during Fire_At, so never write the slot back to the source.
    if (!original || !CanMount(victim,gun)) return;
    const auto ref=YR::Common::Reference(victim);
    const auto enemy=YR::Common::Reference(attacker);
    if (!ref.id || !enemy.id) return;
    auto& b=Ensure(victim);
    if (b.flare.left==-2) b.flare.left=data->flare_count;
    BulletClass* bullet=nullptr;
    bool assignedSpawn=false;
    {
        Borrow scope(victim,0,*original,gun);
        scope.extra=gun->Spawner || gun->Suicide || gun->LimboLaunch;
        bullet=victim.Fire_At(&attacker,0);
        // Native suicide returns no projectile. Do not touch the retired
        // source or consume a flare on a failed/blocked launch.
        if (gun->Suicide) return;
        assignedSpawn=scope.assignedSpawn;
    }
    if (YR::Common::Resolve(ref).object!=&victim || victim.Observations!=&b || (!bullet && !assignedSpawn)) return;
    if (b.flare.left>0) --b.flare.left;
    b.flare.ready=int64_t(Frame)+data->flare_delay;
    if (!bullet) return; // Successful native spawn target assignment, no decoy bullet.
    ObjectLinks::RedirectIncoming(victim,*bullet);
    if (YR::Common::Resolve(enemy).object!=&attacker || attacker.TarCom!=target) return;
    const YR::Common::Combat::Engine::Identity projectile(bullet);
    attacker.Assign_Target(bullet);
    if (!Interception() || !projectile.Matches(bullet) || YR::Common::Resolve(enemy).object!=&attacker ||
        attacker.TarCom!=bullet || !attacker.IsActive || attacker.IsInLimbo || attacker.Strength<=0) return;
    const int index=attacker.What_Weapon_Should_I_Use(bullet);
    if (unsigned(index)>=TechnoTypeClass::MAX_WEAPONS) return;
    const auto* slot=attacker.Get_Class_Weapon_Data(index);
    if (slot && slot->Weapon && slot->Weapon->Bullet && slot->Weapon->WarheadPtr &&
        !slot->Weapon->Suicide && !slot->Weapon->LimboLaunch && !slot->Weapon->Spawner &&
        attacker.Can_Fire(bullet,index,true)==FIRE_OK) attacker.Fire_At(bullet,index);
}
const WeaponDataStruct* FinalWeapon(const TechnoClass& unit,int slot,const WeaponDataStruct* native)
{
    if (Borrow::Matches(unit,slot)) return &Borrow::current->slot;
    auto* book=unit.Observations;
    if (!native || !book || book->guns.empty() || unsigned(slot)>=TechnoTypeClass::MAX_WEAPONS || !Policy()) return native;
    const unsigned key=unsigned(slot)*2+unsigned(unit.Veterancy.Is_Elite());
    auto it=book->guns.find(key);
    if (it==book->guns.end()) return native;
    auto& gun=it->second;
    if (unsigned(gun.index)>=unsigned(Weapons.Count()) || !Weapons[gun.index]) return native;
    gun.data=*native;
    gun.data.Weapon=Weapons[gun.index];
    return &gun.data;
}
static const TechnoClass* pulsing=nullptr;
static const WarheadTypeClass* pulseType=nullptr;
static bool Liftable(const TechnoClass& u)
{
    return (u.Fetch_RTTI()==RTTI_UNIT || u.Fetch_RTTI()==RTTI_AIRCRAFT) &&
        u.TClass && u.TClass->IsVoxel && !u.Transporter && !u.IsSinking && !u.IsCrashing;
}
static JumpjetLocomotionClass* Jet(TechnoClass& u)
{
    return JumpjetLocomotionClass::From(static_cast<FootClass&>(u).Locomotion);
}
static void Lift(TechnoClass& u,const WarheadTypeClass* wh,const YR_ObservationLiftV1& rule,
                 int raw,TechnoClass* source,HouseClass* owner)
{
    if ((pulsing==&u && pulseType==wh) || !Liftable(u) || std::strlen(wh->Name())>=64) return;
    auto& b=Ensure(u);
    const auto now=uint32_t(Frame);
    if (!b.spin) {
        b.spin=std::make_unique<Book::Spin>();
        auto& initial=*b.spin;
        initial.base=u.Get_Height_AGL();
        initial.body=u.PrimaryFacing.Current().As_Int() & 65535;
        initial.turret=u.SecondaryFacing.Current().As_Int() & 65535;
        if (auto* jet=Jet(u)) initial.jet=jet->Body_Angle().As_Int() & 65535;
        initial.lastUpdate=now-1;
    }
    auto& s=*b.spin;
    if (std::strcmp(s.warhead,wh->Name())) s.lastPulse=now;
    strcpy_s(s.warhead,wh->Name());
    s.from=u.Get_Height_AGL();
    s.start=now;
    s.damage=rule.damage<0 ? raw : rule.damage;
    b.pulseWarhead=wh;
    b.attackerRef=source ? YR::Common::Reference(*source) : YR::Common::TechnoRef{};
    s.attacker=b.attackerRef.id;
    if (!owner && source) owner=source->House;
    s.owner=owner ? owner->Fetch_Heap_ID() : -1;
}
static bool SpinTick(TechnoClass& u,Book& b)
{
    auto& s=*b.spin;
    const auto now=uint32_t(Frame);
    if (s.lastUpdate==now) return true;
    s.lastUpdate=now;
    if (!Liftable(u)) { b.spin.reset(); return false; }
    const auto* api=Policy();
    const auto* w=api ? Source(*api,s.warhead,true) : nullptr;
    if (!b.pulseWarhead && w) {
        // One lookup on the first update after load, after swizzling. No type
        // pointer or registration number is copied from the previous session.
        b.pulseWarhead=WarheadTypeClass::From_Name(s.warhead);
        const auto* entry=s.attacker ? TargetTracker.Find_Index(s.attacker) : nullptr;
        if (entry && entry->Data && entry->Data->Is_Techno())
            b.attackerRef=YR::Common::Reference(*static_cast<TechnoClass*>(entry->Data));
    }
    const auto* wh=b.pulseWarhead;
    const auto c=w && wh ? w->lift : YR_ObservationLiftV1{};
    const unsigned age=now-s.start;
    const bool done=c.duration<=0 || age>=unsigned(c.duration);
    const unsigned ramp=unsigned((std::max)(0,c.ramp));
    const int64_t peak=(std::min)(int64_t(INT_MAX)-65536,int64_t(s.base)+c.height);
    int height=done ? s.base : int(peak);
    if (!done && age<ramp) height=int(s.from+(peak-s.from)*(age+1u)/ramp);
    else if (!done && unsigned(c.duration)-age<ramp)
        height=int(s.base+(peak-s.base)*(unsigned(c.duration)-age)/ramp);
    bool pulse=c.duration>0 && s.damage>0 && now-s.lastPulse>=unsigned(c.interval) && age<=unsigned(c.duration);
    uint32_t phase=(s.phase+unsigned(c.rotation)*256u)&65535u;
    bool accepted=false;
    if (c.duration>0 && age<=unsigned(c.duration) && RulesActive()) {
        const auto* step=Policies::Tail<YR_ObservationStepV1>(YR_OBSERVATION_POLICY_SERVICE);
        if (step && step->lift_step) {
            int32_t nextHeight=-1,emit=-1;
            uint32_t turn=UINT32_MAX;
            const auto epoch=GameModule().ServiceRevision();
            try {
                accepted=step->lift_step(s.warhead,age,s.base,s.from,now-s.lastPulse,s.phase,done,
                    &nextHeight,&turn,&emit)==1 && unsigned(emit)<=1 &&
                    (done || (unsigned(nextHeight)<=unsigned(INT_MAX-65536) && turn<=65535)) &&
                    epoch==GameModule().ServiceRevision();
            } catch (...) { accepted=false; }
            if (accepted) {
                if (!done) { height=nextHeight; phase=turn; }
                pulse=emit && s.damage>0;
            }
        }
    }
    if (!done && !accepted) {
        if (auto* p=Decisions(); p && p->lift) {
            int32_t nextHeight=height,emit=pulse;
            uint32_t turn=phase;
            if (p->lift(s.warhead,age,s.base,s.from,now-s.lastPulse,&nextHeight,&turn,&emit)==1 &&
                unsigned(nextHeight)<=unsigned(INT_MAX-65536) && turn<=65535 && unsigned(emit)<=1) {
                height=nextHeight;
                phase=turn;
                pulse=emit && s.damage>0;
            }
        }
    }
    if (pulse) s.lastPulse=now;
    s.phase=phase;
    const int turn=done ? 0 : int(s.phase);
    const auto snapshot=s;
    const auto attacker=b.attackerRef;
    if (done) b.spin.reset();
    if (u.Get_Height_AGL()!=height) u.Set_Height_AGL(height);
    u.PrimaryFacing.Set(DirType(snapshot.body+turn));
    u.SecondaryFacing.Set(DirType(snapshot.turret+turn));
    if (snapshot.jet>=0) if (auto* jet=Jet(u)) jet->Set_Body_Angle(DirType(snapshot.jet+turn));
    u.Mark(MARK_CHANGE);
    if (!pulse) return !done;
    const auto* old=pulsing;
    const auto* oldType=pulseType;
    pulsing=&u;
    pulseType=wh;
    int damage=snapshot.damage;
    auto* source=const_cast<TechnoClass*>(YR::Common::Resolve(attacker).object);
    auto* owner=unsigned(snapshot.owner)<unsigned(Houses.Count()) ? Houses[snapshot.owner] : nullptr;
    u.Take_Damage(damage,0,wh,source,false,false,owner);
    pulsing=old;
    pulseType=oldType;
    // Damage may destroy the recipient. Never re-enter its AI on a pulse.
    return true;
}
static bool EchoDamage(TechnoClass& victim,const std::vector<const Def*>& groups,int& damage,
                       const WarheadTypeClass* wh,TechnoClass*& source,HouseClass* owner,bool forced,bool noCrew,
                       const Directional::Shot* projectile)
{
    const auto subject=YR::Common::Reference(victim);
    if (!subject.id || !wh || damage<=0) return true;
    const YR::Common::Combat::Engine::HitSource sourceID(source);
    const bool settled=victim.DestructionSettled;
    const int total=damage;
    std::set<int> seen;
    std::vector<YR::Common::TechnoRef> others;
    for (const auto* r:groups) {
        const auto bucket=holders.find(r->name);
        if (bucket==holders.end()) continue;
        others.clear();
        // Only this effect's participants, in stable ID order. Capture all
        // candidates before dealing damage; a death can erase any index.
        for (int id:bucket->second) {
            if (id==subject.id || seen.contains(id)) continue;
            const auto* node=TargetTracker.Find_Index(id);
            if (!node || !node->Data || !node->Data->Is_Techno()) continue;
            auto* u=static_cast<TechnoClass*>(node->Data);
            if (!u->IsActive || !u->Observations || u->IsInLimbo || u->Strength<=0 || u->DestructionSettled) continue;
            if (r->shared_target!=2 && (!victim.House || !u->House || (u->House!=victim.House &&
                (r->shared_target!=1 || !victim.House->Is_Ally(u->House))))) continue;
            if (r->shared_range>0) {
                // Horizontal center distance, with no building footprint deduction.
                const double dx=double(victim.PositionCoord.X)-u->PositionCoord.X;
                const double dy=double(victim.PositionCoord.Y)-u->PositionCoord.Y;
                if (dx*dx+dy*dy>r->shared_range*r->shared_range) continue;
            }
            auto it=u->Observations->slots.find(r->name);
            if (it==u->Observations->slots.end() ||
                !std::any_of(it->second.leases.begin(),it->second.leases.end(),Active)) continue;
            auto ref=YR::Common::Reference(*u);
            if (ref.id) { seen.insert(id); others.push_back(ref); }
        }
        if (others.empty()) continue;
        const int divisor=r->split_damage ? int(others.size())+1 : 1;
        const int part=total/divisor;
        int left=total%divisor;
        damage=(std::min)(damage,part);
        for (const auto ref:others) {
            int amount=part+(left>0);
            if (left>0) --left;
            if (!amount) break;
            auto* u=const_cast<TechnoClass*>(YR::Common::Resolve(ref).object);
            if (!u || u->Strength<=0 || u->IsInLimbo || !u->IsActive || u->DestructionSettled) continue;
            // An indivisible point can go entirely to a peer. A blocked
            // share must still let the synchronous 606 action terminate.
            using Attempt=YR::Common::Combat::Engine::DestroyAttempt;
            struct SharedHit {
                explicit SharedHit(const int& part) { echo=&part; }
                ~SharedHit() { echo=nullptr; }
            } sharedHit(amount);
            Directional::Hit credit(projectile,u,amount,nullptr,Directional::Hit::Shared);
            auto* hit=forced && damage==0 ? Attempt::Match(damage) : nullptr;
            if (hit && !hit->retry) {
                const int before=u->Strength;
                Attempt shared(&amount);
                u->Take_Damage(amount,0,wh,source,forced,noCrew,owner);
                if (shared.retry || YR::Common::Resolve(ref).object!=u || u->Strength<before ||
                    u->DestructionSettled || u->IsInLimbo || !u->IsActive) hit->retry=true;
            } else {
                u->Take_Damage(amount,0,wh,source,forced,noCrew,owner);
            }
            if (YR::Common::Resolve(subject).object!=&victim || victim.Strength<=0 || !victim.IsActive ||
                victim.IsInLimbo || (!settled && victim.DestructionSettled)) return false;
            sourceID.Refresh(source,victim);
        }
    }
    return true;
}
// Per-hit scope: a shield break can recurse or detach an effect. Keep only
// the pre-hit rule IDs and generations, never a borrowed slot across callbacks.
struct ShieldHit {
    struct Candidate { uint32_t id,epoch; };
    Book* book{};
    int floor{};
    Candidate first{};
    std::vector<Candidate> others;
    void add(Book& b,Candidate c) {
        if (!book) { book=&b; first=c; }
        else others.push_back(c);
    }
};
// A warhead can restore a spent charge or remove protection even on
// a zero-damage hit. Only check the rule that actually stopped action 32.
static void FinishBlockedHit(TechnoClass& victim,const int& damage) noexcept {
    using Attempt=YR::Common::Combat::Engine::DestroyAttempt;
    auto* hit=Attempt::Match(damage);
    if (!hit || hit->retry || hit->block==Attempt::None) return;
    const auto* api=Policy();
    if (!api) return;
    // Both hit processing and publication of managed layers refresh the book.
    const auto* book=victim.Observations;
    if (hit->block==Attempt::Immune) {
        hit->retry=!book || !book->invulnerable;
        return;
    }
    const auto* rule=RuleAt(*api,hit->rule);
    if (!book || !rule) { hit->retry=true; return; }
    const auto it=book->slots.find(rule->name);
    if (it==book->slots.end() || !it->second.active) { hit->retry=true; return; }
    const auto& state=it->second.state;
    if (hit->block==Attempt::Floor) {
        hit->retry=Frame>=state.lockedUntil && Frame<state.unlockAt;
        return;
    }
    hit->retry=!state.remaining || state.evadeAt>Frame ||
        (hit->charges>0 && state.remaining>0 && state.remaining<hit->charges);
}
static bool TryEvade(TechnoClass& victim,Book& b,Book::Slot& slot,const Def& r,VisualStarts& starts,
                     YR::Common::Combat::Engine::DestroyAttempt* hit=nullptr,uint32_t id=0)
{
    auto& state=slot.state;
    if (!state.remaining || Frame<state.evadeAt) return false;
    double chance=r.chance;
    int32_t cooldown=r.cooldown;
    if (auto* p=Decisions(); p && p->evasion) {
        double value=chance;
        int32_t delay=cooldown;
        if (p->evasion(r.name,state.remaining,victim.Strength,&value,&delay)==1 &&
            value>=0 && value<=1 && delay>=0) {
            chance=value;
            cooldown=delay;
        }
    }
    if (chance>=1. || (chance>0 && Scen && PAE::MixRandomDouble()<chance)) {
        if (hit) {
            hit->block=hit->Dodge;
            hit->rule=id;
            hit->charges=state.remaining;
            // The original roll is strict. Above its largest possible
            // sample another random draw alone cannot change the outcome.
            hit->retry=chance<=INT_MAX/2147483648.0;
        }
        state.evadeAt=int64_t(Frame)+cooldown;
        b.dirty=true;
        if (state.remaining>0 && --state.remaining==0) Disable(b,slot);
        EvadeVisual(victim,r.evade_success,false,&starts);
        return true;
    }
    EvadeVisual(victim,r.evade_failed,false,&starts);
    return false;
}
static bool EvadeHull(TechnoClass& victim,ShieldHit& pending) noexcept
{
    const auto* api=Policy();
    if (!api || !pending.book || victim.Observations!=pending.book) return false;
    try {
        VisualStarts starts;
        const auto roll=[&](ShieldHit::Candidate c) {
            auto* b=victim.Observations;
            const auto* r=RuleAt(*api,c.id);
            if (!r || !r->evasion || b!=pending.book) return false;
            const auto found=b->slots.find(r->name);
            if (found==b->slots.end() || !found->second.active || found->second.state.epoch!=c.epoch) return false;
            if (!TryEvade(victim,*b,found->second,*r,starts)) return false;
            if (found->second.managed && !found->second.state.remaining) {
                const YR::Common::Combat::Engine::EffectRecipient receiver(&victim);
                PAE::Remove(victim,r->name,0,true);
                if (!receiver.LiveRecipient(&victim)) return true;
            }
            starts.Flush(victim);
            return true;
        };
        if (roll(pending.first)) return true;
        // Preserve the order captured before shield processing.
        for (auto c:pending.others) if (roll(c)) return true;
        if (!starts.Flush(victim)) return true;
    } catch (...) { Clear(victim); }
    return false;
}
int HullDamage(TechnoClass& victim,ShieldHit& pending,int damage) noexcept
{
    if (pending.book && EvadeHull(victim,pending)) return 0;
    // Cap only the damage that survived the real armor and shield pipeline.
    if (!pending.floor) return damage;
    return (std::min)(damage,(std::max)(0,int(victim.Strength)-pending.floor));
}
static bool Hit(TechnoClass& victim,const WarheadTypeClass* wh,int& damage,int raw,TechnoClass*& source,
                HouseClass* owner,bool forced,bool noCrew,ShieldHit& pending,const Directional::Shot* projectile) noexcept
{
    if (!victim.IsActive || victim.IsInLimbo || victim.Strength<=0) return true;
    const auto* api=Policy();
    if (!api) return true;
    const auto* w=wh ? Source(*api,wh->Name(),true) : nullptr;
    try {
        if (!echo && w && w->lift.duration>0 && raw>=0) Lift(victim,wh,w->lift,raw,source,owner);
        if (!victim.Observations && (echo || !(w && w->attach.count))) return true;
        Refresh(victim,*api);
        auto* hit=forced ? YR::Common::Combat::Engine::DestroyAttempt::Match(damage) : nullptr;
        if (victim.Observations && victim.Observations->invulnerable && damage>0) {
            if (hit) hit->block=hit->Immune;
            damage=0;
        }
        // A unified discard/remove may detonate an expiry weapon immediately.
        const auto removeLayer=[&](const char* name,bool consumed) {
            const YR::Common::Combat::Engine::EffectRecipient receiver(&victim);
            const YR::Common::Combat::Engine::HitSource sender(source);
            auto* const before=victim.Observations;
            PAE::Remove(victim,name,0,consumed);
            if (!receiver.LiveRecipient(&victim) || before!=victim.Observations || Policy()!=api) return false;
            sender.Refresh(source,victim);
            return true;
        };
        if (!echo && w && w->detach.ids) {
            for (uint32_t i=0;i<w->detach.count;++i)
                if (const auto* r=RuleAt(*api,w->detach.ids[i])) {
                    if (UnifiedEffect(r->name)) {
                        if (!removeLayer(r->name,false)) return false;
                    }
                    else Remove(victim,r->name);
                }
            Refresh(victim,*api);
        }
        auto& b=Ensure(victim);
        int floor=0;
        unsigned lockId=0;
        bool locked=false;
        Book::Slot* trigger=nullptr;
        const Def* lock=nullptr;
        const char* spent=nullptr;
        VisualStarts starts;
        std::vector<const Def*> groups;
        // One entry per active type, also used by the post-hit discard pass.
        for (const auto& [id,priority,slot]:b.active) {
            slot->refreshed=false;
            const auto* r=RuleAt(*api,id);
            if (!r || damage<=0) continue;
            if (!echo && r->shared_damage) groups.push_back(r);
            auto& state=slot->state;
            if (r->evasion && (!w || !w->bypass_evasion) && state.remaining && Frame>=state.evadeAt) {
                Shield::Sample shield{};
                if (!forced && wh && Shield::enabled && (pending.book || Shield::Read(victim,shield))) {
                    pending.add(b,{id,state.epoch});
                } else if (TryEvade(victim,b,*slot,*r,starts,hit,id)) {
                    // A successful roll ends further rolls. Retire the
                    // owning layers after iteration, never inside b.active.
                    if (slot->managed && !state.remaining) spent=slot->state.name;
                    damage=0;
                    continue;
                }
            }
            if (!r->lock_health) continue;
            const bool active=Frame<state.lockedUntil;
            if (!active && (locked || Frame<state.unlockAt)) continue;
            const int candidate=HealthFloor(*r,victim);
            if ((active && !locked) || candidate>floor) {
                locked=active;
                floor=candidate;
                trigger=slot;
                lock=r;
                lockId=id;
            }
        }
        if (spent && !removeLayer(spent,true)) return false;
        // Animation startup can run an explosion. Never start it while
        // iterating active slots, or retain a retired effect book afterwards.
        if (starts.first.id && (!starts.Flush(victim,&source) || victim.Observations!=&b || Policy()!=api))
            return false;
        if (trigger && damage>0) {
            // The old split pool uses raw units. Estimate Verses once, before
            // sharing, without replaying a hit or consuming shield points.
            const double scale=!forced && wh && victim.TClass ? wh->Versus(victim.TClass->Armor) : 1.;
            const int room=int(victim.Strength)-floor;
            const bool crossing=room<0 || (scale>0. && damage*scale>=double(room)+1.);
            if (locked || crossing) {
                pending.floor=floor;
                if (!locked) {
                    auto& state=trigger->state;
                    state.lockedUntil=int64_t(Frame)+lock->lock_duration;
                    b.maintainUntil=(std::max)(b.maintainUntil,state.lockedUntil);
                    state.unlockAt=state.lockedUntil+lock->lock_cooldown;
                }
                if (room<0) YR::Common::Combat::Engine::SetHealth(victim,floor);
                if (crossing) damage=room<=0 ? 0 : int(room/scale);
                if (hit && room<=0) {
                    hit->block=hit->Floor;
                    hit->rule=lockId;
                }
            }
        }
        if (echo) { Refresh(victim,*api); return true; }
        if (w) AttachList(victim,*api,w->attach,0,w->duration,w->adjust,owner ? owner : source ? source->House : nullptr);
        // No newly granted effect can dodge or be discarded by this hit.
        if (damage>0) for (const auto& [id,priority,slot]:b.active) {
            if (slot->refreshed) continue;
            const auto* r=RuleAt(*api,id);
            if (!r || r->discard<=0) continue;
            for (auto& l:slot->leases)
                if (l.source!=-1 && Active(l) && ++l.hits>=r->discard) { l.layers=0; b.dirty=true; }
        }
        Refresh(victim,*api);
        if (damage>0 && !groups.empty()) return EchoDamage(victim,groups,damage,wh,source,owner,forced,noCrew,projectile);
    } catch (...) { Clear(victim); }
    return true;
}

void ResetRateDown(TechnoClass& unit) noexcept {
    if (unit.Observations) unit.Observations->rateDownElapsed=0;
}
// Only structural invariants of PAE::Insert/Schedule. Zero denotes an
// absent source. A positive ID may still await restore or already be dead.
static bool ValidAttached(const Book::Attached& item) noexcept
{
    return item.serial && item.id[0] && !item.id[63] && item.invoker>=0 && item.origin>=0 &&
        item.start>=0 && item.end>=0 && (item.duration || (item.renewal>0 && !item.remaining)) &&
        (item.duration<0 ? !item.end : item.end-item.start==item.duration) &&
        item.applied<=1 && item.shots>=0 && item.hits>=0 && item.viewIndex<=1048576 &&
        item.animation>=0 && unsigned(item.resetAnimation)<=1 && item.vampireReady>=0 &&
        item.lastDiscardSequence>=-1 && item.lastDiscardSequence<=41 && unsigned(item.cumulativeVisual)<=1 &&
        item.sourceHouseId>=0 && item.sourceKind<=9 && !item.claim &&
        item.reflectReady>=0 && item.armorReady>=0 &&
        item.initialDelay>=0 && item.currentDelay>=0 && item.initialized<=1 &&
        item.refresh<=1 && item.discard<=1 && (!item.sourceSlot || item.sourceHouseId>0) &&
        item.boarding<=1 && (!item.boarding || (item.channel==PAE::Passenger && !item.renewal)) &&
        (!item.masked || (item.boarding && item.masked<=2 && !item.applied));
}

static constexpr uint32_t HasBoarding=0x80000000u;
static constexpr uint32_t HasMountSearch=0x40000000u;
static constexpr uint32_t MaxSlotEntries=1048576u;
static uint32_t BookTag(const Book* b,uint32_t count)
{
    return count | (b && b->spin ? 65536u : 0u) | (b && b->flare.left!=-2 ? 131072u : 0u)
        | (b && !b->extraReady.empty() ? 262144u : 0u) | (b && b->charge.phase ? 524288u : 0u)
        | (b && !b->contributors.empty() ? 1048576u : 0u) | (b && b->manualTarget ? 2097152u : 0u)
        | (b && !b->bursts.empty() ? 4194304u : 0u) | (b && b->ph ? 8388608u : 0u)
        | (b && b->control ? 16777216u : 0u) | (b && b->rateDownElapsed ? 33554432u : 0u);
}
HRESULT Save(const TechnoClass& unit,IStream* stream)
{
    const auto* b=unit.Observations;
    const uint32_t count=b ? uint32_t(b->slots.size()) : 0;
    const auto put=[&](const auto& value) {
        ULONG n=0;
        return SUCCEEDED(stream->Write(&value,sizeof(value),&n)) && n==sizeof(value);
    };
    const uint32_t attachedVersion=4;
    if (!put(attachedVersion)) return STG_E_WRITEFAULT;
    const uint32_t tag=BookTag(b,count);
    if (count>65535 || !put(tag)) return STG_E_WRITEFAULT;
    if (!tag) return S_OK;
    if ((tag&33554432u) && !put(b->rateDownElapsed)) return STG_E_WRITEFAULT;
    if (tag&16777216u) {
        const auto& c=*b->control;
        if (!put(c.original) || !put(c.assigned) || !put(c.target) || !put(c.order)) return STG_E_WRITEFAULT;
    }
    if (tag&8388608u) {
        const auto& p=*b->ph;
        const uint32_t layers=uint32_t(p.effects.size()),levels=uint32_t(p.low.size());
        if (p.seeded<0 || layers>1048576 || levels>65535 || !put(layers) || !put(levels) ||
            !put(p.seeded) || !put(uint8_t(p.converted)))
            return STG_E_WRITEFAULT;
        if (!p.shp.Valid() || !put(p.shp)) return STG_E_WRITEFAULT;
        if (!::YRpp::SaveRecords(p.effects,1048576,[&](const auto& item) {
            return ValidAttached(item) && put(item);
        })) return STG_E_WRITEFAULT;
        for (auto status:p.low) if (!put(status)) return STG_E_WRITEFAULT;
    }
    if (tag&4194304u) {
        const auto n=uint32_t(b->bursts.size());
        if (n>1048576u || !put(n)) return STG_E_WRITEFAULT;
        for (const auto& [due,round]:b->bursts) if (!put(due) || !put(round)) return STG_E_WRITEFAULT;
    }
    if ((tag&524288u) && !put(b->charge)) return STG_E_WRITEFAULT;
    if ((tag&2097152u) && !put(b->manualTarget)) return STG_E_WRITEFAULT;
    if (tag&1048576u) {
        auto n=uint32_t(b->contributors.size());
        if (n>1048576u || !put(n)) return STG_E_WRITEFAULT;
        for (const auto& [id,hit]:b->contributors) if (!put(id) || !put(hit)) return STG_E_WRITEFAULT;
    }
    if ((tag&65536u) && !put(*b->spin)) return STG_E_WRITEFAULT;
    if ((tag&131072u) && !put(b->flare)) return STG_E_WRITEFAULT;
    if (tag&262144u) {
        const uint32_t n=uint32_t(b->extraReady.size());
        if (n>65535 || !put(n)) return STG_E_WRITEFAULT;
        if (!::YRpp::SaveRecords(b->extraReady,65535,[&](const auto& entry) {
            return put(entry.first) && put(entry.second);
        })) return STG_E_WRITEFAULT;
    }
    const uint32_t seeded=b->seeded;
    if (!put(seeded) || !put(b->sequence) || !put(b->innateBorn)) return STG_E_WRITEFAULT;
    // Match Load's per-book budget in the existing write pass. Boarding
    // sources share it with leases and clocks beyond the inline first clock.
    uint64_t total=0;
    for (const auto& [name,s]:b->slots) {
        total+=s.leases.size()+s.clocks.size()+(s.boarding ? s.boarding->size() : 0);
        if (total>MaxSlotEntries || (!s.managed && s.leases.size()>65535u)) return STG_E_WRITEFAULT;
        auto rec=s.state;
        rec.count=uint32_t(s.leases.size());
        rec.reserved2=uint32_t(s.clocks.size());
        if (s.boarding) rec.reserved2|=HasBoarding;
        if (!s.automatic.empty()) {
            if (s.automatic.size()!=s.clocks.size()+1 || !rec.mount.serial) return STG_E_WRITEFAULT;
            rec.reserved2|=HasMountSearch;
        }
        if (!put(rec) || !put(s.innate)) return STG_E_WRITEFAULT;
        for (auto due:s.clocks) if (!put(due)) return STG_E_WRITEFAULT;
        // One cache per clock. Only stable native IDs belong in a save.
        for (const auto& state:s.automatic) {
            total+=state.candidates.size();
            if (total>MaxSlotEntries || !put(state.scanAt) || !put(state.shooterHouse) ||
                !put(state.previous) || !put(state.target.id) || !put(state.target.savedOwner()) ||
                !put(uint32_t(state.candidates.size()))) return STG_E_WRITEFAULT;
            for (const auto& c:state.candidates)
                if (!put(c.id) || !put(c.savedOwner()) || !put(c.score)) return STG_E_WRITEFAULT;
        }
        if (s.boarding) {
            const auto n=uint32_t(s.boarding->size());
            if (!n || !put(n)) return STG_E_WRITEFAULT;
            for (auto source:*s.boarding) if (!put(source)) return STG_E_WRITEFAULT;
        }
        for (const auto& l:s.leases) if (!put(l)) return STG_E_WRITEFAULT;
    }
    return S_OK;
}
HRESULT Load(TechnoClass& unit,IStream* stream)
{
    const auto get=[&](auto& value) {
        ULONG n=0;
        return SUCCEEDED(stream->Read(&value,sizeof(value),&n)) && n==sizeof(value);
    };
    uint32_t attachedVersion=0;
    if (!get(attachedVersion) || attachedVersion!=4) return STG_E_INVALIDHEADER;
    uint32_t tag=0,seeded=0;
    if (unit.Observations || !get(tag) || tag>=67108864u) return STG_E_INVALIDHEADER;
    if (!tag) return S_OK;
    const uint32_t count=tag&65535u;
    try {
        auto b=std::make_unique<Book>();
        if ((tag&33554432u) && (!get(b->rateDownElapsed) || !b->rateDownElapsed ||
            b->rateDownElapsed< -1)) return STG_E_INVALIDHEADER;
        if (tag&16777216u) {
            b->control=std::make_unique<Book::Control>();
            auto& c=*b->control;
            if (!count || !get(c.original) || !get(c.assigned) || !get(c.target) || !get(c.order) ||
                c.original<0 || c.assigned< -2 || c.target< -1) return STG_E_INVALIDHEADER;
        }
        if (tag&8388608u) {
            if (!::YRpp::ExtensionSlot(b->ph).Restore([&](Book::Phobos& p) {
                uint32_t layers,levels;
                uint8_t converted;
                if (!get(layers) || !get(levels) || !get(p.seeded) || p.seeded<0 || levels>65535 ||
                    !get(converted) || converted>1) return false;
                if (!get(p.shp) || !p.shp.Valid()) return false;
                p.converted=converted!=0;
                p.passenger=Book::Phobos::PassengerCheck::Vacant;
                if (!::YRpp::LoadRecords(p.effects,layers,1048576,[&](auto& rows) {
                    Book::Attached item{};
                    if (!get(item) || !ValidAttached(item) || !LayerOrder::AcceptSerial(item.serial)) return false;
                    p.boarding|=item.boarding!=0;
                    rows.push_back(item);
                    return true;
                })) return false;
                p.low.resize(levels);
                for (auto& status:p.low) if (!get(status) || status>3) return false;
                return true;
            })) return STG_E_INVALIDHEADER;
        }
        if (tag&4194304u) {
            uint32_t n;
            if (!get(n) || !n || n>1048576u) return STG_E_INVALIDHEADER;
            for (uint32_t i=0;i<n;++i) {
                int64_t due;
                Book::Round r{};
                if (!get(due) || due<0 || !get(r) || r.effect[63] || r.gun<0 ||
                    unsigned(r.slot)>=TechnoTypeClass::MAX_WEAPONS || r.cell< -1 || r.cell>=MAP_CELL_W*MAP_CELL_H ||
                    unsigned(r.mode)>3 || unsigned(r.body)>1 || r.layer>1048576 || (!*r.effect && (r.layer || r.serial)) ||
                    (*r.effect && !r.serial) || r.shooterHouse< -1 || r.targetHouse< -1 ||
                    (r.cell>=0 && r.targetHouse!=-1) ||
                    r.delay<=0 || r.next<1 || r.next>=r.total)
                    return STG_E_INVALIDHEADER;
                b->bursts.emplace(due,r);
                if (*r.effect) ++b->pendingMounts[r.serial];
            }
        }
        if ((tag&524288u) && (!get(b->charge) || b->charge.phase<1 || b->charge.phase>4 ||
            b->charge.duration<=0 || b->charge.model< -64 || b->charge.model>64)) return STG_E_INVALIDHEADER;
        if ((tag&2097152u) && (!get(b->manualTarget) || b->manualTarget<=0)) return STG_E_INVALIDHEADER;
        if (tag&1048576u) {
            uint32_t n;
            if (!get(n) || !n || n>1048576u) return STG_E_INVALIDHEADER;
            for (uint32_t i=0;i<n;++i) {
                Book::HitBy hit{};
                int32_t id;
                if (!get(id) || !get(hit) || id<=0 || id==unit.ID || hit.owner<=0 ||
                    !b->contributors.emplace(id,hit).second) return STG_E_INVALIDHEADER;
            }
        }
        if (tag&65536u) {
            b->spin=std::make_unique<Book::Spin>();
            auto& s=*b->spin;
            if (!get(s) || !s.warhead[0] || s.warhead[63] || unsigned(s.body)>65535u ||
                unsigned(s.turret)>65535u || s.jet< -1 || s.jet>65535 || s.phase>65535u || s.damage<0 ||
                s.base>INT_MAX-65536 || s.from>INT_MAX-65536 || s.attacker<0) return STG_E_INVALIDHEADER;
        }
        if ((tag&131072u) && (!get(b->flare) || b->flare.left< -1 || b->flare.reserved || b->flare.ready<0))
            return STG_E_INVALIDHEADER;
        if (tag&262144u) {
            uint32_t n=0;
            if (!get(n) || !n || !::YRpp::LoadRecords(b->extraReady,n,65535,[&](auto& clocks) {
                int32_t index;
                int64_t next;
                return get(index) && index>=0 && get(next) && next>=0 && clocks.emplace(index,next).second;
            })) return STG_E_INVALIDHEADER;
        }
        if (!get(seeded) || seeded>2 || !get(b->sequence) || !get(b->innateBorn) || b->innateBorn< -1)
            return STG_E_INVALIDHEADER;
        if (b->control && b->control->order>b->sequence) return STG_E_INVALIDHEADER;
        b->seeded=uint8_t(seeded);
        uint64_t total=0;
        for (uint32_t i=0;i<count;++i) {
            Book::Record rec{};
            if (!get(rec) || !rec.name[0] || rec.name[63] || rec.count>MaxSlotEntries ||
                rec.remaining< -1 || rec.mount.time<0 || rec.mount.serial>b->sequence || rec.updated<0 || rec.updated>int64_t(INT_MAX)+1 || rec.reserved || rec.pulse ||
                rec.indicator<0 || unsigned(rec.cooling)>1 || (total+=(rec.reserved2&~(HasBoarding|HasMountSearch)))>MaxSlotEntries ||
                (total+=rec.count)>MaxSlotEntries || b->slots.contains(rec.name))
                return STG_E_INVALIDHEADER;
            const bool boarding=(rec.reserved2&HasBoarding)!=0;
            const bool searching=(rec.reserved2&HasMountSearch)!=0;
            rec.reserved2&=~(HasBoarding|HasMountSearch);
            auto& slot=b->slots[rec.name];
            if (!get(slot.innate) || slot.innate>7) return STG_E_INVALIDHEADER;
            slot.state=rec;
            slot.state.count=0;
            slot.state.reserved2=0;
            slot.clocks.resize(rec.reserved2);
            for (auto& due:slot.clocks) if (!get(due) || due.time<0 || !due.serial || due.serial>b->sequence) return STG_E_INVALIDHEADER;
            if (searching) {
                if (!rec.mount.serial) return STG_E_INVALIDHEADER;
                slot.automatic.resize(slot.clocks.size()+1);
                for (auto& state:slot.automatic) {
                    uint32_t n=0;
                    auto& target=state.target;
                    if (!get(state.scanAt) || state.scanAt<0 || state.scanAt>int64_t(INT_MAX)*2 ||
                        !get(state.shooterHouse) || state.shooterHouse< -1 || !get(state.previous) ||
                        state.previous>INT_MAX || !get(target.id) || target.id< -MAP_CELL_W*MAP_CELL_H ||
                        !get(target.owner) || target.owner< -1 || (target.id<=0 && target.owner!=-1) ||
                        !get(n) || (total+=n)>MaxSlotEntries || (n && target.id)) return STG_E_INVALIDHEADER;
                    state.candidates.resize(n);
                    int32_t prior=0;
                    for (auto& c:state.candidates) {
                        if (!get(c.id) || c.id<=prior || !get(c.owner) || c.owner< -1 ||
                            !get(c.score) || c.score<1) return STG_E_INVALIDHEADER;
                        prior=c.id;
                    }
                }
            }
            if (boarding) {
                uint32_t n=0;
                if (!b->ph || !get(n) || !n || (total+=n)>MaxSlotEntries) return STG_E_INVALIDHEADER;
                // Native scenario loads bind rules only in Post_Load_Game.
                // Grant resolves the canonical shared name before consulting
                // membership. In-session restores can validate it now.
                if (RulesActive()) {
                    const auto* api=Policy();
                    const int id=api ? api->index(rec.name) : -1;
                    const auto* rule=id>=0 ? RuleAt(*api,unsigned(id)) : nullptr;
                    if (!rule || std::strcmp(rule->name,rec.name) || !UnifiedEffect(rec.name))
                        return STG_E_INVALIDHEADER;
                }
                slot.boarding=std::make_unique<std::vector<int32_t>>();
                slot.boarding->reserve(n);
                int32_t prior=-3;
                for (uint32_t j=0;j<n;++j) {
                    int32_t source;
                    if (!get(source) || (source!=-2 && source<=0) || source<=prior) return STG_E_INVALIDHEADER;
                    slot.boarding->push_back(source);
                    prior=source;
                }
            }
            bool native=false;
            for (uint32_t j=0;j<rec.count;++j) {
                Book::Lease l{};
                if (!get(l) || l.source< -2 || unsigned(l.layers)>1048576 || l.hits<0 || l.order>b->sequence ||
                    !LayerOrder::AcceptWeaponLease(l.weaponLease) || l.ownerOrder>b->sequence || !l.insertion || l.insertion>l.order || l.next< -1 || l.nextPulse<0 ||
                    (l.clockCount && (l.clockFirst>rec.reserved2 || l.clockCount>1+rec.reserved2-l.clockFirst)) ||
                    l.expiry<0 || l.expiry>INT64_MAX-INT_MAX || l.beneficiary< -1) return STG_E_INVALIDHEADER;
                if (l.source==-1) {
                    if (native || l.layers>1 || (l.layers && (!(slot.innate&Book::Slot::Bound) ||
                        (slot.innate&Book::Slot::Detached)))) return STG_E_INVALIDHEADER;
                    native=true;
                }
                if (l.layer) {
                    if (l.source || l.layers>1 || !b->ph || (j && !slot.managed)) return STG_E_INVALIDHEADER;
                    if (!j) {
                        slot.managed=true;
                        b->ph->views.push_back(&slot);
                    }
                } else if (slot.managed || boarding || rec.count>65535) return STG_E_INVALIDHEADER;
                slot.leases.push_back(l);
            }
            if (!native && slot.innate) return STG_E_INVALIDHEADER;
        }
        // Validate the bidirectional link before publishing any reverse
        // references. The loader owns only this one recipient at this point.
        if (b->ph) {
            for (const auto& item:b->ph->effects) if (item.viewIndex || item.boarding) {
                auto it=b->slots.find(item.id);
                if (it==b->slots.end() || ++it->second.written!=item.viewIndex ||
                    item.viewIndex>it->second.leases.size() ||
                    it->second.leases[item.viewIndex-1].layer!=item.serial) return STG_E_INVALIDHEADER;
                if (item.boarding) {
                    const auto& ids=it->second.boarding;
                    if (!ids || !std::binary_search(ids->begin(),ids->end(),item.invoker ? item.invoker : -2))
                        return STG_E_INVALIDHEADER;
                }
            }
            for (const auto* s:b->ph->views) if (s->written!=s->leases.size()) return STG_E_INVALIDHEADER;
        }
        try {
            for (const auto& item:b->contributors) hitTargets[item.first].insert(b.get());
            // The concrete loader registers the object after this call.
            // Only stable IDs are indexed here, never the foreign address.
            for (auto& item:b->slots) IndexHolder(item.second,unit.ID);
        } catch (...) { UnlinkHits(*b); UnlinkHolders(*b); throw; }
        unit.Observations=b.release();
        return S_OK;
    } catch (...) { return E_OUTOFMEMORY; }
}
static void CRC(const Book& b,CRCEngine& crc)
{
    // Spin-up can leave a lazily allocated, empty book. The stream omits
    // empty books, so they must contribute the same CRC as a null pointer.
    if (!BookTag(&b,uint32_t(b.slots.size()))) return;
    if (b.spin) crc(b.spin.get(),sizeof(*b.spin));
    if (b.charge.phase) crc(&b.charge,sizeof(b.charge));
    if (b.ph) {
        crc(b.ph->seeded);
        crc(int(b.ph->converted));
        crc(&b.ph->shp,sizeof(b.ph->shp));
        for (const auto& item:b.ph->effects) crc(&item,sizeof(item));
        for (auto status:b.ph->low) crc(int(status));
    }
    crc(b.manualTarget);
    if (b.rateDownElapsed) crc(b.rateDownElapsed);
    if (b.control) {
        crc(b.control->original); crc(b.control->assigned); crc(b.control->target);
        crc(&b.control->order,sizeof(b.control->order));
    }
    for (const auto& [due,r]:b.bursts) { crc(&due,sizeof(due)); crc(&r,sizeof(r)); }
    for (const auto& [id,hit]:b.contributors) { crc(id); crc(&hit,sizeof(hit)); }
    if (b.flare.left!=-2) crc(&b.flare,sizeof(b.flare));
    for (const auto& [index,next]:b.extraReady) { crc(index); crc(&next,sizeof(next)); }
    crc(int(b.seeded));
    crc(b.innateBorn);
    crc(&b.sequence,sizeof(b.sequence));
    for (const auto& [name,slot]:b.slots) {
        crc(&slot.state,sizeof(slot.state));
        crc(int(slot.innate));
        crc(int(slot.clocks.size()));
        for (const auto& due:slot.clocks) crc(&due,sizeof(due));
        if (!slot.automatic.empty()) {
            crc(int(slot.automatic.size()));
            for (const auto& state:slot.automatic) {
                crc(&state.scanAt,sizeof(state.scanAt));
                crc(state.shooterHouse);
                crc(int(state.previous));
                crc(state.target.id);
                crc(state.target.savedOwner());
                crc(int(state.candidates.size()));
                for (const auto& c:state.candidates) {
                    crc(c.id); crc(c.savedOwner()); crc(c.score);
                }
            }
        }
        if (slot.boarding) {
            crc(int(slot.boarding->size()));
            for (int source:*slot.boarding) crc(source);
        }
        for (const auto& l:slot.leases) crc(&l,sizeof(l));
    }
}
}
#include "ordered_layers.inc"
#include "effect_commands.inc"
bool UnifiedEffect(const char* name) noexcept {
    if (!name || !*name) return false;
    const auto* a=Obs::PAE::Api();
    const auto* r=a ? Obs::PAE::Definition(*a,name) : nullptr;
    return r && Obs::PAE::Unified(*r);
}
bool CanGrantEffect(const char* id,int duration) noexcept {
    const auto* a=Obs::PAE::Api();
    const auto* r=a ? Obs::PAE::Definition(*a,id) : nullptr;
    return r && r->limit && (r->duration || duration);
}
bool ApplyPhobosEffect(TechnoClass& unit,const char* name,int duration,TechnoClass* source,uint32_t channel) noexcept
{
    return Obs::PAE::Apply(unit,name,duration,source,channel);
}
bool RemovePhobosEffect(TechnoClass& unit,const char* name,uint32_t channel) noexcept
{
    return Obs::PAE::Remove(unit,name,channel);
}
bool RetireCounterEffect(TechnoClass& unit,const char* name,uint32_t channel) noexcept
{
    // A timed tier may already have expired by the time its counter drops.
    return channel && Obs::PAE::Remove(unit,name,channel,false,true);
}
bool HasPhobosEffect(const TechnoClass& unit,const char* name) noexcept
{
    return Obs::PAE::Has(unit,name);
}
void PhobosTint(const TechnoClass& unit,unsigned view,unsigned short& color,int& delta) noexcept {
    const auto* p=Obs::PAE::Find(unit);
    if (!p || p->inputs.rules!=Obs::PAE::rulesEpoch || unit.DestructionSettled || view>=4) return;
    const auto& shade=p->factors.shades[view];
    color|=shade.color;
    delta=int(std::clamp<int64_t>(int64_t(delta)+shade.delta,-4000,4000));
}
double PhobosSHPBoundsScale(const TechnoClass& unit) noexcept { return Obs::PAE::SHPBoundsScale(unit); }
double PhobosSHPScale(const TechnoClass& unit) noexcept { return Obs::PAE::SHPScale(unit); }
bool PhobosSHPAnimating(const TechnoClass& unit) noexcept { return Obs::PAE::SHPAnimating(unit); }
double PhobosFirepower(const TechnoClass& unit) noexcept {
    // Legacy weapon getters take non-const objects. This is the same read-only
    // fold used for duration scaling; no armor timer or randomness is consumed.
    const double value=Obs::PAE::Firepower(const_cast<TechnoClass&>(unit));
    return std::isfinite(value) && value>=0. ? value : 1.;
}
double PhobosCritChance(const TechnoClass& unit,const char* warhead,double base) noexcept {
    return Obs::PAE::CritChance(unit,warhead,base);
}
bool PhobosUnkillable(const TechnoClass& unit) noexcept {
    return Obs::PAE::Stats(unit).unkillable;
}
double PhobosSpeed(const TechnoClass& unit) noexcept { return Obs::PAE::Stats(unit).speed; }
double PhobosROF(const TechnoClass& unit) noexcept { return Obs::PAE::Stats(unit).rof; }
const VoxelDataStruct* ChargeModel(const TechnoClass& u) noexcept
{
    if (!u.Observations || !u.Observations->charge.model || !u.TClass || u.Observations->charge.type!=u.TClass->Fetch_ID())
        return nullptr;
    const auto* api=Obs::Policy();
    auto* id=api && api->charge_model ? api->charge_model(u.TClass->Name(),u.Observations->charge.model) : nullptr;
    if (!id || !*id) return nullptr;
    const auto found=Obs::stages.find(id);
    if (found!=Obs::stages.end()) return found->second.get();
    try {
        // Only the first visible frame for a distinct model resolves files;
        // even failures are cached. No asset affects the preparation clock.
        auto& saved=Obs::stages[id];
        if (std::strlen(id)>120 || std::strpbrk(id,"/\\:.*?\"<>|")) return nullptr;
        const auto name=std::string(id);
        const auto vox=name+".VXL",hva=name+".HVA";
        CCFileClass model(vox.c_str()),motion(hva.c_str());
        if (!model.Is_Available() || !motion.Is_Available()) return nullptr;
        auto pair=std::make_unique<VoxelDataStruct>();
        pair->VoxLib=new VoxelLibrary(model);
        if (pair->VoxLib->Load_Failed() || !pair->VoxLib->Get_Layer_Count()) return nullptr;
        pair->MotLib=new MotionLibrary(motion);
        if (pair->MotLib->Load_Failed() || pair->MotLib->Get_Frame_Count()<1 ||
            unsigned(pair->MotLib->Get_Layer_Count())!=pair->VoxLib->Get_Layer_Count()) return nullptr;
        pair->MotLib->Scale(pair->VoxLib->Get_Layer_Info(0,0).Scale);
        saved=std::move(pair);
        return saved.get();
    } catch (...) { return nullptr; }
}
void ConvertedObservations(TechnoClass& u,const TechnoTypeClass& previous) noexcept
{
    // Conversion can be nested in a grant. Arm the existing update without
    // dispatching another grant or a control change inside CommitLinks.
    if (!u.TClass) return;
    try {
        const auto* catalog=Obs::PAE::Api();
        const auto* b=catalog ? Obs::PAE::Bound(*catalog,u.TClass->Name(),YR_AE_UNIT) : nullptr;
        if (catalog && !Obs::PAE::Find(u) && ((b && b->add.count) || Obs::PAE::Levels(u)))
            Obs::PAE::Need(u);
        if (auto* p=Obs::PAE::Find(u)) p->converted=true;
        const auto* api=Obs::Policy();
        if (!api && !catalog) return;
        auto* book=u.Observations;
        if (api && book && book->seeded) {
            // A type switch changes membership only. The next seed reuses
            // the unit's original birth, detached bit, deadlines and training.
            for (auto& [name,slot]:book->slots) if (slot.innate&Obs::Book::Slot::Bound) {
                slot.innate&=~Obs::Book::Slot::Bound;
                for (auto& l:slot.leases) if (l.source==-1) { l.layers=0; break; }
            }
            book->seeded=0;
            book->dirty=true;
        }
        const auto* next=api ? Obs::Source(*api,u.TClass->Name(),false) : nullptr;
        const bool passengers=api && api->has_passengers && api->has_passengers();
        // A P grant rejected by the previous carrier's type may now be
        // eligible without any passenger changing type or leaving.
        if ((next && next->attach.count) ||
            (u.Cargo.How_Many() && ((catalog && book) || (passengers && (book || (next && next->cabin.count)))))) {
            Obs::PAE::Need(u);
            Obs::Ensure(u).seeded=2;
        }
        if (auto* host=u.Transporter; host && host->Cargo.How_Many()) {
            const auto* old=catalog ? Obs::PAE::Bound(*catalog,previous.Name(),YR_AE_UNIT) : nullptr;
            const auto* prior=passengers ? Obs::Source(*api,previous.Name(),false) : nullptr;
            if ((b && b->passenger.count) || (old && old->passenger.count) ||
                (next && next->passenger.count) || (prior && prior->passenger.count)) {
                Obs::PAE::Need(*host);
                Obs::Ensure(*host).seeded=2;
            }
        }
    } catch (...) {}
}
bool PauseForObservation(TechnoClass& u)
{
    // Native death callbacks can still borrow the book. At the first
    // crash AI step they have unwound. Retire both projections together,
    // before a delayed wreck can publish another effect or be saved again.
    if (u.IsCrashing && u.DestructionSettled) {
        Obs::Clear(u);
        return false;
    }
    if (!u.IsActive || u.IsInLimbo || u.Strength<=0 || u.IsCrashing || u.IsSinking) return false;
    if (u.Observations && u.Observations->seeded==2) {
        u.Observations->seeded=0;
        if (u.Cargo.How_Many()) Obs::PAE::Passengers(u,false);
        const YR::Common::Combat::Engine::EffectRecipient recipient(u.Tag ? &u : nullptr);
        Obs::PAE::Seed(u);
        if (!recipient.LiveRecipient(&u)) return true;
        Obs::Seed(u);
    }
    bool lifted=false;
    if (u.Observations && u.Observations->spin) {
        const YR::Common::Combat::Engine::EffectRecipient actor(&u);
        lifted=Obs::SpinTick(u,*u.Observations);
        if (!actor.LiveRecipient(&u)) return true;
    }
    auto* effects=Obs::PAE::Find(u);
    const bool shared=effects && !effects->views.empty();
    // Commit pending power/discard changes before a shared training pulse.
    // Legacy-only units keep their existing ownership and tick ordering.
    if (!shared) Obs::Tick(u,true);
    const bool deferOwner=shared || (u.Observations && u.Observations->frozen);
    if (!deferOwner && !Obs::ControlOwner(u)) return true;
    // Expiry weapons can synchronously kill an untagged recipient too.
    if (Obs::PAE::Find(u)) {
        const YR::Common::Combat::Engine::EffectRecipient actor(&u);
        Obs::PAE::Update(u);
        if (!actor.LiveRecipient(&u)) return true;
    }
    if (shared) Obs::Tick(u,true);
    // Integration/Hooks::MaintainFrozenTechno. Concrete AI will return
    // before Techno_AI, so dispatch its native maintenance exactly once.
    const bool frozen=Obs::Frozen(u);
    if (frozen) {
        const auto* type=u.Techno_Type_Class();
        if (const auto work=Counters::UnitUpdates(*type,u.CounterData)) {
            const YR::Common::Combat::Engine::EffectRecipient actor(&u);
            // DispatchUnit flushes pending jobs before recovery. A grant
            // can remove this object, change its type or alter its leases.
            if (Counters::DispatchUnit(u,*type,work)<0 || !actor.LiveRecipient(&u)) return true;
            Obs::Tick(u,true);
        }
    }
    if (deferOwner && !Obs::ControlOwner(u)) return true;
    if (u.Observations && (Frame<u.Observations->maintainUntil || u.Observations->clockDue<=Frame)) {
        if (auto* api=Obs::Policy()) {
            Obs::MaintainLocks(u,*api);
            if (u.Observations->clockDue<=Frame &&
                !Obs::ProcessClocks(u,*api,Obs::Decisions(),true)) return true;
        }
    }
    if (Control::observedBuffPeak>=0 && u.Observations) {
        // Attached already counts shared types. Add only independent legacy
        // slots after both updates, without walking layers for telemetry.
        const auto& state=*u.Observations;
        const auto* p=state.ph.get();
        if (!state.dirty && (!p || !p->dirty)) {
            const int n=state.legacyActiveTypes+(p ? p->activeTypes : 0);
            if (n>Control::observedBuffPeak) Control::ObserveBuffs(u,n);
        }
    }
    if (u.Observations && u.Observations->charge.phase) Obs::Charging(u,YR_CHARGE_TICK);
    if (frozen) {
        if (u.Flashing.Process()) u.Mark(MARK_CHANGE);
        return true;
    }
    return lifted || !Obs::ContinueBursts(u) || !Obs::Mounts(u);
}
bool ObservationFrozen(const TechnoClass& u) noexcept { return Obs::Frozen(u); }
void SeedScenarioObservations()
{
    if (PendingSharedEffects()) return;
    // New maps place their objects before binding type rules. No prior
    // membership list exists. Visit only this initial roster once, never
    // on restore (which already owns the serialized leases and managers).
    const auto* api=Obs::Policy();
    const bool controls=Counters::Active(YR_CT_MIND);
    // A transport may have received its starting cargo before either DLL
    // bound its type rules. Reuse this one startup pass and seed occupied
    // rosters only. Later transfers use CargoClass::RosterChanged.
    const bool phobos=Obs::PAE::Api()!=nullptr;
    const bool passengers=phobos || (api && api->has_passengers && api->has_passengers());
    if (!api && !controls && !passengers) return;
    for (int i=0,n=Technos.Count();i<n;++i) {
        auto* unit=Technos[i];
        if (!unit || !unit->IsActive || unit->IsInLimbo || !unit->TClass || unit->Strength<=0) continue;
        if (controls && !unit->CaptureManager && Counters::Slots::Controller(*unit))
            unit->CaptureManager=new CaptureManagerClass(unit,1,false);
        if (api) Obs::Seed(*unit);
        // Preplaced units missed Unlimbo's Phobos binding. Seed low-HP
        // subscriptions and innate layers in this same startup pass. Defer
        // activation triggers until normal simulation can mutate the roster.
        if (phobos) Obs::PAE::Seed(*unit,false);
        if (passengers && unit->Cargo.How_Many()) ObservationPassengers(*unit);
    }
}
bool GiftMarked(TechnoClass& u) noexcept {
    // A death or gift gate can run before the recipient's normal tick.
    Obs::Tick(u);
    return u.Observations && u.Observations->giftMarked && Obs::Policy();
}
void ResetObservationWeapons() noexcept {
    // Disconnect/session reset retires only art created by AE. This indexed
    // walk is required once to release borrowed presentation ownership.
    for (int id:Obs::attachedVisuals) if (auto* anim=Obs::AttachedAnimation(id)) {
        anim->TimeToDie=true; anim->Invisible=true; anim->RemainingIterations=1;
    }
    Obs::attachedVisuals.clear();
    Obs::PAE::grantHouses.clear();
    Obs::PAE::grantHouseCount=-1;
    Obs::PAE::deaths.clear();
    ++Obs::PAE::rulesEpoch;
    Beams::Reset();
    Obs::stages.clear();
    Obs::weaponIDs.clear();
    Obs::movingAnims.clear();
    Obs::laserOptions.clear();
    Obs::animationIDs.clear();
    Obs::behavior.clear();
    Obs::distributed=Obs::arcEnabled=false;
}
void BindExtraWeapon(const char* id,int index) noexcept
{
    if (!id || !*id || unsigned(index)>=unsigned(Weapons.Count())) return;
    try { Obs::weaponIDs.try_emplace(id,index); } catch (...) {}
}
void BindObservationWeapon(const YR_SidebarConfigV2* cfg,const char* id,int index,bool indexWeapon) noexcept
{
    if (!id || !*id || unsigned(index)>=unsigned(Weapons.Count())) return;
    try {
        if (const auto* rules=Phase3Rules::Beam(index)) {
            if (rules->present&YR_BEAM_ANIM_UPDATE) Obs::movingAnims.emplace(Weapons[index],index);
            if (const auto options=Obs::LaserOptions(*rules)) Obs::laserOptions.emplace(Weapons[index],options);
        }
        if (!indexWeapon) return;
        Obs::weaponIDs.try_emplace(id,index);
        const auto* api=WeaponPolicy::Service();
        YR_WeaponBehaviorV1 data{};
        data.struct_size=sizeof(data);
        if (api && api->configure_weapon && api->configure_weapon(cfg,id,index,&data) &&
            data.struct_size>=YR_WEAPON_BEHAVIOR_V1_PREFIX) {
            // A prefix-only provider always supplied an explicit terminal RGB.
            if (data.struct_size<sizeof(data)) data.arc_inherit_end=0;
            Obs::behavior.emplace(Weapons[index],data);
            Obs::distributed|=data.coordination_group!=0;
            Obs::arcEnabled|=data.ribbons!=0;
        }
    } catch (...) {}
}
void TransferGiftObservations(TechnoClass& from,TechnoClass& to) noexcept
{
    if (&from==&to || !from.Observations) return;
    const YR::Common::Combat::Engine::Identity box(&from),gift(&to);
    Obs::GiftTransfer transfer;
    TransferLayers(from,to,&transfer);
    if (!box.Matches(&from) || !gift.Matches(&to) || !to.IsActive || to.Strength<=0 || !from.Observations) return;
    const auto* api=Obs::Policy();
    if (!api) return;
    try {
        // SharedDamage::Transfer. The box already indexes its effects by
        // name. A live native provides a single dynamic lease only when the
        // same effect was not already attached. No second activation on gift.
        for (auto& [name,slot]:from.Observations->slots) {
            if (slot.managed) continue; // TransferLayers owns shared layers
            Obs::Book::Lease *native=nullptr,*attached=nullptr;
            for (auto& l:slot.leases) {
                if (l.source==-1 && Obs::Active(l)) native=&l;
                if (!l.source && l.layers && (!l.expiry || Frame<l.expiry)) attached=&l;
            }
            if (!native && !attached) continue;
            const auto index=api->index(name.c_str());
            const auto* r=index>=0 ? Obs::RuleAt(*api,unsigned(index)) : nullptr;
            if (!r) continue;
            auto& book=Obs::Ensure(to);
            auto& dest=book.slots[name];
            if (!*dest.state.name) {
                strcpy_s(dest.state.name,r->name);
                dest.state.remaining=r->attempts;
            }
            Obs::Book::Lease* prior=nullptr;
            for (auto& l:dest.leases) if (!l.source) { prior=&l; break; }
            auto effect=attached ? *attached : *native;
            if (!attached) {
                effect.source=0;
                effect.weaponLease=LayerOrder::NextWeaponLease();
                effect.start=Frame;
                effect.hits=0;
                // SharedDamage::Transfer copies training but starts a fresh
                // dynamic pulse period, including mixed training/lock effects.
                effect.nextPulse=r->period>0 ? int64_t(Frame)+r->period : 0;
            }
            effect.insertion=effect.order=++book.sequence;
            // Clock offsets, serials and pending shots are local to the unit.
            effect.clockFirst=effect.clockCount=0;
            if (prior && prior->layers && (!prior->expiry || Frame<prior->expiry)) {
                effect.layers=int((std::min)(int64_t(r->limit),int64_t(prior->layers)+effect.layers));
                effect.expiry=Obs::MergeExpire(prior->expiry,effect.expiry);
                effect.insertion=prior->insertion;
            }
            const auto priority=effect.ownerOrder;
            if (priority) {
                effect.ownerOrder=0;
                Obs::ClaimOwner(to,*r,effect,effect.beneficiary,effect.order);
                transfer.Inherit(from,book,effect,priority);
            }
            if (prior) *prior=effect;
            else dest.leases.push_back(effect);
            if (native) {
                if (r->mount && !(slot.innate&Obs::Book::Slot::Detached)) native->weaponLease=LayerOrder::NextWeaponLease();
                slot.innate|=Obs::Book::Slot::Detached;
                native->layers=0;
                native->next=native->nextPulse=0;
            }
            if (attached) attached->layers=0;
            dest.state.lockedUntil=slot.state.lockedUntil;
            dest.state.unlockAt=slot.state.unlockAt;
            slot.state.lockedUntil=slot.state.unlockAt=0;
            book.dirty=from.Observations->dirty=true;
        }
        // Invalidate source serials before returning to an in-flight shot.
        // Otherwise its callback can enqueue another round after the move.
        Obs::Refresh(from,*api);
        auto& control=from.Observations->control;
        if (transfer.inherited && control && !control->active && !control->pending && !control->busy)
            control.reset();
        if (to.Observations) Obs::Refresh(to,*api);
    } catch (...) {}
}
bool ApplyObservation(TechnoClass& unit,const char* id,int duration) noexcept
{
    if (UnifiedEffect(id)) return Obs::PAE::Apply(unit,id,duration,nullptr,0);
    const auto* api=Obs::Policy();
    if (!api || !id || !unit.IsActive || unit.Strength<=0) return false;
    const int n=api->index(id);
    const auto* r=n>=0 ? Obs::RuleAt(*api,uint32_t(n)) : nullptr;
    if (!r) return false;
    try {
        const bool ok=Obs::Attach(unit,*r,0,duration);
        Obs::Refresh(unit,*api);
        return ok;
    } catch (...) { Obs::Clear(unit); return false; }
}
bool RemoveObservation(TechnoClass& unit,const char* id,bool missingOK) noexcept
{
    if (UnifiedEffect(id)) return Obs::PAE::Remove(unit,id,0,false,missingOK);
    const auto* api=Obs::Policy();
    if (!api || !id || !*id) return false;
    if (!Obs::Remove(unit,id)) return missingOK;
    try { Obs::Refresh(unit,*api); return true; }
    catch (...) { Obs::Clear(unit); return false; }
}
void ObservationPassengers(TechnoClass& unit) noexcept
{
    Obs::PAE::Passengers(unit,true);
}
}
