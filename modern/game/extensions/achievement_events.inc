// SPDX-License-Identifier: GPL-3.0-or-later
// Included inside GameExtensions::Control. Local account observation only.
namespace {
enum EventRole : unsigned { EHero=1, ETanya=2, ERed=4, ETank=8, EMCV=16, EHarvester=32, EYard=64, ELab=128 };
struct EventProfile {
    bool enabled{};
    std::map<std::string,std::set<std::string,std::less<>>,std::less<>> groups;
    std::vector<std::string> powers;
    std::map<const TechnoTypeClass*,unsigned> roles;
    std::map<const TechnoTypeClass*,int> owned;
    int64_t heroes{},combat{},mcvs{};
    std::map<int,const HouseClass*> houses;
} eventProfile;
std::string EventLower(std::string text) { for (auto& c:text) if(c>='A' && c<='Z') c+=32; return text; }
bool EventEnemy(const HouseClass* home,const HouseClass* other) {
    return home && other && home!=other && other->Class && !other->Class->IsMultiplayPassive && !home->Is_Ally(other);
}
int64_t EventBit(const HouseClass* h) { return h && int(h->HeapID)>=0 && int(h->HeapID)<63 ? int64_t{1}<<int(h->HeapID) : 0; }
unsigned EventRoleOf(const TechnoTypeClass* type) {
    const auto it=eventProfile.roles.find(type);return it==eventProfile.roles.end()?0:it->second;
}
void EventArmy() {
    if(resultState.frozen)return;
    resultState.flags["HeroOnly"]=eventProfile.heroes>0 && eventProfile.heroes==eventProfile.combat;
    const auto kills=resultState.flags["EnemyUnitsKilled"];
    resultState.flags["HeroKillPercent"]=kills>0?100*resultState.flags["HeroKills"]/kills:0;
    resultState.flags["TanyaKillPercent"]=kills>0?100*resultState.flags["TanyaKills"]/kills:0;
}
void RefreshEventType(const TechnoTypeClass* type) {
    auto* h=ProfileOwner();if(!type || !h)return;
    const int n=(std::max)(0,YR::Common::Owned(*h,YR::Common::TypeKey::From(*type)));
    auto& previous=eventProfile.owned[type];const auto delta=int64_t(n)-previous;previous=n;
    const auto role=EventRoleOf(type);
    if(role&EMCV)eventProfile.mcvs+=delta;
    if(type->Fetch_RTTI()!=RTTI_BUILDINGTYPE) {
        if(role&EHero)eventProfile.heroes+=delta;
        if(!(role&EHarvester) || (role&EHero))eventProfile.combat+=delta;
    }
    EventArmy();
}
void EventObjects(const YR::Common::ObjectNotice& notice) noexcept {
    try {
        if(!TrackingEvents())return;
        auto* h=ProfileOwner();
        if(notice.ownerId!=h->Fetch_ID() && notice.previousOwnerId!=h->Fetch_ID())return;
        const auto* object=YR::Common::Resolve(notice.subject).object;
        const TechnoTypeClass* type=object?object->Techno_Type_Class():nullptr;
        if(!type && notice.type.id>=0) {
            const auto id=notice.type.id;
            switch(notice.type.category) {
            case RTTI_INFANTRYTYPE:if(id<InfantryTypes.Count())type=InfantryTypes[id];break;
            case RTTI_UNITTYPE:if(id<UnitTypes.Count())type=UnitTypes[id];break;
            case RTTI_AIRCRAFTTYPE:if(id<AircraftTypes.Count())type=AircraftTypes[id];break;
            case RTTI_BUILDINGTYPE:if(id<BuildingTypes.Count())type=BuildingTypes[id];break;
            default:break;
            }
        }
        if(type)RefreshEventType(type);
        if(notice.event==YR::Common::ObjectEvent::OwnerChanged && object && type &&
            notice.ownerId==h->Fetch_ID() && EventRoleOf(type)&EYard) {
            const auto priorIt=eventProfile.houses.find(notice.previousOwnerId);
            const auto* prior=priorIt==eventProfile.houses.end()?nullptr:priorIt->second;
            if(EventEnemy(h,prior) && (notice.ownership==YR::Common::OwnerReason::PermanentControl || notice.ownership==YR::Common::OwnerReason::Capture))
                ++resultState.flags["CapturedYards"];
        }
        if(notice.event==YR::Common::ObjectEvent::Removed && notice.reason==YR::Common::RemovalReason::Sold && type &&
            notice.ownerId==h->Fetch_ID() && EventRoleOf(type)&EYard)resultState.flags["SoldYard"]=1;
        if(resultState.value.building_losses>0 && h->Buildings.Count()==1)resultState.flags["OneBuilding"]=1;
        resultState.flags["FinalYards"]=h->ConYards.Count();
        if(h->ConYards.Count())resultState.flags["HadBase"]=1;
        else if(resultState.flags["HadBase"])resultState.flags["LostBase"]=1;
        NotifyResult(2);
    } catch(...) {} // Account observation must never unwind through the simulation.
}
void EventScenario(const YR::Common::ScenarioNotice& notice) noexcept {
    using Event=YR::Common::ScenarioEvent;
    if(!eventProfile.enabled || (notice.event!=Event::Ready && notice.event!=Event::Restored))return;
    if(!YR::Common::ObserveObjects(28,EventObjects))eventProfile.enabled=false;
}
bool SubscribeEventProfile() {
    static bool attached=false;
    if(!attached)attached=YR::Common::ObserveScenario(28,EventScenario);
    return attached;
}
void ConfigureEventProfile(const YR_SidebarConfigV2* cfg) {
    eventProfile={};
    const auto get=[&](const char* section,const char* key) {
        char text[4096]{};if(!cfg->read(cfg->context,YR_INI_MAP,section,key,text,sizeof text))
            cfg->read(cfg->context,YR_INI_RULES,section,key,text,sizeof text);
        text[sizeof(text)-1]=0;return std::string(text);
    };
    const auto enabled=EventLower(get("AchievementSystem","TrackBattleChallenges"));
    eventProfile.enabled=enabled=="yes" || enabled=="true" || enabled=="1";

    for(const char* name:{"HeroTypes","HeroDescriptions","ExcludedHeroes","TankTypes","TankDescriptions","TanyaTypes","RedVanguardTypes","BruteTypes","SovietWarFactories","MindCountries","ChinaCountries","OverloadTypes","OverheatTypes","OverheatWarheads","OilTypes","DroneTypes","GhostTypes","GhostAnimations","SoulCitizenTypes","NuclearUpgradeTypes","DesolatorTypes","LabTypes","PowerCountries","PacificCountries"}) {
        std::stringstream input(get("AchievementChallengeTypes",name));std::string item;
        while(std::getline(input,item,',')) {
            const auto first=item.find_first_not_of(" \t\r\n"),last=item.find_last_not_of(" \t\r\n");
            if(first==item.npos)continue;item=EventLower(item.substr(first,last-first+1));
            eventProfile.groups[name].insert(item);if(!strcmp(name,"PowerCountries"))eventProfile.powers.push_back(item);
        }
    }
    if(!eventProfile.enabled)return;
    for(int i=0;i<Houses.Count();++i)if(Houses[i])eventProfile.houses[Houses[i]->Fetch_ID()]=Houses[i];
    // One pass over registered types on configure/load. Native per-type counters
    // restore the derived army cache without scanning live objects or retaining them.
    const auto classify=[&](const TechnoTypeClass* type) {
        if(!type)return;unsigned role=0;const auto kind=type->Fetch_RTTI();const auto* id=type->Name();
        char label[256]{};uint32_t info{};const auto key=YR::Common::TypeKey::From(*type).UnscoredIndex();
        if(key>=0)TechnoRefs::TypeInfo(key%4,key/4,label,sizeof label,&info);
        if((EventTypeInGroup("HeroTypes",id) || ((info&YR_TYPE_LABEL_VALID) && EventTypeInGroup("HeroDescriptions",label))) && !EventTypeInGroup("ExcludedHeroes",id))role|=EHero;
        if(EventTypeInGroup("TanyaTypes",id))role|=ETanya;
        if(EventTypeInGroup("RedVanguardTypes",id))role|=ERed;
        if(EventTypeInGroup("TankTypes",id) || ((info&YR_TYPE_LABEL_VALID) && EventTypeInGroup("TankDescriptions",label)))role|=ETank;
        if(kind==RTTI_UNITTYPE) {
            const auto* unit=static_cast<const UnitTypeClass*>(type);
            if(unit->Harvester || unit->Weeder)role|=EHarvester;
            if(type->DeploysInto && type->DeploysInto->IsConstructionYard)role|=EMCV;
        }
        if(kind==RTTI_BUILDINGTYPE) {
            if(static_cast<const BuildingTypeClass*>(type)->IsConstructionYard)role|=EYard;
            if(EventTypeInGroup("LabTypes",id))role|=ELab;
        }
        eventProfile.roles[type]=role;RefreshEventType(type);
    };
    for(int i=0;i<InfantryTypes.Count();++i)classify(InfantryTypes[i]);
    for(int i=0;i<UnitTypes.Count();++i)classify(UnitTypes[i]);
    for(int i=0;i<AircraftTypes.Count();++i)classify(AircraftTypes[i]);
    for(int i=0;i<BuildingTypes.Count();++i)classify(BuildingTypes[i]);
    if(YR::Common::Scenario().phase==YR::Common::Phase::Running) {
        YR::Common::StopObservingObjects(28,EventObjects);
        if(!YR::Common::ObserveObjects(28,EventObjects))eventProfile.enabled=false;
    } else if(!SubscribeEventProfile())eventProfile.enabled=false;
}
void StartEventProfile(HouseClass& h) {
    if(!eventProfile.enabled)return;
    auto& f=resultState.flags;
    f["ChallengeHistory"]=1;f["EventHistory"]=1;f["HadBase"]=h.ConYards.Count()>0;f["FinalYards"]=h.ConYards.Count();
    f["IsSoviet"]=h.Class->Side==1;f["IsMindMandate"]=EventTypeInGroup("MindCountries",h.Class->Name());
    f["OtherPower"]=!EventTypeInGroup("PowerCountries",h.Class->Name());f["IsPacific"]=EventTypeInGroup("PacificCountries",h.Class->Name());
    f["IsChina"]=EventTypeInGroup("ChinaCountries",h.Class->Name());
    int enemies=0;bool united=true;
    // Bounded roster setup once per fresh match; mutual alliances are initial facts.
    for(int i=0;i<Houses.Count();++i) {
        auto* other=Houses[i];if(!other || other==&h || !other->Class || other->Class->IsMultiplayPassive || YR::Spawn::IsInitialObserver(other) || other->IsDefeated)continue;
        if(h.Is_Ally(other))f["InitialAllies"]|=EventBit(other);
        if(!EventEnemy(&h,other))continue;++enemies;
        if(EventTypeInGroup("MindCountries",other->Class->Name()))++f["EnemyMindMandates"];
        if(!other->IsHuman && int(other->AI_Difficulty())==2) {
            if(EventTypeInGroup("PacificCountries",other->Class->Name()))++f["PacificHardAI"];
            for(size_t p=0;p<eventProfile.powers.size() && p<4;++p)if(eventProfile.powers[p]==EventLower(other->Class->Name()))f["PowerEnemyMask"]|=1<<p;
        }
        for(int j=0;j<Houses.Count();++j)if(Houses[j]!=other && EventEnemy(&h,Houses[j]) && !other->Is_Ally(Houses[j]))united=false;
    }
    f["UnitedSeven"]=enemies==7 && united;
    // Native Can_Build includes transient prerequisites. Infiltration goals use
    // country ownership masks and TechLevel, matching CanExpectToBuild semantics.
    for(int i=0;i<BuildingTypes.Count();++i) {
        const auto* type=BuildingTypes[i];if(!type || !type->Spyable || type->Level<0)continue;
        bool goal=false;
        for(int j=0;j<Houses.Count();++j) {
            const auto* other=Houses[j];if(!EventEnemy(&h,other) || YR::Spawn::IsInitialObserver(other))continue;
            const int country=int(other->Class->House);
            if(country>=0 && country<32) {
                const auto bit=uint32_t{1}<<country;
                if((unsigned(type->Ownable)&bit) && (type->RequiredHouses==DWORD(-1) || (type->RequiredHouses&bit)) &&
                    (type->ForbiddenHouses==DWORD(-1) || !(type->ForbiddenHouses&bit))) {goal=true;break;}
            }
        }
        if(goal){f["GoalI."+std::to_string(i)]=1;++f["InfiltrationGoals"];}
    }
    EventPower(h);
}
void EventProduced(const TechnoClass& unit,const HouseClass* producer) {
    if(!TrackingEvents() || producer!=ProfileOwner() || unit.House!=producer || !unit.TClass)return;
    auto& f=resultState.flags;const auto kind=unit.Fetch_RTTI();const auto role=EventRoleOf(unit.TClass);
    if(role&ELab)++f["LabsProduced"];
    if(kind==RTTI_UNIT && (role&ETank))++f["TanksProduced"];
    if(kind==RTTI_AIRCRAFT) {
        char label[256]{};uint32_t flags{};const auto key=YR::Common::TypeKey::From(*unit.TClass).UnscoredIndex();
        if(key>=0 && TechnoRefs::TypeInfo(key%4,key/4,label,sizeof label,&flags)==YR_TECHNO_OK &&
            (flags&(YR_TYPE_FIXED_WING_VALID|YR_TYPE_FIXED_WING))==(YR_TYPE_FIXED_WING_VALID|YR_TYPE_FIXED_WING))++f["FixedWingProduced"];
    }
    if(kind==RTTI_INFANTRY && EventTypeInGroup("BruteTypes",unit.TClass->Name()))++f["BrutesProduced"];
    if(kind==RTTI_BUILDING) {
        const auto* type=static_cast<const BuildingTypeClass*>(unit.TClass);
        if(type->ToBuild==RTTI_INFANTRYTYPE)++f["BarracksProduced"];
        if(EventTypeInGroup("SovietWarFactories",type->Name()))++f["SovietFactories"];
    }
    if(kind==RTTI_INFANTRY || kind==RTTI_AIRCRAFT || (kind==RTTI_UNIT && !(role&(EHarvester|EMCV))))++f["OtherNonBuilderUnits"];
    if(kind==RTTI_AIRCRAFT || (kind==RTTI_UNIT && !(role&EHarvester)))++f["OtherUnitsProduced"];
    if((role&EMCV) && f["BaseEnemyDestroyed"])f["RebuiltMCV"]=1;
    NotifyResult(2);
}
void EventEnemyKilled(const TechnoClass& victim,const TechnoClass& attacker) {
    if(!TrackingEvents() || attacker.House!=ProfileOwner() || !EventEnemy(ProfileOwner(),victim.House))return;
    auto& f=resultState.flags;
    if(victim.Fetch_RTTI()!=RTTI_BUILDING) {
        ++f["EnemyUnitsKilled"];
        if(attacker.Fetch_RTTI()==RTTI_AIRCRAFT || (attacker.TClass && attacker.TClass->JumpJet))++f["AircraftKills"];
        const TechnoClass* source=&attacker;
        for(int depth=0;source && depth<4;++depth) {
            if(source->House==ProfileOwner() && (EventRoleOf(source->TClass)&EHero)){++f["HeroKills"];break;}
            if(source->SpawnOwner==source)break;source=source->SpawnOwner;
        }
        if(attacker.MindControlledBy || attacker.MindControlledByHouse || attacker.MindControlledByAUnit)++f["ControlledUnitKills"];
        if(EventRoleOf(attacker.TClass)&ETanya)++f["TanyaKills"];
    }
    if((EventRoleOf(victim.TClass)&EYard) && (EventRoleOf(attacker.TClass)&ERed))++f["MercrYardKills"];
    EventArmy();NotifyResult(2);
}
void EventDeath(const TechnoClass& victim,const HouseClass* killer,const TechnoClass* attacker) {
    if(!TrackingEvents())return;auto* h=ProfileOwner();auto& f=resultState.flags;
    const auto role=EventRoleOf(victim.TClass);const bool building=victim.Fetch_RTTI()==RTTI_BUILDING;
    if(victim.House==h) {
        if(!building && !(role&(EHero|EHarvester)))++f["CombatLosses"];
        if((role&(EMCV|EYard)) && killer==h && attacker && attacker!=&victim && attacker->TarCom==&victim)
            f["SelfBaseDestroyed"]=1;
        if((role&EYard) && EventEnemy(h,killer))f["BaseEnemyDestroyed"]=f["HadBase"]=1;
    }
    if(killer==h && victim.House!=h && h->Is_Ally(victim.House) && building &&
        static_cast<const BuildingTypeClass*>(victim.TClass)->ToBuild!=RTTI_NONE)++f["FriendlyFactoryKills"];
}
void EventDefeated(const HouseClass& house) {
    if(!TrackingEvents())return;
    if((ReadEventFlag("BetrayedMask")&EventBit(&house)) && EventEnemy(ProfileOwner(),&house))SetEventFlag("BetrayedDefeated");
}
}
bool TrackingEvents() {return eventProfile.enabled && OutcomeAPI() && !resultState.frozen && ProfileOwner() && !YR::Spawn::IsInitialObserver(ProfileOwner());}
bool EventTypeInGroup(const char* group,const char* id) {
    if(!id || !group)return false;const auto it=eventProfile.groups.find(group);
    return it!=eventProfile.groups.end() && it->second.contains(EventLower(id));
}
int64_t ReadEventFlag(const char* key) {const auto it=resultState.flags.find(key);return it==resultState.flags.end()?0:it->second;}
void SetEventFlag(const char* key,int64_t value) {if(TrackingEvents())SetRecordFlag(key,-1,value);}
void AddEventFlag(const char* key,int64_t n) {
    if(!TrackingEvents() || n<=0)return;const auto before=ReadEventFlag(key);
    SetEventFlag(key,before>INT64_MAX-n?INT64_MAX:before+n);
}
bool EventBaseMissing() {auto* h=ProfileOwner();return TrackingEvents() && ReadEventFlag("HadBase") && h && h->ConYards.Count()==0 && eventProfile.mcvs==0;}
void Diplomacy(const HouseClass& actor,const HouseClass& other,bool wasAlly) {
    if(!TrackingEvents())return;auto* h=ProfileOwner();auto& f=resultState.flags;
    const HouseClass* counterpart=&actor==h?&other:&other==h?&actor:nullptr;
    if(!counterpart)return;const auto bit=EventBit(counterpart);
    if(&actor==h && wasAlly && !h->Is_Ally(&other)) {
        f["BetrayedMask"]|=bit;
        if(f["InitialAllies"]&bit)f["RecoveryWarMask"]|=bit;
    }
    if(h->Is_Ally(counterpart) && counterpart->Is_Ally(h) && (f["RecoveryCaptured"]&bit))f["AlliedRestoredBase"]=1;
    int allies=0,humans=0;
    // Roster changes only on an explicit diplomacy action, never per tick.
    for(int i=0;i<Houses.Count();++i) {
        const auto* candidate=Houses[i];if(!candidate || candidate==h || !candidate->Class || candidate->Class->IsMultiplayPassive ||
            YR::Spawn::IsInitialObserver(candidate) || candidate->IsDefeated || !h->Is_Ally(candidate))continue;
        ++allies;if(candidate->IsHuman)++humans;
    }
    f["Allies"]=(std::max)(f["Allies"],int64_t(allies));f["HumanAllies"]=humans;
    NotifyResult(2);
}
void EventIncome(const HouseClass& owner,const char* metric,int64_t amount) {if(&owner==ProfileOwner())AddEventFlag(metric,amount);}
void EventPower(const HouseClass& owner) {
    if(!TrackingEvents() || &owner!=ProfileOwner())return;
    if(owner.Power!=owner.Drain)resultState.flags["HadNetPower"]=1;
    else if(ReadEventFlag("HadNetPower"))SetEventFlag("ZeroPowerObserved");
}
void EngineerEntered(const HouseClass* actor,const HouseClass* previous,const BuildingTypeClass* type,bool captured,bool repaired,bool baseMissing) {
    if(!TrackingEvents() || !type)return;auto* h=ProfileOwner();
    if(actor==h && EventEnemy(h,previous) && captured && (EventRoleOf(type)&EYard)) {
        ++resultState.flags["EngineerYards"];
        if(baseMissing && (ReadEventFlag("InitialAllies")&EventBit(previous)) && (ReadEventFlag("RecoveryWarMask")&EventBit(previous)))resultState.flags["RecoveryCaptured"]|=EventBit(previous);
    }
    if(repaired && EventEnemy(h,actor) && EventEnemy(h,previous))++resultState.flags["EnemyEngineerRepairs"];
    NotifyResult(2);
}
void EventInfiltrated(const BuildingTypeClass& type,const HouseClass& actor,const HouseClass* previous,int64_t income) {
    if(!TrackingEvents() || &actor!=ProfileOwner() || !EventEnemy(&actor,previous))return;
    if(income>0)resultState.flags["SpyIncome"]+=income;
    const auto id=std::to_string(type.Fetch_Heap_ID());auto& f=resultState.flags;
    if(f["GoalI."+id] && !f["DoneI."+id]) {f["DoneI."+id]=1;++f["InfiltrationDone"];}
    if(f["InfiltrationGoals"]>0 && f["InfiltrationDone"]>=f["InfiltrationGoals"])f["AllInfiltrated"]=1;
    NotifyResult(2);
}
void EventUpgrade(const HouseClass& owner,const BuildingTypeClass& type) {
    if(&owner==ProfileOwner() && EventTypeInGroup("ChinaCountries",owner.Class->Name()) && EventTypeInGroup("NuclearUpgradeTypes",type.Name()))SetEventFlag("NuclearUpgrade");
}
