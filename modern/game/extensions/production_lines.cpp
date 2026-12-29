// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "../debug_log.h"
#include "geometry.h"
#include "production_lines.h"
#include "water_art.h"
#include "yrpp_b2_followup_access.h"
#include "b2_p5_access.h"
#include "yard_ui.h"
#include "game/sidebar_scale.h"
#include <memory>
#include "build_range.h"
#include "airport.h"
#include "airport_exit.h"
#include "cinema.h"
#include "tactical.h"
#include "_rect.h"
#include "_surface.h"
#include "dsurface.h"
#include "draw.h"
#include "dialog.h"
#include <cstdio>
#include <cwchar>
#include "line_job.h"
#include "core_delivery.h"
#include "core_policy.h"
#include "persistence/line_snapshot.h"
#include "production_dispatch.h"
#include "production_callbacks.h"
#include "site.h"
#include "rules_session.h"
#include "service_lookup.h"
#include "globals.h"
#include "rules.h"
#include "_rules.h"
#include "_map.h"
#include "mouse.h"
#include "house.h"
#include "building.h"
#include "foot.h"
#include "builtype.h"
#include "factory.h"
#include "vox.h"
#include "unittype.h"
#include "airctype.h"
#include "infatype.h"
#include "game/ares_factories.h"
#include <array>
#include "game/building_index.h"
#include <algorithm>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace GameExtensions::Lines {
namespace {
using Product = const TechnoTypeClass*;
// BuildingType is a product category, never a fourth parallel lane.
constexpr std::array kinds={RTTI_UNITTYPE,RTTI_INFANTRYTYPE,RTTI_AIRCRAFTTYPE,RTTI_BUILDINGTYPE};
constexpr int laneCount=3;
bool structure(Product p) { return p->Fetch_RTTI()==RTTI_BUILDINGTYPE; }
int buildTab(Product p) { return structure(p) ? static_cast<const BuildingTypeClass*>(p)->BuildCat : 0; }
int category(Product p) {
    return structure(p) ? 3 : p->Fetch_RTTI()==RTTI_INFANTRYTYPE ? 1 : p->Fetch_RTTI()==RTTI_AIRCRAFTTYPE ? 2 : 0;
}
struct Catalog {
    bool mobile{};
    int size() const { return mobile || !mask ? 1 : laneCount; }
    uint32_t mask{};
    std::array<int,3> order{0,-1,-1};
    int lane(Product p) const { return mask && !structure(p) ? category(p) : 0; }
    std::map<Product,YR_LineV1> offers;
    int manager{-1};
    uint32_t flags{};
};
struct Site {
    TechnoClass* producer{};
    HouseClass* owner{};
    Catalog* catalog{};
    int lane{};
    bool global{};
    bool activeCore{};
    int waitingCores{};
    int buildingId{-1};
    YR::Display::CategoryProgress::Slot gauge;
    FactoryClass* factory() const { return LineJob::Slot(*producer,lane); }
    std::vector<Product> waiting;
    Product active() const {
        const auto* f=factory();
        return f && f->Get_Object() ? f->Get_Object()->Techno_Type_Class() : nullptr;
    }
};
struct Player {
    std::unique_ptr<YR::Display::CategoryProgress> progress;
    std::vector<Card> cards;
    std::map<int,Site*> placement;
    std::map<Product,std::vector<Site*>> offers;
    std::set<int> managers;
    std::set<Site*> deferred;
    bool dirty{};
    int retry{};
    int cores{}; // accepted manager, assigned FIFO and active fabrication
};
std::map<const TechnoTypeClass*,Catalog> types;
using Lanes=std::array<Site,laneCount>;
std::map<TechnoClass*,Lanes,std::less<>> sites;
Site& forProduct(Lanes& lanes,Product p) { return lanes[lanes[0].catalog->lane(p)]; }
struct NameLess {
    using is_transparent=void;
    bool operator()(const char* a,const char* b) const { return _stricmp(a,b)<0; }
};
// Borrowed type IDs, invalidated at the same scenario boundary as types.
std::map<const char*,Product,NameLess> definitions;
std::map<const char*,const BuildingTypeClass*,NameLess> factories;
bool mobileConfigured{};
std::array<std::vector<Product>,kinds.size()> groups;
std::vector<Product> padTypes;
std::set<Product> privateTypes;
std::map<HouseClass*,Player> players;
std::map<const char*,Product,NameLess> names;
struct GroupSelection {
    HouseClass* owner{};
    int count{}, serial{}, frame{};
    bool dirty{true};
    std::vector<Lanes*> members;
    std::map<Product,int> totals;
    Product product{};
    std::wstring details;
    void invalidate() { dirty=true; product=nullptr; }
} selection;
bool transferring{};
bool sharedInput{};
Product reserved{};
const YR_DispatchV1* api() { return Lookup<YR_DispatchV1>(YR_DISPATCH_SERVICE,1); }
// Only touch the compact HUD list when a lane changes, never during HUD polling.
auto cardSlot(std::vector<Card>& cards,const Site& s) {
    return std::lower_bound(cards.begin(),cards.end(),std::pair{s.producer->Fetch_ID(),s.lane},
        [](const Card& a,auto key){ return std::pair{a.producer->Fetch_ID(),a.lane}<key; });
}
void forgetPlacement(Site& s) {
    if (s.buildingId<0) return;
    // Cancel/capture can retire the object while its foundation is on the cursor.
    if (s.owner==PlayerPtr && Map.PendingObjectPtr && Map.PendingObjectPtr->Fetch_ID()==s.buildingId) {
        Map.Set_Cursor_Shape(nullptr);
        Map.PendingObjectPtr=nullptr;
        Map.PendingObject=nullptr;
        Map.PendingHouse=HOUSE_NONE;
    }
    players.at(s.owner).placement.erase(s.buildingId);
    s.buildingId=-1;
}
bool trackPlacement(Site& s) {
    auto* obj=s.factory()->Get_Object();
    if (!obj || obj->Fetch_RTTI()!=RTTI_BUILDING || obj->Fetch_ID()<0) return false;
    const auto [it,inserted]=players.at(s.owner).placement.emplace(obj->Fetch_ID(),&s);
    if (!inserted && it->second!=&s) return false;
    s.buildingId=obj->Fetch_ID();
    return true;
}
void hideCard(Site& s) {
    if (s.gauge.page>=0) players.at(s.owner).progress->Set(s.gauge);
    if (!(s.catalog->flags&YR_LINE_SHOW)) return;
    auto& cards=players.at(s.owner).cards;
    auto it=cardSlot(cards,s);
    if (it!=cards.end() && it->producer==s.producer && it->lane==s.lane) cards.erase(it);
}
void showCard(Site& s) {
    if (s.producer->IsInLimbo) return;
    const auto* p=s.active();
    if (!p || privateTypes.contains(p)) return;
    const auto& layout=Yard::Layout();
    if (layout.six && layout.progress) {
        auto& progress=players.at(s.owner).progress;
        if (!progress) progress=std::make_unique<YR::Display::CategoryProgress>();
        const int page=structure(p) ? int(buildTab(p)==5) : p->Fetch_RTTI()==RTTI_INFANTRYTYPE ? 2 :
            YR::Display::VehiclePages::Classify(p->Fetch_RTTI()==RTTI_AIRCRAFTTYPE,p->ConsideredAircraft,p->Naval);
        progress->Set(s.gauge,page,s.factory()->Completion());
    }
    if (!(s.catalog->flags&YR_LINE_SHOW)) return;
    auto& cards=players.at(s.owner).cards;
    auto it=cardSlot(cards,s);
    Card item{s.producer,s.factory(),p,s.lane};
    if (it!=cards.end() && it->producer==s.producer && it->lane==s.lane) *it=item;
    else cards.insert(it,item);
}
void redraw(HouseClass& house) {
    selection.invalidate();
    house.Production_Status_Changed();
    if (&house==PlayerPtr) {
        Map.RepaintSidebar(0);
        Map.RepaintSidebar(1);
        Map.RepaintSidebar(SidebarClass::GetObjectTabIdx(RTTI_UNITTYPE,0,false));
        Map.RepaintSidebar(SidebarClass::GetObjectTabIdx(RTTI_INFANTRYTYPE,0,false));
    }
}
bool usable(Site& s,Product p,bool existing=false) {
    auto& b=*s.producer;
    if (!b.IsActive || b.IsInLimbo || b.Strength<=0 || b.House!=s.owner || b.Transporter || b.IsInTransport ||
        (b.Fetch_RTTI()==RTTI_BUILDING && GameExtensions::Site::Order(static_cast<const BuildingClass&>(b))) ||
        b.Get_Mission()==MISSION_DECONSTRUCTION || b.MissionQueue==MISSION_DECONSTRUCTION) return false;
    const auto it=s.catalog->offers.find(p);
    if (it==s.catalog->offers.end()) return false;
    const auto flags=it->second.flags;
    return s.owner->Check_Build_Options(p,false,existing,false,flags&YR_LINE_IGNORE_PREREQ,flags&YR_LINE_IGNORE_HOUSES)>0;
}
bool ordinary(HouseClass& h,Product p) {
    // Avoid entering the host's legacy builder search without a matching factory.
    return BuildingIndex::NextFactory(&h,Airport::Kind(*p),p->Naval,0) &&
        h.Can_Build(p,false,false)>0 && p->Who_Can_Build_Me(true,false,true,&h);
}
bool limited(HouseClass& h,Product p) {
    return p && structure(p) && Core::Limited(h,*p);
}
void releaseCore(Site& s) {
    if (!s.activeCore) return;
    --players.at(s.owner).cores;
    s.activeCore=false;
}
bool start(Site& s,Product p,bool global) {
    auto& b=*s.producer;
    if (s.factory() || !LineJob::Powered(b) || b.Get_Mission()==MISSION_CONSTRUCTION || !usable(s,p)) return false;
    const auto& line=s.catalog->offers.at(p);
    if (!LineJob::Start(b,*p,line.speed,(line.flags&YR_LINE_BONUS)!=0,s.lane)) return false;
    if (structure(p) && !trackPlacement(s)) {
        LineJob::Cancel(b,true,s.lane);
        return false;
    }
    s.activeCore=structure(p) && Core::BindLine(*s.factory());
    if (structure(p) && Core::Fabricating(*s.factory()))
        Core::Producer(*s.factory(),static_cast<BuildingClass&>(b));
    if (s.activeCore) ++players.at(s.owner).cores;
    s.global=global;
    showCard(s);
    return true;
}
void advance(Site& s) {
    if (s.waiting.empty()) return;
    if (start(s,s.waiting.front(),false)) {
        if (s.activeCore) {
            --players.at(s.owner).cores;
            --s.waitingCores;
        }
        s.waiting.erase(s.waiting.begin());
    } else {
        auto& player=players.at(s.owner);
        player.deferred.insert(&s);
        const int delay=B2::Choose(YR_B2_LINE_RETRY,s.owner->HeapID,s.catalog->manager,1,0,15,1,3600);
        if (!player.retry || delay<player.retry) player.retry=delay;
    }
}
struct Route {
    Site* selected{};
    int manager{-1};
};
Route route(HouseClass& h,Product p) {
    auto* selected=Selected(h);
    if (selected) {
        auto& s=forProduct(sites.at(selected),p);
        if (s.catalog->offers.contains(p)) return {&s,s.catalog->manager};
        return {};
    }
    auto& player=players.at(&h);
    const auto* d=api();
    int m=-1;
    const auto found=player.offers.find(p);
    if (found!=player.offers.end()) {
        for (auto* s:found->second) {
            if (s->global && s->active()==p) return {nullptr,s->catalog->manager};
            const int id=s->catalog->manager;
            if ((m<0 || id<m) && usable(*s,p)) m=id;
        }
    }
    for (int id:player.managers)
        if (d->count(d->state,h.HeapID,id,p->Name())) return {nullptr,id};
    if (m>=0 && !d->native(d->state,m) && ordinary(h,p)) return {};
    return {nullptr,m};
}
bool relevant(HouseClass& h,Product p) {
    if (transferring || players.empty() || !RulesActive() || !players.contains(&h) || !h.Is_Human_Player()) return false;
    const auto it=names.find(p->Name());
    return it!=names.end() && it->second==p && api();
}
int pending(Site& s,Product p) {
    return int(std::count(s.waiting.begin(),s.waiting.end(),p));
}
struct Offer {
    HouseClass& owner;
    Product product{};
    std::vector<Site*> slots;
    bool queued{};
    bool sharedAvailable{},committed{};
    static int32_t __cdecl accept(void* raw,int32_t slot,const char*) {
        auto& o=*static_cast<Offer*>(raw);
        if (o.committed || slot<0 || size_t(slot)>o.slots.size() ||
            (size_t(slot)==o.slots.size() && !o.sharedAvailable)) return 0;
        // A queued handoff moves the existing reservation. A synchronous
        // submit with queuing disabled has no manager reservation yet.
        const bool transfer=o.queued && limited(o.owner,o.product);
        if (transfer) --players.at(&o.owner).cores;
        reserved=o.product;
        bool accepted;
        if (size_t(slot)<o.slots.size()) accepted=start(*o.slots[slot],o.product,true);
        else {
            transferring=true;
            accepted=o.owner.Begin_Production(o.product->Fetch_RTTI(),o.product->Fetch_Heap_ID(),o.product->Naval,false)==PROD_OK;
            transferring=false;
        }
        reserved=nullptr;
        if (transfer && !accepted) ++players.at(&o.owner).cores;
        o.committed=accepted;
        return accepted;
    }
    bool collect(Player& player,int manager,Product p) {
        committed=false;
        product=p;
        slots.clear();
        auto it=player.offers.find(p);
        if (it!=player.offers.end()) for (auto* s:it->second) {
            if (s->catalog->manager==manager && s->waiting.empty() && !s->factory() && usable(*s,p))
                slots.push_back(s);
        }
        const auto* d=api();
        sharedAvailable=d->native(d->state,manager) && !owner.Fetch_Factory(Airport::Kind(*p),p->Naval,buildTab(p)) && ordinary(owner,p);
        return sharedAvailable;
    }
};
void pump(HouseClass& h,Player& state) {
    selection.invalidate();
    const auto* d=api();
    state.dirty=false;
    state.retry=0;
    // A designated job keeps priority when the previous product has left
    // but prerequisites are temporarily absent.
    auto deferred=std::move(state.deferred);
    state.deferred.clear();
    for (auto* s:deferred) advance(*s);
    Offer offer{h};
    offer.queued=true;
    const auto* queue=OverrideAllowed(false)
        ? Policies::Tail<YR_DispatchQueueV1>(YR_DISPATCH_SERVICE) : nullptr;
    for (int m:state.managers) {
        std::set<Product> blocked;
        // Products are borrowed from the type registry, never a transient
        // item() result. Re-read the chosen order before committing it.
        const int preferred=Pipeline::Priority(Pipeline::Get(),[&](int index,YR_PlanItemV1& item){
            const auto* key=d->item(d->state,h.HeapID,m,index);
            if (!key) return false;
            auto entry=names.find(key);
            if (entry==names.end()) return false;
            const auto* p=entry->second;
            item={index,int(h.HeapID),m,int(p->Fetch_RTTI()),int(p->Fetch_Heap_ID()),double(Frame),p->Name()};
            return true;
        },queue);
        auto attempt=[&](int index,Product p) {
            const bool shared=offer.collect(state,m,p);
            const int result=d->dispatch(d->state,h.HeapID,m,index,int(offer.slots.size()),shared,Offer::accept,&offer);
            if (result && offer.committed) return true;
            blocked.insert(p);
            return false;
        };
        if (preferred>0) {
            if (const auto* key=d->item(d->state,h.HeapID,m,preferred)) {
                const auto entry=names.find(key);
                if (entry!=names.end()) attempt(preferred,entry->second);
            }
        }
        for (int i=0;const char* name=d->item(d->state,h.HeapID,m,i);) {
            auto entry=names.find(name);
            if (entry==names.end() || blocked.contains(entry->second)) { ++i; continue; }
            Product p=entry->second;
            if (attempt(i,p)) continue;
            ++i;
        }
        if (!blocked.empty()) {
            const int delay=B2::Choose(YR_B2_LINE_RETRY,h.HeapID,m,0,0,15,1,3600);
            if (!state.retry || delay<state.retry) state.retry=delay;
        }
    }
}
}

bool ManagedBuilding(HouseClass& h,int id) {
    const auto it=players.find(&h);
    return it!=players.end() && it->second.placement.contains(id);
}
FactoryClass* FoundationFactory(const BuildingClass& b) {
    auto player=players.find(b.House);
    if (player==players.end() || player->second.placement.empty()) return nullptr;
    auto found=player->second.placement.find(b.Fetch_ID());
    if (found==player->second.placement.end()) return nullptr;
    auto* f=found->second->factory();
    return f && f->Get_Object()==&b && f->Get_House()==b.House ? f : nullptr;
}
static bool placeable(FactoryClass* f) {
    return f && !Core::AwaitingExit(*f) && (f->Has_Completed() || (!f->Is_Suspended() && GameExtensions::Site::Waiting(f)));
}
Placement ReadyBuilding(HouseClass& h,int id,bool retry) {
    if (!RulesActive() || !ManagedBuilding(h,id)) return {};
    auto& s=*players.at(&h).placement.at(id);
    auto* b=s.producer;
    auto* f=s.factory();
    if (!b || b->House!=&h || !b->IsActive || b->IsInLimbo || b->Strength<=0 ||
        b->Get_Mission()==MISSION_DECONSTRUCTION || b->MissionQueue==MISSION_DECONSTRUCTION ||
        !f || (retry ? !Core::AwaitingExit(*f) : !placeable(f)) || f->Get_House()!=&h) return {};
    auto* obj=f->Get_Object();
    if (!obj || obj->Fetch_ID()!=id || obj->House!=&h || !obj->IsInLimbo || obj->Fetch_RTTI()!=RTTI_BUILDING) return {};
    // A held preview may outlive its prerequisites. Reuse this producer's
    // flags, including explicit IgnorePrerequisite and IgnoreHouses.
    if (!retry && !f->Has_Completed() && !usable(s,obj->Techno_Type_Class(),true)) return {};
    return {b,f};
}
bool ReplacePlacement(HouseClass& h,int oldId,int nextId) {
    auto p=players.find(&h);
    if (p==players.end() || !p->second.placement.contains(oldId)) return true;
    auto& table=p->second.placement;
    if (nextId<0 || table.contains(nextId)) return false;
    auto node=table.extract(oldId);
    node.key()=nextId;
    node.mapped()->buildingId=nextId;
    table.insert(std::move(node));
    return true;
}
void Placed(HouseClass& h,int id) {
    if (!ManagedBuilding(h,id)) return;
    auto& player=players.at(&h);
    auto& s=*player.placement.at(id);
    if (!s.factory() || s.factory()->Get_Object()) return;
    // Completed() detached the placed building. Retire only its empty
    // factory; a shared construction or defense queue may still be live.
    releaseCore(s);
    forgetPlacement(s);
    hideCard(s);
    LineJob::Cancel(*s.producer,false,s.lane);
    s.global=false;
    advance(s);
    player.dirty=true;
    redraw(h);
}
std::span<const Card> Cards(HouseClass& h) {
    const auto it=players.find(&h);
    if (it==players.end() || !RulesActive()) return {};
    return it->second.cards;
}
void MergeCategoryProgress(HouseClass& h,int (&stages)[6]) {
    auto it=players.find(&h);
    if (it==players.end() || !it->second.progress || !RulesActive()) return;
    for (int page=0;page<6;++page)
        stages[page]=(std::max)(stages[page],it->second.progress->Highest(page));
}
void HideCards(TechnoClass& b) {
    if (auto it=sites.find(&b);it!=sites.end()) {
        for (auto& s:it->second) if (s.producer) hideCard(s);
    }
}
void Clear() {
    Airport::Clear();
    selection={};
    sites.clear(); players.clear(); types.clear(); names.clear();
    mobileConfigured=false; factories.clear(); definitions.clear(); padTypes.clear(); privateTypes.clear();
    for (auto& g:groups) g.clear();
}
void Configure(const TechnoTypeClass& type) {
    Airport::Configure(type);
    const auto* d=api();
    if (!d || !d->catalog || !d->categories || !d->selected_only) return;
    const auto kind=type.Fetch_RTTI();
    if (kind==RTTI_BUILDINGTYPE) factories.emplace(type.Name(),static_cast<const BuildingTypeClass*>(&type));
    if (kind==RTTI_BUILDINGTYPE || kind==RTTI_UNITTYPE || kind==RTTI_AIRCRAFTTYPE) {
        YR_LineV1 spec{};
        if (d->catalog(d->state,type.Name(),&spec) && spec.manager>=0)
            types[&type].mobile=kind!=RTTI_BUILDINGTYPE;
    }
    if (LineJob::Supports(type)) {
        if (d->selected_only(d->state,type.Name())) privateTypes.insert(&type);
        if (definitions.emplace(type.Name(),&type).second)
            groups[category(&type)].push_back(&type);
    }
}
bool SelectedOnly(const TechnoTypeClass& p) {
    return !privateTypes.empty() && RulesActive() && privateTypes.contains(&p);
}
bool Independent(const TechnoClass& b) {
    return !sites.empty() && RulesActive() && b.House && b.House->Is_Human_Player() && sites.contains(&b);
}
int ProgressLane(const TechnoClass& b,int position) {
    const auto it=sites.find(&b);
    if (unsigned(position)>=laneCount) return -1;
    return it==sites.end() ? position : it->second[0].catalog->order[position];
}
bool Replaces(const BuildingClass& b,const TechnoTypeClass& p) {
    return Independent(b) && LineJob::Supports(p);
}
BuildingClass* CoreExit(HouseClass& owner,BuildingClass* producer,const TechnoTypeClass& product,Cell target,const YR_CoreRouteV1* route) {
    auto* h=&owner;
    BuildingClass* best=nullptr;
    std::int64_t distance=0;
    auto consider=[&](BuildingClass& b,bool accepted) {
        if (b.House!=h || !b.Class || !b.IsActive || b.IsInLimbo || b.Strength<=0 ||
            b.Transporter || b.IsInTransport || b.Get_Mission()==MISSION_CONSTRUCTION ||
            b.Get_Mission()==MISSION_DECONSTRUCTION || b.MissionQueue==MISSION_DECONSTRUCTION ||
            !LineJob::Powered(b) || GameExtensions::Site::Order(b)) return;
        if (!accepted && !NativeBuildingExit(b,product)) return;
        const auto pos=b.Get_Coord().As_Cell();
        const std::int64_t x=pos.X-target.X,y=pos.Y-target.Y;
        const auto d=x*x+y*y;
        if (!best || d<distance || (d==distance && b.Fetch_ID()<best->Fetch_ID())) {
            best=&b;
            distance=d;
        }
    };
    // Only on dispatch, not on a sidebar or production tick. The nearest
    // powered exit depends on the chosen cell and current mission. Reuse
    // the two candidate indexes instead of maintaining a spatial copy on
    // every power, capture and mission change. The producer already owns
    // the order even when a limit would block new orders of this type.
    if (route && route->count) {
        if (!route->buildings || route->count>4096) return nullptr;
        // Restrict retries to the caller's live buildings of listed types.
        // Closest to this specific target cannot be cached by producer.
        for (unsigned i=0;i<route->count;++i) {
            std::uint64_t cursor=0;
            while (auto candidate=BuildingIndex::NextCoreExit(h,route->buildings[i],cursor)) {
                cursor=candidate.Token;
                consider(*candidate.Building,true);
            }
        }
        return best;
    }
    if (producer) consider(*producer,true);
    std::uint64_t cursor=0;
    while (auto candidate=BuildingIndex::NextFactory(h,RTTI_BUILDINGTYPE,false,cursor)) {
        cursor=candidate.Token;
        if (candidate.Building!=producer) consider(*candidate.Building,false);
    }
    if (auto it=players.find(h);it!=players.end()) {
        const auto offers=it->second.offers.find(&product);
        if (offers!=it->second.offers.end()) for (auto* site:offers->second) {
            // Catalog membership includes category, product list, naval
            // restrictions and host producer filters. It is not an idle test.
            auto* b=site->producer;
            if (b!=producer && b->Fetch_RTTI()==RTTI_BUILDING)
                consider(*static_cast<BuildingClass*>(b),true);
        }
    }
    return best;
}
// Pre-existing units have not fired registration events for the newly
// configured scenario. Rebuild once, also when no dispatch DLL is present.
static void RegisterExistingProviders(bool hasBuildings) {
    const bool providers=hasBuildings || BuildRange::TrackBuildings();
    if (providers || WaterArt::active) for (int i=0;i<Buildings.Count();++i)
        if (auto* b=Buildings[i]; b && !b->IsInLimbo && b->IsActive) {
            if (providers) Register(*b);
            if (WaterArt::active) WaterArt::Change(*b,b->Get_Cell(),false);
        }
    if (!mobileConfigured && !BuildRange::TrackUnits()) return;
    for (int i=0;i<Feet.Count();++i) {
        auto* f=Feet[i];
        if (f && f->IsActive && (!f->IsInLimbo || f->MobileFactory || f->Transporter || f->IsInTransport))
            Register(*f);
    }
}
void Ready() {
    const auto* d=api();
    if (!d || !d->line || !d->native || !d->item || !d->count || !d->recover || !d->restore ||
        !d->products || !d->catalog || !d->categories || !d->lane_at || !d->source ||
        !d->manager_name || !d->managers || !d->cursor || !d->submit || !d->dispatch || !d->cancel) {
        Clear();
        RegisterExistingProviders(false);
        return;
    }
    bool hasBuildings=false;
    for (auto& [source,c]:types) {
        const auto* id=source->Name();
        YR_LineV1 spec{};
        const int mode=d->catalog(d->state,id,&spec);
        c.mask=d->categories(d->state,id);
        c.manager=spec.manager;
        c.flags=spec.flags;
        const BuildingTypeClass* factory=nullptr;
        if (!c.mobile) {
            hasBuildings=true;
            factory=static_cast<const BuildingTypeClass*>(source);
        } else if (mode<0) {
            // Borrow a type definition only. Never create or require a live building.
            const auto* borrowed=d->source(d->state,id);
            if (!borrowed) continue;
            const auto match=factories.find(borrowed);
            if (match==factories.end()) continue;
            factory=match->second;
        }
        if (!mode || c.mask==YR_LINE_CATEGORY_INVALID) continue;
        if (c.mask) {
            // The configured order arbitrates simultaneous deliveries as well
            // as progress bars. Validate it once, before any job is accepted.
            uint32_t remaining=c.mask;
            for (int k=0;remaining && k<laneCount;++k) {
                const int lane=d->lane_at(d->state,id,k);
                if (unsigned(lane)>=laneCount || !(remaining & (1u<<lane))) break;
                c.order[k]=lane;
                remaining &= ~(1u<<lane);
            }
            if (remaining || c.mobile) { c.manager=-1; continue; }
        }
        auto allowed=[&](int k){return c.mask ? (c.mask & (1u<<k))!=0 : factory && factory->ToBuild==kinds[k];};
        auto add=[&](Product p) {
            const auto& origin=factory ? static_cast<const TechnoTypeClass&>(*factory) : *source;
            if (c.mobile && (structure(p) || p->Naval || Airport::Restricted(*p))) return;
            if (factory && !Airport::Allows(*factory,*p)) return;
            if (Airport::Native(*p)) return;
            if (origin.Naval!=p->Naval && !(c.flags&YR_LINE_IGNORE_NAVAL)) return;
            if (p->Fetch_RTTI()==RTTI_AIRCRAFTTYPE) {
                const auto& plane=static_cast<const AircraftTypeClass&>(*p);
                if (c.mobile || !factory || !factory->IsHelipad ||
                    (plane.Dock.Count() && !plane.Dock.Is_In_List(factory))) return;
            }
            if (factory && !AresFactories::Allows(*factory,*p)) return;
            YR_LineV1 line{};
            if (!d->line(d->state,id,p->Name(),&line)) return;
            c.offers.emplace(p,line);
            if (names.emplace(p->Name(),p).second && p->Fetch_RTTI()==RTTI_AIRCRAFTTYPE &&
                static_cast<const AircraftTypeClass*>(p)->IsAirportBound && !AirportExit::Proxy(p)) padTypes.push_back(p);
        };
        if (mode>0) {
            std::vector<Product> listed;
            d->products(d->state,id,[](void* ctx,const char* product) {
                const auto it=definitions.find(product);
                static_cast<std::vector<Product>*>(ctx)->push_back(it!=definitions.end() ? it->second : nullptr);
            },&listed);
            // Mobile explicit lists override Factory completely and must infer
            // one category. Never silently narrow a malformed mobile catalog.
            if (!c.mask && (!factory || factory->ToBuild==RTTI_NONE)) {
                if (listed.empty() || !listed.front()) continue;
                const auto kind=listed.front()->Fetch_RTTI();
                if (std::all_of(listed.begin(),listed.end(),[&](Product p){return p && p->Fetch_RTTI()==kind;}))
                    for (auto* p:listed) add(p);
            } else for (auto* p:listed) if (p && allowed(category(p))) add(p);
        } else for (int k=0;k<int(kinds.size());++k)
            if (allowed(k)) for (auto* p:groups[k]) add(p);
        if (c.mobile && !c.offers.empty()) mobileConfigured=true;
    }
    definitions.clear();
    factories.clear();
    for (auto& g:groups) g.clear();
    RegisterExistingProviders(hasBuildings);
}
void Register(TechnoClass& b) {
    BuildRange::Register(b);
    if (types.empty() || !b.House || !RulesActive()) return;
    if (b.IsSelected) SelectionChanged();
    const auto kind=b.Fetch_RTTI();
    if (kind!=RTTI_BUILDING && (!mobileConfigured || (kind!=RTTI_UNIT && kind!=RTTI_AIRCRAFT))) return;
    const auto type=types.find(b.Techno_Type_Class());
    if (auto it=sites.find(&b);it!=sites.end()) {
        if (it->second[0].owner==b.House && type!=types.end() && it->second[0].catalog==&type->second) {
            for (auto& s:it->second) if (s.producer) showCard(s);
            players.at(b.House).dirty=true;
            b.House->Production_Status_Changed();
            return;
        }
        Remove(b);
    }
    if (type==types.end() || type->second.manager<0 || !b.House->Is_Human_Player() ||
        (type->second.mobile && type->second.offers.empty())) return;
    auto& lanes=sites[&b];
    for (int i=0;i<type->second.size();++i) {
        auto& s=lanes[i];
        s.owner=b.House;
        s.producer=&b;
        s.catalog=&type->second;
        s.lane=i;
    }
    auto& player=players[b.House];
    for (auto& [product,line]:type->second.offers) {
        auto& list=player.offers[product];
        list.insert(std::lower_bound(list.begin(),list.end(),b.Fetch_ID(),
            [](Site* a,int id){return a->producer->Fetch_ID()<id;}),&forProduct(lanes,product));
    }
    player.dirty=true;
    b.House->Production_Status_Changed();
}
void Remove(TechnoClass& b) {
    BuildRange::Remove(b);
    auto it=sites.find(&b);
    if (it==sites.end()) return;
    auto& lanes=it->second;
    auto* h=lanes[0].owner;
    HideCards(b);
    auto& player=players.at(h);
    auto& catalog=*lanes[0].catalog;
    const bool destroyed=!b.IsActive || b.Strength<=0;
    const auto flags=catalog.flags;
    const auto* d=api();
    for (auto& s:lanes) {
        if (!s.producer) continue;
        forgetPlacement(s);
        player.deferred.erase(&s);
        if (destroyed && (flags&YR_LINE_RETURN) && d && RulesActive()) {
            const int m=catalog.manager;
            player.managers.insert(m);
            if (s.activeCore && !s.active()) releaseCore(s);
            const auto lost=ProductionCallbacks::ReturnLane(*d,h->HeapID,m,s.active(),s.waiting,
                [&](Product p) { if (limited(*h,p)) --player.cores; });
            if (lost) {
                // The producer is gone. Keep the original refund policy below
                // even when the provider rejects both return and atomic restore.
                char msg[160];
                std::snprintf(msg,sizeof(msg),
                    "Production: return failed house=%d manager=%d lane=%d rejected=%zu\n",
                    int(h->HeapID),m,s.lane,lost);
                YR::DebugLog::Message(msg);
            }
        } else player.cores-=s.waitingCores+int(s.activeCore);
    }
    for (const auto& [p,line]:catalog.offers) std::erase(player.offers.at(p),&forProduct(lanes,p));
    SelectionChanged();
    sites.erase(it);
    player.dirty=true;
    for (int i=0;i<catalog.size();++i)
        if (LineJob::Slot(b,i)) LineJob::Cancel(b,!destroyed || (flags&YR_LINE_REFUND),i);
    redraw(*h);
}
void Update(TechnoClass& b) {
    if (!RulesActive()) return;
    const auto found=sites.find(&b);
    if (found==sites.end()) return;
    // Slots and saves use canonical category IDs. Only visit order follows
    // Production.Categories, including when the first exit is blocked.
    const auto& order=found->second[0].catalog->order;
    for (int i:order) {
        if (i<0) break;
        if (!LineJob::Slot(b,i)) continue;
        const bool done=LineJob::Tick(b,i);
        auto it=sites.find(&b);
        if (it==sites.end()) return;
        auto& s=it->second[i];
        if (!done && s.gauge.page>=0 && s.factory()) {
            const int stage=s.factory()->Completion();
            if (stage!=s.gauge.stage) players.at(s.owner).progress->Set(s.gauge,s.gauge.page,stage);
        }
        if (done) {
            releaseCore(s);
            forgetPlacement(s);
            hideCard(s);
            s.global=false;
            advance(s);
            players.at(s.owner).dirty=true;
            redraw(*s.owner);
        } else if (s.owner==PlayerPtr && s.factory() && s.factory()->Has_Changed()) {
            if (auto* p=s.active()) {
                Map.RepaintSidebar(SidebarClass::GetObjectTabIdx(p->Fetch_RTTI(),p->Fetch_Heap_ID(),p->Naval));
                if (structure(p) && s.factory()->Has_Completed() && !Core::AwaitingExit(*s.factory()))
                    VoxClass::Play("EVA_ConstructionComplete",-1,-1);
            }
        }
    }
}
void Tick(HouseClass& h) {
    if (players.empty() || !RulesActive()) return;
    auto it=players.find(&h);
    if (it==players.end()) return;
    auto& player=it->second;
    if (!player.dirty && (!player.retry || --player.retry)) return;
    pump(h,player);
}

void SelectionChanged() {
    selection.owner=nullptr;
    selection.members.clear();
    selection.invalidate();
    selection.serial=selection.serial>=INT_MAX-2 ? 0 : selection.serial+1;
}
static Lanes* member(HouseClass& h,ObjectClass* obj) {
    if (!obj || obj->IsInLimbo || !obj->IsActive || obj->Strength<=0) return nullptr;
    const auto kind=obj->Fetch_RTTI();
    if (kind!=RTTI_BUILDING && kind!=RTTI_AIRCRAFT && kind!=RTTI_UNIT) return nullptr;
    auto it=sites.find(static_cast<TechnoClass*>(obj));
    return it==sites.end() || it->second[0].owner!=&h ? nullptr : &it->second;
}
TechnoClass* Selected(HouseClass& h) {
    if (sharedInput || sites.empty() || &h!=PlayerPtr || !RulesActive() || !CurrentObject.Count()) return nullptr;
    if (CurrentObject.Count()==1) {
        auto* lanes=member(h,CurrentObject[0]);
        return lanes ? (*lanes)[0].producer : nullptr;
    }
    if (selection.owner!=&h || selection.count!=CurrentObject.Count()) {
        SelectionChanged();
        selection.owner=&h;
        selection.count=CurrentObject.Count();
        auto& group=selection.members;
        for (int i=0;i<selection.count;++i) {
            auto* lanes=member(h,CurrentObject[i]);
            if (!lanes || (!group.empty() && (*lanes)[0].catalog!=(*group.front())[0].catalog)) {
                group.clear();
                return nullptr;
            }
            group.push_back(lanes);
        }
        std::sort(group.begin(),group.end(),[](auto* a,auto* b){
            return (*a)[0].producer->Fetch_ID()<(*b)[0].producer->Fetch_ID();
        });
        group.erase(std::unique(group.begin(),group.end()),group.end());
    }
    return selection.members.empty() ? nullptr : (*selection.members.front())[0].producer;
}
static bool grouped() { return !sharedInput && CurrentObject.Count()>1 && selection.members.size()>1; }
int SelectionKey(HouseClass& h) {
    auto* first=Selected(h);
    return !first ? -1 : grouped() ? -2-selection.serial : first->Fetch_ID();
}
static int groupCount(Product p) {
    if (selection.dirty) {
        selection.totals.clear();
        for (auto* lanes:selection.members) for (auto& s:*lanes) {
            if (!s.producer) continue;
            if (auto* active=s.active()) ++selection.totals[active];
            for (auto* queued:s.waiting) ++selection.totals[queued];
        }
        selection.dirty=false;
    }
    const auto found=selection.totals.find(p);
    return found==selection.totals.end() ? 0 : found->second;
}
void DrawGroup(Tactical& view) {
    if (CurrentObject.Count()<2 || !PlayerPtr || !LogicalSurface || CinemaFrame.hide_hud ||
        SelectionKey(*PlayerPtr)>-2) return;
    const auto color=DSurface::Build_Hicolor_Pixel(RGBClass(255,218,112));
    int number=0;
    for (auto* lanes:selection.members) {
        ++number;
        const auto* producer=(*lanes)[0].producer;
        if (producer->IsInLimbo || !producer->IsActive || producer->House!=PlayerPtr) continue;
        Point2D pos;
        if (!view.Coord_To_Pixel(producer->Center_Coord(),pos)) continue;
        pos.Y-=18;
        wchar_t label[16];
        _snwprintf_s(label,_TRUNCATE,L"#%d",number);
        Simple_Text_Print_Wide(label,LogicalSurface,&TacticalRect,&pos,color,0,(TextPrintType)0x149,1);
    }
}
const std::wstring& GroupDetails(HouseClass& h,const TechnoTypeClass& p) {
    const auto* d=api();
    static const std::wstring empty;
    if (!d || !d->group_row || SelectionKey(h)>-2 ||
        !(*selection.members.front())[0].catalog->offers.contains(&p)) return empty;
    if (selection.product==&p && selection.frame==Frame) return selection.details;
    auto& text=selection.details;
    text=d->group_row(0,groupCount(&p),nullptr,YR_LINE_IDLE,-1);
    int n=0;
    for (auto* lanes:selection.members) {
        auto& s=forProduct(*lanes,&p);
        auto* active=s.active();
        auto* f=s.factory();
        const int count=pending(s,&p)+(active==&p);
        const auto state=!active ? (s.waiting.empty() ? YR_LINE_IDLE : YR_LINE_WAITING) :
            f->Has_Completed() ? YR_LINE_READY : !LineJob::Powered(*s.producer) ? YR_LINE_DISABLED :
            f->Is_Suspended() ? YR_LINE_PAUSED : f->Is_On_Hold() ? YR_LINE_FUNDS : YR_LINE_WORKING;
        text+=d->group_row(++n,count,active && active!=&p ? active->UIName : nullptr,state,
            active ? f->Completion()*100/FactoryClass::STEP_COUNT : -1);
    }
    selection.product=&p;
    selection.frame=Frame;
    return text;
}
bool Available(HouseClass& h,const TechnoTypeClass& p) {
    if (!relevant(h,&p)) return false;
    auto r=route(h,&p);
    return r.selected ? usable(*r.selected,&p) : r.manager>=0;
}
FactoryClass* Current(HouseClass& h,const TechnoTypeClass& p) {
    if (!relevant(h,&p)) return nullptr;
    if (auto* b=Selected(h)) {
        auto& s=forProduct(sites.at(b),&p);
        if (!grouped()) return s.active()==&p ? s.factory() : nullptr;
        if (structure(&p)) for (auto* lanes:selection.members) {
            auto& candidate=forProduct(*lanes,&p);
            if (candidate.active()==&p && placeable(candidate.factory()) &&
                candidate.factory()->Get_Object()->IsInLimbo) return candidate.factory();
        }
        return nullptr;
    }
    auto& offers=players.at(&h).offers;
    auto found=offers.find(&p);
    FactoryClass* first=nullptr;
    if (found!=offers.end()) for (auto* s:found->second) {
        if (!s->global || s->active()!=&p) continue;
        if (!structure(&p) || (placeable(s->factory()) && s->factory()->Get_Object()->IsInLimbo)) return s->factory();
        if (!first) first=s->factory();
    }
    return first;
}
int Count(HouseClass& h,const TechnoTypeClass& p) {
    if (!relevant(h,&p)) return 0;
    if (auto* b=Selected(h)) {
        auto& s=forProduct(sites.at(b),&p);
        return grouped() ? groupCount(&p) : pending(s,&p)+(s.active()==&p);
    }
    auto& player=players.at(&h);
    auto* d=api();
    int count=0;
    for (int m:player.managers) count+=d->count(d->state,h.HeapID,m,p.Name());
    auto found=player.offers.find(&p);
    if (found!=player.offers.end()) for (auto* s:found->second)
        if (s->global && s->active()==&p) ++count;
    return count;
}
bool HasOrder(HouseClass& h,const TechnoTypeClass& p) {
    if (!relevant(h,&p)) return false;
    auto& player=players.at(&h);
    const auto* d=api();
    for (int m:player.managers) if (d->count(d->state,h.HeapID,m,p.Name())) return true;
    auto it=player.offers.find(&p);
    if (it!=player.offers.end()) for (auto* s:it->second)
        if (s->active()==&p || pending(*s,&p)) return true;
    return false;
}
int Reserved(HouseClass& h,const TechnoTypeClass& p,bool group) {
    if (players.empty() || !RulesActive() || !players.contains(&h) || !names.contains(p.Name())) return 0;
    auto* d=api();
    if (!d) return 0;
    auto& player=players.at(&h);
    int count=reserved==&p ? -1 : 0;
    for (int m:player.managers) count+=d->count(d->state,h.HeapID,m,p.Name());
    auto found=player.offers.find(&p);
    if (found!=player.offers.end()) for (auto* s:found->second) {
        count+=pending(*s,&p);
        if (s->active()!=&p) continue;
        const auto* obj=s->factory()->Get_Object();
        const bool separate = group ? (p.Fetch_RTTI()==RTTI_BUILDINGTYPE &&
            *static_cast<const BuildingTypeClass&>(p).PowersUpBuilding) : p.BuildLimit<=0;
        if (separate || !obj->CountedAsOwned || p.DontScore || p.IsInsignificant) ++count;
    }
    return (std::max)(0,count);
}
int TrimWaiting(HouseClass& h,const TechnoTypeClass& product,int maximum) {
    if (maximum<=0 || !RulesActive()) return 0;
    auto it=players.find(&h);
    const auto* d=api();
    if (!d || it==players.end() || !names.contains(product.Name())) return 0;
    auto& player=it->second;
    const bool core=limited(h,&product);
    int removed=0;
    // Manager backlog has no producer yet. Never use the normal click path
    // here: it also cancels an active paid order when the backlog is empty.
    for (int m:player.managers) {
        const int waiting=d->count(d->state,h.HeapID,m,product.Name());
        if (waiting<=0) continue;
        for (int i=0;i<waiting && removed<maximum;) {
            const int n=d->cancel(d->state,h.HeapID,m,product.Name(),maximum-removed>=waiting-i);
            if (n<=0) break;
            removed+=n;
            i+=n;
            if (core) player.cores-=n;
        }
        if (removed>=maximum) break;
    }
    auto offer=player.offers.find(&product);
    if (removed<maximum && offer!=player.offers.end()) for (auto* s:offer->second) {
        if (s->waiting.empty()) continue;
        const int n=(std::min)(maximum-removed,pending(*s,&product));
        if (n<=0) continue;
        int keep=pending(*s,&product)-n;
        std::erase_if(s->waiting,[&](Product t){return t==&product && keep--<=0;});
        if (core) { player.cores-=n; s->waitingCores-=n; }
        removed+=n;
        if (removed>=maximum) break;
    }
    if (removed) { player.dirty=true; SelectionChanged(); }
    return removed;
}
int CoreReservations(HouseClass& h) {
    auto player=players.find(&h);
    return player==players.end() ? 0 : player->second.cores;
}
int ReservedPads(HouseClass& h) {
    if (padTypes.empty() || !RulesActive() || !players.contains(&h)) return 0;
    // Only pad-bound aircraft in an independent catalog. The native pad
    // index already covers placed aircraft and shared factory reservations.
    int count=0;
    auto& player=players.at(&h);
    const auto* d=api();
    for (auto* p:padTypes) {
        if (reserved==p) --count;
        for (int m:player.managers) count+=d->count(d->state,h.HeapID,m,p->Name());
        auto it=player.offers.find(p);
        if (it==player.offers.end()) continue;
        for (auto* s:it->second) {
            count+=pending(*s,p);
            // AAQuantity tracks aircraft on the map, unlike the ownership
            // counter which may include a product still inside its factory.
            if (s->active()==p && s->factory()->Get_Object()->IsInLimbo) ++count;
        }
    }
    return (std::max)(0,count);
}
void AddIcons(HouseClass& h) {
    if (!RulesActive() || !players.contains(&h) || &h!=PlayerPtr) return;
    for (const auto& [name,p]:names)
        if (Available(h,*p) || Count(h,*p)) Map.Add(p->Fetch_RTTI(),p->Fetch_Heap_ID());
}
int SharedCommand(HouseClass& h,const TechnoTypeClass& p,Action action,bool all) {
    // Native events carry no selected building. An intervening selection must
    // not redirect them onto a privately targeted line.
    const bool previous=sharedInput;
    sharedInput=true;
    const int result=Command(h,p,action,all);
    sharedInput=previous;
    return result;
}
static int apply(HouseClass& h,const TechnoTypeClass& p,Action action,bool all,Route r) {
    auto& player=players.at(&h);
    auto* d=api();
    auto* f=r.selected ? (r.selected->active()==&p ? r.selected->factory() : nullptr) : Current(h,p);
    if (action==Action::Pause) {
        if (!f || f->Has_Completed()) return 0;
        f->Suspend(true);
    } else if (action==Action::Cancel) {
        bool removed=false;
        if (auto* s=r.selected) {
            auto& q=s->waiting;
            const auto before=q.size();
            if (all) removed=std::erase(q,&p)>0;
            else if (auto it=std::find(q.begin(),q.end(),&p);it!=q.end()) { q.erase(it); removed=true; }
            if (removed && limited(h,&p)) {
                const auto n=int(before-q.size());
                player.cores-=n;
                s->waitingCores-=n;
            }
        } else {
            const int n=d->cancel(d->state,h.HeapID,r.manager,p.Name(),all);
            removed=n>0;
            if (removed && limited(h,&p)) player.cores-=n;
        }
        if (all || !removed) {
            auto stop=[&](Site& s) {
                releaseCore(s);
                forgetPlacement(s);
                hideCard(s);
                LineJob::Cancel(*s.producer,true,s.lane);
                s.global=false;
                advance(s);
                removed=true;
            };
            if (r.selected) {
                if (f) stop(*r.selected);
            } else if (auto found=player.offers.find(&p); found!=player.offers.end()) {
                for (auto* s:found->second) {
                    if (!s->global || r.manager!=s->catalog->manager || s->active()!=&p) continue;
                    // A later yard can own the visible placement cursor while
                    // an earlier same-type order is already under construction.
                    if (!all && structure(&p) && f && s->factory()!=f) continue;
                    stop(*s);
                    if (!all) break;
                }
            }
        }
        if (!removed) return 0;
        player.dirty=true;
    } else if (f && f->Is_Suspended() && !f->Has_Completed()) {
        f->Start(false);
    } else {
        if (h.FUN_0050B370(&p) || (structure(&p) && Core::Full(h,p,true))) return 0;
        if (auto* s=r.selected) {
            if (!usable(*s,&p)) return 0;
            if (s->factory() || !s->waiting.empty()) {
                if ((structure(&p) && !QueueBuildings()) || int(s->waiting.size())>=Rule->MaximumQueuedObjects) return 0;
                s->waiting.push_back(&p);
                if (limited(h,&p)) {
                    ++s->waitingCores;
                    ++player.cores;
                }
            } else if (!start(*s,&p,false)) return 0;
        } else {
            player.managers.insert(r.manager);
            if (structure(&p) && !QueueBuildings()) {
                // Orders without queueing must start now. Give previously
                // deferred jobs their turn before submitting this click.
                pump(h,player);
                Offer offer{h};
                const bool shared=offer.collect(player,r.manager,&p);
                if (!d->submit(d->state,h.HeapID,r.manager,p.Name(),(std::max)(1,int(Rule->MaximumQueuedObjects)),
                    true,int(offer.slots.size()),shared,Offer::accept,&offer)) return 0;
            } else {
                if (!d->submit(d->state,h.HeapID,r.manager,p.Name(),Rule->MaximumQueuedObjects,
                    structure(&p),0,0,nullptr,nullptr)) return 0;
                if (limited(h,&p)) ++player.cores;
                pump(h,player);
            }
        }
    }
    return 1;
}
int Command(HouseClass& h,const TechnoTypeClass& p,Action action,bool all) {
    if (!relevant(h,&p)) return -1;
    const auto r=route(h,&p);
    if (r.manager<0) return -1;
    int result=0;
    if (r.selected && grouped()) {
        // Shift repeats this whole round, so no site gets five jobs first.
        // Selected members are already sorted by stable object ID.
        const int serial=selection.serial;
        for (size_t i=0;serial==selection.serial && i<selection.members.size();++i) {
            auto& s=forProduct(*selection.members[i],&p);
            if (apply(h,p,action,all,{&s,r.manager})) result=1;
        }
    } else result=apply(h,p,action,all,r);
    if (result) redraw(h);
    return result;
}

bool Supported() { return api() && api()->restore && api()->manager_name; }
static uint32_t identity(const char* name) {
    uint32_t hash=2166136261u;
    while (*name) hash=(hash^uint8_t(*name++))*16777619u;
    return hash;
}
// Heap indices overlap across the four registries. Zero denotes no job.
static uint32_t token(Product p) {
    return p ? (uint32_t(category(p))<<30) | (uint32_t(p->Fetch_Heap_ID())+1) : 0u;
}
static Product decode(uint32_t word) {
    const uint32_t i=(word & 0x3fffffffU)-1;
    switch (word>>30) {
        case 0: return i<unsigned(UnitTypes.Count()) ? UnitTypes[i] : nullptr;
        case 1: return i<unsigned(InfantryTypes.Count()) ? InfantryTypes[i] : nullptr;
        case 2: return i<unsigned(AircraftTypes.Count()) ? AircraftTypes[i] : nullptr;
        case 3: return i<unsigned(BuildingTypes.Count()) ? BuildingTypes[i] : nullptr;
        default: return nullptr;
    }
}
bool Capture(NativeSave::LineSnapshot& save) {
    auto& out=save.words;
    out.clear();
    if (players.empty()) return true;
    if (!RulesActive() || !Supported()) return false;
    const auto* d=api();
    auto header=[&](int owner,int manager,int site,uint32_t cursor,Product active,size_t count) {
        const auto* name=d->manager_name(d->state,manager);
        if (!name || count>100000 || out.size()+count+7>save.Limit) return false;
        out.insert(out.end(),{uint32_t(owner),uint32_t(manager),identity(name),uint32_t(site),cursor,
            token(active),uint32_t(count)});
        return true;
    };
    for (auto& [h,player]:players) for (int m:player.managers) {
        const int count=d->count(d->state,h->HeapID,m,nullptr);
        const auto cursor=d->cursor(d->state,h->HeapID,m);
        if (!count && !cursor) continue;
        if (!header(h->HeapID,m,0,cursor,nullptr,count)) return false;
        for (int i=0;i<count;++i) {
            const char* id=d->item(d->state,h->HeapID,m,i);
            if (!id || !names.contains(id)) return false;
            out.push_back(token(names.at(id)));
        }
    }
    for (auto& [b,lanes]:sites) for (auto& s:lanes) {
        if (!s.producer || (!s.factory() && s.waiting.empty())) continue;
        if (!header(s.owner->HeapID,s.catalog->manager,b->Fetch_ID()+1,
            (s.lane<<1)|int(s.global),s.active(),s.waiting.size())) return false;
        for (auto* p:s.waiting) out.push_back(token(p));
    }
    return true;
}
bool Restore(const NativeSave::LineSnapshot& save) {
    const auto* d=api();
    const auto& in=save.words;
    if (!in.empty() && (!RulesActive() || !Supported())) return false;
    std::map<unsigned,Lanes*> byId;
    std::set<Site*> seen;
    for (auto& [b,lanes]:sites)
        if (!byId.emplace(uint32_t(b->Fetch_ID())+1u,&lanes).second) return false;
    std::set<std::pair<unsigned,unsigned>> queues;
    std::set<FactoryClass*> active;
    std::map<Player*,int> reservations;
    for (size_t i=0;i<in.size();) {
        if (in.size()-i<7) return false;
        const unsigned owner=in[i++], m=in[i++], key=in[i++], id=in[i++], cursor=in[i++], job=in[i++], count=in[i++];
        if (count>100000 || count>in.size()-i || owner>=unsigned(Houses.Count()) ||
            m>=unsigned(d->managers(d->state)) || key!=identity(d->manager_name(d->state,m))) return false;
        auto* h=Houses[owner];
        if (!h || h->HeapID!=int(owner)) return false;
        auto& player=players[h];
        auto& cores=reservations[&player];
        Site* site=nullptr;
        if (id) {
            auto match=byId.find(id);
            if (match==byId.end() || (cursor>>1)>=laneCount) return false;
            site=&(*match->second)[cursor>>1];
            if (!site->producer || !seen.insert(site).second) return false;
            if (site->owner!=h || site->catalog->manager!=int(m)) return false;
            auto* f=site->factory();
            if (f && (!LineJob::Restorable(*site->producer,site->lane) || !active.insert(f).second)) return false;
            const auto* p=site->active();
            if (job!=token(p) || (p && (!site->catalog->offers.contains(p) ||
                site->catalog->lane(p)!=site->lane)) || (!p && (!count || (cursor&1)))) return false;
            if (p && structure(p) && !trackPlacement(*site)) return false;
            if (!p) player.deferred.insert(site);
            site->global=(cursor&1)!=0;
            site->activeCore=f && Core::Fabricating(*f) && limited(*h,p);
            if (site->activeCore) ++cores;
            site->waitingCores=0;
            showCard(*site);
            site->waiting.clear();
        } else if (job || !queues.emplace(owner,m).second) return false;
        std::vector<const char*> queue;
        for (unsigned n=0;n<count;++n) {
            auto* p=decode(in[i++]);
            if (!p || !names.contains(p->Name()) || names.at(p->Name())!=p) return false;
            if (limited(*h,p)) {
                ++cores;
                if (site) ++site->waitingCores;
            }
            if (site) {
                if (!site->catalog->offers.contains(p) || site->catalog->lane(p)!=site->lane) return false;
                site->waiting.push_back(p);
            } else queue.push_back(p->Name());
        }
        if (!site) {
            if (!d->restore(d->state,owner,m,cursor,queue.data(),int(count))) return false;
            player.managers.insert(m);
        }
        player.dirty=true;
    }
    // A missing/changed catalog must not strand a deserialized factory.
    for (int i=0;i<Buildings.Count();++i)
        for (int k=0;k<laneCount;++k)
            if (auto* f=LineJob::Slot(*Buildings[i],k); f && !active.erase(f)) return false;
    // Only restore has to identify orphaned mobile factory references.
    for (int i=0;i<Feet.Count();++i)
        if (auto* f=Feet[i]->MobileFactory; f && !active.erase(f)) return false;
    if (!active.empty()) return false;
    // Publish once per restored owner, only after every order and factory
    // reference was validated. A failed read must not add phantom slots.
    for (auto [player,cores]:reservations) player->cores=cores;
    return true;
}
}
