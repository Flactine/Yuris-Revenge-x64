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
        bool publishLayers=true; // derived, rebuilt on restore, never stored in a lease
        bool visualTemporal=false; // derived; updated with the recipient
        bool hasAnimation=false; // derived; only animated leases poll temporal state
        bool previewed=false; // derived cache only; the next simulation rebuild commits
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
        int64_t start{}, expiry{}, next{};
        uint64_t order{};
        int32_t source{}, layers{}, hits{}, beneficiary=-1;
        uint32_t clockFirst{},clockCount{};
        uint64_t layer{}; // nonzero only for a shared AE view
    };
    struct Clock { int64_t time{}; uint64_t serial{}; };
    struct Record {
        char name[64]{};
        int64_t evadeAt{}, lockedUntil{}, unlockAt{};
        Clock mount{};
        int64_t searchAt{};
        int32_t previousTarget{},reserved{};
        int32_t indicator{},cooling{};
        uint32_t epoch{},reserved2{};
        int32_t remaining{};
        uint32_t count{};
    };
    struct Slot {
        Record state{};
        std::vector<Lease> leases;
        // The first mount uses the inline clock. Only additive layers
        // allocate more clocks, and a duration refresh keeps those clocks.
        std::vector<Clock> clocks;
        Clock& clock(unsigned layer) { return layer ? clocks[layer-1] : state.mount; }
        int64_t& ready(unsigned layer) { return clock(layer).time; }
        bool resolve(unsigned& layer,uint64_t serial) {
            if (!serial || !active) return false;
            if (layer<=clocks.size() && clock(layer).serial==serial) return true;
            // A passenger left or an earlier lease expired. Only a queued
            // shot with a stale index needs this recipient-local fallback.
            for (unsigned i=0;i<=clocks.size();++i)
                if (clock(i).serial==serial) {layer=i; return true;}
            return false;
        }
        int active{};
        int indexed{};
        bool refreshed{},managed{};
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
    // Positive = elapsed waiting ticks. -1 = already decaying until next spin-up.
    int32_t rateDownElapsed{};
    struct HitBy { int32_t owner; uint32_t frame; };
    std::map<int32_t,HitBy> contributors;
    int32_t manualTarget=0;
    // Derived on rebuild, never persisted. Reuse the former pair's alignment gap.
    struct ActiveSlot { uint32_t id,priority; Slot* slot; };
    static_assert(sizeof(ActiveSlot)==sizeof(std::pair<uint32_t,Slot*>));
    std::vector<ActiveSlot> active;
    int legacyActiveTypes{}; // derived, excludes views projected from Attached
    int64_t due=0;
    uint64_t sequence=0;
    bool frozen=false,legacyFrozen=false,invulnerable=false,experience=false,seeded=false,translucent=false,giftMarked=false;
    bool mounts=false;
    int64_t mountDue=INT64_MAX;
    bool dirty=true;
};

namespace GameExtensions {
namespace LayerOrder {
void Forget(TechnoClass&) noexcept;
void Commit(TechnoClass&,ObservationBook::Phobos&,TechnoClass* from=nullptr) noexcept;
unsigned CurrentSlot(const TechnoClass&,uint64_t) noexcept;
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
static bool echo=false;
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
static void Disable(Book& book,Book::Slot& slot)
{
    ++slot.state.epoch;
    for (auto& l:slot.leases) l.layers=0;
    slot.state.lockedUntil=slot.state.unlockAt=0;
    book.dirty=true;
}
namespace PAE {
static bool Grant(TechnoClass&,const Def&,int,int,int,TechnoClass*,const WarheadTypeClass*,HouseClass*);
}
static bool Attach(TechnoClass& unit,const Def& r,int source,int duration,int adjust=0,HouseClass* instigator=nullptr)
{
    if (UnifiedEffect(r.name)) return source && PAE::Grant(unit,r,source,duration,adjust,nullptr,nullptr,instigator);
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
    auto adjust_time=[&](Book::Lease& l) {
        if (l.expiry) {
            l.expiry+=adjust;
            if (l.expiry<=Frame) { l.layers=0; l.expiry=0; }
        }
    };
    Book::Lease* existing=nullptr;
    bool adjusted=false;
    if (current) for (auto& l:current->leases) {
        if (adjust && l.layers && (!l.expiry || l.expiry>Frame)) { adjust_time(l); adjusted=true; }
        if (l.source==source) existing=&l;
    }
    if (adjusted) { prior->dirty=true; current->refreshed=true; return true; }
    if (!duration || (source && existing)) return false;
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
    auto& lease=existing ? *existing : slot.leases.emplace_back();
    const int64_t end=duration<0 ? 0 : int64_t(Frame)+duration;
    const bool fresh=!lease.layers || (lease.expiry && Frame>=lease.expiry);
    if (fresh) lease.clockCount=0;
    if (!Active(lease)) lease.layers=1;
    else if (add && lease.layers<r.limit) ++lease.layers;
    lease.source=source;
    lease.expiry=fresh ? end : (!end || !lease.expiry ? 0 : (std::max)(end,lease.expiry));
    lease.next=lease.start=int64_t(Frame)+r.initial;
    lease.hits=0;
    lease.order=++book.sequence;
    if (r.struct_size>=offsetof(Def,translucent) && r.convert_owner && unit.Is_Foot() && unit.House) {
        if (!book.control) {
            book.control=std::make_unique<Book::Control>();
            book.control->original=unit.House->Fetch_Heap_ID();
        }
        lease.beneficiary=!r.to_neutral && instigator ? instigator->Fetch_Heap_ID() : -1;
    }
    if (adjust) adjust_time(lease);
    state.remaining=r.attempts;
    state.evadeAt=0;
    if (r.evasion && !state.remaining) Disable(book,slot);
    slot.refreshed=true;
    book.dirty=true;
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
static void Refresh(TechnoClass&,const Api&);
#include "attach_runtime.inc"

static YR_ObservationXPV1 Modifiers(TechnoClass& unit,const Api& api,const YR_GrowthInputV1& input)
{
    YR_ObservationXPV1 xp{1.,1.,0.,0.,0.,0,0};
    if (!unit.Observations) return xp;
    auto& b=*unit.Observations;
    // Only active types on this recipient contribute. The relation is per
    // event, so folding it into cached global multipliers would change XP.
    for (const auto& [id,priority,slot]:b.active) {
        const auto* r=RuleAt(api,id);
        if (!r) continue;
        const auto& x=r->xp;
        const int n=slot->active;
        xp.gain=Scale(xp.gain,Sat(std::pow(x.gain,n)));
        xp.kill=Scale(xp.kill,Sat(std::pow(x.kill,n)));
        xp.bonus=Sat(xp.bonus+x.bonus*n);
        if (x.damage_to & input.relation) xp.damage=Sat(xp.damage+x.damage*n);
        if (x.repair_to & input.relation) xp.repair=Sat(xp.repair+x.repair*n);
    }
    return xp;
}
static bool Advance(TechnoClass& unit,const Api& api,const YR_GrowthInputV1& input)
{
    const auto xp=Modifiers(unit,api,input);
    const double value=api.advance(&input,&xp);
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
    const double value=r.threshold_percent ? hp*r.threshold : r.threshold;
    return int((std::max)(1.,(std::min)(double(hp),value+.5)));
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
    if ((c.assigned>=0 && (current!=c.assigned || controlled)) ||
        (c.assigned==-1 && current!=c.original)) c.assigned=-2;
    if (!c.active && c.assigned<0) {
        if (!c.order) return true; // waiting for the first delayed activation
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
// Rebuild only on membership changes or a reached deadline. A lifetime scan
// is limited to this object's distinct encountered effects and their sources.
// Neither selection nor movement performs this scan for an unchanged book.
static void Refresh(TechnoClass& unit,const Api& api)
{
    if (!unit.Observations) return;
    auto& b=*unit.Observations;
    if (!b.dirty && b.due>Frame) return;
    b.due=INT64_MAX;
    b.active.clear();
    b.legacyActiveTypes=0;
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
        const auto id=api.index(name.c_str());
        if (id<0) continue;
        const auto* r=RuleAt(api,uint32_t(id));
        if (!r) continue;
        const bool conversion=b.control && r->struct_size>=offsetof(Def,translucent) && r->convert_owner;
        int innate=0, dynamic=0;
        bool pending=false;
        std::vector<Book::Clock> compact;
        unsigned clocks=0;
        // A single-slot innate effect suppresses all dynamic shots even
        // when a passenger (earlier in insertion order) supplied one first.
        const bool innateOnly=r->mount && r->limit==1 && slot.leases.size()>1 &&
            std::any_of(slot.leases.begin(),slot.leases.end(),[](const auto& l){return l.source==-1 && Active(l);});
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
            }
            if (!compact.empty() || relocate) {
                for (unsigned i=0;i<keep;++i) compact.push_back(slot.clock(l.clockFirst+i));
                for (unsigned i=keep;i<count;++i) compact.push_back({0,++b.sequence});
            } else if (count>keep) {
                if (clocks>slot.clocks.size()+1) slot.clocks.resize(clocks-1);
                for (unsigned i=keep;i<count;++i) slot.clock(start+i)={0,++b.sequence};
            }
            l.clockFirst=start;
            l.clockCount=count;
        };
        for (auto& l:slot.leases) {
            if (!l.layers) {l.clockCount=0; continue;}
            if (l.expiry && l.expiry<=Frame) { l.layers=0; l.clockCount=0; continue; }
            if (l.expiry) b.due=(std::min)(b.due,l.expiry);
            if (l.start>Frame) { l.clockCount=0; pendingOwner|=conversion; pending=true; b.due=(std::min)(b.due,l.start); continue; }
            if (conversion) {
                auto& c=*b.control;
                c.active=true;
                // A newer lease can expire while an earlier grant remains.
                // Choose from current leases, never the expired winner.
                if (l.order>newestOwner) {
                    newestOwner=l.order;
                    newestTarget=l.beneficiary;
                }
            }
            if (l.source==-1) {innate=1; retain(l,1);}
            else {
                const int granted=(std::min)(l.layers,(std::max)(0,r->limit-dynamic));
                dynamic+=granted;
                retain(l,innateOnly ? 0 : granted);
            }
            if (r->replacement_count) Offer(b,*r,l);
        }
        if (r->mount) {
            if (!clocks) {
                slot.state.mount={};
                slot.state.searchAt=0;
                slot.clocks.clear();
            } else {
                slot.clocks.resize(clocks-1);
                if (!compact.empty()) {
                    slot.state.mount=compact.front();
                    std::copy(compact.begin()+1,compact.end(),slot.clocks.begin());
                }
            }
        }
        if (innate && r->limit==1) dynamic=0;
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
        const auto order=plans && plans->priority ? plans->priority(r->name,id) : uint32_t(id);
        b.active.push_back({uint32_t(id),order,&slot});
        if (!slot.managed) ++b.legacyActiveTypes;
        if (r->mount) {
            b.mounts=true;
            if (r->mount->mode!=YR_MOUNT_FIRE) b.mountDue=0;
        }
        b.frozen|=r->freeze!=0;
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
    // One key per active effect, never call a provider from the comparator.
    std::sort(b.active.begin(),b.active.end(),[](const auto& a,const auto& c){
        return a.priority!=c.priority ? a.priority<c.priority : a.id<c.id;
    });
    for (const auto& [id,priority,slot]:b.active) {
        const auto* r=RuleAt(api,id);
        if (!r || (!r->grant && !(r->lock_health && r->period))) continue;
        for (auto& l:slot->leases) {
            if (!Active(l)) continue;
            if (l.next<=Frame) {
                double grant=Scale(r->grant,l.layers);
                int32_t period=r->period;
                if (r->grant>0 && plans && plans->training) {
                    double amount=grant;
                    int32_t interval=period;
                    if (plans->training(r->name,l.layers,unit.Veterancy.Experience,&amount,&interval)==1 &&
                        std::isfinite(amount) && amount>=0 && interval>=0) {
                        grant=amount;
                        if (!r->lock_health) period=interval;
                    }
                }
                l.next=period>0 ? int64_t(Frame)+period : INT64_MAX;
                if (grant>0 && unit.House && Rule && unit.TClass && unit.TClass->IsTrainable) {
                    const double cap=(std::min)(double(r->max_rank),double(Rule->VeteranCap));
                    const YR_GrowthInputV1 input{sizeof(input),uint32_t(r->percent ? YR_OBS_TRAIN_PERCENT : YR_OBS_TRAIN),
                        0,unit.TClass->Cost_Of(unit.House),unit.TClass->Name(),unit.Veterancy.Experience,
                        grant,Rule->VeteranRatio,cap};
                    Advance(unit,api,input);
                }
                if (r->lock_health && r->period && unit.Strength>0) {
                    unit.Strength=(std::max)(int(unit.Strength),HealthFloor(*r,unit));
                    slot->state.lockedUntil=int64_t(Frame)+r->lock_duration;
                    slot->state.unlockAt=slot->state.lockedUntil+r->lock_cooldown;
                }
            }
            b.due=(std::min)(b.due,l.next);
        }
    }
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
static void Tick(TechnoClass& unit) noexcept
{
    auto* b=unit.Observations;
    if (!b || (!b->dirty && b->due>Frame)) return;
    try { if (auto* api=Policy()) Refresh(unit,*api); }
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
        auto xp=Modifiers(*u,*api,input);
        xp.gain=Scale(xp.gain,PAE::Stats(*u).experience);
        inputs.push_back({input,xp});
    }
    UnlinkHits(*book);
    if (inputs.empty()) return true;
    std::vector<double> result(inputs.size());
    if (!api->share(inputs.data(),uint32_t(inputs.size()),points,result.data())) return false;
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
    bool assignedSpawn=false;
    int power=0;
    static inline Borrow* current=nullptr;
    Borrow(TechnoClass& u,int n,const WeaponDataStruct& original,WeaponTypeClass* weapon)
        :actor(&u),number(n),slot(original)
    {
        slot.Weapon=weapon;
        current=this;
    }
    ~Borrow() { current=nullptr; }
    static bool Matches(const TechnoClass& u,int n) { return current && current->actor==&u && current->number==n; }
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
            mask|=victim.House==unit.House ? 64 : victim.House->Class && victim.House->Class->IsMultiplayPassive ?
                512 : unit.House->Is_Ally(victim.House) ? 128 : 256;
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
    const bool cloakDuringRearm=u.CanCloakDuringRearm;
    const int charge=u.ChargeTurretDelay,burst=u.BurstIndex;
    auto* book=u.Observations;
    int result=0;
    for (int i=0;i<(r.mode==3 ? 2 : 1);++i) {
        borrow.assignedSpawn=false;
        u.BurstIndex=!r.delay && *r.effect ? r.next : r.mode==3 ? i : r.mode==1 ? r.next%2 :
            r.mode==2 ? int(r.next>=(r.total/2+r.total%2)) : 0;
        if (GameTrace::effectEvents)
            std::fprintf(GameTrace::effectEvents,"A %d %d %s %d %d %d %d\n",Frame,u.Fetch_ID(),
                borrow.slot.Weapon->Name(),dest->Fetch_ID(),borrow.slot.Weapon->Spawner,
                borrow.slot.Weapon->Suicide,borrow.slot.Weapon->LimboLaunch);
        auto* bullet=u.TechnoClass::Fire_At(dest,borrow.number);
        if (GameTrace::effectEvents)
            std::fprintf(GameTrace::effectEvents,"R %d %d %d %d\n",Frame,borrow.assignedSpawn,bullet!=nullptr,
                YR::Common::Resolve(ref).object!=&u ? -1 : u.IsInLimbo ? 1 : u.Strength<=0 ? 2 : 0);
        if (YR::Common::Resolve(ref).object!=&u) return -1;
        // Native spawners issue a manager command and return no bullet.
        // Charge the mount only if SetTarget was actually reached.
        if (!result) result=ShotReceipt(borrow.assignedSpawn,bullet!=nullptr,int(borrow.slot.Weapon->ROF),int(u.Arm));
        u.Arm=arm;
        u.CanCloakDuringRearm=cloakDuringRearm;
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
    auto& ready=effect ? effect->ready(layer) : b.extraReady[index];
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
        if (!FilterShot(u,*r.effect?r.effect:nullptr,gun->Name(),target,borrow)) continue;
        if (*r.effect && u.TechnoClass::Can_Fire(target,r.slot,true)!=FIRE_OK) continue;
        int result=BurstTick(u,borrow,r,target);
        if (result<0 || u.Observations!=book) return false;
        if (!RoundActive(*book,r)) continue;
        if (result && r.next<r.total) {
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
        if (dest->In_Air() ? (shot.check_aa && !gun->Bullet->IsAntiAircraft) :
            ((shot.check_ag || (shot.check_aa_only && gun->Bullet->IsAntiAircraft && unit.TClass->LandTargeting!=1))
             && !gun->Bullet->IsAntiGround)) continue;
        if (shot.check_aa_only && gun->Bullet->IsAntiAircraft && unit.TClass->LandTargeting!=1 && !dest->In_Air()) {
            const auto* rule=Phase3Rules::Payload(gun->Bullet);
            if (rule && (rule->present&YR_PAYLOAD_AA_ONLY)) continue;
        }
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
static bool Mounts(TechnoClass& u,int fired=-1,AbstractClass* aim=nullptr)
{
    auto* b=u.Observations;
    if (!b || !b->mounts || Borrow::current || (fired<0 && b->mountDue>Frame) ||
        b->frozen || b->spin || !u.House || !u.IsActive || u.IsInLimbo || u.Strength<=0) return true;
    const auto* api=Policy();
    if (!api) return true;
    const auto shooter=YR::Common::Reference(u);
    if (!shooter.id) return true;
    if (fired<0) b->mountDue=INT64_MAX;
    const auto* original=As_Object(aim);
    const BurstTarget originalID(original);
    // Snapshot only due mounts. A synchronous hit can add or expire an
    // effect and rebuild this recipient's active vector during dispatch.
    struct PendingShot { const YR_MountV1* mount; Book::Slot* slot; uint64_t epoch; unsigned layer; uint64_t serial; };
    std::vector<PendingShot> due;
    for (const auto& [id,priority,slot]:b->active) {
        const auto* r=RuleAt(*api,id);
        auto* m=r ? r->mount : nullptr;
        if (!m || unsigned(m->slot)>=TechnoTypeClass::MAX_WEAPONS ||
            (m->mode==YR_MOUNT_FIRE ? m->slot!=fired : fired>=0)) continue;
        auto& state=slot->state;
        auto next=state.searchAt;
        if (Frame>=state.searchAt) {
            next=INT64_MAX;
            const auto retry=int64_t(Frame)+(m->mode==YR_MOUNT_AUTO ? (std::max)(1,m->interval) : 1);
            // Each ready layer produces a distinct real shot. Inspect
            // only this due mount, scheduling the earliest next deadline.
            for (unsigned layer=0;layer<=slot->clocks.size();++layer) {
                auto when=slot->ready(layer);
                if (Frame>=when) {
                    due.push_back({m,slot,state.epoch,layer,slot->clock(layer).serial});
                    when=retry;
                    if (m->mode==YR_MOUNT_AUTO) state.searchAt=retry;
                }
                next=(std::min)(next,when);
            }
        }
        if (fired<0) b->mountDue=(std::min)(b->mountDue,next);
    }
    for (auto [m,slot,queuedEpoch,layer,serial]:due) {
        if (slot->state.epoch!=queuedEpoch || !slot->resolve(layer,serial)) continue;
        int rank=u.Veterancy.Is_Elite() ? 1 : 0;
        if (auto* p=Decisions(); p && p->mount_rank) {
            const int selected=p->mount_rank(slot->state.name,rank,u.Transporter!=nullptr,layer);
            if (selected==-1) continue;
            if (unsigned(selected)<=1) rank=selected;
        }
        if (!slot->active || !m->weapon[rank] || (m->aboard[rank] && !u.Transporter)) continue;
        auto found=weaponIDs.find(m->weapon[rank]);
        if (found==weaponIDs.end() || unsigned(found->second)>=unsigned(Weapons.Count())) continue;
        auto* gun=Weapons[found->second];
        const auto* native=u.Get_Class_Weapon_Data(m->slot);
        if (!native || !CanMount(u,gun)) continue;
        Borrow borrow(u,m->slot,*native,gun);
        borrow.extra=true;
        borrow.onBody=m->body[rank]!=0;
        const int* xyz=m->flh[rank];
        if (m->has_flh[rank]) borrow.slot.FireFLH=Point3D(xyz[0],xyz[1],xyz[2]);
        auto& state=slot->state;
        auto* dest=fired>=0 ? aim : u.TarCom;
        struct Choice { double threat; int distance; YR::Common::TechnoRef ref; };
        std::vector<Choice> choices;
        const auto valid=[&](AbstractClass* target) {
            if (!FilterShot(u,slot->state.name,m->weapon[rank],target,borrow,m->mask[rank])) return false;
            if ((m->mask[rank]&4096) && target->Is_Techno() &&
                gun->WarheadPtr->Versus(static_cast<TechnoClass*>(target)->TClass->Armor)==0.) return false;
            return u.TechnoClass::Can_Fire(target,m->slot,true)==FIRE_OK;
        };
        if (m->target==YR_MOUNT_SELF || (m->mask[rank]&2048)) dest=&u;
        else if (m->target==YR_MOUNT_POSITION) dest=&Map[u.Center_Coord()];
        else if (m->mode==YR_MOUNT_AUTO) {
            const int range=u.Weapon_Range(m->slot);
            if (range<=0) continue;
            // Reuse the native cell and airborne bins only on a due auto
            // search. De-duplicate multi-cell buildings before firing.
            const int radius=(std::min)(int(MAP_CELL_W),range/CELL_LEPTON_W+2);
            Units::Nearby(u,u.Center_Coord().As_Cell(),radius,[&](TechnoClass& candidate) {
                if (!candidate.House || !candidate.House->Class || !candidate.TClass || !candidate.TClass->IsLegalTarget)
                    return false;
                const auto* country=candidate.House->Class;
                if (country->IsMultiplayPassive && !candidate.TClass->CivilianEnemy &&
                    (!(m->mask[rank]&1024) || _stricmp(country->IniName,"Special"))) return false;
                if (!u.House->Is_Ally(candidate.House) && candidate.IsClearlyVisibleTo(u.House) && valid(&candidate)) {
                    const auto ref=YR::Common::Reference(candidate);
                    if (ref.id) {
                        double value=(m->target==YR_MOUNT_SINGLE || m->target==YR_MOUNT_LIMITED) ?
                            u.Target_Threat(&candidate) : 0.;
                        choices.push_back({std::isfinite(value)?value:0.,u.Planar_Distance(&candidate),ref});
                    }
                }
                return false;
            });
            if (choices.empty()) continue;
            std::sort(choices.begin(),choices.end(),[&](const auto& a,const auto& z) {
                if (m->target==YR_MOUNT_ROUND) {
                    const bool pa=a.ref.id<=state.previousTarget,pz=z.ref.id<=state.previousTarget;
                    if (pa!=pz) return !pa;
                } else if (a.threat!=z.threat) return a.threat>z.threat;
                else if (a.distance!=z.distance) return a.distance<z.distance;
                return a.ref.id<z.ref.id;
            });
            dest=nullptr;
        }
        const int cap=m->target==YR_MOUNT_ALL ? INT_MAX : m->target==YR_MOUNT_LIMITED ? m->limit : 1;
        int sent=0,last=-1;
        for (size_t i=0;i<(choices.empty()?1:choices.size()) && sent<cap;++i) {
            if (!choices.empty()) {
                if (last==choices[i].ref.id) continue;
                last=choices[i].ref.id;
                dest=const_cast<TechnoClass*>(YR::Common::Resolve(choices[i].ref).object);
            }
            if (!valid(dest)) continue;
            const int targetID=dest->Fetch_ID();
            const auto epoch=state.epoch;
            const int result=StartBurst(u,dest,borrow,found->second,m->weapon[rank],slot,layer);
            if (result<0) return false;
            if (u.Observations!=b || !u.IsActive || u.Strength<=0 || u.IsInLimbo) return false;
            // A synchronous hit can release and reacquire this slot.
            if (state.epoch!=epoch || !slot->resolve(layer,serial)) return true;
            if (result) {
                ++sent;
                state.previousTarget=targetID;
                if (m->rof[rank]) {
                    const YR_MountCycleV1 shot{sizeof(shot),shooter.id,int32_t(m->slot),int32_t(Frame),
                        sent,result-1,1,slot->ready(layer),state.name,m->weapon[rank]};
                    slot->ready(layer)=Policies::MountReady(shot);
                }
            }
            if (!originalID.Live() || !slot->active) return true;
            if (result && gun->Spawner) break;
        }
    }
    return true;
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
static const WeaponDataStruct* Weapon(const TechnoClass& unit,int slot,const WeaponDataStruct* native)
{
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
                       const WarheadTypeClass* wh,TechnoClass*& source,HouseClass* owner,bool forced,bool noCrew)
{
    const auto subject=YR::Common::Reference(victim);
    if (!subject.id || !wh || damage<=0) return true;
    const YR::Common::Combat::Engine::HitSource sourceID(source);
    const bool settled=victim.DestructionSettled;
    struct Guard { Guard(){ echo=true; } ~Guard(){ echo=false; } } guard;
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
            if (!u->IsActive || !u->Observations || u->IsInLimbo || u->Strength<=0) continue;
            if (r->shared_target!=2 && (!victim.House || !u->House || (u->House!=victim.House &&
                (r->shared_target!=1 || !victim.House->Is_Ally(u->House))))) continue;
            if (r->shared_range>0 && victim.Planar_Distance(u)>r->shared_range) continue;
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
            if (!u || u->Strength<=0 || u->IsInLimbo || !u->IsActive) continue;
            u->Take_Damage(amount,0,wh,source,forced,noCrew,owner);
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
    Candidate first{};
    std::vector<Candidate> others;
    void add(Book& b,Candidate c) {
        if (!book) { book=&b; first=c; }
        else others.push_back(c);
    }
};
static bool TryEvade(TechnoClass& victim,Book& b,Book::Slot& slot,const Def& r)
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
    if (chance>=1. || (chance>0 && Scen && Scen->RandomNumber(1,INT_MAX)/2147483648.0<chance)) {
        state.evadeAt=int64_t(Frame)+cooldown;
        b.dirty=true;
        EvadeVisual(victim,r.evade_success);
        if (state.remaining>0 && --state.remaining==0) Disable(b,slot);
        return true;
    }
    EvadeVisual(victim,r.evade_failed);
    return false;
}
bool EvadeHull(TechnoClass& victim,ShieldHit& pending) noexcept
{
    const auto* api=Policy();
    if (!api || !pending.book || victim.Observations!=pending.book) return false;
    try {
        const auto roll=[&](ShieldHit::Candidate c) {
            auto* b=victim.Observations;
            const auto* r=RuleAt(*api,c.id);
            if (!r || !r->evasion || b!=pending.book) return false;
            const auto found=b->slots.find(r->name);
            if (found==b->slots.end() || !found->second.active || found->second.state.epoch!=c.epoch) return false;
            if (!TryEvade(victim,*b,found->second,*r)) return false;
            if (found->second.managed && !found->second.state.remaining)
                PAE::Remove(victim,r->name,0,true);
            return true;
        };
        if (roll(pending.first)) return true;
        // Additional simultaneous evasion effects roll in registration order.
        for (auto c:pending.others) if (roll(c)) return true;
    } catch (...) { Clear(victim); }
    return false;
}
static bool Hit(TechnoClass& victim,const WarheadTypeClass* wh,int& damage,int raw,TechnoClass*& source,
                HouseClass* owner,bool forced,bool noCrew,ShieldHit& pending) noexcept
{
    if (!victim.IsActive || victim.IsInLimbo || victim.Strength<=0) return true;
    const auto* api=Policy();
    if (!api) return true;
    const auto* w=wh ? Source(*api,wh->Name(),true) : nullptr;
    try {
        if (!echo && w && w->lift.duration>0 && raw>=0) Lift(victim,wh,w->lift,raw,source,owner);
        if (!victim.Observations && (echo || !(w && w->attach.count))) return true;
        Refresh(victim,*api);
        if (victim.Observations && victim.Observations->invulnerable && damage>0) damage=0;
        if (!echo && w && w->detach.ids) {
            for (uint32_t i=0;i<w->detach.count;++i)
                if (const auto* r=RuleAt(*api,w->detach.ids[i])) {
                    if (UnifiedEffect(r->name)) PAE::Remove(victim,r->name,0);
                    else Remove(victim,r->name);
                }
            Refresh(victim,*api);
        }
        auto& b=Ensure(victim);
        int floor=0;
        Book::Slot* trigger=nullptr;
        const Def* lock=nullptr;
        const char* spent=nullptr;
        std::vector<const Def*> groups;
        for (auto& [id,priority,slot]:b.active) {
            slot->refreshed=false;
            const auto* r=RuleAt(*api,id);
            if (!r || damage<=0) continue;
            if (!echo && r->shared_damage) groups.push_back(r);
            auto& state=slot->state;
            if (r->evasion && (!w || !w->bypass_evasion) && state.remaining && Frame>=state.evadeAt) {
                Shield::Sample shield{};
                if (!forced && wh && Shield::enabled && (pending.book || Shield::Read(victim,shield))) {
                    pending.add(b,{id,state.epoch});
                } else if (TryEvade(victim,b,*slot,*r)) {
                    // A successful roll ends further rolls. Retire the
                    // owning layers after iteration, never inside b.active.
                    if (slot->managed && !state.remaining) spent=slot->state.name;
                    damage=0;
                    continue;
                }
            }
            if (r->lock_health && (Frame<state.lockedUntil || Frame>=state.unlockAt)) {
                const int candidate=HealthFloor(*r,victim);
                if (candidate>floor && victim.Strength-damage<candidate) {
                    floor=candidate;
                    trigger=slot;
                    lock=r;
                }
            }
        }
        if (spent) PAE::Remove(victim,spent,0,true);
        if (trigger && damage>0) {
            auto& s=trigger->state;
            if (Frame>=s.lockedUntil) {
                s.lockedUntil=int64_t(Frame)+lock->lock_duration;
                s.unlockAt=s.lockedUntil+lock->lock_cooldown;
            }
            damage=(std::min)(damage,(std::max)(0,victim.Strength-floor));
        }
        if (echo) { Refresh(victim,*api); return true; }
        if (w) AttachList(victim,*api,w->attach,0,w->duration,w->adjust,owner ? owner : source ? source->House : nullptr);
        // No newly granted effect can dodge or be discarded by this hit.
        for (const auto& [id,priority,slot]:b.active) {
            if (slot->refreshed) continue;
            const auto* r=RuleAt(*api,id);
            if (!r || r->discard<=0) continue;
            for (auto& l:slot->leases)
                if (l.source!=-1 && Active(l) && ++l.hits>=r->discard) { l.layers=0; b.dirty=true; }
        }
        Refresh(victim,*api);
        if (damage>0 && !groups.empty()) return EchoDamage(victim,groups,damage,wh,source,owner,forced,noCrew);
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
        item.start>=0 && item.end>=0 && item.duration &&
        (item.duration<0 ? !item.end : item.end-item.start==item.duration) &&
        item.applied<=1 && item.shots>=0 && item.hits>=0 && item.viewIndex<=1048576 &&
        item.sourceHouseId>=0 && item.sourceKind<=9 && item.animation>=0 && unsigned(item.resetAnimation)<=1 &&
        item.reflectReady>=0 && item.vampireReady>=0 && item.armorReady>=0 &&
        item.lastDiscardSequence>=-1 && item.lastDiscardSequence<=41 && unsigned(item.cumulativeVisual)<=1;
}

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
    const uint32_t attachedVersion=3;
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
        if (p.seeded<0 || layers>1048576 || levels>65535 || !put(layers) || !put(levels) || !put(p.seeded))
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
    if (!put(seeded) || !put(b->sequence)) return STG_E_WRITEFAULT;
    for (const auto& [name,s]:b->slots) {
        auto rec=s.state;
        rec.count=uint32_t(s.leases.size());
        if (s.clocks.size()>1048576) return STG_E_WRITEFAULT;
        rec.reserved2=uint32_t(s.clocks.size());
        if (rec.count>(s.managed ? 1048576u : 65535u) || !put(rec)) return STG_E_WRITEFAULT;
        for (auto due:s.clocks) if (!put(due)) return STG_E_WRITEFAULT;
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
    if (!get(attachedVersion) || attachedVersion!=3) return STG_E_INVALIDHEADER;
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
                if (!get(layers) || !get(levels) || !get(p.seeded) || p.seeded<0 || levels>65535) return false;
                if (!get(p.shp) || !p.shp.Valid()) return false;
                if (!::YRpp::LoadRecords(p.effects,layers,1048576,[&](auto& rows) {
                    Book::Attached item{};
                    if (!get(item) || !ValidAttached(item) || !LayerOrder::AcceptSerial(item.serial)) return false;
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
        if (!get(seeded) || seeded>1 || !get(b->sequence)) return STG_E_INVALIDHEADER;
        if (b->control && b->control->order>b->sequence) return STG_E_INVALIDHEADER;
        b->seeded=seeded!=0;
        uint64_t total=0;
        for (uint32_t i=0;i<count;++i) {
            Book::Record rec{};
            if (!get(rec) || !rec.name[0] || rec.name[63] || rec.count>1048576 ||
                rec.remaining< -1 || rec.mount.time<0 || rec.mount.serial>b->sequence || rec.searchAt<0 || rec.reserved ||
                rec.indicator<0 || unsigned(rec.cooling)>1 || (total+=rec.reserved2)>1048576 ||
                (total+=rec.count)>1048576 || b->slots.contains(rec.name))
                return STG_E_INVALIDHEADER;
            auto& slot=b->slots[rec.name];
            slot.state=rec;
            slot.state.count=0;
            slot.state.reserved2=0;
            slot.clocks.resize(rec.reserved2);
            for (auto& due:slot.clocks) if (!get(due) || due.time<0 || !due.serial || due.serial>b->sequence) return STG_E_INVALIDHEADER;
            for (uint32_t j=0;j<rec.count;++j) {
                Book::Lease l{};
                if (!get(l) || l.source< -2 || unsigned(l.layers)>1048576 || l.hits<0 || l.order>b->sequence ||
                    (l.clockCount && (l.clockFirst>rec.reserved2 || l.clockCount>1+rec.reserved2-l.clockFirst)) ||
                    l.expiry<0 || l.expiry>INT64_MAX-INT_MAX || l.beneficiary< -1) return STG_E_INVALIDHEADER;
                if (l.layer) {
                    if (l.source || l.layers>1 || l.next< -1 || !b->ph || (j && !slot.managed)) return STG_E_INVALIDHEADER;
                    if (!j) {
                        slot.managed=true;
                        b->ph->views.push_back(&slot);
                    }
                } else if (slot.managed || rec.count>65535) return STG_E_INVALIDHEADER;
                slot.leases.push_back(l);
            }
        }
        // Validate the bidirectional link before publishing any reverse
        // references. The loader owns only this one recipient at this point.
        if (b->ph) {
            for (const auto& item:b->ph->effects) if (item.viewIndex) {
                auto it=b->slots.find(item.id);
                if (it==b->slots.end() || ++it->second.written!=item.viewIndex ||
                    item.viewIndex>it->second.leases.size() ||
                    it->second.leases[item.viewIndex-1].layer!=item.serial) return STG_E_INVALIDHEADER;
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
    crc(&b.sequence,sizeof(b.sequence));
    for (const auto& [name,slot]:b.slots) {
        crc(&slot.state,sizeof(slot.state));
        crc(int(slot.clocks.size()));
        for (const auto& due:slot.clocks) crc(&due,sizeof(due));
        for (const auto& l:slot.leases) crc(&l,sizeof(l));
    }
}
}
#include "ordered_layers.inc"
#include "effect_commands.inc"
void PrepareConvertedEffects(TechnoClass& unit) noexcept
{
    // An in-place conversion bypasses Unlimbo. Existing effect books already
    // detect a new type in PAE::Update; a bare actor would skip that tick.
    if (Obs::PAE::Find(unit) || !unit.IsActive || unit.IsInLimbo || unit.Strength<=0 ||
        unit.DestructionSettled || unit.IsCrashing || unit.IsSinking || !unit.TClass) return;
    const auto* api=Obs::PAE::Api();
    if (!api) return;
    try {
        const auto* binding=Obs::PAE::Bound(*api,unit.TClass->Name(),YR_AE_UNIT);
        // Leave seeded at zero. Let the next normal simulation update own the
        // timers, animation starts and triggers, never the conversion stack.
        if ((binding && binding->add.count) || Obs::PAE::Levels(unit)) Obs::PAE::Need(unit);
    } catch (...) {}
}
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
    auto* effects=Obs::PAE::Find(u);
    const bool shared=effects && !effects->views.empty();
    // Commit pending power/discard changes before a shared training pulse.
    // Legacy-only units keep their existing ownership and tick ordering.
    if (!shared) {
        Obs::Tick(u);
        if (!Obs::ControlOwner(u)) return true;
    }
    if (u.Tag && Obs::PAE::Find(u)) {
        const YR::Common::Combat::Engine::Identity actor(&u);
        Obs::PAE::Update(u);
        if (!actor.Matches(&u) || !u.IsActive || u.Strength<=0 || u.IsInLimbo) return true;
    } else Obs::PAE::Update(u);
    if (shared) {
        Obs::Tick(u);
        if (!Obs::ControlOwner(u)) return true;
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
    if (u.Observations && u.Observations->spin && Obs::SpinTick(u,*u.Observations)) return true;
    return Obs::Frozen(u) || !Obs::ContinueBursts(u) || !Obs::Mounts(u);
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
    const auto* api=Obs::Policy();
    if (!api || !from.Observations || &from==&to) return;
    try {
        // Only the retiring box's dynamic leases, at the first placement.
        // This event-local walk never copies holder indexes or pointers.
        for (auto& [name,slot]:from.Observations->slots) {
            if (slot.managed) continue; // CommandTransfer owns shared layers
            const auto index=api->index(name.c_str());
            const auto* r=index>=0 ? Obs::RuleAt(*api,unsigned(index)) : nullptr;
            if (!r) continue;
            for (auto& layer:slot.leases) {
                if (layer.source || !layer.layers || (layer.expiry && layer.expiry<=Frame)) continue;
                const int duration=layer.expiry ? int((std::min)(int64_t(INT_MAX),layer.expiry-Frame)) : -1;
                if (!Obs::Attach(to,*r,0,duration)) continue;
                auto& dest=to.Observations->slots.at(r->name);
                for (auto& lease:dest.leases) if (!lease.source) {
                    const auto order=lease.order;
                    const auto prior=lease.layers;
                    // Clock offsets refer to the source slot only. Retain
                    // the destination's existing clocks, never transplant
                    // source offsets, serials or pending projectile tasks.
                    const auto offset=lease.clockFirst;
                    const auto count=lease.clockCount;
                    const auto expiry=lease.expiry;
                    lease=layer;
                    lease.expiry=!expiry || !layer.expiry ? 0 : (std::max)(expiry,layer.expiry);
                    lease.clockFirst=offset;
                    lease.clockCount=count;
                    lease.order=order;
                    lease.layers=int((std::min)(int64_t(r->limit),int64_t(prior)+layer.layers-1));
                    layer.layers=0;
                    from.Observations->dirty=true;
                    break;
                }
            }
        }
        // Invalidate source serials before returning to an in-flight shot.
        // Otherwise its callback can enqueue another round after the move.
        Obs::Refresh(from,*api);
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
bool RemoveObservation(TechnoClass& unit,const char* id) noexcept
{
    if (UnifiedEffect(id)) return Obs::PAE::Remove(unit,id,0);
    const auto* api=Obs::Policy();
    if (!api || !Obs::Remove(unit,id)) return false;
    try { Obs::Refresh(unit,*api); return true; }
    catch (...) { Obs::Clear(unit); return false; }
}
void ObservationPassengers(TechnoClass& unit) noexcept
{
    const YR::Common::Combat::Engine::Identity recipient(unit.Tag ? &unit : nullptr);
    Obs::PAE::Passengers(unit);
    if (!recipient.Matches(&unit)) return;
    const auto* api=Obs::Policy();
    if (!api || !api->has_passengers || !api->has_passengers() || !unit.TClass || !unit.IsActive) return;
    try {
        // RosterChanged also covers transfers and whole attached teams with
        // no single passenger argument. Reconcile this cabin only, once on
        // each mutation; stable cabins incur no per-frame roster walk.
        std::set<int> aboard;
        for (auto* p=unit.Cargo.Attached_Object();p && p->Is_Foot();p=static_cast<FootClass*>(p->Next)) {
            if (!p->IsActive || p->Strength<=0 || !p->TClass || p->Fetch_ID()<=0) continue;
            if (!aboard.insert(p->Fetch_ID()).second) break;
            if (const auto* s=Obs::Source(*api,p->TClass->Name(),false))
                Obs::AttachList(unit,*api,s->passenger,p->Fetch_ID());
        }
        if (!aboard.empty()) {
            if (const auto* s=Obs::Source(*api,unit.TClass->Name(),false)) Obs::AttachList(unit,*api,s->cabin,-2);
        }
        if (auto* b=unit.Observations) {
            for (auto& [name,slot]:b->slots) {
                const auto count=slot.leases.size();
                std::erase_if(slot.leases,[&](const auto& entry) {
                    return entry.source==-2 ? aboard.empty() : entry.source>0 && !aboard.contains(entry.source);
                });
                if (count!=slot.leases.size()) b->dirty=true;
            }
            Obs::Refresh(unit,*api);
        }
    } catch (...) { Obs::Clear(unit); }
}
}
