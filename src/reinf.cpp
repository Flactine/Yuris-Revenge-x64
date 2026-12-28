// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#include "always.h"
#include "geometry.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/ares_drop.h"
#include "game/engine_combat.h"
#include "game/extensions/yrpp_b_native.h"
#include "game/extensions/heading.h"
#endif

#include "_map.h"
#include "aircraft.h"
#include "airctype.h"
#include "building.h"
#include "cell.h"
#include "foot.h"
#include "globals.h"
#include "airstrike.h"
#include "house.h"
#include "ilocos.h"
#include "incdec.h"
#include "infatype.h"
#include "infantry.h"
#include "inline.h"
#include "scenario.h"
#include "script.h"
#include "taskforc.h"
#include "team.h"
#include "teamtype.h"
#include "techno.h"
#include "techtype.h"
#include "unit.h"
#include "unittype.h"

// SYNTHETIC: GAMEMD 0x0065D6C0 SYMBOL
// _$E2
// SYNTHETIC: GAMEMD 0x0065D6F0 SYMBOL
// _$E5
// SYNTHETIC: GAMEMD 0x0065D710 SYMBOL
// _$E8
// SYNTHETIC: GAMEMD 0x0065D730 SYMBOL
// _$E11
// SYNTHETIC: GAMEMD 0x0065D750 SYMBOL
// _$E14
// SYNTHETIC: GAMEMD 0x0065D770 SYMBOL
// _$E17
// SYNTHETIC: GAMEMD 0x0065D790 SYMBOL
// _$E20
// SYNTHETIC: GAMEMD 0x0065D7D0 SYMBOL
// _$E23
// SYNTHETIC: GAMEMD 0x0065D800 SYMBOL
// _$E26
// SYNTHETIC: GAMEMD 0x0065D830 SYMBOL
// _$E29
// SYNTHETIC: GAMEMD 0x0065D860 SYMBOL
// _$E32
// SYNTHETIC: GAMEMD 0x0065D870 SYMBOL
// _$E35
// SYNTHETIC: GAMEMD 0x0065D890 SYMBOL
// _$E38
// SYNTHETIC: GAMEMD 0x0065D8B0 SYMBOL
// _$E41

class FootClass;
class TechnoClass;

// FUNCTION: GAMEMD 0x0065D8D0
bool FUN_0065D8D0(void)
{
	return false;
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
namespace {
// One synchronous creation. Only the team instance owns this new script;
// the TeamType and its script template remain available for a retry.
struct PendingReinforcement {
	TeamClass *team = nullptr;
	int slot = -1;
	int id = 0;

	TeamClass *Create(TeamTypeClass const *type, HouseClass *owner)
	{
		slot = Teams.Count();
		team = new TeamClass(type, owner);
		if (team) id = team->Fetch_ID();
		return team;
	}

	~PendingReinforcement()
	{
		// Do not touch a retired team, a replacement in its slot or a
		// partially placed group. No scan of the live team list.
		if (!team || slot >= Teams.Count() || Teams[slot] != team ||
			team->Fetch_ID() != id || !team->Is_Empty()) return;
		delete team->Script;
		team->Script = nullptr;
		if (!GameActive && team->Class) --team->Class->Number;
		delete team;
	}
};

// Only the unplaced suffix is still ours. Attach_Team may already have
// packed its new passengers. Unit destruction skips cargo in ScenarioInit.
void DiscardUnplaced(FootClass *head)
{
	using YR::Common::Combat::Engine::Identity;
	while (head) {
		auto *next = static_cast<FootClass *>(head->Next);
		const Identity following(next);
		head->Next = nullptr;
		if (head->Cargo.Is_Something_Attached()) {
			// Notify the host of one empty roster, not each intermediate state.
			const Identity holder(head);
			CargoClass discarded;
			head->Cargo.TransferTo(discarded);
			while (auto *rider = discarded.Detach_Object()) {
				rider->Transporter = nullptr;
				if (!GameActive && rider->Team) rider->Team->Remove(rider);
				delete rider;
			}
			if (!holder.Matches(head)) head = nullptr;
		}
		if (head && !GameActive && head->Team) head->Team->Remove(head);
		delete head;
		head = following.Matches(next) ? next : nullptr;
	}
}
}

static FootClass * _Create_Group(TeamTypeClass const * teamtype, AircraftTypeClass const **dropPlane, PendingReinforcement &pending);
#else
FootClass * _Create_Group(TeamTypeClass const * teamtype);
#endif
bool Create_Reinforcement(TeamTypeClass const * teamtype, FootClass * object, Cell const & cell, bool atwaypoint);
void __fastcall Remember_Radar_Event_Cell(Cell const & cell);

static bool _Pop_Group_Out_Of_Object(FootClass * group, TechnoClass * object, Cell origin)
{
	int quantity = 0;
	while (group != NULL) {
		TechnoClass * todo = group;
		group = (FootClass *)group->Next;
		todo->Next = NULL;
		switch (object->Fetch_RTTI()) {
			case RTTI_BUILDING:
				if (object->Exit_Object(todo, origin) != 2) {
					delete todo;
				} else {
					object->Transmit_Message(RADIO_OVER_OUT);
					++quantity;
				}
				break;
			case RTTI_UNIT:
			case RTTI_AIRCRAFT:
				object->Cargo.Attach((FootClass *)todo);
				todo->Hidden();
				object->QueueMission(MISSION_UNLOAD, false);
				++quantity;
				break;
			default:
				delete todo;
				break;
		}
	}
	return quantity != 0;
}

static bool _Consists_Only_Of_Infantry(FootClass const * first)
{
	while (first != NULL) {
		if (first->Fetch_RTTI() != RTTI_INFANTRY) {
			return false;
		}
		first = (FootClass const *)first->Next;
	}
	return true;
}

static TechnoClass * _Who_Can_Pop_Out_Of(Cell origin)
{
	CellClass * cellptr = &Map[origin];
	TechnoClass * candidate = NULL;
	for (int f = FACING_NONE; f < FACING_COUNT; f++) {
		CellClass * ptr = cellptr;
		if (f != FACING_NONE) {
			ptr = &ptr->Adjacent_Cell(FacingType(f));
		}
		BuildingClass * building = ptr->Cell_Building();
		if (building && building->Strength > 0 && building->FUN_00459CA0()) {
			candidate = building;
		}
	}
	return candidate;
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
namespace {
struct EntryHeight {
	int id,x,y,agl;
};
// One synchronous Unlimbo only. A nested placement restores the outer
// request, and an unrelated creation never consumes another plane's height.
thread_local EntryHeight entryHeight{};
struct EntryScope {
	EntryHeight previous=entryHeight;
	EntryScope() { entryHeight={}; ++ScenarioInit; }
	~EntryScope() { --ScenarioInit; entryHeight=previous; }
};
}
int GameExtensions::Battle::EntryAltitude(const TechnoClass& plane,int x,int y) noexcept
{
	if (entryHeight.agl<=0 || entryHeight.id!=plane.Fetch_ID() || x!=entryHeight.x ||
		y!=entryHeight.y) return 0;
	const int height=entryHeight.agl;
	entryHeight={};
	return height;
}
int GameExtensions::Battle::PlaceReinforcement(TechnoClass& plane,Cell dest)
{
	Coord location(dest);
	Dir256 facing=DIR_N;
	EntryScope scope;
	if (Enabled(YR_B_AIR_SPAWN) && plane.IsALoaner && plane.House && plane.Fetch_RTTI()==RTTI_AIRCRAFT) {
		AbstractClass* focus=plane.TarCom;
		if (!focus) focus=static_cast<AircraftClass&>(plane).NavCom;
		auto* type=static_cast<AircraftClass&>(plane).Class;
		if (type && !type->MissileSpawn && focus && dest!=CELL_NONE) {
			const auto center=focus->Center_Coord();
			YR_BPointV1 point{location.X,location.Y,location.Z};
			int height=0,dir=DIR_N;
			if (AirSpawn(*type,*plane.House,{center.X,center.Y,center.Z},point,dir,height)) {
				location=Coord(point.x,point.y,point.z);
				facing=Dir256(dir);
				entryHeight={plane.Fetch_ID(),location.X,location.Y,height};
			}
		}
	}
	return plane.Unlimbo(location,facing);
}
#endif
static inline int _Place_Reinforcement(TechnoClass * plane, Cell const & dest)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	return GameExtensions::Battle::PlaceReinforcement(*plane,dest);
#else
	ScenarioInit++;
	Coord location(dest);
	int placed = plane->Unlimbo(location, DIR_N);
	ScenarioInit--;
	return placed;
#endif
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
const AircraftTypeClass* GameExtensions::Battle::DropPlane(const TeamTypeClass& type,
    const HouseClass& owner,const AircraftTypeClass* fallback) noexcept
{
    if (!Enabled(YR_B_DROP_PLANE)) return fallback;
    auto e=Native(YR_B_DROP_PLANE,fallback ? fallback->Fetch_Heap_ID() : -1,&owner);
    e.type_index=type.Fetch_Heap_ID();
    e.data.drop.name=type.Name();
    const int index=Reduce(e,0,AircraftTypes.Count()-1);
    return unsigned(index)<unsigned(AircraftTypes.Count()) && AircraftTypes[index] ? AircraftTypes[index] : fallback;
}
static bool _Create_Paradrop(TeamTypeClass const * teamtype, FootClass * object, Cell origin,
    AircraftTypeClass const *ptype)
#else
static bool _Create_Paradrop(TeamTypeClass const * teamtype, FootClass * object, Cell origin)
#endif
{
	Cell dest;
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
	TechnoTypeClass const * ptype = AircraftTypes[AircraftTypeClass::From_Name("PDPLANE")];
#endif
	ScenarioInit++;
	AircraftClass * plane = (AircraftClass *)ptype->Create_One_Of(object->House);
	ScenarioInit--;
	if (plane) {
		plane->IsALoaner = true;
		if (teamtype->IsUseTransportOrigin) {
			dest = teamtype->Get_Transport_Origin();
		} else {
			int source = object->House->Control.Edge;
			if (source < 0 || source > 3) {
				source = object->House->FUN_0050DA80();
			}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			dest = GameExtensions::Battle::AirEdgeCell(ptype, *object->House, false, source, nullptr, origin);
#else
			dest = Map.Calculated_Cell((SourceType)source, CELL_NONE, CELL_NONE, SPEED_WINGED, true, MZONE_NORMAL);
#endif
		}
		plane->QueueMission(MISSION_PARADROP_APPROACH, false);
		plane->Assign_Destination(NULL, true);
		plane->Assign_Target(&Map[origin]);
		int placed = _Place_Reinforcement(plane, dest);
		if (placed) {
			plane->Passenger = true;
			plane->Cargo.Attach(object);
			plane->Commence();
			return true;
		} else {
			delete plane;
		}
	}
	return false;
}

// FUNCTION: GAMEMD 0x0065D8E0
bool __fastcall Do_Reinforcements(TeamTypeClass const * teamtype, WAYPOINT wp)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const bool drop_pod = teamtype && teamtype->IsDroppod;
	AircraftTypeClass const *dropPlane = nullptr;
	PendingReinforcement pending;
	FootClass *object = _Create_Group(teamtype, drop_pod ? &dropPlane : nullptr, pending);
	if (!object) return false;
	if (object->Team != pending.team) {
		DiscardUnplaced(object);
		return false;
	}
#else
	if (!teamtype || !teamtype->TaskForce->ClassCount) return false;
	if (teamtype->Script == NULL || teamtype->Script->MissionCount == 0) {
		TeamMissionClass mission(TMISSION_GUARD, 0);
		if (teamtype->Script == NULL) {
			((TeamTypeClass *)teamtype)->Script = new ScriptTypeClass(NULL);
		}
		ScriptTypeClass * script = teamtype->Script;
		int count = script->MissionCount;
		if (count < MAX_TEAM_MISSIONS) {
			script->MissionList[count] = mission;
			script->MissionCount++;
		}
	}
	bool drop_pod = false;
	if (teamtype->IsDroppod) {
		drop_pod = true;
	}
	FootClass * object = _Create_Group(teamtype);
#endif
	object->Team->IsDeleteTypeWhenDone = false;
	if (!object) return false;
	bool atwaypoint = wp != -1;
	Cell origin;
	if (atwaypoint) {
		origin = Scen->Get_Waypoint_Cell(wp);
	} else {
		origin = teamtype->Get_Origin();
	}
	if (!drop_pod && origin != CELL_NONE && _Consists_Only_Of_Infantry(object)) {
		TechnoClass * candidate = _Who_Can_Pop_Out_Of(origin);
		if (candidate != NULL) {
			return _Pop_Group_Out_Of_Object(object, candidate, origin);
		}
	}
	bool onmap = atwaypoint && Map.In_Local_Radar(origin, true);
	bool ok;
	if (!drop_pod) {
		ok = Create_Reinforcement(teamtype, object, origin, onmap);
	} else {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		ok = _Create_Paradrop(teamtype, object, origin, dropPlane);
		if (!ok) DiscardUnplaced(object);
#else
		ok = _Create_Paradrop(teamtype, object, origin);
#endif
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!ok) return false;
#endif
	if (ok && teamtype->Get_House() != NULL && teamtype->Get_House()->Is_Ally(PlayerPtr)) {
		Remember_Radar_Event_Cell(origin);
	}
	return true;
}

// FUNCTION: GAMEMD 0x0065DD30
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
static FootClass * _Create_Group(TeamTypeClass const * teamtype, AircraftTypeClass const **dropPlane, PendingReinforcement &pending)
{
	if (!teamtype || !teamtype->TaskForce) return nullptr;
	const auto &force = *teamtype->TaskForce;
	if (force.ClassCount <= 0 || force.ClassCount > MAX_TEAM_CLASSCOUNT) return nullptr;
	HouseClass *owner = teamtype->Get_House();
	if (!owner || owner->IsDefeated) return nullptr;
	if (dropPlane) {
		*dropPlane = GameExtensions::Battle::DropPlane(*teamtype,*owner,AresDrop::Plane(*owner));
		if (!*dropPlane) return nullptr;
	}

	// Validate before allocating a fallback script or team. Fold both transport
	// queries into the same bounded pass over this task force.
	bool has_air_transport = false;
	bool anynaval = false;
	for (int i = 0; i < force.ClassCount; ++i) {
		const auto *type = force.Members[i].Class;
		if (!type || (type->RTTI != RTTI_UNITTYPE && type->RTTI != RTTI_INFANTRYTYPE &&
			type->RTTI != RTTI_AIRCRAFTTYPE)) return nullptr;
		if (type->RTTI == RTTI_AIRCRAFTTYPE && type->MaxPassengers > 0) has_air_transport = true;
		if (type->Naval) anynaval = true;
	}

	auto *orders = teamtype->Script;
	if (!orders) {
		orders = new ScriptTypeClass(NULL);
		const_cast<TeamTypeClass *>(teamtype)->Script = orders;
	}
	if (orders->MissionCount < 0 || orders->MissionCount > MAX_TEAM_MISSIONS) return nullptr;
	if (orders->MissionCount == 0) {
		orders->MissionList[0] = TeamMissionClass(TMISSION_GUARD, 0);
		orders->MissionCount = 1;
	}
	TeamClass *team = pending.Create(teamtype, owner);
	if (!team) return nullptr;
#else
FootClass * _Create_Group(TeamTypeClass const * teamtype)
{
	TeamClass * team = new TeamClass(teamtype, teamtype->Get_House());
#endif
	if (team != NULL) {
		team->Force_Active();
	}

	bool hasunload = false;
	ScriptTypeClass * script = teamtype->Script;
	int count = script->MissionCount;
	for (int tm = 0; tm < count; tm++) {
		TeamMissionClass mission = script->MissionList[tm];
		if (mission.Mission == TMISSION_UNLOAD) {
			hasunload = true;
			break;
		}
	}

#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
	bool has_air_transport = team->Has_Air_Transport();

	bool anynaval = false;
	for (int i = 0; i < teamtype->TaskForce->ClassCount; i++) {
		if (teamtype->TaskForce->Members[i].Class->Naval) {
			anynaval = true;
			break;
		}
	}
#endif

	FootClass * transport = NULL;
	FootClass * object = NULL;
	for (int index = 0; index < teamtype->TaskForce->ClassCount; index++) {
		TechnoTypeClass const * tclass = teamtype->TaskForce->Members[index].Class;

		for (int sub = 0; sub < teamtype->TaskForce->Members[index].Quantity; sub++) {
			ScenarioInit++;
			FootClass * temp = (FootClass *)tclass->Create_One_Of(team->House);
			ScenarioInit--;

			if (temp != NULL) {
				if (tclass->Capacity > 0 && teamtype->IsFull) {
					temp->Storage.Increase_Amount(tclass->Capacity, 0);
				}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (tclass->IsTrainable)
#endif
				switch (teamtype->VeteranLevel) {
					case 0:
						temp->Veterancy.Set_Dumbass(true);
						break;
					case 2:
						temp->Veterancy.Set_Veteran(true);
						break;
					case 3:
						temp->Veterancy.Set_Elite(true);
						break;
				}

				if (team != NULL) {
					ScenarioInit++;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					const bool admitted = team->AddMember(temp, false);
					ScenarioInit--;
					if (!admitted || temp->Team != team) {
						// No ownership has passed to a transport or the map yet.
						DiscardUnplaced(temp);
						DiscardUnplaced(object);
						DiscardUnplaced(transport);
						return nullptr;
					}
#else
					team->AddMember(temp, false);
					ScenarioInit--;
#endif
					temp->IsInitiated = true;
				}

				if (tclass->Max_Passengers() > 0 && teamtype->IsFull) {
					if (has_air_transport) {
						if (temp->RTTI == RTTI_AIRCRAFT) goto transporter;
					} else {
						if (temp->RTTI == RTTI_UNIT) {
transporter:
							if (tclass->Naval || !anynaval) {
								temp->Next = transport;
								transport = temp;
								continue;
							}
						}
					}
				}

				temp->Next = object;
				object = temp;
			}
		}
	}

	if (transport != NULL && object != NULL && teamtype->IsFull) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		transport->Cargo.Attach_Team(*transport, object);
#else
		transport->Cargo.Attach(object);
#endif
		if (hasunload && transport->RTTI == RTTI_AIRCRAFT) {
			transport->IsALoaner = true;
		}
	}

	if (transport == NULL && object == NULL) {
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
		if (team != NULL) delete team;
#endif
		return NULL;
	}

	if (transport == NULL) {
		return object;
	}
	return transport;
}

// Can every object in the chain travel by tunnel?
inline bool _Can_Burrow(FootClass * object)
{
	while (object != NULL) {
		TechnoTypeClass const * tclass = object->Techno_Type_Class();
		if (tclass->Locomotor != CLSID_TunnelLocomotion) {
			return(false);
		}
		object = (FootClass *)object->Next;
	}
	return(true);
}

// FUNCTION: GAMEMD 0x0065E010
bool Create_Reinforcement(TeamTypeClass const * teamtype, FootClass * object, Cell const & xcell, bool atwaypoint)
{
	bool drop_pod = false;
	if (teamtype->IsDroppod) {
		drop_pod = true;
	}

	bool burrow = _Can_Burrow(object);

	FacingType eface = FACING_N;

	Cell cell = xcell;

	if (!drop_pod && !burrow && !atwaypoint) {
		SourceType source = teamtype->Get_House() ? teamtype->Get_House()->Control.Edge : SOURCE_NONE;
		if (source == SOURCE_NONE) {
			source = SOURCE_NORTH;
		}

		eface = (FacingType)(source << 1);
	} else {
		cell = Map.Nearby_Location(cell, object->Techno_Type_Class()->Speed);
	}

	Cell newcell = cell;

	FootClass * o = (FootClass *)object->Next;
	object->Next = NULL;
	bool okvoice = false;
	if (newcell != CELL_NONE) {
		while (newcell != CELL_NONE && object != NULL) {
			DirType desiredfacing(eface);
			if (object->RTTI == RTTI_AIRCRAFT) {
				desiredfacing = DirType(DirType(eface).As_Int() - DirType(FACING_135).As_Int() - 1).Snap_To_8();
			}

			ScenarioInit++;

			bool placed = false;

			if (drop_pod) {
				object->PositionCoord = newcell;
				object->Assign_Destination(&Map[newcell]);
				object->Locomotion->Move_To(newcell.As_Coord());
				object->UpdateSight(false, false, false, NULL, 0);
				Coord c = object->Position;
				Map.RevealArea3(c, 0, object->LastSightRange + 3, 0);
				placed = true;
			} else if (burrow) {
				Coord coord = Map[newcell].Cell_Coord() - Coord(0, 0, 400);
				placed = object->Unlimbo(coord, desiredfacing.As_Dir256());
				if (placed) {
					object->PositionCoord += Coord(0, 0, -CELL_LEPTON - object->Height);
					object->Assign_Destination(&Map[newcell]);
					object->Set_Speed(1);
					object->Locomotion->Move_To(newcell.As_Coord());
				}
			} else {
				placed = object->Unlimbo(Map[newcell].Cell_Coord(), desiredfacing.As_Dir256());
			}

			if (placed) {
				okvoice = true;

				if (object->RTTI != RTTI_AIRCRAFT) {
					object->QueueMission(MISSION_GUARD, false);
					object->Commence();
				}

				if (drop_pod) {
					FacingType adj;
					for (adj = FACING_N; adj < FACING_COUNT; adj++) {
						Cell trycell = Cell(newcell + AdjacentCell[(int)adj & 7]);
						if (Map.In_Radar(trycell)) {
							newcell = trycell;
							break;
						}
					}
					if (adj >= FACING_COUNT) {
						newcell = CELL_NONE;
					}
				}

			} else {
				FacingType adj;
				for (adj = FACING_N; adj < FACING_COUNT; adj++) {
					Cell trycell = Cell(newcell + AdjacentCell[(int)adj & 7]);
					if (!Map.In_Radar(trycell) && object->Can_Enter_Cell(&Map[trycell], adj) == MOVE_OK) {
						newcell = trycell;
						break;
					}
				}

				if (adj >= FACING_COUNT) {
					newcell = CELL_NONE;
				} else if (newcell != CELL_NONE) {
					ScenarioInit--;
					continue;
				}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				// Keep the current head until the entire unplaced suffix is released.
				ScenarioInit--;
				break;
#else
				delete object;
#endif
			}

			ScenarioInit--;

			object = o;
			if (object != NULL) {
				o = (FootClass *)(ObjectClass *)object->Next;
				object->Next = NULL;
			}
		}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	}
	if (object) {
		object->Next = o;
		DiscardUnplaced(object);
	}
#else
	} else if (object != NULL) {
		delete object;
	}

	if (o != NULL) {
		while (o != NULL) {
			FootClass * old = o;
			o = (FootClass *)(ObjectClass *)o->Next;
			old->Next = 0;

			delete old;
		}
	}
#endif

	return(okvoice);
}

// FUNCTION: GAMEMD 0x0065E650
bool Create_Special_Reinforcement(HouseClass * house, TechnoTypeClass const * type, TechnoTypeClass const * another, TeamMissionType mission, int argument)
{
	return false;
}



#if defined(YR_MODERN_BUILD) && defined(_WIN64)
bool AresDrop::Send(HouseClass &owner, AbstractClass &target, bool american)
{
	return Send(owner, target, Plane(owner), Resolve(owner, american));
}

bool AresDrop::Send(HouseClass &owner, AbstractClass &target, AircraftTypeClass const *plane, Manifest const &manifest)
{
	if (!plane || !manifest.Size()) return false;
	++ScenarioInit;
	auto *obj = static_cast<AircraftClass *>(plane->Create_One_Of(&owner));
	--ScenarioInit;
	if (!obj) return false;
	obj->IsALoaner = true;
	int edge = owner.Control.Edge;
	if (edge < 0 || edge > 3) edge = owner.FUN_0050DA80();
	Cell entry = GameExtensions::Battle::AirEdgeCell(plane, owner, false, edge, &target, CELL_NONE);
	AbstractClass* destination=&target;
	GameExtensions::Heading::Route(*obj,0,1,entry,destination);
	obj->QueueMission(MISSION_PARADROP_APPROACH, false);
	obj->Assign_Target(destination);
	if (!_Place_Reinforcement(obj, entry) || !manifest.LoadCargo(owner, obj->Cargo)) {
		delete obj;
		return false;
	}
	obj->Passenger = true;
	obj->Commence();
	return true;
}
#endif
// FUNCTION: GAMEMD 0x0065E660
int __fastcall Create_Paradrop_Planes(HouseClass * house, int air, int number, MissionType mission, AbstractClass * tarcom, AbstractClass * navcom, int passenger, int passengers)
{
	int sub;
	TechnoTypeClass const * type = (TechnoTypeClass *)AircraftTypes[air];

	for (sub = 0; sub < number; sub++) {
		ScenarioInit++;
		TechnoClass * obj = (TechnoClass *)type->Create_One_Of(house);
		ScenarioInit--;
		if (!obj) return sub;

		obj->IsALoaner = true;

		int edge = house->Control.Edge;
		if (edge < 0 || edge > 3) edge = house->FUN_0050DA80();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		Cell newcell = GameExtensions::Battle::AirEdgeCell(AircraftTypes[air], *house, false, edge, tarcom ? tarcom : navcom, CELL_NONE);
#else
		Cell newcell = Map.Calculated_Cell((SourceType)edge, CELL_NONE, CELL_NONE, SPEED_WINGED, true, MZONE_NORMAL);
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (mission==MISSION_PARADROP_APPROACH)
			GameExtensions::Heading::Route(*static_cast<AircraftClass*>(obj),sub,number,newcell,tarcom);
#endif
		obj->QueueMission(mission, false);
		if (navcom != NULL) {
			obj->Assign_Destination(navcom, true);
		}
		if (tarcom != NULL) {
			obj->Assign_Target(tarcom);
		}

		int placed = _Place_Reinforcement(obj, newcell);
		if (!placed) {
			if (obj) delete obj;
			return sub - 1;
		}

		if (obj->RTTI == RTTI_AIRCRAFT && passenger != -1 && passengers != 0) {
			((AircraftClass *)obj)->Passenger = true;
			InfantryTypeClass * itype = InfantryTypes[passenger];
			if (itype != NULL) {
				int remaining = passengers;
				do {
					ObjectClass * inf = itype->Create_One_Of(house);
					if (inf) {
						inf->Limbo();
						obj->Cargo.Attach((FootClass *)inf);
					}
				} while (--remaining != 0);
			}
		}
		obj->Commence();
	}
	return sub;
}

// FUNCTION: GAMEMD 0x0065E850
int __fastcall Create_Airstrike_Planes(HouseClass * house, int air, int number, MissionType mission, AbstractClass * tarcom, AbstractClass * navcom, int passenger, int passengers, AirstrikeClass * sender)
{
	TechnoTypeClass const * type = (TechnoTypeClass *)AircraftTypes[air];

	int edge = house->Control.Edge;
	if (edge < 0 || edge > 3) edge = house->FUN_0050DA80();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	Cell edgecell = GameExtensions::Battle::AirEdgeCell(AircraftTypes[air], *house, false, edge, tarcom ? tarcom : navcom, CELL_NONE);
#else
	Cell edgecell = Map.Calculated_Cell((SourceType)edge, CELL_NONE, CELL_NONE, SPEED_WINGED, true, MZONE_NORMAL);
#endif

	int sub;
	for (sub = 0; sub < number; sub++) {
		ScenarioInit++;
		TechnoClass * obj = (TechnoClass *)type->Create_One_Of(house);
		ScenarioInit--;
		if (!obj) break;

		obj->Airstrike = sender;
		obj->IsALoaner = true;
		FootClass * foot = (obj->AbstractFlags & 4) ? (FootClass *)obj : NULL;
		if (sender != NULL && foot != NULL) {
			foot->Member = sender->FirstObject;
			sender->FirstObject = foot;
		}

		Cell newcell = Map.Nearby_Location(edgecell, SPEED_WINGED, -1, MZONE_NORMAL, false, Point2D(1, 1), false, false, false, true, Cell(0, 0), false, false);

		obj->QueueMission(mission, false);
		if (navcom != NULL) {
			obj->Assign_Destination(navcom, true);
		}
		if (tarcom != NULL) {
			obj->Assign_Target(tarcom);
		}

		int placed = _Place_Reinforcement(obj, newcell);
		if (!placed) {
			if (obj) delete obj;
			return sub - 1;
		}

		if (obj->RTTI == RTTI_AIRCRAFT && passenger != -1 && passengers != 0) {
			((AircraftClass *)obj)->Passenger = true;
			InfantryTypeClass * itype = InfantryTypes[passenger];
			if (itype != NULL) {
				int remaining = passengers;
				do {
					ObjectClass * inf = itype->Create_One_Of(house);
					if (inf) {
						inf->Limbo();
						obj->Cargo.Attach((FootClass *)inf);
					}
				} while (--remaining != 0);
			}
		}
		obj->Commence();
	}
	return sub;
}

// FUNCTION: GAMEMD 0x0065EAB0
int __fastcall Create_Spy_Planes(HouseClass * house, int air, int number, MissionType mission, AbstractClass * tarcom, AbstractClass * navcom)
{
	TechnoTypeClass const * type = (TechnoTypeClass *)AircraftTypes[air];

	int sub;
	for (sub = 0; sub < number; sub++) {
		ScenarioInit++;
		TechnoClass * obj = (TechnoClass *)type->Create_One_Of(house);
		ScenarioInit--;
		if (!obj) return sub;

		obj->IsALoaner = true;

		int edge = house->Control.Edge;
		if (edge < 0 || edge > 3) edge = house->FUN_0050DA80();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		Cell newcell = GameExtensions::Battle::AirEdgeCell(AircraftTypes[air], *house, false, edge, tarcom ? tarcom : navcom, CELL_NONE);
#else
		Cell newcell = Map.Calculated_Cell((SourceType)edge, CELL_NONE, CELL_NONE, SPEED_WINGED, true, MZONE_NORMAL);
#endif

		auto* destination=tarcom;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		auto order=mission;
		if (mission==MISSION_SPYPLANE_APPROACH || mission==MISSION_ATTACK) {
			auto& plane=*static_cast<AircraftClass*>(obj);
			auto* cell=destination;
			if (mission==MISSION_ATTACK && destination && destination->Is_Techno())
				cell=&Map[destination->Center_Coord()];
			if (GameExtensions::Heading::Route(plane,sub,number,newcell,cell)) {
				destination=cell;
				if (plane.DirectionalRounds<0) {
					order=MISSION_ATTACK;
					plane.DirectionalRounds=0;
				}
			}
		}
		obj->QueueMission(order,false);
#else
		obj->QueueMission(mission, false);
#endif
		if (navcom != NULL) {
			obj->Assign_Destination(navcom, true);
		}
		if (destination != NULL) {
			obj->Assign_Target(destination);
		}

		int placed = _Place_Reinforcement(obj, newcell);
		if (!placed) {
			delete obj;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			return sub;
#else
			return sub - 1;
#endif
		}

		obj->Commence();
	}
	return sub;
}

#include "ipiggy.h"
#include "_rules.h"
#include "rules.h"

void __fastcall Remember_Radar_Event_Cell(Cell const & cell);

// FUNCTION: GAMEMD 0x0065EC30
bool __fastcall Do_Chrono_Reinforcements(TeamTypeClass const * teamtype, WAYPOINT wp)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	PendingReinforcement pending;
	FootClass *object = _Create_Group(teamtype, nullptr, pending);
	if (!object) return false;
	if (object->Team != pending.team) {
		DiscardUnplaced(object);
		return false;
	}
#else
	if (!teamtype || !teamtype->TaskForce->ClassCount) return(false);

	ScriptTypeClass * script = teamtype->Script;
	if (!script || script->MissionCount == 0) {
		TeamMissionClass tmission(TMISSION_GUARD, 0);
		if (!script) {
			((TeamTypeClass *)teamtype)->Script = new ScriptTypeClass(NULL);
		}
		script = teamtype->Script;
		int count = script->MissionCount;
		if (count < MAX_TEAM_MISSIONS) {
			script->MissionList[count] = tmission;
			script->MissionCount++;
		}
	}

	FootClass * object = _Create_Group(teamtype);
#endif
	object->Team->IsDeleteTypeWhenDone = false;
	if (!object) {
		return(false);
	}

	Cell origin = teamtype->Get_Origin();
	if (wp != -1) {
		origin = Scen->Get_Waypoint_Cell(wp);
	}

	FootClass * next = (FootClass *)(ObjectClass *)object->Next;
	object->Next = NULL;
	FootClass * placed = NULL;

	while (object != NULL) {
		bool isunit = false;
		bool isair = false;
		if (object != NULL) {
			if (object->Fetch_RTTI() == RTTI_UNIT) isunit = true;
			if (object->Fetch_RTTI() == RTTI_AIRCRAFT) isair = true;
		}

		Coord coord = Map[origin].Center_Coord();
		if (!isunit && !isair) {
			coord.X += ((object->Ammo & 3) - 2) << 8;
			coord.Y += ((object->Ammo & 0xC) - 4) << 6;
		}
		if (!isair) {
			object->Ammo--;
		}

		Coord dest = COORD_NONE;
		CellClass * cellptr = &Map[coord];
		int tries = 0;
		while (dest == COORD_NONE && tries < 255) {
			Cell nearcell;
			if (isair) {
				nearcell = Map.Nearby_Location(Cell(cellptr->Center_Coord()), SPEED_TRACK);
			} else {
				nearcell = Map.Nearby_Location(Cell(cellptr->Center_Coord()), object->Techno_Type_Class()->Speed);
			}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (nearcell == CELL_NONE) break;
#endif
			cellptr = &Map[nearcell];
			if (!isunit && !isair) {
				dest = cellptr->Closest_Free_Spot(cellptr->Center_Coord());
			} else {
				dest = cellptr->Center_Coord();
			}
			tries++;
		}

		coord.X = dest.X;
		coord.Y = dest.Y;
		ScenarioInit++;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		const bool ok = dest != COORD_NONE && object->Unlimbo(coord, DIR_N);
#else
		int ok = object->Unlimbo(coord, DIR_N);
#endif
		ScenarioInit--;
		if (ok) {
			IPiggybackPtr piggy(object->Locomotion);
			ILocomotionPtr teleport(CLSID_TeleportLocomotion);
			teleport->Link_To_Object(object);
			piggy = IPiggybackPtr(teleport);
			if (piggy != NULL) {
				piggy->Begin_Piggyback(object->Locomotion);
				object->Locomotion = teleport;
			}
			object->ChronoDestCoords = coord;
			object->Locomotion->Move_To(coord);
			object->WarpingOut = true;
			object->ChronoLockRemaining = Rule->ChronoReinfDelay;
			object->Next = placed;
			placed = object;
			object = next;
			if (object != NULL) {
				next = (FootClass *)(ObjectClass *)object->Next;
				object->Next = NULL;
			}
		} else {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			DiscardUnplaced(object);
#else
			delete object;
#endif
			object = next;
			if (object != NULL) {
				next = (FootClass *)(ObjectClass *)object->Next;
				object->Next = NULL;
			}
		}
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!placed) return false;
#endif
	object = placed;
	placed = (FootClass *)(ObjectClass *)object->Next;
	object->Next = NULL;
	while (object != NULL) {
		object->Mark(MARK_UP);
		object->unknown_280 = 3;
		object->Commence();
		object = placed;
		if (object != NULL) {
			placed = (FootClass *)(ObjectClass *)object->Next;
			object->Next = NULL;
		}
	}

	if (teamtype->Get_House() && teamtype->Get_House()->Is_Ally(PlayerPtr)) {
		Remember_Radar_Event_Cell(origin);
	}
	return(true);
}
