// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "geometry.h"
#include "counter_runtime.h"
#include "base.h"
#include "counter_queue.h"
#include "yrpp_a_guard.h"
#include "game/common_scenario.h"
#include "optional_policies.h"
#include "yrpp_world_override_access.h"
#include "yrpp_b_native.h"
#include "rule_views.h"
#include "mission_display.h"
#include "counter_threshold.h"
#include "counter_capacity.h"
#include "counter_evaluation.h"
#include "slot_runtime.h"
#include "game/passenger_limbo.h"
#include "game/passenger_placement.h"
#if defined(YR_X64_DX11)
#include "game/render_links.h"
#endif
#include "game/frame_trace.h"
#include "game/engine_lifetime.h"
#include "game/engine_combat.h"
#include "_rules.h"
#include "rules.h"
#include "unit_spawn.h"
#include "garrison_runtime.h"
#include "foot.h"
#include "infantry.h"
#include "infatype.h"
#include "airctype.h"
#include "capmgr.h"
#include "spawnmgr.h"
#include "slavemgr.h"
#include "temporal.h"
#include "factory.h"
#include "game/common_counts.h"
#include "game/common_space.h"
#include "core_delivery.h"
#include "site.h"
#include <set>
#include <vector>
#include <algorithm>
#include <bit>
#include "observation_runtime.h"
#include "attach_runtime.h"
#include "attach_effect.h"
#include "vox.h"
#include "voc.h"
#include "scenario.h"
#include "weapon.h"
#include "bullet.h"
#include "warhead.h"
#include "_warhead.h"
#include "game/ares_bounty.h"
#include "line_job.h"
#include "airport.h"
#include "game/ares_sw.h"
#include "_map.h"
#include "cell.h"
#include "map.h"
#include "super.h"
#include "suprtype.h"
#include "mouse.h"
#include "session.h"
#include "target.h"
#include "rules_session.h"
#include "service_lookup.h"
#include "globals.h"
#include "house.h"
#include "houstype.h"
#include "hidden_delivery.h"
#include "hidden_production.h"
#include "game/building_index.h"
#include "game/ares_requirements.h"
#include "crc.h"
#include "techno_policy.h"
#include "building.h"
#include "builtype.h"
#include "techno.h"
#include "techtype.h"
#include "unit.h"
#include "unittype.h"
#include "game/extensions/unit_runtime.h"
#include "storage.h"
#include "tiberium.h"
#include <cmath>
#include <charconv>
#include <optional>
#include <map>
#include <set>
#include <tuple>
#include <string>
#include <cstring>

#include <memory>
#include <cstdio>

struct Expirations {
    std::map<uint32_t,uint32_t> deadlines;
    void change(uint32_t old,uint32_t next) {
        if (old==next) return;
        if (next && next!=UINT32_MAX) ++deadlines[next];
        if (old && old!=UINT32_MAX) {
            const auto prior=deadlines.find(old);
            if (prior!=deadlines.end() && !--prior->second) deadlines.erase(prior);
        }
    }
};
// Derived index. The ledger persists each distinct end time once. No
// per-frame scan of missions, building types or hidden deliveries is needed.
struct CounterPower {
    int generated{}, drain{};
    int64_t loss{};
    std::map<uint32_t,int> expiry;
};
// A blank effect denotes a miner waiting inside this receiver. Other
// records belong to the unit that missed the AE grant. No raw references
// or provider pointers survive a tick. Only a real deferral allocates.
struct CounterJob {
    char effect[64]{};
    int32_t id{},duration{};
    uint32_t frame{};
};
static_assert(sizeof(CounterJob)==76);
using CounterJobs=std::multimap<uint32_t,CounterJob>;
// Only timed limbo deliveries allocate this derived index. The normal counter
// records hold the quantity for each (type, group, deadline) across save/load.
using VanishIndex=std::set<std::tuple<uint32_t,int,int>>;
struct FieldHit {
    uint32_t impact{};
    int32_t warhead{},x{},y{},z{};
    double radius{},armor{};
};
struct SourceField { FieldHit hit; std::set<int> targets; };
using SourceFields=std::map<uint32_t,SourceField>;
struct CounterLedger {
    std::unique_ptr<SourceFields> fields;
    bool pendingExpiry=false;
    bool legacyRows=false;
    bool airport=false;
    int initializedType=-1;
    unsigned queues{},echoes{};
    // Derived only. A freshly loaded ledger must check all occupied slots.
    uint64_t checkedEchoSources{};
    std::unique_ptr<CounterJobs> jobs;
    CounterJobs& queue() {
        if (!jobs) jobs=std::make_unique<CounterJobs>();
        return *jobs;
    }
    std::unique_ptr<Expirations> access;
    std::unique_ptr<CounterPower> grid;
    CounterPower& power() {
        if (!grid) grid=std::make_unique<CounterPower>();
        return *grid;
    }
    std::unique_ptr<std::vector<int>> hiddenTypes;
    std::unique_ptr<GameExtensions::HiddenDelivery::Order> hiddenOrder;
    std::unique_ptr<VanishIndex> vanish;
    std::unique_ptr<GameExtensions::HiddenDelivery::Production> hiddenProduction;
    static bool budgetOverride(const BuildingTypeClass& type) {
        const auto* policy=GameExtensions::RuleViews::SiteFor(&type);
        return policy && policy->customAI;
    }
    void prepareVirtual(const BuildingTypeClass& type) {
        if (!hiddenProduction && (GameExtensions::HiddenDelivery::Production::Slot(type.ToBuild,type.Naval)>=0 ||
            type.Requirements.AllPlans || type.OrePurifier || type.InfantryGainSelfHeal || type.UnitsGainSelfHeal ||
            type.IsRadar || type.SpySat || type.FactoryPlant || budgetOverride(type))) hiddenProduction=std::make_unique<GameExtensions::HiddenDelivery::Production>();
    }
    void addVirtual(int type) {
        if (!hiddenTypes) hiddenTypes=std::make_unique<std::vector<int>>();
        hiddenTypes->push_back(type);
    }
    bool queuedUses{};
    counter_capacity::Entries entries;
};
void GameExtensions::Garrison::Mark(TechnoClass& u,int target,unsigned deadline,int building) {
    if (!u.CounterData) u.CounterData=new CounterLedger;
    u.CounterData->entries["$Garrison"]={double(target),deadline,building};
}
namespace GameExtensions::Counters {
// Protect the ordered incoming-link iterator against erasure or replacement
// by a synchronous coordinate callback. No per-ledger or saved state.
static uint64_t incomingRevision{};
// A snapshot reads only this house's registered loan slots, never world objects.
// Each outstanding contract has to contribute its current unpaid principal.
int64_t NetCash(const HouseClass& house) {
    int64_t cash=const_cast<HouseClass&>(house).Available_Money();
    if (!house.CounterData) return cash;
    const auto& entries=house.CounterData->entries;
    const auto meta=entries.find("$Loans");
    if (meta==entries.end() || meta->second.extra<=0 || meta->second.extra>4096) return cash;
    for (int i=0;i<meta->second.extra;++i) {
        char key[32]{};std::snprintf(key,sizeof key,"$Loan:%d",i);
        const auto found=entries.find(key);
        if (found==entries.end() || !std::isfinite(found->second.value) || found->second.value<0 || found->second.value>INT_MAX) continue;
        const auto debt=int64_t(found->second.value);
        cash=cash<INT64_MIN+debt?INT64_MIN:cash-debt;
    }
    return cash;
}
void TraceLedger(std::FILE* file,const TechnoClass& u)
{
    if (!u.CounterData) return;
    for (const auto& [key,v]:u.CounterData->entries)
        std::fprintf(file,"C %d %s %.17g %u %d\n",u.Fetch_ID(),key.c_str(),v.value,v.frame,v.extra);
}
namespace {
using counter_capacity::limit;
struct Record { char key[64]; YR_CounterValueV1 value; };
static_assert(sizeof(Record)==80);
bool valid(const char* name) { return name && name[0] && strnlen(name,64)<64; }
enum class EffectState { Current, Changed, Lost };

// Only take a registration snapshot at an effect callback. A script can
// retire a unit before its destructor, or replace it at the same address.
struct EffectSubject {
    // Only committed conversions invalidate active borrowers. The final
    // type alone cannot distinguish A -> B -> A in one synchronous grant.
    inline static thread_local EffectSubject* active=nullptr;
    EffectSubject* prior;
    const TechnoClass* object;
    mutable bool converted=false;
    YR::Common::Combat::Engine::EffectRecipient identity;
    const TechnoTypeClass* type;
    const HouseClass* owner;
    const CounterLedger* book;
    explicit EffectSubject(const TechnoClass* u)
        :prior(active),object(u),identity(u),type(u ? u->Techno_Type_Class() : nullptr),owner(u ? u->House : nullptr),
         book(u ? u->CounterData : nullptr) { active=this; }
    ~EffectSubject() { active=prior; }
    EffectSubject(const EffectSubject&)=delete;
    static void Converted(const TechnoClass& u) noexcept {
        for (auto* p=active;p;p=p->prior) if (p->object==&u) p->converted=true;
    }
    EffectState after(const TechnoClass* u) const {
        if (!identity.LiveRecipient(u) || !u->House) return EffectState::Lost;
        const auto* current=u->Techno_Type_Class();
        if (!current) return EffectState::Lost;
        if (converted || u->House!=owner || current!=type || (book && book!=u->CounterData))
            return EffectState::Changed;
        return EffectState::Current;
    }
};
// Owned by a confirmed projectile only. Nested shots carry their own receipt.
struct ShotReceipt {
    Coord impact;
    const char* pending;
    void commit(HouseClass* house) {
        if (!pending || !house) return;
        const char* weapon=pending;
        pending=nullptr;
        house->Commit_Shot_Power(weapon);
    }
};
struct Context {
    CounterLedger** at[4];
    HouseClass *house,*other;
    bool readonly;
    TechnoClass *unit,*target;
    unsigned kind;
    int rows=0;
    // A single pending shot. Before accepting another pool, resolve
    // this one after its head and interval have been committed.
    int attacker=0,owner=-1,weapon=-1,damage=0;
    // A paired capacity lookup immediately follows a bound value read.
    // A caller-local memo prevents exponential re-walking of nested chains.
    const TechnoClass* capOwner{};
    char capName[64]{};
    double capValue{};
    bool capHouse{};
    counter_capacity::Writes* writes=nullptr;
    unsigned created=0;
    bool legacyShot=false,prepay=false;
    bool advanceClock=false;
    EffectState state=EffectState::Current;
    bool targetLost=false;
    CounterLedger* completion=nullptr;
    ShotReceipt* shot=nullptr;
    const BlastLocation* blast{};
    double fieldArmor=1.;
    const WarheadTypeClass* fieldWarhead{};

    // The policy may still call get/put or grant another tier before
    // returning. Revoke the borrowed member addresses immediately.
    void stop(EffectState reason) {
        *this={};
        readonly=true;
        state=reason;
    }
    template<class Grant> bool grant(Grant apply) {
        const EffectSubject recipient(unit);
        const auto* aim=target!=unit ? target : nullptr;
        const EffectSubject source(aim);
        const bool applied=apply();
        const auto result=recipient.after(unit);
        if (result!=EffectState::Current) {
            // The grant happened before 606. A live conversion/capture may
            // still acknowledge it on the same ledger. Never issue new reads,
            // grants or house writes using the previous event's inputs.
            auto* completed=result==EffectState::Changed && applied &&
                (kind==YR_CT_RECOVER || kind==YR_CT_SUPPLY) && recipient.book==unit->CounterData ?
                unit->CounterData : nullptr;
            stop(result);
            completion=completed;
            return completed!=nullptr;
        }
        if (aim && source.after(aim)!=EffectState::Current) {
            targetLost=true;
            target=nullptr;
            other=nullptr;
            at[YR_CT_TARGET]=at[YR_CT_TARGET_HOUSE]=nullptr;
            capOwner=nullptr;
        }
        return applied;
    }
};
HouseClass* account(const Context& c,int role) {
    if (c.state!=EffectState::Current) return nullptr;
    if (role==YR_CT_HOUSE) return c.house;
    if (role==YR_CT_TARGET_HOUSE) return c.other;
    if (role<YR_CT_PLAYER_BASE || role-YR_CT_PLAYER_BASE>=Houses.Count()) return nullptr;
    return Houses[role-YR_CT_PLAYER_BASE];
}
CounterLedger** ledger(Context& c,int role) {
    if (unsigned(role)<4) return c.at[role];
    auto* h=account(c,role);
    return h ? &h->CounterData : nullptr;
}
TechnoClass* resolveAttacker(int id,int owner) {
    const auto* entry=id>0 ? TargetTracker.Find_Index(id) : nullptr;
    if (!entry || !entry->Data || !entry->Data->Is_Techno()) return nullptr;
    auto* a=static_cast<TechnoClass*>(entry->Data);
    return a->IsActive && !a->IsInLimbo && a->Strength>0 && a->House && int(a->House->HeapID)==owner ? a : nullptr;
}
struct CaseLess {
    using is_transparent=void;
    bool operator()(const std::string& a,const std::string& b) const {return _stricmp(a.c_str(),b.c_str())<0;}
    bool operator()(const std::string& a,const char* b) const {return _stricmp(a.c_str(),b)<0;}
    bool operator()(const char* a,const std::string& b) const {return _stricmp(a,b.c_str())<0;}
};
std::map<std::string,int,CaseLess> structures,powers;
std::map<std::string,const TechnoTypeClass*,CaseLess> products;
static int ResolveMeter(TechnoClass&,const char*,int,double&,double&);
static int32_t __cdecl echoLive(void*,int32_t id,int32_t owner,int32_t weapon,const char* overrideId) {
    if (!resolveAttacker(id,owner)) return 0;
    if (overrideId && *overrideId) weapon=valid(overrideId) ? FindWeapon(overrideId) : -1;
    const auto* gun=unsigned(weapon)<unsigned(Weapons.Count()) ? Weapons[weapon] : nullptr;
    if (!gun || !gun->Bullet || gun->Spawner || gun->LimboLaunch || gun->Suicide) return 0;
    const auto* wh=gun->WarheadPtr;
    return wh && !wh->MindControl && !wh->Temporal && !wh->Parasite && !wh->IvanBomb;
}
static int32_t __cdecl readSource(void* raw,uint32_t object,uint32_t field,const char* id,int32_t index,
                                    double* value,double* maximum);

int32_t __cdecl sample(void* raw,uint32_t object,uint32_t field,const char* id,int32_t index,double* value) {
    double cap{};
    return readSource(raw,object,field,id,index,value,&cap)==1;
}
static int32_t __cdecl readSource(void* raw,uint32_t object,uint32_t field,const char* id,int32_t index,
                                    double* value,double* maximum) {
    auto& c=*static_cast<Context*>(raw);
    auto* u=c.unit;
    if (!u || !value || !maximum) return 0;
    *maximum=0.;
    switch (object) {
    case YR_CT_AIM: u=c.target; break;
    case YR_CT_TRANSPORT: u=u->Transporter; break;
    case YR_CT_PARENT: u=u->SpawnOwner; break;
    case YR_CT_CONTROLLER: u=u->MindControlledBy; break;
    case YR_CT_SELF: break;
    default: return 0;
    }
    if (!u || !u->IsActive || u->IsInLimbo || u->Strength<=0 || !u->House) return 0;
    const auto* type=u->Techno_Type_Class();
    if (!type) return 0;
    const WeaponTypeClass* gun=nullptr;
    if (field>=YR_CT_READ_MIND_LOAD && field<=YR_CT_READ_MIND_EXCESS) {
        if (!valid(id)) return 0;
        const int scope=YR_CT_SCOPE_LOAD+int(field-YR_CT_READ_MIND_LOAD);
        return ResolveMeter(*u,id,scope,*value,*maximum)==1;
    }
    if (field==YR_CT_READ_MIND_CAPACITY || field==YR_CT_READ_MIND_TOLERANCE) {
        if (!valid(id) || strnlen(id,59)>58) return 0;
        if (field==YR_CT_READ_MIND_CAPACITY) {
            const int rc=Slots::DynamicValue(*u,id,false,*value);
            if (rc) return rc>0;
        }
        char key[64];
        std::snprintf(key,sizeof(key),"$MC%c:%s",field==YR_CT_READ_MIND_CAPACITY?'c':'t',id);
        YR_CounterValueV1 current{};
        if (!Inspect(*u,key,current)) return 0;
        *value=current.value;
        return 1;
    }
    if (field==YR_CT_READ_COUNTER || field==YR_CT_READ_COUNTER_CAP ||
        field==YR_CT_READ_HOUSE_COUNTER || field==YR_CT_READ_HOUSE_COUNTER_CAP ||
        field==YR_CT_READ_PASSENGERS_COUNTER || field==YR_CT_READ_REFLECTION_COUNT || field==YR_CT_READ_STORAGE_COUNTER) {
        if (!valid(id)) return 0;
        const bool house=field==YR_CT_READ_HOUSE_COUNTER || field==YR_CT_READ_HOUSE_COUNTER_CAP;
        const bool capacity=field==YR_CT_READ_COUNTER_CAP || field==YR_CT_READ_HOUSE_COUNTER_CAP;
        if (capacity && c.capOwner==u && c.capHouse==house && !std::strcmp(c.capName,id)) {
            c.capOwner=nullptr;
            *value=c.capValue;
            return 1;
        }
        double amount{},cap{};
        const int scope=house ? YR_CT_SCOPE_HOUSE : field==YR_CT_READ_PASSENGERS_COUNTER ? YR_CT_SCOPE_SEAT :
            field==YR_CT_READ_REFLECTION_COUNT ? YR_CT_SCOPE_ECHO :
            field==YR_CT_READ_STORAGE_COUNTER ? YR_CT_SCOPE_STORAGE : YR_CT_SCOPE_UNIT;
        const int result=ResolveMeter(*u,id,scope,amount,cap);
        if (result>0) {
            c.capOwner=capacity || scope>YR_CT_SCOPE_HOUSE ? nullptr : u;
            c.capHouse=house;
            strcpy_s(c.capName,id);
            c.capValue=cap;
            *value=capacity ? cap : amount;
            *maximum=cap;
            return result;
        }
        return 0;
    }
    auto& h=*u->House;
    auto* building=u->Fetch_RTTI()==RTTI_BUILDING ? static_cast<BuildingClass*>(u) : nullptr;
    const auto named=[&]() -> const TechnoTypeClass* {
        if (!valid(id)) return nullptr;
        auto found=products.find(id);
        return found==products.end() ? nullptr : found->second;
    };
    const auto read=[&](double n,double limit=0.) {
        *value=n; *maximum=limit;
        return int(std::isfinite(n) && std::isfinite(limit));
    };
    if (field>=YR_CT_READ_WEAPON_DAMAGE && field<=YR_CT_READ_WEAPON_SPEED) {
        if (id && *id) {
            int n=valid(id)?FindWeapon(id):-1;
            if (unsigned(n)<unsigned(Weapons.Count())) gun=Weapons[n];
        } else if (unsigned(index)<TechnoTypeClass::MAX_WEAPONS) {
            if (auto* slot=u->Get_Class_Weapon_Data(index)) gun=slot->Weapon;
        }
        if (!gun) return 0;
    } else if (((field>=YR_CT_READ_TYPE_STRENGTH && field<=YR_CT_READ_TYPE_COST) ||
        (field>=YR_CT_READ_TYPE_SPEED && field<=YR_CT_READ_TYPE_PASSENGERS) || field==YR_CT_READ_TYPE_BUILDLIMIT) &&
        id && *id) {
        type=named();
        if (!type) return 0;
    }
    #include "counter_sources.inc"
    switch (field) {
    case YR_CT_READ_HEALTH: return read(u->Strength,type->MaxStrength);
    case YR_CT_READ_HEIGHT: *value=u->Get_Height_AGL(); break;
    case YR_CT_READ_INAIR: return read(u->In_Air(),1);
    case YR_CT_READ_DEACTIVATED: return read(u->Deactivated,1);
    case YR_CT_READ_CLOAK_STATE: *value=int(u->Cloak); break;
    case YR_CT_READ_CLOAK_PROGRESS: *value=u->CloakingDevice.Fetch_Stage(); break;
    case YR_CT_READ_STORAGE: return read(u->Storage.Get_Total_Amount(),type->Capacity);
    case YR_CT_READ_STORAGE_VALUE: *value=u->Storage.Get_Total_Value(); break;
    case YR_CT_READ_STORAGE_PERCENT: return read(u->Tiberium_Load(),1);
    case YR_CT_READ_HOUSE_CREDITSSPENT: *value=u->House->CreditsSpent; break;
    case YR_CT_READ_HOUSE_HARVESTEDCREDITS: *value=u->House->HarvestedCredits; break;
    case YR_CT_READ_HOUSE_COSTUNITS: *value=u->House->CostUnitsMult; break;
    case YR_CT_READ_HOUSE_COSTINFANTRY: *value=u->House->CostInfantryMult; break;
    case YR_CT_READ_HOUSE_COSTAIRCRAFT: *value=u->House->CostAircraftMult; break;
    case YR_CT_READ_HOUSE_COSTBUILDINGS: *value=u->House->CostBuildingsMult; break;
    case YR_CT_READ_HOUSE_COSTDEFENSES: *value=u->House->CostDefensesMult; break;
    case YR_CT_READ_TYPE_SPEED: *value=int(type->MaxSpeed); break;
    case YR_CT_READ_TYPE_SIGHT: *value=type->SightRange; break;
    case YR_CT_READ_TYPE_STORAGE: *value=type->Capacity; break;
    case YR_CT_READ_TYPE_PASSENGERS: *value=type->MaxPassengers; break;
    case YR_CT_READ_BUILDING_OCCUPANTS: return building ? read(u->GetOccupantCount(),building->Class->MaxNumberOccupants) : 0;
    case YR_CT_READ_SCENARIO_FRAME: *value=Frame; break;
    case YR_CT_READ_CAPTURE_COUNT: return u->CaptureManager ? read(u->CaptureManager->ControlNodes.Count(),u->CaptureManager->MaxControlNodes) : 0;
    case YR_CT_READ_CAPTURE_CAPACITY: if (!(u->CaptureManager)) return 0; *value=u->CaptureManager->MaxControlNodes; break;
    case YR_CT_READ_CAPTURE_OVERLOADREMAINING: if (!(u->CaptureManager)) return 0; *value=u->CaptureManager->OverloadDamageDelay; break;
    case YR_CT_READ_SUBMARINE_DEPTH: if (!(u->Fetch_RTTI()==RTTI_UNIT)) return 0; *value=static_cast<UnitClass*>(u)->DiveDepth; break;
    case YR_CT_READ_SUBMARINE_EXPOSEREMAINING: if (!(u->Fetch_RTTI()==RTTI_UNIT)) return 0; *value=static_cast<UnitClass*>(u)->SurfaceDelay; break;
    case YR_CT_READ_HEALTH_PERCENT: return type->MaxStrength>0 ? read(double(u->Strength)/type->MaxStrength,1) : 0;
    case YR_CT_READ_AMMO: return type->MaxAmmo<0 ? (*value=u->Ammo,2) : read(u->Ammo,type->MaxAmmo);
    case YR_CT_READ_ROF_REMAINING: return read(u->Arm.Value(),u->Arm.Duration());
    case YR_CT_READ_RELOAD_REMAINING: return read(u->ReloadTimer.Value(),u->ReloadTimer.Duration());
    case YR_CT_READ_IRONCURTAIN_REMAINING: return read(u->IronCurtainTimer.Value(),u->IronCurtainTimer.Duration());
    case YR_CT_READ_CLOAK_REMAINING: return read(u->CloakDelay.Value(),u->CloakDelay.Duration());
    case YR_CT_READ_EMP_REMAINING: *value=u->EMPLockRemaining; break;
    case YR_CT_READ_CHRONO_REMAINING: *value=u->ChronoLockRemaining; break;
    case YR_CT_READ_BERSERK_REMAINING: *value=u->BerzerkDurationLeft; break;
    case YR_CT_READ_EXPERIENCE: return read(u->Veterancy.Experience,2);
    case YR_CT_READ_RANK: return read(u->Veterancy.Is_Elite()?2:u->Veterancy.Is_Veteran()?1:0,2);
    case YR_CT_READ_GATTLING_VALUE: *value=u->GattlingValue; break;
    case YR_CT_READ_GATTLING_STAGE: *value=u->CurrentGattlingStage; break;
    case YR_CT_READ_PASSENGERS: return read(u->Cargo.How_Many(),type->MaxPassengers);
    case YR_CT_READ_POSITION_X: *value=u->PositionCoord.X; break;
    case YR_CT_READ_POSITION_Y: *value=u->PositionCoord.Y; break;
    case YR_CT_READ_POSITION_Z: *value=u->PositionCoord.Z; break;
    case YR_CT_READ_FIREPOWER_MULTIPLIER: *value=u->FirepowerBias; break;
    case YR_CT_READ_ARMOR_MULTIPLIER: *value=u->ArmorBias; break;
    case YR_CT_READ_HOUSE_MONEY: *value=u->House->Available_Money(); break;
    case YR_CT_READ_HOUSE_POWEROUTPUT: *value=u->House->Power; break;
    case YR_CT_READ_HOUSE_POWERDRAIN: *value=u->House->Drain; break;
    case YR_CT_READ_HOUSE_POWERSURPLUS: *value=double(u->House->Power)-u->House->Drain; break;
    case YR_CT_READ_TYPE_STRENGTH: *value=type->MaxStrength; break;
    case YR_CT_READ_TYPE_AMMO: *value=type->MaxAmmo; break;
    case YR_CT_READ_TYPE_COST: *value=type->Cost; break;
    case YR_CT_READ_WEAPON_DAMAGE: *value=gun->Attack; break;
    case YR_CT_READ_WEAPON_ROF: *value=gun->ROF; break;
    case YR_CT_READ_WEAPON_RANGE: *value=gun->Range; break;
    case YR_CT_READ_WEAPON_BURST: *value=gun->Burst; break;
    case YR_CT_READ_WEAPON_SPEED: *value=gun->MaxSpeed; break;
    default: return 0;
    }
    return std::isfinite(*value);
}
static bool FlushReply(Context& c) {
    auto* attacker=resolveAttacker(c.attacker,c.owner);
    c.attacker=0;
    if (!attacker) return true;
    const EffectSubject mirror(c.unit);
    const auto state=ReturnShot(*c.unit,*attacker,c.weapon,c.damage)
        ? mirror.after(c.unit) : EffectState::Lost;
    if (state==EffectState::Current) return true;
    c.stop(state);
    return false;
}
int32_t __cdecl reply(void* raw,int32_t id,int32_t owner,int32_t weapon,int32_t damage,const char* overrideId) {
    auto& c=*static_cast<Context*>(raw);
    if (c.kind!=YR_CT_RECOVER || !c.unit || c.readonly) return -1;
    // An instantaneous shot can disable the reflector. In that case the
    // next pool must keep its record and must not start its interval.
    if (c.attacker && !FlushReply(c)) return 0;
    if (c.unit->Deactivated || c.unit->IsUnderEMP()) return 0;
    auto* attacker=resolveAttacker(id,owner);
    if (!attacker || attacker==c.unit) return -1;
    if (overrideId && *overrideId) {
        weapon=valid(overrideId) ? FindWeapon(overrideId) : -1;
        damage=0;
    }
    if (unsigned(weapon)>=unsigned(Weapons.Count()) || !Weapons[weapon] || damage<0) return -1;
    c.attacker=id; c.owner=owner; c.weapon=weapon; c.damage=damage;
    return 1;
}
int32_t __cdecl draw(void* raw,int32_t lo,int32_t hi) {
    if (static_cast<Context*>(raw)->readonly || !Scen || lo>=hi || int64_t(hi)-lo>=INT_MAX) return lo;
    return Scen->RandomNumber(lo,hi);
}
int32_t __cdecl attach(void* raw,const char* id,uint32_t channel,int32_t add) {
    auto& c=*static_cast<Context*>(raw);
    if (c.readonly || !channel || !valid(id) || !c.unit || !c.unit->IsActive || c.unit->Strength<=0) return 0;
    // Only the counter provider's ordinary and bound tier channels encode
    // its registration ordinal. Persist the meter identity on the actual AE.
    const auto kind=channel&0xe0000000u;
    if (kind==0x40000000u || kind==0x60000000u) {
        const auto* api=Lookup<YR_CounterQueueV1>(YR_COUNTER_QUEUE_SERVICE,1);
        if (api && api->meter_id) {
            const auto saved=api->meter_id((channel>>16)&0x1fffu);
            if (!saved || saved>=8192) return 0;
            channel=kind|(saved<<16)|(channel&0xffffu);
        }
    }
    if (!add) return c.grant([&] { return RetireCounterEffect(*c.unit,id,channel); });
    // A threshold belongs to its holder. The source used to read its
    // value (including a former target) is not the invoker of the effect.
    return c.grant([&] { return ApplyPhobosEffect(*c.unit,id,0,c.unit,channel); });
}
// Only names explicitly referenced by a filter need their own price bucket.
// Neither a failed grant nor a zero multiplier requires dividing out a bonus.
struct PlantFilter {
    std::set<size_t> allow,deny;
    int limit=-1;
    bool applies(size_t i) const {
        const auto* api=RuleViews::BuildingService();
        return api && api->accepts(!allow.empty(),allow.contains(i),deny.contains(i));
    }
};
static std::map<std::string,size_t,CaseLess> priceBuckets;
static std::map<int,PlantFilter> plantFilters;
struct SuperLinks { std::vector<std::string> reset,ready; };
static std::map<int,SuperLinks> superLinks;
static void BindPlant(const BuildingTypeClass& plant,const YR_SidebarConfigV2& cfg) {
    const auto* api=RuleViews::BuildingService();
    if (!cfg.read || !plant.FactoryPlant || !api) return;
    PlantFilter filter;
    filter.limit=api->discount(&cfg,plant.Name(),&filter,[](void* context,const char* id,int32_t deny) {
        auto& f=*static_cast<PlantFilter*>(context);
        const auto bucket=priceBuckets.try_emplace(id,priceBuckets.size()).first->second;
        (deny ? f.deny : f.allow).insert(bucket);
    });
    if (!filter.allow.empty() || !filter.deny.empty() || filter.limit>=0)
        plantFilters.insert_or_assign(plant.HeapID,std::move(filter));
}

bool permitKey(const char* type,char (&key)[64]) {
    if (!type || !*type || strnlen(type,59)>58) return false;
    strcpy_s(key,"$ACL:");
    char* p=key+5;
    for (;*type;++type) *p++=*type>='a' && *type<='z' ? char(*type-'a'+'A') : *type;
    *p=0;
    return true;
}
// One grant count per selected mission goal. Protocol effects only expire,
// so the maximum deadline is the union for one type and one polarity.
int permission(HouseClass& h,const char* name,uint32_t kind,int duration,counter_capacity::Writes* undo=nullptr) {
    char key[64];
    if (!permitKey(name,key) || !products.contains(name)) return 0;
    if (duration<0) return 1;
    try {
        if (!h.CounterData) h.CounterData=new CounterLedger;
        auto& b=*h.CounterData;
        if (b.entries.size()>=limit && !b.entries.contains(key)) return 0;
        if (!b.access) b.access=std::make_unique<Expirations>();
        if (kind==YR_CT_MISSION_ACCESS) {
            const auto it=b.entries.find(key);
            auto value=it==b.entries.end() ? YR_CounterValueV1{} : it->second;
            if (duration==0 && value.extra>0) --value.extra;
            else if (duration==1 && value.extra<INT_MAX) ++value.extra;
            else return 0;
            if (!counter_capacity::write(b.entries,key,value,YR_CT_HOUSE,undo)) return 0;
        } else {
            auto& value=b.entries[key];
            const bool block=kind==YR_CT_PROHIBIT;
            const uint32_t prior=block ? uint32_t(value.value) : value.frame;
            const uint32_t end=duration ? uint32_t(Frame)+uint32_t(duration) : UINT32_MAX;
            if (prior>=end) return 1;
            b.access->change(prior,end);
            if (block) value.value=end;
            else value.frame=end;
        }
        h.Production_Status_Changed();
        return 1;
    } catch (...) {return 0;}
}
// Virtual tech, not a fake BuildingClass in the map lists. Preserve the
// delivery group and a per-type aggregate for O(log n) prerequisite checks.
void __cdecl announce(void* raw,const char* name) {
    const auto& c=*static_cast<Context*>(raw);
    if (c.readonly || !c.house || c.house!=PlayerPtr || Session.MultiplayerObserver || !valid(name) ||
        (c.kind!=YR_CT_PICK && c.kind!=YR_CT_TICK)) return;
    VoxClass::Play(name,-1,-1);
}
int32_t __cdecl awardEffect(void* raw,const char* id,int32_t duration,uint32_t mode,
    const char* const* types,uint32_t count) {
    auto& c=*static_cast<Context*>(raw);
    if (!valid(id) || !c.house || c.house->IsDefeated || duration<0 || count>256 || (count && !types)) return 0;
    if (!CanGrantEffect(id,duration)) return 0;
    if (mode==YR_AWARD_CHECK) return 1;
    if (c.readonly) return 0;
    // The caller sorts the whitelist once at binding. Production tests only
    // the new product. Existing grants use ordered owner masks below.
    const auto apply=[&](TechnoClass* u) {
        if (!u || u->House!=c.house || !u->IsActive || u->DestructionSettled || u->Strength<=0 || !u->Techno_Type_Class()) return;
        if (count && !std::binary_search(types,types+count,u->Techno_Type_Class()->Name(),
            [](const char* a,const char* b){return _stricmp(a,b)<0;})) return;
        const EffectSubject recipient(u);
        const int targetID=u->Fetch_ID();
        const bool applied=ApplyPhobosEffect(*u,id,duration);
        if (GameTrace::effectEvents)
            std::fprintf(GameTrace::effectEvents,"award %d %d %s %d\n",Frame,targetID,id,applied);
        const auto result=recipient.after(u);
        if (result!=EffectState::Current) {
            if (mode==YR_AWARD_PRODUCED) c.stop(result);
            return;
        }
        if (applied) return;
        const int delay=Battle::UnitRule(YR_B_RULE_AWARD_RETRY,*u,nullptr,30,0,INT32_MAX,duration,mode);
        if (!delay) return;
        // Only a rejected recipient is retried. Successful recipients,
        // including cumulative effects, never see this grant a second time.
        try {
            if (!u->CounterData) u->CounterData=new CounterLedger;
            auto& queue=u->CounterData->queue();
            if (queue.size()>=limit) return;
            CounterJob job{};
            strcpy_s(job.effect,id);
            job.duration=duration;
            job.id=c.house->HeapID;
            job.frame=uint32_t(Frame)+uint32_t(delay);
            queue.emplace(job.frame,job);
        } catch (...) {}
    };
    if (mode==YR_AWARD_PRODUCED && c.kind==YR_CT_PRODUCED) apply(c.unit);
    else if (mode==YR_AWARD_EXISTING && (c.kind==YR_CT_PICK || c.kind==YR_CT_TICK)) {
        for (int i=0;i<Technos.Count();++i) apply(Technos[i]);
    } else return 0;
    return 1;
}
int32_t __cdecl powerLoss(void* raw,int32_t amount,int32_t duration) {
    auto& c=*static_cast<Context*>(raw);
    if (c.readonly || !c.house || c.house->IsDefeated || amount<=0 || duration<0) return 0;
    try {
        auto& h=*c.house;
        if (!h.CounterData) h.CounterData=new CounterLedger;
        auto& b=*h.CounterData;
        const uint32_t end=duration ? uint32_t(Frame)+uint32_t(duration) : 0;
        char key[64];
        sprintf_s(key,"$Outage:%u",end);
        if (b.entries.size()>=limit && !b.entries.contains(key)) return 0;
        auto& grid=b.power();
        auto& row=b.entries[key];
        const int next=int((std::min)(int64_t(INT_MAX),int64_t(row.extra)+amount));
        if (end) grid.expiry[end]=next;
        grid.loss+=next-row.extra;
        row={0.,end,next};
        h.RecalcPower=true;
        return 1;
    } catch (...) {return 0;}
}
void __cdecl notice(void* raw,const wchar_t* text,uint32_t rgb,uint32_t mask) {
    const auto& c=*static_cast<Context*>(raw);
    if (c.readonly || !c.house || !PlayerPtr || !(mask&(c.house==PlayerPtr ? 1u :
        c.house->Is_Ally(PlayerPtr) ? 2u:4u))) return;
    AresBounty::Resource(c.target ? c.target : c.unit,text,rgb);
}
void __cdecl noticeAt(void* raw,const wchar_t* text,uint32_t rgb,uint32_t mask,int32_t recipient,
    int32_t firer,int32_t dx,int32_t dy) {
    auto& c=*static_cast<Context*>(raw);
    auto* owner=account(c,recipient);
    if (c.readonly || !owner || !PlayerPtr) return;
    const unsigned viewer=owner==PlayerPtr ? 1u : owner->Is_Ally(PlayerPtr) ? 2u : 4u;
    // Optional local trace. Never log the amount, object or text of a denied notice.
    if (GameTrace::effectEvents)
        std::fprintf(GameTrace::effectEvents,"income-mask %d %u %u %d\n",int(Frame),mask,viewer,int((mask&viewer)!=0));
    if (!(mask&viewer)) return;
    const auto line=(std::min)(c.rows,63);
    c.rows=line+1;
    if (!firer && c.shot) {
        AresBounty::ResourceAt(c.shot->impact,text,rgb,std::clamp(dx,-8192,8192),std::clamp(dy,-8192,8192)-line*16);
        return;
    }
    const auto* blast=BlastLocation::current;
    if (!firer && blast && blast->victim==c.target &&
        (c.kind==YR_CT_DAMAGE || c.kind==YR_CT_HEAL || c.kind==YR_CT_HIT)) {
        const Cell cell(short(blast->cell&0xffff),short(blast->cell>>16));
        if (Map.In_Radar(cell))
            AresBounty::ResourceAt(Map[cell].Center_Coord(),text,rgb,std::clamp(dx,-8192,8192),std::clamp(dy,-8192,8192)-line*16);
        return;
    }
    AresBounty::Resource(firer && c.unit ? c.unit : c.target ? c.target : c.unit,text,rgb,
        std::clamp(dx,-8192,8192),std::clamp(dy,-8192,8192)-line*16);
}
int32_t __cdecl source_live(void* raw,int32_t id,uint32_t cell,int32_t radius) {
    auto* u=static_cast<Context*>(raw)->unit;
    const auto* entry=id>0 ? TargetTracker.Find_Index(id) : nullptr;
    if (!u || !entry || !entry->Data || !entry->Data->Is_Techno()) return 0;
    auto* source=static_cast<TechnoClass*>(entry->Data);
    if (!source->IsActive || source->IsInLimbo || source->Strength<=0 || source->IsUnderEMP() ||
        source->Ammo==0 || source->CurrentMission==MISSION_MOVE || source->CurrentMission==MISSION_QMOVE ||
        source->CurrentMission==MISSION_STOP || source->DestructionSettled) return 0;
    if (radius==-1) {
        if (!source->CounterData) return 0;
        char key[32];
        std::snprintf(key,sizeof(key),"$Field:%u",cell);
        const auto it=source->CounterData->entries.find(key);
        if (it==source->CounterData->entries.end() || it->second.value<0 || it->second.value>UINT32_MAX) return 0;
        cell=uint32_t(it->second.value);
        radius=it->second.extra;
    }
    if (unsigned(radius)>1024) return 0;
    const auto spot=u->PositionCoord.As_Cell();
    const int dx=int(spot.X)-int(short(cell&0xffff)),dy=int(spot.Y)-int(short(cell>>16));
    return double(dx)*dx+double(dy)*dy<=double(radius)*radius;
}
// Use the victim's existing serialized ledger. The next unit update takes
// the entire batch before firing so nested damage only populates a new batch.
int32_t __cdecl get(void*,int32_t,const char*,YR_CounterValueV1*) noexcept;
int32_t __cdecl put(void*,int32_t,const char*,const YR_CounterValueV1*) noexcept;
int32_t __cdecl edit(void*,uint32_t,uint32_t) noexcept;
static int QueueExpiry(Context& c,const char* name) {
    if (c.kind!=YR_CT_CHARGE || !c.unit || !c.target || !c.writes ||
        !c.target->IsActive || c.target->Strength<=0 || c.target->Fetch_ID()<=0) return 0;
    const int gun=FindWeapon(name);
    if (unsigned(gun)>=unsigned(Weapons.Count()) || !Weapons[gun] || !Weapons[gun]->Bullet) return 0;
    YR_CounterValueV1 head{};
    if (get(&c,YR_CT_UNIT,"$Expiry",&head)<0 || head.extra<0 || head.extra>=4096) return 0;
    char key[32];
    sprintf_s(key,"$Expiry:%d",head.extra++);
    const YR_CounterValueV1 item{0.,uint32_t(c.target->Fetch_ID()),gun};
    // Older providers and unlimited shots do not open an edit for a usage row.
    const bool own=!c.writes->active;
    if (own && !edit(&c,YR_CT_EDIT_BEGIN,0)) return 0;
    const bool ok=put(&c,YR_CT_UNIT,key,&item) && put(&c,YR_CT_UNIT,"$Expiry",&head);
    if (own) edit(&c,ok ? YR_CT_EDIT_COMMIT : YR_CT_EDIT_CANCEL,0);
    return ok;
}
static bool FlushExpiry(TechnoClass& victim) {
    auto& cells=victim.CounterData->entries;
    victim.CounterData->pendingExpiry=false;
    const auto it=cells.find("$Expiry");
    if (it==cells.end()) return true;
    const int count=it->second.extra;
    if (count<=0 || count>4096) {cells.erase(it);return true;}
    std::vector<YR_CounterValueV1> batch;
    try { batch.reserve(count); } catch (...) {victim.CounterData->pendingExpiry=true; return true;}
    cells.erase(it);
    for (int i=0;i<count;++i) {
        char key[32];
        sprintf_s(key,"$Expiry:%d",i);
        const auto row=cells.find(key);
        if (row==cells.end()) continue;
        batch.push_back(row->second);
        cells.erase(row);
    }
    const YR::Common::Combat::Engine::EffectRecipient recipient(&victim);
    for (const auto& shot:batch) {
        const auto* entry=shot.frame && shot.frame<=INT_MAX ? TargetTracker.Find_Index(int(shot.frame)) : nullptr;
        if (!entry || !entry->Data || !entry->Data->Is_Techno() || unsigned(shot.extra)>=unsigned(Weapons.Count())) continue;
        auto* source=static_cast<TechnoClass*>(entry->Data);
        auto* gun=Weapons[shot.extra];
        if (!source->IsActive || source->Strength<=0 || source->DestructionSettled || !gun || !gun->Bullet || !gun->WarheadPtr) continue;
        if (auto* bullet=Create_Bullet(gun->Bullet,&victim,source,gun->Attack,gun->WarheadPtr,gun->MaxSpeed,gun->IsBright)) {
            bullet->Set_Weapon_Type(gun);
            bullet->Limbo();
            bullet->Detonate(victim.PositionCoord);
            bullet->Release();
            // Detonation can spring 606 and leave a registered sinking ship.
            if (!recipient.LiveRecipient(&victim) || victim.IsInLimbo) return false;
        }
    }
    return true;
}
int32_t __cdecl effect(void* raw,uint32_t kind,const char* name,int32_t duration) {
    auto& c=*static_cast<Context*>(raw);
    if (!valid(name) || (c.readonly && !(c.kind==YR_CT_PANEL && duration<0 &&
        (kind==YR_CT_BUILD || kind==YR_CT_GRANT || kind==YR_CT_ACTIVATE ||
            (kind>=YR_CT_PERMIT && kind<=YR_CT_DELIVER_UNIT))))) return 0;
    if (kind==YR_CT_EXPIRE_WEAPON) return QueueExpiry(c,name);
    if (kind==YR_CT_ATTACH || kind==YR_CT_DETACH) {
        if (!c.unit || !c.unit->IsActive || c.unit->Strength<=0) return 0;
        if (kind==YR_CT_DETACH) return c.grant([&] { return RemoveObservation(*c.unit,name,true); });
        return c.grant([&] { return ApplyObservation(*c.unit,name,duration); });
    }
    auto* owner=c.house;
    if (!owner || owner->IsDefeated) return 0;
    if (kind==YR_CT_MISSION_ACCESS) return permission(*owner,name,kind,duration,c.writes);
    const bool missionReward=(kind==YR_CT_PERMIT || kind==YR_CT_PROHIBIT ||
        kind==YR_CT_GRANT || kind==YR_CT_PERMANENT) && (c.kind==YR_CT_KILL || c.kind==YR_CT_LOSS ||
        c.kind==YR_CT_MONEY || c.kind==YR_CT_PRODUCED || c.kind==YR_CT_SUPER);
    if (!missionReward && c.kind!=YR_CT_TICK && c.kind!=YR_CT_PICK && c.kind!=YR_CT_PANEL) return 0;
    if (kind==YR_CT_PERMIT || kind==YR_CT_PROHIBIT) return permission(*owner,name,kind,duration);
    if (kind==YR_CT_DELIVER_UNIT) {
        const auto it=products.find(name);
        if (it==products.end()) return 0;
        const auto& type=*it->second;
        const auto rtti=type.Fetch_RTTI();
        if (rtti!=RTTI_UNITTYPE && rtti!=RTTI_INFANTRYTYPE && rtti!=RTTI_AIRCRAFTTYPE) return 0;
        // Panel draws only consult the owner's active counters. An actual
        // order must also pass the same site, power and dock tests as delivery.
        if (duration<0 && c.kind==YR_CT_PANEL) {
            const auto kind=Airport::Kind(type);
            return owner->FUN_00500910(kind,kind==RTTI_UNITTYPE && type.Naval)>0 ? 1 : 0;
        }
        auto* site=type.Who_Can_Build_Me(true,false,false,owner);
        if (!site || site->House!=owner || !site->IsActive || site->IsInLimbo || !LineJob::Powered(*site) ||
            site->Get_Mission()==MISSION_DECONSTRUCTION || site->Get_Mission()==MISSION_CONSTRUCTION ||
            !LineJob::HasDock(*site,type)) return 0;
        if (duration<0) return 1;
        auto* product=static_cast<TechnoClass*>(type.Create_One_Of(owner));
        if (!product) return 0;
        const bool success=rtti==RTTI_AIRCRAFTTYPE ? LineJob::ReleasePlane(*site,*product) :
            LineJob::ExitNearby(*site,*product);
        if (!success) product->Delete_Me();
        return success;
    }
    const auto base=owner->Get_Base_Center();
    if (kind==YR_CT_BUILD || kind==YR_CT_HIDDEN || kind==YR_CT_UNUSED) {
        auto pos=structures.find(name);
        if (pos==structures.end() || unsigned(pos->second)>=unsigned(BuildingTypes.Count()) ||
            (kind==YR_CT_BUILD && (base==CELL_NONE || !Map.In_Radar(base)))) return 0;
        auto* b=BuildingTypes[pos->second];
        if (!b || _stricmp(b->Name(),name)) return 0;
        if (kind==YR_CT_UNUSED) return owner->Has_Building_Prerequisite(pos->second) ? -1 : 1;
        if (duration<0) return 1;
        if (kind==YR_CT_HIDDEN) return GrantVirtual(*owner,pos->second,duration);
        const Point2D dims(b->Width(),b->Height(true));
        Cell loc=base-Cell(dims.X/2,dims.Y/2);
        const auto speed=b->Speed==SPEED_FLOAT ? SPEED_FLOAT : SPEED_TRACK;
        if (!b->IsCanPlaceAnywhere)
            loc=Map.Nearby_Location(loc,speed,-1,MZONE_NORMAL,false,dims,true,false,false,false,CELL_NONE,false,speed!=SPEED_FLOAT);
        if (loc==CELL_NONE || !Map.In_Radar(loc) || !b->Legal_Placement(loc,owner)) return 0;
        auto* obj=static_cast<BuildingClass*>(b->Create_One_Of(owner));
        if (!obj) return 0;
        obj->QueueMission(MISSION_GUARD,false);
        if (obj->Unlimbo(Map[loc].Center_Coord(),DIR_N)) return 1;
        obj->Delete_Me();
        return 0;
    }
    if (kind!=YR_CT_GRANT && kind!=YR_CT_ACTIVATE && kind!=YR_CT_PERMANENT && kind!=YR_CT_AVAILABLE) return 0;
    auto pos=powers.find(name);
    if (pos==powers.end() || unsigned(pos->second)>=unsigned(owner->SuperWeapon.Count())) return 0;
    auto* sw=owner->SuperWeapon[pos->second];
    if (kind==YR_CT_AVAILABLE) return sw && sw->Class && !_stricmp(sw->Class->Name(),name) && AresSW::Available(*sw);
    if (!sw || !sw->Class || sw->Class->PostClick || _stricmp(sw->Class->Name(),name)) return 0;
    // Two-step and drain weapons must use their ordinary manual targeting
    // path. A missing base or suspension is transient for passive delivery.
    if (kind==YR_CT_ACTIVATE && (sw->Class->PreClick || sw->Class->UseChargeDrain ||
        sw->Class->Type==SUPER_CHRONO_SPHERE || sw->Class->Type==SUPER_CHRONO_WARP)) return 0;
    if (duration>=0 && ((sw->Firing && kind!=YR_CT_GRANT) || sw->Is_Suspended())) return 0;
    const int cap=sw->Class->UseChargeDrain ? -1 : sw->Class->SW.Shots;
    if (cap>=0 && sw->ShotsFired>=cap) return 0;
    if (kind==YR_CT_PERMANENT) {
        if (!sw->Is_Present() && !AresSW::Available(*sw)) return 0;
        if (duration<0) return 1;
        if (!sw->Is_Present()) {
            sw->Grant(false,true,false);
            if (!sw->Is_Present()) return 0;
            sw->Forced_Charge(false);
            if (owner==PlayerPtr && AresSW::Visible(*sw)) Map.Add(RTTI_SPECIAL,pos->second);
        }
        sw->IsOneTime=false;
        sw->NeedsBuilding=false;
        return 1;
    }
    if (duration>=0 && kind==YR_CT_ACTIVATE && (base==CELL_NONE || !Map.In_Radar(base))) return 0;
    const bool present=sw->Is_Present(), ready=sw->Is_Ready();
    if (kind==YR_CT_GRANT && present && (ready || sw->Firing ||
        (sw->Class->UseChargeDrain && sw->ChargeDrainState==SuperClass::FIRESTORM_ON))) {
        // Keep a count behind the already ready shot. Restoration is driven
        // by a successful discharge, not a poll of every house/superweapon.
        try {
            char key[64];
            sprintf_s(key,"$Shots:%d",pos->second);
            auto* b=owner->CounterData;
            int queued=0;
            if (b) {
                const auto it=b->entries.find(key);
                if (it!=b->entries.end()) queued=it->second.extra;
                else if (b->entries.size()>=limit) return 0;
            }
            if (queued==INT_MAX || (cap>=0 && int64_t(sw->ShotsFired)+1+queued>=cap)) return 0;
            if (duration<0) return 1;
            if (!b) owner->CounterData=b=new CounterLedger;
            b->entries[key].extra=queued+1;
            b->queuedUses=true;
            return 1;
        } catch (...) {return 0;}
    }
    if (duration<0) return 1;
    const auto timer=sw->Control;
    const auto stage=sw->OldStage;
    const auto virtualFrame=sw->VirtualFrame;
    const auto granted=sw->WasGranted;
    const auto once=sw->IsOneTime;
    const auto blink=sw->BlinkState;
    const auto title=sw->UIName;
    if (!present) {
        // Grant's return indicates a charging transition, not presence.
        sw->Grant(true,false,false);
        if (!sw->Is_Present()) return 0;
        if (kind==YR_CT_GRANT && owner==PlayerPtr && AresSW::Visible(*sw))
            Map.Add(RTTI_SPECIAL,pos->second);
    }
    if (kind==YR_CT_GRANT) {sw->Forced_Charge(false);return 1;}
    // Ready() also requires a running timer. Preserve a paused manual
    // weapon and a virtual weapon's saved recharge on rejected orders.
    sw->Control.Start();
    sw->Control=0;
    sw->SetReadiness(true);
    if (AresSW::Fire(*sw,base,false)) {
        if (GameTrace::effectEvents)
            std::fprintf(GameTrace::effectEvents,"activate %d %s\n",Frame,name);
        return 1;
    }
    if (!present) {
        sw->Lose();
        sw->OldStage=stage;
        sw->VirtualFrame=virtualFrame;
        sw->WasGranted=granted;
        sw->IsOneTime=once;
        sw->BlinkState=blink;
        sw->UIName=title;
    }
    sw->Control=timer;
    sw->SetReadiness(ready);
    if (GameTrace::effectEvents)
        std::fprintf(GameTrace::effectEvents,"rollback %d %s %d %d %d %d\n",Frame,name,
            int(present),int(sw->Is_Present()),int(ready),int(sw->Is_Ready()));
    return 0;
}
int32_t __cdecl get(void* raw,int32_t index,const char* key,YR_CounterValueV1* out) noexcept {
    auto& c=*static_cast<Context*>(raw);
    auto** address=ledger(c,index);
    if (!out || !address || !valid(key)) return -1;
    auto* book=*address;
    if (!book) return 0;
    const auto it=book->entries.find(key);
    if (it==book->entries.end()) return 0;
    *out=it->second;
    return 1;
}
static int ResolveMeter(TechnoClass& u,const char* name,int scope,double& amount,double& capacity) {
    static uint64_t revision{};
    static const YR_CounterResolveV1* api{};
    auto& mod=GameModule();
    if (revision!=mod.ServiceRevision()) {
        revision=mod.ServiceRevision();
        api=static_cast<const YR_CounterResolveV1*>(mod.FindService(YR_COUNTER_SERVICE,1,sizeof(YR_CounterResolveV1)));
    }
    if (!api || api->base.base.base.base.base.struct_size<sizeof(*api) || !api->resolve) return 0;
    if (!u.Techno_Type_Class() || !u.House || !valid(name)) return -1;
    struct Key {
        TechnoClass* unit; std::string name; int scope;
        bool operator<(const Key& other) const {
            if (unit!=other.unit) return std::less<TechnoClass*>{}(unit,other.unit);
            if (scope!=other.scope) return scope<other.scope;
            return _stricmp(name.c_str(),other.name.c_str())<0;
        }
    };
    using Evaluation=counter_evaluation::Evaluation<Key>;
    static thread_local Evaluation* active=nullptr;
    try {
        const Key key{&u,name,scope};
        auto publish=[&](const counter_evaluation::Result& result) {
            if (result.status>0) {amount=result.value;capacity=result.capacity;}
            return result.status;
        };
        if (active) return publish(active->request(key));
        Evaluation work;
        active=&work;
        struct Guard { Evaluation*& active; ~Guard(){active=nullptr;} } guard{active};
        return publish(work.run(key,[&](const Key& key) -> counter_evaluation::Result {
            auto& actor=*key.unit;
            const auto* type=actor.Techno_Type_Class();
            if (!type || !actor.House) return {};
            Context c{};
            c.unit=&actor;c.house=actor.House;
            c.target=actor.TarCom && actor.TarCom->Is_Techno() ? static_cast<TechnoClass*>(actor.TarCom) : nullptr;
            c.readonly=true;
            c.at[YR_CT_UNIT]=&actor.CounterData;
            c.at[YR_CT_HOUSE]=&actor.House->CounterData;
            YR_CounterEventV1 e{};
            e.struct_size=sizeof(e);e.frame=Frame;e.unit=type->Name();e.unit_type=type->Fetch_ID();
            if (key.scope==YR_CT_SCOPE_UNIT) e.source_fields|=YR_CT_SOURCE_BINDING;
            if (key.scope==YR_CT_SCOPE_STORAGE) {
                if (actor.Fetch_RTTI()==RTTI_INFANTRY) e.source_fields|=YR_CT_SOURCE_INFANTRY;
                else if (actor.Fetch_RTTI()!=RTTI_UNIT || !static_cast<const UnitTypeClass*>(type)->Harvester ||
                    static_cast<const UnitTypeClass*>(type)->Weeder) return {};
            }
            Cargo cargo;
            if (key.scope==YR_CT_SCOPE_STORAGE) {
                Gather(actor,-1,&cargo);
                e.stored=cargo.amounts;
            }
            e.owner=int(actor.House->HeapID);e.health=actor.Strength;e.max_health=type->MaxStrength;
            e.context=&c;e.get=get;e.sample=sample;e.read_source=readSource;e.echo_live=echoLive;
            double value{},cap{};
            const int rc=api->resolve(&e,key.name.c_str(),key.scope,&value,&cap);
            if (!std::isfinite(value) || !std::isfinite(cap)) return {};
            return {rc,value,cap};
        }));
    } catch (...) {return -1;}
}
static const YR_CounterUpdateV1* UpdateAPI() noexcept {
    auto& mod=GameModule();
    static uint64_t revision{};
    static const YR_CounterUpdateV1* api{};
    if (revision!=mod.ServiceRevision()) {
        revision=mod.ServiceRevision();
        const auto* policy=Policy();
        const auto* tail=static_cast<const YR_CounterUpdateV1*>(
            mod.FindService(YR_COUNTER_SERVICE,1,sizeof(YR_CounterUpdateV1)));
        api=tail && policy && policy->struct_size>=sizeof(*tail) && static_cast<const void*>(tail)==policy &&
            tail->type_updates && tail->row_kind && tail->update_both ? tail : nullptr;
    }
    return api;
}
static void trackRow(CounterLedger& ledger,const char* key,int previous,int next) noexcept {
    if (*key!='$') return;
    if (!strcmp(key,"$Expiry")) { ledger.pendingExpiry=next>0; return; }
    const auto* api=UpdateAPI();
    if (!api) { ledger.legacyRows=true; return; }
    const auto kind=api->row_kind(key);
    if (kind==YR_CU_AIRPORT_QUEUE) { ledger.airport=next>0; return; }
    if (kind==YR_CU_OWNER_TYPE) ledger.initializedType=next;
    if ((previous>0)==(next>0) || (kind!=YR_CU_QUEUE && kind!=YR_CU_ECHO_QUEUE)) return;
    auto& count=kind==YR_CU_QUEUE ? ledger.queues : ledger.echoes;
    if (next>0) ++count;
    else if (count) --count;
}
int32_t __cdecl edit(void* raw,uint32_t op,uint32_t missing) noexcept {
    auto& c=*static_cast<Context*>(raw);
    if (op==YR_CT_EDIT_CHECK || op==YR_CT_EDIT_BEGIN) {
        if (missing) {
            const auto* book=c.house ? c.house->CounterData : nullptr;
            if (!c.house || missing>limit || (book && book->entries.size()>limit-missing)) return 0;
        }
        if (op==YR_CT_EDIT_CHECK) return 1;
        if (c.readonly || !c.writes || c.writes->active) return 0;
        c.legacyShot=false;
        c.writes->active=true;
        return 1;
    }
    if (!c.writes || !c.writes->active) return 0;
    if (op==YR_CT_EDIT_CANCEL) {
        c.writes->cancel([&](int role)->auto& { return (*c.at[role])->entries; },
            [&](int role,const char* key,int before,int after) {
                if (role==YR_CT_UNIT || role==YR_CT_TARGET) trackRow(**c.at[role],key,before,after);
            });
        while (c.created) {
            const unsigned role=std::countr_zero(c.created);
            c.created&=c.created-1;
            Clear(*c.at[role]);
        }
    } else if (op==YR_CT_EDIT_COMMIT) {
        // Close the edit before returning to native code. Only the caller
        // of this synchronous launch retains the resulting house-row undo.
        if (c.prepay) c.writes->active=false;
        else c.writes->finish();
        c.created=0;
        // All required rows are now reserved, including the clock and wakeup.
        // The source resolver remains read-only, even through nested aliases.
        if (c.shot) c.shot->commit(c.house);
    } else return 0;
    return 1;
}
int32_t __cdecl put(void* raw,int32_t index,const char* key,const YR_CounterValueV1* in) noexcept {
    auto& c=*static_cast<Context*>(raw);
    if (!in || !valid(key) || !std::isfinite(in->value)) return 0;
    if (c.readonly) {
        if (index==YR_CT_ADVANCE_CLOCK && c.advanceClock) {
            if (*key=='$' || !c.unit || !c.unit->CounterData) return 0;
            auto& rows=c.unit->CounterData->entries;
            const auto found=rows.find(key);
            if (found==rows.end()) return 0;
            auto& row=found->second;
            const uint32_t elapsed=uint32_t(Frame)-row.frame;
            if (elapsed>0x7fffffffu || in->frame==row.frame || in->frame-row.frame>elapsed ||
                in->value<0. || in->value>row.value || in->extra!=row.extra) return 0;
            row.value=in->value;
            row.frame=in->frame;
            c.advanceClock=false;
            return 1;
        }
        if (!c.completion || index!=YR_CT_UNIT) return 0;
        // Tier rows were reserved before attaching. Acknowledge the grant
        // without allocating rows or reopening reads on the invalid event.
        auto& entries=c.completion->entries;
        const auto it=entries.find(key);
        if (it==entries.end()) return 0;
        const int previous=it->second.extra;
        it->second=*in;
        trackRow(*c.completion,key,previous,in->extra);
        return 1;
    }
    auto** address=ledger(c,index);
    if (!address) return 0;
    try {
        auto*& book=*address;
        if (c.legacyShot && index==YR_CT_UNIT) c.writes->active=true;
        // A special launch owns its house rows only. An explicit player
        // destination in a success action belongs to that player.
        auto* writes=c.writes && c.writes->active && (c.kind!=YR_CT_SUPER || index==YR_CT_HOUSE) ?
            c.writes : nullptr;
        if (writes && unsigned(index)>=4) return 0;
        if (!book) {
            book=new CounterLedger;
            if (writes) c.created|=1u<<index;
        }
        const auto before=book->entries.size();
        int previous=0;
        if (!counter_capacity::write(book->entries,key,*in,index,writes,&previous)) return 0;
        if (index==YR_CT_UNIT || index==YR_CT_TARGET) trackRow(*book,key,previous,in->extra);
        if (before!=book->entries.size() && !strncmp(key,"$In:",4)) {
            auto* actor=index==YR_CT_UNIT ? c.unit : index==YR_CT_TARGET ? c.target : nullptr;
            if (actor) actor->Wake_Tactical_Marker();
        }
        return 1;
    } catch (...) { return 0; }
}
int32_t __cdecl cash(void* raw,int32_t index,int32_t delta) noexcept {
    auto& c=*static_cast<Context*>(raw);
    if (index==YR_CT_SETTLEMENT && c.house) {
        if (!delta) return c.house->Available_Money();
        if (c.readonly) return -1;
        const auto next=static_cast<long long>(c.house->Credits)+delta;
        if (next<INT_MIN || next>INT_MAX) return -1;
        c.house->Refund_Money(delta);
        return 1;
    }
    auto* h=account(c,index);
    if (!h || (delta && c.readonly)) return -1;
    const long long next=static_cast<long long>(h->Available_Money())+delta;
    if (next<0 || next>INT_MAX) return -1;
    if (delta>0) h->Refund_Money(delta);
    if (delta<0) h->Spend_Money(-delta);
    return h->Available_Money();
}
}
const YR_CounterPolicyV1* Policy() {
    static uint64_t revision=0;
    static const YR_CounterPolicyV1* api=nullptr;
    auto& mod=GameModule();
    if (revision!=mod.ServiceRevision()) {
        revision=mod.ServiceRevision();
        constexpr auto minimum=offsetof(YR_CounterPolicyV1,instant);
        api=static_cast<const YR_CounterPolicyV1*>(mod.FindService(YR_COUNTER_SERVICE,1,minimum));
        if (api && (api->struct_size<minimum || (api->struct_size>=sizeof(*api) &&
            !mod.FindService(YR_COUNTER_SERVICE,1,sizeof(YR_CounterPolicyV1))))) api=nullptr;
        if (api && api->struct_size>=offsetof(YR_CounterPolicyV1,slots) &&
            !mod.FindService(YR_COUNTER_SERVICE,1,offsetof(YR_CounterPolicyV1,slots))) api=nullptr;
    }
    return api;
}
#include "counter_fields.inc"
// A launcher's temporary absence is observable even for shots waiting
// behind another launcher. Coalesce all withdrawals until the next check.
static uint64_t echoSourceRevision=1;
void InvalidateEchoSources() noexcept { ++echoSourceRevision; }
void BindUpdates(const TechnoTypeClass& type) {
    if (const auto* api=UpdateAPI()) type.CounterUpdates=Filtered |
        (api->row_kind(YR_CT_AIRPORT_KEY)==YR_CU_AIRPORT_QUEUE ? AirportFiltered : 0u) |
        (api->type_updates(type.Name()) & (YR_CU_CONTINUOUS|YR_CU_INITIALIZE|YR_CU_REFLECTION|YR_CU_COMMON_AMMO));
}
bool NeedsAirport(const TechnoClass& unit) {
    const auto* book=unit.CounterData;
    if (!book || !Active(YR_CT_RELOAD)) return false;
    // Older providers do not classify an airport queue. Keep their event path.
    const auto* type=unit.Techno_Type_Class();
    return type && (!(type->CounterUpdates&AirportFiltered) || book->legacyRows || book->airport);
}
static bool NeedsInitial(const TechnoTypeClass& type,const CounterLedger& book,uint32_t flags) {
    return (flags&YR_CU_INITIALIZE) && book.initializedType!=type.Fetch_ID() &&
        (!(flags&YR_CU_COMMON_AMMO) || book.initializedType<0);
}
uint32_t LedgerUpdates(const TechnoTypeClass& type,const CounterLedger* book,uint32_t flags) {
    uint32_t result=book->jobs && !book->jobs->empty() ? Jobs : 0u;
    if (book->fields) result|=Fields;
    if (!(flags&Filtered) || book->legacyRows) return result|(mask&(Supply|Recover));
    if (book->queues || book->pendingExpiry || (book->echoes && (flags&YR_CU_REFLECTION)))
        result|=mask&Recover;
    // Fold first initialization into an already scheduled recovery pass.
    if ((flags&YR_CU_CONTINUOUS) || (!(result&Recover) && NeedsInitial(type,*book,flags)))
        result|=mask&Supply;
    return result;
}
bool Inspect(const TechnoClass& unit,const char* key,YR_CounterValueV1& out) {
    if (!unit.CounterData || !valid(key)) return false;
    auto& values=unit.CounterData->entries;
    const auto it=values.find(key);
    if (it==values.end()) return false;
    out=it->second;
    return true;
}
namespace {
struct Depot {
    YR_OreSupplyV1 rule{};
    int ore=-1;
};
std::map<const BuildingTypeClass*,Depot> depots;
std::set<const BuildingTypeClass*> unloaders;
std::map<int,BuildingClass*> stations;
bool accepts(const BuildingClass& site,const HouseClass& owner,const Depot& supply) {
    return site.IsActive && !site.IsInLimbo && site.Strength>0 && site.House &&
        (supply.rule.public_access || owner.Is_Ally(site.House)) &&
        site.Get_Mission()!=MISSION_DECONSTRUCTION && site.Get_Mission()!=MISSION_CONSTRUCTION &&
        LineJob::Powered(site);
}
int space(UnitClass& truck,int ore,const Cargo* cargo) {
    const int group=cargo ? cargo->groups[ore] : -1;
    if (cargo && unsigned(group)>=4) return 0;
    const double room=cargo ? cargo->capacities[group]-cargo->amounts[group] :
        double(truck.Class->Capacity)-truck.Storage.Get_Total_Amount();
    return room>=1 ? int((std::min)(room,double(INT_MAX))) : 0;
}
YR_CounterValueV1* slot(TechnoClass& unit,const char* key) {
    try {
        if (!unit.CounterData) unit.CounterData=new CounterLedger;
        auto& cells=unit.CounterData->entries;
        if (cells.size()>=limit && !cells.contains(key)) return nullptr;
        return &cells[key];
    } catch (...) {return nullptr;}
}
}
void Reset() {
    fieldWarheads.clear();
    InvalidateEchoSources();
    mask=0; structures.clear(); powers.clear(); products.clear(); plantFilters.clear(); priceBuckets.clear(); superLinks.clear();
    stations.clear(); depots.clear(); unloaders.clear();
}
void BindFactoryPlant(const BuildingTypeClass& t,const YR_SidebarConfigV2& config) {
    BindPlant(t,config);
}
void BindRewardType(const TechnoTypeClass& type) {
    if (valid(type.Name())) products.emplace(type.Name(),&type);
    if (type.Fetch_RTTI()==RTTI_BUILDINGTYPE) Bind(type.Name(),type.Fetch_Heap_ID(),true);
}
void BindProduct(const TechnoTypeClass& type,const YR_SidebarConfigV2& config,YR_EntryExistsV1 has) {
    BindRewardType(type);
    if (type.Fetch_RTTI()==RTTI_UNITTYPE) {
        const auto& vehicle=static_cast<const UnitTypeClass&>(type);
        // Only on initial rule binding. Each named unloading dock vetoes a
        // conflicting supply role, irrespective of type declaration order.
        if (vehicle.Harvester) for (int i=0;i<vehicle.Dock.Count();++i)
            if (vehicle.Dock[i]) unloaders.insert(vehicle.Dock[i]);
        return;
    }
    if (type.Fetch_RTTI()!=RTTI_BUILDINGTYPE) return;
    const auto& b=static_cast<const BuildingTypeClass&>(type);
    if (!b.IsDockUnload || b.IsRefinery || b.IsWeeder || b.IsHospital || b.IsArmory || b.IsHelipad ||
        b.IsCanUnitRepair || b.IsCanUnitReload || b.Grinding || b.UnitAbsorb || b.InfantryAbsorb ||
        b.CanBeOccupied) return;
    const auto* api=static_cast<const YR_CounterMiningV1*>(
        GameModule().FindService(YR_COUNTER_SERVICE,1,sizeof(YR_CounterMiningV1)));
    Depot site;
    auto& r=site.rule;
    r.struct_size=sizeof(r);
    if (!api || api->base.base.base.struct_size<sizeof(*api) || !api->supply_rule ||
        !api->supply_rule(&config,has,type.Name(),&r) ||
        r.struct_size<sizeof(r) || !valid(r.ore) || r.amount<=0 || r.frames<=0 || !r.stock) return;
    // Native storage has precisely four ore indices; resolve once per type.
    for (int i=0;i<4 && i<Tiberiums.Count();++i) if (Tiberiums[i] && !_stricmp(Tiberiums[i]->Name(),r.ore)) {
        site.ore=i;
        depots.insert_or_assign(&b,site);
        break;
    }
}
bool IsStation(const BuildingClass& b) {
    return !depots.empty() && depots.contains(b.Class) && !unloaders.contains(b.Class);
}
void TrackStation(BuildingClass& b) {stations.insert_or_assign(b.Fetch_ID(),&b);}
void DropStation(const BuildingClass& b) {stations.erase(b.Fetch_ID());}
void ClearStations() {stations.clear();}
namespace {
InfantryClass* WaitingMiner(int id,int receiver) {
    const auto* pin=id>0 ? TargetTracker.Find_Index(id) : nullptr;
    if (!pin || !pin->Data || pin->Data->Fetch_RTTI()!=RTTI_INFANTRY) return nullptr;
    auto* miner=static_cast<InfantryClass*>(pin->Data);
    YR_CounterValueV1 marker{};
    return miner->IsInLimbo && miner->Strength>0 && Inspect(*miner,"$MineWait",marker) &&
        marker.extra==receiver ? miner : nullptr;
}
}
TechnoClass* PreviousDock(const InfantryClass& miner) {
    YR_CounterValueV1 v{};
    if (!Inspect(miner,"$MineDock",v) || v.extra<=0) return nullptr;
    const auto* pin=TargetTracker.Find_Index(v.extra);
    return pin && pin->Data && pin->Data->Is_Techno() ? static_cast<TechnoClass*>(pin->Data) : nullptr;
}
bool WaitInDock(InfantryClass& miner,TechnoClass& dock,int frames) {
    if (miner.IsInLimbo || miner.Storage.Get_Total_Amount()>0 ||
        miner.Fetch_ID()<=0 || dock.Fetch_ID()<=0 || !dock.IsActive || dock.IsInLimbo) return false;
    if (auto* dest=slot(miner,"$MineDock")) dest->extra=dock.Fetch_ID();
    if (frames<=0) return false;
    try {
        if (!dock.CounterData) dock.CounterData=new CounterLedger;
        auto& queue=dock.CounterData->queue();
        if (queue.size()>=limit) return false;
        auto* marker=slot(miner,"$MineWait");
        if (!marker) return false;
        CounterJob job{};
        job.id=miner.Fetch_ID();job.frame=uint32_t(Frame)+uint32_t(frames);
        auto pos=queue.emplace(job.frame,job);
        marker->extra=dock.Fetch_ID();
        if (miner.Limbo()) return true;
        marker->extra=0;
        queue.erase(pos);
    } catch (...) {}
    return false;
}
void MoveDock(TechnoClass& from,TechnoClass& to) {
    if (&from==&to || !from.CounterData || !from.CounterData->jobs) return;
    auto& current=*from.CounterData->jobs;
    // A slave manager handoff is the only time the waiting list moves.
    // Transfer the affected nodes without recreating their deadlines.
    for (auto it=current.begin();it!=current.end();) {
        auto entry=it++;
        if (entry->second.effect[0]) continue;
        auto* miner=WaitingMiner(entry->second.id,from.Fetch_ID());
        if (!miner) {current.erase(entry);continue;}
        if (!to.CounterData) to.CounterData=new CounterLedger;
        auto& queue=to.CounterData->queue();
        if (queue.size()>=limit) continue;
        miner->CounterData->entries.at("$MineWait").extra=to.Fetch_ID();
        if (auto* dest=slot(*miner,"$MineDock")) dest->extra=to.Fetch_ID();
        queue.insert(current.extract(entry));
    }
}
void CloseDock(TechnoClass& dock) {
    if (!dock.CounterData || !dock.CounterData->jobs) return;
    auto queue=std::move(dock.CounterData->jobs);
    // At destruction each waiting miner must be retired once. Limbo
    // recipients cannot be left in the world without an exit owner.
    for (const auto& [frame,job]:*queue) if (!job.effect[0])
        if (auto* miner=WaitingMiner(job.id,dock.Fetch_ID())) miner->Delete_Me();
}
void CancelPendingAwards(TechnoClass& host) {
    // Once per ownership change, only the transferred object's pending
    // jobs. Deadlines mix effects and miner exits, with no kind index.
    // Checking the current owner at expiry misses capture and recapture.
    auto* book=host.CounterData;
    if (!book || !book->jobs) return;
    auto& queue=*book->jobs;
    for (auto it=queue.begin();it!=queue.end();) {
        if (it->second.effect[0]) {
            if (GameTrace::effectEvents)
                std::fprintf(GameTrace::effectEvents,"revoke %d %d %s\n",Frame,host.Fetch_ID(),it->second.effect);
            it=queue.erase(it);
        }
        else ++it;
    }
}
static EffectState UpdatePending(TechnoClass& host) {
    auto* book=host.CounterData;
    if (!book || !book->jobs || host.IsInLimbo || !host.IsActive || host.Strength<=0) return EffectState::Current;
    auto& queue=*book->jobs;
    // One earliest-deadline check on a host with waiting recipients.
    // Miner exits keep their original cadence. Only failed effects may reschedule.
    while (!queue.empty() && queue.begin()->first<=uint32_t(Frame)) {
        auto node=queue.extract(queue.begin());
        auto& job=node.mapped();
        int delay=TICKS_PER_SECOND;
        auto state=EffectState::Current;
        if (job.effect[0]) {
            if (!host.House || host.House->HeapID!=job.id || host.House->IsDefeated ||
                host.DestructionSettled) continue;
            const EffectSubject recipient(&host);
            const int hostID=host.Fetch_ID();
            const bool applied=ApplyPhobosEffect(host,job.effect,job.duration);
            if (GameTrace::effectEvents)
                std::fprintf(GameTrace::effectEvents,"retry %d %d %s %d\n",Frame,hostID,job.effect,applied);
            const auto result=recipient.after(&host);
            if (result==EffectState::Lost) return result;
            if (host.CounterData!=book || book->jobs.get()!=&queue) return EffectState::Changed;
            if (result==EffectState::Changed) {
                if (queue.empty()) book->jobs.reset();
                return result;
            }
            if (applied || !host.House || host.House->HeapID!=job.id || host.House->IsDefeated) continue;
            B2::OverrideChoice(YR_B2_EFFECT_RETRY,host.Fetch_ID(),job.duration,1,TICKS_PER_SECOND,
                0,INT_MAX,delay);
            if (!delay) continue;
        } else {
            auto* miner=WaitingMiner(job.id,host.Fetch_ID());
            if (!miner) continue;
            const auto origin=host.Get_Cell();
            const Cell exit=Map.Nearby_Location(origin,SPEED_FOOT,-1,miner->Class->MZone);
            if (exit!=CELL_NONE && Map.In_Radar(exit)) {
                const auto pos=Map.Closest_Free_Spot(Map[exit].Center_Coord(),false);
                if (pos!=COORD_NONE && pos!=CELL_CENTER_COORD) {
                    // Entering the map can grant an effect. A shared 606
                    // trigger can close the dock while this job is extracted.
                    const EffectSubject dock(&host);
                    const YR::Common::Combat::Engine::Identity worker(miner);
                    const bool placed=miner->Unlimbo(pos,DIR_N);
                    const bool live=worker.Matches(miner) && miner->Strength>0 && !miner->DestructionSettled;
                    if (placed && live && miner->IsActive && !miner->IsInLimbo) {
                        if (miner->CounterData) miner->CounterData->entries.erase("$MineWait");
                        miner->Assign_Target(nullptr);
                        miner->QueueMission(MISSION_HARVEST,false);
                        miner->Commence();
                    }
                    state=dock.after(&host);
                    if (state==EffectState::Lost || host.CounterData!=book || book->jobs.get()!=&queue) {
                        if (!placed && live && WaitingMiner(job.id,dock.identity.id)==miner) miner->Delete_Me();
                        return state==EffectState::Lost ? state : EffectState::Changed;
                    }
                    if (placed || !live) {
                        if (state==EffectState::Changed) return state;
                        continue;
                    }
                }
            }
        }
        // The queue is ordered by absolute unsigned deadlines. A wrapped
        // key would immediately re-enter this loop in the current frame.
        const uint32_t remaining=UINT32_MAX-uint32_t(Frame);
        node.key()=job.frame=remaining ? uint32_t(Frame)+(std::min)(uint32_t(delay),remaining) : 0;
        queue.insert(std::move(node));
        // Retain a failed exit, but leave any other jobs to the changed dock.
        if (!remaining || state==EffectState::Changed) return state;
    }
    if (queue.empty()) book->jobs.reset();
    return EffectState::Current;
}

OreRun LoadFromStation(UnitClass& truck,int radius,bool weighted) {
    if (stations.empty() || truck.NavCom || !truck.House || !RulesActive() || !Policy()) return OreRun::Native;
    const auto here=truck.Get_Cell();
    const int owner=truck.House->HeapID;
    YR_CounterValueV1 visit{},stamp{};
    const bool loading=Inspect(truck,"$OreTrip",visit) && visit.extra==owner &&
        Inspect(truck,"$OreStart",stamp) && stamp.extra==truck.CurrentMissionStartTime;
    const auto supply=[&](BuildingClass& b,const Depot& site) {
        // Match native RADIO_BACKUP_NOW. Do not start the loading clock
        // while still approaching or turning to the art-defined dock angle.
        const auto direction=static_cast<Dir256>(b.Class->DockUnloadFacing*8);
        if (truck.IsRotating || truck.Locomotion->Is_Moving()) return OreRun::Waiting;
        if (truck.PrimaryFacing.Current().As_Dir256()!=direction) {
            DirType facing(direction);
            truck.Locomotion->Do_Turn((DirStruct &)facing);
            return OreRun::Waiting;
        }
        auto* route=slot(truck,"$OreTrip");
        auto* start=slot(truck,"$OreStart");
        if (!route || !start) return OreRun::Native;
        const auto& cfg=site.rule;
        const int id=b.Fetch_ID();
        if (!loading || visit.value!=id) {
            *start={0.,0,truck.CurrentMissionStartTime};
            *route={double(id),uint32_t(Frame),owner};
            if (cfg.play_anim) b.PlayNthAnim(BANIM_PRODUCTION,false,false,0);
            return OreRun::Waiting;
        }
        if (uint32_t(Frame)-route->frame<unsigned(cfg.frames)) return OreRun::Waiting;
        auto* stock=cfg.stock>0 ? slot(b,"$OreStock") : nullptr;
        if (cfg.stock>0 && !stock) return OreRun::Native;
        if (stock && !stock->frame) *stock={0.,1,cfg.stock};
        if (stock && stock->extra<=0) {
            *route={};
            return truck.Storage.Get_Total_Amount()>0 ? OreRun::Return : OreRun::Native;
        }
        Cargo cargo;
        const bool split=Gather(truck,-1,&cargo)>=0;
        const int room=space(truck,site.ore,split ? &cargo : nullptr);
        const int take=(std::min)({room,cfg.amount,stock ? stock->extra : INT_MAX});
        route->frame=Frame;
        if (!take) return OreRun::Waiting; // AllFull deliberately waits for this channel.
        const float prior=truck.Storage.Get_Amount(site.ore);
        // Native storage is binary32. Use the rounded increment actually
        // representable at this magnitude. Never consume stock if adding a
        // unit would round back to the original value or overfill the bay.
        float increment=float(take);
        float next=prior+increment;
        const double tolerance=1.e-6;
        if (double(next)-prior>double(take)+tolerance) {
            next=std::nextafter(next,prior);
            increment=next-prior;
        }
        const auto amount=double(prior+increment)-prior;
        if (!std::isfinite(amount) || amount<1.-tolerance || amount>double(take)+tolerance ||
            std::abs(amount-std::round(amount))>tolerance) return OreRun::Waiting;
        const int units=int(std::round(amount));
        truck.Storage.Increase_Amount(increment,site.ore);
        if (stock) stock->extra-=units;
        if (truck.Tiberium_Load()>=1. || (stock && !stock->extra)) {
            *route={};
            if (!stock || stock->extra) truck.Assign_Archive_Target(&Map[here]);
            return OreRun::Return;
        }
        if (cfg.play_anim) b.PlayNthAnim(BANIM_PRODUCTION,false,false,0);
        return OreRun::Waiting;
    };
    if (loading && visit.value>0 && visit.value<=INT_MAX) {
        const auto hit=stations.find(int(visit.value));
        if (hit!=stations.end()) {
            auto* b=hit->second;
            const auto& site=depots.at(b->Class);
            if (accepts(*b,*truck.House,site) && here==b->Docking_Coord(&truck).As_Cell())
                return supply(*b,site);
        }
    }
    // Search only when the native mission needs a new destination. The ore
    // and dock are compared once. Loading ticks instead use the ID lookup.
    const Cell tile=truck.ScanForTiberium(radius,weighted);
    if (tile==here) return OreRun::MineHere;
    const auto distance=[&](Cell p) {
        const int64_t x=int(p.X)-int(here.X),y=int(p.Y)-int(here.Y);
        return x*x+y*y;
    };
    auto best=tile==CELL_NONE ? int64_t(radius)*radius+1 : distance(tile);
    BuildingClass* chosen=nullptr;
    Cell dock=CELL_NONE;
    BuildingClass* busy=nullptr;
    auto queueDistance=best;
    Cargo cargo;
    const bool split=Gather(truck,-1,&cargo)>=0;
    // All public stations, including other owners, can compete on distance.
    // BuildingIndex maintains just those candidates on presence changes.
    for (const auto& [id,b]:stations) {
        const auto& site=depots.at(b->Class);
        if (!accepts(*b,*truck.House,site) || !space(truck,site.ore,split ? &cargo : nullptr)) continue;
        YR_CounterValueV1 stock{};
        if (site.rule.stock>0 && Inspect(*b,"$OreStock",stock) && stock.frame && stock.extra<=0) continue;
        const auto dest=b->Docking_Coord(&truck).As_Cell();
        const auto d=distance(dest);
        if (d>=best || !Map.In_Radar(dest) ||
            !Map.Is_Same_Cell_Zone(here,dest,truck.Class->MZone,truck.Is_Moving_Onto_Bridge(),false,false)) continue;
        auto* other=Map[dest].Cell_Unit(false);
        if (other && other!=&truck) {
            if (d<queueDistance) {busy=b;queueDistance=d;}
            continue;
        }
        chosen=b; dock=dest; best=d;
    }
    if (chosen && here==dock) return supply(*chosen,depots.at(chosen->Class));
    if (chosen || tile!=CELL_NONE) {
        truck.Assign_Destination(&Map[chosen ? dock : tile],true);
        return OreRun::Waiting;
    }
    if (!busy) return OreRun::NoOre;
    // With no unoccupied source, follow the refinery's art-defined queue
    // entrance. Re-evaluate availability once per second while waiting.
    if (queueDistance>9) {
        const Cell center(busy->Get_Coord());
        const auto x=int64_t(center.X)+busy->Class->QueueingCell.X;
        const auto y=int64_t(center.Y)+busy->Class->QueueingCell.Y;
        if (x>=0 && y>=0 && x<=SHRT_MAX && y<=SHRT_MAX) {
            const Cell entrance{short(x),short(y)};
            if (Map.In_Radar(entrance) && distance(entrance)>2) {
                const auto dest=Map.Nearby_Location(entrance,SPEED_WHEEL);
                if (dest!=CELL_NONE && dest!=here && Map.In_Radar(dest) &&
                    Map.Is_Same_Cell_Zone(here,dest,truck.Class->MZone,truck.Is_Moving_Onto_Bridge(),false,false))
                    truck.Assign_Destination(&Map[dest],true);
            }
        }
    }
    return OreRun::Retry;
}
int Permission(const HouseClass& owner,const TechnoTypeClass& type) {
    const auto* b=owner.CounterData;
    if (!b || !b->access || (!RulesActive() && !SyncedRulesActive())) return 0;
    char key[64];
    if (!permitKey(type.Name(),key)) return 0;
    const auto it=b->entries.find(key);
    if (it==b->entries.end()) return 0;
    const auto& v=it->second;
    if (v.value>double(Frame)) return -1;
    return v.extra>0 || v.frame>uint32_t(Frame) ? 1 : 0;
}
void RestoreQueuedUse(SuperClass& sw) {
    auto* b=sw.House ? sw.House->CounterData : nullptr;
    if (!b || !b->queuedUses || !sw.Class || sw.House->IsDefeated || (!RulesActive() && !SyncedRulesActive())) return;
    const int index=sw.Class->HeapID;
    char key[64];
    sprintf_s(key,"$Shots:%d",index);
    const auto it=b->entries.find(key);
    if (it==b->entries.end() || it->second.extra<=0) return;
    if (!sw.Is_Present()) {
        sw.Grant(true,false,false);
        if (!sw.Is_Present()) return;
        if (sw.House==PlayerPtr && AresSW::Visible(sw)) Map.Add(RTTI_SPECIAL,index);
    }
    sw.Forced_Charge(false);
    if (!--it->second.extra) b->entries.erase(it);
}
template<class Visitor>
static bool VisitVirtualSupers(const HouseClass& owner,Visitor visit) {
    const auto* b=owner.CounterData;
    if (!b || !b->hiddenTypes || owner.IsDefeated || !RulesActive()) return false;
    // One entry per delivered type, rebuilt in the existing load pass.
    // Recalc needs all slots. A Self launch without a real site stops at the
    // first matching virtual slot instead of allocating a full provider table.
    for (const int index:*b->hiddenTypes) {
        if (unsigned(index)>=unsigned(BuildingTypes.Count()) || !BuildingTypes[index]) continue;
        const auto* type=BuildingTypes[index];
        if (visit(type->SuperWeapon) || visit(type->SuperWeapon2)) return true;
        for (int i=0;i<type->ExtraSupers.Count();++i) if (visit(type->ExtraSupers[i])) return true;
    }
    return false;
}
void VirtualProviders(const HouseClass& owner,unsigned char* states,int count) {
    VisitVirtualSupers(owner,[&](int id) {
        if (unsigned(id)<unsigned(count)) states[id]=2;
        return false;
    });
}
bool VirtualProvider(const HouseClass& owner,int super) {
    return super>=0 && VisitVirtualSupers(owner,[super](int id) { return id==super; });
}
void GridAdjustment(const HouseClass& owner,long long& output,long long& load) {
    const auto* b=owner.CounterData;
    if (!b || !b->grid || owner.IsDefeated || !RulesActive()) return;
    output+=b->grid->generated-b->grid->loss;
    load+=b->grid->drain;
}
int VirtualCount(const HouseClass& owner,int type) {
    const auto* b=owner.CounterData;
    if (!b || !b->hiddenTypes || owner.IsDefeated || !RulesActive()) return 0;
    char key[64];
    sprintf_s(key,"$Virtual:%d",type);
    const auto it=b->entries.find(key);
    return it==b->entries.end() ? 0 : it->second.extra;
}
int VirtualFactoryCount(const HouseClass& owner,RTTIType type,bool naval) {
    const auto* b=owner.CounterData;
    return !owner.IsDefeated && RulesActive() && b && b->hiddenProduction ?
        b->hiddenProduction->Count(type,naval) : 0;
}
static const HiddenDelivery::Production* Support(const HouseClass& owner) {
    const auto* b=owner.CounterData;
    return b && b->hiddenProduction && !owner.IsDefeated && RulesActive() ? b->hiddenProduction.get() : nullptr;
}
int SpeedFactories(const HouseClass& owner,RTTIType type,bool naval) {
    const int real=BuildingIndex::BonusFactories(&owner,type,naval,owner.FUN_00500910(type,naval));
    const auto* p=Support(owner);
    const int slot=HiddenDelivery::Production::Slot(type,naval);
    if (!p || real<=0 || slot<0) return real;
    const auto extra=[&](int i) { return p->factories[i]-p->excluded[i]; };
    const int64_t total=real+(slot<2 ? extra(slot) : extra(slot&~1)+extra(slot|1));
    return total>INT_MAX ? INT_MAX : int(total);
}
static bool GridOnline(const HouseClass& owner) {
    return owner.Power_Fraction()>=1. && !int(owner.PowerBlackoutTimer);
}
int VirtualPurifierCount(const HouseClass& owner,int deployed) {
    const auto* p=Support(owner);
    return p ? p->Purifiers(deployed,!p->poweredPurifiers || GridOnline(owner)) : deployed;
}
int LocalHealingSources(const HouseClass& owner,bool infantry,int deployed) {
    const auto* p=Support(owner);
    return p ? p->Healing(infantry,deployed) : deployed;
}
int HealingSources(const HouseClass& owner,bool infantry,int deployed) {
    return RuleViews::HealingLimit(owner,infantry,LocalHealingSources(owner,infantry,deployed));
}
void VirtualBudget(const HouseClass& owner,long long& supply,long long& load) {
    if (const auto* p=Support(owner)) {
        supply+=p->aiSupply;
        load+=p->aiLoad;
    }
}
bool HiddenRadar(const HouseClass& owner,bool satellite) {
    const auto* p=Support(owner);
    if (!p) return false;
    if (satellite && p->independentSatellites>0) return true;
    return (satellite ? p->satellites : p->radars)>0 && GridOnline(owner);
}
float HiddenCost(const HouseClass& owner,const TechnoTypeClass& type,float native) {
    const auto* p=Support(owner);
    if (!p) return native;
    const auto factor=[&](const HiddenDelivery::Production::Discounts& d) {
        switch (type.Fetch_RTTI()) {
            case RTTI_INFANTRYTYPE: return d.infantry;
            case RTTI_UNITTYPE: return d.units;
            case RTTI_AIRCRAFTTYPE: return d.aircraft;
            case RTTI_BUILDINGTYPE: return static_cast<const BuildingTypeClass&>(type).BuildCat==5 ? d.defenses : d.buildings;
            default: return 1.;
        }
    };
    const HiddenDelivery::Production::Pair* specific=nullptr;
    if (!p->specific.empty()) {
        const auto it=priceBuckets.find(type.Name());
        if (it!=priceBuckets.end() && it->second<p->specific.size()) specific=&p->specific[it->second];
    }
    const double scale=factor(specific ? specific->standard : p->standard)*
        (p->hasPoweredPlant && GridOnline(owner) ? factor(specific ? specific->powered : p->powered) : 1.);
    return std::isfinite(scale) ? float(native*scale) : native;
}
float ProductionCost(const HouseClass& owner,const TechnoTypeClass& type,float native) {
    const auto* p=Support(owner);
    // Filtered ledgers already include physical plants. Never apply the
    // precomputed vanilla multiplier a second time (it may even be zero).
    if (p && p->includesPhysical) return HiddenCost(owner,type,1.f);
    return HiddenCost(owner,type,TechnoPolicy::FactoryPlantCostMultiplier(owner,type,native));
}
static void ChangeSupport(HiddenDelivery::Production& p,const BuildingTypeClass& t,int count) {
    p.Change(t.ToBuild,t.Naval,t.Requirements.AllPlans,count,t.OrePurifier);
    if (const int slot=p.Slot(t.ToBuild,t.Naval); slot>=0) {
        const auto* view=RuleViews::Type(&t);
        if (view && (view->factory_rules.present&2u) && view->factory_rules.exclude_from_multiple_factory_bonus)
            p.excluded[slot]+=count;
    }
    if (t.OrePurifier && TechnoFlag(&t,PH_ORE_PURIFIER_POWERED)) p.poweredPurifiers+=count;
    p.infantryHeal+=int64_t(count)*t.InfantryGainSelfHeal;
    p.unitHeal+=int64_t(count)*t.UnitsGainSelfHeal;
    if (t.IsRadar) p.radars+=count;
    if (t.SpySat) p.satellites+=count;
    if (const auto* s=RuleViews::SiteFor(&t)) {
        if (t.SpySat && s->satellite==0) p.independentSatellites+=count;
        if (s->customAI && s->aiPower!=t.Power-t.Drain) {
            p.aiSupply+=int64_t(count)*((std::max)(0LL,1LL*s->aiPower)-t.Power);
            p.aiLoad+=int64_t(count)*((std::max)(0LL,-1LL*s->aiPower)-t.Drain);
        }
    }
}
static void Discounts(HiddenDelivery::Production& p,const BuildingTypeClass& t,int count) {
    const auto it=plantFilters.find(t.HeapID);
    const auto* filter=it==plantFilters.end() ? nullptr : &it->second;
    if (filter) if (auto* api=RuleViews::BuildingService()) count=api->copies(count,filter->limit);
    if (!count) return;
    const bool powered=TechnoFlag(&t,PH_FACTORY_PLANT_POWERED);
    p.hasPoweredPlant|=powered;
    HiddenDelivery::Production::Discounts d;
    d.infantry*=std::pow(double(t.InfantryCostBonus),count);
    d.units*=std::pow(double(t.UnitsCostBonus),count);
    d.aircraft*=std::pow(double(t.AircraftCostBonus),count);
    d.buildings*=std::pow(double(t.BuildingsCostBonus),count);
    d.defenses*=std::pow(double(t.DefensesCostBonus),count);
    auto merge=[&](auto& dest) {
        dest.infantry*=d.infantry; dest.units*=d.units; dest.aircraft*=d.aircraft;
        dest.buildings*=d.buildings; dest.defenses*=d.defenses;
    };
    if (!filter || filter->allow.empty()) merge(powered ? p.powered : p.standard);
    // Grant, revocation and restore only. Recompute exceptions from distinct
    // active plant types so the sidebar never scans plants or product lists.
    for (size_t i=0;i<p.specific.size();++i)
        if (!filter || filter->applies(i)) merge(powered ? p.specific[i].powered : p.specific[i].standard);
}
// Ordinary prices keep the native multiplier. When filters exist, a physical
// and a delivered copy of the same type share one cap. Rebuild on roster,
// local-power or delivery changes, never on sidebar/production queries.
static void UpdateDiscounts(HouseClass& owner,CounterLedger& b) {
    auto& p=*b.hiddenProduction;
    p.standard={}; p.powered={}; p.hasPoweredPlant=false;
    p.specific.assign(priceBuckets.size(),HiddenDelivery::Production::Pair{});
    p.includesPhysical=!plantFilters.empty() && owner.FactoryPlants.Count()>0;
    std::map<int,int> counts;
    if (p.includesPhysical) {
        for (int i=0;i<owner.FactoryPlants.Count();++i) {
            const auto* plant=owner.FactoryPlants[i];
            if (!plant || !plant->Class || plant->House!=&owner) continue;
            if (TechnoFlag(plant->Class,PH_FACTORY_PLANT_POWERED) &&
                (!plant->IsPoweredOn || !plant->IsPowerOnline())) continue;
            ++counts[plant->Class->HeapID];
        }
    }
    if (b.hiddenTypes) for (int id:*b.hiddenTypes) {
        if (unsigned(id)>=unsigned(BuildingTypes.Count())) continue;
        const auto* plant=BuildingTypes[id];
        if (!plant || !plant->FactoryPlant) continue;
        char key[64];
        sprintf_s(key,"$Virtual:%d",id);
        const auto row=b.entries.find(key);
        if (row==b.entries.end() || row->second.extra<=0) continue;
        auto& n=counts[id];
        n+= (std::min)(INT_MAX-n,row->second.extra);
    }
    for (auto [id,n]:counts)
        if (unsigned(id)<unsigned(BuildingTypes.Count()) && BuildingTypes[id])
            Discounts(p,*BuildingTypes[id],n);
}
void PlantRosterChanged(HouseClass& owner) {
    if (plantFilters.empty() || !RulesActive()) return;
    if (!owner.FactoryPlants.Count() && (!owner.CounterData || !owner.CounterData->hiddenProduction)) return;
    if (!owner.CounterData) owner.CounterData=new CounterLedger;
    auto& b=*owner.CounterData;
    if (!b.hiddenProduction) b.hiddenProduction=std::make_unique<HiddenDelivery::Production>();
    UpdateDiscounts(owner,b);
}
void RebuildVirtualProduction(HouseClass& owner) {
    auto* b=owner.CounterData;
    if (!b) { PlantRosterChanged(owner); return; }
    std::unique_ptr<HiddenDelivery::Production> rebuilt;
    // Reference restoration only, this house's delivered types, in the existing house pass.
    // Type definitions are not consumed during ledger deserialization or global object scans.
    if (b->hiddenTypes) for (int type:*b->hiddenTypes) {
        if (unsigned(type)>=unsigned(BuildingTypes.Count()) || !BuildingTypes[type]) continue;
        const auto& definition=*BuildingTypes[type];
        if (HiddenDelivery::Production::Slot(definition.ToBuild,definition.Naval)<0 &&
            !definition.Requirements.AllPlans && !definition.OrePurifier && !definition.IsRadar &&
            !definition.SpySat && !definition.FactoryPlant && !definition.InfantryGainSelfHeal && !definition.UnitsGainSelfHeal &&
            !CounterLedger::budgetOverride(definition)) continue;
        char key[64];
        sprintf_s(key,"$Virtual:%d",type);
        const auto total=b->entries.find(key);
        if (total==b->entries.end() || total->second.extra<=0) continue;
        if (!rebuilt) rebuilt=std::make_unique<HiddenDelivery::Production>();
        ChangeSupport(*rebuilt,definition,total->second.extra);
    }
    b->hiddenProduction=std::move(rebuilt);
    if (b->hiddenProduction) UpdateDiscounts(owner,*b);
    else PlantRosterChanged(owner);
}
unsigned VirtualFactoryPlans(const HouseClass& owner,RTTIType type,bool naval) {
    const auto* b=owner.CounterData;
    const int country=owner.Class ? int(owner.Class->House) : -1;
    return !owner.IsDefeated && RulesActive() && unsigned(country)<32 && b && b->hiddenProduction &&
        b->hiddenProduction->Plans(type,naval) ? 1u<<country : 0u;
}
bool VirtualBoon(const HouseClass& owner,const TechnoTypeClass& type) {
    const auto* b=owner.CounterData;
    return b && b->hiddenOrder && b->hiddenOrder->boons.contains({int(type.Fetch_RTTI()),type.Fetch_Heap_ID()});
}
static void VanishKey(char (&key)[64],int type,int group,uint32_t due) {
    sprintf_s(key,"$Vanish:%d:%d:%08X",type,group,due);
}
void VirtualCRC(const HouseClass& owner,CRCEngine& crc) {
    const auto* b=owner.CounterData;
    const auto* order=b ? b->hiddenOrder.get() : nullptr;
    crc(order ? int(order->size) : 0);
    // CRC runs only: order and individual boons affect which grant LimboKill removes.
    // Derived boon counts are rebuilt by Add in the existing one-time load pass.
    if (order) for (const auto& [group,runs]:order->groups) for (const auto& run:runs) {
        crc(run.type); crc(run.group); crc(run.count);
        crc(run.boonKind); crc(run.boonType); crc(run.target);
    }
    // Same FIFO counts with different expiry times can diverge on the next tick.
    if (b && b->vanish) for (const auto& [due,type,group]:*b->vanish) {
        char key[64]; VanishKey(key,type,group,due);
        const auto item=b->entries.find(key);
        crc(int(due)); crc(type); crc(group); crc(item==b->entries.end() ? 0 : item->second.extra);
    }
}
static bool GrantTimed(CounterLedger& b,const BuildingTypeClass& definition,int type,int group,int kind,int boon) {
    const int delay=Units::VirtualVanishDelay(definition);
    const auto grant=[&] {
        return HiddenDelivery::Grant(b,type,group,definition.Power,definition.Drain,kind,boon);
    };
    if (delay<=0) return grant();
    const uint32_t due=uint32_t(Frame)+uint32_t(delay);
    char key[64]; VanishKey(key,type,group,due);
    if (!b.vanish) b.vanish=std::make_unique<VanishIndex>();
    const auto [it,inserted]=b.entries.try_emplace(key,YR_CounterValueV1{0.,due,0});
    if (inserted) {
        try { b.vanish->emplace(due,type,group); }
        catch (...) { b.entries.erase(it); throw; }
    }
    if (grant()) {
        ++it->second.extra;
        return true;
    }
    if (inserted) {
        b.vanish->erase({due,type,group});
        b.entries.erase(it);
    }
    return false;
}
int GrantVirtual(HouseClass& h,int type,int group) {
    if (!RulesActive() || h.IsDefeated || unsigned(type)>=unsigned(BuildingTypes.Count()) ||
        !BuildingTypes[type]) return 0;
    try {
        if (VirtualLimitReached(h,*BuildingTypes[type])) return 1;
        if (!h.CounterData) h.CounterData=new CounterLedger;
        auto* definition=BuildingTypes[type];
        h.CounterData->prepareVirtual(*definition);
        if (definition->FactoryPlant) h.CounterData->hiddenProduction->specific.resize(priceBuckets.size());
        // Sampling is part of publication. A failed allocation must retry with
        // the same scenario RNG, rather than silently reroll the hidden lab.
        struct RandomGrant {
            std::optional<Random2Class> before;
            bool committed{};
            explicit RandomGrant(bool lab) { if (lab && Scen) before.emplace(Scen->RandomNumber); }
            ~RandomGrant() { if (before && !committed) Scen->RandomNumber=*before; }
        } randomGrant(definition->SecretLab);
        const auto* boon=AresRequirements::PickVirtualBoon(h,*definition);
        const int boonKind=boon ? int(boon->Fetch_RTTI()) : -1;
        const int boonType=boon ? boon->Fetch_Heap_ID() : -1;
        if (!GrantTimed(*h.CounterData,*definition,type,group,boonKind,boonType)) return 0;
        randomGrant.committed=true;
        if (h.CounterData->hiddenProduction)
            ChangeSupport(*h.CounterData->hiddenProduction,*definition,1);
        if (definition->FactoryPlant) UpdateDiscounts(h,*h.CounterData);
        if (definition->IsRadar || definition->SpySat) h.RecalcRadar=true;
        if (definition->Power>0 || definition->Drain>0 || BuildingIndex::IsEnhancer(type) ||
            CounterLedger::budgetOverride(*definition)) h.RecalcPower=true;
        h.IsRecalcNeeded=true;
        h.Production_Status_Changed();
        return 1;
    } catch (...) {return 0;}
}
static void CancelVanish(CounterLedger& b,int type,int group,int amount,bool newest) {
    // Fixed-width deadlines make this prefix range FIFO. LimboKill removes the
    // oldest matching grants, while rollback removes the newest. Touch only
    // the buckets consumed by this removal, never another group's timers.
    char key[64];
    const int prefix=sprintf_s(key,"$Vanish:%d:%d:",type,group);
    if (newest) {
        key[prefix]='~';
        key[prefix+1]=0;
    }
    auto it=b.entries.lower_bound(key);
    while (amount>0) {
        if (newest) {
            if (it==b.entries.begin()) break;
            --it;
        }
        if (it==b.entries.end() || it->first.compare(0,prefix,key,prefix)!=0) break;
        const int take=(std::min)(amount,it->second.extra);
        amount-=take;
        if ((it->second.extra-=take)>0) break;
        b.vanish->erase({it->second.frame,type,group});
        it=b.entries.erase(it);
    }
    if (b.vanish->empty()) b.vanish.reset();
}
int RevokeVirtual(HouseClass& owner,int type,int group,int amount,bool newest) {
    auto* b=owner.CounterData;
    if (!b || amount<=0 || unsigned(type)>=unsigned(BuildingTypes.Count()) || !BuildingTypes[type]) return 0;
    char totalKey[64],groupKey[64];
    sprintf_s(totalKey,"$Virtual:%d",type);
    sprintf_s(groupKey,"$Limbo:%d:%d",type,group);
    auto total=b->entries.find(totalKey),part=b->entries.find(groupKey);
    if (total==b->entries.end() || part==b->entries.end() || total->second.extra<=0 || part->second.extra<=0) return 0;
    if (!b->hiddenOrder) return 0;
    const int requested=(std::min)({amount,total->second.extra,part->second.extra});
    const int removed=newest ? b->hiddenOrder->RemoveNewest(type,group,requested) :
        b->hiddenOrder->Remove(type,group,requested);
    if (!removed) return 0;
    if (b->vanish) CancelVanish(*b,type,group,removed,newest);
    const auto& definition=*BuildingTypes[type];
    if (b->hiddenProduction) ChangeSupport(*b->hiddenProduction,definition,-removed);
    total->second.extra-=removed;
    part->second.extra-=removed;
    if (!part->second.extra) b->entries.erase(part);
    if (!total->second.extra) {
        b->entries.erase(total);
        // Revocation only, this house's type index; a reverse map would add per-grant
        // allocations and storage solely to accelerate this infrequent erase.
        if (b->hiddenTypes) {
            const auto it=std::find(b->hiddenTypes->begin(),b->hiddenTypes->end(),type);
            if (it!=b->hiddenTypes->end()) { *it=b->hiddenTypes->back(); b->hiddenTypes->pop_back(); }
        }
    }
    if (b->grid && b->hiddenTypes) {
        int64_t generated=b->grid->generated,drain=b->grid->drain;
        // Subtract directly unless a saturated total has lost information.
        // Only that exceptional revocation needs the owner's remaining types.
        if (generated<INT_MAX && drain<INT_MAX) {
            generated=(std::max)(int64_t(0),generated-int64_t((std::max)(0,definition.Power))*removed);
            drain=(std::max)(int64_t(0),drain-int64_t((std::max)(0,definition.Drain))*removed);
        } else {
            generated=drain=0;
            for (int id:*b->hiddenTypes) {
                char key[64];
                sprintf_s(key,"$Virtual:%d",id);
                const auto row=b->entries.find(key);
                if (row==b->entries.end() || unsigned(id)>=unsigned(BuildingTypes.Count()) || !BuildingTypes[id]) continue;
                generated=(std::min)(int64_t(INT_MAX),generated+int64_t((std::max)(0,BuildingTypes[id]->Power))*row->second.extra);
                drain=(std::min)(int64_t(INT_MAX),drain+int64_t((std::max)(0,BuildingTypes[id]->Drain))*row->second.extra);
            }
        }
        b->grid->generated=int(generated); b->grid->drain=int(drain);
        const auto row=b->entries.find("$HiddenGrid");
        if (row!=b->entries.end()) row->second={double(generated),0,int(drain)};
    }
    if (definition.FactoryPlant && b->hiddenProduction) UpdateDiscounts(owner,*b);
    if (definition.IsRadar || definition.SpySat) owner.RecalcRadar=true;
    // Explicit removal only. Match the native LimboBuild ID before
    // reopening this owner's nodes. No global building or per-frame scan.
    if (const auto* view=RuleViews::Type(&definition); view && view->limbo_build && view->limbo_build_id==group)
        for (int i=0;i<owner.Base.Nodes.Count();++i) {
            auto& node=owner.Base.Nodes[i];
            if (node.Type==type) {node.Placed=false;node.Attempts=0;}
        }
    owner.RecalcPower=owner.IsRecalcNeeded=true;
    owner.Production_Status_Changed();
    return removed;
}

void ExpireVirtual(HouseClass& owner) {
    auto* b=owner.CounterData;
    if (!b || !b->vanish || !RulesActive()) return;
    // One earliest-deadline comparison per house turn. Each due bucket takes
    // the normal removal path, including prerequisites, power and SW grants.
    while (b->vanish && !b->vanish->empty()) {
        const auto [due,type,group]=*b->vanish->begin();
        if (due>uint32_t(Frame)) break;
        char key[64]; VanishKey(key,type,group,due);
        const auto it=b->entries.find(key);
        if (it==b->entries.end() || !RevokeVirtual(owner,type,group,it->second.extra)) break;
    }
}
int RevokeVirtualGroup(HouseClass& owner,int group,int amount) {
    auto* b=owner.CounterData;
    if (!b || !b->hiddenOrder || amount<=0) return 0;
    int removed=0;
    // Explicit kill events only, this group's oldest runs; RevokeVirtual owns
    // all count, production, power and provider invalidation. No map scan.
    while (removed<amount) {
        const auto* first=b->hiddenOrder->First(group);
        if (!first) break;
        const int take=RevokeVirtual(owner,first->type,group,(std::min)(amount-removed,first->count));
        if (!take) break;
        removed+=take;
    }
    return removed;
}

void BindSuperLinks(const YR_SidebarConfigV2& cfg,const char* name,int index) {
    superLinks.erase(index);
    if (!cfg.read || !valid(name) || index<0) return;
    SuperLinks links;
    auto list=[&](const char* key,auto& ids) {
        char text[4096]{};
        if (!cfg.read(cfg.context,YR_INI_MAP,name,key,text,sizeof text) &&
            !cfg.read(cfg.context,YR_INI_RULES,name,key,text,sizeof text)) return;
        if (!memchr(text,0,sizeof text)) return;
        char* next=nullptr;
        // Parse once at rule binding. Forward targets may be registered later.
        for (auto* id=strtok_s(text,", \t",&next);id;id=strtok_s(nullptr,", \t",&next))
            if (valid(id) && _stricmp(id,"none")) ids.emplace_back(id);
    };
    list("Super.ResetRecharge",links.reset);
    list("Super.SetReady",links.ready);
    if (!links.reset.empty() || !links.ready.empty()) superLinks.emplace(index,std::move(links));
}
void ApplySuperLinks(SuperClass& sw) {
    if (superLinks.empty() || !sw.Class || !sw.House || !RulesActive()) return;
    const auto source=superLinks.find(sw.Class->HeapID);
    if (source==superLinks.end()) return;
    auto& slots=sw.House->SuperWeapon;
    bool changed=false;
    auto apply=[&](const auto& ids,bool ready) {
        // Successful discharges only. Look up just the explicitly linked IDs,
        // in legacy reset-then-ready order. Never grant an absent super.
        for (const auto& id:ids) {
            const auto found=powers.find(id);
            if (found==powers.end() || unsigned(found->second)>=unsigned(slots.Count())) continue;
            auto* target=slots[found->second];
            if (!target || !target->Class || target->House!=sw.House || !target->Is_Present()) continue;
            if (!ready) target->Control.Start();
            target->Control=ready ? 0 : target->GetRechargeTime();
            target->SetReadiness(ready);
            target->OldStage=-1;
            changed=true;
        }
    };
    apply(source->second.reset,false);
    apply(source->second.ready,true);
    if (changed && sw.House==PlayerPtr) sw.House->Production_Status_Changed();
}
void Bind(const char* name,int index,bool building) {
    if (valid(name)) (building ? structures : powers).insert_or_assign(name,index);
}
#include "counter_slots.inc"
bool HasRoom(TechnoClass& unit,RadioClass* from) {
    if (!from || !from->Is_Techno() || from==&unit) return false;
    auto* passenger=static_cast<TechnoClass*>(from);
    if (passenger->SquadHead>=0 && !Units::SquadFits(*passenger,unit,false)) return false;
    const auto* type=unit.Techno_Type_Class();
    int sling=-1;
    if (unit.Fetch_RTTI()==RTTI_UNIT && type->BalloonHover) {
        const auto* cfg=Units::LiftTraits(type->Name());
        if (cfg && (cfg->flags&YR_LIFT_ENABLE)) {
            if (passenger->Fetch_RTTI()==RTTI_UNIT && !(cfg->flags&YR_LIFT_VEHICLES)) return false;
            sling=static_cast<UnitClass&>(unit).LiftedUnit;
        }
    }
    if (Active(YR_CT_SEAT)) {
        if (const auto* a=Slots::Service(); a && a->count(type->Name(),YR_SLOT_SEAT))
            return Slots::Seat(*a,unit,*passenger,false)>=0;
        const auto gate=Run(YR_CT_SEAT,unit.House,type->Name(),&unit,passenger,Units::CabinLoad(unit,true));
        if (gate&YR_CT_HANDLED) return !(gate&YR_CT_DENY);
    }
    if (sling>=0) {
        auto* ref=TargetTracker.Find_Index(sling);
        const auto* p=passenger->Techno_Type_Class();
        if (!ref || !ref->Data || ref->Data->Fetch_ID()!=sling ||
            (ref->Data->Fetch_RTTI()!=RTTI_UNIT && ref->Data->Fetch_RTTI()!=RTTI_AIRCRAFT) ||
            static_cast<FootClass*>(ref->Data)->Transporter!=&unit ||
            !type->Passengers.Permits(p) || p->Size>type->SizeLimit || type->MaxPassengers<=0) return false;
        return Units::CabinLoad(unit,type->PassengersBySize)+(type->PassengersBySize ? p->Size : 1)<=type->MaxPassengers;
    }
    return type->Has_Room(unit.Cargo,passenger->Techno_Type_Class());
}
// A native load reads ledgers before Post_Load_Game restores the counter
// rules. Keep only active keys from the mandatory record pass, never actors.
using QueueKeys=std::vector<std::string>;
static std::map<CounterLedger*,QueueKeys> pendingQueues;
static bool restoringQueues=false;
void BeginQueueRestore() noexcept { restoringQueues=true; }
void DiscardQueueRestore() noexcept {
    restoringQueues=false;
    pendingQueues.clear();
}
void Clear(CounterLedger*& book) noexcept {
    if (book) ++incomingRevision;
    if (book && restoringQueues) pendingQueues.erase(book);
    delete book; book=nullptr;
}
static const YR_CounterQueueV1* QueueBindings() noexcept {
    constexpr auto prefix=offsetof(YR_CounterQueueV1,meter_id);
    const auto* api=static_cast<const YR_CounterQueueV1*>(
        GameModule().FindService(YR_COUNTER_QUEUE_SERVICE,1,prefix));
    return api && api->struct_size>=prefix && api->save_slot && api->load_slot ? api : nullptr;
}
static bool RestoreQueue(CounterLedger& book,const QueueKeys& keys) {
    const auto* queue=QueueBindings();
    auto head=book.entries.find("$Tick");
    if (!queue || head==book.entries.end() || head->second.extra<=0) return false;
    std::map<uint32_t,YR_CounterValueV1*> work;
    for (const auto& key:keys) {
        auto& node=book.entries.at(key);
        uint32_t order=0;
        const auto impact=queue->load_slot(key.c_str()+3,-node.extra,&order);
        if (impact<=0 || !order || !work.emplace(order,&node).second) return false;
        node.extra=impact;
    }
    // Only currently queued rows need relinking. Preserve each timer stamp.
    int next=0;
    for (auto it=work.rbegin();it!=work.rend();++it) {
        auto& node=*it->second;
        node.value=next;
        next=node.extra;
    }
    head->second.extra=next;
    return true;
}
bool FinishQueueRestore() noexcept {
    bool ok=true;
    try {
        for (const auto& [book,keys]:pendingQueues)
            if (!RestoreQueue(*book,keys)) { ok=false; break; }
    } catch (...) { ok=false; }
    DiscardQueueRestore();
    return ok;
}
long Save(IStream* stream,const CounterLedger* book) noexcept {
    uint32_t count=book ? static_cast<uint32_t>(book->entries.size()) : 0;
    ULONG n{};
    const uint32_t pending=book && book->jobs ? uint32_t(book->jobs->size()) : 0;
    const uint32_t ordered=book && book->hiddenOrder ? book->hiddenOrder->size : 0;
    const auto fields=book && book->fields ? uint32_t(book->fields->size()) : 0;
    const uint32_t descriptor=count | (fields ? 0x20000000u : 0u) | (pending ? 0x80000000u : 0u) | (ordered ? 0x40000000u : 0u);
    if (!stream || count>limit || pending>limit || ordered>limit || FAILED(stream->Write(&descriptor,sizeof(descriptor),&n)) ||
        n!=sizeof(descriptor)) return STG_E_WRITEFAULT;
    // Save only materialized entries in lexicographic order. No object or
    // DLL pointers are retained. The same order catches duplicates on load.
    const auto* queue=count && book->queues ? QueueBindings() : nullptr;
    if (count) for (const auto& [key,v]:book->entries) {
        Record r{};
        strcpy_s(r.key,key.c_str());
        r.value=v;
        // A positive impact is local to this rules registration. On disk
        // distinguish the per-meter slot from an older provider's raw index.
        if (queue && v.extra>0 && key.starts_with("$L:")) {
            const int slot=queue->save_slot(r.key+3,v.extra);
            if (slot<=0) return STG_E_WRITEFAULT;
            r.value.extra=-slot;
        }
        if (FAILED(stream->Write(&r,sizeof(r),&n)) || n!=sizeof(r)) return STG_E_WRITEFAULT;
    }
    if (pending) {
        if (FAILED(stream->Write(&pending,sizeof(pending),&n)) || n!=sizeof(pending)) return STG_E_WRITEFAULT;
        // Persist only live retries, in due order with stable ties.
        for (const auto& entry:*book->jobs)
            if (FAILED(stream->Write(&entry.second,sizeof(CounterJob),&n)) || n!=sizeof(CounterJob)) return STG_E_WRITEFAULT;
    }
    if (ordered) {
        if (FAILED(stream->Write(&ordered,sizeof(ordered),&n)) || n!=sizeof(ordered)) return STG_E_WRITEFAULT;
        // Save events only, this ledger's group-local FIFO runs, with no object references.
        for (const auto& [group,runs]:book->hiddenOrder->groups) for (const auto& run:runs)
            if (FAILED(stream->Write(&run,sizeof(run),&n)) || n!=sizeof(run)) return STG_E_WRITEFAULT;
    }
    if (fields) {
        const auto write=[&](auto& value) {
            return SUCCEEDED(stream->Write(&value,sizeof(value),&n)) && n==sizeof(value);
        };
        // Write fields individually to exclude padding. No cached addresses.
        if (!write(fields)) return STG_E_WRITEFAULT;
        for (const auto& [meter,f]:*book->fields) {
            const auto& h=f.hit;
            const uint32_t size=uint32_t(f.targets.size());
            if (!write(meter) || !write(h.impact) || !write(h.warhead) || !write(h.x) || !write(h.y) ||
                !write(h.z) || !write(h.radius) || !write(h.armor) || !write(size)) return STG_E_WRITEFAULT;
            for (int id:f.targets) if (!write(id)) return STG_E_WRITEFAULT;
        }
    }
    return S_OK;
}
long Load(IStream* stream,CounterLedger*& book) noexcept {
    Clear(book);
    uint32_t count{};
    ULONG n{};
    if (!stream || stream->Read(&count,sizeof(count),&n)!=S_OK || n!=sizeof(count)) return STG_E_INVALIDHEADER;
    const bool pending=(count&0x80000000u)!=0;
    const bool ordered=(count&0x40000000u)!=0;
    const bool fields=(count&0x20000000u)!=0;
    count&=0x1fffffffu;
    if (count>limit) return STG_E_INVALIDHEADER;
    if (!count && !pending && !ordered && !fields) return S_OK;
    try {
        CounterLedger temp;
        // Fold groups in the existing sorted record pass; no object/index rescan.
        std::map<int,int64_t> hiddenGroups;
        std::map<std::pair<int,int>,int> remainingDeliveries;
        std::map<std::pair<int,int>,int> timedDeliveries;
        QueueKeys work;
        unsigned pendingLinks{};
        for (uint32_t i=0;i<count;++i) {
            Record r{};
            if (stream->Read(&r,sizeof(r),&n)!=S_OK || n!=sizeof(r) || !valid(r.key) ||
                !std::isfinite(r.value.value) || (i && temp.entries.rbegin()->first>=r.key)) return STG_E_INVALIDHEADER;
            // Rebuild the deadline index in the existing load pass.
            if (!strncmp(r.key,"$ACL:",5)) {
                if (r.value.extra<0 || r.value.value<0 || r.value.value>UINT32_MAX ||
                    r.value.value!=double(uint32_t(r.value.value))) return STG_E_INVALIDHEADER;
                if (!temp.access) temp.access=std::make_unique<Expirations>();
                temp.access->change(0,r.value.frame);
                temp.access->change(0,uint32_t(r.value.value));
            } else if (!strncmp(r.key,"$Limbo:",7)) {
                int type{},group{};
                const char* end=r.key+strlen(r.key);
                const auto first=std::from_chars(r.key+7,end,type);
                if (first.ec!=std::errc{} || first.ptr==end || *first.ptr!=':' || type<0) return STG_E_INVALIDHEADER;
                const auto last=std::from_chars(first.ptr+1,end,group);
                if (last.ec!=std::errc{} || last.ptr!=end || r.value.extra<=0 ||
                    r.value.frame || r.value.value) return STG_E_INVALIDHEADER;
                char canonical[64];
                sprintf_s(canonical,"$Limbo:%d:%d",type,group);
                if (strcmp(canonical,r.key)) return STG_E_INVALIDHEADER;
                auto& grouped=hiddenGroups[type];
                grouped+=r.value.extra;
                if (grouped>INT_MAX) return STG_E_INVALIDHEADER;
                remainingDeliveries.emplace(std::make_pair(type,group),r.value.extra);
            } else if (!strncmp(r.key,"$Vanish:",8)) {
                int type{},group{};
                const char* end=r.key+strlen(r.key);
                const auto first=std::from_chars(r.key+8,end,type);
                if (first.ec!=std::errc{} || first.ptr==end || *first.ptr!=':' || type<0) return STG_E_INVALIDHEADER;
                const auto second=std::from_chars(first.ptr+1,end,group);
                char canonical[64]; VanishKey(canonical,type,group,r.value.frame);
                const auto grants=remainingDeliveries.find({type,group});
                if (second.ec!=std::errc{} || strcmp(canonical,r.key) || r.value.extra<=0 ||
                    r.value.value || !r.value.frame || grants==remainingDeliveries.end()) return STG_E_INVALIDHEADER;
                auto& timed=timedDeliveries[{type,group}];
                if (r.value.extra>grants->second-timed) return STG_E_INVALIDHEADER;
                timed+=r.value.extra;
                if (!temp.vanish) temp.vanish=std::make_unique<VanishIndex>();
                temp.vanish->emplace(r.value.frame,type,group);
            } else if (!strncmp(r.key,"$Virtual:",9)) {
                int type{};
                const char* end=r.key+strlen(r.key);
                const auto parsed=std::from_chars(r.key+9,end,type);
                if (parsed.ec!=std::errc{} || parsed.ptr!=end || type<0 || r.value.extra<=0 ||
                    r.value.frame || r.value.value) return STG_E_INVALIDHEADER;
                char canonical[64];
                sprintf_s(canonical,"$Virtual:%d",type);
                const auto grouped=hiddenGroups.find(type);
                if (strcmp(canonical,r.key) || grouped==hiddenGroups.end() || grouped->second!=r.value.extra)
                    return STG_E_INVALIDHEADER;
                hiddenGroups.erase(grouped);
                // Factory capabilities wait for the post-restoration house index pass.
                temp.addVirtual(type);
            }
            else if (!strncmp(r.key,"$Shots:",7)) {
                if (r.value.extra<=0 || r.value.frame || r.value.value) return STG_E_INVALIDHEADER;
                temp.queuedUses=true;
            } else if (!strcmp(r.key,"$HiddenGrid")) {
                if (r.value.extra<0 || r.value.value<0 || r.value.value>INT_MAX ||
                    r.value.value!=int(r.value.value) || r.value.frame) return STG_E_INVALIDHEADER;
                temp.power().generated=int(r.value.value);
                temp.power().drain=r.value.extra;
            } else if (!strncmp(r.key,"$Outage:",8)) {
                char key[64];
                sprintf_s(key,"$Outage:%u",r.value.frame);
                if (strcmp(r.key,key) || r.value.extra<=0 || r.value.value) return STG_E_INVALIDHEADER;
                auto& grid=temp.power();
                grid.loss+=r.value.extra;
                if (r.value.frame) grid.expiry.emplace(r.value.frame,r.value.extra);
            }
            if (!strcmp(r.key,"$Expiry") && (r.value.extra<0 || r.value.extra>4096)) return STG_E_INVALIDHEADER;
            if (r.value.extra<0 && !strncmp(r.key,"$L:",3)) {
                if (r.value.extra==INT32_MIN) return STG_E_INVALIDHEADER;
                work.emplace_back(r.key);
            }
            if (r.key[0]=='$' && !Slots::ValidateLinkRow(temp.entries,r.key,r.value,pendingLinks)) return STG_E_INVALIDHEADER;
            // Reconstruct dispatch state in the mandatory record validation pass.
            trackRow(temp,r.key,0,r.value.extra);
            temp.entries.emplace_hint(temp.entries.end(),r.key,r.value);
        }
        if (!hiddenGroups.empty() || pendingLinks) return STG_E_INVALIDHEADER;
        if (pending) {
            uint32_t total{};
            if (stream->Read(&total,sizeof(total),&n)!=S_OK || n!=sizeof(total) || !total || total>limit)
                return STG_E_INVALIDHEADER;
            auto& queue=temp.queue();
            for (uint32_t i=0;i<total;++i) {
                CounterJob job{};
                if (stream->Read(&job,sizeof(job),&n)!=S_OK || n!=sizeof(job) || job.duration<0 ||
                    (job.effect[0] ? (!valid(job.effect) || job.id<0) : (job.id<=0 || job.duration)) ||
                    (!queue.empty() && job.frame<queue.rbegin()->first)) return STG_E_INVALIDHEADER;
                queue.emplace_hint(queue.end(),job.frame,job);
            }
        }
        if (ordered) {
            uint32_t total{};
            if (stream->Read(&total,sizeof(total),&n)!=S_OK || n!=sizeof(total) || !total || total>limit)
                return STG_E_INVALIDHEADER;
            temp.hiddenOrder=std::make_unique<HiddenDelivery::Order>();
            int previousGroup=INT_MIN;
            for (uint32_t i=0;i<total;++i) {
                HiddenDelivery::DeliveryRun run{};
                if (stream->Read(&run,sizeof(run),&n)!=S_OK || n!=sizeof(run) || run.type<0 ||
                    run.group<previousGroup || run.count<=0 || run.target!=-1 ||
                    ((run.boonKind==-1) != (run.boonType==-1)) ||
                    (run.boonKind!=-1 && run.boonKind!=RTTI_INFANTRYTYPE &&
                     run.boonKind!=RTTI_UNITTYPE && run.boonKind!=RTTI_BUILDINGTYPE && run.boonKind!=RTTI_AIRCRAFTTYPE) ||
                    (run.boonKind!=-1 && run.boonType<0)) return STG_E_INVALIDHEADER;
                const int boonCount=run.boonKind==RTTI_INFANTRYTYPE ? InfantryTypes.Count() :
                    run.boonKind==RTTI_UNITTYPE ? UnitTypes.Count() :
                    run.boonKind==RTTI_BUILDINGTYPE ? BuildingTypes.Count() :
                    run.boonKind==RTTI_AIRCRAFTTYPE ? AircraftTypes.Count() : 0;
                if (unsigned(run.type)>=unsigned(BuildingTypes.Count()) || !BuildingTypes[run.type] ||
                    (run.boonKind!=-1 && (!BuildingTypes[run.type]->SecretLab ||
                        unsigned(run.boonType)>=unsigned(boonCount)))) return STG_E_INVALIDHEADER;
                const auto remaining=remainingDeliveries.find({run.type,run.group});
                if (remaining==remainingDeliveries.end() || remaining->second<run.count ||
                    !temp.hiddenOrder->Add(run.type,run.group,run.count,run.boonKind,run.boonType)) return STG_E_INVALIDHEADER;
                remaining->second-=run.count;
                if (!remaining->second) remainingDeliveries.erase(remaining);
                previousGroup=run.group;
            }
        }
        if (!remainingDeliveries.empty()) return STG_E_INVALIDHEADER;
        if (fields) {
            const auto read=[&](auto& value) {
                return stream->Read(&value,sizeof(value),&n)==S_OK && n==sizeof(value);
            };
            uint32_t total{};
            if (!read(total) || !total || total>limit) return STG_E_INVALIDHEADER;
            temp.fields=std::make_unique<SourceFields>();
            for (uint32_t i=0;i<total;++i) {
                uint32_t meter{},size{};
                FieldHit h{};
                if (!read(meter) || !meter || (i && meter<=temp.fields->rbegin()->first) ||
                    !read(h.impact) || !h.impact || h.impact>INT_MAX || !read(h.warhead) || h.warhead<0 ||
                    !read(h.x) || !read(h.y) || !read(h.z) || !read(h.radius) || !read(h.armor) ||
                    !std::isfinite(h.radius) || h.radius<0 || !std::isfinite(h.armor) ||
                    !read(size) || !size || size>limit) return STG_E_INVALIDHEADER;
                auto& f=(*temp.fields)[meter];
                f.hit=h;
                for (uint32_t j=0;j<size;++j) {
                    int id{};
                    if (!read(id) || id<=0 || (j && id<=*f.targets.rbegin())) return STG_E_INVALIDHEADER;
                    f.targets.emplace_hint(f.targets.end(),id);
                }
            }
        }
        auto loaded=std::make_unique<CounterLedger>(std::move(temp));
        if (!work.empty()) {
            if (restoringQueues) pendingQueues.emplace(loaded.get(),std::move(work));
            else if (!RestoreQueue(*loaded,work)) return STG_E_INVALIDHEADER;
        }
        book=loaded.release();
        return S_OK;
    } catch (...) { return E_OUTOFMEMORY; }
}
// Private selector, never used as an event bit or passed across the ABI.
static constexpr uint32_t BothPhases=UINT32_MAX;
int DispatchUnit(TechnoClass& actor,const TechnoTypeClass& initial,uint32_t work) {
    // A wreck can remain active while its native sinking animation finishes.
    // Skip its counters without cancelling the rest of the native update.
    if ((work&Fields) && actor.CounterData && actor.CounterData->fields) AdvanceFields(actor,false);
    if (actor.DestructionSettled) return 0;
    const auto* current=&initial;
    if (work&Jobs) {
        const auto state=UpdatePending(actor);
        if (state==EffectState::Lost) return -1;
        current=actor.Techno_Type_Class();
        if (!current) return -1;
        work=UnitUpdates(*current,actor.CounterData);
    }
    const auto& type=*current;
    if (!work || !actor.House || actor.IsInLimbo || actor.Strength<=0) return 0;
    const bool supply=(work&Supply) && actor.IsActive &&
        actor.CurrentMission!=MISSION_CONSTRUCTION && actor.CurrentMission!=MISSION_DECONSTRUCTION;
    const bool recover=(work&Recover) && actor.CounterData;
    if (!supply && !recover) return 0;
    auto* target=supply && actor.TarCom && actor.TarCom->Is_Techno() ?
        static_cast<TechnoClass*>(actor.TarCom) : nullptr;
    // A legacy provider may create the first ledger during supply. Preserve
    // its original same-frame recovery check even on a previously empty unit.
    if (supply && !recover && !(type.CounterUpdates&Filtered)) {
        auto* owner=actor.House;
        if (Run(YR_CT_SUPPLY,owner,type.Name(),&actor,target)&YR_CT_ACTOR_LOST) return -1;
        if (actor.House!=owner || actor.Techno_Type_Class()!=&type) return Supply;
        if (!actor.CounterData || !Active(YR_CT_RECOVER)) return Supply;
        if (Run(YR_CT_RECOVER,actor.House,type.Name(),&actor)&YR_CT_ACTOR_LOST) return -1;
        return Supply|Recover;
    }
    const auto kind=supply ? (recover?BothPhases:YR_CT_SUPPLY) : YR_CT_RECOVER;
    if (Run(kind,actor.House,type.Name(),&actor,target)&YR_CT_ACTOR_LOST) return -1;
    return int((supply?Supply:0u)|(recover?Recover:0u));
}
struct Settlement {
    const YR_CounterSettlementV1* api;
    uint32_t phase;
    counter_capacity::Writes* journal=nullptr;
};
static uint32_t runEvent(const Settlement* settlement,ShotReceipt* shot,uint32_t kind,HouseClass* house,const char* id,
    TechnoClass* unit,TechnoClass* target,double amount,HouseClass* other=nullptr,double* accepted=nullptr,
    int incoming=-1,int weapon=-1,YR_CounterViewV1* view=nullptr,const double* stored=nullptr,double* capacities=nullptr,
    int* groups=nullptr,const YR_CargoStyleV1** styles=nullptr,double armor=1.,const YR_CounterQuoteV1* quote=nullptr,
    int32_t* unloadWait=nullptr,const WarheadTypeClass* wh=nullptr,bool reflected=false,int beforeHit=0) {
    const YR_CounterUpdateV1* paired=nullptr;
    // Direct recovery during an effect callback shares the same one-time
    // initialization as DispatchUnit. Do not advance continuous supply twice.
    if (kind==YR_CT_RECOVER && unit && unit->CounterData && unit->IsActive && !unit->IsInLimbo &&
        unit->Strength>0 && unit->CurrentMission!=MISSION_CONSTRUCTION && unit->CurrentMission!=MISSION_DECONSTRUCTION) {
        const auto* type=unit->Techno_Type_Class();
        if (type && (type->CounterUpdates&Filtered) && !(type->CounterUpdates&YR_CU_CONTINUOUS) &&
            NeedsInitial(*type,*unit->CounterData,type->CounterUpdates)) paired=UpdateAPI();
    }
    if (kind==BothPhases) {
        paired=UpdateAPI();
        if (!paired) {
            const auto* type=unit ? unit->Techno_Type_Class() : nullptr;
            const auto flags=Run(YR_CT_SUPPLY,house,id,unit,target);
            if ((flags&YR_CT_ACTOR_LOST) || !unit || !unit->CounterData) return flags;
            if (unit->House!=house || unit->Techno_Type_Class()!=type) return flags;
            target=nullptr;
        }
        kind=YR_CT_RECOVER;
    }
    if (!Active(kind) || (!RulesActive() && !CounterReplayActive())) return 0;
    // A warhead without a firer can still name Target or a house index.
    // Leave Source unavailable so source-dependent actions fail normally.
    if (!house && ((!target && !other) ||
        (kind!=YR_CT_HIT && kind!=YR_CT_DAMAGE && kind!=YR_CT_HEAL))) return 0;
    if (kind==YR_CT_TICK && house->CounterData && house->CounterData->grid) {
        auto& grid=*house->CounterData->grid;
        // Only expired buckets are touched, once per distinct deadline.
        while (!grid.expiry.empty() && grid.expiry.begin()->first<=uint32_t(Frame)) {
            const auto it=grid.expiry.begin();
            char key[64];
            sprintf_s(key,"$Outage:%u",it->first);
            house->CounterData->entries.erase(key);
            grid.loss-=it->second;
            grid.expiry.erase(it);
            house->RecalcPower=true;
        }
    }
    if (kind==YR_CT_TICK && house->CounterData && house->CounterData->access) {
        auto& due=house->CounterData->access->deadlines;
        if (!due.empty() && due.begin()->first<=uint32_t(Frame)) {
            // Retire only elapsed deadlines, including after a load or a frame jump.
            due.erase(due.begin(),due.upper_bound(uint32_t(Frame)));
            house->Production_Status_Changed();
        }
    }
    const auto* api=Policy();
    if (!api || !api->apply) return 0;
    if (!other && target) other=target->House;
    Context c{{house ? &house->CounterData : nullptr, unit ? &unit->CounterData : nullptr,
               target ? &target->CounterData : nullptr,other ? &other->CounterData : nullptr},
        house,other,kind==YR_CT_PANEL || kind==YR_CT_BALANCE || kind==YR_CT_QUOTE || kind==YR_CT_GATHER || kind==YR_CT_CARGO || kind==YR_CT_PRICE || kind==YR_CT_CAN_FIRE || kind==YR_CT_SUPER_CHECK || kind==YR_CT_SEAT || kind==YR_CT_MIND,
        unit,target,kind};
    c.shot=shot;
    const auto* unitType=unit ? unit->Techno_Type_Class() : nullptr;
    const auto* targetType=target ? target->Techno_Type_Class() : nullptr;
    const bool building=unit && unit->Fetch_RTTI()==RTTI_BUILDING;
    const bool powered=(!paired && kind!=YR_CT_SUPPLY) || !unit || (!unit->Deactivated && !unit->IsUnderEMP() &&
        (!building || static_cast<BuildingClass*>(unit)->IsPowerOnline()));
    const int ai=house && house->Class && !house->Class->IsMultiplayPassive && !house->IsDefeated ?
        int(!house->Is_Human_Player()) : -1;
    YR_CounterEventV1 e{sizeof(e),kind,uint32_t(Frame),house ? int(house->HeapID) : -1,other ? int(other->HeapID) : -1,
        unit ? int(unit->BurstIndex) : 0,unit && unit->Fetch_RTTI()==RTTI_AIRCRAFT,powered,ai,
        id ? id : "",unitType ? unitType->Name() : "",targetType ? targetType->Name() : "",amount,unit ? double(unit->Strength) : 0.,target ? double(target->Strength) : 0.,
        &c,get,put,cash,accepted,effect,0,0,0,0,0.,0.,notice};
    if (unitType && (kind==YR_CT_CAN_FIRE || kind==YR_CT_SHOT || kind==YR_CT_RELOAD || kind==YR_CT_REBATE))
        e.max_health=unitType->MaxStrength;
    if (kind==YR_CT_CAN_FIRE && unit && unit->CounterData && !ReadOnlyScope::Active() &&
        !YR::Common::Detail::localAccess && YR::Common::DirectWritesAllowed()) {
        c.advanceClock=true;
        e.source_fields|=YR_CT_SOURCE_CLOCK_UPDATE;
    }
    if ((kind==YR_CT_GATHER || kind==YR_CT_CARGO) && unit && unit->Fetch_RTTI()==RTTI_INFANTRY)
        e.source_fields|=YR_CT_SOURCE_INFANTRY;
    if (kind==YR_CT_REBATE && accepted) {
        e.source_fields|=YR_CT_SOURCE_QUOTED_REBATE;
        e.accepted=nullptr;
    }
    e.quote=quote; e.notice_at=c.readonly?nullptr:noticeAt;
    e.unload_wait=unloadWait;
    e.armor=armor;
    e.view=view; e.stored=stored; e.capacities=capacities; e.groups=groups;
    const char* ores[4]{};
    if (stored) {
        for (int i=0;i<4 && i<Tiberiums.Count();++i) if (Tiberiums[i]) ores[i]=Tiberiums[i]->Name();
        e.ores=ores; e.styles=styles;
    }
    e.sample=sample;e.read_source=readSource;e.echo_live=echoLive;
    e.country=house && house->Class ? house->Class->Name() : nullptr;
    e.draw=c.readonly ? nullptr : draw;
    e.attach=c.readonly ? nullptr : attach;
    if (kind==YR_CT_PICK || kind==YR_CT_TICK || kind==YR_CT_PANEL || (kind==YR_CT_PRODUCED && unit))
        e.award_effect=awardEffect;
    if (!c.readonly) {
        e.power_loss=powerLoss;
        e.announce=announce;
    }
    if (unit && (kind==YR_CT_PRODUCED || kind==YR_CT_LOSS))
        e.production_cost=unit->Techno_Type_Class()->Cost_Of(house);
    const auto* fields=(kind==YR_CT_CHARGE || kind==YR_CT_RECOVER) ? FieldAPI() : nullptr;
    if (unit && (kind==YR_CT_CHARGE || kind==YR_CT_RECOVER || kind==YR_CT_SUPPLY || kind==YR_CT_REFLECT))
    {
        e.max_health=unitType->MaxStrength;
        e.target_id=target ? target->Fetch_ID() : 0;
        const auto cell=unit->PositionCoord.As_Cell();
        e.cell=uint16_t(cell.X)|(uint32_t(uint16_t(cell.Y))<<16);
        if (kind==YR_CT_CHARGE) {
            e.incoming=beforeHit;
            const auto* origin=BlastLocation::current;
            if (origin && origin->victim==unit && origin->source==target && origin->warhead && id &&
                !_stricmp(origin->warhead->Name(),id)) {
                e.cell=origin->cell;
                c.blast=origin;
            }
            c.fieldArmor=armor;
            c.fieldWarhead=wh ? wh : c.blast ? c.blast->warhead : nullptr;
        }
        e.source_fields=1|(reflected ? YR_CT_SOURCE_REFLECTED : 0u);
        if (fields) e.source_fields|=YR_CT_SOURCE_DRIVEN;
        e.source_live=source_live;
        e.unit_type=unitType->Fetch_ID();
        if (kind==YR_CT_RECOVER) {
            e.reply=reply;
            if (auto* book=unit->CounterData; book && book->echoes) {
                if (book->checkedEchoSources==echoSourceRevision)
                    e.source_fields|=YR_CT_SOURCE_ECHO_STABLE;
                else book->checkedEchoSources=echoSourceRevision;
            }
        }
        if (kind==YR_CT_REFLECT) {
            // The original provider consumes rounded bytes. Defer rounding
            // until its negotiated service prefix is known, on this hit only.
            const auto* lifecycle=Policies::Tail<YR_CounterLifecycleV1>(YR_COUNTER_SERVICE);
            const bool native=static_cast<const void*>(lifecycle)==api;
            if (native) e.source_fields|=YR_CT_SOURCE_BEARING16;
            const auto direction=[native](int value) {
                return native ? (value&65535) : (((value+128)>>8)&255);
            };
            e.incoming=direction(incoming);
            e.weapon=weapon;
            e.body=direction(unit->PrimaryFacing.Current().As_Int());
            e.turret=unitType->IsTurretEquipped ? direction(unit->SecondaryFacing.Current().As_Int()) : e.body;
        }
    }
    if (target && (kind==YR_CT_SEAT || kind==YR_CT_MIND)) {
        e.target_kind=target->Fetch_RTTI()==RTTI_INFANTRY ? 1 : target->Fetch_RTTI()==RTTI_UNIT ? 2 :
            target->Fetch_RTTI()==RTTI_AIRCRAFT ? 4 : 8;
        e.allied=other && house->Is_Ally(other);
        e.nested=target->Cargo.How_Many()!=0;
        e.size=target->Techno_Type_Class()->Size;
        if (e.nested && kind==YR_CT_SEAT) e.contents=target->Cargo.GetTotalSize();
    }
    // Credit settlement can notify the house while a policy is executing.
    // Do not feed the same transaction into mission handling recursively.
    static unsigned depth=0;
    if (depth && kind==YR_CT_MONEY) return 0;
    struct Guard { unsigned& count; ~Guard(){--count;} } guard{depth};
    ++depth;
    if (kind==YR_CT_SHOT || kind==YR_CT_REBATE || kind==YR_CT_RECOVER || kind==YR_CT_CHARGE)
        e.source_fields|=YR_CT_SOURCE_CLOCK_UPDATE;
    if (kind==YR_CT_CAN_FIRE || kind==YR_CT_SUPER_CHECK) e.edit=edit;
    const auto dispatch=[&]() {
        if (settlement) {
            c.writes=settlement->journal;
            c.prepay=settlement->phase==YR_CT_PREPAY;
            if (c.prepay) e.edit=edit;
            return settlement->api->settle(&e,settlement->phase);
        }
        if (kind!=YR_CT_BUY && kind!=YR_CT_SHOT && kind!=YR_CT_SUPER && kind!=YR_CT_CHARGE && kind!=YR_CT_REBATE)
            return paired ? paired->update_both(&e) : api->apply(&e);
        counter_capacity::Writes writes;
        c.writes=&writes;
        c.legacyShot=kind==YR_CT_SHOT;
        e.edit=edit;
        const auto result=fields && kind==YR_CT_CHARGE ? fields->charge(&e,LinkField) : api->apply(&e);
        if (writes.active && c.state==EffectState::Current && !(result&YR_CT_ACTOR_LOST) &&
            (!c.legacyShot || (result&YR_CT_DENY))) edit(&c,YR_CT_EDIT_CANCEL,0);
        c.writes=nullptr;
        return result;
    };
    const auto flags=dispatch();
    if (c.state==EffectState::Lost) return flags|YR_CT_ACTOR_LOST;
    if (c.state==EffectState::Changed || (flags&YR_CT_ACTOR_LOST)) return flags;
    if (kind==YR_CT_RECOVER && unit && unit->CounterData && unit->CounterData->pendingExpiry && !FlushExpiry(*unit))
        return flags|YR_CT_ACTOR_LOST;
    if (c.attacker && unit->House==house && unit->Techno_Type_Class()==unitType &&
        !FlushReply(c) && c.state==EffectState::Lost) return flags|YR_CT_ACTOR_LOST;
    return flags;
}
uint32_t Run(uint32_t kind,HouseClass* house,const char* id,TechnoClass* unit,TechnoClass* target,double amount,HouseClass* other,double* accepted,int incoming,int weapon,YR_CounterViewV1* view,const double* stored,double* capacities,int* groups,const YR_CargoStyleV1** styles,double armor,const YR_CounterQuoteV1* quote,int32_t* unloadWait) {
    return runEvent(nullptr,nullptr,kind,house,id,unit,target,amount,other,accepted,incoming,weapon,view,stored,
        capacities,groups,styles,armor,quote,unloadWait);
}
uint32_t Charge(TechnoClass& victim,TechnoClass* source,const WarheadTypeClass& wh,int damage,bool reflected,int beforeHit) {
    return runEvent(nullptr,nullptr,YR_CT_CHARGE,victim.House,wh.Name(),&victim,source,damage,nullptr,nullptr,
        -1,-1,nullptr,nullptr,nullptr,nullptr,nullptr,wh.Versus(victim.Techno_Type_Class()->Armor),
        nullptr,nullptr,&wh,reflected,beforeHit);
}
uint32_t Shot(HouseClass* house,const char* id,TechnoClass* unit,AbstractClass* target) {
    ShotReceipt shot{target ? target->Center_Coord() : unit->Center_Coord(),id};
    const auto flags=runEvent(nullptr,&shot,YR_CT_SHOT,house,id,unit,
        target && target->Is_Techno() ? static_cast<TechnoClass*>(target) : nullptr,1);
    // Unbound weapons and prefix-only providers may not open an edit.
    if (!(flags&YR_CT_DENY)) shot.commit(house);
    return flags;
}
void Kill(TechnoClass& victim,TechnoClass& killer,int price,bool reward) {
    const auto* api=Policies::Tail<YR_CounterSettlementV1>(YR_COUNTER_SERVICE);
    const bool split=api && api->settle;
    if (reward && !split) return;
    Settlement step{api,uint32_t(reward ? YR_CT_REWARD : YR_CT_SCORE)};
    runEvent(split ? &step : nullptr,nullptr,YR_CT_KILL,killer.House,victim.Techno_Type_Class()->Name(),
        &killer,&victim,price);
}
bool ReplacesAmmo(const TechnoClass& unit) {
    return Active(YR_CT_CAN_FIRE) && unit.Fetch_RTTI()==RTTI_AIRCRAFT && unit.House &&
        (Run(YR_CT_CAN_FIRE,unit.House,"",const_cast<TechnoClass*>(&unit),nullptr,-1.)&YR_CT_NO_AMMO);
}
void RecordHit(TechnoClass& victim,TechnoClass& attacker,int incoming,int weapon,int damage) {
    if (damage>0 && &victim!=&attacker && victim.IsActive && !victim.IsInLimbo && victim.Strength>0)
        Run(YR_CT_REFLECT,victim.House,victim.Techno_Type_Class()->Name(),&victim,&attacker,
            damage,nullptr,nullptr,incoming,weapon);
}
// A truck has exactly four persistent native ore amounts. A slot may
// aggregate multiple ore types, so all four balances are needed per query.
double Gather(const TechnoClass& unit,int ore,Cargo* draw) {
    const auto event=draw?YR_CT_CARGO:YR_CT_GATHER;
    if (!Active(event) || !unit.House || !RulesActive()) return -1;
    auto& actor=const_cast<TechnoClass&>(unit);
    double held[4]{},out=0;
    for (int i=0;i<4;++i) held[i]=actor.Storage.Get_Amount(i);
    if (!(Run(event,unit.House,unit.Techno_Type_Class()->Name(),&actor,nullptr,ore,nullptr,&out,-1,-1,
        nullptr,held,draw?draw->capacities:nullptr,draw?draw->groups:nullptr,draw?draw->styles:nullptr,
        1.,nullptr,draw?&draw->unloadWait:nullptr)&YR_CT_HANDLED)) return -1;
    if (draw) for (int i=0;i<4;++i) if (unsigned(draw->groups[i])<4)
        draw->amounts[draw->groups[i]]+=held[i];
    return out;
}
int Unload(StorageClass& storage,HouseClass* owner,int first,bool& changed,TechnoClass* receiver,const TechnoTypeClass* vehicle) {
    // Four fixed native slots. Skip only a full converted channel, so it
    // cannot starve another ore on the same unloading visit.
    if (first<0 || !Active(YR_CT_HARVEST)) return first;
    for (int i=first;i<4 && i<Tiberiums.Count();++i) {
        const auto amount=storage.Get_Amount(i);
        if (!(amount>0)) continue;
        const float request=vehicle ? RuleViews::DumpAmount(vehicle,amount) : amount;
        // Only a partial dump needs the original float balances for rounding.
        // The public stored array always describes all four native channels.
        double held[4];
        if (request<amount)
            for (int j=0;j<4;++j) held[j]=storage.Get_Amount(j);
        double delivered=0;
        if (!Tiberiums[i] || !(Run(YR_CT_HARVEST,owner,Tiberiums[i]->Name(),receiver,nullptr,
                request,nullptr,&delivered,-1,-1,nullptr,request<amount ? held : nullptr)&YR_CT_HANDLED)) return i;
        if (delivered>0 && delivered<=request && storage.Decrease_Amount(float(delivered),i)>0) {
            changed=true;
            if (vehicle) return -1; // One successful channel per dump animation.
        }
    }
    return -1;
}
static const YR_CounterReadV1* Reader() {
    static uint64_t revision{};
    static const YR_CounterReadV1* api{};
    auto& mod=GameModule();
    if (revision!=mod.ServiceRevision()) {
        revision=mod.ServiceRevision();
        api=static_cast<const YR_CounterReadV1*>(mod.FindService(YR_COUNTER_SERVICE,1,sizeof(YR_CounterReadV1)));
    }
    return api && api->base.base.base.base.struct_size>=sizeof(*api) ? api : nullptr;
}
double RebateBeforeHit(TechnoClass& shooter,TechnoClass& victim,const char* weapon) {
    const auto* api=Reader();
    if (!api || !api->rebate) return -1.; // Earlier service takes pre-hit HP only.
    const auto* type=shooter.Techno_Type_Class();
    if (!type) return 0.;
    Context c{};
    c.unit=&shooter;
    c.target=&victim;
    c.house=shooter.House;
    c.other=victim.House;
    c.readonly=true;
    c.at[YR_CT_UNIT]=&shooter.CounterData;
    c.at[YR_CT_TARGET]=&victim.CounterData;
    if (c.house) c.at[YR_CT_HOUSE]=&c.house->CounterData;
    if (c.other) c.at[YR_CT_TARGET_HOUSE]=&c.other->CounterData;
    YR_CounterEventV1 e{};
    e.struct_size=sizeof(e);
    e.id=weapon;
    e.unit=type->Name();
    e.max_health=type->MaxStrength;
    e.context=&c;
    e.sample=sample;e.read_source=readSource;e.echo_live=echoLive;
    e.get=get;
    const double value=api->rebate(&e);
    return std::isfinite(value) && value>0 ? value : 0.;
}
void DrawBars(const TechnoClass& unit,void* context,YR_CounterPaintV1 paint) {
    if (!RulesActive() || !unit.House || !paint) return;
    const auto* api=Reader();
    if (!api || !api->bars) return;
    const auto* type=unit.Techno_Type_Class();
    if (!type) return;
    Context c{};
    c.unit=const_cast<TechnoClass*>(&unit);
    c.house=unit.House;
    c.target=unit.TarCom && unit.TarCom->Is_Techno() ? static_cast<TechnoClass*>(unit.TarCom) : nullptr;
    c.readonly=true;
    c.at[YR_CT_UNIT]=&c.unit->CounterData;
    c.at[YR_CT_HOUSE]=&unit.House->CounterData;
    YR_CounterEventV1 e{};
    e.struct_size=sizeof(e);
    e.frame=Frame;
    e.unit=type->Name();
    e.health=unit.Strength;
    e.max_health=type->MaxStrength;
    e.context=&c;
    e.get=get;
    e.sample=sample;e.read_source=readSource;e.echo_live=echoLive;
    api->bars(&e,unit.Fetch_RTTI()==RTTI_INFANTRY,context,paint);
}
bool MissionPage(YR_MissionPageV1& out) {
    if (!PlayerPtr || !PlayerPtr->CounterData || Session.MultiplayerObserver || (!RulesActive() && !SyncedRulesActive())) return false;
    const auto* api=Lookup<YR_MissionDisplayV1>(YR_MISSION_DISPLAY_SERVICE,1);
    if (!api || !api->page) return false;
    Context ctx{};
    ctx.at[YR_CT_HOUSE]=&PlayerPtr->CounterData;
    ctx.readonly=true;
    YR_CounterEventV1 e{};
    e.struct_size=sizeof e;
    e.context=&ctx;
    e.get=get;
    e.frame=Frame;
    e.amount=PlayerPtr->Available_Money();
    return api->page(&e,&out) && unsigned(out.rows)<=32 && unsigned(out.count)<=64 &&
        out.x>=-4096 && out.x<=4096 && out.y>=-4096 && out.y<=4096;
}
bool Instant(const char* id) {
    if (!Active(YR_CT_SUPER_CHECK) || (!RulesActive() && !SyncedRulesActive())) return false;
    const auto* api=Policy();
    return api && api->struct_size>=offsetof(YR_CounterPolicyV1,slots) && api->instant && api->instant(id);
}
void Action(const char* id,HouseClass* actor,int from,int to,int amount) {
    if (!id || !id[0] || strnlen(id,32)>=32 || from < -1 || to < -1 ||
        from>=Houses.Count() || to>=Houses.Count()) return;
    Run(YR_CT_ACTION,from==-1 ? actor : Houses[from],id,nullptr,nullptr,amount,to==-1 ? nullptr : Houses[to]);
}
}
