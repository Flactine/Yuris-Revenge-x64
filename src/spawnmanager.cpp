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
#include "game/extensions/weapon_runtime.h"
#include "scenario.h"
#include "rocket.h"
#include <cmath>
#include <climits>

namespace {
bool AssignScatteredMissile(AircraftClass *unit, AbstractClass *destination)
{
	if (!destination || !unit->Class->MissileSpawn || !Scen) return false;
	const auto *rule = GameExtensions::WeaponPolicy::ForType(unit->Class->Name());
	if (!rule || !rule->scatter_enabled || rule->scatter_min < 0 || rule->scatter_max < rule->scatter_min)
		return false;
	const int low = rule->scatter_min, high = rule->scatter_max;
	const Coord center = destination->As_Coord();
	Coord point = center;
	const int radius = high > low ? Scen->RandomNumber(low,high) : high;
	if (radius > 0) {
		// Original RandomDouble draws from 1..INT_MAX, divided by 2^31.
		const double sample = Scen->RandomNumber(1,INT_MAX) / 2147483648.0;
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
	ILocomotion *motion = unit->Locomotion;
	if (motion) {
		IPersistPtr persist(motion);
		CLSID id;
		if (persist && SUCCEEDED(persist->GetClassID(&id)) && id == LocomotionClass::CLSIDs::Rocket)
			static_cast<RocketLocomotionClass *>(motion)->Set_Spawn_Impact(point);
	}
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
	for (int index = 0; index < SpawnCount; index++) {
		SpawnControl * control = new SpawnControl;
		if (!control) {
			break;
		}
		control->Unit = (AircraftClass *)SpawnType->Create_One_Of(Owner->Owner_HouseClass());
		if (control->Unit) {
			if (
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				SpawnType->CustomMissile ||
#endif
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
	if (UpdateTimer.Value()) {
		return;
	}
	UpdateTimer = 10;

	for (int i = 0; i < SpawnedNodes.Count(); i++) {
		bool burst = false;
		AircraftClass *unit = SpawnedNodes[i]->Unit;
		switch (SpawnedNodes[i]->Status) {
		case 0:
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
			if (Owner->Techno_Type_Class()->MissileSpawn) {
				SpawnTimer = 9;
			} else {
				SpawnTimer = 20;
			}
			if (SpawnedNodes[i]->IsSpawnMissile == 1) {
				WeaponTypeClass *weapon =
					Owner->Get_Class_Weapon_Data(0)->Weapon;
				if (weapon != 0 && weapon->Burst > 1) {
					burst = true;
					Owner->BurstIndex = i & 1;
				}
			}
			SpawnedNodes[i]->Status = 2;
			{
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
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					SpawnType->Missile_Takeoff(unit->PositionCoord);
#else
					new AnimClass(
						AnimTypes[AnimTypeClass::From_Name(DAT_00840098)],
						unit->PositionCoord, 2, 1,
						ShapeFlags_Type(0x600), -10, false);
#endif
				}
			}
			if (burst) {
				Owner->BurstIndex = 0;
			}
			if (SpawnedNodes[i]->IsSpawnMissile == 1) {
				if (NewTarget != 0) {
					Target = NewTarget;
					NewTarget = 0;
					YR_LINKS_CHANGED(Owner);
				}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (!AssignScatteredMissile(unit,Target))
#endif
				unit->Assign_Destination(Target, 1);
			} else {
				CellClass &cell = Map[Owner->Get_Cell()];
				unit->Assign_Destination(&cell.Adjacent_Cell(FACING_N), 1);
			}
			unit->QueueMission(MISSION_MOVE, false);
			break;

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
			if (unit->Ammo == 0 || Target == 0) {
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
			if (unit->Ammo > 0 && Target != 0) {
				SpawnedNodes[i]->Status = 3;
				SpawnedNodes[i]->Unit->Assign_Target(Target);
				SpawnedNodes[i]->Unit->QueueMission(MISSION_ATTACK, false);
			} else if (unit->Get_Cell() == Owner->Get_Cell() &&
					   unit->PositionCoord.Z - Owner->PositionCoord.Z < 20) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				// Docking sends a full detach just like deletion. Keep this live
				// plane associated with its bay during that notification only.
				YR::Game::PassengerLimbo::Enter(*unit);
#else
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
				SpawnedNodes[i]->Unit = (AircraftClass *)
					SpawnType->Create_One_Of(Owner->Owner_HouseClass());
				YR_LINKS_CHANGED(Owner);
				if (
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				SpawnType->CustomMissile ||
#endif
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
					SpawnType->CustomMissile ||
#endif
					SpawnedNodes[index]->Unit->Class->MissileSpawn) {
					flag = true;
					KamikazeInstance.Add(SpawnedNodes[index]->Unit, Target);
					KamikazeInstance.UpdateTimer = 2;
					if (SpawnedNodes[index]->IsSpawnMissile == 1) {
						SpawnedNodes[index]->Status = 1;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						if (SpawnType->CustomMissile) {
							SpawnedNodes[index]->SpawnTimer = SpawnType->Missile.PauseFrames + SpawnType->Missile.TiltFrames;
						} else
#endif
						if (SpawnType == Rule->V3Rocket.Type) {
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
