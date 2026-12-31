// SPDX-License-Identifier: GPL-3.0-or-later
// Included in GameExtensions::Units after the session type-name index.
namespace Death {
enum class Action { Kill,Vanish,Sell };
struct Query {
    std::vector<std::string> ids;
    unsigned houses=1;
    bool any{},limbo{};
};
struct RuleSet {
    Action action{};
    bool external{},overrideBound{},legacy{},moneyFact{},powerFact{},externalLimbo{};
    int animation=-1;
    bool limbo{},ammo{},human{},computer{},ignoreExit{};
    int delay{},power{},low=-1,high=-1;
    Query exists,missing;
    std::vector<int> animations;
    // First owner test in a frame defines the result for that type and
    // owner, even when the first removal itself changes power or funds.
    struct Verdict { int frame=-1,owner=-1; bool value{}; };
    Verdict cache[32]{};
};
std::unordered_map<const TechnoTypeClass*,RuleSet> types;
YR::ECS::HiddenActorTurn hidden;
using Decision = YR::ECS::EffectTurn<TechnoClass,true>;
std::uint64_t revision{};
constexpr int Invalidated=-2; // different from the provider declining a decision
bool overrideReady=false;
void Clear() {
    ++revision;
    hidden.Clear();
    for (auto& entry:types) for (auto& v:entry.second.cache) v={};
}
void BindLegacy(const TechnoTypeClass& type,const YR_SidebarConfigV2& cfg) {
    types.erase(&type);
    if (!cfg.read) return;
    auto read=[&](const char* key,bool global=false) {
        char buf[2048]{};
        auto get=[&](const char* section) {
            return cfg.read(cfg.context,YR_INI_MAP,section,key,buf,sizeof buf) ||
                cfg.read(cfg.context,YR_INI_RULES,section,key,buf,sizeof buf);
        };
        if (!get(type.Name()) && !(global && get("CombatDamage"))) return std::string{};
        if (!std::memchr(buf,0,sizeof buf)) return std::string{};
        std::string text(buf);
        const auto start=text.find_first_not_of(" \t");
        return start==std::string::npos ? std::string{} : text.substr(start,text.find_last_not_of(" \t")-start+1);
    };
    auto behavior=read("AutoDeath.Behavior");
    RuleSet r;
    r.legacy=true;
    if (!_stricmp(behavior.c_str(),"Vanish")) r.action=Action::Vanish;
    else if (!_stricmp(behavior.c_str(),"Sell")) r.action=Action::Sell;
    else if (_stricmp(behavior.c_str(),"Kill")) return;
    auto flag=[&](const char* key,bool fallback=false,bool global=false) {
        const auto s=read(key,global);
        if (!_stricmp(s.c_str(),"yes") || !_stricmp(s.c_str(),"true") || s=="1") return true;
        if (!_stricmp(s.c_str(),"no") || !_stricmp(s.c_str(),"false") || s=="0") return false;
        return fallback;
    };
    auto number=[&](const char* key,int fallback) {
        const auto s=read(key);
        int value{};
        const auto end=s.data()+s.size();
        auto result=std::from_chars(s.data(),end,value);
        return result.ec==std::errc{} && result.ptr==end ? value : fallback;
    };
    auto list=[&](const char* key,auto consume) {
        const auto text=read(key);
        auto pos=text.find_first_not_of(", \t");
        while (pos!=std::string::npos) {
            const auto end=text.find_first_of(", \t",pos);
            const auto word=text.substr(pos,end-pos);
            if (_stricmp(word.c_str(),"none") && _stricmp(word.c_str(),"<none>")) consume(word);
            pos=text.find_first_not_of(", \t",end);
        }
    };
    r.limbo=flag("AutoDeath.AllowLimboed",true,true);
    r.ammo=flag("AutoDeath.OnAmmoDepletion");
    const bool change=flag("AutoDeath.OnOwnerChange");
    r.human=flag("AutoDeath.OnOwnerChange.HumanToComputer",change);
    r.computer=flag("AutoDeath.OnOwnerChange.ComputerToHuman",change);
    r.ignoreExit=flag("AutoDeath.OnOwnerChange.IgnoreRevertOnExit",false,true);
    r.delay=number("AutoDeath.AfterDelay",0);
    r.low=number("AutoDeath.PlayerMoney.Min",-1);
    r.high=number("AutoDeath.PlayerMoney.Max",-1);
    const auto power=read("AutoDeath.PlayerPowerState");
    r.power=!_stricmp(power.c_str(),"Full") ? 1 : !_stricmp(power.c_str(),"Low") ? -1 : 0;
    list("AutoDeath.VanishAnimation",[&](const auto& s) {
        const auto index=int(AnimTypeClass::From_Name(s.c_str()));
        if (index>=0) r.animations.push_back(index);
    });
    auto query=[&](Query& q,const std::string& prefix,bool any) {
        list(prefix.c_str(),[&](const auto& s){q.ids.push_back(s);});
        if (q.ids.empty()) return;
        q.any=flag((prefix+".Any").c_str(),any);
        q.limbo=flag((prefix+".AllowLimboed").c_str(),false,true);
        const auto key=prefix+".Houses";
        if (!read(key.c_str()).empty()) q.houses=0;
        list(key.c_str(),[&](const auto& s) {
            if (!_stricmp(s.c_str(),"owner")) q.houses|=1;
            else if (!_stricmp(s.c_str(),"allies")) q.houses|=2;
            else if (!_stricmp(s.c_str(),"enemies")) q.houses|=4;
            else if (!_stricmp(s.c_str(),"team")) q.houses|=3;
            else if (!_stricmp(s.c_str(),"others")) q.houses|=6;
            else if (!_stricmp(s.c_str(),"all")) q.houses=7;
        });
    };
    query(r.exists,"AutoDeath.TechnosExist",true);
    query(r.missing,"AutoDeath.TechnosDontExist",false);
    types.emplace(&type,std::move(r));
}
void Bind(const TechnoTypeClass& type,const YR_SidebarConfigV2& cfg) {
    ++revision;
    YR_DeathPlanV1 plan{};
    const auto valid=[&] {
        return (plan.enabled|plan.limbo|plan.money|plan.power)<=1 && B3::Text(plan.vanish_animation);
    };
    const YR_UnitBindV1 request{sizeof(request),YR_PLAN_DEATH,&cfg,type.Name(),0};
    const bool overridden=overrideReady && B3::OverrideBind(request,plan,false) && valid();
    if (!overridden) {
        // Avoid the generic dispatcher: it would ask a declining override twice.
        plan={};
        const auto* api=B3::Plans();
        const B3::ManifestSource source{false,GameModule().ServiceRevision()};
        if (!api || !api->decide || !source.Read(YR_PLAN_DEATH,cfg,type.Name(),plan) || !valid()) {
            BindLegacy(type,cfg);
            return;
        }
    }
    if (!plan.enabled) { types.erase(&type); return; }
    // Keep only the compatibility rule for an individual declined decision.
    // No legacy condition or random draw runs on an accepted decision.
    BindLegacy(type,cfg);
    auto& r=types[&type];
    r.external=true;
    r.overrideBound=overridden;
    r.externalLimbo=plan.limbo!=0;
    r.moneyFact=plan.money!=0;
    r.powerFact=plan.power!=0;
    if (*plan.vanish_animation) r.animation=int(AnimTypeClass::From_Name(plan.vanish_animation));
}
bool Present(const TechnoTypeClass& type,HouseClass& h,bool limbo) {
    const int i=type.Fetch_Heap_ID();
    if (i<0) return false;
    switch (type.Fetch_RTTI()) {
    case RTTI_BUILDINGTYPE: return (limbo ? h.BQuantity.Peek(i) : h.ABQuantity.Peek(i))>0;
    case RTTI_UNITTYPE: return (limbo ? h.UQuantity.Peek(i) : h.AUQuantity.Peek(i))>0;
    case RTTI_INFANTRYTYPE: return (limbo ? h.IQuantity.Peek(i) : h.AIQuantity.Peek(i))>0;
    case RTTI_AIRCRAFTTYPE: return (limbo ? h.AQuantity.Peek(i) : h.AAQuantity.Peek(i))>0;
    default: return false;
    }
}
static int32_t __cdecl Owned(void* ctx,const char* id,uint32_t limbo) {
    if (!ctx || !id || limbo>1) return -1;
    const auto row=names.find(id);
    return row==names.end() ? -1 : int(Present(*row->second,**static_cast<HouseClass**>(ctx),limbo!=0));
}
int QueryDecision(const RuleSet& r,TechnoClass& actor,HouseClass* next) {
    HouseClass* owner=actor.House;
    YR_UnitFactsV1 facts{sizeof(facts),uint32_t(next ? YR_DECIDE_OWNER : YR_DECIDE_DEATH),
        actor.Techno_Type_Class()->Name(),actor.Fetch_ID(),int(Frame),-1,{}};
    auto& d=facts.data.death;
    d.elapsed=actor.AutoDeathSince<0 ? 0u : unsigned(Frame)-unsigned(actor.AutoDeathSince);
    d.pending=actor.AutoDeathSince==-2;
    d.hidden=actor.IsInLimbo;
    d.passenger=actor.Transporter!=nullptr;
    d.restoring=restoringPassenger==&actor;
    d.human=owner->Is_Human_Player();
    d.next_human=next && next->Is_Human_Player();
    d.capacity=actor.Techno_Type_Class()->MaxAmmo;
    d.ammo=actor.Ammo;
    if (r.moneyFact) d.money=owner->Available_Money();
    if (r.powerFact) d.full_power=owner->Power_Fraction()>=1.;
    d.context=&owner;
    d.present=Owned;
    if (r.overrideBound) {
        int result;
        return B3::OverrideDecide(facts,0,next ? (d.pending ? 2 : 1) : 3,result) ? result : -1;
    }
    const auto* api=B3::Plans();
    if (!api || !api->decide) return -1;
    YR_UnitChoiceV1 answer{sizeof(answer),-1};
    try {
        return api->decide(&facts,&answer)==1 && answer.struct_size==sizeof(answer) &&
            unsigned(answer.value)<=(next ? 1u : 3u) && B3::Plans()==api ? answer.value : -1;
    } catch (...) { return -1; }
}
int Decide(const RuleSet& r,TechnoClass& actor,HouseClass* next) {
    // Only external rules enter here. Do not interpret a stale reply as
    // permission to consult a rule removed during the callback.
    Decision turn(&actor);
    if (!turn.Live()) return Invalidated;
    const auto epoch=revision;
    const auto* owner=actor.House;
    const auto* type=actor.Techno_Type_Class();
    const auto result=QueryDecision(r,actor,next);
    if (!turn.Live() || epoch!=revision || owner!=actor.House ||
        type!=actor.Techno_Type_Class()) return Invalidated;
    return result;
}
bool Test(const Query& q,HouseClass& owner,bool missing) {
    if (q.ids.empty() || !q.houses) return false;
    for (const auto& id:q.ids) {
        const auto row=names.find(id);
        if (row==names.end()) return false;
        bool found=(q.houses&1) && Present(*row->second,owner,q.limbo);
        if (!found && (q.houses&6)) for (int i=0;i<Houses.Count();++i) {
            auto* other=Houses[i];
            if (!other || other==&owner || !(q.houses&(owner.Is_Ally(other)?2:4))) continue;
            if (Present(*row->second,*other,q.limbo)) { found=true; break; }
        }
        if ((found!=missing)==q.any) return q.any;
    }
    return !q.any;
}
bool ReadsOwner(const RuleSet& r) {
    return r.power || r.low!=-1 || r.high!=-1 || !r.exists.ids.empty() || !r.missing.ids.empty();
}
bool OwnerTest(RuleSet& r,HouseClass& owner) {
    if (!ReadsOwner(r)) return false;
    auto& cache=r.cache[unsigned(owner.HeapID)&31];
    if (cache.frame==Frame && cache.owner==owner.ID) return cache.value;
    bool due=r.power && (r.power>0 ? owner.Power_Fraction()>=1. : Frame && owner.Power_Fraction()<1.);
    if (!due && (r.low!=-1 || r.high!=-1)) {
        const int money=owner.Available_Money();
        due=(r.low==-1 || money>=r.low) && (r.high==-1 || money<=r.high);
    }
    due=due || Test(r.missing,owner,true) || Test(r.exists,owner,false);
    cache={int(Frame),owner.ID,due};
    return due;
}
int Key(const TechnoTypeClass& type) {
    return (int(type.Fetch_RTTI())<<24)|(type.Fetch_Heap_ID()&0xffffff);
}
}

int VirtualVanishDelay(const BuildingTypeClass& type) {
    // Ledger-only deliveries have neither a map actor nor an object AI turn.
    // Use the same resolved type, including the global AllowLimboed default.
    const auto it=Death::types.find(&type);
    if (it==Death::types.end()) return 0;
    const auto& r=it->second;
    return r.legacy && r.action==Death::Action::Vanish && (r.external ? r.externalLimbo : r.limbo)
        ? r.delay : 0;
}
void ForgetDeath(TechnoClass& actor) {
    Death::Decision::Retire(&actor);
    if (!Death::hidden.Empty()) Death::hidden.Remove(actor.Fetch_ID());
}
void HiddenDeath(TechnoClass& actor) {
    Death::Decision::Retire(&actor);
    if (Death::types.empty() || !actor.IsInLimbo || !actor.IsActive || actor.DestructionSettled ||
        actor.Strength<=0 || actor.AutoDeathSince==-3 || !RulesActive()) return;
    auto it=Death::types.find(actor.Techno_Type_Class());
    if (it==Death::types.end() || !(it->second.external ? it->second.externalLimbo : it->second.limbo)) return;
    if (actor.AutoDeathType!=Death::Key(*it->first)) {
        actor.AutoDeathType=Death::Key(*it->first);
        actor.AutoDeathSince=Frame;
    }
    Death::hidden.Add(actor.Fetch_ID());
}
void DeathOwner(TechnoClass& actor,HouseClass* next) {
    if (Death::types.empty() || !next || !actor.House || actor.House==next ||
        actor.DestructionSettled || actor.AutoDeathSince==-3 || !RulesActive()) return;
    const auto it=Death::types.find(actor.Techno_Type_Class());
    if (it==Death::types.end()) return;
    const auto& r=it->second;
    if (r.external) {
        const int intent=Death::Decide(r,actor,next);
        if (intent==Death::Invalidated) return;
        if (intent==2 && actor.AutoDeathSince==-2) actor.AutoDeathSince=-1;
        if (intent==1) {
            actor.AutoDeathType=Death::Key(*it->first);
            actor.AutoDeathSince=-2;
        }
        if (intent>=0 || !r.legacy) return;
    }
    if ((!r.limbo && actor.Transporter && restoringPassenger!=&actor) ||
        (r.ignoreExit && restoringPassenger==&actor)) return;
    const bool human=actor.House->Is_Human_Player();
    if ((r.human && r.computer) || (human!=next->Is_Human_Player() && (human?r.human:r.computer))) {
        actor.AutoDeathType=Death::Key(*it->first);
        actor.AutoDeathSince=-2;
    }
}
// The caller has resolved the rule. Never borrow DLL data across a
// sale, damage notification, animation constructor or object deletion.
static bool ExecuteDeath(TechnoClass& actor,bool hidden,Death::Action action,int animation,
                         const std::vector<int>* choices,int retrySince) {
    using YR::Common::Combat::Engine::Identity;
    const Identity self(&actor);
    actor.AutoDeathSince=-3;
    if (!hidden && action==Death::Action::Sell && actor.Fetch_RTTI()==RTTI_BUILDING &&
        static_cast<BuildingClass&>(actor).HasBuildupData) {
        if (actor.CurrentMission!=MISSION_DECONSTRUCTION && actor.MissionQueue!=MISSION_DECONSTRUCTION)
            actor.Sell_Back(1);
        if (!self.Matches(&actor)) return true;
        if (actor.CurrentMission==MISSION_DECONSTRUCTION || actor.MissionQueue==MISSION_DECONSTRUCTION) return false;
        // Keep the independent type timer when only an effect requested this sale.
        actor.AutoDeathSince=retrySince;
        return false;
    }
    if (!hidden && action!=Death::Action::Vanish && Rule && Rule->C4Warhead) {
        int damage=actor.Strength;
        const auto result=actor.Take_Damage(damage,0,Rule->C4Warhead,nullptr,true,false,nullptr);
        if (result!=RESULT_DESTROYED && self.Matches(&actor) && actor.Strength>0) actor.AutoDeathSince=retrySince;
        return true;
    }
    // Preserve the type rule's random draw only on the original vanish path.
    if (!hidden && (animation>=0 || (choices && !choices->empty()))) {
        const int i=animation>=0 ? animation : (*choices)[Random_Pick(0,int(choices->size())-1)];
        auto* owner=actor.House;
        if (unsigned(i)<unsigned(AnimTypes.Count()) && AnimTypes[i])
            if (auto* anim=new AnimClass(AnimTypes[i],actor.Center_Coord())) anim->Owner=owner;
        if (!self.Matches(&actor)) return true;
    }
    if (actor.Fetch_RTTI()==RTTI_BUILDING && actor.BunkerLinkedItem) static_cast<BuildingClass&>(actor).UnloadBunker();
    if (!self.Matches(&actor)) return true;
    if (hidden && actor.Is_Foot()) {
        auto& rider=static_cast<FootClass&>(actor);
        if (rider.ParasiteImUsing && rider.ParasiteImUsing->Victim) rider.ParasiteImUsing->ExitUnit();
        if (!self.Matches(&actor)) return true;
        if (TechnoClass* host=actor.Transporter) {
            const Identity carrier(host);
            host->Cargo.Detach(&rider);
            if (!self.Matches(&actor)) return true;
            if (rider.Transporter==host) rider.Transporter=nullptr;
            rider.IsInTransport=false;
            if (carrier.Matches(host) && host->House) host->House->RecalcPower=true;
            if (carrier.Matches(host) && host->Is_Foot() && host->Techno_Type_Class()->Gunner) {
                auto& vehicle=static_cast<FootClass&>(*host);
                vehicle.RemoveGunner(&rider);
                if (carrier.Matches(host)) {
                    auto* last=host->Cargo.Attached_Object();
                    for (int left=host->Cargo.How_Many();last && left>1 && last->Next && last->Next->Is_Foot();--left)
                        last=static_cast<FootClass*>(last->Next);
                    if (last) vehicle.ReceiveGunner(last);
                }
            }
        }
        if (!self.Matches(&actor)) return true;
    }
    if (actor.Cargo.Is_Something_Attached()) actor.Kill_Cargo(&actor);
    if (!self.Matches(&actor)) return true;
    if (!actor.IsInLimbo) {
        actor.Stun();
        if (!self.Matches(&actor)) return true;
        actor.Limbo();
        if (!self.Matches(&actor)) return true;
    }
    actor.RegisterDestruction(nullptr);
    if (self.Matches(&actor) && actor.IsActive) actor.Delete_Me();
    return true;
}
void EffectDeath(TechnoClass& actor,uint32_t behavior,const char* const* art,uint32_t count) {
    if (!RulesActive() || actor.AutoDeathSince==-3 || !actor.House || !actor.IsActive ||
        actor.IsInLimbo || actor.IsInTransport || actor.DestructionSettled || actor.Strength<=0 ||
        behavior<YR_AE_DEATH_KILL || behavior>YR_AE_DEATH_SELL) return;
    const auto action=behavior==YR_AE_DEATH_VANISH ? Death::Action::Vanish :
        behavior==YR_AE_DEATH_SELL ? Death::Action::Sell : Death::Action::Kill;
    int animation=-1;
    if (action==Death::Action::Vanish && count && art) {
        const auto* name=art[count==1 ? 0 : Random_Pick(0,int(count)-1)];
        if (name && *name) animation=int(AnimTypeClass::From_Name(name));
    }
    if (GameTrace::effectEvents)
        std::fprintf(GameTrace::effectEvents,"effect-death %d %d %u %d\n",Frame,actor.Fetch_ID(),behavior,animation);
    ExecuteDeath(actor,false,action,animation,nullptr,actor.AutoDeathSince);
}
bool DeathTick(TechnoClass& actor) {
    // Reentrant capture or conversion during Sell/Take_Damage must not
    // re-arm the same removal before the original callback returns.
    if (actor.AutoDeathSince==-3 || !actor.IsActive || !actor.House || actor.Strength<=0 ||
        actor.DestructionSettled || !RulesActive()) return false;
    auto* type=actor.Techno_Type_Class();
    auto it=Death::types.find(type);
    if (it==Death::types.end()) {
        if (actor.AutoDeathType!=-1) actor.AutoDeathSince=actor.AutoDeathType=-1;
        return false;
    }
    auto& r=it->second;
    const bool hidden=actor.IsInLimbo;
    if (hidden && !(r.external ? r.externalLimbo : r.limbo)) return false;
    const int key=Death::Key(*type);
    if (actor.AutoDeathType!=key || actor.AutoDeathSince==-1) {
        actor.AutoDeathType=key;
        actor.AutoDeathSince=Frame;
    }
    const int intent=r.external ? Death::Decide(r,actor,nullptr) : -1;
    if (intent==0 || intent==Death::Invalidated) return false;
    if (intent<0 && (!r.legacy || (hidden && !r.limbo))) return false;
    if (intent<0 && actor.AutoDeathSince!=-2 && !(r.ammo && type->MaxAmmo>0 && actor.Ammo<=0) &&
        !(r.delay>0 && unsigned(Frame)-unsigned(actor.AutoDeathSince)>=unsigned(r.delay)) &&
        !Death::OwnerTest(r,*actor.House)) return false;

    const auto action=intent>0 ? Death::Action(intent-1) : r.action;
    return ExecuteDeath(actor,hidden,action,intent>0 ? r.animation : -1,
                        intent>0 ? nullptr : &r.animations,-2);
}
void TickHiddenDeaths() {
    if (Death::hidden.Empty() || !RulesActive()) return;
    Death::hidden.Run([](int id) {
        const auto* entry=TargetTracker.Find_Index(id);
        auto* raw=entry ? entry->Data : nullptr;
        if (!raw || !raw->Is_Techno() || raw->Fetch_ID()!=id ||
            !static_cast<TechnoClass*>(raw)->IsInLimbo) return true;
        return DeathTick(*static_cast<TechnoClass*>(raw));
    });
}
