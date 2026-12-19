// SPDX-License-Identifier: GPL-3.0-or-later
#define INCLUDE_COM
#include "always.h"
#include "geometry.h"
#include "unit_spawn.h"
#include "upgrade_work.h"
#include "rule_views.h"
#include "transport_geometry.h"
#include "sling_index.h"
#include "deployment_selection.h"
#include "ilocos.h"
#include "unit_runtime.h"
#include "observation_runtime.h"
#include "attach_runtime.h"
#include "counter_runtime.h"
#include "team.h"
#include <set>
#include "extension.h"
#include "anim.h"
#include "animtype.h"
#include "voc.h"
#include "_map.h"
#include "_rules.h"
#include "rules.h"
#include "building.h"
#include "ccrand.h"
#include "builtype.h"
#include "cell.h"
#include "foot.h"
#include "globals.h"
#include "house.h"
#include "infantry.h"
#include "unit.h"
#include "unittype.h"
#include "index.h"
#include "map.h"
#include "mission.h"
#include "scenario.h"
#include "target.h"
#include "techno.h"
#include "game/engine_combat.h"
#include "techtype.h"
#include "weapon.h"
#include "_weapon.h"
#include <charconv>
#include "unit_nearby.h"
#include "inline.h"
#include <algorithm>
#include <bit>
#include <map>
#include <string>
#include <unordered_map>
#include <cmath>
#include "hub_geometry.h"

#include "sea_coverage.inc"
namespace GameExtensions::Units {
bool CanPlanDeployment(const TechnoClass& actor)
{
	if (actor.Fetch_RTTI()==RTTI_INFANTRY) {
		const auto& soldier=static_cast<const InfantryClass&>(actor);
		return soldier.Class && soldier.FUN_005224E0() && !soldier.Is_Deploying();
	}
	if (actor.Fetch_RTTI()!=RTTI_UNIT) return false;
	const auto& unit=static_cast<const UnitClass&>(actor);
	return unit.Class && (unit.Class->DeploysInto || (unit.Class->IsSimpleDeployer && !unit.Deployed &&
		!unit.Deploying && !unit.Undeploying && !unit.Class->Max_Passengers()));
}
const TechnoClass* DeploymentSelection(bool foundation)
{
    return SelectDeployment<TechnoClass>(CurrentObject.Count(),[&](int i)->const TechnoClass* {
        auto* object=CurrentObject[i];
        if (!object || !object->Is_Techno()) return nullptr;
        const auto* actor=static_cast<const TechnoClass*>(object);
        if (!actor->House || !actor->House->Is_Player_Control() || !CanPlanDeployment(*actor)) return nullptr;
        if (foundation && (actor->Fetch_RTTI()!=RTTI_UNIT ||
            !static_cast<const UnitClass*>(actor)->Class->DeploysInto)) return nullptr;
        return actor;
    },[](const TechnoClass& actor) {
        const auto* view=RuleViews::Type(actor.Techno_Type_Class());
        return view && (view->entry_style.present&2) && view->entry_style.low_selection_priority;
    });
}
namespace {
constexpr int gift_health(int max_hp, int source_hp, int source_max,
                          bool inherit, int absolute, double percent) noexcept {
    if (max_hp <= 0) return 0;

    long long hp = 0;
    if (inherit) {
        hp = source_hp;
    } else if (absolute > 0) {
        hp = absolute;
    } else {
        double ratio = (percent > 0.0) ? percent : 0.0;
        if (ratio > 1.0) ratio = 1.0;
        if (ratio == 0.0) {
            if (source_max > 0) {
                const long long m = static_cast<long long>(max_hp);
                const long long h = static_cast<long long>(source_hp);
                const long long s = static_cast<long long>(source_max);
                hp = (m * h) / s;
            }
        } else {
            hp = static_cast<long long>(static_cast<double>(max_hp) * ratio);
        }
    }

    if (hp < 1) return 1;
    if (hp > max_hp) return max_hp;
    return static_cast<int>(hp);
}

static_assert(gift_health(0, 100, 200, true, 50, 0.5) == 0);
static_assert(gift_health(100, 30, 200, true, 80, 0.5) == 30);
static_assert(gift_health(100, 30, 200, false, 80, 0.5) == 80);
static_assert(gift_health(100, 30, 200, false, 0, 0.333) == 33);
static_assert(gift_health(2000000000, 1500000000, 2000000000, false, 0, 0.0) == 1500000000);
static_assert(gift_health(100, 100, 200, false, 0, 0.0) == 50 &&
              gift_health(100, 0, 200, false, 0, 0.0) == 1 &&
              gift_health(100, 300, 200, false, 0, 0.0) == 100);

// Fixed-point octants give all clients the same slot even at half-cell ties.
namespace circle_detail {
inline constexpr int kX[5] = {0, 799, 1567, 2276, 2896};
inline constexpr int kY[5] = {4096, 4017, 3784, 3406, 2896};
}

constexpr bool circle(int slot, int count, int radius, int& x, int& y) noexcept {
    if (count < 1 || count > 64 || slot < 0 || slot >= count ||
        radius < 1 || radius > 16) {
        x = 0;
        y = 0;
        return false;
    }

    const int k = ((slot * 256 + count / 2) / count) & 255;
    const int quadrant = k >> 6;
    const int t = k & 63;

    const int u = t <= 32 ? t : 64-t;
    const int s = u == 32 ? 3 : u >> 3;
    const int f = u - 8*s;
    const int lx = (circle_detail::kX[s] * (8-f) + circle_detail::kX[s+1] * f + 4) >> 3;
    const int ly = (circle_detail::kY[s] * (8-f) + circle_detail::kY[s+1] * f + 4) >> 3;
    const int a = t <= 32 ? lx : ly;
    const int b = t <= 32 ? ly : lx;
    const int sx = (a * radius + 2048) >> 12;
    const int sy = (b * radius + 2048) >> 12;

    switch (quadrant) {
    case 0:
        x = sx;
        y = sy;
        break;
    case 1:
        x = sy;
        y = -sx;
        break;
    case 2:
        x = -sx;
        y = -sy;
        break;
    default:
        x = -sy;
        y = sx;
        break;
    }
    return true;
}

static_assert([]{
    int x{}, y{};
    return circle(0,1,3,x,y) && x==0 && y==3 &&
           circle(1,4,6,x,y) && x==6 && y==0 &&
           circle(4,8,8,x,y) && x==0 && y==-8 &&
           circle(48,64,9,x,y) && x==-9 && y==0 &&
           !circle(64,64,9,x,y);
}());
struct NameLess {
	using is_transparent=void;
	bool operator()(const std::string& a,const char* b) const { return _stricmp(a.c_str(),b)<0; }
	bool operator()(const char* a,const std::string& b) const { return _stricmp(a,b.c_str())<0; }
	bool operator()(const std::string& a,const std::string& b) const { return _stricmp(a.c_str(),b.c_str())<0; }
};
struct Plan {
	YR_UnitSpawnV1 data;
	const TechnoTypeClass* slots[64]{};
	bool resolved{},valid{};
	const TechnoTypeClass* source{};
	int marker=-1;
	YR_UnitSpawnDisplayV1 display{{},1,0,-16,3,-1,50,1,1};
};
std::map<std::string,const TechnoTypeClass*,NameLess> names;
std::unordered_map<const TechnoTypeClass*,std::string> initialLifts;
std::unordered_map<const TechnoTypeClass*,SlingOptions> slingOptions;
std::unordered_map<const TechnoTypeClass*,WeaponDataStruct> slingWeapons;
Transport::SlingIndex slingIndex;
struct Feedback {
	int animation=-1,sound=-1;
};
std::unordered_map<const TechnoTypeClass*,Feedback> feedback[2];
std::unordered_map<const TechnoTypeClass*,Plan> plans;
struct HubSites {
    int32_t source=-1;
    uint32_t count{};
    uint64_t first{};
    int16_t x[64]{},y[64]{};
};
std::unordered_map<const TechnoClass*,HubSites> hubSites;
struct HubDraft {
    BuildingClass* host{};
    int pending=-1;
    const BuildingTypeClass* product{};
    Cell origin{0,0};
    HubSites sites{};
};
HubDraft draft;
struct HubTimers {
	uint64_t waiting{};
	int64_t deadline[64]{};
};
// Allocate only after an actual loss, not for every building or hub.
std::unordered_map<const TechnoClass*,HubTimers> hubTimers;
struct HubRespawnTotals {
    uint64_t slots{};
    int32_t total[64]{};
};
std::unordered_map<const TechnoClass*,HubRespawnTotals> hubRespawnTotals;
struct HubVisual {
    int id=-1;
    int children[64]{}, refresh[64]{};
    Cell preview[64]{};
    uint64_t clear{};
};
std::unordered_map<const TechnoClass*,HubVisual> hubVisuals;
struct HubBarOffset { int x{},y{}; };
std::unordered_map<const TechnoTypeClass*,HubBarOffset> hubBarOffsets;
std::unordered_map<int,const TechnoTypeClass*> squadTypes;
int SquadKey(const TechnoTypeClass& type)
{
	return (int(type.Fetch_RTTI())<<24)|type.Fetch_Heap_ID();
}
struct Gift : Plan {
	YR_UnitGiftV1 rules;
	const YR_UnitGiftEffectsV1* effects{};
	std::set<std::string,NameLess> marks;
};
std::unordered_map<const TechnoTypeClass*,Gift> gifts[2];
constexpr int RemoveWithParent=64;
constexpr int SlotMask=63;
// Initial passengers share selection and orders but never consume a spawn
// slot or inherit a respawn timer. Their ordinal occupies the low six bits.
constexpr int InitialMember=Transport::InitialRider;
constexpr int RosterLimit=128;
// Stored in SpawnDelay (-1 means the first placement is still pending).
// This latch survives save/load and only applies to powered building leaders.
constexpr int Disbanded=-2;

// Forward references are legal. Resolve only configured slots on first use,
// after registration of all type names, never by scanning the type pools.
Plan* Resolve(Plan& plan)
{
	if (!plan.resolved) {
		plan.resolved=true;
		for (unsigned i=0;i<plan.data.count;++i) {
			auto& name=plan.data.names[i];
			if (name[24]) return nullptr;
			const auto found=names.find(name);
			if (found==names.end()) return nullptr;
			const auto* type=found->second;
			const bool building=type->Fetch_RTTI()==RTTI_BUILDINGTYPE;
			if ((plan.data.kind==YR_SPAWN_HUB && !building) ||
				(plan.data.kind==YR_SPAWN_PATROL && building)) return nullptr;
			if (plan.data.kind==YR_SPAWN_HUB) {
				const auto& form=*static_cast<const BuildingTypeClass*>(type);
				if (form.IsWall || form.ToOverlay || form.PowersUpBuilding[0]) return nullptr;
			}
			plan.slots[i]=type;
		}
		plan.valid=true;
	}
	return plan.valid ? &plan : nullptr;
}
Plan* Find(TechnoClass& actor)
{
	const auto* type=actor.TClass;
	if (actor.SquadPlan>=0) {
		const auto original=squadTypes.find(actor.SquadPlan);
		if (original==squadTypes.end()) return nullptr;
		type=original->second;
	}
	const auto it=plans.find(type);
	return it==plans.end() ? nullptr : Resolve(it->second);
}
TechnoClass* Parent(const TechnoClass& member)
{
	if (member.SpawnParent<0 || unsigned(member.SpawnSlot)>191) return nullptr;
	auto* obj=TargetTracker[member.SpawnParent];
	return obj && obj!=&member && obj->Is_Techno() && obj->Fetch_ID()==member.SpawnParent ?
		static_cast<TechnoClass*>(obj) : nullptr;
}
bool Online(TechnoClass& actor)
{
	return !actor.IsUnderEMP() && (actor.Fetch_RTTI()!=RTTI_BUILDING || actor.IsPowerOnline());
}
bool SquadLostPower(TechnoClass& leader,const YR_UnitSpawnV1& data)
{
	if (data.kind!=YR_SPAWN_SQUAD || !(data.flags&YR_SPAWN_POWERED) ||
		leader.Fetch_RTTI()!=RTTI_BUILDING) return false;
	if (leader.SpawnDelay==Disbanded) return true;
	if (leader.SpawnDelay==-1 || Online(leader)) return false;
	leader.SpawnDelay=Disbanded;
	if (leader.SquadMarker) {
		AnimClass* marker=leader.SquadMarker;
		leader.SquadMarker=nullptr;
		marker->Delete_Me();
	}
	return true;
}
TechnoClass* LinkedMember(const TechnoClass& leader,int id)
{
	if (id<0) return nullptr;
	auto* raw=TargetTracker[id];
	if (!raw || raw->Fetch_ID()!=id || !raw->Is_Techno() || raw==&leader) return nullptr;
	auto* member=static_cast<TechnoClass*>(raw);
	return member->SpawnParent==leader.Fetch_ID() ? member : nullptr;
}
void Unlink(TechnoClass& leader,TechnoClass& member,int* knownLink=nullptr)
{
	// Only this squad, up to 64 generated members and 64 initial riders.
	// A bulk owner change already has the link and unlinks in constant time.
	int* link=knownLink ? knownLink : &leader.SquadHead;
	for (int left=RosterLimit;left && *link>=0;--left) {
		if (*link==member.Fetch_ID()) { *link=member.SquadNext; break; }
		auto* entry=LinkedMember(leader,*link);
		if (!entry) break;
		link=&entry->SquadNext;
	}
	member.SquadNext=-1;
	if (leader.SquadHead<0 && leader.SquadMarker) {
		AnimClass* marker=leader.SquadMarker;
		leader.SquadMarker=nullptr;
		marker->Delete_Me();
	}
}
bool Withdraw(TechnoClass& actor,bool remove)
{
	if (auto* leader=Parent(actor); leader && leader->SquadHead>=0) Unlink(*leader,actor);
	actor.SpawnParent=actor.SpawnSlot=-1;
	if (!remove) return false;
	actor.Delete_Me();
	return true;
}
bool RepairPatrol(TechnoClass& member, TechnoClass& parent, const YR_UnitSpawnV1& data)
{
	auto healer=[&](int which) {
		const auto* weapon=member.Get_Class_Weapon_Data(which);
		return weapon && weapon->Weapon && weapon->Weapon->Attack<0;
	};
	if (!healer(0) && !healer(1)) return false;
	// A hive has at most 64 members. Keeping the best 64 distinct
	// candidates suffices because at most 63 can be claimed by peers.
	// The same local query collects both sets. No second cell walk,
	// per-target reference index, persistent reservations or heap storage.
	struct Patient { TechnoClass* unit; double health; int distance,id; };
	auto less=[](const Patient& a,const Patient& b) {
		if (a.health!=b.health) return a.health<b.health;
		if (a.distance!=b.distance) return a.distance<b.distance;
		return a.id<b.id;
	};
	Patient shortlist[64];
	int assigned[64],count=0,used=0;
	uint64_t seen=0;
	// On staggered 15-frame updates only a repairer needs a search.
	// Health and position change independently. Reuse the engine bins
	// around this hive, without maintaining per-hive injury lists.
	Nearby(member,parent.Center_Coord().As_Cell(),data.radius+1,[&](TechnoClass& candidate){
		if (candidate.SpawnParent==parent.Fetch_ID() && candidate.TarCom &&
			candidate.TarCom->Is_Techno() && candidate.House==member.House) {
			const auto bit=1ull<<(candidate.SpawnSlot&SlotMask);
			if (!(seen&bit)) {
				seen|=bit;
				assigned[used++]=candidate.TarCom->Fetch_ID();
			}
		}
		if (candidate.Strength>=candidate.Techno_Type_Class()->MaxStrength ||
			!member.House->Is_Ally(candidate.House) ||
			parent.Planar_Distance(&candidate)>data.radius*CELL_LEPTON) return false;
		const double h=(data.flags&YR_PATROL_LOWEST) ? candidate.HealthRatio : 0.;
		const int d=member.Planar_Distance(&candidate);
		const Patient item{&candidate,h,d,candidate.Fetch_ID()};
		auto* pos=std::lower_bound(shortlist,shortlist+count,item,less);
		if (pos==shortlist+64 || (pos!=shortlist+count && pos->unit==&candidate)) return false;
		const int which=member.What_Weapon_Should_I_Use(&candidate);
		if (which<0 || !member.Is_Valid_Weapon_Index(which) || !healer(which)) return false;
		const int error=member.GetFireErrorWithoutRange(&candidate,which);
		if (error!=FIRE_OK && error!=FIRE_REARM) return false;
		if (count<64) ++count;
		std::move_backward(pos,shortlist+count-1,shortlist+count);
		*pos=item;
		return false;
	});
	if (!count) return false;
	auto* best=shortlist[0].unit;
	if (count>1 && used) {
		std::sort(assigned,assigned+used);
		for (int i=0;i<count;++i) {
			if (std::binary_search(assigned,assigned+used,shortlist[i].id)) continue;
			best=shortlist[i].unit;
			break;
		}
	}
	if (member.TarCom!=best) member.Assign_Target(best);
	if (member.CurrentMission!=MISSION_ATTACK) member.QueueMission(MISSION_ATTACK,false);
	return true;
}
bool MemberTick(TechnoClass& member)
{
	auto* parent=Parent(member);
	auto* plan=parent && parent->IsActive && parent->Strength>0 ? Find(*parent) : nullptr;
	if (!plan) return Withdraw(member,(member.SpawnSlot&RemoveWithParent)!=0);
	const auto& data=plan->data;
	const int index=member.SpawnSlot&SlotMask;
	const bool rider=(member.SpawnSlot&InitialMember)!=0;
	if (rider ? data.kind!=YR_SPAWN_SQUAD : (unsigned(index)>=data.count || plan->slots[index]!=member.Techno_Type_Class()))
		return Withdraw(member,false);
	if (member.House!=parent->House) {
		if (data.kind==YR_SPAWN_HUB && !(data.flags&(YR_SPAWN_DETACH|YR_SPAWN_DESTROY))) {
			if (parent->House) member.Captured(parent->House,true);
			return false;
		}
		if (data.kind==YR_SPAWN_SQUAD) {
			MemberRemoved(member);
			member.SpawnParent=member.SpawnSlot=-1;
			return false;
		}
		return Withdraw(member,(data.flags&YR_SPAWN_DESTROY)!=0);
	}
	if (data.kind==YR_SPAWN_HUB) {
		if (parent->CurrentMission==MISSION_DECONSTRUCTION) return Withdraw(member,true);
		auto& visual=hubVisuals[parent];
		visual.id=parent->Fetch_ID();
		visual.children[index]=member.Fetch_ID()+1;
		return false;
	}
	if (parent->IsInLimbo || (rider && member.IsInTransport)) return false;
	if (SquadLostPower(*parent,data)) return Withdraw(member,true);
	if (data.kind==YR_SPAWN_PATROL && !Online(*parent) && !(data.flags&YR_SPAWN_KEEP)) {
		parent->SpawnMask&=~(1ull<<index);
		return Withdraw(member,true);
	}
	if (!(data.flags&YR_SPAWN_CONTROL) || !member.Is_Foot() || member.Is_Immobilized() ||
		member.MissionQueue!=MISSION_NONE || (unsigned(Frame)+unsigned(member.Fetch_ID()))%15) return false;
	const int distance=member.Planar_Distance(parent);
	if (data.kind==YR_SPAWN_SQUAD) {
		if (member.CurrentMission==MISSION_ENTER || member.CurrentMission==MISSION_CAPTURE) return false;
		const auto* cfg=Traits(member.Techno_Type_Class()->Name());
		const unsigned flags=cfg ? cfg->flags : 0;
		const int radius=cfg ? std::clamp(cfg->follow_cells,0,512) : 3;
		if (!(flags&YR_SQUAD_LOCAL_TARGET) && parent->TarCom && parent->TarCom!=&member &&
			member.Is_Weapon_Equipped()) {
			if (member.TarCom!=parent->TarCom) member.Assign_Target(parent->TarCom);
			if (!(flags&YR_SQUAD_LOCAL_MISSION) && member.CurrentMission!=MISSION_ATTACK)
				member.QueueMission(MISSION_ATTACK,false);
			return false;
		}
		if (flags&YR_SQUAD_LOCAL_GOAL) return false;
		AbstractClass* goal=nullptr;
		if (parent->Is_Foot() && parent->CurrentMission==MISSION_MOVE)
			goal=static_cast<FootClass*>(parent)->NavCom;
		if (!goal && (flags&YR_SQUAD_CIRCLE) && radius>0) {
			int x{},y{};
			circle((unsigned(Frame)/15+index*64/data.count)&63,64,16,x,y);
			const Cell pos=parent->Center_Coord().As_Cell()+Cell(x*radius/16,-y*radius/16);
			if (Map.In_Radar(pos)) goal=&Map[pos];
		}
		if (!goal && distance>radius*CELL_LEPTON) goal=parent->Get_Cell_Ptr();
		if (goal && goal!=&member && static_cast<FootClass&>(member).NavCom!=goal) {
			member.Assign_Destination(goal,true);
			if (!(flags&YR_SQUAD_LOCAL_MISSION)) member.QueueMission(MISSION_MOVE,false);
		}
		return false;
	}
	if (distance>data.chase*CELL_LEPTON) {
		member.Assign_Target(nullptr);
		auto* destination=parent->Get_Cell_Ptr();
		if (destination && static_cast<FootClass&>(member).NavCom!=destination) {
			member.Assign_Destination(destination,true);
			member.QueueMission(MISSION_MOVE,false);
		}
	} else if (data.kind==YR_SPAWN_PATROL && distance<=data.radius*CELL_LEPTON &&
			!RepairPatrol(member,*parent,data) && member.CurrentMission==MISSION_GUARD)
		member.QueueMission(MISSION_GUARD_AREA,false);
	return false;
}
void MoveHubBlockers(const BuildingTypeClass& type,HouseClass* owner,Cell at)
{
    // On failed slot retries only, visit its footprint and native cell chains.
    // Deduplicate multi-cell occupiers; never query the global unit pools.
    std::set<TechnoClass*> moved;
    for (auto* p=type.Occupy_List(true);p && *p!=REFRESH_EOL;++p) {
        const auto cell=at+*p;
        if (!Map.In_Radar(cell)) continue;
        for (auto* object=Map[cell].Cell_Occupier();object;) {
            auto* next=object->Next;
            const bool mobile=object->Fetch_RTTI()==RTTI_UNIT || object->Fetch_RTTI()==RTTI_INFANTRY;
            if (mobile) {
                auto& unit=*static_cast<TechnoClass*>(object);
                if (HubGeometry::Scatter(unit.House==owner,unit.IsActive && unit.Strength>0,
                    unit.IsInLimbo,true,unit.Can_Scatter()) && moved.insert(&unit).second)
                    unit.Scatter(COORD_NONE,true,false);
            }
            object=next;
        }
    }
}
Cell HubSeed(TechnoClass& parent,const Plan& plan,unsigned slot,bool& exact)
{
    const auto& type=*static_cast<const BuildingTypeClass*>(plan.slots[slot]);
    Cell seed=parent.Center_Coord().As_Cell()-Cell(type.Width()/2,type.Height(true)/2);
    const auto* layout=plan.source && plan.source->Fetch_RTTI()==RTTI_BUILDINGTYPE
        ? UpgradeWork::HubLayout(static_cast<const BuildingTypeClass*>(plan.source)) : nullptr;
    const auto saved=hubSites.find(&parent);
    if (saved!=hubSites.end() && slot<saved->second.count && plan.source &&
        saved->second.source==plan.source->Fetch_Heap_ID()) {
        const auto& sites=saved->second;
        exact=(sites.first&(uint64_t(1)<<slot))!=0;
        return parent.PositionCoord.As_Cell()+Cell(sites.x[slot],sites.y[slot]);
    }
    if (layout && (layout->offsets&(uint64_t(1)<<slot)))
        return parent.PositionCoord.As_Cell()+Cell(layout->x[slot],layout->y[slot]);
    int x{},y{};
    if (!circle(int(slot),int(plan.data.count),layout && layout->radius[slot] ? layout->radius[slot] : plan.data.radius,x,y))
        return CELL_NONE;
    return seed+Cell(x,-y);
}
Cell HubLocation(TechnoClass& parent,const Plan& plan,unsigned slot,Cell seed,bool exact,bool scatter)
{
    const auto& type=*static_cast<const BuildingTypeClass*>(plan.slots[slot]);
    const auto* cfg=Traits(plan.source ? plan.source->Name() : parent.Techno_Type_Class()->Name());
    const int range=exact ? 0 : cfg ? std::clamp(cfg->search_cells,0,16) : 4;
    int x{},y{};
    const bool found=HubGeometry::Nearest(range,[&](int dx,int dy) {
        const auto at=seed+Cell(dx,dy);
        return Map.In_Radar(at) && type.Legal_Placement(at,parent.House);
    },x,y);
    if (found) return seed+Cell(x,y);
    if (scatter) MoveHubBlockers(type,parent.House,seed);
    return CELL_NONE;
}
// Same native creation, nearby cell and placement gates as delivery SWs.
// Failures retain the pending slot and never consume a gift round.
bool Place(TechnoClass& parent,const Plan& plan,unsigned slot,const YR_UnitGiftV1* reward=nullptr,
	TechnoClass** placed=nullptr)
{
	const bool emptyOnly=reward && reward->empty_only;
	const auto* type=plan.slots[slot];
	const auto& data=plan.data;
	const auto* b=type->Fetch_RTTI()==RTTI_BUILDINGTYPE ? static_cast<const BuildingTypeClass*>(type) : nullptr;
	const bool air=type->Fetch_RTTI()==RTTI_AIRCRAFTTYPE;
	const auto speed=air || (b && type->Speed!=SPEED_FLOAT) ? SPEED_TRACK : type->Speed;
	const auto zone=b || air ? MZONE_NORMAL : type->MZone;
	const Point2D dims=b ? Point2D(b->Width(),b->Height(true)) : Point2D(1,1);
	const bool transform=reward && (data.flags&YR_GIFT_TRANSFORM);
	const Coord origin=reward && (data.flags&YR_GIFT_REAL) ? parent.Render_Coord() : parent.Center_Coord();
	Cell seed=origin.As_Cell()-Cell(dims.X/2,dims.Y/2);
	if (data.kind==YR_SPAWN_GIFT && data.radius>0) {
		Cell candidate=seed+Cell(Random_Pick(-data.radius,data.radius),0);
		candidate.Y+=Random_Pick(-data.radius,data.radius);
		if (Map.In_Radar(candidate) && (!emptyOnly || !Map[candidate].Cell_Occupier())) seed=candidate;
	}
	bool exact=false;
	if (data.kind==YR_SPAWN_HUB) {
		if (slot>=64) return false;
		seed=HubSeed(parent,plan,slot,exact);
	}
	if (!Map.In_Radar(seed)) return false;
	auto loc=data.kind==YR_SPAWN_HUB ? HubLocation(parent,plan,slot,seed,exact,true) :
		Map.Nearby_Location(seed,speed,-1,zone,false,dims,true,false,false,false,CELL_NONE,false,
		b && speed!=SPEED_FLOAT);
	if (loc==CELL_NONE || !Map.In_Radar(loc) || (b && !b->Legal_Placement(loc,parent.House))) return false;
	if (data.kind==YR_SPAWN_HUB) {
		const auto* cfg=Traits(plan.source ? plan.source->Name() : parent.Techno_Type_Class()->Name());
		const int range=cfg ? std::clamp(cfg->search_cells,0,16) : 4;
		const int dx=int(loc.X)-seed.X,dy=int(loc.Y)-seed.Y;
		if (dx*dx+dy*dy>range*range) return false;
	}
	if (emptyOnly && Map[loc].Cell_Occupier()) return false;
	Coord position=Map[loc].Center_Coord();
	if (type->Fetch_RTTI()==RTTI_INFANTRYTYPE) position=Map[loc].Closest_Free_Spot(position);
	if (position==COORD_NONE) return false;
	auto* created=static_cast<TechnoClass*>(type->Create_One_Of(parent.House));
	if (!created) return false;
	created->SpawnRounds=-1; // a generated member cannot recursively found another roster
	if (reward) {
		if (type->MaxStrength>0)
			created->Strength=created->EstimatedHealth=gift_health(type->MaxStrength,parent.Strength,
				parent.Techno_Type_Class()->MaxStrength,(data.flags&YR_GIFT_HP)!=0,
				reward->health_number,reward->health_fraction);
		if ((data.flags&YR_GIFT_EXPERIENCE) && type->IsTrainable) created->Veterancy=parent.Veterancy;
		if ((data.flags&YR_GIFT_AMMO) && type->MaxAmmo>0)
			created->Ammo=parent.Techno_Type_Class()->MaxAmmo>0 ? std::clamp(parent.Ammo,0,type->MaxAmmo) : 0;
		if (data.flags&YR_GIFT_REARM) created->Arm=int(parent.Arm);
	}
	MissionType task=b ? MISSION_GUARD : MISSION_GUARD_AREA;
	const auto forced=data.flags&(YR_GIFT_GUARD|YR_GIFT_AREA|YR_GIFT_HUNT|YR_GIFT_SLEEP);
	if (reward) {
		if (forced==YR_GIFT_GUARD) task=MISSION_GUARD;
		else if (forced==YR_GIFT_AREA) task=MISSION_GUARD_AREA;
		else if (forced==YR_GIFT_HUNT && !b) task=MISSION_HUNT;
		else if (forced==YR_GIFT_SLEEP) task=MISSION_SLEEP;
		else if (!forced && !b && (parent.CurrentMission==MISSION_GUARD ||
			parent.CurrentMission==MISSION_GUARD_AREA || parent.CurrentMission==MISSION_HUNT ||
			parent.CurrentMission==MISSION_SLEEP)) task=parent.CurrentMission;
	}
	created->QueueMission(task,false);
	if (!created->Unlimbo(position,transform ? parent.PrimaryFacing.Current().As_Dir256() : DIR_N)) {
		created->Delete_Me();
		return false;
	}
	if (transform) {
		created->Group=parent.Group;
		if (parent.Is_Foot() && created->Is_Foot()) {
			auto* team=static_cast<FootClass&>(parent).Team;
			if (team) team->Add(static_cast<FootClass*>(created));
		}
	}
	if (placed) *placed=created;
	if (data.kind!=YR_SPAWN_GIFT) {
		created->SpawnParent=parent.Fetch_ID();
		if (data.kind==YR_SPAWN_SQUAD) {
			created->SquadNext=parent.SquadHead;
			parent.SquadHead=created->Fetch_ID();
		}
		created->SpawnSlot=int(slot) | (data.flags&YR_SPAWN_REMOVE ? RemoveWithParent : 0);
		if (data.kind==YR_SPAWN_HUB) hubVisuals[&parent].children[slot]=created->Fetch_ID()+1;
	} else if ((data.flags&YR_GIFT_TARGET) && parent.TarCom && parent.TarCom!=&parent &&
			parent.TarCom!=created && created->Is_Weapon_Equipped()) {
		const int which=created->What_Weapon_Should_I_Use(parent.TarCom);
		if (which>=0 && created->Is_Valid_Weapon_Index(which)) {
			const int error=created->GetFireErrorWithoutRange(parent.TarCom,which);
			if (error==FIRE_OK || error==FIRE_REARM) {
				created->Assign_Target(parent.TarCom);
				if (!forced) created->QueueMission(MISSION_ATTACK,false);
			}
		}
	}
	return true;
}
static void InheritPassengers(TechnoClass& source,TechnoClass& child)
{
	if (!source.Is_Foot() || !child.Is_Foot() || !source.TClass || !child.TClass ||
		!source.Cargo.How_Many() || child.House!=source.House) return;
	using YR::Common::Combat::Engine::Identity;
	const Identity box(&source),gift(&child);
	auto valid=[&] { return box.Matches(&source) && gift.Matches(&child) &&
		source.TClass && child.TClass && child.IsActive && child.Strength>0 && child.House==source.House; };
	auto& old=static_cast<FootClass&>(source);
	auto& receiver=static_cast<FootClass&>(child);
	// Admission can differ for each passenger, and a later gift may accept
	// one rejected here. Keep rejected passengers aboard their current host.
	// Native detach/attach update the occupancy and passenger effect indexes.
	int remaining=source.Cargo.How_Many();
	for (auto* p=source.Cargo.Attached_Object();p && remaining-->0;) {
		auto* next=p->Next && p->Next->Is_Foot() ? static_cast<FootClass*>(p->Next) : nullptr;
		const Identity passenger(p),following(next);
		const bool sling=source.Fetch_RTTI()==RTTI_UNIT && static_cast<UnitClass&>(source).LiftedUnit==p->Fetch_ID();
		if (!sling && p->IsActive && p->Strength>0 && p->Transporter==&source && p->TClass &&
			Counters::HasRoom(child,p)) {
			if (source.TClass->OpenTopped) source.ExitedOpenTopped(p);
			if (!valid() || !passenger.Matches(p)) return;
			if (!p->IsActive || p->Strength<=0 || p->Transporter!=&source) return;
			if (source.TClass->Gunner) old.RemoveGunner(p);
			if (!valid() || !passenger.Matches(p)) return;
			if (!p->IsActive || p->Strength<=0 || p->Transporter!=&source || !Counters::HasRoom(child,p)) return;
			source.Cargo.Detach(p);
			// Roster changes can synchronously trigger an effect or transfer.
			if (!passenger.Matches(p) || !p->IsActive || p->Strength<=0 || p->Transporter!=&source) return;
			if (!valid() || !Counters::HasRoom(child,p)) {
				if (box.Matches(&source) && source.TClass && source.IsActive) {
					source.Cargo.Attach(p);
					if (!box.Matches(&source) || !passenger.Matches(p) || p->Transporter!=&source || !source.TClass) return;
					if (source.TClass->OpenTopped) source.EnteredOpenTopped(p);
					if (source.TClass->Gunner) old.ReceiveGunner(p);
				}
				return;
			}
			p->Transporter=&child;
			const bool gunner=child.TClass->Gunner && !child.Cargo.How_Many();
			child.Cargo.Attach(p);
			if (!valid() || !passenger.Matches(p) || p->Transporter!=&child) return;
			if (child.TClass->OpenTopped) child.EnteredOpenTopped(p);
			if (!valid() || !passenger.Matches(p)) return;
			if (p->Transporter!=&child) return;
			if (gunner) receiver.ReceiveGunner(p);
			if (!valid() || !passenger.Matches(p)) return;
		}
		if (next && !following.Matches(next)) return;
		p=next;
	}
}
bool GiftTick(TechnoClass& actor,bool dying=false)
{
	const auto* type=actor.Techno_Type_Class();
	const int level=actor.Veterancy.Is_Elite() && gifts[1].contains(type) ? 1 : 0;
	const auto it=gifts[level].find(type);
	if (it==gifts[level].end() || !Resolve(it->second)) return false;
	const auto& gift=it->second;
	const auto& data=gift.data;
	const auto& cfg=gift.rules;
	if (bool(data.flags&YR_GIFT_DEATH)!=dying) return false;
	if ((data.flags&YR_GIFT_MARKED) && !GiftMarked(actor)) return false;
	if (data.maximum>=0 && actor.SpawnRounds>=data.maximum) return false;
	// A root never needs a membership index. Its saved SpawnSlot is the
	// gift countdown, independent of the roster's replacement deadline.
	if (!dying) {
		if (actor.SpawnSlot<0) actor.SpawnSlot=cfg.latest ? Random_Pick(cfg.earliest,cfg.latest) : data.delay;
		else if (actor.SpawnSlot>0) --actor.SpawnSlot;
		if (actor.SpawnSlot>0 || (data.health>0 && actor.HealthRatio>data.health)) return false;
	} else actor.SpawnRounds=-1; // protect the death callback from nested damage
	bool produced=false;
	const YR::Common::Combat::Engine::Identity box(&actor);
	const unsigned count=cfg.draws ? unsigned(cfg.draws) : data.count;
	// One draw per configured gift at expiry. A precomputed CDF avoids
	// rebuilding a weight table for every box and every copy.
	for (unsigned i=0;i<count;++i) {
		unsigned slot=i;
		if (cfg.draws) {
			const double ticket=Random_Double(0.,1.);
			slot=unsigned(std::upper_bound(cfg.cumulative,cfg.cumulative+data.count-1,ticket)-cfg.cumulative);
		}
		if (cfg.chance[slot]<=0. || (cfg.chance[slot]<1. && Random_Double(0.,1.)>=cfg.chance[slot])) continue;
		TechnoClass* child{};
		if (!Place(actor,gift,slot,&cfg,&child)) continue;
		const YR::Common::Combat::Engine::Identity placed(child);
		const auto alive=[&] { return placed.Matches(child) && child->IsActive && child->Strength>0; };
		if (data.flags&YR_GIFT_PASSENGERS) InheritPassengers(actor,*child);
		if (!box.Matches(&actor)) return true;
		if (!alive()) { produced=true; continue; }
		if (const auto* effects=gift.effects) {
			if (!produced && effects->inherit && (dying || (data.flags&YR_SPAWN_REMOVE))) {
				CommandTransfer(actor,*child);
				if (!box.Matches(&actor)) return true;
				if (!alive()) { produced=true; continue; }
				TransferGiftObservations(actor,*child);
				if (!box.Matches(&actor)) return true;
				if (!alive()) { produced=true; continue; }
			}
			// Configured lists only at successful placement. Both providers
			// share each probability roll, even when only one knows this ID.
			for (unsigned j=0;j<effects->remove_count;++j) {
				RemoveObservation(*child,effects->remove[j]);
				if (!box.Matches(&actor)) return true;
				if (!alive()) break;
				RemovePhobosEffect(*child,effects->remove[j]);
				if (!box.Matches(&actor)) return true;
				if (!alive()) break;
			}
			if (!alive()) { produced=true; continue; }
			for (unsigned j=0;j<effects->add_count;++j) {
				const auto chance=effects->chance[j];
				if (chance<=0. || (chance<1. && Random_Double(0.,1.)>=chance)) continue;
				ApplyObservation(*child,effects->add[j]);
				if (!box.Matches(&actor)) return true;
				if (!alive()) break;
				ApplyPhobosEffect(*child,effects->add[j],0,&actor);
				// Event 606 may retire either end during attachment.
				if (!box.Matches(&actor)) return true;
				if (!alive()) break;
			}
		}
		produced=true;
	}
	if (dying) return false;
	if (produced && actor.SpawnRounds<INT_MAX) ++actor.SpawnRounds;
	if (produced && (data.flags&YR_SPAWN_REMOVE)) {
		if ((data.flags&YR_GIFT_EXPLODE) && Rule && Rule->C4Warhead) {
			// The destruction hook may be re-entered synchronously. Consume
			// the box before native damage and never dereference it afterwards.
			actor.SpawnRounds=-1;
			int damage=actor.Strength;
			actor.Take_Damage(damage,0,Rule->C4Warhead,nullptr,true,false,nullptr);
			return true;
		}
		return Withdraw(actor,true);
	}
	actor.SpawnSlot=cfg.latest ? Random_Pick(cfg.earliest,cfg.latest) : (std::max)(1,data.delay);
	return false;
}
}

bool MatchesGiftMark(const TechnoTypeClass* type,const char* name) {
	if (!type || !name || !*name || strnlen(name,64)>=64) return false;
	const auto it=gifts[0].find(type);
	if (it!=gifts[0].end()) return it->second.marks.contains(name);
	const auto elite=gifts[1].find(type);
	return elite!=gifts[1].end() && elite->second.marks.contains(name);
}
// Building::Load restores deadlines before BeginRules rebinds the INI.
// Only scenario teardown owns bulk removal of these instance records.
#include "hub_planning.inc"
void DrawHubs(HubStatus status,HubLink link)
{
    if (!RulesActive() || !PlayerPtr || (!status && !link)) return;
    // Drawing visits only registered hubs and their <=64 configured slots.
    // Only visible missing slots search locally, at most once per retry interval.
    for (auto& [key,visual]:hubVisuals) {
        auto* raw=visual.id<0 ? nullptr : TargetTracker[visual.id];
        if (raw!=key || !raw || !raw->Is_Techno()) continue;
        auto& host=*static_cast<TechnoClass*>(raw);
        if (!host.IsActive || host.IsInLimbo || host.Strength<=0 || host.House!=PlayerPtr ||
            host.CurrentMission==MISSION_DECONSTRUCTION || host.CurrentMission==MISSION_CONSTRUCTION ||
            host.MissionQueue==MISSION_DECONSTRUCTION || Map.Is_Fogged(host.Center_Coord()) ||
            !Map.In_Radar(host.PositionCoord.As_Cell()) || Map[host.PositionCoord.As_Cell()].Is_Shrouded()) continue;
        auto* plan=Find(host);
        if (!plan || plan->data.kind!=YR_SPAWN_HUB) continue;
        auto display=plan->display;
        const auto timers=hubTimers.find(&host);
        const auto totals=hubRespawnTotals.find(&host);
        for (unsigned slot=0;slot<plan->data.count;++slot) {
            const uint64_t bit=uint64_t(1)<<slot;
            if (host.SpawnMask&bit) {
                auto* child=LinkedMember(host,visual.children[slot]-1);
                if (link && child && child->IsActive && !child->IsInLimbo && child->Strength>0 &&
                    child->House==PlayerPtr && (host.IsSelected || child->IsSelected) &&
                    !Map.Is_Fogged(child->Center_Coord()) && Map.In_Radar(child->PositionCoord.As_Cell()) &&
                    !Map[child->PositionCoord.As_Cell()].Is_Shrouded()) link(host,*child,plan->display);
                continue;
            }
            if (!status || host.SpawnDelay<0) continue;
            bool exact=false;
            const auto seed=HubSeed(host,*plan,slot,exact);
            if (!Map.In_Radar(seed) || Map[seed].Is_Shrouded() || Map.Is_Fogged(Map[seed].Center_Coord())) continue;
            if (!visual.refresh[slot] || Frame>=visual.refresh[slot]) {
                const auto at=HubLocation(host,*plan,slot,seed,exact,false);
                visual.preview[slot]=at==CELL_NONE ? seed : at;
                visual.clear=(visual.clear&~bit)|(at==CELL_NONE ? 0 : bit);
                visual.refresh[slot]=Frame+(std::max)(1,plan->data.retry);
            }
            const auto at=visual.preview[slot];
            if (!Map.In_Radar(at) || Map[at].Is_Shrouded() || Map.Is_Fogged(Map[at].Center_Coord())) continue;
            const int64_t left=timers!=hubTimers.end() && (timers->second.waiting&bit)
                ? (std::max)(int64_t(0),timers->second.deadline[slot]-Frame) : 0;
            display.offset_x=plan->display.offset_x;
            display.offset_y=plan->display.offset_y;
            if (const auto override=hubBarOffsets.find(plan->slots[slot]);override!=hubBarOffsets.end()) {
                display.offset_x=override->second.x;
                display.offset_y=override->second.y;
            }
            status(*static_cast<const BuildingTypeClass*>(plan->slots[slot]),at,
                (visual.clear&bit)!=0,left,totals!=hubRespawnTotals.end() && (totals->second.slots&bit)
                    ? totals->second.total[slot] : plan->data.respawn,display);
        }
    }
}
void ClearHubTimers() { slingIndex.Clear(); hubTimers.clear(); hubRespawnTotals.clear(); hubSites.clear(); hubVisuals.clear(); ClearDraft(); ClearDeployMarkers(); }
void ResetTypes() {
	ClearDraft();
	slingIndex.Clear();
	initialLifts.clear();
	slingOptions.clear(); slingWeapons.clear();
	Sea::Reset();
	feedback[0].clear(); feedback[1].clear();
	squadTypes.clear(); plans.clear(); gifts[0].clear(); gifts[1].clear(); names.clear();
	hubBarOffsets.clear();
}
void TransferFeedback(TechnoClass& unit,bool receive)
{
	const auto& rules=feedback[receive];
	if (rules.empty()) return;
	const auto row=rules.find(unit.Techno_Type_Class());
	if (row==rules.end()) return;
	const auto where=unit.Center_Coord();
	const auto fx=row->second;
	if (fx.sound>=0) VocClass::PlayAt(fx.sound,where);
	if (unsigned(fx.animation)<unsigned(AnimTypes.Count()) && AnimTypes[fx.animation])
		if (auto* a=new AnimClass(AnimTypes[fx.animation],where)) a->Owner=unit.House;
}
// Snapshot only the selected squad, never all units. Selection callbacks
// may delete or transfer members, so revalidate each ID before dispatch.
SlingOptions Sling(const UnitClass& carrier)
{
	if (!slingOptions.empty() && RulesActive()) {
		auto i=slingOptions.find(carrier.Class);
		if (i!=slingOptions.end()) return i->second;
	}
	return {};
}
static const SlingOptions* Suspended(const TechnoClass& unit)
{
	if (unit.Fetch_RTTI()!=RTTI_UNIT || !unit.Transporter ||
		unit.Transporter->Fetch_RTTI()!=RTTI_UNIT || !RulesActive()) return nullptr;
	const auto* host=static_cast<const UnitClass*>(static_cast<const TechnoClass*>(unit.Transporter));
	if (!Transport::ExternalPayload(unit.Fetch_ID(),host->LiftedUnit,true,true,true)) return nullptr;
	const auto found=slingOptions.find(unit.TClass);
	static constexpr SlingOptions defaults{};
	return found==slingOptions.end() ? &defaults : &found->second;
}
bool IsPayload(const TechnoClass& unit) { return Suspended(unit)!=nullptr; }
bool HasIndexedPayloads() { return !slingIndex.Empty(); }
void ForgetPayloadIndex(int carrier) { if (!slingIndex.Empty()) slingIndex.Erase(carrier); }
const std::vector<int>& PayloadBin(int bin) { return slingIndex.At(bin); }
void RefreshPayloadIndex(const UnitClass& carrier)
{
	const auto offset=Sling(carrier);
	if (carrier.LiftedUnit<0 || (!offset.forward && !offset.lateral)) {
		ForgetPayloadIndex(carrier.Fetch_ID());
		return;
	}
	const auto pos=SlingPosition(carrier);
	slingIndex.Set(carrier.Fetch_ID(),Transport::SlingBin(pos.X,pos.Y));
}
void RebuildPayloadIndex()
{
	slingIndex.Clear();
	if (slingOptions.empty() || !RulesActive()) return;
	// Once after successful reference restoration: saved links require all loaded units;
	// rebuilding avoids persistent fields and any carrier scan during explosions.
	for (int i=0;i<::Units.Count();++i)
		if (const auto* unit=::Units[i];unit && unit->LiftedUnit>=0) RefreshPayloadIndex(*unit);
}
bool PayloadDamageImmune(const TechnoClass& unit,int damage)
{
	if (damage<=0) return false;
	const auto* rule=Suspended(unit);
	if (!rule) return false;
	const auto& host=*static_cast<const UnitClass*>(static_cast<const TechnoClass*>(unit.Transporter));
	return Transport::PayloadDamageBlocked(damage,rule->shield,Sling(host).shield);
}
void DetachDeadPayload(UnitClass& unit)
{
	if (!unit.Transporter || unit.Transporter->Fetch_RTTI()!=RTTI_UNIT) return;
	auto& host=*static_cast<UnitClass*>(static_cast<TechnoClass*>(unit.Transporter));
	// Revoke ownership before native death effects can reenter carrier destruction.
	if (!Transport::ClaimPayloadDeath(unit.Fetch_ID(),host.LiftedUnit)) return;
	ForgetPayloadIndex(host.Fetch_ID());
	host.VerifiedLanding=false;
	host.Cargo.Detach(&unit);
	if (unit.InOpenToppedTransport) host.ExitedOpenTopped(&unit);
	unit.Transporter=nullptr;
	unit.IsInTransport=false;
}
bool UsesCabinRules(const TechnoClass& unit)
{
	return Transport::CabinRules(unit.InOpenToppedTransport,IsPayload(unit));
}
bool PayloadFireAllowed(const TechnoClass& unit)
{
	const auto* rule=Suspended(unit);
	if (!rule) return true;
	const auto& host=*static_cast<const UnitClass*>(static_cast<const TechnoClass*>(unit.Transporter));
	return rule->slot>=0 && Transport::PayloadFlag(rule->armed,Sling(host).armed);
}
bool PayloadSyncTarget(const TechnoClass& unit)
{
	const auto* rule=Suspended(unit);
	if (!rule) return false;
	const auto& host=*static_cast<const UnitClass*>(static_cast<const TechnoClass*>(unit.Transporter));
	return Transport::PayloadFlag(rule->sync,Sling(host).sync);
}
int PayloadSlot(const TechnoClass& unit)
{
	const auto* options=Suspended(unit);
	return options ? options->slot : -1;
}
const WeaponDataStruct* PayloadWeapon(const TechnoClass& unit)
{
	if (slingWeapons.empty() || !Suspended(unit)) return nullptr;
	const auto slot=slingWeapons.find(unit.TClass);
	return slot==slingWeapons.end() ? nullptr : &slot->second;
}
void ArmPayload(UnitClass& carrier,UnitClass& payload)
{
	payload.Set_Coord(carrier.PositionCoord);
	carrier.EnteredOpenTopped(&payload);
	RefreshPayloadIndex(carrier);
}
void UpdatePayload(UnitClass& carrier)
{
	RefreshPayloadIndex(carrier);
	auto* node=TargetTracker.Find_Index(carrier.LiftedUnit);
	auto* obj=node ? node->Data : nullptr;
	if (!obj || obj->Fetch_ID()!=carrier.LiftedUnit || obj->Fetch_RTTI()!=RTTI_UNIT) return;
	auto& cargo=*static_cast<UnitClass*>(obj);
	const auto* rule=Suspended(cargo);
	if (!rule || cargo.Transporter!=&carrier) return;
	// Restore only this payload after reference fixup; native logic owns firing and ROF.
	if (!cargo.InOpenToppedTransport) carrier.EnteredOpenTopped(&cargo);
	if (cargo.PositionCoord!=carrier.PositionCoord) cargo.Set_Coord(carrier.PositionCoord);
	if (PayloadSyncTarget(cargo) && cargo.TarCom!=carrier.TarCom)
		cargo.Assign_Target(carrier.TarCom);
}
void InitialLift(TechnoClass& host)
{
	if (initialLifts.empty() || host.Fetch_RTTI()!=RTTI_UNIT || !host.House || !RulesActive()) return;
	auto& carrier=static_cast<UnitClass&>(host);
	auto it=initialLifts.find(carrier.Class);
	if (it==initialLifts.end() || carrier.LiftedUnit>=0 || !carrier.Class->BalloonHover ||
		!IsEqualCLSID(carrier.Class->Locomotor,CLSID_JumpjetLocomotion)) return;
	const auto payload=names.find(it->second);
	if (payload==names.end() || payload->second==carrier.Class) return;
	const auto* type=payload->second;
	const bool external=type->Fetch_RTTI()==RTTI_UNITTYPE;
	if (!external && (type->Fetch_RTTI()!=RTTI_INFANTRYTYPE ||
		!carrier.Class->Has_Room(host.Cargo,type))) return;
	const auto* policy=Traits(carrier.Class->Name());
	if (!policy || (external && !static_cast<const UnitTypeClass*>(type)->Can_Be_Lifted(
		policy->lift_limit<0 ? -1 : policy->lift_limit,false))) return;
	// Set the guard before creating cargo. A reentrant map entry cannot
	// duplicate the payload or recursively generate other carryalls.
	host.InitialPayloadApplied=true;
	auto* cargo=static_cast<FootClass*>(type->Create_One_Of(host.House));
	if (!cargo) return;
	cargo->InitialPayloadApplied=true;
	cargo->Limbo();
	cargo->IsInPlayfield=true;
	cargo->IsInTransport=true;
	cargo->Transporter=&host;
	if (external) carrier.LiftedUnit=cargo->Fetch_ID();
	else {
		InitialRider(host,*cargo,host.Cargo.How_Many());
		if (carrier.Class->OpenTopped) host.EnteredOpenTopped(cargo);
	}
	host.Cargo.Attach(cargo);
	if (external) ArmPayload(carrier,*static_cast<UnitClass*>(cargo));
}
void InitialRider(TechnoClass& host,TechnoClass& rider,int ordinal)
{
	if (plans.empty() || unsigned(ordinal)>=64 || !RulesActive() || rider.SpawnParent>=0 ||
		host.House!=rider.House || host.Fetch_RTTI()!=RTTI_UNIT) return;
	auto* plan=Find(host);
	if (!plan || plan->data.kind!=YR_SPAWN_SQUAD || !(plan->data.flags&YR_SQUAD_SELECT)) return;
	rider.SpawnParent=host.Fetch_ID();
	rider.SpawnSlot=InitialMember|ordinal;
	rider.SquadNext=host.SquadHead;
	host.SquadHead=rider.Fetch_ID();
}
static void RemoveMember(TechnoClass& member,int* knownLink);
void OwnerChanged(TechnoClass& actor)
{
	if (plans.empty() || !RulesActive()) return;
	if (actor.SpawnParent<0) {
		auto* plan=Find(actor);
		if (!plan || plan->data.kind!=YR_SPAWN_SQUAD) return;
		const YR::Common::Combat::Engine::Identity root(&actor);
		if (actor.SquadMarker) actor.SquadMarker->Owner=actor.House;
		// Ownership events visit only this roster (at most 128 entries).
		// No global index or per-frame scan is needed to release old members.
		int* link=&actor.SquadHead;
		for (int left=RosterLimit;*link>=0 && left;--left) {
			auto* member=LinkedMember(actor,*link);
			if (!member) break;
			if (member->House==actor.House) { link=&member->SquadNext; continue; }
			const YR::Common::Combat::Engine::Identity entry(member);
			RemoveMember(*member,link);
			if (!root.Matches(&actor) || !entry.Matches(member)) return;
			member->SpawnParent=member->SpawnSlot=-1;
		}
		return;
	}
	auto* leader=Parent(actor);
	if (!leader || leader->House==actor.House) return;
	auto* plan=Find(*leader);
	if (plan && plan->data.kind==YR_SPAWN_SQUAD && !(plan->data.flags&YR_SPAWN_DESTROY)) {
		MemberRemoved(actor);
		actor.SpawnParent=actor.SpawnSlot=-1;
	}
}
static int SquadRoster(TechnoClass& root,int (&ids)[RosterLimit])
{
	int count=0;
	for (int id=root.SquadHead,left=RosterLimit;id>=0 && left;--left) {
		auto* member=LinkedMember(root,id);
		if (!member) break;
		if (member->House==root.House && member->Strength>0 && member->IsActive) ids[count++]=id;
		id=member->SquadNext;
	}
	return count;
}
void SelectSquad(TechnoClass& actor)
{
	static bool selecting=false;
	if (selecting || !RulesActive() || !actor.House || !actor.House->Is_Player_Control()) return;
	auto* root=actor.SpawnParent>=0 ? Parent(actor) : &actor;
	if (!root || root->House!=actor.House || root->SquadHead<0) return;
	auto* plan=Find(*root);
	if (!plan || !(plan->data.flags&YR_SQUAD_SELECT)) return;
	const int rootId=root->Fetch_ID();
	int ids[RosterLimit];
	const int count=SquadRoster(*root,ids);
	selecting=true;
	auto select=[](TechnoClass& u) {
		if (!u.IsSelected && !u.IsInLimbo && u.CanBeSelectedNow()) u.Select();
	};
	select(*root);
	for (int i=0;i<count && TargetTracker[rootId]==root;++i) {
		auto* member=LinkedMember(*root,ids[i]);
		if (member && member->House==root->House) select(*member);
	}
	selecting=false;
}
static void Succeed(TechnoClass& leader)
{
	auto* plan=Find(leader);
	if (!plan || leader.SpawnDelay==Disbanded || !(plan->data.flags&YR_SQUAD_SUCCESSOR) ||
		(plan->data.flags&YR_SPAWN_REMOVE)) return;
	int ids[RosterLimit];
	const int count=SquadRoster(leader,ids);
	// Generated members are prepended after initial cargo. Only those
	// outside transports can become the squad leader.
	int eligible[64],n=0;
	for (int i=0;i<count && n<64;++i) {
		auto* u=LinkedMember(leader,ids[i]);
		if (u && Transport::CanSucceed(u->SpawnSlot,u->IsInLimbo,u->IsInTransport)) eligible[n++]=ids[i];
	}
	if (!n) return;
	auto* heir=LinkedMember(leader,eligible[Random_Pick(0,n-1)]);
	if (!heir) return;
	heir->SquadPlan=leader.SquadPlan>=0 ? leader.SquadPlan : SquadKey(*leader.TClass);
	heir->SpawnParent=heir->SpawnSlot=heir->SquadNext=-1;
	heir->SpawnMask=leader.SpawnMask;
	heir->SpawnDelay=leader.SpawnDelay;
	heir->SquadHead=-1;
	for (int i=count-1;i>=0;--i) {
		auto* member=LinkedMember(leader,ids[i]);
		if (!member) continue;
		member->SpawnParent=heir->Fetch_ID();
		member->SquadNext=heir->SquadHead;
		heir->SquadHead=ids[i];
	}
	leader.SquadHead=-1;
}
void OnDestroyed(TechnoClass& actor)
{
	if (actor.SquadHead>=0 && RulesActive()) Succeed(actor);
	if ((gifts[0].empty() && gifts[1].empty()) || !RulesActive() || actor.SpawnRounds<0 ||
		actor.SpawnParent>=0 || !actor.House || !actor.IsActive || actor.IsInLimbo) return;
	GiftTick(actor,true);
}
void IndexType(const TechnoTypeClass& type,const YR_SidebarConfigV2& config)
{
	const auto* api=Units::Policy();
	if (!api || !api->spawn) return;
	hubBarOffsets.erase(&type);
	if (config.read && type.Fetch_RTTI()==RTTI_BUILDINGTYPE) {
		char text[96]{};
		const bool found=config.read(config.context,YR_INI_MAP,type.Name(),"DefenseHub.RespawnBar.Offset",text,sizeof text) ||
			config.read(config.context,YR_INI_RULES,type.Name(),"DefenseHub.RespawnBar.Offset",text,sizeof text);
		if (found && memchr(text,0,sizeof text)) {
			if (auto* comma=strchr(text,',')) {
				auto number=[](const char* first,const char* last,int& out) {
					while (first<last && (*first==' ' || *first=='\t')) ++first;
					while (last>first && (last[-1]==' ' || last[-1]=='\t')) --last;
					if (first<last && *first=='+') ++first;
					int value{};
					const auto result=std::from_chars(first,last,value);
					if (result.ec!=std::errc{} || result.ptr!=last) return false;
					out=std::clamp(value,-4096,4096); return true;
				};
				HubBarOffset offset;
				if (number(text,comma,offset.x) && number(comma+1,text+strlen(text),offset.y))
					hubBarOffsets.emplace(&type,offset);
			}
		}
	}
	const auto* trait=api->traits ? api->traits(type.Name(),sizeof(YR_UnitTraitsV1)) : nullptr;
	Sea::Bind(type,config,trait && (trait->flags&YR_DIVE_ENABLE) ? trait->dive_depth : -1);
	if (config.read && type.Fetch_RTTI()==RTTI_UNITTYPE) {
		char raw[128]{};
		auto read=[&](const char* key) {
			raw[0]=0;
			const bool found=config.read(config.context,YR_INI_MAP,type.Name(),key,raw,sizeof raw) ||
				config.read(config.context,YR_INI_RULES,type.Name(),key,raw,sizeof raw);
			raw[sizeof raw-1]=0;
			return found && *raw;
		};
		auto flag=[&](const char* key,signed char SlingOptions::*field) {
			if (!read(key)) return;
			if (!_stricmp(raw,"yes") || !_stricmp(raw,"true") || !strcmp(raw,"1")) slingOptions[&type].*field=1;
			else if (!_stricmp(raw,"no") || !_stricmp(raw,"false") || !strcmp(raw,"0")) slingOptions[&type].*field=0;
		};
		flag("Carryall.CargoFire",&SlingOptions::armed);
		flag("Carryall.SyncTarget",&SlingOptions::sync);
		if (read("Carryall.CargoFireWeapon")) {
			int number=-1;
			const auto* end=raw+strlen(raw);
			const auto parsed=std::from_chars(raw,end,number);
			if (parsed.ec==std::errc{} && parsed.ptr==end) {
				const auto* slot=unsigned(number)<TechnoTypeClass::MAX_WEAPONS ? type.GetWeapon(number) : nullptr;
				slingOptions[&type].slot=slot && slot->Weapon ? number : -1;
			} else {
				const int id=int(WeaponTypeClass::From_Name(raw));
				if (unsigned(id)<unsigned(Weapons.Count()) && Weapons[id]) {
					auto& def=slingWeapons[&type];
					if (auto* primary=type.GetWeapon(0)) def=*primary;
					def.Weapon=Weapons[id];
				} else slingOptions[&type].slot=-1;
			}
		}
		char shield[16]{};
		const char* key="Carryall.PayloadInvulnerable";
		if (config.read(config.context,YR_INI_MAP,type.Name(),key,shield,sizeof shield) ||
			config.read(config.context,YR_INI_RULES,type.Name(),key,shield,sizeof shield)) {
			shield[sizeof shield-1]=0;
			if (!_stricmp(shield,"yes") || !_stricmp(shield,"true") || !strcmp(shield,"1")) slingOptions[&type].shield=1;
			else if (!_stricmp(shield,"no") || !_stricmp(shield,"false") || !strcmp(shield,"0")) slingOptions[&type].shield=0;
		}
	}
	if (trait && config.read) {
		auto bind=[&](bool receive,const char* anim,const char* sound) {
			char text[128]{};
			auto read=[&](const char* key) {
				text[0]=0;
				if (!config.read(config.context,YR_INI_MAP,type.Name(),key,text,sizeof(text)))
					config.read(config.context,YR_INI_RULES,type.Name(),key,text,sizeof(text));
				text[sizeof(text)-1]=0;
				return *text && _stricmp(text,"none") && _stricmp(text,"<none>");
			};
			Feedback fx;
			if (read(anim)) fx.animation=int(AnimTypeClass::From_Name(text));
			if (read(sound)) fx.sound=VocClass::FindIndex(text);
			if (fx.animation>=0 || fx.sound>=0) feedback[receive][&type]=fx;
		};
		if (trait->flags&YR_LIFT_ENABLE) {
			char id[128]{};
			auto read=[&](const char* key) {
				id[0]=0;
				const bool exists=config.read(config.context,YR_INI_MAP,type.Name(),key,id,sizeof id) ||
					config.read(config.context,YR_INI_RULES,type.Name(),key,id,sizeof id);
				id[sizeof(id)-1]=0;
				return exists;
			};
			auto& options=slingOptions[&type];
			if (read("Carryall.Offset"))
				Transport::ParseFLH(id,options.forward,options.lateral,options.height);
			if (read("Carryall.VerifiedDrop"))
				options.verified=!_stricmp(id,"yes") || !_stricmp(id,"true") || !strcmp(id,"1");
			if (read("Carryall.DestroyOnCarrierDeath"))
				options.destroy=_stricmp(id,"no") && _stricmp(id,"false") && strcmp(id,"0");
			id[0]=0;
			if (!config.read(config.context,YR_INI_MAP,type.Name(),"Carryall.InitialPayload",id,sizeof id))
				config.read(config.context,YR_INI_RULES,type.Name(),"Carryall.InitialPayload",id,sizeof id);
			id[127]=0;
			if (*id && _stricmp(id,"none") && _stricmp(id,"<none>")) initialLifts.emplace(&type,id);
		}
		if (trait->flags&YR_CONTROL_SEND) bind(false,"MindControl.Transfer.SendAnim","MindControl.Transfer.SendSound");
		if (trait->flags&YR_CONTROL_RECEIVE) bind(true,"MindControl.Transfer.Anim","MindControl.Transfer.Sound");
	}
	names.emplace(type.Name(),&type);
	if (api->gift) {
		for (int level=0;level<2;++level) {
			const auto* gate=reinterpret_cast<const YR_UnitGiftGateV1*>(
				api->gift(type.Name(),level,sizeof(YR_UnitGiftGateV1)));
			const auto* extra=gate ? &gate->effects : reinterpret_cast<const YR_UnitGiftEffectsV1*>(
				api->gift(type.Name(),level,sizeof(YR_UnitGiftEffectsV1)));
			const auto* cfg=extra ? &extra->base : api->gift(type.Name(),level,sizeof(YR_UnitGiftV1));
			if (!cfg || cfg->plan.kind!=YR_SPAWN_GIFT || !cfg->plan.count || cfg->plan.count>64 ||
				unsigned(cfg->draws)>64 || cfg->earliest<0 || cfg->earliest>cfg->latest || cfg->latest==INT_MAX ||
				cfg->plan.delay<0 || unsigned(cfg->plan.radius)>40 || cfg->health_number<0 ||
				!(cfg->health_fraction>=0. && cfg->health_fraction<=1.)) continue;
			bool valid=true;
			if (extra) {
				if (extra->inherit>1 || extra->remove_count>64 || extra->add_count>64) continue;
				for (unsigned j=0;j<extra->remove_count;++j)
					if (!*extra->remove[j] || !memchr(extra->remove[j],0,64)) valid=false;
				for (unsigned j=0;j<extra->add_count;++j)
					if (!*extra->add[j] || !memchr(extra->add[j],0,64) ||
						!(extra->chance[j]>=0. && extra->chance[j]<=1.)) valid=false;
			}
			for (unsigned j=0;j<cfg->plan.count;++j) {
				const auto probability=cfg->chance[j],weight=cfg->cumulative[j];
				if (!(probability>=0. && probability<=1.) || !(weight>=0. && weight<=1.) ||
					(j && weight<cfg->cumulative[j-1])) {valid=false;break;}
			}
			if (!valid) continue;
			if (cfg->plan.flags&YR_GIFT_MARKED) {
				if (!gate || !gate->mark_count || gate->mark_count>64) continue;
				for (unsigned j=0;j<gate->mark_count;++j)
					if (!*gate->marks[j] || !memchr(gate->marks[j],0,64)) valid=false;
				if (!valid) continue;
			}
			auto& gift=gifts[level][&type];
			if (cfg->plan.flags&YR_GIFT_MARKED)
				for (unsigned j=0;j<gate->mark_count;++j) gift.marks.emplace(gate->marks[j]);
			gift.effects=extra;
			gift.rules=*cfg;
			gift.data=cfg->plan;
		}
	}
	const auto* spec=api->spawn(type.Name(),sizeof(YR_UnitSpawnV1));
	if (!spec || !spec->count || spec->count>64 || !spec->kind || spec->kind>=YR_SPAWN_GIFT ||
		spec->radius<0 || spec->radius>40 || spec->chase<0 || spec->chase>40 ||
		spec->delay<0 || spec->retry<1 || spec->respawn< -1) return;
	auto& bound=plans.try_emplace(&type,Plan{*spec}).first->second;
	bound.source=&type;
	if (const auto* display=api->spawn(type.Name(),sizeof(YR_UnitSpawnDisplayV1)))
		bound.display=*reinterpret_cast<const YR_UnitSpawnDisplayV1*>(display);
	bound.display.offset_x=std::clamp(bound.display.offset_x,-4096,4096);
	bound.display.offset_y=std::clamp(bound.display.offset_y,-4096,4096);
	bound.display.thickness=std::clamp(bound.display.thickness,1,32);
	bound.display.height=std::clamp(bound.display.height,-1,1024);
	bound.display.peak=std::clamp(bound.display.peak,5,95);
	if (spec->kind==YR_SPAWN_SQUAD && config.read) {
		char id[128]{};
		const char* key="Squad.LeaderAnim";
		if (config.read(config.context,YR_INI_MAP,type.Name(),key,id,sizeof id) ||
			config.read(config.context,YR_INI_RULES,type.Name(),key,id,sizeof id)) {
			id[sizeof id-1]=0;
			if (*id && _stricmp(id,"none") && _stricmp(id,"<none>")) bound.marker=int(AnimTypeClass::From_Name(id));
		}
	}
	if ((spec->kind==YR_SPAWN_SQUAD && (spec->flags&YR_SQUAD_SUCCESSOR)) || spec->kind==YR_SPAWN_HUB)
		squadTypes.emplace(SquadKey(type),&type);
}
void ForgetHub(const BuildingClass& host)
{
	if (draft.host==&host || draft.pending==host.Fetch_ID()) ClearDraft();
	if (!hubSites.empty()) hubSites.erase(&host);
	if (!hubTimers.empty()) hubTimers.erase(&host);
	hubRespawnTotals.erase(&host);
	hubVisuals.erase(&host);
}
long SaveHub(const BuildingClass& host,IStream* s)
{
	auto it=hubTimers.find(&host);
	uint64_t mask=it==hubTimers.end() ? 0 : it->second.waiting;
	ULONG bytes{};
	auto saved=hubSites.find(&host);
	const uint8_t present=saved!=hubSites.end();
	if (!s || s->Write(&present,sizeof present,&bytes)!=S_OK || bytes!=sizeof present ||
		(present && (s->Write(&saved->second,sizeof(HubSites),&bytes)!=S_OK || bytes!=sizeof(HubSites))) ||
		s->Write(&mask,sizeof mask,&bytes)!=S_OK || bytes!=sizeof mask) return STG_E_WRITEFAULT;
	// Persist only slots with outstanding timers. One bit per defined slot
	// gives deterministic order without iterating other buildings or slots.
	while (mask) {
		const auto& when=it->second.deadline[std::countr_zero(mask)];
		if (s->Write(&when,sizeof when,&bytes)!=S_OK || bytes!=sizeof when) return STG_E_WRITEFAULT;
		mask&=mask-1;
	}
	const auto totals=hubRespawnTotals.find(&host);
	mask=totals==hubRespawnTotals.end() ? 0 : totals->second.slots;
	if (s->Write(&mask,sizeof mask,&bytes)!=S_OK || bytes!=sizeof mask) return STG_E_WRITEFAULT;
	// Save only this hub's lost slots, including expired timers awaiting space.
	// Slot bits distinguish an immediate respawn's zero duration from no record.
	while (mask) {
		const auto& total=totals->second.total[std::countr_zero(mask)];
		if (s->Write(&total,sizeof total,&bytes)!=S_OK || bytes!=sizeof total) return STG_E_WRITEFAULT;
		mask&=mask-1;
	}
	return S_OK;
}
long LoadHub(const BuildingClass& host,IStream* s)
{
	ForgetHub(host);
	ULONG bytes{};
	uint64_t mask{};
	uint8_t present{};
	HubSites sites{};
	if (!s || s->Read(&present,sizeof present,&bytes)!=S_OK || bytes!=sizeof present || present>1)
		return STG_E_INVALIDHEADER;
	if (present) {
		if (s->Read(&sites,sizeof sites,&bytes)!=S_OK || bytes!=sizeof sites || unsigned(sites.source)>=unsigned(BuildingTypes.Count()) ||
			!sites.count || sites.count>64 || (sites.first&host.SpawnMask) ||
			(sites.first&~(~0ull>>(64-sites.count)))) return STG_E_INVALIDHEADER;
		// Validate exactly the restored, committed offsets once before publication.
		for (unsigned i=0;i<sites.count;++i)
			if (std::abs(int(sites.x[i]))>64 || std::abs(int(sites.y[i]))>64) return STG_E_INVALIDHEADER;
	}
	if (s->Read(&mask,sizeof mask,&bytes)!=S_OK || bytes!=sizeof mask ||
		(mask&(host.SpawnMask|sites.first))) return STG_E_INVALIDHEADER;
	HubTimers value{};
	value.waiting=mask;
	while (mask) {
		auto& when=value.deadline[std::countr_zero(mask)];
		if (s->Read(&when,sizeof when,&bytes)!=S_OK || bytes!=sizeof when ||
			when<0 || when>int64_t(INT_MAX)*2) return STG_E_INVALIDHEADER;
		mask&=mask-1;
	}
	HubRespawnTotals totals{};
	if (s->Read(&totals.slots,sizeof totals.slots,&bytes)!=S_OK || bytes!=sizeof totals.slots ||
		(totals.slots&(host.SpawnMask|sites.first)) || (value.waiting&~totals.slots)) return STG_E_INVALIDHEADER;
	mask=totals.slots;
	while (mask) {
		auto& total=totals.total[std::countr_zero(mask)];
		if (s->Read(&total,sizeof total,&bytes)!=S_OK || bytes!=sizeof total || total<0) return STG_E_INVALIDHEADER;
		mask&=mask-1;
	}
	try {
		if (value.waiting) hubTimers.emplace(&host,value);
		if (totals.slots) hubRespawnTotals.emplace(&host,totals);
		if (present) hubSites.emplace(&host,sites);
	} catch (...) { ForgetHub(host); return E_OUTOFMEMORY; }
	return S_OK;
}
void UpgradeHub(BuildingClass& host)
{
	// A producer has one saved roster. A native roster or a successor
	// always wins over an upgrade. Only installation/removal inspects the
	// three host slots, avoiding per-frame upgrade searches.
	if (plans.empty() || !RulesActive() || !host.Class || host.SpawnParent>=0 ||
		host.SpawnRounds<0 || plans.contains(host.Class)) return;
	if (host.SquadPlan>=0) {
		auto* old=Find(host);
		if (!old || old->data.kind!=YR_SPAWN_HUB) return;
		for (auto* type:host.Upgrades)
			if (type && type==old->source) return;
		host.SquadPlan=-1;
		ForgetHub(host);
		host.SpawnMask=0;
		host.SpawnDelay=-1;
		return;
	}
	for (auto* type:host.Upgrades) {
		if (!type) continue;
		auto it=plans.find(type);
		if (it==plans.end() || it->second.data.kind!=YR_SPAWN_HUB || !Resolve(it->second)) continue;
		host.SquadPlan=SquadKey(*type);
		host.SpawnDelay=-1;
		break;
	}
}
void MemberRemoved(TechnoClass& member) { RemoveMember(member,nullptr); }
static void RemoveMember(TechnoClass& member,int* knownLink)
{
	if (plans.empty() || !RulesActive()) return;
	auto* parent=Parent(member);
	if (parent && parent->SquadHead>=0) Unlink(*parent,member,knownLink);
	auto* plan=parent ? Find(*parent) : nullptr;
	if (!plan || parent->SpawnDelay==Disbanded || (member.SpawnSlot&InitialMember)) return;
	const unsigned index=unsigned(member.SpawnSlot)&SlotMask;
	if (index>=plan->data.count) return;
	int delay=plan->data.respawn;
	if (plan->data.kind==YR_SPAWN_HUB &&
		(member.CurrentMission==MISSION_DECONSTRUCTION || member.MissionQueue==MISSION_DECONSTRUCTION)) {
		if (auto* cfg=Traits(plan->source ? plan->source->Name() : parent->Techno_Type_Class()->Name()); cfg && cfg->sale_delay>=0)
			delay=cfg->sale_delay;
	} else if (plan->data.kind==YR_SPAWN_SQUAD) {
		if (auto* cfg=Traits(plan->slots[index]->Name()); cfg && cfg->replace_delay>=-1)
			delay=cfg->replace_delay;
	}
	if (delay<0) return;
	if (plan->data.kind==YR_SPAWN_HUB) {
		if (auto* type=Traits(plan->slots[index]->Name());type && (type->flags&YR_HUB_NO_RESPAWN)) return;
		auto& visual=hubVisuals[parent];
		visual.id=parent->Fetch_ID();
		visual.refresh[index]=0;
		const auto bit=1ull<<index;
		auto& totals=hubRespawnTotals[parent];
		totals.slots|=bit;
		totals.total[index]=delay;
		const auto full=~0ull>>(64-plan->data.count);
		auto& timers=hubTimers[parent];
		timers.waiting|=bit;
		timers.deadline[index]=int64_t(Frame)+delay;
		if ((parent->SpawnMask&full)==full || delay<parent->SpawnDelay) parent->SpawnDelay=delay;
		parent->SpawnMask&=~bit;
		return;
	}
	parent->SpawnMask&=~(1ull<<(member.SpawnSlot&SlotMask));
	parent->SpawnDelay=delay;
}
bool SpawnTick(TechnoClass& actor)
{
	if ((plans.empty() && gifts[0].empty() && gifts[1].empty()) || !RulesActive() || !actor.IsActive || actor.IsInLimbo || !actor.House ||
		actor.Strength<=0 || actor.IsBeingWarpedOut()) return false;
	if (actor.SpawnParent>=0) return MemberTick(actor);
	if (actor.SpawnRounds<0 || actor.CurrentMission==MISSION_CONSTRUCTION ||
		actor.CurrentMission==MISSION_DECONSTRUCTION || actor.MissionQueue==MISSION_DECONSTRUCTION) return false;
	if ((!gifts[0].empty() || !gifts[1].empty()) && GiftTick(actor)) return true;
	if (plans.empty()) return false;
	auto* plan=Find(actor);
	if (!plan) return false;
	const auto& data=plan->data;
	if (data.kind==YR_SPAWN_HUB) hubVisuals[&actor].id=actor.Fetch_ID();
	if (SquadLostPower(actor,data)) return false;
	if (plan->marker>=0 && actor.SquadHead>=0 && !actor.SquadMarker &&
		plan->marker<AnimTypes.Count() && AnimTypes[plan->marker]) {
		if (auto* marker=new AnimClass(AnimTypes[plan->marker],actor.Center_Coord(),0,INT_MAX)) {
			marker->Owner=actor.House;
			marker->Attach_To(&actor);
			actor.SquadMarker=marker;
		}
	}
	const auto mask=~0ull>>(64-data.count);
	if ((actor.SpawnMask&mask)==mask ||
		((data.flags&YR_SPAWN_POWERED) && !Online(actor))) return false;
	if (actor.SpawnDelay<0) actor.SpawnDelay=data.kind==YR_SPAWN_HUB && hubSites.contains(&actor) ? 0 : data.delay;
	else if (actor.SpawnDelay>0) --actor.SpawnDelay;
	if (actor.SpawnDelay>0 || (data.health>0 && actor.HealthRatio>data.health)) return false;
	// Bit-scan only missing slots. A complete roster takes no search.
	auto pending=mask&~actor.SpawnMask;
	if (data.kind==YR_SPAWN_HUB && !hubTimers.empty()) {
		auto found=hubTimers.find(&actor);
		if (found!=hubTimers.end()) {
			auto& timers=found->second;
			int next=INT_MAX;
			// Only reconsider individual losses at the earliest deadline.
			// A second loss cannot postpone a slot already ready to respawn.
			for (auto bits=timers.waiting;bits;bits&=bits-1) {
				const unsigned slot=std::countr_zero(bits);
				const auto left=timers.deadline[slot]-Frame;
				if (left<=0) timers.waiting&=~(1ull<<slot);
				else if (left<next) next=int(left);
			}
			pending&=~timers.waiting;
			if (!timers.waiting) hubTimers.erase(found);
			if (!pending) { actor.SpawnDelay=next; return false; }
			actor.SpawnDelay=(std::min)(next,data.retry);
		} else actor.SpawnDelay=data.retry;
	} else actor.SpawnDelay=data.retry;
	while (pending) {
		const unsigned slot=std::countr_zero(pending);
		pending&=pending-1;
		if (!Place(actor,*plan,slot)) continue;
		actor.SpawnMask|=1ull<<slot;
		if (data.kind==YR_SPAWN_HUB) {
			if (auto totals=hubRespawnTotals.find(&actor);totals!=hubRespawnTotals.end()) {
				totals->second.slots&=~(1ull<<slot);
				if (!totals->second.slots) hubRespawnTotals.erase(totals);
			}
			if (!hubSites.empty()) {
				auto it=hubSites.find(&actor);
				if (it!=hubSites.end()) it->second.first&=~(1ull<<slot);
			}
		}
	}
	return false;
}
}
