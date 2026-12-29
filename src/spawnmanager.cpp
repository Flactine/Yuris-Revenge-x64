// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors

#define INCLUDE_COM
#include "always.h"
#include "spawnmgr.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "jumpjet.h"
#include "game/passenger_limbo.h"
#endif
#include "geometry.h"
#include "weapon.h"
#include "warhead.h"
#include "animtype.h"
#include "anim.h"
#include "cell.h"
#include "map.h"
#include "aircraft.h"
#include "airctype.h"
#include "globals.h"
#include "house.h"
#include "kamikaze.h"
#include "_rules.h"
#include "rules.h"
#include "swizzle.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "persistence/load_reference.h"
#endif
#include "techno.h"
#include "techtype.h"
#include "cast.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/common_space.h"
#include "game/extensions/yrpp_a_spawn.h"
#include "game/extensions/yrpp_a.h"
#include "game/extensions/battle_visuals.h"
#include "building.h"
#include "tracker.h"
#include "game/extensions/weapon_runtime.h"
#include "game/extensions/yrpp_b3_policy.inc"
#include "game/extensions/yrpp_b_native.h"
#include "scenario.h"
#include "rocket.h"
#include <algorithm>
#include <cmath>
#include <climits>

namespace GameExtensions::Modules {
static bool HitAirborne(TechnoClass& carrier, SpawnManagerClass& manager, AircraftClass& unit)
{
	int damage = unit.Strength;
	if (damage <= 0) return true;
	const int id = carrier.Fetch_ID();
	unit.Take_Damage(damage,0,Rule->C4Warhead,nullptr,true,false,nullptr);
	// A death weapon can destroy the carrier or change its type.
	return TargetTracker[id] == &carrier && carrier.SpawnManager == &manager;
}

// Called only on the native online -> offline edge. Only the manager knows
// which aircraft are in combat, so visit this roster once, never all aircraft.
bool LostCarrierPower(BuildingClass& carrier)
{
	auto* manager = static_cast<SpawnManagerClass*>(carrier.SpawnManager);
	const auto* plan = Spawns(carrier.Techno_Type_Class());
	if (!manager || !plan || !(plan->flags & YR_SPAWN_POWER_LOSS)) return true;
	if (manager->Target || manager->NewTarget || manager->Status) manager->ResetTarget();
	for (int i = manager->SpawnedNodes.Count()-1; i >= 0; --i) {
		auto* node = manager->SpawnedNodes[i];
		if (!node->Unit || (node->Status != SPAWN_ATTACKING && node->Status != SPAWN_RETURNING)) continue;
		if (!HitAirborne(carrier,*manager,*node->Unit)) return false;
	}
	return true;
}

static Coord RecoveryPoint(const TechnoClass& owner, const SpawnPlan& plan)
{
	if (!plan.forward && !plan.lateral && !plan.height) return owner.PositionCoord;
	Matrix3D matrix;
	const auto* foot = As_Foot(&owner);
	const bool moving = foot && foot->Locomotion;
	if (moving) matrix = foot->Locomotion->Draw_Matrix(nullptr);
	else matrix.Make_Identity();
	const double base = owner.PrimaryFacing.Current().As_Radian32();
	if (plan.flags & YR_SPAWN_RECOVER_TURRET) {
		matrix.Translate(owner.Techno_Type_Class()->TurretOffset,0,0);
		matrix.Rotate_Z(owner.Turret_Facing().As_Radian32() - (moving ? base : 0.));
	} else if (!moving) matrix.Rotate_Z(base);
	const auto offset = matrix * Vector3(float(plan.forward),float(plan.lateral),float(plan.height));
	return owner.Render_Coord() + Coord(int(offset.X),-int(offset.Y),int(offset.Z));
}

void RecoveryOffset(const TechnoClass& owner,int& x,int& y,int& z) noexcept
{
	const auto* plan = Spawns(owner.Techno_Type_Class());
	if (!plan || !plan->recovery) return;
	const auto at = RecoveryPoint(owner,*plan);
	x += at.X - owner.PositionCoord.X;
	y += at.Y - owner.PositionCoord.Y;
	z += at.Z - owner.PositionCoord.Z;
}

static bool CanRecover(const TechnoClass& owner, const AircraftClass& plane, const SpawnPlan* plan)
{
	if (!plan || !plan->recovery) {
		if (int64_t(plane.PositionCoord.Z) - owner.PositionCoord.Z >= 20) return false;
		if (plane.Get_Cell() == owner.Get_Cell()) return true;
		if (owner.Fetch_RTTI() != RTTI_BUILDING) return false;
		// Multi-cell sites send returning aircraft to the foundation center,
		// which can lie on a cell boundary away from the placement cell.
		const Coord center = owner.Center_Coord();
		if (center.X == owner.PositionCoord.X && center.Y == owner.PositionCoord.Y) return false;
		return std::abs(int64_t(plane.PositionCoord.X) - center.X) <= 182 &&
			std::abs(int64_t(plane.PositionCoord.Y) - center.Y) <= 182;
	}
	const Coord point = RecoveryPoint(owner,*plan);
	const double dx = double(plane.PositionCoord.X)-point.X;
	const double dy = double(plane.PositionCoord.Y)-point.Y;
	const double dz = double(plane.PositionCoord.Z)-point.Z;
	if (plan->range >= 0) return dx*dx+dy*dy+dz*dz <= double(plan->range)*plan->range;
	if (owner.Fetch_RTTI() == RTTI_BUILDING &&
		GameExtensions::Battle::UnitRule(YR_B_RULE_RECOVERY_BOX,owner,&plane,1,0,1))
		return std::abs(dx)<=182 && std::abs(dy)<=182 && dz<20;
	return plane.Get_Cell()==point.As_Cell() && dz<20;
}
}

namespace {
using GameExtensions::Modules::Spawns;

void FillBay(SpawnManagerClass& manager, SpawnManagerClass::SpawnControl& bay, AircraftTypeClass* type)
{
	auto* plane = type ? static_cast<AircraftClass*>(type->Create_One_Of(manager.Owner->Owner_HouseClass())) : nullptr;
	bay.Unit = nullptr;
	bay.IsSpawnMissile = false;
	bay.Status = SPAWN_DEAD;
	bay.SpawnTimer = manager.RegenRate;
	if (!plane) return;
	if (!plane->IsInLimbo && !plane->Limbo()) {
		plane->Delete_Me();
		return;
	}
	plane->SpawnOwner = manager.Owner;
	bay.Unit = plane;
	bay.IsSpawnMissile = type->CustomMissile || type == Rule->V3Rocket.Type ||
		type == Rule->DMisl.Type || type == Rule->CMisl.Type;
	bay.Status = SPAWN_IDLE;
	bay.SpawnTimer = 0;
}

bool RepairDone(AbstractClass* target, unsigned flags)
{
	if (!(flags & YR_SPAWN_RECALL_GREEN)) return false;
	const auto* patient = As_Techno(target);
	if (!patient) return false;
	const auto ratio=patient->Get_Health_Ratio();
	return GameExtensions::Battle::UnitRule(YR_B_RULE_RECALL,*patient,nullptr,
		ratio>=Rule->ConditionGreen,0,1,0,0,ratio,Rule->ConditionGreen)!=0;
}

// A spawned aircraft can bank outside the battlefield. Recall it only
// when the target has also left, then wait for the target to return.
static bool PursuitBeyondMap(const AircraftClass& plane, const AbstractClass& target, bool returning)
{
	return !plane.IsKamikaze && !plane.Class->MissileSpawn && !plane.Class->CustomMissile &&
		(returning || !Map.In_Radar(plane.Get_Cell())) && !Map.In_Radar(target.Center_Coord());
}

static float PromotionStep(float current,float owner,int fraction)
{
	if (fraction==1000) return owner;
	if (fraction<=0 || fraction>1000) return current;
	return float(current+(double(owner)-current)*fraction/1000.);
}

void AttackNow(AircraftClass& plane, AbstractClass* target)
{
	plane.Assign_Target(target);
	plane.QueueMission(MISSION_ATTACK,true);
	plane.IsReturningFromAttackRun = false;
}

void SetMissileImpact(AircraftClass *unit, const Coord& point)
{
	ILocomotion *motion=unit->Locomotion;
	if (!motion) return;
	IPersistPtr persist(motion);
	CLSID id;
	if (persist && SUCCEEDED(persist->GetClassID(&id)) && id==LocomotionClass::CLSIDs::Rocket)
		static_cast<RocketLocomotionClass*>(motion)->Set_Spawn_Impact(point);
}

bool AssignScatteredMissile(AircraftClass *unit, AbstractClass *destination)
{
	if (!destination || !unit->Class->MissileSpawn || !Scen) return false;
	const auto *rule = GameExtensions::WeaponPolicy::ForType(unit->Class->Name());
	if (!rule || !rule->scatter_enabled || rule->scatter_min < 0 || rule->scatter_max < rule->scatter_min)
		return false;
	const int low = rule->scatter_min, high = rule->scatter_max;
	const Coord center = destination->As_Coord();
	Coord point = center;
	const int radius = high > low ? GameExtensions::B3::Aim(YR_AIM_RADIUS,unit->Class->Name(),
		unit->Fetch_ID(),Frame,0,Scen->RandomNumber(low,high),low,high) : high;
	if (radius > 0) {
		// Original RandomDouble draws from 1..INT_MAX, divided by 2^31.
		const double sample = GameExtensions::B3::Aim(YR_AIM_ANGLE,unit->Class->Name(),
			unit->Fetch_ID(),Frame,0,Scen->RandomNumber(1,INT_MAX),1,INT_MAX) / 2147483648.0;
		const double angle = sample * 6.2831853071795864769;
		const int64_t x = int64_t(center.X) + int(radius * std::cos(angle));
		const int64_t y = int64_t(center.Y) + int(radius * std::sin(angle));
		if (x >= 0 && x < MAP_CELL_W * CELL_LEPTON_W && y >= 0 && y < MAP_CELL_H * CELL_LEPTON_H) {
			const Coord candidate(int(x),int(y),center.Z);
			if (YR::Common::Space::Lookup(Map,candidate)) point = candidate;
		}
	}
	const auto *cell = YR::Common::Space::Lookup(Map,point);
	unit->Assign_Destination(cell ? const_cast<CellClass *>(cell) : destination, true);
	SetMissileImpact(unit,point);
	return true;
}
}
#endif

// SYNTHETIC: GAMEMD 0x006B6A00 SYMBOL
// _$E2
// SYNTHETIC: GAMEMD 0x006B6A30 SYMBOL
// _$E5
// SYNTHETIC: GAMEMD 0x006B6A50 SYMBOL
// _$E8
// SYNTHETIC: GAMEMD 0x006B6A70 SYMBOL
// _$E11
// SYNTHETIC: GAMEMD 0x006B6A90 SYMBOL
// _$E14
// SYNTHETIC: GAMEMD 0x006B6AB0 SYMBOL
// _$E17
// SYNTHETIC: GAMEMD 0x006B6AD0 SYMBOL
// _$E20
// SYNTHETIC: GAMEMD 0x006B6B10 SYMBOL
// _$E23
// SYNTHETIC: GAMEMD 0x006B6B40 SYMBOL
// _$E26
// SYNTHETIC: GAMEMD 0x006B6B70 SYMBOL
// _$E29
// SYNTHETIC: GAMEMD 0x006B6BA0 SYMBOL
// _$E32
// SYNTHETIC: GAMEMD 0x006B6BB0 SYMBOL
// _$E35
// SYNTHETIC: GAMEMD 0x006B6BD0 SYMBOL
// _$E38
// SYNTHETIC: GAMEMD 0x006B6BF0 SYMBOL
// _$E43

extern "C" const CLSID CLSID_SpawnManagerClass;

// SYNTHETIC: GAMEMD 0x006B6C10 SYMBOL
// _$E114
// SYNTHETIC: GAMEMD 0x006B6C50 SYMBOL
// _$E112
DynamicVectorClass<SpawnManagerClass *> SpawnManagers;

// FUNCTION: GAMEMD 0x006B6C90
SpawnManagerClass::SpawnManagerClass(TechnoClass * owner, AircraftTypeClass * type, int number, int regen, int reload) :
	SpawnedNodes(),
	UpdateTimer(),
	SpawnTimer()
{
	Owner = owner;
	SpawnType = type;
	SpawnCount = number;
	RegenRate = regen;
	ReloadRate = reload;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	auto* plan = Spawns(Owner->Techno_Type_Class());
#endif
	for (int index = 0; index < SpawnCount; index++) {
		SpawnControl * control = new SpawnControl;
		if (!control) {
			break;
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (!SpawnedNodes.Add(control)) { delete control; break; }
		const bool empty = plan && plan->initial >= 0 && index >= plan->initial;
		FillBay(*this,*control,empty ? nullptr : plan ? plan->Select(*this,index) : SpawnType);
#else
		control->Unit = (AircraftClass *)SpawnType->Create_One_Of(Owner->Owner_HouseClass());
		if (control->Unit) {
			if (
				SpawnType == Rule->V3Rocket.Type || SpawnType == Rule->DMisl.Type || SpawnType == Rule->CMisl.Type) {
				control->IsSpawnMissile = 1;
			} else {
				control->IsSpawnMissile = 0;
			}
			control->Unit->Limbo();
			control->Unit->SpawnOwner = Owner;
			control->Status = SPAWN_IDLE;
			control->SpawnTimer = 0;
			SpawnedNodes.Add(control);
		}
#endif
	}
	UpdateTimer = 20;
	Target = 0;
	NewTarget = 0;
	Status = 0;
	SpawnTimer = 0;
	SpawnManagers.Add(this);
}

// FUNCTION: GAMEMD 0x006B6EA0
SpawnManagerClass::SpawnManagerClass(void) :
	SpawnedNodes(),
	UpdateTimer(),
	SpawnTimer()
{
	Owner = 0;
	SpawnType = 0;
	SpawnCount = 0;
	UpdateTimer = 0;
	Target = 0;
	NewTarget = 0;
	Status = 0;
	SpawnTimer = 0;
	SpawnManagers.Add(this);
}

// FUNCTION: GAMEMD 0x006B6FA0
SpawnManagerClass::SpawnManagerClass(NoInitClass const & x) :
	AbstractClass(x),
	SpawnedNodes(),
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	UpdateTimer(x),
	SpawnTimer(x)
#else
	UpdateTimer(),
	SpawnTimer()
#endif
{
}

// FUNCTION: GAMEMD 0x006B7010
SpawnManagerClass::~SpawnManagerClass(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (GameActive && Owner) KillNodes();
	NativeSave::ClearOwnedNodes(SpawnedNodes);
#else
	if (GameActive) {
		KillNodes();
	}
	for (int index = SpawnedNodes.Count() - 1; index >= 0; index--) {
		delete SpawnedNodes[index];
	}
	SpawnedNodes.Delete_All();
#endif
	SpawnManagers.Delete(this);
}

// FUNCTION: GAMEMD 0x006B7100
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
void SpawnManagerClass::KillNodes(void) { KillNodes(false); }
void SpawnManagerClass::KillNodes(bool preserveDocked)
#else
void SpawnManagerClass::KillNodes(void)
#endif
{
	int delay = (Owner->Strength > 0 && Owner->IsActive) ? 0 : RegenRate;
	for (int index = SpawnedNodes.Count() - 1; index >= 0; index--) {
		if (SpawnedNodes[index]->Status == SPAWN_DEAD) {
			continue;
		}
		if (SpawnedNodes[index]->Status == SPAWN_IDLE || SpawnedNodes[index]->Status == SPAWN_RELOADING) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (preserveDocked) continue;
#endif
			SpawnedNodes[index]->Status = SPAWN_DEAD;
			SpawnedNodes[index]->Unit->Delete_Me();
			SpawnedNodes[index]->Unit = 0;
			YR_LINKS_CHANGED(Owner);
			SpawnedNodes[index]->SpawnTimer = delay;
		} else if (SpawnedNodes[index]->Status == SPAWN_TAKEOFF) {
			KamikazeInstance.Remove(SpawnedNodes[index]->Unit);
			SpawnedNodes[index]->Status = SPAWN_DEAD;
			SpawnedNodes[index]->Unit->Delete_Me();
			SpawnedNodes[index]->Unit = 0;
			YR_LINKS_CHANGED(Owner);
			SpawnedNodes[index]->SpawnTimer = delay;
		} else {
			SpawnedNodes[index]->Status = SPAWN_DEAD;
			KamikazeInstance.Add(SpawnedNodes[index]->Unit, Target);
			SpawnedNodes[index]->Unit = 0;
			YR_LINKS_CHANGED(Owner);
			SpawnedNodes[index]->SpawnTimer = delay;
		}
	}
}

char const * DAT_00840098 = "V3TAKOFF";
int DAT_0084009C = 40;
int DAT_008400A0 = 40;

// FUNCTION: GAMEMD 0x006B7230
void SpawnManagerClass::AI()
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!Owner || !Owner->House) return;
	if (!Target && UpdateTimer.Value()) return;
	auto* plan = Spawns(Owner->Techno_Type_Class());
	const unsigned flags = plan ? plan->flags : 0;
	if (Target && (flags & YR_SPAWN_LIMIT_RANGE)) {
		const int limit = Owner->Veterancy.Is_Elite() ? plan->eliteRange : plan->normalRange;
		if (Owner->Distance(Target)>limit) {
			auto* pending = NewTarget;
			ResetTarget();
			if (pending) SetTarget(pending);
		}
	}
#endif
	if (UpdateTimer.Value()) return;
	UpdateTimer = 10;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const bool offline = (flags & YR_SPAWN_POWER_LOSS) && Owner->Fetch_RTTI()==RTTI_BUILDING && !Owner->IsPowerOnline();
	if (offline && (Target || NewTarget || Status)) ResetTarget();
	if (flags & YR_SPAWN_RECALL_GREEN) {
		if (NewTarget) UpdateTarget();
		if (RepairDone(Target,flags)) ResetTarget();
	}
#endif

	for (int i = 0; i < SpawnedNodes.Count(); i++) {
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
		bool burst = false;
#endif
		AircraftClass *unit = SpawnedNodes[i]->Unit;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// Also cover a loaded offline manager and a preparing plane
		// which entered the returning state after the power event.
		if (offline && unit && (SpawnedNodes[i]->Status==SPAWN_ATTACKING || SpawnedNodes[i]->Status==SPAWN_RETURNING)) {
			if (!GameExtensions::Modules::HitAirborne(*Owner,*this,*unit)) return;
			continue;
		}
		// Fold the docked predicate into the existing pass. A fresh
		// launch may otherwise spend ten frames waiting for a shorter delay.
		if (plan && plan->delay>=0 && plan->delay<10 && Status==1 &&
			(SpawnedNodes[i]->Status==SPAWN_IDLE || SpawnedNodes[i]->Status==SPAWN_RELOADING))
			UpdateTimer = plan->delay;
		if (unit && (flags & YR_SPAWN_PROMOTE) && unit->Veterancy.Experience < Owner->Veterancy.Experience) {
			const auto current=unit->Veterancy.Experience;
			const auto owner=Owner->Veterancy.Experience;
			const int fraction=GameExtensions::Battle::UnitRule(YR_B_RULE_PROMOTE,*unit,Owner,
				1000,0,1000,0,0,current,owner);
			unit->Veterancy.Experience=PromotionStep(current,owner,fraction);
		}
#endif
		switch (SpawnedNodes[i]->Status) {
		case 0: {
			if (Target == 0 || SpawnTimer.Value() || Status == 2 ||
				Owner->House->IonSensitivesShouldBeOffline()) {
				break;
			}
			if (SpawnedNodes[i]->IsSpawnMissile == 1) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					auto *carrier = As_Foot(Owner);
					if (carrier && carrier->Locomotion &&
						(carrier->Locomotion->Is_Moving_Now() ||
							(carrier->Locomotion->Is_Moving() && !JumpjetLocomotionClass::From(carrier->Locomotion)))) break;
#else
				if (((FootClass *)Owner)->Locomotion.operator->()->Is_Moving()) {
					break;
				}
				if (((FootClass *)Owner)->Locomotion.operator->()->Is_Moving_Now()) {
					break;
				}
#endif
			}
			if (Owner != NULL && (Owner->AbstractFlags & 4) &&
				As_Foot(Owner)->IsAttackedByLocomotor) {
				break;
			}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			const auto* primary = Owner->Get_Class_Weapon_Data(0);
			const int slot = primary && primary->Weapon && primary->Weapon->Spawner ? 0 : 1;
			const auto* launcher = slot ? Owner->Get_Class_Weapon_Data(slot) : primary;
			if (!launcher || !launcher->Weapon || !launcher->Weapon->Spawner) break;
			const int savedBurst = Owner->BurstIndex;
			const bool alternate = SpawnedNodes[i]->IsSpawnMissile && (flags & YR_SPAWN_BURST_OFFSETS);
			const int port = alternate ? GameExtensions::B3::SpawnPort(Owner->Techno_Type_Class()->Name(),
				Owner->Fetch_ID(),Frame,launcher->Weapon->Fetch_ID(),i,launcher->Weapon->Burst) : 0;
			if (plan && plan->delay >= 0) SpawnTimer = plan->delay;
			else
#endif
			if (Owner->Techno_Type_Class()->MissileSpawn) {
				SpawnTimer = 9;
			} else {
				SpawnTimer = 20;
			}
			if (SpawnedNodes[i]->IsSpawnMissile == 1) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				auto* weapon = launcher->Weapon;
#else
				WeaponTypeClass *weapon =
					Owner->Get_Class_Weapon_Data(0)->Weapon;
#endif
				if (weapon != 0 && weapon->Burst > 1) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					Owner->BurstIndex = alternate ? port : i & 1;
#else
					burst = true;
					Owner->BurstIndex = i & 1;
#endif
				}
			}
			SpawnedNodes[i]->Status = 2;
			{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				Coord coord = alternate ? Owner->Fire_Coord(-1 - port, Coord(0,0,0))
					: Owner->Fire_Coord(slot, Owner->BurstIndex ? Owner->Techno_Type_Class()->SecondSpawnOffset : Coord(0,0,0));
				Owner->BurstIndex = savedBurst;
				coord.Z += 10;
				const bool cruise = unit->Class == Rule->CMisl.Type;
				if (cruise) {
					coord.X -= DAT_0084009C;
					coord.Y -= DAT_008400A0;
				}
				auto facing = (flags & YR_SPAWN_TURRET_FACING) && Owner->Is_Turret_Equipped()
					? Owner->SecondaryFacing.Current() : Owner->PrimaryFacing.Current();
				if (!unit->Unlimbo(coord, facing.As_Dir256())) {
					if (SpawnedNodes[i]->Unit == unit) SpawnedNodes[i]->Status = SPAWN_IDLE;
					SpawnTimer = 0;
					break;
				}
				if (SpawnedNodes[i]->Unit != unit) break;
				if (cruise) unit->Class->Missile_Takeoff(unit->PositionCoord);
#else
				WeaponDataStruct const *data =
					Owner->Get_Class_Weapon_Data(0);
				int which = 0;
				Coord coord = Point3D(0, 0, 0);
				if (!data->Weapon->Spawner) which = 1;
				if (Owner->BurstIndex) {
					coord = Owner->Fire_Coord(
						which, Owner->Techno_Type_Class()->SecondSpawnOffset);
				} else {
					coord = Owner->Fire_Coord(which, Coord(0, 0, 0));
				}
				coord.Z += 10;
				if (SpawnType == Rule->CMisl.Type) {
					coord.X -= DAT_0084009C;
					coord.Y -= DAT_008400A0;
				}
				unit->Unlimbo(
					coord, Owner->PrimaryFacing.Current().As_Dir256());
				if (SpawnType == Rule->CMisl.Type) {
					new AnimClass(
						AnimTypes[AnimTypeClass::From_Name(DAT_00840098)],
						unit->PositionCoord, 2, 1,
						ShapeFlags_Type(0x600), -10, false);
				}
#endif
			}
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
			if (burst) {
				Owner->BurstIndex = 0;
			}
#endif
			if (SpawnedNodes[i]->IsSpawnMissile == 1) {
				if (NewTarget != 0) {
					Target = NewTarget;
					NewTarget = 0;
					YR_LINKS_CHANGED(Owner);
				}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				const int trace=unit->Class->MissileSpawn ?
					GameExtensions::Modules::Movement(*unit->Class,YR_MOVE_TRACE_MISSILE,-1) : -1;
				if (!(trace>0 || (trace==0 && Target && Target->In_Air())) && !AssignScatteredMissile(unit,Target)) {
					// Navigation may use a dock or cell center. The rocket must hit the actual aim point.
					auto* object=Target && Target->Is_Object() ? static_cast<ObjectClass*>(Target) : nullptr;
					const Coord point=object ? object->Target_Coord() : COORD_NONE;
					unit->Assign_Destination(Target,1);
					if (object && unit->NavCom==object && trace<0) SetMissileImpact(unit,point);
				}
#else
				unit->Assign_Destination(Target, 1);
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			} else if (flags & YR_SPAWN_ATTACK_NOW) {
				AttackNow(*unit,Target);
				break;
#endif
			} else {
				CellClass &cell = Map[Owner->Get_Cell()];
				unit->Assign_Destination(&cell.Adjacent_Cell(FACING_N), 1);
			}
			unit->QueueMission(MISSION_MOVE, false);
			break;

		}
		case 1:
			if (!SpawnedNodes[i]->SpawnTimer.Value()) {
				UnlinkPointer(unit);
			}
			break;

		case 2:
			if (SpawnedNodes[i]->IsSpawnMissile == 1) {
				break;
			}
			if (NewTarget != 0) {
				Target = NewTarget;
				NewTarget = 0;
				YR_LINKS_CHANGED(Owner);
			}
			if (Target == 0) {
				unit->Assign_Destination(Owner, 1);
				unit->Assign_Target(0);
				unit->QueueMission(MISSION_MOVE, false);
				SpawnedNodes[i]->Status = 4;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			} else if (flags & YR_SPAWN_ATTACK_NOW) {
				AttackNow(*unit,Target);
#endif
			} else {
				CellClass &cell = Map[Owner->Get_Cell()];
				unit->Assign_Destination(&cell.Adjacent_Cell(FACING_S), 1);
				unit->QueueMission(MISSION_MOVE, false);
			}
			break;

		case 3:
			if (NewTarget != 0) {
				Target = NewTarget;
				NewTarget = 0;
				YR_LINKS_CHANGED(Owner);
			}
			if (unit->Ammo == 0 || Target == 0
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				|| PursuitBeyondMap(*unit, *Target, false)
#endif
			) {
				unit->Assign_Destination(Owner, 1);
				unit->Assign_Target(0);
				unit->QueueMission(MISSION_MOVE, false);
				SpawnedNodes[i]->Status = 4;
			} else {
				SpawnedNodes[i]->Unit->Assign_Target(Target);
				SpawnedNodes[i]->Unit->QueueMission(MISSION_ATTACK, false);
			}
			break;

		case 4:
			if (NewTarget != 0) {
				Target = NewTarget;
				NewTarget = 0;
				YR_LINKS_CHANGED(Owner);
			}
			if (unit->Ammo > 0 && Target != 0
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				&& !PursuitBeyondMap(*unit, *Target, true)
#endif
			) {
				SpawnedNodes[i]->Status = 3;
				SpawnedNodes[i]->Unit->Assign_Target(Target);
				SpawnedNodes[i]->Unit->QueueMission(MISSION_ATTACK, false);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			} else if (GameExtensions::Modules::CanRecover(*Owner,*unit,plan)) {
				const auto at = unit->PositionCoord;
				if (!YR::Game::PassengerLimbo::Enter(*unit) || SpawnedNodes[i]->Unit!=unit) break;
				if ((plan && plan->recovery) || Owner->Fetch_RTTI() == RTTI_BUILDING)
					unit->Set_Coord(Owner->PositionCoord);
				if (plan && plan->recovery) {
					if (!plan->animations.empty()) {
						const auto& ids = plan->animations;
						const int id = ids[ids.size()==1 ? 0 : Scen->RandomNumber(0,int(ids.size())-1)];
						if (unsigned(id)<unsigned(AnimTypes.Count()) && AnimTypes[id])
							if (auto* anim=new AnimClass(AnimTypes[id],at)) GameExtensions::Battle::BindInvoker(*anim,unit);
					}
				}
#else
			} else if (unit->Get_Cell() == Owner->Get_Cell() &&
					   unit->PositionCoord.Z - Owner->PositionCoord.Z < 20) {
				unit->Limbo();
#endif
				SpawnedNodes[i]->Status = 6;
				SpawnedNodes[i]->SpawnTimer = ReloadRate;
			} else {
				unit->Assign_Destination(Owner, 1);
				unit->Assign_Target(0);
				unit->QueueMission(MISSION_MOVE, false);
			}
			break;

		case 6:
			if (!SpawnedNodes[i]->SpawnTimer.Value()) {
				SpawnedNodes[i]->Status = 0;
				unit->Ammo = unit->Class->MaxAmmo;
				unit->EstimatedHealth = unit->Strength =
					unit->Class->MaxStrength;
			}
			break;

		case 7:
			if (!SpawnedNodes[i]->SpawnTimer.Value()) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				FillBay(*this,*SpawnedNodes[i],plan ? plan->Select(*this,-1) : SpawnType);
				YR_LINKS_CHANGED(Owner);
#else
				SpawnedNodes[i]->Unit = (AircraftClass *)
					SpawnType->Create_One_Of(Owner->Owner_HouseClass());
				YR_LINKS_CHANGED(Owner);
				if (
				SpawnType == Rule->V3Rocket.Type ||
					SpawnType == Rule->DMisl.Type ||
					SpawnType == Rule->CMisl.Type) {
					SpawnedNodes[i]->IsSpawnMissile = 1;
				} else {
					SpawnedNodes[i]->IsSpawnMissile = 0;
				}
				SpawnedNodes[i]->Unit->Limbo();
				SpawnedNodes[i]->Unit->SpawnOwner = Owner;
				SpawnedNodes[i]->Status = 0;
#endif
			}
			break;
		}
	}

	bool flag = false;
	switch (Status) {
	case 0:
		if (NewTarget != 0) {
			Target = NewTarget;
			NewTarget = 0;
			YR_LINKS_CHANGED(Owner);
		}
		if (Target != 0) {
			if (!Owner->IsCloseEnoughToAttack(Target)) {
				ResetTarget();
				return;
			}
			Status = 1;
		}
		break;

	case 1: {
		if (Target == 0) {
			ResetTarget();
			return;
		}
		int index;
		for (index = 0; index < SpawnedNodes.Count(); index++) {
			int status = SpawnedNodes[index]->Status;
			if (status != 2 && status != 7) {
				return;
			}
		}
		for (index = 0; index < SpawnedNodes.Count(); index++) {
			if (SpawnedNodes[index]->Status == 2) {
				if (
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					SpawnedNodes[index]->Unit->Class->CustomMissile ||
#endif
					SpawnedNodes[index]->Unit->Class->MissileSpawn) {
					flag = true;
					KamikazeInstance.Add(SpawnedNodes[index]->Unit, Target);
					KamikazeInstance.UpdateTimer = 2;
					if (SpawnedNodes[index]->IsSpawnMissile == 1) {
						SpawnedNodes[index]->Status = 1;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						const auto* launched = SpawnedNodes[index]->Unit->Class;
						if (launched->CustomMissile) {
							SpawnedNodes[index]->SpawnTimer = launched->Missile.PauseFrames + launched->Missile.TiltFrames;
						} else if (launched == Rule->V3Rocket.Type) {
#else
						if (SpawnType == Rule->V3Rocket.Type) {
#endif
							SpawnedNodes[index]->SpawnTimer =
								Rule->V3Rocket.PauseFrames +
								Rule->V3Rocket.TiltFrames;
						} else {
							SpawnedNodes[index]->SpawnTimer =
								Rule->DMisl.PauseFrames +
								Rule->DMisl.TiltFrames;
						}
					} else {
						UnlinkPointer(SpawnedNodes[index]->Unit);
					}
				} else {
					SpawnedNodes[index]->Status = 3;
					SpawnedNodes[index]->Unit->Assign_Target(Target);
					SpawnedNodes[index]->Unit->QueueMission(
						MISSION_ATTACK, false);
				}
			}
		}
		if (flag) {
			ResetTarget();
		}
		Status = 2;
		break;
	}

	case 2: {
		flag = true;
		for (int index = 0; index < SpawnedNodes.Count(); index++) {
			int status = SpawnedNodes[index]->Status;
			if (status == 3 || status == 4) {
				flag = false;
			}
		}
		if (flag) {
			Status = 0;
		}
		break;
	}
	}
}

// FUNCTION: GAMEMD 0x006B7B90
void SpawnManagerClass::SetTarget(AbstractClass * target)
{
	if (target != Target) {
		NewTarget = target;
		YR_LINKS_CHANGED(Owner);
	}
}

// FUNCTION: GAMEMD 0x006B7BB0
void SpawnManagerClass::ResetTarget(void)
{
	for (int index = 0; index < SpawnedNodes.Count(); index++) {
		SpawnControl * node = SpawnedNodes[index];
		if (node->Status == SPAWN_PREPARING && node->Unit->Class->MissileSpawn) {
			KamikazeInstance.Add(node->Unit, Target);
			KamikazeInstance.UpdateTimer = 2;
			UnlinkPointer(SpawnedNodes[index]->Unit);
		}
	}
	Status = 0;
	NewTarget = 0;
	Target = 0;
	YR_LINKS_CHANGED(Owner);
}

// FUNCTION: GAMEMD 0x006B7C40
bool SpawnManagerClass::UpdateTarget(void)
{
	if (NewTarget) {
		Target = NewTarget;
		NewTarget = 0;
		YR_LINKS_CHANGED(Owner);
		return true;
	}
	return false;
}

// FUNCTION: GAMEMD 0x006B7C60
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
void SpawnManagerClass::UnlinkPointer(AbstractClass * ptr, bool removed)
#else
void SpawnManagerClass::UnlinkPointer(AbstractClass * ptr)
#endif
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!ptr) return;
#endif
	if (ptr == Target) {
		Target = 0;
		YR_LINKS_CHANGED(Owner);
		if (!NewTarget) {
			ResetTarget();
		}
		return;
	}
	if (ptr == NewTarget) {
		NewTarget = 0;
		YR_LINKS_CHANGED(Owner);
		return;
	}
	for (int index = SpawnedNodes.Count() - 1; index >= 0; index--) {
		if (ptr == SpawnedNodes[index]->Unit) {
			SpawnControl * node = SpawnedNodes[index];
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			// The final expiry notification precedes strength/active-state changes.
			if (!removed && node->Unit->Strength > 0 && !node->Unit->IsKamikaze && node->IsSpawnMissile != 1) {
#else
			if (node->Unit->Strength > 0 && !node->Unit->IsKamikaze && node->IsSpawnMissile != 1) {
#endif
				return;
			}
			node->Unit = 0;
			YR_LINKS_CHANGED(Owner);
			SpawnedNodes[index]->Status = SPAWN_DEAD;
			SpawnedNodes[index]->SpawnTimer = RegenRate;
			return;
		}
	}
	if (ptr == Owner) {
		KillNodes();
		ResetTarget();
	}
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/spawn_acquisition.inc"
#endif
// FUNCTION: GAMEMD 0x006B7D30
int SpawnManagerClass::CountAliveSpawns(void)
{
	int count = 0;
	for (int index = 0; index < SpawnedNodes.Count(); index++) {
		if (SpawnedNodes[index]->Status != SPAWN_DEAD) {
			count++;
		}
	}
	return count;
}

// FUNCTION: GAMEMD 0x006B7D50
int SpawnManagerClass::CountDockedSpawns(void)
{
	int count = 0;
	for (int index = 0; index < SpawnedNodes.Count(); index++) {
		int status = SpawnedNodes[index]->Status;
		if (status == SPAWN_RELOADING || status == SPAWN_IDLE) {
			count++;
		}
	}
	return count;
}

// FUNCTION: GAMEMD 0x006B7D80
int SpawnManagerClass::CountLaunchingSpawns(void)
{
	int count = 0;
	for (int index = 0; index < SpawnedNodes.Count(); index++) {
		SpawnControl * node = SpawnedNodes[index];
		if (node->Status == SPAWN_TAKEOFF) {
			count++;
		}
		if (node->Status == SPAWN_PREPARING && node->Unit && !node->Unit->IsInLimbo && node->Unit->Techno_Type_Class()->MissileSpawn) {
			count++;
		}
	}
	return count;
}

// FUNCTION: GAMEMD 0x006B7DE0
void SpawnManagerClass::Compute_CRC(CRCEngine & crc) const
{
	BASECLASS::Compute_CRC(crc);
	crc(Status);
	if (NewTarget) {
		crc(NewTarget->Fetch_ID());
	}
	if (Target) {
		crc(Target->Fetch_ID());
	}
	crc((int)SpawnTimer);
	crc((int)UpdateTimer);
	crc(SpawnedNodes.Count());
	crc(SpawnCount);
	if (SpawnType) {
		crc(SpawnType->Fetch_ID());
	}
	if (Owner) {
		crc(Owner->Fetch_ID());
	}
}

// FUNCTION: GAMEMD 0x006B7ED0
HRESULT STDMETHODCALLTYPE SpawnManagerClass::GetClassID(CLSID * retval)
{
	if (retval == NULL) return(E_POINTER);
	*retval = CLSID_SpawnManagerClass;
	return(S_OK);
}

// FUNCTION: GAMEMD 0x006B7F10
HRESULT STDMETHODCALLTYPE SpawnManagerClass::Load(IStream * stream)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	NativeSave::ClearOwnedNodes(SpawnedNodes);
	HRESULT result = BASECLASS::Load(stream);
	if (FAILED(result)) return result;
	new (this) SpawnManagerClass(NoInitClass());
	Swizzle_Pointer(&Owner);
	Swizzle_Pointer(&SpawnType);
	Swizzle_Pointer(&Target);
	Swizzle_Pointer(&NewTarget);
	return NativeSave::LoadOwnedNodes(stream, SpawnedNodes, &SpawnControl::Unit, RTTI_AIRCRAFT);
#else
	int count;
	HRESULT result = BASECLASS::Load(stream);
	if (SUCCEEDED(result)) {
		new (this) SpawnManagerClass(NoInitClass());
		result = stream->Read(&count, sizeof(count), NULL);
		if (SUCCEEDED(result)) {
			new (&SpawnedNodes) DynamicVectorClass<SpawnControl *>();
			int index;
			for (index = 0; index < count; index++) {
				SpawnControl * node = new SpawnControl;
				result = stream->Read(node, sizeof(SpawnControl), NULL);
				if (FAILED(result)) {
					return result;
				}
				SpawnedNodes.Add(node);
			}
			for (index = 0; index < count; index++) {
				Swizzle_Pointer(&SpawnedNodes[index]->Unit);
			}
			Swizzle_Pointer(&Owner);
			Swizzle_Pointer(&SpawnType);
			Swizzle_Pointer(&Target);
			Swizzle_Pointer(&NewTarget);
		}
	}
	return result;
#endif
}

// FUNCTION: GAMEMD 0x006B80B0
HRESULT STDMETHODCALLTYPE SpawnManagerClass::Save(IStream * stream, BOOL cleardirty)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	HRESULT result = BASECLASS::Save(stream, FALSE);
	if (SUCCEEDED(result)) result = NativeSave::SaveOwnedNodes(stream, SpawnedNodes);
	if (SUCCEEDED(result) && cleardirty) Dirty = false;
	return result;
#else
	HRESULT result = BASECLASS::Save(stream, cleardirty);
	if (SUCCEEDED(result)) {
		int count = SpawnedNodes.Count();
		result = stream->Write(&count, sizeof(count), NULL);
		if (SUCCEEDED(result)) {
			for (int index = 0; index < count; index++) {
				result = stream->Write(SpawnedNodes[index], sizeof(SpawnControl), NULL);
				if (FAILED(result)) {
					break;
				}
			}
		}
	}
	return result;
#endif
}

// FUNCTION: GAMEMD 0x006B8120
int SpawnManagerClass::Fetch_Object_Size(void) const
{
	return(sizeof(*this));
}

// FUNCTION: GAMEMD 0x006B8130
RTTIType SpawnManagerClass::Fetch_RTTI(void) const
{
	return(RTTI_SPAWNMANAGER);
}

// SYNTHETIC: GAMEMD 0x006B8140
// ??_GSpawnManagerClass@@UAEPAXI@Z

// TEMPLATE: GAMEMD 0x006B8160
// ?Clear@?$DynamicVectorClass@PAUSpawnControl@SpawnManagerClass@@@@UAEXXZ
// TEMPLATE: GAMEMD 0x006B8190
// ?ID@?$DynamicVectorClass@PAUSpawnControl@SpawnManagerClass@@@@UAEHPBQAUSpawnControl@SpawnManagerClass@@@Z
// TEMPLATE: GAMEMD 0x006B81B0
// ?GetItem@?$VectorClass@PAUSpawnControl@SpawnManagerClass@@@@UBEPAUSpawnControl@SpawnManagerClass@@H@Z

// TEMPLATE: GAMEMD 0x006B81C0
// ?Clear@?$DynamicVectorClass@PAVSpawnManagerClass@@@@UAEXXZ
// TEMPLATE: GAMEMD 0x006B81F0
// ?ID@?$DynamicVectorClass@PAVSpawnManagerClass@@@@UAEHPBQAVSpawnManagerClass@@@Z
// TEMPLATE: GAMEMD 0x006B8210
// ?GetItem@?$VectorClass@PAVSpawnManagerClass@@@@UBEPAVSpawnManagerClass@@H@Z

// TEMPLATE: GAMEMD 0x006B8220
// ??8?$VectorClass@PAUSpawnControl@SpawnManagerClass@@@@UBE_NABV0@@Z
// TEMPLATE: GAMEMD 0x006B8260
// ?Resize@?$VectorClass@PAUSpawnControl@SpawnManagerClass@@@@UAE_NHPBQAUSpawnControl@SpawnManagerClass@@@Z
// TEMPLATE: GAMEMD 0x006B8310
// ?Clear@?$VectorClass@PAUSpawnControl@SpawnManagerClass@@@@UAEXXZ
// TEMPLATE: GAMEMD 0x006B8340
// ?ID@?$VectorClass@PAUSpawnControl@SpawnManagerClass@@@@UAEHABQAUSpawnControl@SpawnManagerClass@@@Z
// TEMPLATE: GAMEMD 0x006B8380
// ?ID@?$VectorClass@PAUSpawnControl@SpawnManagerClass@@@@UAEHPBQAUSpawnControl@SpawnManagerClass@@@Z

// TEMPLATE: GAMEMD 0x006B83A0
// ??0?$DynamicVectorClass@PAUSpawnControl@SpawnManagerClass@@@@QAE@IPBQAUSpawnControl@SpawnManagerClass@@@Z

// TEMPLATE: GAMEMD 0x006B8400
// ?Resize@?$DynamicVectorClass@PAUSpawnControl@SpawnManagerClass@@@@UAE_NHPBQAUSpawnControl@SpawnManagerClass@@@Z
// TEMPLATE: GAMEMD 0x006B84B0
// ?ID@?$DynamicVectorClass@PAUSpawnControl@SpawnManagerClass@@@@UAEHABQAUSpawnControl@SpawnManagerClass@@@Z

// TEMPLATE: GAMEMD 0x006B84E0
// ??8?$VectorClass@PAVSpawnManagerClass@@@@UBE_NABV0@@Z
// TEMPLATE: GAMEMD 0x006B8520
// ?Resize@?$VectorClass@PAVSpawnManagerClass@@@@UAE_NHPBQAVSpawnManagerClass@@@Z
// TEMPLATE: GAMEMD 0x006B85D0
// ?Clear@?$VectorClass@PAVSpawnManagerClass@@@@UAEXXZ
// TEMPLATE: GAMEMD 0x006B8600
// ?ID@?$VectorClass@PAVSpawnManagerClass@@@@UAEHABQAVSpawnManagerClass@@@Z
// TEMPLATE: GAMEMD 0x006B8640
// ?ID@?$VectorClass@PAVSpawnManagerClass@@@@UAEHPBQAVSpawnManagerClass@@@Z
// TEMPLATE: GAMEMD 0x006B8660
// ?Resize@?$DynamicVectorClass@PAVSpawnManagerClass@@@@UAE_NHPBQAVSpawnManagerClass@@@Z
// TEMPLATE: GAMEMD 0x006B8710
// ?ID@?$DynamicVectorClass@PAVSpawnManagerClass@@@@UAEHABQAVSpawnManagerClass@@@Z
// SYNTHETIC: GAMEMD 0x006B8740
// ??_G?$VectorClass@PAUSpawnControl@SpawnManagerClass@@@@UAEPAXI@Z
// SYNTHETIC: GAMEMD 0x006B8790
// ??_G?$DynamicVectorClass@PAUSpawnControl@SpawnManagerClass@@@@UAEPAXI@Z
// SYNTHETIC: GAMEMD 0x006B87E0
// ??_G?$VectorClass@PAVSpawnManagerClass@@@@UAEPAXI@Z
// SYNTHETIC: GAMEMD 0x006B8830
// ??_G?$DynamicVectorClass@PAVSpawnManagerClass@@@@UAEPAXI@Z
// TEMPLATE: GAMEMD 0x006B8880
// ??0?$VectorClass@PAUSpawnControl@SpawnManagerClass@@@@QAE@HPBQAUSpawnControl@SpawnManagerClass@@@Z
