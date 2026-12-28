// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#include "always.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/extensions/control_session.h"
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/frame_cost.h"
#include "game/yrpp_module_protocol.h"
#include "game/extensions/rule_views.h"
#include "game/extensions/placing.h"
#include "game/extensions/yrpp_b_native.h"
#include "temporal.h"
#include "game/extensions/heading.h"
#include "game/extensions/core_delivery.h"
#include "game/extensions/garrison_runtime.h"
#include "game/extensions/unit_runtime.h"
#include "game/extensions/unit_spawn.h"
#include "game/extensions/deployment_selection.h"
#include <optional>
#include "aircraft.h"
#include "game/spawn_save.h"
#endif
#include "geometry.h"
#include "rect.h"
#include "event.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/extensions/yrpp_b2_share.inc"
#include "game/extensions/advanced_drive.h"
#endif
#include "dbgprint.h"
#include "globals.h"
#include "_map.h"
#include "_rules.h"
#include "anim.h"
#include "bomb.h"
#include "building.h"
#include "builtype.h"
#include "cell.h"
#include "conquer.h"
#include "foot.h"
#include "goptions.h"
#include "house.h"
#include "ipxmgr.h"
#include "msgbox.h"
#include "ownertalk.h"
#include "queue.h"
#include "rules.h"
#include "saveload.h"
#include "scenario.h"
#include "session.h"
#include "slavemgr.h"
#include "spawnmgr.h"
#include <stddef.h>
#include "stringtable.h"
#include "surface.h"
#include "team.h"
#include "techno.h"
#include "techtype.h"
#include "unit.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "infantry.h"
#endif
#include "unittype.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/ares_toggle_power.h"
#include "index.h"
#endif

extern int WestwoodOnline_Tournament;

// SYNTHETIC: GAMEMD 0x004C6360 SYMBOL
// _$E2
// SYNTHETIC: GAMEMD 0x004C6390 SYMBOL
// _$E5
// SYNTHETIC: GAMEMD 0x004C63B0 SYMBOL
// _$E8
// SYNTHETIC: GAMEMD 0x004C63D0 SYMBOL
// _$E11
// SYNTHETIC: GAMEMD 0x004C63F0 SYMBOL
// _$E14
// SYNTHETIC: GAMEMD 0x004C6410 SYMBOL
// _$E17
// SYNTHETIC: GAMEMD 0x004C6430 SYMBOL
// _$E20
// SYNTHETIC: GAMEMD 0x004C6470 SYMBOL
// _$E23
// SYNTHETIC: GAMEMD 0x004C64A0 SYMBOL
// _$E26
// SYNTHETIC: GAMEMD 0x004C64D0 SYMBOL
// _$E29
// SYNTHETIC: GAMEMD 0x004C6500 SYMBOL
// _$E32
// SYNTHETIC: GAMEMD 0x004C6510 SYMBOL
// _$E35
// SYNTHETIC: GAMEMD 0x004C6530 SYMBOL
// _$E38
// SYNTHETIC: GAMEMD 0x004C6550 SYMBOL
// _$E41

int DAT_008209D8 = -1;
unsigned char DAT_008A39FC;

// FUNCTION: GAMEMD 0x004C6570
unsigned char FUN_004C6570(void)
{
	if (Frame != DAT_008209D8) {
		DAT_008A39FC = 0;
	}
	return DAT_008A39FC++;
}

// FUNCTION: GAMEMD 0x004C65A0
EventClass::EventClass(int index, SpecialClass data)
{
	if (index >= 0) {
		ID = index;
		Type = SPECIAL;
		Data.Options.Data = data;
		Frame = ::Frame;
	} else {
		ID = -1;
		Type = EMPTY;
		Frame = ::Frame;
	}
}

// FUNCTION: GAMEMD 0x004C65E0
EventClass::EventClass(int index, unsigned char type, TargetClass target)
{
	DebugString("Adding event %s\n", EventNames[type]);
	if (index >= 0) {
		ID = index;
		Type = type;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (type == POWERON || type == POWEROFF || type == TOGGLE_POWER) {
			const auto *entry = target.RTTI == RTTI_ABSTRACT ? TargetTracker.Find_Index(target.ID) : nullptr;
			Data.Power.Whom = target;
			Data.Power.Stamp = entry ? entry->PowerStamp : 0;
		} else
#endif
		{
			Data.Target.Whom = target;
		}
		Frame = ::Frame;
	} else {
		ID = -1;
		Type = EMPTY;
		Frame = ::Frame;
	}
}

// FUNCTION: GAMEMD 0x004C6650
EventClass::EventClass(int index, unsigned char type, Cell const & cell)
{
	DebugString("Adding event %s\n", EventNames[type]);
	if (index >= 0) {
		ID = index;
		Type = type;
		Data.SellCell.Where = cell;
		Frame = ::Frame;
	} else {
		ID = -1;
		Type = EMPTY;
		Frame = ::Frame;
	}
}

// FUNCTION: GAMEMD 0x004C66C0
EventClass::EventClass(int index, unsigned char type)
{
	DebugString("Adding event %s\n", EventNames[type]);
	if (index >= 0) {
		ID = index;
		Type = type;
	} else {
		ID = -1;
		Type = EMPTY;
	}
	Frame = ::Frame;
}

// FUNCTION: GAMEMD 0x004C6720
EventClass::EventClass(int index, unsigned char type, int val)
{
	DebugString("Adding event %s\n", EventNames[type]);
	if (index >= 0) {
		ID = index;
		Type = type;
		Data.General.Value = val;
		Frame = ::Frame;
	} else {
		ID = -1;
		Type = EMPTY;
		Frame = ::Frame;
	}
}

// FUNCTION: GAMEMD 0x004C6780
EventClass::EventClass(int index, unsigned char type, TargetClass src, TargetClass dest)
{
	DebugString("Adding event %s\n", EventNames[type]);
	if (index >= 0) {
		ID = index;
		Type = type;
		Data.NavCom.Whom = src;
		Data.NavCom.Where = dest;
		Frame = ::Frame;
	} else {
		ID = -1;
		Type = EMPTY;
		Frame = ::Frame;
	}
}

// FUNCTION: GAMEMD 0x004C6800
EventClass::EventClass(int index, AnimType anim, HousesType owner, Coord const & coord)
{
	DebugString("Adding event ANIMATION\n");
	if (index >= 0) {
		ID = index;
		Type = ANIMATION;
		Data.Anim.What = anim;
		Data.Anim.Owner = owner;
		Data.Anim.Where = coord;
		Frame = ::Frame;
	} else {
		ID = -1;
		Type = EMPTY;
		Frame = ::Frame;
	}
}

// FUNCTION: GAMEMD 0x004C6860
EventClass::EventClass(int index, TargetClass src, MissionType mission, TargetClass target, TargetClass destination, TargetClass follow)
{
	if (index >= 0) {
		ID = index;
		Type = MEGAMISSION;
		Data.MegaMission.IsPlanningEvent = false;
		Data.MegaMission.Whom = src;
		Data.MegaMission.Mission = mission;
		Data.MegaMission.Target = target;
		Data.MegaMission.Destination = destination;
		Data.MegaMission.Follow = follow;
		Frame = ::Frame;
	} else {
		ID = -1;
		Type = EMPTY;
		Frame = ::Frame;
	}
}

// FUNCTION: GAMEMD 0x004C68E0
EventClass::EventClass(int index, TargetClass src, MissionType mission, TargetClass target, TargetClass destination, SpeedType speed, MPHType maxspeed)
{
	DebugString("Adding event MEGAMISSION_F\n");
	if (index >= 0) {
		ID = index;
		Type = MEGAMISSION_F;
		Data.MegaMission_F.Whom = src;
		Data.MegaMission_F.Mission = mission;
		Data.MegaMission_F.Target = target;
		Data.MegaMission_F.Destination = destination;
		Data.MegaMission_F.Speed = speed;
		Data.MegaMission_F.MaxSpeed = maxspeed;
		Frame = ::Frame;
	} else {
		ID = -1;
		Type = EMPTY;
		Frame = ::Frame;
	}
}

// FUNCTION: GAMEMD 0x004C6970
EventClass::EventClass(int index, unsigned char type, RTTIType object, int id, BOOL naval)
{
	DebugString("Adding event %s\n", EventNames[type]);
	if (index >= 0) {
		ID = index;
		Type = type;
		Data.Specific.Type = object;
		Data.Specific.ID = id;
		Data.Specific.IsNaval = naval;
		Frame = ::Frame;
	} else {
		ID = -1;
		Type = EMPTY;
		Frame = ::Frame;
	}
}

// FUNCTION: GAMEMD 0x004C69E0
EventClass::EventClass(int index, unsigned char type, RTTIType object, Cell const & cell)
{
	DebugString("Adding event %s\n", EventNames[type]);
	if (index >= 0) {
		ID = index;
		Type = type;
		Data.Place.Type = object;
		Data.Place.ID = -1;
		Data.Place.IsNaval = 0;
		Data.Place.Where = cell;
		Frame = ::Frame;
	} else {
		ID = -1;
		Type = EMPTY;
		Frame = ::Frame;
	}
}

// FUNCTION: GAMEMD 0x004C6A60
EventClass::EventClass(int index, unsigned char type, RTTIType object, int id, Cell const & cell)
{
	DebugString("Adding event %s\n", EventNames[type]);
	if (index >= 0) {
		ID = index;
		Type = type;
		Data.Place.Type = object;
		Data.Place.ID = id;
		Data.Place.IsNaval = 0;
		Data.Place.Where = cell;
		Frame = ::Frame;
	} else {
		ID = -1;
		Type = EMPTY;
		Frame = ::Frame;
	}
}

// FUNCTION: GAMEMD 0x004C6AE0
EventClass::EventClass(int index, unsigned char type, RTTIType object, int id, BOOL naval, Cell const & cell)
{
	DebugString("Adding event %s\n", EventNames[type]);
	if (index >= 0) {
		ID = index;
		Type = type;
		Data.Place.Type = object;
		Data.Place.ID = id;
		Data.Place.IsNaval = naval;
		Data.Place.Where = cell;
		Frame = ::Frame;
	} else {
		ID = -1;
		Type = EMPTY;
		Frame = ::Frame;
	}
}

// FUNCTION: GAMEMD 0x004C6B60
EventClass::EventClass(int index, unsigned char type, int id, Cell const & cell)
{
	DebugString("Adding event %s\n", EventNames[type]);
	if (index >= 0) {
		ID = index;
		Type = type;
		Data.Special.ID = id;
		Data.Special.Where = cell;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		Data.Special.Direction = CELL_NONE;
#endif
		Frame = ::Frame;
	} else {
		ID = -1;
		Type = EMPTY;
		Frame = ::Frame;
	}
}

// FUNCTION: GAMEMD 0x004C6BE0
EventClass::EventClass(int index, unsigned char type, RTTIType object, int id)
{
	DebugString("Adding event %s\n", EventNames[type]);
	if (index >= 0) {
		ID = index;
		Type = type;
		Data.Specific.Type = object;
		Data.Specific.ID = id;
		Frame = ::Frame;
	} else {
		ID = -1;
		Type = EMPTY;
		Frame = ::Frame;
	}
}

// FUNCTION: GAMEMD 0x004C6C50
EventClass::EventClass(int index, IPXAddressClass & addr, signed char value)
{
	NetNumType net;
	NetNodeType node;

	if (index >= 0) {
		ID = index;
		Type = ADDRESS_CHANGE;
		addr.Get_Address(net, node);
		Data.Address.Node = *(unsigned int *)node;
		Data.Address.Value = value;
		Frame = ::Frame;
	} else {
		ID = -1;
		Type = EMPTY;
		Frame = ::Frame;
	}
}

void __fastcall Planning_Execute(EventClass * event);
void __fastcall Planning_Clear_Techno(TechnoClass * techno, EventClass * event);
namespace Game { namespace Network { extern int Tournament; } }

// Recheck the recipient before changing planning state. DETONATE instead
// addresses the attached bomb, whose owner may differ from the recipient.
static inline TechnoClass *OrderActor(xTargetClass const &target)
{
	TechnoClass *actor = target.As_Techno();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (actor && !YR::Common::Orders::CanOrder(*actor)) return nullptr;
#endif
	return actor;
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
static bool ReceivesDirectOrders(TechnoClass const &actor)
{
	// Spawn and slave managers issue their own orders. Do not reject these
	// objects as targets or change mission assignment inside the simulation.
	return !actor.Berzerk && !actor.SlaveOwner && actor.TClass && !actor.TClass->Spawned;
}
#endif

static inline TechnoClass *DirectOrderActor(xTargetClass const &target)
{
	auto *actor = OrderActor(target);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (actor && !ReceivesDirectOrders(*actor)) return nullptr;
#endif
	return actor;
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
static bool BlockLiftOrder(TechnoClass* actor)
{
    return actor && actor->Fetch_RTTI()==RTTI_UNIT && static_cast<UnitClass*>(actor)->VerifiedLanding &&
        (actor->CurrentMission==MISSION_UNLOAD || actor->MissionQueue==MISSION_UNLOAD) && GameExtensions::RulesActive();
}
static bool ReturnFromOrbit(TechnoClass* actor)
{
    if (!actor || actor->Fetch_RTTI()!=RTTI_AIRCRAFT || !actor->IsActive || actor->IsInLimbo ||
        actor->IsTethered || actor->EMPLockRemaining || actor->Strength<=0) return false;
    auto& plane=*static_cast<AircraftClass*>(actor);
    const auto c=plane.OrbitLast;
    if ((!c.X && !c.Y) || plane.Get_Height_AGL()<=0 || plane.Team || plane.HasAnyLink() ||
        plane.CurrentMission==MISSION_ENTER || plane.MissionQueue==MISSION_ENTER || !Map.In_Radar(Cell(c.X,c.Y))) return false;
    const auto* cfg=GameExtensions::Units::Traits(plane.Techno_Type_Class()->Name());
    if (!cfg || !(cfg->flags&YR_ORBIT_HOLD)) return false;
    plane.Intercept={};
    plane.OrbitReturnPending=true;
    plane.Assign_Target(nullptr);
    plane.Assign_Destination(&Map[Cell(c.X,c.Y)],true);
    if (plane.CurrentMission!=MISSION_MOVE || plane.MissionQueue!=MISSION_NONE) plane.QueueMission(MISSION_MOVE,false);
    return true;
}
static int32_t __cdecl Group_Move_Cell(void* context,int32_t x,int32_t y)
{
	if (unsigned(x)>=MAP_CELL_W || unsigned(y)>=MAP_CELL_H || !Map.In_Radar(Cell(x,y))) return 0;
	auto& actor=*static_cast<FootClass*>(context);
	auto& tile=Map[Cell(x,y)];
	return actor.Can_Enter_Cell(&tile,FACING_NONE,-1,nullptr,true)==MOVE_OK &&
		actor.Is_In_Same_Zone(tile.Destination_Coord(&actor));
}

static AbstractClass* Group_Move_Order(TechnoClass* actor, HouseClass* owner, AbstractClass* dest)
{
	if (!actor || !owner || actor->House!=owner ||
		(actor->Fetch_RTTI()!=RTTI_UNIT && actor->Fetch_RTTI()!=RTTI_INFANTRY)) return dest;
	if (actor->Fetch_RTTI()==RTTI_UNIT) {
		static_cast<UnitClass*>(actor)->DeploySiteOnly=0;
		static_cast<UnitClass*>(actor)->AutoDeployCell=0;
		static_cast<UnitClass*>(actor)->LiftRequest=-1;
	} else static_cast<InfantryClass*>(actor)->AutoDeployCell=0;
	const auto* policy=GameExtensions::Units::Policy();
	if (!policy || !policy->move || !GameExtensions::RulesActive()) return dest;
	if (!dest || dest->Fetch_RTTI()!=RTTI_CELL || actor->In_Air()) {
		policy->move(Frame,owner->HeapID,actor->Fetch_ID(),nullptr,nullptr,nullptr,nullptr);
		return dest;
	}
	const Cell goal=static_cast<CellClass*>(dest)->CellID;
	int x=goal.X,y=goal.Y;
	if (policy->move(Frame,owner->HeapID,actor->Fetch_ID(),&x,&y,static_cast<FootClass*>(actor),Group_Move_Cell) &&
		unsigned(x)<MAP_CELL_W && unsigned(y)<MAP_CELL_H && Map.In_Radar(Cell(x,y))) return &Map[Cell(x,y)];
	return dest;
}
#endif

// FUNCTION: GAMEMD 0x004C6CB0
void EventClass::Execute(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Empty placeholders have no sender. Do not even read their uninitialized ID.
	if (Type == EMPTY || Type >= LAST_EVENT) return;
	FrameCost::CallTimer event_cost(FrameCost::ExecuteEvent, Type);
#endif
	TechnoClass * techno = NULL;
	BuildingClass * building = NULL;
	AnimClass * anim = NULL;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Type==MODULE_INPUT) {
		GameExtensions::ModuleProtocol::Wire wire{};
		static_assert(sizeof(wire)==EventLength[MODULE_INPUT]);
		std::memcpy(&wire,Data.DataBuffer,sizeof(wire));
		GameExtensions::ModuleProtocol::Receive(wire,ID,true);
		return;
	}
	if ((Type == POWERON || Type == POWEROFF || Type == TOGGLE_POWER || Type == SECONDARY_RALLY ||
		Type==MEGAMISSION || Type==MEGAMISSION_F) && unsigned(ID)>=unsigned(Houses.Count())) return;
#endif
	HouseClass * house = Houses[ID];
	HouseClass * hptr = NULL;
	wchar_t const * str = NULL;
	wchar_t txt[80];
	int i;
	int index;
	unsigned int ul;

	switch (Type) {

		case PLAN_CONNECT:
		case PLAN_COMMIT:
		case PLAN_NODE_DELETE:
			Planning_Execute(this);
			break;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		case POWERON:
		case POWEROFF:
		case TOGGLE_POWER: {
			if (!Data.Power.Stamp || Data.Power.Whom.RTTI != RTTI_ABSTRACT) break;
			const auto *entry = TargetTracker.Find_Index(Data.Power.Whom.ID);
			if (!entry || entry->PowerStamp != Data.Power.Stamp) break;
			building = dynamic_cast<BuildingClass *>(entry->Data);
			if (!building || building->Fetch_ID() != Data.Power.Whom.ID || !ReceivesDirectOrders(*building)) break;
			if (YR::TogglePower::CanToggle(house, building) && (Type == TOGGLE_POWER || building->IsOn != (Type == POWERON))) {
				Planning_Clear_Techno(building, NULL);
				if (Type == POWERON || (Type == TOGGLE_POWER && !building->IsOn)) building->Turn_On();
				else building->Turn_Off();
			}
			break;
		}
#else
		case POWERON:
			building = Data.Target.Whom.As_Building();
			Planning_Clear_Techno(building, NULL);
			if (building && building->IsActive && !building->IsInLimbo && !building->Class->IsFirestormWall) {
				building->Turn_On();
			}
			break;

		case POWEROFF:
			building = Data.Target.Whom.As_Building();
			Planning_Clear_Techno(building, NULL);
			if (building && building->IsActive && !building->IsInLimbo && !building->Class->IsFirestormWall) {
				building->Turn_Off();
			}
			break;

#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
        case SECONDARY_RALLY: {
            static_assert(sizeof(Data.NavCom)==EventLength[SECONDARY_RALLY]);
            auto* actor=OrderActor(Data.NavCom.Whom);
            if (!actor || actor->Fetch_RTTI()!=RTTI_BUILDING || actor->House!=house ||
                !actor->IsActive || actor->IsInLimbo || actor->Strength<=0 ||
                actor->CurrentMission==MISSION_DECONSTRUCTION) break;
            auto* site=static_cast<BuildingClass*>(actor);
            if (!GameExtensions::RuleViews::HasSecondaryRallyPoint(site->Class)) break;
            auto* dest=Data.NavCom.Where.As_Abstract();
            if (dest && (dest->Fetch_RTTI()==RTTI_CELL || dest->Is_Techno()) &&
                Map.In_Radar(dest->Center_Coord())) site->SecondaryRally=dest;
            break;
        }
#endif
        case ARCHIVE:
			techno = OrderActor(Data.NavCom.Whom);
			Planning_Clear_Techno(techno, NULL);
			if (techno && techno->IsActive
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				&& (techno->CurrentMission != MISSION_DECONSTRUCTION || techno->ArchiveTarget != NULL)
#endif
			) {
				techno->ArchiveTarget = Data.NavCom.Where.As_Abstract();
			}
			break;

		case ALLY: {
			hptr = Houses[Data.General.Value];
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
            const bool achievementWasAlly=house->Is_Ally(hptr);
#endif
			if (house->Is_Ally(hptr)) {
				house->Make_Enemy((HousesType)Data.General.Value, true);
			} else {
				house->Make_Ally((HousesType)Data.General.Value, true);
			}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
            if(hptr) GameExtensions::Control::Diplomacy(*house,*hptr,achievementWasAlly);
#endif
			break;
        }

		case ALL_CHEER:
			if (house != NULL) {
				house->Cheer();
			}
			break;

		case DESTRUCT:
			house->Flag_To_Die();
			break;

		case SPECIAL:
			if (house != NULL) {
				Special = Data.Options.Data;
				Scen->Special = Data.Options.Data;

				swprintf(txt, StringTable::LoadString("TXT_SPECIAL_WARNING", NULL, "D:\\ra2mdpost\\Event.CPP", 953), house->UIName);
				Session.Messages.Add_Message(NULL, 0, txt, house->Scheme, TextPrintType(TPF_6PT_GRAD|TPF_USE_GRAD_PAL|TPF_FULLSHADOW), 1200, false);
				Map.Flag_To_Redraw();
			}
			break;

		case REPAIR:
			techno = OrderActor(Data.Target.Whom);
			Planning_Clear_Techno(techno, NULL);
			if (techno && techno->IsActive) {
				techno->Repair(-1);
			}
			break;

		case SELL:
			techno = DirectOrderActor(Data.Target.Whom);
			Planning_Clear_Techno(techno, NULL);
			if (techno && techno->IsActive && techno->House->HeapID == ID) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (techno->Fetch_RTTI() == RTTI_BUILDING ||
					((techno->Fetch_RTTI() == RTTI_UNIT || techno->Fetch_RTTI() == RTTI_AIRCRAFT) && techno->Can_Demolish())) {
#else
				if (techno->Fetch_RTTI() == RTTI_BUILDING || ((techno->Fetch_RTTI() == RTTI_UNIT || techno->Fetch_RTTI() == RTTI_AIRCRAFT) && Map[techno->Center_Coord()].Cell_Building() != NULL)) {
#endif
					techno->Sell_Back(-1);
				}
			}
			break;

		case SELLCELL:
			house->Sell_Wall(Cell(Data.SellCell.Where.X, Data.SellCell.Where.Y), false);
			break;

		case ANIMATION:
		{
			Coord coord(Data.Anim.Where.X, Data.Anim.Where.Y, 0);
			coord.Z = Map.Get_Height_GL(coord);
			if (Map[coord].IsUnderBridge) {
				coord.Z += BRIDGE_LEPTON_HEIGHT;
			}
			if (Data.Anim.What == ANIM_NONE) {
				anim = new AnimClass(Rule->MoveFlash, coord);
			} else {
				anim = new AnimClass(AnimTypes[Data.Anim.What], coord);
			}
			if (anim) {
				if (Data.Anim.Owner != HOUSE_NONE && !Houses[Data.Anim.Owner]->Is_Player_Control()) {
					anim->Make_Invisible();
				}
			}
			break;
		}

		case PLACE:
			house->Place_Object(Data.Place.Type, Data.Place.ID, Data.Place.IsNaval, Cell(Data.Place.Where.X, Data.Place.Where.Y));
			break;

		case PRODUCE:
			house->Begin_Production(Data.Specific.Type, Data.Specific.ID, Data.Specific.IsNaval, false);
			break;

		case SUSPEND:
			house->Suspend_Production(Data.Specific.Type, Data.Specific.ID, Data.Specific.IsNaval);
			break;

		case ABANDON:
			house->Abandon_Production(Data.Specific.Type, Data.Specific.ID, Data.Specific.IsNaval, false);
			break;

		case ABANDON_ALL:
			house->Abandon_Production(Data.Specific.Type, Data.Specific.ID, Data.Specific.IsNaval, true);
			break;

		case PRIMARY:
			building = Data.Target.Whom.As_Building();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (!building || !YR::Common::Orders::CanOrder(*building)) break;
#endif
			Planning_Clear_Techno(building, NULL);
			if (building && building->IsActive) {
				building->Toggle_Primary();
			}
			break;

		case MEGAMISSION_F:
		case MEGAMISSION: {
			auto* command=this;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			techno = DirectOrderActor(Data.MegaMission.Whom);
			if (!techno) break;
			std::optional<EventClass> shared;
			namespace Shared=GameExtensions::Battle::SharedOrders;
			if (Type==MEGAMISSION && Data.MegaMission.IsPlanningEvent==Shared::Marker) {
				const auto& request=Data.MegaMission;
				if (!Shared::Format(request) || !house) break;
				if (!Shared::SameOwner(request.Follow.ID,techno->House->Fetch_ID()) ||
					!Shared::Allowed(*techno,house,request.Mission,request.Target.As_Abstract(),
						request.Destination.As_Abstract())) break;
				// Preserve the recorded event and normalize only the copy
				// handed to planning cleanup and the mission handler.
				command=&shared.emplace(*this);
				Shared::ClearStamp(command->Data.MegaMission);
			}
			// Every peer dispatches the issuer's garrison command. The local
			// viewer may be an observer or control a different set of seats.
			if (house && Type==MEGAMISSION && !Data.MegaMission.IsPlanningEvent) {
				const auto& order=Data.MegaMission;
				auto* site=order.Whom.As_Building();
				if (site && GameExtensions::Garrison::Order(*site,house,order.Mission,
					order.Target.As_Abstract())) break;
			} else if (house && Type==MEGAMISSION_F && (Data.MegaMission_F.Mission==MISSION_ATTACK ||
				Data.MegaMission_F.Mission==MISSION_STOP || Data.MegaMission_F.Mission==MISSION_GUARD)) {
				const auto& order=Data.MegaMission_F;
				auto* site=order.Whom.As_Building();
				if (site && GameExtensions::Garrison::Order(*site,house,order.Mission,
					order.Target.As_Abstract())) break;
			}
#else
			techno = OrderActor(Data.MegaMission.Whom);
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (BlockLiftOrder(techno)) break;
			// A garrison site the issuer has own troops in accepts a
			// building-level attack/guard order even without independent fire;
			// the predicate reads synced state, so every client relaxes alike.
			if (!shared && Session.Type!=GAME_NORMAL && techno->House!=house &&
				!(techno->Fetch_RTTI()==RTTI_BUILDING &&
					GameExtensions::Garrison::Controls(*static_cast<BuildingClass*>(techno),house) &&
					(Data.MegaMission.Mission==MISSION_ATTACK ||
					 Data.MegaMission.Mission==MISSION_GUARD))) break;
			if (Type==MEGAMISSION && (Data.MegaMission.IsPlanningEvent==GameExtensions::AdvancedDrive::Forward ||
				Data.MegaMission.IsPlanningEvent==GameExtensions::AdvancedDrive::Reverse)) {
				if (GameExtensions::AdvancedDrive::Format(Data.MegaMission,MISSION_MOVE))
					GameExtensions::AdvancedDrive::Order(*techno,house,Data.MegaMission.IsPlanningEvent==GameExtensions::AdvancedDrive::Reverse);
				break;
			}
			if (Type==MEGAMISSION && Data.MegaMission.IsPlanningEvent==GameExtensions::Units::MarkSite) {
				auto* cell=Data.MegaMission.Destination.As_Cell();
				if (techno->Fetch_RTTI()==RTTI_UNIT && techno->House==house && house==PlayerPtr &&
					Data.MegaMission.Mission==MISSION_MOVE && !Data.MegaMission.Target.Is_Valid() &&
					!Data.MegaMission.Follow.Is_Valid() && cell && !techno->EMPLockRemaining &&
					!techno->Berzerk && techno->Can_Deploy_Now()) {
					static_cast<UnitClass*>(techno)->Plan_Deploy(cell->CellID,GameExtensions::Units::WaypointDuration(),true);
				}
				break;
			}
			if (techno->EMPLockRemaining &&
				!(techno->Fetch_RTTI() == RTTI_BUILDING && techno->Techno_Type_Class()->UndeploysInto &&
				  (Data.MegaMission.Mission == MISSION_MOVE || Data.MegaMission.Mission == MISSION_DECONSTRUCTION))) break;
#endif
			if (Data.MegaMission.IsPlanningEvent == 1
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				|| Data.MegaMission.IsPlanningEvent == GameExtensions::Units::PlanMove
#endif
			) {
				Planning_Execute(this);
				break;
			}
			Planning_Clear_Techno(techno, command);
			if (techno != NULL && techno->IsActive && techno->Strength > 0 && !techno->IsInLimbo) {

				ObjectClass * object = NULL;
				if (Data.MegaMission.Target.Is_Valid()) {
					object = Data.MegaMission.Target.As_Object();
					if (object != NULL && (!object->IsActive || object->Strength == 0 || object->IsInLimbo)) {
						break;
					}
				}

				if (Data.MegaMission.Destination.Is_Valid()) {
					object = Data.MegaMission.Destination.As_Object();
					if (object != NULL && (!object->IsActive || object->Strength == 0 || object->IsInLimbo)) {
						break;
					}
				}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				GameExtensions::Core::Commanded(*techno,house);
				if (Data.MegaMission.Mission == MISSION_ENTER && techno->Fetch_RTTI() == RTTI_BUILDING &&
					static_cast<BuildingClass *>(techno)->Class->Fort.Trench[0]) {
					if (object && object->Fetch_RTTI() == RTTI_BUILDING && techno->House->HeapID == ID)
						AresDefence::Transfer(*static_cast<BuildingClass *>(techno), *static_cast<BuildingClass *>(object), true);
					break;
				}
#endif
				if (Data.MegaMission.Mission == MISSION_ENTER && techno->CurrentMission == MISSION_ENTER && techno->Is_Foot()) {
					AbstractClass * target = Data.MegaMission.Destination.As_Abstract();
					if (target != NULL && target->Fetch_RTTI() == RTTI_BUILDING && techno->FUN_0065AD30(0) == target) {
						break;
					}
				}

				if (!techno->IsTethered) {
					techno->Transmit_Message(RADIO_OVER_OUT);
				} else {
					TechnoClass * radio = techno->FUN_0065AD30(0);
					if (radio != NULL && radio->IsActive && radio->Fetch_RTTI() == RTTI_BUILDING && ((BuildingClass *)radio)->Class->IsDockUnload) {
						techno->Transmit_Message(RADIO_OVER_OUT);
						techno->IsTethered = false;
					}
				}
				if (techno->QueueUpToEnter != NULL) {
					techno->QueueUpToEnter = NULL;
				}
				if (techno->Is_Foot()) {
					if (((FootClass *)techno)->Team && Data.MegaMission.Mission != MISSION_UNLOAD) {
						((FootClass *)techno)->Team->Remove((FootClass *)techno, -1, true);
					}
				}

				if (object != NULL) {
					if (PlayerPtr->Is_Ally(techno)) {
						object->Clicked_As_Target();
					}
				}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				const auto& order=command->Data.MegaMission;
				// Attack-move on an enemy that gave the movement cursor carries
				// a destination only. Never make the enemy a persistent waypoint.
				if (Type==MEGAMISSION && !order.IsPlanningEvent && order.Mission==MISSION_ATTACK_MOVE &&
					!order.Target.Is_Valid() && !order.Follow.Is_Valid() && order.Destination.RTTI==RTTI_ABSTRACT &&
					techno->Is_Foot() && (!object || (object->Is_Techno() && !techno->House->Is_Ally(object)))) {
					if (object && !techno->IsSinking) {
						Group_Move_Order(techno,house,nullptr);
						static_cast<FootClass*>(techno)->Approach_Clicked_Object(*object);
					}
					break;
				}
				// Ordinary attack clicks carry a target but no destination. Reaffirming
				// the current attack must not cancel the approach selected by the mission.
				// Test before RespondMegaEventMission clears the attack-move context.
				const bool continuingAttack=Type==MEGAMISSION && !order.IsPlanningEvent &&
					order.Mission==MISSION_ATTACK && !order.Destination.Is_Valid() && !order.Follow.Is_Valid() &&
					techno->Fetch_RTTI()==RTTI_UNIT && GameExtensions::AdvancedDrive::Chasing(
						*static_cast<UnitClass*>(techno),order.Target.As_Abstract());
#endif
				MissionType mission = (MissionType)techno->RespondMegaEventMission(command);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (techno->Fetch_RTTI()==RTTI_UNIT && mission==MISSION_UNLOAD && Type==MEGAMISSION &&
					!Data.MegaMission.IsPlanningEvent) {
					auto& carrier=*static_cast<UnitClass*>(techno);
					carrier.VerifiedLanding=carrier.LiftedUnit>=0 && GameExtensions::Units::Sling(carrier).verified;
				}
				if (techno->Fetch_RTTI()==RTTI_AIRCRAFT) {
					if ((mission==MISSION_GUARD || mission==MISSION_UNLOAD) && ReturnFromOrbit(techno)) break;
					auto& plane=*static_cast<AircraftClass*>(techno);
					plane.Intercept={};
					plane.OrbitReturnPending=false;
					if (mission!=MISSION_ATTACK) plane.OrbitLast={};
				}
				if (techno->Is_Foot()) static_cast<FootClass*>(techno)->ClearFormation();
				if (techno->Fetch_RTTI()==RTTI_UNIT) static_cast<UnitClass*>(techno)->RetainMoveTarget=0;
#endif
				techno->QueueMission(mission, false);

				FootClass * foot;
				if (techno->AbstractFlags & 4) {
					foot = (FootClass *)techno;
				} else {
					foot = NULL;
				}
				if (foot != NULL) {
					foot->SuspendedNavCom = NULL;
				}
				techno->SuspendedTarCom = NULL;

				if (techno->SlaveManager != NULL && mission != MISSION_ATTACK) {
					techno->SlaveManager->AllGuard();
				}

				if (Data.MegaMission.Mission == MISSION_GUARD_AREA && techno->Is_Foot()) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					// Area guard bypasses the normal destination handling below.
					Group_Move_Order(techno,house,nullptr);
#endif
					techno->Assign_Target(NULL);
					techno->Assign_Destination(Data.MegaMission.Target.As_Abstract());
					techno->ArchiveTarget = Data.MegaMission.Target.As_Abstract();
				} else {
					if (foot != NULL) {
						foot->ArchiveTarget = NULL;
						foot->Clear_Navigation_List();
					}
					AbstractClass * target = Data.MegaMission.Target.As_Abstract();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					AbstractClass* dest=Data.MegaMission.Destination.As_Abstract();
					if (mission==MISSION_EATEN && techno->SquadHead>=0 && techno->House==house) {
						auto* grinder=Data.MegaMission.Destination.As_Building();
						if (!grinder) grinder=Data.MegaMission.Target.As_Building();
						GameExtensions::Units::SquadRecycle(*techno,grinder);
					}
					if (!(mission==MISSION_MOVE && !target && dest && techno->Fetch_RTTI()==RTTI_UNIT &&
						static_cast<UnitClass*>(techno)->Keep_Move_Target())) techno->Assign_Target(target);
					const int timeout=Type==MEGAMISSION && Data.MegaMission.IsPlanningEvent==GameExtensions::Units::ExecuteMove &&
						mission==MISSION_MOVE && !target && dest && dest->Fetch_RTTI()==RTTI_CELL &&
						techno->House==house && GameExtensions::Units::CanPlanDeployment(*techno) ?
						GameExtensions::Units::WaypointDuration() : 0;
					// FootClass records a second cell for ordinary ground clicks.
					// Preserve orders that actually follow a live object.
					if (foot && Type==MEGAMISSION && unsigned(Data.MegaMission.IsPlanningEvent-32)<32 &&
						(mission==MISSION_MOVE || mission==MISSION_ATTACK_MOVE) && !target && dest &&
						dest->Fetch_RTTI()==RTTI_CELL && techno->House==house && GameExtensions::RulesActive()) {
						const Cell goal=static_cast<CellClass*>(dest)->CellID;
						if (Map.In_Radar(goal)) {
							foot->FormationOwner=short(house->HeapID);
							foot->FormationSlot=1+goal.X+MAP_CELL_W*goal.Y;
							foot->FormationFacing=static_cast<unsigned short>((Data.MegaMission.IsPlanningEvent-32)<<11);
						}
					}
					const auto* vehicle=techno->Fetch_RTTI()==RTTI_UNIT ? static_cast<UnitClass*>(techno) : nullptr;
					const bool marked=vehicle && vehicle->AutoDeployCell && vehicle->DeploySiteOnly &&
						Type==MEGAMISSION && Data.MegaMission.IsPlanningEvent==2 && mission==MISSION_MOVE;
					// Preserve the chosen site across intermediate waypoints.
					if (!marked) {
						if (!timeout && (!foot || !foot->FormationSlot) && Type==MEGAMISSION && mission==MISSION_MOVE && !target &&
							(!Data.MegaMission.Follow.Is_Valid() || Data.MegaMission.Follow.RTTI==RTTI_CELL))
							dest=Group_Move_Order(techno,house,dest);
						else Group_Move_Order(techno,house,nullptr);
					}
					// Keep target callbacks, passenger orders and command bookkeeping.
					if (!continuingAttack || mission!=MISSION_ATTACK || dest || target!=techno->TarCom)
						techno->Assign_Destination(dest);
					if (timeout>0) {
						const Cell goal=static_cast<CellClass*>(dest)->CellID;
						if (techno->Fetch_RTTI()==RTTI_INFANTRY) static_cast<InfantryClass*>(techno)->Plan_Deploy(goal,timeout);
						else static_cast<UnitClass*>(techno)->Plan_Deploy(goal,timeout,false,true);
					}
#else
					techno->Assign_Target(target);
					techno->Assign_Destination(Data.MegaMission.Destination.As_Abstract());
#endif
					if (techno->Techno_Type_Class()->OpenTopped && target != NULL) {
						techno->SetTargetForPassengers(target);
					}
					if (Data.MegaMission.Follow.Is_Valid()) {
						techno->vt_entry_47C(Data.MegaMission.Follow.As_Abstract());
					}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					if (Type==MEGAMISSION && !Data.MegaMission.IsPlanningEvent && !target &&
						(mission==MISSION_MOVE || mission==MISSION_HARVEST))
						GameExtensions::Battle::Rescan(*techno,mission==MISSION_MOVE ? YR_B_SCAN_MOVE : YR_B_SCAN_HARVEST);
#endif
				}
			}
			break;
		}

		case IDLE:
			techno = DirectOrderActor(Data.Target.Whom);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (house && techno && techno->Fetch_RTTI()==RTTI_BUILDING &&
				GameExtensions::Garrison::Order(*static_cast<BuildingClass*>(techno),house,MISSION_STOP,nullptr)) break;
			if (BlockLiftOrder(techno) || ReturnFromOrbit(techno)) break;
			if (techno && techno->Is_Foot()) static_cast<FootClass*>(techno)->ClearFormation();
			Group_Move_Order(techno,house,nullptr);
#endif
			Planning_Clear_Techno(techno, NULL);
			if (techno != NULL && techno->IsActive && !techno->IsInLimbo && !techno->IsTethered) {

				if (techno->CurrentMission == MISSION_CONSTRUCTION || techno->CurrentMission == MISSION_DECONSTRUCTION) {
					break;
				}

				if (!techno->IsOnBridge && Map[(Coord const &)techno->PositionCoord].Ramp == 0 && techno->Is_On_Elevation()) {
					break;
				}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				GameExtensions::Core::Commanded(*techno,house);
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (techno->TemporalImUsing && techno->TemporalImUsing->Target &&
					GameExtensions::Battle::OrderRule(YR_B_POLICY_KEEP_LOCK,*techno,0,techno->TemporalImUsing->Target))
					techno->TemporalImUsing->LetGo();
#endif
				if (techno->Is_Foot()) {
					((FootClass *)techno)->NavQueue.Clear();
					((FootClass *)techno)->Clear_Navigation_List();
					((FootClass *)techno)->CurrentPath = PATH_NONE;
					((FootClass *)techno)->NextWaypoint = 0;
					((FootClass *)techno)->WaypointOffsetCell = Cell(0, 0);
					((FootClass *)techno)->WaypointTargetCell = Cell(0, 0);
				}
				techno->SendToEachLink(RADIO_OVER_OUT);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (techno->Fetch_RTTI()==RTTI_UNIT)
					GameExtensions::AdvancedDrive::EmergencyStop(*static_cast<UnitClass*>(techno));
#endif
				techno->Assign_Destination(NULL);
				techno->Assign_Target(NULL);
				if (techno->Techno_Type_Class()->BalloonHover) {
					techno->Assign_Destination(NULL);
					techno->Assign_Target(NULL);
				}
				if (techno->SpawnManager != NULL) {
					techno->SpawnManager->ResetTarget();
				}
				if (techno->Techno_Type_Class()->OpenTopped) {
					techno->SetTargetForPassengers(NULL);
				}
				if (techno->Fetch_RTTI() == RTTI_UNIT) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
                    if (GameExtensions::Placing::EndAuto(*techno) && techno->CurrentMission==MISSION_UNLOAD) {
                        techno->QueueMission(MISSION_GUARD,false);
                        techno->Commence();
                    }
#endif
					if (((UnitClass *)techno)->Class->Harvester && (techno->CurrentMission == MISSION_HARVEST || techno->CurrentMission == MISSION_RETURN)) {
						techno->QueueMission(MISSION_GUARD, false);
						techno->Commence();
					}
					if (techno->SlaveManager != NULL) {
						techno->SlaveManager->AllGuard();
					}
				}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				GameExtensions::Battle::Rescan(*techno,YR_B_SCAN_STOP);
#endif
			}
			break;

		case DEPLOY:
			techno = DirectOrderActor(Data.Target.Whom);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			// Reject repeated FireOnce deploys before clearing routes, targets or formation.
			if (techno && techno->IsActive && !techno->IsInLimbo && techno->Fetch_RTTI()==RTTI_UNIT &&
				static_cast<UnitClass*>(techno)->Deploy_Fire_Cooling_Down()) break;
#endif
			Planning_Clear_Techno(techno, NULL);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (techno && techno->Fetch_RTTI()==RTTI_UNIT && static_cast<UnitClass*>(techno)->DeploySiteOnly) {
				static_cast<UnitClass*>(techno)->DeploySiteOnly=0;
				static_cast<UnitClass*>(techno)->AutoDeployCell=0;
			}
			if (BlockLiftOrder(techno) || ReturnFromOrbit(techno)) break;
			if (techno && techno->Is_Foot()) static_cast<FootClass*>(techno)->ClearFormation();
			if (techno && GameExtensions::Core::Deploy(*techno,house)) break;
#endif
			if (techno != NULL && techno->IsActive && !techno->IsInLimbo && !techno->IsTethered && techno->EMPLockRemaining == 0) {

				if (!techno->IsOnBridge) {
					if (Map[(Coord const &)techno->PositionCoord].Ramp == 0 && techno->Is_On_Elevation()) {
						break;
					}
				}

				if (techno->CurrentMission == MISSION_CONSTRUCTION || techno->CurrentMission == MISSION_DECONSTRUCTION || techno->Fetch_RTTI() == RTTI_AIRCRAFT) {
					break;
				}

				bool should_unload = false;
				Cell cell = techno->PositionCell;
				if (cell == CELL_NONE) {
					should_unload = true;
				} else {
					building = Map[cell].Cell_Building();
					if (building == NULL || !building->Class->IsWeaponsFactory) {
						should_unload = true;
					}
				}

				if (should_unload) {
					techno->Transmit_Message(RADIO_OVER_OUT);
					techno->Assign_Destination(NULL);
					techno->Assign_Target(NULL);
					techno->QueueMission(MISSION_UNLOAD, false);
				}
			}
			break;

		case DETONATE:
			techno = Data.Target.Whom.As_Techno();
			Planning_Clear_Techno(techno, NULL);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (techno && techno->AttachedBomb && techno->AttachedBomb->Manual() && techno->AttachedBomb->OwnerHouse->HeapID == ID) {
#else
			if (techno != NULL && techno->AttachedBomb != NULL) {
#endif
				techno->AttachedBomb->Detonate();
			}
			break;

		case SCATTER:
			techno = DirectOrderActor(Data.Target.Whom);
			Planning_Clear_Techno(techno, NULL);
			if (techno != NULL && techno->Is_Foot() && techno->IsActive && !techno->IsInLimbo && !techno->IsTethered) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (BlockLiftOrder(techno)) break;
				static_cast<FootClass*>(techno)->ClearFormation();
				GameExtensions::Core::Commanded(*techno,house);
#endif
				((FootClass *)techno)->IsScattering = true;
				techno->Scatter(COORD_NONE, true, false);
			}
			break;

		case SPECIAL_PLACE:
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			GameExtensions::Heading::Dispatch(*house,*this);
#else
			house->Place_Special_Blast((SuperWeaponType)Data.Special.ID, Cell(Data.Special.Where.X, Data.Special.Where.Y));
#endif
			break;

		case EXIT:
			DebugString("Processing EXIT event on frame %d\n", ::Frame);
			PlayerAborts = true;
			break;

		case OPTIONS:
			if (!Session.Play) {
				SpecialDialog = SDLG_OPTIONS;
			}
			break;

		case GAMESPEED:
		{
			wchar_t msg[256];
			Options.GameSpeed = Data.General.Value;

			house = Houses[ID];
			if (house != PlayerPtr && house != NULL) {
				str = StringTable::LoadString("TXT_PLAYER_CHANGED_SPEED", NULL, "D:\\ra2mdpost\\Event.CPP", 1427);
				if (str != NULL && wcslen(str) != 0) {
					swprintf(msg, str, house->UIName);
					Session.Messages.Add_Message(NULL, 0, msg, house->Scheme, TextPrintType(TPF_6PT_GRAD|TPF_USE_GRAD_PAL|TPF_FULLSHADOW), Rule->MessageDelay * TICKS_PER_MINUTE, false);
				}
			}
			break;
		}

		case RESPONSE_TIME:
			Session.MaxAhead = Data.FrameInfo.Delay;
			break;

		case SAVEGAME:
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (YR::Spawn::Enabled()) {
				if (YR::Spawn::NetworkConfig() && Session.Type == GAME_IPX && !Session.Play)
					YR::Spawn::networkSaves.pending = true;
				break;
			}
#endif
			if (SpecialDialog == SDLG_NONE) {
				CDTimerClass<SystemTimerClass> timer;
				timer = TICKS_PER_SECOND * 4;

				WWMessageBox().Process(StringTable::LoadString("TXT_SAVING_GAME", NULL, "D:\\ra2mdpost\\Event.CPP", 1460), StringTable::LoadString("TXT_NONE", NULL, "D:\\ra2mdpost\\Event.CPP", 1460), NULL, NULL);

				Save_Game("SAVEGAME.NET", StringTable::LoadString("TXT_MULTIPLAYER_GAME", NULL, "D:\\ra2mdpost\\Event.CPP", 1462));

				while (timer > 0) {
					Call_Back();
				}

				HiddenSurface->Fill(0);
				Map.Flag_To_Redraw(GS_REDRAW_ALL);
				Map.Render();
			} else {
				Save_Game("SAVEGAME.NET", StringTable::LoadString("TXT_MULTIPLAYER_GAME", NULL, "D:\\ra2mdpost\\Event.CPP", 1473));
			}
			break;

		case ADDPLAYER:
			if (ID != PlayerPtr->HeapID) {
				delete [] Data.Variable.Pointer;
			}
			break;

		case REMOVEPLAYER:
			DebugString("Executing REMOVEPLAYER event. Frame is %d\n", ::Frame);
			index = Data.General.Value;

			house = Houses[index];
			if (Session.Type == GAME_INTERNET && Session.ViaPacketRouter && house->Is_Human_Player()) {
				OwnerTalk.Send_Remove_Player(index);
			}
			if ((Session.Type == GAME_INTERNET && WestwoodOnline_Tournament) || house->Is_Human_Player()) {
				house->Flag_To_Die();
			}
			break;

		case FALLBACK_HOST:
			DebugString("Received FALLBACKHOST event\n");
			Session.FallbackHost = Data.General.Value;
			break;

		case ADDRESS_CHANGE:
		{
			DebugString("Executing ADDRESSCHANGE event for player %d\n", Data.Address.Value);
			NetNodeType node;
			NetNumType net;
			memset(node, 0, sizeof(node));
			memset(net, 0, sizeof(net));
			memcpy(node, &Data.Address.Node, sizeof(Data.Address.Node));
			IPXAddressClass address(net, node, 0);
			DebugString("New address is %s\n", address.As_String(&address));
			Ipx.Set_Connection_Address(Data.Address.Value, &address);
			OwnerTalk.Set_Address(Data.Address.Value, &address);
			for (i = 0; i < Session.Players.Count(); i++) {
				if (Session.Players[i]->Player.ID == Data.Address.Value) {
					if (i < Session.Players.Count()) {
						Session.Players[i]->Address = address;
					}
					break;
				}
			}
			break;
		}

		case ABOUT_TO_EXIT:
		{
			DebugString("Processing ABOUTTOEXIT event on frame %d\n", ::Frame);
			if (Session.Am_I_Master()) {
				OutList.Add(EventClass(PlayerPtr->HeapID, EXIT));
				Session.unknown_3078 = true;
			}
			Session.unknown_3098 = true;
			index = OwnerTalk.Update_Master();
			if (index != -1) {
				hptr = Houses[index];
				if (hptr != NULL) {
					if (Session.Players.Count() > 2) {
						IPXAddressClass * addr = NULL;
						for (i = 0; i < Session.Players.Count(); i++) {
							if (Session.Players[i]->Player.ID == index) {
								addr = &Session.Players[i]->Address;
								Session.PacketRouterPort = Session.PlayerPorts[i];
								break;
							}
						}
						NetNumType net;
						NetNodeType node;
						addr->Get_Address(net, node);
						Session.PacketRouterAddress.Set_Address(net, node, 0);
						DebugString("Session.PacketRouterAddress = %s\n", Session.PacketRouterAddress.As_String(NULL));
						DebugString("Session.PacketRouterPort = %d\n", Session.PacketRouterPort);
						if (!Session.Am_I_Master()) {
							Ipx.Set_Lobby_Address(&Session.PacketRouterAddress);
						}
					}
					wcscpy(Session.MasterPlayerName, hptr->UIName);
					DebugString("New game host is %ls\n", Session.MasterPlayerName);
					Session.MasterPlayerID = index;
					if (Session.Am_I_Master()) {
						OwnerTalk.Send_Player_List();
					}
				}
				Session.unknown_30A0 = ::Frame;
				Session.unknown_30A8 = index;
				Session.FallbackHost = -1;
				Session.unknown_30A4 = ((Session.MaxAhead + ::Frame + 10) / 10) * 10;
			}
			Session.unknown_3098 = false;
			break;
		}

		case LATENCYFUDGE:
		{
			wchar_t msg[256];
			DebugString("Executing LATENCYFUDGE event. Frame is %d\n", ::Frame);
			Session.LatencyFudge = Data.General.Value;
			DebugString("LatencyFudge is %d\n", Session.LatencyFudge);

			house = Houses[ID];
			if (house != PlayerPtr && house != NULL) {
				str = StringTable::LoadString("TXT_PLAYER_CHANGED_LATENCY", NULL, "D:\\ra2mdpost\\Event.CPP", 1744);
				if (str != NULL && wcslen(str) != 0) {
					swprintf(msg, str, house->UIName);
					Session.Messages.Add_Message(NULL, 0, msg, house->Scheme, TextPrintType(TPF_6PT_GRAD|TPF_USE_GRAD_PAL|TPF_FULLSHADOW), Rule->MessageDelay * TICKS_PER_MINUTE, false);
				}
			}
			break;
		}

		case TIMING:
			Data.Timing.MaxAhead -= Scen->Special.IsFogOfWar ? 10 : 0;

			if (Data.Timing.MaxAhead > Session.MaxAhead || Data.Timing.FrameSendRate > Session.FrameSendRate) {
				NewMaxAheadFrame1 = Frame;
				NewMaxAheadFrame2 = Data.Timing.FrameSendRate * ((Data.Timing.FrameSendRate + Data.Timing.MaxAhead + Frame - 1) / Data.Timing.FrameSendRate);
			} else {
				NewMaxAheadFrame1 = 0;
				NewMaxAheadFrame2 = 0;
			}

			Session.DesiredFrameRate = Data.Timing.DesiredFrameRate;
			ul = Session.MaxMaxAhead;
			Session.MaxAhead = Data.Timing.MaxAhead;

			if (ul <= Session.MaxAhead) {
				Session.MaxMaxAhead = Session.MaxAhead;
			}

			Session.FrameSendRate = Data.Timing.FrameSendRate;
			break;

		case PROCESS_TIME:
			for (i = 0; i < Session.Players.Count(); i++) {
				if (ID == Session.Players[i]->Player.ID) {
					Session.Players[i]->Player.ProcessTime = Data.ProcessTime.AverageTicks;
					break;
				}
			}
			break;

		case PAGEUSER:
			if (!Session.Play) {
				SpecialDialog = SDLG_WOL_OPTIONS;
			}
			break;

		default:
			break;
	}
}

#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
unsigned char EventClass::EventLength[LAST_EVENT] = {
#include "event_lengths.inl"
};
#endif

char const * EventClass::EventNames[LAST_EVENT] = {
	"EMPTY", "POWERON", "POWEROFF", "ALLY", "MEGAMISSION",
	"MEGAMISSION_F", "IDLE", "SCATTER", "DESTRUCT", "DEPLOY",
	"DETONATE", "PLACE", "OPTIONS", "GAMESPEED", "PRODUCE",
	"SUSPEND", "ABANDON", "PRIMARY", "SPECIAL_PLACE", "EXIT",
	"ANIMATION", "REPAIR", "SELL", "SELLCELL", "SPECIAL",
	"FRAMESYNC", "MESSAGE", "RESPONSE_TIME", "FRAMEINFO", "SAVEGAME",
	"ARCHIVE", "ADDPLAYER", "TIMING", "PROCESS_TIME", "PAGEUSER",
	"REMOVEPLAYER", "LATENCYFUDGE", "MEGAFRAMEINFO", "PACKETTIMING", "ABOUTTOEXIT",
	"FALLBACKHOST", "ADDRESSCHANGE", "PLANCONNECT", "PLANCOMMIT", "PLANNODEDELETE",
	"ALLCHEER", "ABANDON_ALL",
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	"TOGGLE_POWER",
	"MODULE_INPUT",
	"SECONDARY_RALLY",
#endif
};
