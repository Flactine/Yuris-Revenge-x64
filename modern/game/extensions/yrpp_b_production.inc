// SPDX-License-Identifier: GPL-3.0-or-later
#include "yrpp_b2_sale.inc"
namespace {
const TechnoTypeClass* Product(int kind,unsigned i) noexcept {
    switch (kind) {
    case YR_TECHNO_INFANTRY: return i<unsigned(InfantryTypes.Count()) ? InfantryTypes[i] : nullptr;
    case YR_TECHNO_AIRCRAFT: return i<unsigned(AircraftTypes.Count()) ? AircraftTypes[i] : nullptr;
    case YR_TECHNO_UNIT: return i<unsigned(UnitTypes.Count()) ? UnitTypes[i] : nullptr;
    case YR_TECHNO_BUILDING: return i<unsigned(BuildingTypes.Count()) ? BuildingTypes[i] : nullptr;
    default: return nullptr;
    }
}
int KindOf(const TechnoTypeClass* t) noexcept {
    switch (t->Fetch_RTTI()) {
    case RTTI_UNITTYPE: return YR_TECHNO_UNIT;
    case RTTI_BUILDINGTYPE: return YR_TECHNO_BUILDING;
    case RTTI_AIRCRAFTTYPE: return YR_TECHNO_AIRCRAFT;
    case RTTI_INFANTRYTYPE: return YR_TECHNO_INFANTRY;
    default: return -1;
    }
}
int32_t __cdecl Prerequisite(YR_BHouseV1 key,int32_t kind,int32_t index,YR_BPrerequisiteV1* out) noexcept {
    if (!out || out->struct_size<sizeof(*out)) return YR_SIM_BAD_ARGUMENT;
    auto* h=House(key);
    if (!h || h->IsDefeated) return YR_SIM_EXPIRED;
    const auto* type=Product(kind,index);
    if (!type) return YR_SIM_BAD_ARGUMENT;
    const bool structure=kind==YR_TECHNO_BUILDING;
    *out={sizeof(*out),h->Control.TechLevel,YR::Common::TriggerCount(*h,*type),
        YR::Common::Active(*h,YR::Common::TypeKey::From(*type)),
        structure ? Counters::VirtualCount(*h,index) : 0,
        structure && h->Has_Building_Prerequisite(index)};
    return 1;
}
int32_t __cdecl FactoryInfo(const YR_BProductionV1* request,const YR_TechnoRefV1* producer,
    uint32_t lane,int32_t ordinal,uint32_t tests,YR_BFactoryV1* out) noexcept {
    if (!request || request->struct_size<sizeof(*request) || !out || out->struct_size<sizeof(*out) ||
        request->action!=YR_B_AI_QUERY || lane>YR_B_AIRFIELD || ordinal< -1 ||
        tests&~(YR_B_TEST_BUILD|YR_B_TEST_SITE) || (!!producer!=(lane!=YR_B_SHARED)))
        return YR_SIM_BAD_ARGUMENT;
    const auto r=*request;
    auto* h=House(r.owner);
    if (!h || h->IsDefeated) return YR_SIM_EXPIRED;
    const auto* t=Product(r.kind,r.index);
    if (!t) return YR_SIM_BAD_ARGUMENT;
    ReadOnlyScope guard;
    YR_BFactoryV1 s{sizeof(s)};
    s.current_type=s.current_kind=s.pending_type=s.pending_kind=-1;
    s.level=t->Level;
    s.cost=t->Cost_Of(h);
    auto* bt=r.kind==YR_TECHNO_BUILDING ? BuildingTypes[r.index] : nullptr;
    if (bt) { s.adjacent=bt->Adjacent; s.power=bt->Power; s.drain=bt->Drain; }
    if (tests&YR_B_TEST_BUILD) s.can_build=h->Can_Build(t,false,false);
    if (tests&YR_B_TEST_SITE) {
        if (!bt || unsigned(r.x)>=MAP_CELL_W || unsigned(r.y)>=MAP_CELL_H ||
            !Map.Is_Valid(Cell(r.x,r.y))) return YR_SIM_BAD_ARGUMENT;
        s.legal=bt->Legal_Placement(Cell(r.x,r.y),h);
    }
    FactoryClass* f=nullptr;
    if (producer) {
        auto* p=FlightTarget(*producer);
        if (!p || p->Fetch_RTTI()!=RTTI_BUILDING || p->House!=h || p->IsInLimbo || p->Strength<=0)
            return YR_SIM_EXPIRED;
        auto* b=static_cast<BuildingClass*>(p);
        s.output=b->Power_Output(); s.usage=b->Power_Drain();
        switch (lane) {
        case YR_B_MAIN: f=b->Factory; break;
        case YR_B_INDEPENDENT: f=b->IndependentFactory; break;
        case YR_B_BARRACKS: f=b->IndependentInfantry; break;
        case YR_B_AIRFIELD: f=b->IndependentAircraft; break;
        }
    } else {
        auto cat=t->Fetch_RTTI();
        if (cat==RTTI_UNITTYPE && !t->Naval && Airport::Native(*t)) cat=RTTI_AIRCRAFTTYPE;
        f=h->Fetch_Factory(cat,t->Naval,bt ? int(bt->BuildCat) : 0);
    }
    if (f && f->Get_House()!=h) return YR_SIM_EXPIRED;
    if (ordinal>=0) {
        const auto* q=f ? f->PendingAt(ordinal) : nullptr;
        if (!q) return YR_SIM_BAD_ARGUMENT;
        s.pending_kind=KindOf(q); s.pending_type=q->Fetch_Heap_ID();
    }
    if (f) {
        s.present=1; s.outstanding=f->Outstanding(); s.pending=f->PendingCount();
        s.progress=f->Completion(); s.suspended=f->Is_Suspended(); s.finished=f->Has_Completed();
        if (auto* a=f->Get_Object(); a && a->TClass) {
            s.current_id=a->Fetch_ID(); s.current_kind=KindOf(a->TClass);
            s.current_type=a->TClass->Fetch_Heap_ID();
        }
    }
    *out=s;
    return 1;
}
int32_t __cdecl Production(uint64_t token,const YR_BProductionV1* request,YR_BProductionStateV1* out) noexcept {
    if (!request || request->struct_size<sizeof(*request) || !out || out->struct_size<sizeof(*out))
        return YR_SIM_BAD_ARGUMENT;
    const auto r=*request;
    const bool prepared=r.action==YR_B_AI_PREPARED;
    const bool edit=r.action!=YR_B_AI_QUERY && r.action!=YR_B_AI_NODE && !prepared;
    if (edit && !SimulationBridge::Authorized(token)) return YR_SIM_DENIED;
    auto* h=House(r.owner);
    if (!h || h->IsDefeated) return YR_SIM_EXPIRED;
    if (edit && (h->Is_Human_Player() || !h->IsStarted)) return YR_SIM_DENIED;
    if (r.action>YR_B_AI_SELL) return YR_SIM_BAD_ARGUMENT;
    YR_BProductionStateV1 state{sizeof(state),h->Available_Money(),h->Power,h->Drain,
        int(h->AI_Difficulty()),h->Base.Nodes.Count()};
    if (r.action==YR_B_AI_SELL) {
        if (r.struct_size<sizeof(YR_BSaleV1) || r.kind!=YR_TECHNO_BUILDING ||
            unsigned(r.index)>=unsigned(BuildingTypes.Count())) return YR_SIM_BAD_ARGUMENT;
        if (Session.Type!=GAME_SKIRMISH || h->Is_Player_Control() ||
            !h->Class || h->Class->IsMultiplayPassive) return YR_SIM_DENIED;
        const auto ref=reinterpret_cast<const YR_BSaleV1*>(request)->subject;
        if (ref.kind!=YR_TECHNO_BUILDING || !ref.registration) return YR_SIM_BAD_ARGUMENT;
        auto* target=FlightTarget(ref);
        if (!target || target->Fetch_RTTI()!=RTTI_BUILDING) return YR_SIM_EXPIRED;
        auto* site=static_cast<BuildingClass*>(target);
        if (!site->Class || !site->ActuallyPlacedOnMap) return YR_SIM_REJECTED;
        Cell at=site->PositionCell;
        if (site->Class->CustomFoundation) {
            if (!site->Class->OccupyList) return YR_SIM_REJECTED;
            at+=*site->Class->OccupyList;
        }
        if (!Map.Is_Valid(at) || Map[at].Cell_Building()!=site) return YR_SIM_EXPIRED;
        ReadOnlyScope guard;
        state.result=Sale14::Submit(*site,*h,r.expected_id,r.index);
        *out=state;
        return state.result;
    }
    if (prepared || r.action==YR_B_AI_NODE || r.action==YR_B_AI_ATTEMPTS) {
        if (unsigned(r.index)>=unsigned(state.nodes)) return YR_SIM_BAD_ARGUMENT;
        auto& node=h->Base.Nodes[r.index];
        state.x=node.CellID.X;
        state.y=node.CellID.Y;
        state.attempts=node.Attempts;
        state.placed=node.Placed;
        state.current_id=int(node.Type);
        // A single caller-selected ordinal. No cursor, reservation or node
        // pointer survives the query. AI_START still performs normal admission.
        if (prepared && h->IsStarted && !h->Is_Human_Player() && !h->Is_Player_Control() &&
            Session.Type==GAME_SKIRMISH && unsigned(state.current_id)<unsigned(BuildingTypes.Count())) {
            const auto* t=BuildingTypes[state.current_id];
            const bool delayed=node.DeferredUntil && int(unsigned(Frame)-unsigned(node.DeferredUntil))<0 &&
                node.Roster==h->Buildings.Count();
            if (t && !delayed && t->BuildCat==5 && !t->Naval && !*t->PowersUpBuilding &&
                (!t->IsWall || t->ToOverlay) && node.CellID!=CELL_NONE &&
                Map.In_Radar(node.CellID) && Map.Is_Valid(node.CellID) &&
                (!t->CustomFoundation || (t->OccupyList && Map.Is_Valid(node.CellID+*t->OccupyList))) &&
                !Core::ReservedNode(*h,state.current_id,node.CellID) && !h->Base.Is_Built(r.index))
                state.result=1;
        }
        if (edit) {
            if (node.Placed || state.current_id!=r.kind || state.x!=r.x || state.y!=r.y ||
                state.attempts!=r.expected_id || unsigned(r.attempts)>unsigned(state.attempts))
                return YR_SIM_REJECTED;
            node.Attempts=r.attempts;
            state.attempts=node.Attempts;
        }
        *out=state;
        return 1;
    }
    const auto* type=Product(r.kind,r.index);
    if (!type) return YR_SIM_BAD_ARGUMENT;
    const auto category=type->Fetch_RTTI();
    const bool sea=type->Naval;
    const auto lane=category==RTTI_UNITTYPE && !sea && Airport::Native(*type) ? RTTI_AIRCRAFTTYPE : category;
    state.naval=sea;
    state.build_category=category==RTTI_BUILDINGTYPE ? int(BuildingTypes[r.index]->BuildCat) : 0;
    state.price=type->Cost;
    auto* factory=h->Fetch_Factory(lane,sea,state.build_category);
    if (factory && factory->Get_House()!=h) return YR_SIM_EXPIRED;
    auto* active=factory ? factory->Get_Object() : nullptr;
    if (factory) {
        state.current_id=active ? active->Fetch_ID() : 0;
        state.progress=factory->Completion();
        state.suspended=factory->Is_Suspended();
        state.finished=factory->Has_Completed();
    }
    *out=state;
    if (!edit) return 1;
    if (state.current_id!=r.expected_id) return YR_SIM_EXPIRED;
    if (r.action!=YR_B_AI_START && (!active || active->TClass!=type)) return YR_SIM_REJECTED;
    ReadOnlyScope guard;
    switch (r.action) {
    case YR_B_AI_START:
        if (active || h->Can_Build(type,false,false)<=0) return YR_SIM_REJECTED;
        out->result=h->Begin_Production(category,r.index,sea,false);
        break;
    case YR_B_AI_RESUME:
        if (!state.suspended) return YR_SIM_REJECTED;
        out->result=h->Begin_Production(category,r.index,sea,true);
        break;
    case YR_B_AI_PAUSE:
        if (state.suspended || state.finished) return YR_SIM_REJECTED;
        out->result=h->Suspend_Production(category,r.index,sea);
        break;
    case YR_B_AI_CANCEL:
        out->result=h->Abandon_Production(category,r.index,sea,false);
        break;
    case YR_B_AI_PLACE:
        if (!state.finished || unsigned(r.x)>=MAP_CELL_W || unsigned(r.y)>=MAP_CELL_H ||
            !Map.Is_Valid(Cell(r.x,r.y))) return YR_SIM_REJECTED;
        out->result=h->Place_Object(category,r.index,sea,Cell(r.x,r.y));
        return out->result ? 1 : YR_SIM_REJECTED;
    default: return YR_SIM_BAD_ARGUMENT;
    }
    return out->result==PROD_OK ? 1 : YR_SIM_REJECTED;
}
}

namespace {
YR_BLineV1 SampleLine(FactoryClass* f,int reason) noexcept {
    YR_BLineV1 s{sizeof(s),Factories.Count()};
    if (!f) return s;
    s.id=f->Fetch_ID(); s.owner=HouseKey(f->Get_House()); s.reason=reason;
    s.pending=f->PendingCount(); s.progress=f->Completion();
    s.suspended=f->Is_Suspended(); s.finished=f->Has_Completed();
    s.outstanding=f->Outstanding();
    s.kind=s.index=-1;
    if (auto* t=f->Get_Object(); t && t->TClass) {
        s.product=t->Fetch_ID(); s.kind=KindOf(t->TClass); s.index=t->TClass->Fetch_Heap_ID();
    }
    return s;
}
int32_t __cdecl Line(uint64_t generation,int32_t ordinal,YR_BLineV1* out) noexcept {
    if (!out || out->struct_size<sizeof(*out) || !YR::Common::OnSimulationThread() ||
        !YR::Common::Scenario().Accepts(generation) || ordinal< -1 || ordinal>=Factories.Count()) return 0;
    auto* f=ordinal>=0 ? Factories[ordinal] : nullptr;
    if (!f && ordinal>=0) return 0;
    *out=SampleLine(f,0);
    return 1;
}
}
Promotion::Promotion(FactoryClass* f,HouseClass* h,const TechnoTypeClass* t) noexcept
    :previous(promoting),factory(f),owner(h),type(t) { promoting=this; }
Promotion::~Promotion() { promoting=previous; }
bool LineCheck(FactoryClass& f,HouseClass& h,const TechnoTypeClass& t,bool resume) noexcept {
    if (!Enabled(YR_B_LINE_CHECK) || h.Is_Human_Player()) return true;
    auto e=Native(YR_B_LINE_CHECK,1,&h);
    e.instance=f.Fetch_ID(); e.kind=KindOf(&t); e.type_index=t.Fetch_Heap_ID();
    e.data.line=SampleLine(&f,resume);
    if (Reduce(e,0,1)) return true;
    if (promoting && promoting->factory==&f && promoting->type==&t) promoting->deferred=true;
    return false;
}
void LineChange(FactoryClass& f,int reason) noexcept {
    AIField::FactoryChanged(f,reason);
    if (!Enabled(YR_B_LINE_CHANGE)) return;
    auto e=Native(YR_B_LINE_CHANGE,0);
    e.instance=f.Fetch_ID();
    if (reason==YR_B_FACTORY_GONE || reason==YR_B_DETACHED) {
        // Detachment can run during object destruction. Never resolve any
        // product or owner in that case; invalidate by factory ID alone.
        e.data.line={sizeof(YR_BLineV1),Factories.Count(),e.instance,reason};
    } else {
        e.data.line=SampleLine(&f,reason);
        e.owner=e.data.line.owner;
    }
    Reduce(e);
}

namespace {
struct PlantSite { const HouseClass* owner; Coord center; int footprint; };
int32_t __cdecl CountAt(void* context,int32_t source,int32_t radius) noexcept {
    if (!context || unsigned(source)>=unsigned(BuildingTypes.Count())) return 0;
    const auto& site=*static_cast<const PlantSite*>(context);
    return BuildingIndex::CountGridAt(site.owner,site.center,source,radius,site.footprint);
}
int32_t __cdecl Grid(YR_BHouseV1 key,int plant,YR_BPointV1 point,double* scale,int64_t* bonus) noexcept {
    auto* h=House(key);
    if (!h || h->IsDefeated || !scale || !bonus || unsigned(plant)>=unsigned(BuildingTypes.Count()) ||
        !BuildingTypes[plant] || !WorldPoint(point)) return 0;
    ReadOnlyScope guard;
    const auto* type=BuildingTypes[plant];
    // Match ObjectClass::Distance(AbstractClass*) for a building target.
    PlantSite site{h,Coord(point.x,point.y,point.z),(type->Width()+type->Height())*(CELL_LEPTON/4)};
    const auto* api=RulesActive() ? Lookup<YR_PowerEnhancerV1>(YR_POWER_ENHANCER_SERVICE,1) : nullptr;
    double multiplier=1.;
    int64_t extra=0;
    if (!api || !api->adjust || !api->source || !api->configure || !api->reset ||
        !api->adjust(plant,&site,CountAt,&multiplier,&extra) || !std::isfinite(multiplier)) {
        multiplier=1.;
        extra=0;
    }
    *scale=multiplier; *bonus=extra;
    return 1;
}
}
int ParallelLine(const BuildingClass& producer,const TechnoTypeClass& product,bool busy) noexcept {
    if (!Enabled(YR_B_PARALLEL_LINE) || !producer.Class || !producer.House ||
        producer.House->Is_Human_Player() || producer.House->IsDefeated || !producer.House->IsStarted ||
        producer.Factory || producer.IsInLimbo || !producer.IsActive || producer.Strength<=0 ||
        producer.DestructionSettled) return 0;
    const auto lane=producer.Class->ToBuild;
    const int category=lane==RTTI_UNITTYPE ? YR_TECHNO_UNIT :
        lane==RTTI_AIRCRAFTTYPE ? YR_TECHNO_AIRCRAFT :
        lane==RTTI_BUILDINGTYPE ? YR_TECHNO_BUILDING :
        lane==RTTI_INFANTRYTYPE ? YR_TECHNO_INFANTRY : -1;
    const int kind=KindOf(&product);
    const int index=product.Fetch_Heap_ID();
    if (category<0 || Product(kind,index)!=&product) return 0;
    auto e=Native(YR_B_PARALLEL_LINE,0,producer.House,&producer);
    if (!e.actor.registration) return 0;
    e.type_index=producer.Class->Fetch_Heap_ID();
    e.kind=category;
    e.data.plan.node=kind==YR_TECHNO_BUILDING ? int(static_cast<const BuildingTypeClass&>(product).BuildCat) : -1;
    e.data.plan.reserved=producer.Class->Naval;
    e.data.plan.kind=kind;
    e.data.plan.candidate=index;
    e.data.plan.quantity=busy;
    e.data.plan.mode=int(Session.Type);
    e.data.plan.difficulty=int(producer.House->AI_Difficulty());
    const int response=Reduce(e,0,2);
    return busy ? (response==1 ? -1 : 0) : int(response!=0);
}
Offer::Offer(BuildingClass& producer,const TechnoTypeClass*& ordinary) noexcept {
    if (!Enabled(YR_B_OFFER) || !producer.Class || !producer.House || producer.Factory ||
        producer.House->Is_Human_Player() || producer.House->IsDefeated || !producer.House->IsStarted ||
        producer.IsInLimbo || !producer.IsActive || producer.Strength<=0) return;
    auto* h=producer.House;
    const auto lane=producer.Class->ToBuild;
    if (lane!=RTTI_UNITTYPE && lane!=RTTI_AIRCRAFTTYPE && lane!=RTTI_INFANTRYTYPE) return;
    event=Native(YR_B_OFFER,-1,h,&producer);
    if (!event.actor.registration) return;
    event.kind=lane==RTTI_UNITTYPE ? YR_TECHNO_UNIT : lane==RTTI_INFANTRYTYPE ? YR_TECHNO_INFANTRY : YR_TECHNO_AIRCRAFT;
    event.type_index=producer.Class->Fetch_Heap_ID();
    event.data.plan={-1,0,h->Available_Money(),int(producer.Class->Naval),
        ordinary ? KindOf(ordinary) : -1,ordinary ? ordinary->Fetch_Heap_ID() : -1};
    event.data.plan.mode=int(Session.Type);
    event.data.plan.difficulty=int(h->AI_Difficulty());
    event.data.plan.power=h->Power; event.data.plan.drain=h->Drain;
    const auto reply=Decide(event);
    if (reply.value<0) return;
    pending=true;
    event.kind=reply.value;
    event.type_index=reply.dx;
    const auto* replacement=Product(reply.value,reply.dx);
    if (!replacement) return;
    const auto category=replacement->Fetch_RTTI();
    const bool jet=category==RTTI_UNITTYPE && !replacement->Naval && Airport::Native(*replacement);
    if ((jet ? RTTI_AIRCRAFTTYPE : category)!=lane ||
        (category==RTTI_UNITTYPE && replacement->Naval!=producer.Class->Naval) ||
        !Airport::Allows(*producer.Class,*replacement) || h->Can_Build(replacement,false,false)<=0) return;
    selected=replacement;
    changed=ordinary!=replacement;
    ordinary=replacement;
}
void Offer::Finish(FactoryClass* f) noexcept {
    if (!pending) return;
    pending=false;
    if (!Enabled(YR_B_OFFER_RESULT)) return;
    const auto* t=f && selected && f->Get_House()==House(event.owner) ? f->Get_Object() : nullptr;
    const bool accepted=t && t->TClass==selected && !f->Is_Suspended();
    event.instance=accepted ? t->Fetch_ID() : -1;
    event.stage=YR_B_OFFER_RESULT;
    event.original=event.current=accepted ? 1 : YR_SIM_REJECTED;
    Reduce(event);
}
Offer::~Offer() { if (pending) Finish(nullptr); }
bool AllowSite(const HouseClass& h,const BuildingTypeClass& type,const Cell& site) noexcept {
    if (!AIField::AllowedSite(h,type,site)) return false;
    if (!Enabled(YR_B_SITE_CHECK) || h.Is_Human_Player() || h.Is_Player_Control() ||
        !h.IsStarted || h.IsDefeated || Session.Type==GAME_NORMAL) return true;
    auto e=Native(YR_B_SITE_CHECK,1,&h);
    e.type_index=type.Fetch_Heap_ID();
    e.position={site.X,site.Y,0};
    e.data.plan={-1,0,0,int(type.Naval),YR_TECHNO_BUILDING,e.type_index,
        type.Width(),type.Height(false),int(Session.Type),Session.NumPlayers,int(h.AI_Difficulty()),h.Power,h.Drain};
    return Reduce(e,0,1)==1;
}
bool ProposeSite(HouseClass& h,const BuildingTypeClass& type,Cell& out) noexcept {
    const bool ordinary=type.BuildCat!=5;
    const auto stage=ordinary ? YR_B_LAND_SITE : YR_B_SITE;
    if (!Enabled(stage) || h.Is_Human_Player() || h.IsDefeated || !h.IsStarted ||
        type.Naval || type.PowersUpBuilding[0]) return false;
    if (ordinary && (Session.Type!=GAME_SKIRMISH || h.Is_Player_Control() || type.IsWall ||
        type.IsGate || type.IsFirestormWall || type.ToOverlay || type.ToTile)) return false;
    auto e=Native(stage,0,&h);
    e.type_index=type.Fetch_Heap_ID();
    e.data.plan={-1,0,h.Available_Money(),0,YR_TECHNO_BUILDING,e.type_index,
        type.Width(),type.Height(false),int(Session.Type),Session.NumPlayers,int(h.AI_Difficulty()),h.Power,h.Drain};
    const auto r=Decide(e);
    if (r.value!=1 || unsigned(r.dx)>=MAP_CELL_W || unsigned(r.dy)>=MAP_CELL_H) return false;
    const Cell cell(r.dx,r.dy);
    if (cell==CELL_NONE || !Map.In_Radar(cell) || !type.Legal_Placement(cell,&h) ||
        !h.FUN_0050B760(&type,cell)) return false;
    out=cell;
    return true;
}

UpgradeNode::UpgradeNode(HouseClass* h,const BaseNodeClass* node,const BuildingTypeClass* t,bool upgrade) noexcept {
    if (!upgrade || !node || !t || !h || !Enabled(YR_B_UPGRADE_NODE) ||
        h->Is_Human_Player() || h->IsDefeated || !h->Base.Nodes.Count()) return;
    // The native caller supplies the exact node from Next_Buildable. Reject
    // unrelated pointers before reading it. No lookup by equality or scan.
    const auto offset=reinterpret_cast<uintptr_t>(node)-reinterpret_cast<uintptr_t>(&h->Base.Nodes[0]);
    if (offset%sizeof(*node) || offset/sizeof(*node)>=size_t(h->Base.Nodes.Count()) ||
        node->Type!=t->HeapID || node->Placed) return;
    owner=HouseKey(h);
    type=int(node->Type); x=node->CellID.X; y=node->CellID.Y; attempts=node->Attempts;
    index=int(offset/sizeof(*node));
}
void UpgradeNode::Placed() noexcept {
    if (index<0 || !Enabled(YR_B_UPGRADE_NODE)) return;
    auto* h=House(owner);
    const int i=index;
    index=-1;
    if (!h || h->IsDefeated || h->Is_Human_Player() || i>=h->Base.Nodes.Count()) return;
    auto& node=h->Base.Nodes[i];
    if (node.Placed || node.Type!=type || node.CellID!=Cell(x,y) || node.Attempts!=attempts) return;
    auto e=Native(YR_B_UPGRADE_NODE,0,h);
    e.type_index=type;
    e.position={x,y,0};
    e.data.plan={i,attempts,h->Available_Money(),0,YR_TECHNO_BUILDING,type};
    if (Reduce(e,0,1)) { node.Placed=true; node.Attempts=0; }
}

void SuperDependency(HouseClass& owner,const TechnoTypeClass& type,int delta) noexcept {
    if (!Enabled(YR_B_SUPER_DEPENDENCY) || owner.IsRecalcNeeded || owner.IsDefeated ||
        (delta!=1 && delta!=-1) || YR::Common::Scenario().phase!=YR::Common::Phase::Running) return;
    auto e=Native(YR_B_SUPER_DEPENDENCY,0,&owner);
    if (House(e.owner)!=&owner) return;
    e.kind=KindOf(&type);
    e.type_index=type.Fetch_Heap_ID();
    if (Product(e.kind,e.type_index)!=&type) return;
    e.data.dependency.delta=delta;
    if (Reduce(e,0,1)) owner.IsRecalcNeeded=true;
}
bool SuperSchedule(HouseClass& owner,bool expert) noexcept {
    const bool subscribed=Enabled(YR_B_SUPER_CYCLE);
    if (!expert && !subscribed) return false;
    if (!owner.Class || owner.IsDefeated || owner.Class->IsMultiplayPassive ||
        owner.Is_Human_Player() || !Rule || ReadOnlyScope::Active()) return false;
    const bool campaign=Session.Type==GAME_NORMAL;
    const bool allowed=!campaign || owner.IQ>=Rule->IQSuperWeapons;
    if (!subscribed) return expert && allowed;
    const auto slot=unsigned(owner.HeapID);
    const auto* lobby=YR::Spawn::Current();
    if (slot>=32 || (lobby && lobby->Observer(slot)) || !_stricmp(owner.Class->Name(),"Neutral") ||
        YR::Common::Scenario().phase!=YR::Common::Phase::Running) return false;
    auto e=Native(YR_B_SUPER_CYCLE,expert,&owner);
    if (House(e.owner)!=&owner) return false;
    // Only a duplicate-dispatch guard. Generation changes on restore;
    // custom cadence belongs to the module, not the engine save layout.
    struct Tick { uint64_t generation; int id,frame; };
    static thread_local Tick seen[32]{};
    auto& last=seen[slot];
    if (last.generation==e.owner.generation && last.id==e.owner.id && last.frame==e.tick) return false;
    last={e.owner.generation,e.owner.id,e.tick};
    e.data.super_cycle={owner.IQ,Rule->IQSuperWeapons,int(campaign)};
    const bool requested=Reduce(e,0,1)!=0;
    return allowed && requested;
}
