// SPDX-License-Identifier: GPL-3.0-or-later
// Included in GameExtensions::Units. Aircraft IDs, never cached pointers,
// survive swizzling. Only a carrier's own slots participate in arbitration.
namespace Deck {
namespace {
enum Phase { Parked,Waiting,TaxiOut,Align,Launch,Flight,Inbound,Approach,Roll,TaxiIn };
struct Slot {
    int id=-1,phase=Parked,timer=0,lane=-1,speed=0;
};
struct Point {
    Coord base{0,0,0};
    std::array<Coord,8> byFacing{};
    unsigned mask=0;
    Coord At(const TechnoClass& host) const {
        const auto dir=host.PrimaryFacing.Current();
        const unsigned i=int(dir.Round_To_8())&7;
        if (mask&(1u<<i)) return host.PositionCoord+byFacing[i];
        auto p=Move_Coord(host.PositionCoord,dir,base.X);
        p=Move_Coord(p,DirType(dir.As_Int()+16384),-base.Y);
        p.Z+=base.Z;
        return p;
    }
};
struct Bay { std::string name; Point at; int dir{}; };
struct Strip { Point a,z; };
struct Spec {
    bool attached{},strict{},restore{},runway{};
    int interval{},radius{},taxi{},wait{},approach{},descend{},turn{},accel{},initial{},brake{};
    std::vector<Bay> bays;
    std::vector<Strip> out,in;
};
struct Home { int carrier,index; };
std::unordered_map<const TechnoTypeClass*,Spec> plans;
std::unordered_map<const TechnoClass*,std::vector<Slot>> decks;
std::unordered_map<int,Home> aircraft;
void Clear() { decks.clear(); aircraft.clear(); }
std::vector<std::string> Words(const char* raw) {
    std::vector<std::string> out;
    while (*raw && out.size()<64) {
        raw+=strspn(raw," ,\t");
        const size_t n=strcspn(raw," ,\t");
        if (!n) break;
        out.emplace_back(raw,n);
        raw+=n;
    }
    return out;
}
bool Parse(const char* raw,Coord& c) {
    for (auto* v:{&c.X,&c.Y,&c.Z}) {
        raw+=strspn(raw," ,\t");
        const auto r=std::from_chars(raw,raw+strlen(raw),*v);
        if (r.ec!=std::errc{} || *v< -32767 || *v>32767) return false;
        raw=r.ptr;
    }
    return raw[strspn(raw," \t")]==0;
}
// Validate the entire manifest first. A declined bay cannot leave a
// partially replaced crew. Only at bind time, bounded by the 64 saved bays.
bool Manifest(const YR_SidebarConfigV2& cfg,const char* name,Spec& s,B3::ManifestSource source) {
    YR_DeckPlanV1 p{};
    if (!source.Read(YR_PLAN_DECK,cfg,name,p)) return false;
    if (!p.count) return true;
    if (p.count>64 || (p.attached|p.strict|p.restore|p.runway)>1 ||
        p.interval<1 || p.interval>1000000 || unsigned(p.radius)>131072 ||
        p.taxi<1 || p.taxi>4096 || unsigned(p.wait)>1000000 || unsigned(p.approach)>65536 ||
        p.descend<1 || p.descend>65536 || p.turn<1 || p.turn>32768 || p.accel<1 ||
        p.accel>1024 || unsigned(p.initial)>4096 || p.brake<1 || p.brake>1024) return false;
    Spec plan{};
    plan.attached=p.attached!=0; plan.strict=p.strict!=0; plan.restore=p.restore!=0;
    plan.runway=p.runway!=0; plan.interval=p.interval; plan.radius=p.radius; plan.taxi=p.taxi;
    plan.wait=p.wait; plan.approach=p.approach; plan.descend=p.descend; plan.turn=p.turn;
    plan.accel=p.accel; plan.initial=p.initial; plan.brake=p.brake;
    plan.bays.resize(p.count);
    for (unsigned i=0;i<p.count;++i) {
        YR_BayPlanV1 bay{};
        if (!source.Read(YR_PLAN_BAY,cfg,name,bay,int(i)) || bay.facing>255 || !B3::Text(bay.aircraft))
            return false;
        plan.bays[i].name=bay.aircraft;
        plan.bays[i].dir=int(bay.facing);
    }
    s=std::move(plan);
    return true;
}
void Bind(const TechnoTypeClass& type,const YR_SidebarConfigV2& cfg) {
    if (type.Fetch_RTTI()!=RTTI_UNITTYPE) return;
    plans.erase(&type);
    UnitConfig c{cfg,type.Name()};
    Spec s{};
    const bool external=B3::Manifest([&](auto source){ return Manifest(cfg,type.Name(),s,source); });
    if (!external && !c.Flag("AircraftCarrier",false)) return;
    const int count=external ? int(s.bays.size()) : c.Number("NumberOfDocks",0,0,64);
    if (!count) return;
    if (!external) {
        s.attached=c.Flag("AircraftCarrier.Attached",true);
        s.strict=c.Flag("AircraftCarrier.DockStricted",true);
        s.restore=c.Flag("AircraftCarrier.AllowRestore",true);
        s.interval=c.Number("AircraftCarrier.Restore",450,1,1000000);
        s.radius=c.Number("AircraftCarrier.DockRadius",0,0,512)*256;
        s.runway=c.Read("AircraftCarrier.TakeOff") && !_stricmp(c.text,"Runway");
        s.taxi=int(c.Number("AircraftCarrier.RunwayTaxiSpeed",6.,1.,4096.));
        s.wait=c.Number("AircraftCarrier.RunwayTakeoffDelay",45,0,1000000);
        s.approach=c.Number("AircraftCarrier.RunwayApproachDistance",4096,0,65536);
        s.descend=c.Number("AircraftCarrier.RunwayDescentDistance",4096,1,65536);
        s.turn=c.Number("AircraftCarrier.RunwayTurnRate",512,1,32768);
        s.accel=int(c.Number("AircraftCarrier.TakeoffAcceleration",2.,1.,1024.));
        s.initial=c.Number("AircraftCarrier.TakeoffInitialSpeed",0,0,4096);
        s.brake=int(c.Number("AircraftCarrier.LandingDeceleration",2.,1.,1024.));
    }
    const std::string section=c.Read("Image") ? c.text : type.Name();
    auto art=[&](const std::string& key) {
        return cfg.read && cfg.read(cfg.context,YR_INI_ART,section.c_str(),key.c_str(),c.text,sizeof c.text)>0;
    };
    const bool facing=art("UseFacingDockingOffsets") &&
        (!_stricmp(c.text,"yes") || !_stricmp(c.text,"true") || !strcmp(c.text,"1"));
    auto offset=[&](const std::string& key,Point& p,bool rotate) {
        Coord base(0,0,0);
        const bool ok=art(key) && Parse(c.text,base);
        if (ok) p.base=base;
        if (rotate) for (int i=0;i<8;++i)
            if (art(key+".M"+std::to_string(i)) && Parse(c.text,p.byFacing[i])) p.mask|=1u<<i;
        return ok || p.mask==255;
    };
    const int dir=external ? 0 : c.Number("AircraftDockingDir",0,0,255);
    s.bays.resize(count);
    for (int i=0;i<count;++i) {
        auto& slot=s.bays[i];
        auto key=std::to_string(i);
        slot.at.base=Coord(0,0,64);
        offset("DockingOffset"+key,slot.at,facing);
        if (!external) slot.dir=c.Number(("AircraftDockingDir"+key).c_str(),dir,0,255);
    }
    if (!external && c.Read("AircraftCarrier.Payloads")) {
        const auto ids=Words(c.text);
        const auto counts=c.Read("AircraftCarrier.PayloadsNum") ? Words(c.text) : std::vector<std::string>{};
        int index=0;
        for (unsigned i=0;i<ids.size() && index<count;++i) {
            int n=1;
            if (i<counts.size()) {
                const auto* raw=counts[i].c_str();
                const auto r=std::from_chars(raw,raw+counts[i].size(),n);
                if (r.ec!=std::errc{} || *r.ptr || n<=0) continue;
            }
            for (int j=0;j<n && index<count;++j) s.bays[index++].name=ids[i];
        }
    }
    auto strips=[&](const std::string& name,std::vector<Strip>& list) {
        if (!s.runway || !art(name+"Count")) return;
        int n{};
        if (std::from_chars(c.text,c.text+strlen(c.text),n).ec!=std::errc{}) return;
        for (int i=0;i<std::min(n,16);++i) {
            Strip r;
            const auto key=name+std::to_string(i);
            if (offset(key+"A",r.a,true) && offset(key+"Z",r.z,true) &&
                r.a.base!=r.z.base && r.a.base.Z==r.z.base.Z) list.push_back(r);
        }
    };
    strips("TakeoffRunway",s.out);
    strips("LandingRunway",s.in);
    plans.emplace(&type,std::move(s));
}
const Spec* Config(const AbstractClass* obj) {
    if (plans.empty() || !obj || obj->Fetch_RTTI()!=RTTI_UNIT) return nullptr;
    auto it=plans.find(static_cast<const UnitClass*>(obj)->Class);
    return it==plans.end()?nullptr:&it->second;
}
Slot* Locate(const AircraftClass& plane,TechnoClass** carrier=nullptr) {
    if (aircraft.empty()) return nullptr;
    const auto entry=aircraft.find(plane.Fetch_ID());
    if (entry==aircraft.end()) return nullptr;
    auto* host=Parts::Actor(entry->second.carrier);
    const auto it=decks.find(host);
    if (!host || it==decks.end() || unsigned(entry->second.index)>=it->second.size()) return nullptr;
    auto& s=it->second[entry->second.index];
    if (s.id!=plane.Fetch_ID()) return nullptr;
    if (carrier) *carrier=host;
    return &s;
}
int Free(const AircraftClass& plane,const TechnoClass& host,const Spec& s) {
    if (!plane.Class || !plane.House || !plane.IsActive || plane.Strength<=0 || plane.DestructionSettled || host.House!=plane.House || !host.IsActive || host.Strength<=0 ||
        host.IsInLimbo || host.DestructionSettled || plane.IsALoaner || plane.Airstrike || plane.SpawnOwner) return -1;
    auto found=aircraft.find(plane.Fetch_ID());
    if (found!=aircraft.end()) {
        const auto& home=found->second;
        return home.carrier==host.Fetch_ID() && unsigned(home.index)<s.bays.size() && Locate(plane)
            ? home.index : -1;
    }
    const auto it=decks.find(&host);
    for (unsigned i=0;i<s.bays.size();++i) {
        if (it!=decks.end() && (i>=it->second.size() || it->second[i].id>=0)) continue;
        if (s.strict && (s.bays[i].name.empty() || _stricmp(s.bays[i].name.c_str(),plane.Class->Name()))) continue;
        return int(i);
    }
    return -1;
}
}
bool CanEnter(const AircraftClass& plane,const AbstractClass* obj) {
    const auto* s=Config(obj);
    return s && Free(plane,*static_cast<const TechnoClass*>(obj),*s)>=0;
}
bool Controlled(const AircraftClass& p,bool* runwayLaunch) {
    auto* slot=Locate(p);
    if (runwayLaunch) *runwayLaunch=slot && slot->phase==Launch && slot->lane>=0;
    return slot && slot->phase!=Flight;
}
bool Return(AircraftClass& plane) {
    TechnoClass* host{};
    auto* slot=Locate(plane,&host);
    if (!slot || !host || host->House!=plane.House || host->IsInLimbo || !host->IsActive ||
        host->Strength<=0 || host->DestructionSettled || !Config(host)) return false;
    if (slot->phase!=Flight) return true;
    slot->phase=Inbound;
    slot->lane=-1;
    slot->timer=0;
    plane.Assign_Target(nullptr);
    plane.NavCom=nullptr;
    plane.MissionQueue=MISSION_NONE;
    return true;
}
bool Enter(AircraftClass& plane,const AbstractClass* dest) {
    const auto* s=Config(dest);
    if (!s) return false;
    const auto* host=static_cast<const TechnoClass*>(dest);
    const int i=Free(plane,*host,*s);
    if (i<0 || plane.DockNowHeadingTo || plane.HasAnyLink()) return false;
    auto& slots=decks[host];
    if (slots.empty()) slots.resize(s->bays.size());
    if (unsigned(i)>=slots.size()) return false;
    auto& slot=slots[i];
    if (slot.id<0) {
        slot={plane.Fetch_ID(),Flight};
        aircraft[slot.id]={host->Fetch_ID(),i};
    }
    return Return(plane);
}
void Release(TechnoClass& host,bool destroyed) {
    if (decks.empty()) return;
    const auto it=decks.find(&host);
    if (it==decks.end()) {
        const auto link=aircraft.find(host.Fetch_ID());
        if (link==aircraft.end()) return;
        auto* ship=Parts::Actor(link->second.carrier);
        const auto parent=decks.find(ship);
        const unsigned i=unsigned(link->second.index);
        if (parent!=decks.end() && i<parent->second.size() && parent->second[i].id==host.Fetch_ID()) {
            const auto* cfg=Config(ship);
            parent->second[i]={-1,Parked,cfg && cfg->restore ? cfg->interval : -1};
        }
        aircraft.erase(link);
        return;
    }
    auto slots=std::move(it->second);
    decks.erase(it);
    const auto* s=Config(&host);
    const bool attached=s && s->attached;
    for (auto slot:slots) {
        if (slot.id<0 || !aircraft.erase(slot.id)) continue;
        auto* plane=Parts::Actor(slot.id);
        if (!plane || plane->Fetch_RTTI()!=RTTI_AIRCRAFT || !plane->IsActive || plane->DestructionSettled) continue;
        if (destroyed && attached && slot.phase!=Flight && slot.phase!=Inbound && slot.phase!=Approach) {
            int damage=plane->Strength;
            plane->Take_Damage(damage,0,Rule->C4Warhead,nullptr,true,false,nullptr);
        }
    }
}
namespace {
bool Step(AircraftClass& p,Coord goal,int speed,int turn) {
    const Coord at=p.PositionCoord;
    const double x=double(goal.X)-at.X,y=double(goal.Y)-at.Y,z=double(goal.Z)-at.Z;
    const double distance=std::sqrt(x*x+y*y+z*z);
    if (distance==0) return true;
    if (x || y) {
        const int current=p.PrimaryFacing.Current().As_Int();
        const int delta=short(p.Direction(goal).As_Int()-current);
        p.PrimaryFacing.Set(DirType(current+std::clamp(delta,-turn,turn)));
    }
    if (distance>speed) {
        const auto component=[&](double d) {return int(std::round(d*speed/distance));};
        goal=at+Coord(component(x),component(y),component(z));
    }
    if (!Map.In_Radar(goal.As_Cell())) return false;
    if (!p.Locomotion) p.PositionCoord=goal;
    else {
        const auto layer=p.In_Which_Layer();
        p.Set_Coord(goal);
        // Submit removes the actual registered layer before adding the new
        // one. Deleting it here would force its missing-entry recovery walk.
        if (layer!=p.In_Which_Layer()) Map.Submit(&p);
    }
    return distance<=speed;
}
bool Outbound(int phase) { return phase>=TaxiOut && phase<=Launch; }
bool Landing(int phase) { return phase>=Approach && phase<=TaxiIn; }
void Service(AircraftClass& plane,const UnitClass& ship,Slot& slot,const Spec& cfg,const Bay& bay,
    unsigned& departures,unsigned& arrivals) {
    const auto park=bay.at.At(ship);
    const int cruise=std::max(cfg.taxi,int(plane.Class->MaxSpeed));
    const int flight=std::max(64,int(plane.Class->GetFlightLevel()));
    if (slot.phase==Flight) {
        if (!plane.Ammo && plane.Class->MaxAmmo>0 && !plane.IsToSpendAmmo) Return(plane);
        return;
    }
    if (slot.phase==Parked) {
        Step(plane,park,INT_MAX,cfg.turn);
        plane.PrimaryFacing.Set(DirType(Dir256(bay.dir)));
        if (plane.Ammo>=0 && plane.Ammo<plane.Class->MaxAmmo && slot.timer<=0) {
            ++plane.Ammo;
            slot.timer=std::max(1,plane.Class->Dock_Reload_Delay());
        }
        if (slot.timer>0) --slot.timer;
        const auto mission=plane.MissionQueue==MISSION_NONE ? plane.CurrentMission : plane.MissionQueue;
        const bool attack=mission==MISSION_ATTACK && plane.TarCom && plane.Ammo;
        const bool move=(mission==MISSION_MOVE || mission==MISSION_GUARD_AREA) && plane.NavCom && plane.NavCom!=&ship;
        if (!move && !attack) return;
        if (move && cfg.radius && plane.Planar_Distance(plane.NavCom)>cfg.radius) {
            plane.NavCom=nullptr;
            plane.MissionQueue=MISSION_NONE;
            return;
        }
        slot.phase=Waiting;
        slot.timer=0;
    }
    const bool leaving=slot.phase==Waiting || Outbound(slot.phase);
    const auto& lanes=leaving ? cfg.out : cfg.in;
    auto& busy=leaving ? departures : arrivals;
    if (slot.phase==Waiting || slot.phase==Inbound) {
        slot.lane=-1;
        if (!lanes.empty()) {
            for (unsigned j=0;j<lanes.size();++j) if (!(busy&(1u<<j))) {
                slot.lane=int(j);
                busy|=1u<<j;
                break;
            }
            if (slot.lane<0) { if (leaving) Step(plane,park,INT_MAX,cfg.turn); return; }
        }
        slot.phase=leaving ? TaxiOut : Approach;
        slot.speed=leaving ? cfg.initial : cruise;
        slot.timer=0;
    }
    const bool runway=unsigned(slot.lane)<lanes.size();
    const auto a=runway ? lanes[slot.lane].a.At(ship) : park;
    const auto z=runway ? lanes[slot.lane].z.At(ship) : park;
    switch (slot.phase) {
    case TaxiOut:
        if (Step(plane,a,cfg.taxi,cfg.turn)) { slot.phase=Align; slot.timer=runway ? cfg.wait : 0; }
        break;
    case Align:
        Step(plane,a,INT_MAX,cfg.turn);
        if (runway) {
            const int current=plane.PrimaryFacing.Current().As_Int();
            const int diff=short(plane.Direction(z).As_Int()-current);
            plane.PrimaryFacing.Set(DirType(current+std::clamp(diff,-cfg.turn,cfg.turn)));
            if (std::abs(diff)>cfg.turn) break;
        }
        if (slot.timer>0) --slot.timer;
        else slot.phase=Launch;
        break;
    case Launch:
        slot.speed=std::min(cruise,slot.speed+cfg.accel);
        if (Step(plane,z+Coord(0,0,runway ? 32 : flight),slot.speed,cfg.turn)) {
            slot.phase=Flight;
            slot.lane=-1;
        }
        break;
    case Approach: {
        auto entry=a;
        if (!slot.timer && runway) {
            // Approach on the extension of A-Z, allowing a moving ship to turn.
            const double dx=double(a.X)-z.X,dy=double(a.Y)-z.Y;
            const double length=std::max(1.,std::sqrt(dx*dx+dy*dy));
            const Coord farPoint=a+Coord(int(dx*cfg.approach/length),int(dy*cfg.approach/length),flight);
            if (Map.In_Radar(farPoint.As_Cell())) entry=farPoint;
            else slot.timer=1;
        }
        if (slot.timer && runway) {
            const int left=int(std::hypot(double(plane.PositionCoord.X)-a.X,double(plane.PositionCoord.Y)-a.Y));
            entry.Z=FlightPath::ApproachLevel(a.Z+flight,a.Z,left,cfg.descend,true);
        }
        if (Step(plane,entry,cruise,cfg.turn)) {
            if (!runway || entry==a) { slot.phase=Roll; slot.timer=0; }
            else slot.timer=1;
        }
        break;
    }
    case Roll:
        slot.speed=std::max(cfg.taxi,slot.speed-cfg.brake);
        if (Step(plane,z,slot.speed,cfg.turn)) slot.phase=TaxiIn;
        break;
    case TaxiIn:
        if (Step(plane,park,cfg.taxi,cfg.turn)) {
            slot={slot.id,Parked};
            plane.NavCom=nullptr;
            plane.MissionQueue=MISSION_NONE;
            plane.CurrentMission=MISSION_GUARD;
            plane.Status=0;
        }
        break;
    }
}
}
bool Tick(TechnoClass& obj) {
    const auto* s=Config(&obj);
    if (!s || !RulesActive() || !obj.IsActive || !obj.House || obj.IsInLimbo || obj.Strength<=0 || obj.DestructionSettled) return false;
    auto& host=static_cast<UnitClass&>(obj);
    auto& slots=decks[&obj];
    if (slots.empty()) slots.resize(s->bays.size());
    if (slots.size()!=s->bays.size()) return false;
    const YR::Common::Combat::Engine::Identity root(&obj);
    const auto gone=[&](){return !root.Matches(&obj) || !obj.IsActive || obj.DestructionSettled || !decks.contains(&obj);};
    unsigned departures=0,arrivals=0;
    // Reserve in-progress lanes before allocating the first available runway
    // in slot order, even if the active plane is last in the manifest.
    for (auto slot:slots) if (unsigned(slot.lane)<16) {
        if (Outbound(slot.phase)) departures|=1u<<slot.lane;
        if (Landing(slot.phase)) arrivals|=1u<<slot.lane;
    }
    for (unsigned i=0;i<slots.size();++i) {
        auto& slot=slots[i];
        const auto& bay=s->bays[i];
        AircraftClass* plane{};
        if (slot.id>=0) {
            auto* live=Parts::Actor(slot.id);
            if (live && live->Fetch_RTTI()==RTTI_AIRCRAFT && live->IsActive && live->Strength>0 && !live->DestructionSettled)
                plane=static_cast<AircraftClass*>(live);
            if (!plane || Locate(*plane)!=&slot || plane->House!=host.House) {
                // An obsolete slot must not disconnect a new owner's plane.
                auto link=aircraft.find(slot.id);
                if (link!=aircraft.end() && link->second.carrier==host.Fetch_ID() &&
                    unsigned(link->second.index)==i) aircraft.erase(link);
                slot={-1,Parked,s->restore ? s->interval : -1};
                continue;
            }
            if (plane->IsInLimbo) continue;
        } else {
            if (slot.timer<0 || bay.name.empty() || (slot.timer>0 && --slot.timer>0)) continue;
            const auto it=names.find(bay.name);
            if (it==names.end() || it->second->Fetch_RTTI()!=RTTI_AIRCRAFTTYPE) { slot.timer=-1; continue; }
            const Coord p=bay.at.At(host);
            if (!Map.In_Radar(p.As_Cell())) continue;
            slot.timer=-1;
            plane=static_cast<AircraftClass*>(it->second->Create_One_Of(host.House));
            if (gone()) { if (plane) plane->Delete_Me(); return true; }
            if (!plane) { slot.timer=30; continue; }
            const YR::Common::Combat::Engine::Identity created(plane);
            slot={plane->Fetch_ID(),Parked};
            aircraft[slot.id]={host.Fetch_ID(),int(i)};
            ++ScenarioInit;
            const bool ok=plane->Unlimbo(p,Dir256(bay.dir));
            --ScenarioInit;
            if (gone()) {
                if (!ok && created.Matches(plane) && plane->IsInLimbo) plane->Delete_Me();
                return true;
            }
            if (!created.Matches(plane) || Locate(*plane)!=&slot) continue;
            if (!ok) {
                Release(*plane,false);
                plane->Delete_Me();
                if (gone()) return true;
                slot.timer=30;
                continue;
            }
            plane->CurrentMission=MISSION_GUARD;
            plane->MissionQueue=MISSION_NONE;
            plane->Ammo=plane->Class->MaxAmmo;
        }
        Service(*plane,host,slot,*s,bay,departures,arrivals);
        if (gone()) return true;
    }
    return false;
}
unsigned Word(const TechnoClass& o) {
    if (decks.empty()) return 0;
    auto it=decks.find(&o);
    if (it==decks.end()) return 0;
    unsigned hash=unsigned(o.Fetch_ID());
    for (const auto& s:it->second) for (int v:{s.id,s.phase,s.timer,s.lane,s.speed})
        hash=(hash^unsigned(v))*0x85ebca77u;
    return hash;
}
long Save(const TechnoClass& o,IStream* stream) {
    const auto it=decks.find(&o);
    const int n=it==decks.end()?0:int(it->second.size());
    ULONG bytes{};
    if (!stream || stream->Write(&n,sizeof n,&bytes)!=S_OK || bytes!=sizeof n) return STG_E_WRITEFAULT;
    if (n) for (auto slot:it->second) {
        const int data[]={slot.id,slot.phase,slot.timer,slot.lane,slot.speed};
        if (stream->Write(data,sizeof data,&bytes)!=S_OK || bytes!=sizeof data) return STG_E_WRITEFAULT;
    }
    return S_OK;
}
void DiscardLoad(const TechnoClass& o) noexcept {
    // Only a failed import visits these slots (at most 64). Undo its reverse
    // entries without resolving aircraft or running gameplay release logic.
    const auto it=decks.find(&o);
    if (it==decks.end()) return;
    for (const auto& slot:it->second) if (slot.id>0) aircraft.erase(slot.id);
    decks.erase(it);
}
long Load(const TechnoClass& o,IStream* stream,bool unitImage) {
    ULONG bytes{};
    int count{};
    if (!stream || stream->Read(&count,sizeof count,&bytes)!=S_OK || bytes!=sizeof count || unsigned(count)>64)
        return STG_E_INVALIDHEADER;
    if (decks.contains(&o)) return STG_E_INVALIDHEADER;
    if (!count) return S_OK;
    if (!unitImage) return STG_E_INVALIDHEADER;
    try {
        std::vector<Slot> slots;
        std::set<int> assigned;
        unsigned departures=0,arrivals=0;
        for (int i=0;i<count;++i) {
            int data[5]{};
            if (stream->Read(data,sizeof data,&bytes)!=S_OK || bytes!=sizeof data) return STG_E_INVALIDHEADER;
            Slot s{data[0],data[1],data[2],data[3],data[4]};
            if (s.id< -1 || !s.id || (s.id>0 && (s.id==o.ID || aircraft.contains(s.id) ||
                !assigned.insert(s.id).second)) || unsigned(s.phase)>TaxiIn || s.timer< -1 ||
                s.lane< -1 || s.lane>=16 || unsigned(s.speed)>65536 || (s.id<0 && s.phase!=Parked))
                return STG_E_INVALIDHEADER;
            // A runway can be reserved once per direction. Reject conflicts
            // before publishing either side of the restored links.
            if (s.lane>=0) {
                if (!Outbound(s.phase) && !Landing(s.phase)) return STG_E_INVALIDHEADER;
                auto& mask=Outbound(s.phase) ? departures : arrivals;
                const auto bit=1u<<s.lane;
                if (mask&bit) return STG_E_INVALIDHEADER;
                mask|=bit;
            }
            slots.push_back(s);
        }
        decks.emplace(&o,slots);
        for (int i=0;i<count;++i) if (slots[i].id>0) aircraft.emplace(slots[i].id,Home{o.ID,i});
    } catch (...) {
        DiscardLoad(o);
        return E_OUTOFMEMORY;
    }
    return S_OK;
}
}
