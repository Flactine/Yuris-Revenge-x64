// SPDX-License-Identifier: GPL-3.0-or-later
// Included by counter_runtime.cpp. No extension or object pointers are stored.
namespace Slots {
using Slot=YR_CounterSlotV1;
using API=YR_CounterSlotsV1;
using Value=YR_CounterValueV1;
static const API* Service() {
    const auto* api=RulesActive()?Policy():nullptr;
    const auto* a=api && api->struct_size>=sizeof(*api) && api->slots ? api->slots() : nullptr;
    return a && a->struct_size>=sizeof(*a) && a->count && a->describe ? a : nullptr;
}
static Value Read(const TechnoClass& u,const char* key) {
    Value v{};
    Inspect(u,key,v);
    return v;
}
static auto& Book(TechnoClass& u) {
    if (!u.CounterData) u.CounterData=new CounterLedger;
    return u.CounterData->entries;
}
static double Capacity(const TechnoClass& u,const Slot& s,bool* available=nullptr) {
    if (available) *available=true;
    if (!s.capacity || !*s.capacity) return s.maximum;
    if (!_stricmp(s.capacity,s.name)) {if (available) *available=false;return 0.;}
    return counter_capacity::current([&](double& value) {
        double capacity{};
        const bool ok=ResolveMeter(const_cast<TechnoClass&>(u),s.capacity,false,value,capacity)>0;
        if (available) *available=ok;
        return ok;
    });
}
static bool Describe(const API& api,Slot& s,const TechnoClass& u,unsigned mode,unsigned i,
                     const TechnoClass* other=nullptr) {
    s.struct_size=sizeof(s);
    if (!u.TClass || (other && !other->TClass)) return false;
    const auto kind=!other ? 0 : other->Fetch_RTTI()==RTTI_INFANTRY ? 1 :
        other->Fetch_RTTI()==RTTI_UNIT ? 2 : other->Fetch_RTTI()==RTTI_AIRCRAFT ? 4 : 8;
    return api.describe(u.TClass->Name(),mode,i,other?other->TClass->Name():nullptr,kind,
         other ? other->TClass->Size : 0.,&s) && s.struct_size>=sizeof(s) &&
         valid(s.name) && s.channel && *s.channel && std::isfinite(s.cost);
}
static double Cost(const API& a,TechnoClass& u,unsigned index,TechnoClass& passenger,const Slot& s) {
    if (!(s.flags&YR_SLOT_CONTENTS) || !passenger.Cargo.How_Many()) return s.cost;
    double total=s.cost;
    std::vector<TechnoClass*> stack{&passenger};
    std::set<TechnoClass*> seen{&u,&passenger};
    // No native aggregate contains the outer slot's type cost overrides.
    // Visit only this proposed passenger's descendants, once per admission.
    while (!stack.empty()) {
        auto* parent=stack.back();
        stack.pop_back();
        for (auto* child=parent->Cargo.Attached_Object();child && child->Is_Foot();child=static_cast<FootClass*>(child->Next)) {
            Slot inner{};
            if (!seen.insert(child).second || !Describe(a,inner,u,YR_SLOT_SEAT,index,child) || inner.cost<0.) return -1.;
            total+=inner.cost;
            if (child->Cargo.How_Many()) stack.push_back(child);
        }
    }
    return total;
}
static int Seat(const API& a,TechnoClass& u,TechnoClass& p,bool fallback) {
    if (!u.TClass || !p.TClass || !u.House || !p.House || !p.Is_Foot() || &p==&u) return -1;
    if (!fallback && u.House!=p.House && !p.House->Is_Ally(u.House)) return -1;
    if (!fallback) {
        std::set<TechnoClass*> seen;
        for (TechnoClass* root=u.Transporter;root;root=root->Transporter)
            if (root==&p || !seen.insert(root).second) return -1;
    }
    const auto count=a.count(u.TClass->Name(),YR_SLOT_SEAT);
    const bool nested=p.Cargo.How_Many() || p.TClass->Max_Passengers()>0 || a.count(p.TClass->Name(),YR_SLOT_SEAT);
    if (a.struct_size<sizeof(YR_SeatPolicyV1)) return -1;
    const auto* seats=reinterpret_cast<const YR_SeatPolicyV1*>(&a);
    if (!seats->select) return -1;
    struct Query { const API& api; TechnoClass& host; TechnoClass& rider; unsigned count; } info{a,u,p,count};
    const uint32_t kind=p.Fetch_RTTI()==RTTI_INFANTRY ? 1 : p.Fetch_RTTI()==RTTI_UNIT ? 2 : p.Fetch_RTTI()==RTTI_AIRCRAFT ? 4 : 8;
    const int selected=seats->select(u.TClass->Name(),p.TClass->Name(),kind,p.TClass->Size,u.House==p.House,
        u.House->Is_Ally(p.House),nested,fallback,&info,[](void* ctx,uint32_t index,const Slot* s)->int32_t {
            auto& q=*static_cast<Query*>(ctx);
            if (!s || s->struct_size<sizeof(*s) || index>=q.count || !valid(s->name) ||
                !s->channel || !*s->channel || !std::isfinite(s->cost)) return 0;
            const double cost=Cost(q.api,q.host,index,q.rider,*s);
            return cost>=0. && Read(q.host,s->name).value+cost<=Capacity(q.host,*s);
        });
    return unsigned(selected)<count ? selected : -1;
}
bool Carrier(const TechnoClass& u) {
    if (!Active(YR_CT_SEAT) || !u.TClass || (!u.Is_Foot() && u.Fetch_RTTI()!=RTTI_BUILDING)) return false;
    const auto* a=Service();
    return a && a->struct_size>=sizeof(YR_SeatPolicyV1) && reinterpret_cast<const YR_SeatPolicyV1*>(a)->select && a->count(u.TClass->Name(),YR_SLOT_SEAT);
}
bool FastTransfer(TechnoClass& u,TechnoClass& rider,bool exiting) {
    if (!RulesActive() || !u.TClass || u.MindControlledBy==&rider ||
        rider.MindControlledBy==&u || rider.IsMindControlled()) return false;
    if (const auto* view=RuleViews::Type(u.TClass)) {
        const auto& t=view->transport_rules;
        if (exiting && (t.present&32)) return t.no_queue_up_to_unload!=0;
        if (!exiting && (t.present&8)) return t.no_queue_up_to_enter!=0;
    }
    if (!Carrier(u)) return false;
    const auto* a=Service();
    if (!a) return false;
    int index=-1;
    if (exiting) {
        Value record{};
        if (!Inspect(u,("$Seat:"+std::to_string(rider.Fetch_ID())).c_str(),record) ||
            record.extra!=rider.Fetch_ID()) return false;
        index=int(record.frame);
    } else index=Seat(*a,u,rider,false);
    Slot s{};
    return index>=0 && Describe(*a,s,u,YR_SLOT_SEAT,index,&rider) &&
        (s.flags&(exiting ? YR_SLOT_FAST_EXIT : YR_SLOT_FAST_ENTER));
}
bool CanBoard(const TechnoClass& rider,const ObjectClass* object) {
    if (!object || object==&rider || !object->Is_Techno() || !Active(YR_CT_SEAT) ||
        !rider.Is_Foot() || rider.IsInTransport || rider.IsInLimbo || !rider.IsActive ||
        rider.IsTethered || rider.IsMindControlled() || rider.Strength<=0 || !rider.House) return false;
    auto& host=*static_cast<TechnoClass*>(const_cast<ObjectClass*>(object));
    if (!host.IsActive || host.IsInLimbo || host.Strength<=0 || host.IsInTransport ||
        host.IsSinking || host.MindControlledBy==&rider || !host.House || !Carrier(host)) return false;
    if (host.Fetch_RTTI()==RTTI_UNIT && rider.Fetch_RTTI()!=RTTI_AIRCRAFT && !rider.In_Air()) {
        // Respect the jumpjet sling's reserved boarding and landing path.
        if (!host.In_Air()) return false;
        const auto* cfg=Units::LiftTraits(host.TClass->Name());
        if (cfg && (cfg->flags&YR_LIFT_ENABLE)) return false;
    }
    return HasRoom(host,const_cast<TechnoClass*>(&rider));
}
struct Footprint {
    int x,y,w=1,h=1;
    explicit Footprint(const TechnoClass& host) : x(host.PositionCell.X),y(host.PositionCell.Y) {
        if (host.Fetch_RTTI()==RTTI_BUILDING) {
            const auto* t=static_cast<const BuildingClass&>(host).Class;
            w=std::clamp(t->Width(),1,512); h=std::clamp(t->Height(),1,512);
        }
    }
    bool nearCell(Cell at) const {
        return at.X>=x-1 && at.Y>=y-1 && at.X<=x+w && at.Y<=y+h;
    }
};
bool Board(FootClass& rider,AbstractClass* goal) {
    if (!goal || !goal->Is_Techno() || !Active(YR_CT_SEAT) || rider.MissionQueue!=MISSION_NONE) return false;
    auto& host=*static_cast<TechnoClass*>(goal);
    if (!CanBoard(rider,&host)) return false;
    const Footprint area(host);
    if (!area.nearCell(rider.PositionCell) ||
        (!host.In_Air() && !rider.In_Air() && rider.IsOnBridge!=host.IsOnBridge)) {
        // Only a commanded rider follows the current transport. No global queue.
        auto dest=host.Center_Coord();
        if (rider.In_Air() || rider.Fetch_RTTI()==RTTI_AIRCRAFT)
            dest.Z=Map.Get_Height_GL(dest)+(std::max)(1,int(rider.TClass->GetFlightLevel()));
        else if (host.In_Air()) dest.Z=Map.Get_Height_GL(dest);
        if (!rider.Locomotion->Is_Moving() || ((unsigned(Frame)+unsigned(rider.Fetch_ID()))%15)==0)
            rider.Locomotion->Move_To(dest);
        return true;
    }
    if (rider.ContainsLink(&host)) rider.Transmit_Message(RADIO_OVER_OUT,&host);
    if (!YR::Game::PassengerLimbo::Enter(rider)) return true;
    rider.ArchiveTarget=nullptr;
    rider.IsOnBridge=false;
    rider.IsInTransport=true;
    rider.Transporter=&host;
    rider.MissionAccumulateTime=0;
    host.AddPassenger(&rider);
    if (host.TClass->OpenTopped) host.EnteredOpenTopped(&rider);
    if (rider.TClass->OpenTopped) rider.SetTargetForPassengers(nullptr);
    rider.Hidden();
    return true;
}
bool ReleaseOne(TechnoClass& host) {
    auto* p=host.Cargo.Attached_Object();
    if (!p || !Carrier(host)) return false;
    const bool aircraft=p->Fetch_RTTI()==RTTI_AIRCRAFT;
    const bool airborne=host.In_Air();
    if (host.Fetch_RTTI()==RTTI_UNIT && !airborne && !aircraft) return false;
    if (host.IsInLimbo || host.EMPLockRemaining || host.MissionQueue!=MISSION_NONE) return true;
    const Footprint area(host);
    const bool fast=FastTransfer(host,*p,true);
    Cell exit=CELL_NONE,out=CELL_NONE;
    // Inspect only the footprint perimeter, never the interior or the map.
    const int side=area.w+area.h+2;
    for (int i=0;i<2*side;++i) {
        const int k=i%side;
        int x=area.x-1,y=area.y-1;
        if (k<=area.w) x+=k;
        else { x+=area.w+1; y+=k-area.w-1; }
        if (i>=side) { x=2*area.x+area.w-1-x; y=2*area.y+area.h-1-y; }
        const Cell c(x,y);
        auto legal=[&](Cell cell) {
            return Map.In_Radar(cell) && !Map[cell].IsUnderBridge && p->Can_Enter_Cell(&Map[cell])==MOVE_OK;
        };
        if (!legal(c)) continue;
        if (exit==CELL_NONE) exit=c;
        if (fast) break;
        const Cell further(x+(x>=area.x+area.w)-(x<area.x),y+(y>=area.y+area.h)-(y<area.y));
        if (legal(further)) { exit=c; out=further; break; }
    }
    if (exit==CELL_NONE) return true;
    p=host.Cargo.Detach_Object();
    if (!p) return true;
    const YR::Common::Engine::UnloadScope unloading(p);
    Coord pos(exit);
    pos.Z=Map.Get_Height_GL(pos);
    if (aircraft) pos.Z+=p->TClass->GetFlightLevel();
    else if (airborne) pos.Z=(std::max)(pos.Z+1,int(host.PositionCoord.Z));
    const bool drop=airborne && !aircraft;
    if (drop) out=CELL_NONE;
    if (!(drop ? p->Paradrop(pos) : p->Unlimbo(pos,host.PrimaryFacing.Current().As_Dir256()))) {
        host.Cargo.Attach(p);
        return true;
    }
    if (p->InOpenToppedTransport) host.ExitedOpenTopped(p);
    if (host.Is_Foot() && host.TClass->Gunner && !host.Cargo.How_Many()) static_cast<FootClass&>(host).RemoveGunner(p);
    if (host.TClass->LeaveTransportSound!=-1)
        VocClass::PlayIndexAtPos(host.TClass->LeaveTransportSound,host.PositionCoord,0);
    if (drop) VocClass::PlayAt(Rule->ChuteSound,pos);
    p->Transporter=nullptr;
    p->IsInTransport=false;
    if (out!=CELL_NONE) p->Assign_Destination(&Map[out],true);
    p->QueueMission(out==CELL_NONE ? MISSION_GUARD : MISSION_MOVE,false);
    if (!host.Cargo.How_Many()) host.QueueMission(MISSION_GUARD,false);
    return true;
}
void Roster(TechnoClass& u) {
    if (!Active(YR_CT_SEAT) || !u.TClass) return;
    const auto* a=Service();
    const unsigned n=a?a->count(u.TClass->Name(),YR_SLOT_SEAT):0;
    if (!n) return;
    auto& ledger=Book(u);
    std::map<int,int> old;
    auto it=ledger.lower_bound("$Seat:");
    while (it!=ledger.end() && it->first.starts_with("$Seat:")) {
        old.emplace(it->second.extra,int(it->second.frame));
        it=ledger.erase(it);
    }
    for (unsigned i=0;i<n;++i) {
        Slot s{};
        if (Describe(*a,s,u,YR_SLOT_SEAT,i)) ledger[s.name]={};
    }
    // Transfers can replace an entire linked roster. Retain assigned slots
    // even above a lowered cap. Native cargo is prepended, admit new entries
    // in reverse traversal order, after restoring incumbents.
    const auto add=[&](TechnoClass& p,int index){
        Slot s{};
        if (index<0 || !Describe(*a,s,u,YR_SLOT_SEAT,index,&p)) return;
        auto cost=Cost(*a,u,index,p,s);
        if (cost<0. || !std::isfinite(cost)) cost=p.TClass->Size;
        ledger[s.name].value+=cost;
        ledger["$Seat:"+std::to_string(p.Fetch_ID())]={cost,unsigned(index),p.Fetch_ID()};
    };
    std::vector<TechnoClass*> fresh;
    int left=u.Cargo.How_Many();
    for (auto* p=u.Cargo.Attached_Object();p && left-->0 && p->Is_Foot();p=static_cast<FootClass*>(p->Next)) {
        if (u.Fetch_RTTI()==RTTI_UNIT && static_cast<UnitClass&>(u).LiftedUnit==p->Fetch_ID()) continue;
        const auto found=old.find(p->Fetch_ID());
        if (found!=old.end() && unsigned(found->second)<n) add(*p,found->second);
        else fresh.push_back(p);
    }
    while (!fresh.empty()) {
        auto* p=fresh.back();
        fresh.pop_back();
        add(*p,Seat(*a,u,*p,true));
    }
}
// One outgoing and one incoming record per (source, source slot, victim).
// These ranges are stored inside the corresponding object's saved ledger.
// A fizzle is not a disconnect and repeated hits never add another layer.
static std::string Key(const char* prefix,int id,unsigned pos) {
    return prefix+std::to_string(id)+":"+std::to_string(pos);
}
static TechnoClass* Find(int id) {
    const auto* node=id>0?TargetTracker.Find_Index(id):nullptr;
    return node && node->Data && node->Data->Is_Techno() ? static_cast<TechnoClass*>(node->Data) : nullptr;
}
bool Controller(const TechnoClass& u) {
    if (!Active(YR_CT_MIND) || !u.TClass) return false;
    const auto* a=Service();
    return a && a->count(u.TClass->Name(),YR_SLOT_SOURCE);
}
static bool busy=false;
static bool Evaluate(TechnoClass&);
static void RememberLink(TechnoClass& from,TechnoClass& target,const Slot& s) {
    const unsigned visible=(s.flags&YR_SLOT_VISIBILITY)?(s.flags>>YR_SLOT_AUDIENCE_SHIFT)&7u:7u;
    const auto duration=Rule ? (std::max)(0,int(Rule->MindControlAttackLineFrames)) : 0;
    const int id=target.Fetch_ID();
    Book(from)["$Line:"+std::to_string(id)]={double(visible),uint32_t(Frame)+uint32_t(duration),id};
}
static void LoadChanged(TechnoClass& u,const Slot& s,double cap) {
    auto& ledger=Book(u);
    const double load=Read(u,s.name).value;
    const std::string name=s.name;
    if (name.size()>58) return;
    const double excess=cap<0.?0.:(std::max)(0.,load-cap);
    ledger["$MCl:"+name].value=load;
    ledger["$MCc:"+name].value=cap;
    ledger["$MCx:"+name].value=excess;
    if (!(s.flags&YR_SLOT_NATIVE_OVERLOAD)) return;
    const auto row="$Hot:"+name;
    if (load>cap+0.0001 && cap>=0.) ledger[row].value=load;
    else ledger.erase(row);
    // An edge change can remove the previous maximum. Only the controller's
    // overloaded slots need revisiting, no repeated scans in HandleOverload.
    double peak=0.;
    for (auto i=ledger.lower_bound("$Hot:");i!=ledger.end() && i->first.starts_with("$Hot:");++i)
        peak=(std::max)(peak,i->second.value);
    ledger["$Heat"].value=peak;
}
static void LoadChanged(TechnoClass& u,const Slot& s) {
    LoadChanged(u,s,Capacity(u,s));
}
int DynamicValue(TechnoClass& actor,const char* name,bool excess,double& value) {
    const auto* api=Service();
    if (!api || !actor.TClass) return 0;
    // Per requested capacity/excess read, inspect only this type's sparse
    // dynamic slots: native fields can change between controller ticks.
    const auto count=api->count(actor.TClass->Name(),YR_SLOT_DYNAMIC);
    for (unsigned i=0;i<count && i<limit;++i) {
        Slot slot{};
        if (!Describe(*api,slot,actor,YR_SLOT_DYNAMIC,i) || _stricmp(slot.name,name)) continue;
        bool available=false;
        const double cap=Capacity(actor,slot,&available);
        if (!available) return -1;
        value=excess ? (std::max)(0.,Read(actor,slot.name).value-cap) : cap;
        return 1;
    }
    return 0;
}
double NativeOverload(TechnoClass& actor) {
    // Driven by the existing controller tick. Native fields (e.g. health,
    // target or remaining ammo) can change without an edge mutation. Only
    // named dynamic slots are sampled, and only changes update the ledger.
    if (const auto* api=Service(); api && actor.TClass) {
        const auto count=api->count(actor.TClass->Name(),YR_SLOT_DYNAMIC);
        for (unsigned i=0;i<count && i<limit;++i) {
            Slot slot{};
            if (!Describe(*api,slot,actor,YR_SLOT_DYNAMIC,i) || !slot.capacity ||
                !*slot.capacity || strnlen(slot.name,59)>58) continue;
            const double cap=Capacity(actor,slot);
            char key[64];
            sprintf_s(key,"$MCc:%s",slot.name);
            Value previous{};
            if (!Inspect(actor,key,previous) || previous.value!=cap)
                LoadChanged(actor,slot,cap);
        }
    }
    return actor.CounterData ? Read(actor,"$Heat").value : 0.;
}
bool DrawContributors(TechnoClass& target, bool classify) {
    if (!target.CounterData) return false;
    const bool enabled=Active(YR_CT_MIND) && RulesActive() && PlayerPtr &&
        target.IsActive && target.Strength>0;
    if (!enabled && !classify) return false;
    const auto& rows=target.CounterData->entries;
    auto it=rows.lower_bound("$In:");
    if (it==rows.end() || !it->first.starts_with("$In:")) return false;
    if (!enabled) return true;
    auto* end=target.Transporter && Units::KeepControl() ? target.Transporter : &target;
    if (end->IsInLimbo || !end->IsVisible || !end->TClass) return true;
    char key[32];
    sprintf_s(key,"$Line:%d",target.Fetch_ID());
    // Only the recipient's incoming links. The source may be aboard or
    // offscreen. All channels of one owner share the '$In:<id>:' prefix.
    int last=-1,index=0;
    for (;it!=rows.end() && it->first.starts_with("$In:");++it) {
        const int id=it->second.extra;
        if (id==last) continue;
        last=id;
        auto* source=Find(id);
        if (!source || source==target.MindControlledBy || !source->IsActive ||
            !source->House || source->Strength<=0 || !source->CounterData) continue;
        auto& owner=*source;
        auto* origin=owner.Transporter && Units::KeepControl() ? owner.Transporter : &owner;
        if (!origin->IsVisible || origin->IsInLimbo) continue;
        Value edge{};
        if (!Inspect(owner,key,edge) || edge.extra!=target.Fetch_ID()) continue;
        const unsigned audience=owner.House==PlayerPtr?1u:owner.House->Is_Ally(PlayerPtr)?2u:4u;
        if (edge.value<0. || edge.value>7. || !(unsigned(edge.value)&audience)) continue;
        if (!owner.IsSelected && !origin->IsSelected && !target.IsSelected && !end->IsSelected &&
            uint32_t(Frame)>=edge.frame) continue;
#if defined(YR_X64_DX11)
        const YR::Display::LinkQuery query;
        const auto revision=incomingRevision;
        const auto* const giver=owner.House;
        const auto* const receiver=target.House;
        const auto* const sourceCarrier=owner.Transporter;
        const auto* const targetCarrier=target.Transporter;
        const auto from=origin->PositionCoord, to=end->PositionCoord;
        const auto current=[&] {
            return revision==incomingRevision && query.Current() && owner.House==giver && target.House==receiver &&
                owner.Transporter==sourceCarrier && target.Transporter==targetCarrier && end->TClass &&
                origin->IsVisible && end->IsVisible && !origin->IsInLimbo && !end->IsInLimbo &&
                origin->PositionCoord==from && end->PositionCoord==to;
        };
#endif
        Coord where=end->Center_Coord();
#if defined(YR_X64_DX11)
        if (!current()) return true;
#endif
        where.Z+=end->TClass->LeptonMindControlOffset;
        Coord start=origin->Fire_Coord(-1-index++%5,Coord(0,0,0));
#if defined(YR_X64_DX11)
        if (!current()) return true;
#endif
        if (origin==end) {start=where; start.X+=128; start.Z+=128;}
        origin->Draw_A_Link_To(start,where,owner.House->RemapColorRGB);
    }
    return true;
}
static bool Evict(TechnoClass& u,const Slot& s,unsigned position,double cap,bool apply) {
    if (!(s.flags&(YR_SLOT_OLDEST|YR_SLOT_NEWEST)) || s.cost>cap+0.0001 || !u.CounterData) return false;
    auto& ledger=u.CounterData->entries;
    const auto prefix="$Slot:"+std::to_string(position)+":";
    std::vector<Value> candidates;
    // Only the saturated source slot, never the player's other controllers.
    // Preflight the complete removal set before mutating either endpoint.
    for (auto it=ledger.lower_bound(prefix);it!=ledger.end() && it->first.starts_with(prefix);++it)
        candidates.push_back(it->second);
    std::sort(candidates.begin(),candidates.end(),[&](const auto& x,const auto& y){
        if (x.frame==y.frame) return x.extra<y.extra;
        return s.flags&YR_SLOT_OLDEST ? x.frame<y.frame : x.frame>y.frame;
    });
    double load=Read(u,s.name).value;
    size_t count=0;
    while (count<candidates.size() && load+s.cost>cap+0.0001) load=(std::max)(0.,load-candidates[count++].value);
    if (load+s.cost>cap+0.0001) return false;
    if (!apply) return true;
    ledger[s.name].value=load;
    for (size_t i=0;i<count;++i) {
        const int id=candidates[i].extra;
        ledger.erase(Key("$Out:",id,position));
        ledger.erase(Key("$Slot:",position,id));
        const auto peer="$Out:"+std::to_string(id)+":";
        const auto rest=ledger.lower_bound(peer);
        if (rest==ledger.end() || !rest->first.starts_with(peer)) ledger.erase("$Line:"+std::to_string(id));
        if (auto* v=Find(id);v && v->CounterData) {
            if (v->CounterData->entries.erase(Key("$In:",u.Fetch_ID(),position))) ++incomingRevision;
            Evaluate(*v);
        }
    }
    return true;
}
static bool Plan(TechnoClass& u,TechnoClass& v,bool apply,const char* weapon) {
    const auto* a=Service();
    if (!a || !u.House || !v.House || !u.TClass || !v.TClass || !u.IsActive || !v.IsActive ||
        u.IsInLimbo || v.IsInLimbo || &u==&v || u.Strength<=0 || v.Strength<=0 || u.Fetch_ID()<=0 || v.Fetch_ID()<=0) return false;
    const unsigned n=a->count(u.TClass->Name(),YR_SLOT_SOURCE);
    const unsigned targets=a->count(v.TClass->Name(),YR_SLOT_TARGET);
    bool linked=false;
    for (unsigned i=0;i<n;++i) {
        Slot s{};
        if (!Describe(*a,s,u,YR_SLOT_SOURCE,i,&v) || !(s.flags&YR_SLOT_ALLOW)) continue;
        if (weapon && a->allows && !a->allows(weapon,s.name)) continue;
        bool match=targets==0;
        for (unsigned j=0;j<targets && !match;++j) {
            Slot t{};
            match=Describe(*a,t,v,YR_SLOT_TARGET,j) && !_stricmp(t.channel,s.channel);
        }
        if (!match) continue;
        const auto outgoing=Key("$Out:",v.Fetch_ID(),i);
        if (u.CounterData && u.CounterData->entries.contains(outgoing)) {
            if (!apply) return true;
            linked=true;
            continue;
        }
        const double load=Read(u,s.name).value;
        const double cap=s.flags&YR_SLOT_OVERLOAD ? s.limit : Capacity(u,s);
        if (!std::isfinite(load+s.cost)) continue;
        if (apply && (Book(u).size()+9>=limit || Book(v).size()+5*targets+6>=limit)) continue;
        if (cap>=0. && load+s.cost>cap+0.0001 && !Evict(u,s,i,cap,apply)) continue;
        if (!apply) return true;
        Book(u)[outgoing]={s.cost,i,v.Fetch_ID()};
        Book(u)[Key("$Slot:",i,v.Fetch_ID())]={s.cost,++Book(u)[s.name].frame,v.Fetch_ID()};
        Book(v)[Key("$In:",u.Fetch_ID(),i)]={s.strength,i,u.Fetch_ID()};
        v.Wake_Tactical_Marker();
        Book(u)[s.name].value+=s.cost;
        LoadChanged(u,s);
        RememberLink(u,v,s);
        linked=true;
    }
    return linked;
}
bool CanLink(TechnoClass& u,TechnoClass& v,const char* weapon) {
    return Plan(u,v,false,weapon);
}
static bool Evaluate(TechnoClass& v) {
    const auto* a=Service();
    if (!a || !v.CounterData || !v.TClass || !v.House || !v.IsActive || v.IsInLimbo || v.Strength<=0) return false;
    auto& ledger=v.CounterData->entries;
    const auto n=a->count(v.TClass->Name(),YR_SLOT_TARGET);
    std::vector<Slot> targets(n);
    for (unsigned i=0;i<n;++i) if (!Describe(*a,targets[i],v,YR_SLOT_TARGET,i)) return false;
    struct Player {
        std::map<std::string,double> channels;
        std::vector<double> totals;
        TechnoClass* first=nullptr;
        bool ready=false;
    };
    std::map<int,Player> people;
    // Only the victim's own incoming edges. Different players never pool
    // strength. A channel can satisfy more than one target slot.
    for (auto it=ledger.lower_bound("$In:");it!=ledger.end() && it->first.starts_with("$In:");++it) {
        auto* src=Find(it->second.extra);
        Slot s{};
        if (!src || !src->House || !src->IsActive || src->IsInLimbo || src->Strength<=0 ||
            !Describe(*a,s,*src,YR_SLOT_SOURCE,it->second.frame,&v)) continue;
        auto& p=people[src->House->Fetch_Heap_ID()];
        if (!p.first || src->Fetch_ID()<p.first->Fetch_ID()) p.first=src;
        if (!n) {
            std::string channel=s.channel;
            for (auto& c:channel) if (c>='A' && c<='Z') c=char(c+32);
            p.channels[channel]+=it->second.value;
        } else {
            p.totals.resize(n);
            for (unsigned j=0;j<n;++j)
                if (!_stricmp(targets[j].channel,s.channel)) p.totals[j]+=it->second.value;
        }
    }
    int selected=-1;
    std::vector<double> maximum(n),pressure(n);
    std::map<std::string,std::pair<double,double>> channels;
    for (auto& [id,p]:people) {
        if (n) {
            bool all=true,any=false;
            for (unsigned j=0;j<n;++j) {
                const bool reached=Reached(*a,p.totals[j],targets[j].maximum,true);
                all&=reached; any|=reached;
                maximum[j]=(std::max)(maximum[j],p.totals[j]);
                pressure[j]+=p.totals[j];
            }
            p.ready=targets[0].flags&YR_SLOT_ANY ? any : all;
        } else {
            for (auto& [channel,amount]:p.channels) {
                p.ready|=Reached(*a,amount,1.,false);
                auto& [peak,total]=channels[channel];
                peak=(std::max)(peak,amount);
                total+=amount;
            }
        }
        if (p.ready && (selected<0 || v.MindControlledBy && v.House==p.first->House)) selected=id;
    }
    // The strongest single house and total pressure have distinct meanings.
    // Retire obsolete channel-only readings on disconnect, not on every tick.
    for (const char* prefix:{"$MCs:","$MCp:","$MCt:"}) {
        if (n) break;
        auto row=ledger.lower_bound(prefix);
        while (row!=ledger.end() && row->first.starts_with(prefix)) {
            if (channels.contains(row->first.substr(5))) { ++row; continue; }
            if (prefix[3]=='s') {
                const auto name=row->first.substr(5);
                ledger.erase("$MCx:"+name);
                ledger.erase("$MCc:"+name);
            }
            row=ledger.erase(row);
        }
    }
    auto reading=[&](const std::string& name,double peak,double total,double need,double tolerance) {
        if (name.size()>58 || ledger.size()+5>=limit) return;
        ledger["$MCs:"+name].value=peak;
        ledger["$MCp:"+name].value=total;
        ledger["$MCc:"+name].value=need;
        ledger["$MCt:"+name].value=tolerance;
        ledger["$MCx:"+name].value=(std::max)(0.,total-tolerance);
    };
    for (unsigned j=0;j<n;++j) {
        ledger[targets[j].name].value=maximum[j];
        reading(targets[j].name,maximum[j],pressure[j],targets[j].maximum,targets[j].tolerance);
    }
    for (auto& [channel,levels]:channels) reading(channel,levels.first,levels.second,1.,1.);
    if (v.MindControlledBy && v.MindControlledBy->CaptureManager) {
        if (selected>=0 && people[selected].first->House==v.House) {
            const auto prefix="$In:"+std::to_string(v.MindControlledBy->Fetch_ID())+":";
            const auto it=ledger.lower_bound(prefix);
            if (it!=ledger.end() && it->first.starts_with(prefix)) return false;
        }
        if (ledger.contains("$Controlled")) {
            ledger.erase("$Controlled");
            v.MindControlledBy->CaptureManager->FreeUnit(&v);
        } else return false;
    }
    if (selected<0) return false;
    auto& sender=*people[selected].first;
    CaptureManagerClass* mgr=sender.CaptureManager;
    if (!mgr) return false;
    if (mgr->CaptureUnit(&v)) {
        Book(v)["$Controlled"]={1.,0,sender.Fetch_ID()};
        return true;
    }
    return false;
}
bool Link(TechnoClass& u,TechnoClass& v,const char* weapon) {
    if (!Controller(u)) return u.CaptureManager && u.CaptureManager->CaptureUnit(&v);
    if (busy || !u.CaptureManager || !u.CaptureManager->CanCapture(&v)) return false;
    busy=true;
    struct Release { ~Release(){busy=false;} } release;
    return Plan(u,v,true,weapon) && Evaluate(v);
}
static void Disconnect(TechnoClass& u,TechnoClass& v) {
    if (!u.CounterData || !v.CounterData) return;
    const auto* a=Service();
    if (!a) return;
    auto& ledger=u.CounterData->entries;
    ledger.erase("$Line:"+std::to_string(v.Fetch_ID()));
    const auto prefix="$Out:"+std::to_string(v.Fetch_ID())+":";
    auto it=ledger.lower_bound(prefix);
    while (it!=ledger.end() && it->first.starts_with(prefix)) {
        const auto row=it->second;
        it=ledger.erase(it);
        ledger.erase(Key("$Slot:",row.frame,v.Fetch_ID()));
        Slot s{};
        if (Describe(*a,s,u,YR_SLOT_SOURCE,row.frame)) {
            auto& load=ledger[s.name].value;
            load=(std::max)(0.,load-row.value);
            LoadChanged(u,s);
        }
        if (v.CounterData->entries.erase(Key("$In:",u.Fetch_ID(),row.frame))) ++incomingRevision;
    }
}
void Released(TechnoClass& u,TechnoClass& v) {
    if (busy || !Active(YR_CT_MIND) || !v.CounterData || !v.CounterData->entries.erase("$Controlled")) return;
    Disconnect(u,v);
}
static bool MoveLinks(TechnoClass& from,TechnoClass& to,TechnoClass& target,bool commit,bool primary) {
    const auto* a=Service();
    if (busy || !a || !from.CounterData || !target.CounterData || !from.TClass || !to.TClass ||
        &from==&to || &target==&to || !target.IsActive || target.IsInLimbo || target.Strength<=0 ||
        !target.TClass || (primary && !target.CounterData->entries.contains("$Controlled"))) return false;
    // Prefer distinct connections. A channel with neither a free slot
    // nor an equivalent connection rejects the entire handoff.
    struct Move { Slot slot; unsigned position; };
    std::vector<Move> pairs;
    const auto prefix="$Out:"+std::to_string(target.Fetch_ID())+":";
    auto& source=from.CounterData->entries;
    const unsigned count=a->count(to.TClass->Name(),YR_SLOT_SOURCE);
    std::set<unsigned> assigned;
    bool coalesced=false;
    for (auto it=source.lower_bound(prefix);it!=source.end() && it->first.starts_with(prefix);++it) {
        Slot s{};
        if (!Describe(*a,s,from,YR_SLOT_SOURCE,it->second.frame,&target)) return false;
        bool found=false,duplicate=false;
        for (unsigned i=0;i<count;++i) {
            Slot r{};
            if (!Describe(*a,r,to,YR_SLOT_SOURCE,i,&target) ||
                !(r.flags&YR_SLOT_ALLOW) || _stricmp(r.channel,s.channel)) continue;
            const double maxCost=(r.flags&YR_SLOT_OVERLOAD) ? r.limit : Capacity(to,r);
            // Prefer a free compatible slot. The same receiver/slot/target
            // tuple already carries its own strength and incurs no new cost.
            const bool reuse=assigned.contains(i) || (to.CounterData &&
                to.CounterData->entries.contains(Key("$Out:",target.Fetch_ID(),i)));
            const double used=Read(to,r.name).value+(reuse ? 0. : r.cost);
            if (!std::isfinite(used) || (maxCost>=0. && used>maxCost+0.0001)) continue;
            if (reuse) { duplicate=true; continue; }
            assigned.insert(i);
            pairs.push_back({r,i});
            found=true;
            break;
        }
        if (!found && !duplicate) return false;
        coalesced|=!found;
    }
    if (pairs.empty() && !coalesced) return false;
    if (!pairs.empty() && to.CounterData && to.CounterData->entries.size()+9*pairs.size()>=limit) return false;
    if (!commit) return true;
    Disconnect(from,target);
    for (auto& moved:pairs) {
        const unsigned i=moved.position;
        Book(to)[Key("$Out:",target.Fetch_ID(),i)]={moved.slot.cost,i,target.Fetch_ID()};
        Book(to)[Key("$Slot:",i,target.Fetch_ID())]={moved.slot.cost,++Book(to)[moved.slot.name].frame,target.Fetch_ID()};
        Book(target)[Key("$In:",to.Fetch_ID(),i)]={moved.slot.strength,i,to.Fetch_ID()};
        target.Wake_Tactical_Marker();
        Book(to)[moved.slot.name].value+=moved.slot.cost;
        LoadChanged(to,moved.slot);
        RememberLink(to,target,moved.slot);
    }
    if (primary) Book(target)["$Controlled"].extra=to.Fetch_ID();
    busy=true;
    struct Release { ~Release(){busy=false;} } release;
    Evaluate(target);
    return true;
}
bool Transfer(TechnoClass& from,TechnoClass& to,TechnoClass& target,bool commit) {
    return MoveLinks(from,to,target,commit,true);
}
bool HasConnections(const TechnoClass& actor) {
    if (!actor.CounterData || !Active(YR_CT_MIND)) return false;
    const auto& rows=actor.CounterData->entries;
    const auto it=rows.lower_bound("$Out:");
    return it!=rows.end() && it->first.starts_with("$Out:");
}
static bool Eligible(const TechnoClass& from,TechnoClass& to) {
    if (&from==&to || !from.House || from.House!=to.House || !from.IsActive || !to.IsActive ||
        !from.CaptureManager || !to.CaptureManager || from.Strength<=0 || to.Strength<=0 ||
        from.IsInLimbo || to.IsInLimbo || to.Deactivated || to.IsUnderEMP() ||
        to.MindControlledBy || to.MindControlledByHouse ||
        (to.Fetch_RTTI()==RTTI_BUILDING && !to.IsPowerOnline()) || !Controller(from) || !Controller(to)) return false;
    const auto* send=Units::Traits(from.TClass->Name());
    const auto* receive=Units::Traits(to.TClass->Name());
    return send && (send->flags&YR_CONTROL_SEND) && receive && (receive->flags&YR_CONTROL_RECEIVE);
}
static bool MovePending(TechnoClass& from,TechnoClass& to,TechnoClass& victim) {
    // A native control node owns the original house. Leave that case to
    // Accept_Control. A contributor must never overwrite another primary.
    if (victim.MindControlledBy==&from || !Eligible(from,to)) return false;
    const int sender=from.Fetch_ID(),receiver=to.Fetch_ID();
    if (!MoveLinks(from,to,victim,true,false)) return false;
    if (Find(sender)==&from) Units::TransferFeedback(from,false);
    if (Find(receiver)==&to) Units::TransferFeedback(to,true);
    return true;
}
int TransferPending(TechnoClass& from,TechnoClass& to,int count) {
    if (!count || !HasConnections(from) || !Eligible(from,to)) return 0;
    const int sender=from.Fetch_ID(),receiver=to.Fetch_ID();
    // Capture callbacks can replace the ledger. Snapshot just this
    // donor's distinct peers, in stable game-ID order, once per handoff.
    std::set<int> pending;
    const auto& rows=from.CounterData->entries;
    for (auto it=rows.lower_bound("$Out:");it!=rows.end() && it->first.starts_with("$Out:");++it)
        pending.insert(it->second.extra);
    int moved=0;
    for (int id:pending) {
        if (auto* v=Find(id); v && MovePending(from,to,*v)) {
            if (++moved==count || Find(sender)!=&from || Find(receiver)!=&to) break;
        }
    }
    return moved;
}
bool ReceivePending(TechnoClass& to,TechnoClass& target) {
    if (!target.CounterData || !Controller(to)) return false;
    // Only own donors may transfer a partially linked enemy. No relation
    // to another player or a native primary can be seized by this path.
    std::set<int> incoming;
    const auto& rows=target.CounterData->entries;
    for (auto it=rows.lower_bound("$In:");it!=rows.end() && it->first.starts_with("$In:");++it)
        incoming.insert(it->second.extra);
    for (int id:incoming)
        if (auto* src=Find(id); src && MovePending(*src,to,target)) return true;
    return false;
}
void Removed(TechnoClass& u) {
    if (busy || !u.CounterData || !Active(YR_CT_MIND) || !Service()) return;
    auto& ledger=u.CounterData->entries;
    // Snapshot just this object's peer IDs; release can mutate both ends.
    std::set<int> outgoing,incoming;
    for (auto it=ledger.lower_bound("$Out:");it!=ledger.end() && it->first.starts_with("$Out:");++it) outgoing.insert(it->second.extra);
    for (auto it=ledger.lower_bound("$In:");it!=ledger.end() && it->first.starts_with("$In:");++it) incoming.insert(it->second.extra);
    for (int id:incoming) if (auto* src=Find(id)) Disconnect(*src,u);
    for (int id:outgoing) if (auto* v=Find(id)) {
        Disconnect(u,*v);
        if (busy || !v->IsActive || v->Strength<=0) continue;
        busy=true;
        if (v->MindControlledBy==&u && u.CaptureManager && v->CounterData && v->CounterData->entries.erase("$Controlled"))
            u.CaptureManager->FreeUnit(v);
        Evaluate(*v);
        busy=false;
    }
}
}
