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
static bool DescribeType(const API& api,Slot& s,const TechnoTypeClass& type,unsigned mode,unsigned i,
                         const TechnoClass* other=nullptr) {
    s.struct_size=sizeof(s);
    if (other && !other->TClass) return false;
    const auto kind=!other ? 0 : other->Fetch_RTTI()==RTTI_INFANTRY ? 1 :
        other->Fetch_RTTI()==RTTI_UNIT ? 2 : other->Fetch_RTTI()==RTTI_AIRCRAFT ? 4 : 8;
    return api.describe(type.Name(),mode,i,other?other->TClass->Name():nullptr,kind,
         other ? other->TClass->Size : 0.,&s) && s.struct_size>=sizeof(s) &&
         valid(s.name) && s.channel && *s.channel && std::isfinite(s.cost);
}
static bool Describe(const API& api,Slot& s,const TechnoClass& u,unsigned mode,unsigned i,
                     const TechnoClass* other=nullptr) {
    return u.TClass && DescribeType(api,s,*u.TClass,mode,i,other);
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
    if (!RulesActive() || !u.TClass) return false;
    if ((u.MindControlledBy==&rider || rider.IsMindControlled()) &&
        !(u.Fetch_RTTI()==RTTI_UNIT && Units::KeepControl())) return false;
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
        rider.IsTethered || rider.Strength<=0 || !rider.House) return false;
    auto& host=*static_cast<TechnoClass*>(const_cast<ObjectClass*>(object));
    if (!host.IsActive || host.IsInLimbo || host.Strength<=0 || host.IsInTransport ||
        host.IsSinking || !host.House || !Carrier(host)) return false;
    if ((host.MindControlledBy==&rider || rider.IsMindControlled()) &&
        !(host.Fetch_RTTI()==RTTI_UNIT && Units::KeepControl())) return false;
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
    Coord pos(exit);
    pos.Z=Map.Get_Height_GL(pos);
    if (aircraft) pos.Z+=p->TClass->GetFlightLevel();
    else if (airborne) pos.Z=(std::max)(pos.Z+1,int(host.PositionCoord.Z));
    const bool drop=airborne && !aircraft;
    if (drop) out=CELL_NONE;
    host.Cargo.TryPlace(host,*p,nullptr,p->IsOnBridge,[&] {
        return drop ? p->Paradrop(pos) : p->Unlimbo(pos,host.PrimaryFacing.Current().As_Dir256());
    },[&] {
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
    });
    return true;
}
static void RebuildSeats(TechnoClass& u,const TechnoTypeClass* previous) {
    if (!Active(YR_CT_SEAT) || !u.TClass) return;
    const auto* a=Service();
    if (!a) return;
    const unsigned n=a->count(u.TClass->Name(),YR_SLOT_SEAT);
    const unsigned before=previous ? a->count(previous->Name(),YR_SLOT_SEAT) : 0;
    if ((!n && !before) || (!u.CounterData && !u.Cargo.How_Many())) return;
    auto& ledger=Book(u);
    std::vector<int> positions;
    if (before) {
        // Only on an in-place type change. Merge the two registration-
        // ordered seat lists once. Neither a roster position nor a passenger
        // ID identifies a counter in another type. Do not replay boarding.
        positions.resize(before,-1);
        unsigned next=0;
        for (unsigned i=0;i<before;++i) {
            Slot from{};
            if (!DescribeType(*a,from,*previous,YR_SLOT_SEAT,i)) continue;
            while (next<n) {
                Slot to{};
                if (Describe(*a,to,u,YR_SLOT_SEAT,next) && to.index>=from.index) {
                    if (to.index==from.index) positions[i]=int(next);
                    break;
                }
                ++next;
            }
            if (positions[i]<0) ledger.erase(from.name);
        }
    }
    std::map<int,int> old;
    auto it=ledger.lower_bound("$Seat:");
    while (it!=ledger.end() && it->first.starts_with("$Seat:")) {
        const auto index=it->second.frame;
        if (!previous && index<n) old.emplace(it->second.extra,int(index));
        else if (index<positions.size() && positions[index]>=0) old.emplace(it->second.extra,positions[index]);
        it=ledger.erase(it);
    }
    if (!n) return;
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
// CounterPassengers::Used prices descendants with each outer bay's rules.
// A vanilla intermediate transport has no meter, but its parents can still
// charge for its contents. Follow only this branch on a cargo/type change.
static void RepriceParents(TechnoClass& member) {
    if (!member.Transporter || !Active(YR_CT_SEAT)) return;
    const auto* api=Service();
    if (!api) return;
    auto* child=&member;
    for (int left=Technos.Count();left>0 && child->Transporter;--left) {
        auto& parent=*child->Transporter;
        if (!parent.Cargo.How_Many()) break;
        if (parent.CounterData) {
            const auto& rows=parent.CounterData->entries;
            const auto it=rows.find("$Seat:"+std::to_string(child->Fetch_ID()));
            Slot seat{};
            // Reuse the normal accumulation order and the existing seat
            // assignments, including incumbents above a newly exceeded cap.
            if (it!=rows.end() && Describe(*api,seat,parent,YR_SLOT_SEAT,it->second.frame,child) &&
                (seat.flags&YR_SLOT_CONTENTS)) RebuildSeats(parent,nullptr);
        }
        child=&parent;
    }
}
void Roster(TechnoClass& u) {
    RebuildSeats(u,nullptr);
    RepriceParents(u);
}
static void RebuildSources(TechnoClass&,const TechnoTypeClass&);
static void AdoptNative(TechnoClass&);
void Converted(TechnoClass& u,const TechnoTypeClass& previous) {
    if (u.CounterData && Active(YR_CT_MIND)) {
        // The old target type may have used named slots, or just channel
        // readings. Retire only its recorded meters. Claim/release waits
        // until the new type is registered with its house again.
        auto& rows=u.CounterData->entries;
        auto it=rows.lower_bound("$MCs:");
        if (it!=rows.end() && it->first.starts_with("$MCs:")) if (const auto* api=Service()) {
            const bool named=api->count(previous.Name(),YR_SLOT_TARGET)!=0;
            while (it!=rows.end() && it->first.starts_with("$MCs:")) {
                const auto name=it->first.substr(5);
                if (named) rows.erase(name);
                rows.erase("$MCp:"+name);
                rows.erase("$MCt:"+name);
                rows.erase("$MCc:"+name);
                rows.erase("$MCx:"+name);
                it=rows.erase(it);
            }
        }
    }
    if (u.CaptureManager && u.CaptureManager->ControlNodes.Count() && Controller(u) &&
        !Service()->count(previous.Name(),YR_SLOT_SOURCE)) AdoptNative(u);
    else if (HasConnections(u)) RebuildSources(u,previous);
    if (!Active(YR_CT_SEAT)) return;
    if (u.CounterData || u.Cargo.How_Many()) RebuildSeats(u,&previous);
    // A rider's type can change the Size override in its carrier's bay.
    if (auto* host=u.Transporter; host && host->Cargo.How_Many()) Roster(*host);
}
// Registration numbers survive changes to either type's local slot order.
// Target zero denotes the implicit channel of this source slot. Only $In
// needs a position hint. The two outgoing rows carry one 64-bit order.
struct Edge {
    unsigned source{},target{};
    std::string key(const char* prefix,int peer) const {
        return prefix+std::to_string(peer)+":"+std::to_string(source)+":"+std::to_string(target);
    }
    std::string order(int peer) const {
        return "$Slot:"+std::to_string(source)+":"+std::to_string(peer)+":"+std::to_string(target);
    }
};
static Edge Decode(const char* first,const char* end,int peer,bool order=false) {
    unsigned a{},b{},target{};
    const auto number=[&](unsigned& n,char separator) {
        const auto result=std::from_chars(first,end,n);
        if (result.ec!=std::errc{} || (result.ptr-first>1 && *first=='0')) return false;
        first=result.ptr;
        if (!separator) return first==end;
        return first!=end && *first++==separator;
    };
    if (peer<=0 || !number(a,':') || !number(b,':') || !number(target,0) ||
        (order?b:a)!=unsigned(peer)) return {};
    return {order?a:b,target};
}
static Edge EdgeOf(const std::string& key,const Value& row,bool order=false) {
    return Decode(key.data()+(order?6:key[1]=='I'?4:5),key.data()+key.size(),row.extra,order);
}
static uint64_t LinkOrder(const Value& out,const Value& slot) {
    return (uint64_t(out.frame)<<32)|slot.frame;
}
// Only units of the same house can exchange links. Keep one serial in
// that house's existing saved ledger so an older link stays older when
// transferred between two controllers, even during the same frame.
static uint64_t NextLink(HouseClass& owner) {
    if (!owner.CounterData) owner.CounterData=new CounterLedger;
    auto& rows=owner.CounterData->entries;
    if (rows.size()>=limit && !rows.contains("$MCOrder")) return 0;
    auto& last=rows["$MCOrder"];
    const auto order=((uint64_t(last.value)<<32)|last.frame)+1;
    if (order) last={double(order>>32),uint32_t(order),0};
    return order;
}
static bool ValidateLinkRow(const counter_capacity::Entries& prior,const char* key,const Value& row,unsigned& pending) {
    // $Out sorts before $Slot. Check its local order record during the
    // existing load pass. Cross-object references aren't resolved here.
    if (!strcmp(key,"$MCOrder"))
        return !row.extra && (row.frame || row.value) && row.value>=0. && row.value<=UINT32_MAX &&
            row.value==uint32_t(row.value);
    if (!strncmp(key,"$Out:",5)) {
        ++pending;
        return row.value>=0. && Decode(key+5,key+strlen(key),row.extra).source;
    }
    if (!strncmp(key,"$Slot:",6)) {
        const auto edge=Decode(key+6,key+strlen(key),row.extra,true);
        if (!pending || !edge.source) return false;
        const auto out=prior.find(edge.key("$Out:",row.extra));
        if (out==prior.end() || out->second.value!=row.value || !LinkOrder(out->second,row)) return false;
        --pending;
    } else if (!strncmp(key,"$In:",4)) {
        return row.value>0. && Decode(key+4,key+strlen(key),row.extra).source;
    } else if (!strncmp(key,"$ToRC:",6) || !strncmp(key,"$FrRC:",6)) {
        if (row.extra<=0 || row.value<0. || row.value>INT_MAX || int(row.value)!=row.value ||
            (key[1]=='F' && row.value)) return false;
        char id[16];
        sprintf_s(id,"%d",row.extra);
        return !strcmp(key+6,id);
    }
    return true;
}
static bool SourceType(const API& a,Slot& s,const TechnoTypeClass& type,TechnoClass* victim,
                       unsigned& position,unsigned index) {
    if (!index) return false;
    if (DescribeType(a,s,type,YR_SLOT_SOURCE,position,victim) && s.index==index) return true;
    // Only a changed type can move a registered slot. The provider exposes
    // its own ordered sparse list, not an inverse index for every type.
    unsigned first=0,end=a.count(type.Name(),YR_SLOT_SOURCE);
    while (first<end) {
        const unsigned i=first+(end-first)/2;
        if (!DescribeType(a,s,type,YR_SLOT_SOURCE,i,victim)) return false;
        if (s.index==index) { position=i; return true; }
        if (s.index<index) first=i+1; else end=i;
    }
    return false;
}
static bool SourceSlot(const API& a,Slot& s,TechnoClass& source,TechnoClass* victim,
                       unsigned position,unsigned index) {
    return source.TClass && SourceType(a,s,*source.TClass,victim,position,index);
}
static TechnoClass* Find(int id) {
    const auto* node=id>0?TargetTracker.Find_Index(id):nullptr;
    return node && node->Data && node->Data->Is_Techno() ? static_cast<TechnoClass*>(node->Data) : nullptr;
}
bool ControllerType(const TechnoTypeClass& type) {
    if (!Active(YR_CT_MIND)) return false;
    const auto* a=Service();
    return a && a->count(type.Name(),YR_SLOT_SOURCE);
}
bool Controller(const TechnoClass& u) {
    return u.TClass && ControllerType(*u.TClass);
}
bool EnsureController(TechnoClass& u,const TechnoTypeClass& type) {
    if (u.CaptureManager || !ControllerType(type)) return true;
    // The x64 manager delegates admission and overload to the slots.
    // Keep the native node lifetime and the scenario's fallback capacity.
    try { u.CaptureManager=new CaptureManagerClass(&u,1,false); }
    catch (...) { return false; }
    u.Wake_Tactical_Marker();
    return true;
}
static bool busy=false,relieving=false;
struct BusyScope {
    bool prior=busy;
    BusyScope() { busy=true; }
    ~BusyScope() { busy=prior; }
};
// Only this exact control transition may retain the target's incoming
// edges. Outgoing edges belong to the old house, even during a nested claim.
// A null destination marks the internal FreeUnit step of Evaluate.
class ControlChange {
    inline static const ControlChange* current{};
    const ControlChange* prior=current;
    const TechnoClass& target;
    const HouseClass* owner;
    TechnoClass* successor;
public:
    ControlChange(const TechnoClass& u,const HouseClass* next,TechnoClass* replacement=nullptr)
        :target(u),owner(next),successor(replacement) { current=this; }
    ControlChange(const ControlChange&)=delete;
    ~ControlChange() { current=prior; }
    static bool Matches(const TechnoClass& u,const HouseClass* next) {
        return current && &current->target==&u && current->owner==next;
    }
    static bool TakeRelease(const TechnoClass& u,TechnoClass*& next) {
        if (!Matches(u,nullptr)) return false;
        next=current->successor;
        current=current->prior; // A nested unlink must use its own decision.
        return true;
    }
};
bool RestoreOwner(TechnoClass& target,HouseClass* owner) {
    ControlChange change(target,owner);
    return target.Captured(owner,true);
}
enum class Evaluation { Reconcile, Publish, Converted };
static bool Evaluate(TechnoClass&,Evaluation mode=Evaluation::Reconcile,TechnoClass** successor=nullptr);
static void RefreshHeat(counter_capacity::Entries& ledger) {
    // An edge change can remove the previous maximum. Only the controller's
    // overloaded slots need revisiting, no repeated scans in HandleOverload.
    double peak=0.;
    for (auto i=ledger.lower_bound("$Hot:");i!=ledger.end() && i->first.starts_with("$Hot:");++i)
        peak=(std::max)(peak,i->second.value);
    ledger["$Heat"].value=peak;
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
    RefreshHeat(ledger);
}
static void LoadChanged(TechnoClass& u,const Slot& s) {
    LoadChanged(u,s,Capacity(u,s));
}
static void RefreshLine(TechnoClass& from,TechnoClass& target,const Slot& s) {
    const unsigned visible=(s.flags&YR_SLOT_VISIBILITY)?(s.flags>>YR_SLOT_AUDIENCE_SHIFT)&7u:7u;
    const auto duration=Rule ? (std::max)(0,int(Rule->MindControlAttackLineFrames)) : 0;
    Book(from)["$Line:"+std::to_string(target.Fetch_ID())]={double(visible),uint32_t(Frame)+uint32_t(duration),target.Fetch_ID()};
    target.Wake_Tactical_Marker();
}
static void AddLink(TechnoClass& from,TechnoClass& target,const Slot& s,unsigned i,Edge edge,
                    const std::string& outgoing,uint64_t order) {
    auto& rows=Book(from);
    const int id=target.Fetch_ID();
    rows[outgoing]={s.cost,uint32_t(order>>32),id};
    auto& load=rows[s.name];
    rows[edge.order(id)]={s.cost,uint32_t(order),id};
    Book(target)[edge.key("$In:",from.Fetch_ID())]={s.strength,i,from.Fetch_ID()};
    load.value+=s.cost;
    LoadChanged(from,s);
    RefreshLine(from,target,s);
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
bool HasContributors(const TechnoClass& target) {
    if (!target.CounterData) return false;
    const auto& rows=target.CounterData->entries;
    const auto i=rows.lower_bound("$In:");
    return i!=rows.end() && i->first.starts_with("$In:");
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
static void DropEdge(TechnoClass& u,TechnoClass* v,int id,Edge edge) {
    auto& ledger=u.CounterData->entries;
    ledger.erase(edge.key("$Out:",id));
    ledger.erase(edge.order(id));
    const auto peer="$Out:"+std::to_string(id)+":";
    const auto rest=ledger.lower_bound(peer);
    if (rest==ledger.end() || !rest->first.starts_with(peer)) ledger.erase("$Line:"+std::to_string(id));
    if (v && v->CounterData && v->CounterData->entries.erase(edge.key("$In:",u.Fetch_ID()))) ++incomingRevision;
}
static void Reprice(TechnoClass& u,const Slot& slot,Value& out,Edge edge) {
    auto& rows=u.CounterData->entries;
    if (out.value!=slot.cost) {
        auto& load=rows[slot.name].value;
        load=(std::max)(0.,load-out.value+slot.cost);
        rows[edge.order(out.extra)].value=out.value=slot.cost;
    }
    LoadChanged(u,slot);
}
static void RebuildSources(TechnoClass& u,const TechnoTypeClass& previous) {
    const auto* a=Service();
    if (!a || !u.TClass) return;
    auto& rows=u.CounterData->entries;
    std::vector<int> changed;
    bool heat=false;
    // A pending contribution has no native node. Only this actor's ordered
    // outgoing rows identify its targets, charges and registration numbers.
    // Revalidate once per conversion and retain the original eviction order.
    auto it=rows.lower_bound("$Out:");
    while (it!=rows.end() && it->first.starts_with("$Out:")) {
        const auto current=it++;
        auto& out=current->second;
        const auto edge=EdgeOf(current->first,out);
        const int id=out.extra;
        auto* v=Find(id);
        Slot old{},slot{};
        const auto incoming=edge.key("$In:",u.Fetch_ID());
        auto* in=v && v->CounterData ? &v->CounterData->entries : nullptr;
        const auto found=in ? in->find(incoming) : counter_capacity::Entries::iterator{};
        const bool paired=in && found!=in->end();
        unsigned hint=paired?found->second.frame:0;
        const bool prior=SourceType(*a,old,previous,nullptr,hint,edge.source);
        const bool present=SourceType(*a,slot,*u.TClass,v,hint,edge.source);
        if (prior && (!present || !(slot.flags&YR_SLOT_NATIVE_OVERLOAD)))
            heat|=rows.erase(std::string("$Hot:")+old.name)!=0;
        if (paired && present && prior && !_stricmp(old.channel,slot.channel) && (slot.flags&YR_SLOT_ALLOW)) {
            found->second.frame=hint;
            Reprice(u,slot,out,edge);
            if (found->second.value==slot.strength) continue;
            found->second.value=slot.strength;
            if (changed.empty() || changed.back()!=id) changed.push_back(id);
            continue;
        }
        if (present) {
            auto& load=rows[slot.name].value;
            load=(std::max)(0.,load-out.value);
            LoadChanged(u,slot);
        } else if (prior) {
            const std::string name=old.name;
            rows.erase(name);
            rows.erase("$MCl:"+name);
            rows.erase("$MCc:"+name);
            rows.erase("$MCx:"+name);
        }
        DropEdge(u,v,id,edge);
        if (changed.empty() || changed.back()!=id) changed.push_back(id);
    }
    if (heat) RefreshHeat(rows);
    // Native release can synchronously mutate both ledgers. Reconcile each
    // affected target once, after all edits and without retaining iterators.
    BusyScope scope;
    for (int id:changed) if (auto* v=Find(id)) Evaluate(*v);
}
static bool Evict(TechnoClass& u,const Slot& s,double cap,bool apply) {
    if (!(s.flags&(YR_SLOT_OLDEST|YR_SLOT_NEWEST)) || s.cost>cap+0.0001 || !u.CounterData) return false;
    auto& ledger=u.CounterData->entries;
    const auto prefix="$Slot:"+std::to_string(s.index)+":";
    struct Candidate { Value row; Edge edge; uint64_t order; };
    std::vector<Candidate> candidates;
    // Only the saturated source slot, never the player's other controllers.
    // Preflight the complete removal set before mutating either endpoint.
    for (auto it=ledger.lower_bound(prefix);it!=ledger.end() && it->first.starts_with(prefix);++it) {
        const auto edge=EdgeOf(it->first,it->second,true);
        const auto out=ledger.find(edge.key("$Out:",it->second.extra));
        if (out==ledger.end()) return false;
        candidates.push_back({it->second,edge,LinkOrder(out->second,it->second)});
    }
    std::sort(candidates.begin(),candidates.end(),[&](const auto& left,const auto& right){
        if (left.order==right.order) return left.row.extra<right.row.extra;
        return s.flags&YR_SLOT_OLDEST ? left.order<right.order : left.order>right.order;
    });
    double load=Read(u,s.name).value;
    size_t count=0;
    while (count<candidates.size() && load+s.cost>cap+0.0001) load=(std::max)(0.,load-candidates[count++].row.value);
    if (load+s.cost>cap+0.0001) return false;
    if (!apply) return true;
    ledger[s.name].value=load;
    for (size_t i=0;i<count;++i) {
        const int id=candidates[i].row.extra;
        auto* v=Find(id);
        DropEdge(u,v,id,candidates[i].edge);
        if (v && v->CounterData) Evaluate(*v);
    }
    return true;
}
static bool Relieve(TechnoClass& u,TechnoClass& victim,bool apply);
static bool Present(const TechnoClass& actor);
static bool Plan(TechnoClass& u,TechnoClass& v,bool apply,const char* weapon,bool adopting=false) {
    const auto* a=Service();
    if (!a || !u.House || !v.House || !u.TClass || !v.TClass || !u.IsActive || !v.IsActive ||
        (adopting ? !Present(u) || !Present(v) : u.IsInLimbo || v.IsInLimbo) ||
        &u==&v || u.Strength<=0 || v.Strength<=0 || u.Fetch_ID()<=0 || v.Fetch_ID()<=0) return false;
    const unsigned n=a->count(u.TClass->Name(),YR_SLOT_SOURCE);
    const unsigned targets=a->count(v.TClass->Name(),YR_SLOT_TARGET);
    bool linked=false,triedRelief=false;
    for (unsigned i=0;i<n;++i) {
        Slot s{};
        if (!Describe(*a,s,u,YR_SLOT_SOURCE,i,&v) || !(s.flags&YR_SLOT_ALLOW)) continue;
        if (weapon && a->allows && !a->allows(weapon,s.name)) continue;
        // Target slots, not channels, incur cost. A denied second slot
        // leaves the successful first connection and its charge intact.
        for (unsigned j=0;j<(targets?targets:1u);++j) {
            Slot t{};
            if (targets && (!Describe(*a,t,v,YR_SLOT_TARGET,j) || _stricmp(t.channel,s.channel))) continue;
            const Edge edge{s.index,t.index};
            const auto outgoing=edge.key("$Out:",v.Fetch_ID());
            if (u.CounterData && u.CounterData->entries.contains(outgoing)) {
                if (!apply || adopting) return true;
                RefreshLine(u,v,s);
                linked=true;
                continue;
            }
            double load=Read(u,s.name).value;
            if (!std::isfinite(load+s.cost)) continue;
            if (apply && (Book(u).size()+9>=limit || Book(v).size()+6ull*targets+7>=limit)) continue;
            if (adopting) {
                // The node was already admitted. Charge only the first
                // matching pair, without replacing another incumbent.
                const auto order=NextLink(*u.House);
                if (!order) return false;
                AddLink(u,v,s,i,edge,outgoing,order);
                return true;
            }
            const bool overload=s.flags&YR_SLOT_OVERLOAD;
            const double cap=overload ? s.limit : Capacity(u,s);
            if (cap>=0. && s.cost>cap+0.0001) continue;
            if (!triedRelief && overload && (s.flags&YR_SLOT_TRANSFER) &&
                (apply || (cap>=0. && load+s.cost>cap+0.0001)) && load+s.cost>Capacity(u,s)+0.0001) {
                if (!apply) {
                    if (Relieve(u,v,false)) return true;
                    continue;
                }
                triedRelief=true;
                if (!Relieve(u,v,true)) return false;
                if (u.CounterData && u.CounterData->entries.contains(outgoing)) continue;
                load=Read(u,s.name).value;
            }
            if (cap>=0. && load+s.cost>cap+0.0001 && !Evict(u,s,cap,apply)) continue;
            if (!apply) return true;
            const auto order=NextLink(*u.House);
            if (!order) return linked;
            AddLink(u,v,s,i,edge,outgoing,order);
            linked=true;
        }
    }
    return linked;
}
bool CanLink(TechnoClass& u,TechnoClass& v,const char* weapon) {
    return Plan(u,v,false,weapon);
}
static bool Present(const TechnoClass& actor) {
    return !actor.IsInLimbo || ((actor.Transporter || actor.IsInTransport ||
        YR::Game::PassengerLimbo::Boarding(&actor) || YR::Common::Engine::UnloadScope::Matches(actor)) &&
        Units::KeepControl());
}
static void AdoptNative(TechnoClass& u) {
    auto* manager=u.CaptureManager;
    const EffectSubject source(&u);
    BusyScope scope;
    // Only on first entering slot control. The manager's own nodes are
    // the sole record of existing victims and their original owners.
    // Evaluate can remove the current node, shifting its successor left.
    for (int i=0,left=manager->ControlNodes.Count();left-->0 && i<manager->ControlNodes.Count();) {
        auto* node=manager->ControlNodes[i];
        auto* v=node?node->Unit:nullptr;
        if (!v || !node->OriginalOwner || v->MindControlledBy!=&u || !v->IsActive || !Present(*v) ||
            v->Strength<=0 || v->House!=u.House) { ++i; continue; }
        Plan(u,*v,true,nullptr,true);
        Book(*v)["$Controlled"]={1.,0,u.Fetch_ID()};
        Evaluate(*v);
        if (source.after(&u)!=EffectState::Current || u.CaptureManager!=manager) return;
        if (i<manager->ControlNodes.Count() && manager->ControlNodes[i]==node) ++i;
    }
}
static bool Evaluate(TechnoClass& v,Evaluation mode,TechnoClass** successor) {
    const auto* a=Service();
    if (!a || !v.CounterData || !v.TClass || !v.House || !v.IsActive || !Present(v) || v.Strength<=0) return false;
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
    // Only the victim's own incoming edges. Each edge contributes to exactly
    // one registered target, or to its source channel for implicit targets.
    auto incoming=ledger.lower_bound("$In:");
    while (incoming!=ledger.end() && incoming->first.starts_with("$In:")) {
        auto it=incoming++;
        auto* src=Find(it->second.extra);
        const auto edge=EdgeOf(it->first,it->second);
        Slot s{};
        const bool known=src && SourceSlot(*a,s,*src,&v,it->second.frame,edge.source);
        bool valid=known && (s.flags&YR_SLOT_ALLOW);
        auto dest=targets.end();
        if (valid && n) {
            dest=std::lower_bound(targets.begin(),targets.end(),edge.target,
                [](const Slot& slot,unsigned index){return slot.index<index;});
            valid=dest!=targets.end() && dest->index==edge.target && !_stricmp(dest->channel,s.channel);
        } else if (edge.target) valid=false;
        if (mode==Evaluation::Converted) {
            // Reuse this target's incoming pass. A new target rule may
            // change a source's cost or make just this pair inadmissible.
            if (!src || !src->CounterData) { ledger.erase(it); ++incomingRevision; continue; }
            auto& rows=src->CounterData->entries;
            auto out=rows.find(edge.key("$Out:",v.Fetch_ID()));
            if (!valid || out==rows.end()) {
                if (known && out!=rows.end()) {
                    auto& load=rows[s.name].value;
                    load=(std::max)(0.,load-out->second.value);
                    LoadChanged(*src,s);
                }
                DropEdge(*src,&v,v.Fetch_ID(),edge);
                continue;
            }
            if (out->second.value!=s.cost) Reprice(*src,s,out->second,edge);
        }
        if (!valid || !src->House || !src->IsActive || !Present(*src) || src->Strength<=0) continue;
        auto& p=people[src->House->Fetch_Heap_ID()];
        if (!p.first || src->Fetch_ID()<p.first->Fetch_ID()) p.first=src;
        if (!n) {
            std::string channel=s.channel;
            for (auto& c:channel) if (c>='A' && c<='Z') c=char(c+32);
            p.channels[channel]+=it->second.value;
        } else {
            p.totals.resize(n);
            p.totals[dest-targets.begin()]+=it->second.value;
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
    auto* winner=selected>=0?people[selected].first:nullptr;
    auto* replacement=winner && winner->House==v.House?winner:nullptr;
    if (mode==Evaluation::Publish) {
        if (successor) *successor=replacement;
        return false;
    }
    if (v.MindControlledBy && v.MindControlledBy->CaptureManager) {
        if (replacement) {
            const auto prefix="$In:"+std::to_string(v.MindControlledBy->Fetch_ID())+":";
            const auto it=ledger.lower_bound(prefix);
            if (it!=ledger.end() && it->first.starts_with(prefix)) return false;
        }
        if (ledger.contains("$Controlled")) {
            // Only the primary's last connection was lost. FreeUnit already
            // locates the native node, so let it pass that node directly.
            ControlChange release(v,nullptr,replacement);
            if (!v.MindControlledBy->CaptureManager->FreeUnit(&v) || replacement) return false;
        } else return false;
    }
    if (!winner) return false;
    auto& sender=*winner;
    CaptureManagerClass* mgr=sender.CaptureManager;
    if (!mgr) return false;
    ControlChange claim(v,sender.House);
    if (mgr->CaptureUnit(&v)) {
        Book(v)["$Controlled"]={1.,0,sender.Fetch_ID()};
        return true;
    }
    return false;
}
void ReconcileConvertedTarget(TechnoClass& u) {
    if (!HasContributors(u) || !Active(YR_CT_MIND)) return;
    BusyScope scope;
    Evaluate(u,Evaluation::Converted);
}
bool Link(TechnoClass& u,TechnoClass& v,const char* weapon) {
    if (!Controller(u)) return u.CaptureManager && u.CaptureManager->CaptureUnit(&v);
    if (busy || relieving || !u.CaptureManager || !u.CaptureManager->CanCapture(&v)) return false;
    BusyScope scope;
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
        const auto edge=EdgeOf(it->first,row);
        it=ledger.erase(it);
        ledger.erase(edge.order(v.Fetch_ID()));
        auto& incoming=v.CounterData->entries;
        const auto in=incoming.find(edge.key("$In:",u.Fetch_ID()));
        Slot s{};
        if (SourceSlot(*a,s,u,nullptr,in==incoming.end()?0:in->second.frame,edge.source)) {
            auto& load=ledger[s.name].value;
            load=(std::max)(0.,load-row.value);
            LoadChanged(u,s);
        }
        if (in!=incoming.end()) { incoming.erase(in); ++incomingRevision; }
    }
}
void ReleasePending(TechnoClass& u,TechnoClass& v) {
    if (!Active(YR_CT_MIND) || !v.CounterData) return;
    const auto& ledger=v.CounterData->entries;
    const auto prefix="$In:"+std::to_string(u.Fetch_ID())+":";
    auto it=ledger.lower_bound(prefix);
    if (it==ledger.end() || !it->first.starts_with(prefix)) return;
    BusyScope scope;
    Disconnect(u,v);
    Evaluate(v);
}
Release Released(TechnoClass& u,TechnoClass& v,int index) {
    if (!Active(YR_CT_MIND) || !v.CounterData) return Release::Native;
    auto& ledger=v.CounterData->entries;
    auto primary=ledger.find("$Controlled");
    if (primary==ledger.end() || primary->second.extra!=u.Fetch_ID()) return Release::Native;
    BusyScope scope;
    // FreeUnit still owns the original node. Another contributor can meet
    // the same house's threshold without sending or charging a new link.
    TechnoClass* next=nullptr;
    if (!ControlChange::TakeRelease(v,next)) {
        Disconnect(u,v);
        Evaluate(v,Evaluation::Publish,&next);
    }
    if (next && next!=&u && next->CaptureManager && next->CaptureManager->Owner==next) {
        auto& donor=*u.CaptureManager;
        Battle::ControlNote moved(YR_B_CONTROL_MOVE,next,&v,donor.ControlNodes[index]->OriginalOwner,&u);
        if (ControlMove{donor,*next->CaptureManager,index}.MoveNode()) {
            primary->second.extra=next->Fetch_ID();
            NativeOverload(u);
            NativeOverload(*next);
            moved.Commit();
            return Release::Passed;
        }
    }
    ledger.erase(primary);
    return Release::Restore;
}
static bool MoveLinks(TechnoClass& from,TechnoClass& to,TechnoClass& target,const ControlMove* primary) {
    const auto* a=Service();
    if (busy || !a || !from.CounterData || !target.CounterData || !from.TClass || !to.TClass ||
        &from==&to || &target==&to || !target.IsActive || target.IsInLimbo || target.Strength<=0 ||
        !target.TClass || (primary && !target.CounterData->entries.contains("$Controlled"))) return false;
    // Prefer distinct connections. A channel with neither a free slot
    // nor an equivalent connection rejects the entire handoff.
    struct Move { Slot slot; unsigned position; Edge edge; uint64_t order; bool reuse; };
    std::vector<Move> pairs;
    const auto prefix="$Out:"+std::to_string(target.Fetch_ID())+":";
    auto& source=from.CounterData->entries;
    const unsigned count=a->count(to.TClass->Name(),YR_SLOT_SOURCE);
    std::map<std::pair<unsigned,unsigned>,size_t> assigned;
    std::map<unsigned,double> added;
    size_t fresh=0;
    for (auto it=source.lower_bound(prefix);it!=source.end() && it->first.starts_with(prefix);++it) {
        const auto old=EdgeOf(it->first,it->second);
        Slot s{};
        auto& incoming=target.CounterData->entries;
        const auto in=incoming.find(old.key("$In:",from.Fetch_ID()));
        const auto prior=source.find(old.order(target.Fetch_ID()));
        if (prior==source.end() || in==incoming.end() ||
            !SourceSlot(*a,s,from,&target,in->second.frame,old.source) || !(s.flags&YR_SLOT_ALLOW)) return false;
        const auto order=LinkOrder(it->second,prior->second);
        Move selected{};
        for (unsigned i=0;i<count;++i) {
            Slot r{};
            if (!Describe(*a,r,to,YR_SLOT_SOURCE,i,&target) ||
                !(r.flags&YR_SLOT_ALLOW) || _stricmp(r.channel,s.channel)) continue;
            const double maxCost=(r.flags&YR_SLOT_OVERLOAD) ? r.limit : Capacity(to,r);
            const Edge edge{r.index,old.target};
            const auto tuple=std::make_pair(edge.source,edge.target);
            const bool reuse=assigned.contains(tuple) || (to.CounterData &&
                to.CounterData->entries.contains(edge.key("$Out:",target.Fetch_ID())));
            // Reuse only the exact tuple. A different target slot, even
            // on the same channel, spends the receiver's capacity again.
            auto& pending=added[i];
            const double used=Read(to,r.name).value+pending+(reuse ? 0. : r.cost);
            if (!std::isfinite(used) || (maxCost>=0. && used>maxCost+0.0001)) continue;
            if (reuse) {
                if (!selected.order) selected={r,i,edge,order,true};
                continue;
            }
            pending+=r.cost;
            selected={r,i,edge,order,false};
            ++fresh;
            break;
        }
        if (!selected.order) return false;
        const auto key=std::make_pair(selected.edge.source,selected.edge.target);
        const auto [pos,inserted]=assigned.emplace(key,pairs.size());
        if (inserted) pairs.push_back(selected);
        else pairs[pos->second].order=(std::min)(pairs[pos->second].order,order);
    }
    if (pairs.empty()) return false;
    if (fresh && to.CounterData && to.CounterData->entries.size()+9*fresh>=limit) return false;
    // Admission depends on the pre-move Capture.Count. Use the chosen pairs
    // once. Only the displayed load and overload use post-move capacity.
    if (primary && !primary->MoveNode()) return false;
    Disconnect(from,target);
    for (auto& moved:pairs) {
        const auto out=moved.edge.key("$Out:",target.Fetch_ID());
        if (!moved.reuse) AddLink(to,target,moved.slot,moved.position,moved.edge,out,moved.order);
        else {
            // Coalescing keeps the oldest surviving connection, not the
            // time at which this receiver happened to accept the handoff.
            auto& rows=to.CounterData->entries;
            auto& prior=rows.at(out);
            auto& slot=rows.at(moved.edge.order(target.Fetch_ID()));
            if (moved.order<LinkOrder(prior,slot)) {
                prior.frame=uint32_t(moved.order>>32);
                slot.frame=uint32_t(moved.order);
            }
        }
    }
    if (primary) {
        Book(target)["$Controlled"].extra=to.Fetch_ID();
        // Reused edges skip AddLink, but Capture.Count has still changed.
        // Use the controller's existing sparse capacity refresh.
        if (fresh<pairs.size()) NativeOverload(to);
    }
    BusyScope scope;
    Evaluate(target);
    return true;
}
bool ControlMove::MoveWithLinks() const {
    return MoveLinks(*sender.Owner,*receiver.Owner,*sender.ControlNodes[index]->Unit,this);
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
// Use the receiver's existing 15-frame discovery pass. A failed handoff may
// become viable before the next pass. Store only those pairs, in both local
// ledgers, so leaving either endpoint can retire them without a world scan.
static void ForgetOffers(TechnoClass& actor,const char* prefix,const char* reverse) {
    if (!actor.CounterData) return;
    auto& rows=actor.CounterData->entries;
    auto i=rows.lower_bound(prefix);
    if (i==rows.end() || !i->first.starts_with(prefix)) return;
    const auto pair=reverse+std::to_string(actor.Fetch_ID());
    do {
        if (auto* peer=Find(i->second.extra); peer && peer->CounterData) peer->CounterData->entries.erase(pair);
        i=rows.erase(i);
    } while (i!=rows.end() && i->first.starts_with(prefix));
}
void StartDiscovery(TechnoClass& receiver) {
    if (Active(YR_CT_MIND)) ForgetOffers(receiver,"$FrRC:","$ToRC:");
}
void RememberReceiver(TechnoClass& from,TechnoClass& to,int taken) {
    if (!HasConnections(from) || !Eligible(from,to) || to.CaptureManager->TransferDelay) return;
    const auto* send=Units::Traits(from.TClass->Name());
    const auto* a=Service();
    if (!send || (send->flags&YR_CONTROL_RECEIVE) || !a) return;
    const auto n=a->count(from.TClass->Name(),YR_SLOT_SOURCE);
    // Only after discovery, inspect this donor's configured slots up to
    // the first that can use relief. No new per-tick type or world index.
    for (unsigned i=0;i<n;++i) {
        Slot s{};
        if (!Describe(*a,s,from,YR_SLOT_SOURCE,i) || !(s.flags&YR_SLOT_TRANSFER) ||
            !(s.flags&YR_SLOT_OVERLOAD)) continue;
        if (from.CounterData->entries.size()>=limit || (to.CounterData && to.CounterData->entries.size()>=limit)) return;
        Book(from)["$ToRC:"+std::to_string(to.Fetch_ID())]={double(taken),uint32_t(Frame),to.Fetch_ID()};
        Book(to)["$FrRC:"+std::to_string(from.Fetch_ID())]={0.,uint32_t(Frame),from.Fetch_ID()};
        return;
    }
}
static bool Relieve(TechnoClass& u,TechnoClass& victim,bool apply) {
    if (!u.CounterData || !HasConnections(u)) return apply;
    const auto* send=Units::Traits(u.TClass->Name());
    if (!send || (send->flags&YR_CONTROL_RECEIVE)) return apply;
    const auto* manager=u.CaptureManager;
    const auto current=[&](TechnoClass& receiver,int& quota,int& distance) -> const YR_UnitTraitsV1* {
        if (!Eligible(u,receiver) || !receiver.CounterData || receiver.CaptureManager->Owner!=&receiver ||
            receiver.CaptureManager->TransferDelay || u.CaptureManager->Owner!=&u) return nullptr;
        const auto* cfg=Units::Traits(receiver.TClass->Name());
        if (!cfg || !cfg->control_count || cfg->control_range<=0) return nullptr;
        const auto pair=Read(u,("$ToRC:"+std::to_string(receiver.Fetch_ID())).c_str());
        const auto back=Read(receiver,("$FrRC:"+std::to_string(u.Fetch_ID())).c_str());
        if (pair.extra!=receiver.Fetch_ID() || back.extra!=u.Fetch_ID() || pair.frame!=back.frame ||
            uint32_t(Frame)-pair.frame>=15u) return nullptr;
        quota=cfg->control_count<0 ? -1 : cfg->control_count-int(pair.value);
        if (cfg->control_count>0 && quota<=0) return nullptr;
        distance=receiver.Distance(&u);
        return distance<=cfg->control_range ? cfg : nullptr;
    };
    // Only the known candidates for this sender. Their order can change
    // between discoveries as units move. A firing probe stops at the
    // first still-eligible receiver and never mutates either endpoint.
    std::vector<std::pair<int,int>> choices;
    const auto& rows=u.CounterData->entries;
    for (auto i=rows.lower_bound("$ToRC:");i!=rows.end() && i->first.starts_with("$ToRC:");++i) {
        auto* peer=Find(i->second.extra);
        int quota{},distance{};
        if (!peer || !current(*peer,quota,distance)) continue;
        if (!apply) return true;
        choices.emplace_back(distance,i->second.extra);
    }
    if (choices.empty()) return apply;
    std::sort(choices.begin(),choices.end());
    const EffectSubject source(&u),target(&victim);
    // TakeBatch is the normal automatic path. Allow the requested move
    // through its busy guard, but never allow a callback to nest Link.
    struct Scope {
        Scope() { relieving=true; busy=false; }
        ~Scope() { busy=true; relieving=false; }
    } scope;
    for (const auto& choice:choices) {
        auto* peer=Find(choice.second);
        if (!peer) continue;
        int quota{},distance{};
        const auto* cfg=current(*peer,quota,distance);
        if (!cfg) continue;
        const int already=quota<0 ? 0 : cfg->control_count-quota;
        const EffectSubject receiver(peer);
        auto* accepting=peer->CaptureManager;
        const int taken=TakeBatch(*u.CaptureManager,*accepting,quota);
        if (source.after(&u)!=EffectState::Current || u.CaptureManager!=manager ||
            target.after(&victim)!=EffectState::Current) return false;
        if (taken && receiver.after(peer)==EffectState::Current && peer->CaptureManager==accepting) {
            accepting->TransferDelay=cfg->control_cooldown;
            if (!(cfg->flags&YR_CONTROL_ALL)) StartDiscovery(*peer);
            if (!accepting->TransferDelay && (quota<0 || taken<quota)) RememberReceiver(u,*peer,already+taken);
            else {
                u.CounterData->entries.erase("$ToRC:"+std::to_string(choice.second));
                peer->CounterData->entries.erase("$FrRC:"+std::to_string(u.Fetch_ID()));
            }
        }
        if (!HasConnections(u)) break;
    }
    return true;
}
static bool MovePending(TechnoClass& from,TechnoClass& to,TechnoClass& victim) {
    // A native control node owns the original house. Leave that case to
    // Accept_Control. A contributor must never overwrite another primary.
    if (victim.MindControlledBy==&from || !Eligible(from,to)) return false;
    const int sender=from.Fetch_ID(),receiver=to.Fetch_ID();
    if (!MoveLinks(from,to,victim,nullptr)) return false;
    if (Find(sender)==&from) Units::TransferFeedback(from,false);
    if (Find(receiver)==&to) Units::TransferFeedback(to,true);
    return true;
}
int TransferConnections(TechnoClass& from,TechnoClass& to,int count) {
    if (!count || !HasConnections(from) || !Eligible(from,to)) return 0;
    auto* sender=from.CaptureManager;
    auto* receiver=to.CaptureManager;
    const EffectSubject source(&from),destination(&to);
    // The donor's contiguous $Out:<target>: groups include secondary and
    // incomplete contributions, which have no native node. Snapshot the
    // earliest remaining order per group before any callback can edit it.
    struct Peer { uint64_t order; int id; };
    std::vector<Peer> peers;
    const auto& rows=from.CounterData->entries;
    for (auto it=rows.lower_bound("$Out:");it!=rows.end() && it->first.starts_with("$Out:");++it) {
        const int id=it->second.extra;
        const auto record=rows.find(EdgeOf(it->first,it->second).order(id));
        if (record==rows.end()) continue;
        const auto order=LinkOrder(it->second,record->second);
        if (peers.empty() || peers.back().id!=id) peers.push_back({order,id});
        else peers.back().order=(std::min)(peers.back().order,order);
    }
    std::sort(peers.begin(),peers.end(),[](const Peer& a,const Peer& b) {
        return a.order==b.order ? a.id<b.id : a.order<b.order;
    });
    int moved=0,cursor=0;
    for (const auto& peer:peers) {
        auto* v=Find(peer.id);
        if (!v) continue;
        bool accepted;
        if (v->MindControlledBy==&from) {
            // ControlNodes shifts left on removal. Usually the next node
            // is already at the cursor. A delayed capture or earlier move
            // can change the order. Only then locate it in this manager;
            // keeping a parallel index would require rewriting shifted IDs.
            const auto& nodes=sender->ControlNodes;
            auto match=[&](int i){return nodes[i] && nodes[i]->Unit==v;};
            if (cursor>=nodes.Count() || !match(cursor)) {
                cursor=0;
                while (cursor<nodes.Count() && !match(cursor)) ++cursor;
                if (cursor==nodes.Count()) continue;
            }
            accepted=receiver->Accept_Control(*sender,cursor);
            if (!accepted) ++cursor;
        } else accepted=MovePending(from,to,*v);
        if (accepted && ++moved==count) break;
        if (source.after(&from)!=EffectState::Current || destination.after(&to)!=EffectState::Current ||
            from.CaptureManager!=sender || to.CaptureManager!=receiver) break;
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
void Removed(TechnoClass& u,bool withdrawal,const HouseClass* next) {
    if (!u.CounterData || !Active(YR_CT_MIND) || !Service()) return;
    StartDiscovery(u);
    ForgetOffers(u,"$ToRC:","$FrRC:");
    // A boarding Limbo runs before Transporter is assigned. Ownership
    // changes and real removal still retire the links while inside cargo.
    if (withdrawal && YR::Game::PassengerLimbo::Boarding(&u) && Units::KeepControl()) return;
    auto& ledger=u.CounterData->entries;
    // Snapshot just this object's peer IDs; release can mutate both ends.
    std::set<int> outgoing,incoming;
    for (auto it=ledger.lower_bound("$Out:");it!=ledger.end() && it->first.starts_with("$Out:");++it) outgoing.insert(it->second.extra);
    if (!next || !ControlChange::Matches(u,next))
        for (auto it=ledger.lower_bound("$In:");it!=ledger.end() && it->first.starts_with("$In:");++it) incoming.insert(it->second.extra);
    for (int id:incoming) if (auto* src=Find(id)) Disconnect(*src,u);
    if (!incoming.empty()) {
        // A withdrawing target can return with the same ledger. Retire its
        // stage readings once, after the last incoming edge is gone. Native
        // ownership release remains the capture manager's responsibility.
        ledger.erase("$Controlled");
        Evaluate(u,Evaluation::Publish);
    }
    BusyScope scope;
    for (int id:outgoing) if (auto* v=Find(id)) {
        if (v->MindControlledBy==&u && u.CaptureManager && v->CounterData && v->CounterData->entries.contains("$Controlled") &&
            v->IsActive && v->Strength>0 && u.CaptureManager->FreeUnit(v)) continue;
        Disconnect(u,*v);
        if (v->IsActive && v->Strength>0) Evaluate(*v);
    }
}
}
