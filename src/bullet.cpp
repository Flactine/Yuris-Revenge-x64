// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#define INCLUDE_COM
#include "always.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/passenger_limbo.h"
#include "game/ares_triggers.h"
#include "shapeset.h"
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/ares_firestorm.h"
#include "game/ares_flight.h"
#endif
#include "globals.h"
#include "geometry.h"
#include "bullet.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/extensions/weapon_visual.h"
#include "game/extensions/slot_runtime.h"
#include "game/extensions/directional_hit.h"
#include "game/extensions/counter_runtime.h"
#include "game/extensions/unit_runtime.h"
#include "game/extensions/sea_coverage.h"
#include <cmath>
#include "game/extensions/environment_runtime.h"
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "ionblast.h"
#include "lightstorm.h"
#endif
#include "_convert.h"
#include "_map.h"
#include "_rules.h"
#include "_surface.h"
#include "_tactica.h"
#include "aircraft.h"
#include "anim.h"
#include "building.h"
#include "bullettype.h"
#include "ccrand.h"
#include "cell.h"
#include "combat.h"
#include "convert.h"
#include "draw.h"
#include "empulse.h"
#include "fly.h"
#include "house.h"
#include "houstype.h"
#include "infantry.h"
#include "inline.h"
#include "lightcon.h"
#include "map.h"
#include "missile.h"
#include "notify.h"
#include "overtype.h"
#include "partsys.h"
#include "radsite.h"
#include "rules.h"
#include "scheme.h"
#include "stimer.h"
#include "sun.h"
#include "swizzle.h"
#include "tactical.h"
#include "techno.h"
#include "tracker.h"
#include "trajhelp.h"
#include "unit.h"
#include "voxdrsys.h"
#if defined(YR_X64_DX11)
#include "blit.h"
#include "display/dx11_voxel_raster.h"
#include "game/gpu_sprite_batch.h"
#endif
#include "warhead.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "suprtype.h"
#include "_warhead.h"
#endif
#include "weapon.h"
#include "cast.h"

extern DynamicVectorClass<BulletClass *> Bullets;

// SYNTHETIC: GAMEMD 0x004660D0 SYMBOL
// _$E2
// SYNTHETIC: GAMEMD 0x00466100 SYMBOL
// _$E5
// SYNTHETIC: GAMEMD 0x00466120 SYMBOL
// _$E8
// SYNTHETIC: GAMEMD 0x00466140 SYMBOL
// _$E11
// SYNTHETIC: GAMEMD 0x00466160 SYMBOL
// _$E14
// SYNTHETIC: GAMEMD 0x00466180 SYMBOL
// _$E17
// SYNTHETIC: GAMEMD 0x004661A0 SYMBOL
// _$E20
// SYNTHETIC: GAMEMD 0x004661E0 SYMBOL
// _$E23
// SYNTHETIC: GAMEMD 0x00466210 SYMBOL
// _$E26
// SYNTHETIC: GAMEMD 0x00466240 SYMBOL
// _$E29
// SYNTHETIC: GAMEMD 0x00466270 SYMBOL
// _$E32
// SYNTHETIC: GAMEMD 0x00466280 SYMBOL
// _$E35
// SYNTHETIC: GAMEMD 0x004662A0 SYMBOL
// _$E38
// SYNTHETIC: GAMEMD 0x004662C0 SYMBOL
// _$E41

DynamicVectorClass<BulletClass *> BulletClass::ScalableBullets;

int DAT_0081AF00 = -65;
extern ULONG COMRefCount;
#include "airstrike.h"
#include "bomb.h"
#include "bomblist.h"
#include "capmgr.h"
#include "parasite.h"
#include "scenario.h"
#include "tag.h"
#include "temporal.h"
#include "unittype.h"
#include "vanim.h"
#include "vector3.h"
#include "voc.h"

double DAT_0081AEF8 = 100.0;



// SYNTHETIC: GAMEMD 0x004662E0 SYMBOL
// _$E160
// SYNTHETIC: GAMEMD 0x00466320 SYMBOL
// _$E157

// FUNCTION: GAMEMD 0x00466380
BulletClass::BulletClass(void) :
	BASECLASS(),
	Class(NULL),
	YR_RAW_LINK(Payback)(NULL),
	IsInaccurate(false),
	Fuse(),
	field_A4(true),
	IsLaunching(true),
	IsBright(false),
	BounceCount(0),
	CourseLockCounter(0),
	YR_RAW_LINK(TarCom)(NULL),
	MaxSpeed(0),
	InheritedColor(-1),
	ClosureSamples(0),
	SmoothedClosure(0),
	Warhead(NULL),
	AnimFrame(0),
	AnimRate(0),
	WeaponType(NULL),
	LastMapCoords(-1, -1),
	NextAnim(NULL),
	SpawnNextAnim(false)
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	, Range(100000)
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	, MissileIndex(-1), ReflectedShot(false)
#endif
#endif
{
	Create_ID();
	SourceCoords.X = 0;
	SourceCoords.Y = 0;
	SourceCoords.Z = 0;
	TargetCoords.X = 0;
	TargetCoords.Y = 0;
	TargetCoords.Z = 0;
	Bullets.Add(this);
}

// FUNCTION: GAMEMD 0x004664C0
void BulletClass::Construct(BulletTypeClass const *type, AbstractClass *target, TechnoClass *payback, int strength, WarheadTypeClass const *warhead, int max_speed, bool bright)
{
	Class = (BulletTypeClass *)type;
	Payback = payback;
	TarCom = target;
	MaxSpeed = max_speed;
	Warhead = (WarheadTypeClass *)warhead;
	IsBright = bright;
	Strength = strength;
	AnimFrame = 0;
	AnimRate = Class->AnimRate;
	if (Class->FirersPalette && Payback != NULL) {
		InheritedColor = Payback->House->Scheme;
	} else {
		InheritedColor = -1;
	}
	DamageMultiplier = 256;
	NextAnim = NULL;
	SpawnNextAnim = false;
}

// FUNCTION: GAMEMD 0x00466560
// BulletClass::~BulletClass
BulletClass::~BulletClass(void)
{
	Detach_This_From_All(this, true);

	if (SpawnNextAnim) {
		AnimPtrTracker.Delete(this);
	}

	if (GameActive) {
		BulletClass::Limbo();
	}

	Class = NULL;
	Payback = NULL;
	NextAnim = NULL;
	Bullets.Delete(this);
}

// FUNCTION: GAMEMD 0x00466660
Cell const * BulletClass::Occupy_List(bool) const
{
	static Cell const _list[] = { REFRESH_EOL };

	return(_list);
}

// SYNTHETIC: GAMEMD 0x004666B0 SYMBOL
// _$E165

// FUNCTION: GAMEMD 0x004666C0
bool BulletClass::Mark(MarkType mark)
{
	if (BASECLASS::Mark(mark)) {
		return(true);
	}
	return(false);
}

#include "revent.h"
#include "voxel.h"

void FUN_0053AB70(void);

static inline int Coord_Dist(Coord const & a, Coord const & b);

static inline Coord Ballistic_Move(TVelocity3D<double> & position, TVelocity3D<double> & velocity, double gravity, double elasticity, double max_velocity, TechnoClass * payback, ImpactType & impact, bool & forced)
{
	velocity.Z -= gravity;
	if (max_velocity > 0.0) {
		double speed = velocity.Speed();
		if (speed > max_velocity) {
			velocity *= (float)(speed / speed);
		}
	}
	Coord old_coord(position.X, position.Y, position.Z);
	position += velocity;
	Coord new_coord(position.X, position.Y, position.Z);
	int height = Map.Get_Height_GL(new_coord);
	int bridge_height = height + BRIDGE_LEPTON_HEIGHT;
	CellClass * cellptr = &Map[new_coord];
	bool rose_through_bridge;
	bool fell_through_bridge;
	fell_through_bridge = false;
	rose_through_bridge = false;
	if (cellptr->IsUnderBridge || Map[old_coord].IsUnderBridge) {
		if (new_coord.Z >= bridge_height) {
			if (old_coord.Z < bridge_height) {
				rose_through_bridge = true;
			}
		} else if (old_coord.Z >= bridge_height) {
			fell_through_bridge = true;
		}
	}
	bool hit_obstacle = false;
	if (!fell_through_bridge && !rose_through_bridge) {
		if (position.Z >= height && position.Z - 150 < height) {
			BuildingClass * building = cellptr->Cell_Building();
			hit_obstacle = building != NULL || cellptr->Has_Wall_Or_Gate();
			if (hit_obstacle) {
				if (building != NULL) {
					if (building == payback || building->Class->IsLaserFence && building->LaserFenceFrame >= 8) {
						hit_obstacle = false;
					}
					if (building->IsStrange()) {
						hit_obstacle = false;
					}
					if (payback != NULL && payback->House->Is_Ally(building)) {
						hit_obstacle = false;
					}
				}
			}
		}
	}
	bool do_bounce = true;
	if (position.Z >= height) {
		if (!fell_through_bridge && !rose_through_bridge && !hit_obstacle) {
			do_bounce = false;
		}
	}
	if (do_bounce) {
		bool contact = true;
		if (payback == NULL) {
			if (fell_through_bridge) {
				position.Z = bridge_height;
			} else if (rose_through_bridge) {
				bridge_height -= 20;
				position.Z = bridge_height;
			} else {
				bridge_height = height - 100;
				if (bridge_height < position.Z) {
					position.Z = height;
				}
			}
			Matrix3D slope_matrix = Get_Slope_Matrix(TacticalMap->Get_Cell_Ramp(new_coord));
			Matrix3D slope_matrix_inv = Matrix3D::Orthogonal_Inverse(slope_matrix);
			Vector3 vec(velocity.X, -velocity.Y, velocity.Z);
			vec = slope_matrix_inv.Rotate_Vector(vec);
			vec *= elasticity;
			vec.Z = -vec.Z;
			vec = slope_matrix.Rotate_Vector(vec);
			velocity.X = vec.X;
			velocity.Y = -vec.Y;
			velocity.Z = vec.Z;
		} else {
			if (fell_through_bridge) {
				position.Z = bridge_height;
			} else if (rose_through_bridge) {
				bridge_height -= 20;
				position.Z = bridge_height;
			} else {
				contact = false;
			}
		}
		if (contact) {
			impact = IMPACT_NORMAL;
			forced = true;
		}
	}
	Coord result;
	result.X = (int)position.X;
	result.Y = (int)position.Y;
	result.Z = (int)position.Z;
	return(result);
}

static inline void Set_Horizontal_Velocity(TVelocity3D<double> & velocity,
		double const & x, double const & y)
{
	velocity.X = x;
	velocity.Y = y;
}

// FUNCTION: GAMEMD 0x004666E0
void BulletClass::AI(void)
{
	static const int _limit = 4 * TICKS_PER_SECOND;
	Coord coord;
	int distance;

	BASECLASS::AI();
	if (!IsActive) return;

	if (SpawnNextAnim) {
		if (NextAnim != NULL) return;
		AnimPtrTracker.Delete(this);
		SpawnNextAnim = false;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// A moving pre-impact animation replaces the original fuse destination.
		Bullet_Explodes(Warhead && Warhead->Impact.Moves);
#else
		Bullet_Explodes(false);
#endif
		Delete_Me();
		return;
	}

	bool collided = false;
	bool forced = false;
	if (Class->IsDropping && !IsFalling) {
		forced = true;
	}
	if (Class->AnimLow || Class->AnimHigh) {
		AnimRate--;
		if (AnimRate == 0) {
			AnimRate = Class->AnimRate;
			AnimFrame++;
			if (AnimFrame > Class->AnimHigh) {
				AnimFrame = Class->AnimLow;
			}
		}
	}
	coord = PositionCoord;
	if (Class->Trailer != NULL) {
		if (Class->ScaledSpawnDelay) {
			int trailer_phase = Frame % Class->ScaledSpawnDelay;
			if (trailer_phase == 0) {
				new AnimClass(Class->Trailer, coord, 1, 1);
			}
		} else {
			int trailer_phase = Frame % Class->SpawnDelay;
			if (trailer_phase == 0) {
				new AnimClass(Class->Trailer, coord, 1, 1);
			}
		}
	}

	ImpactType impact = IMPACT_NONE;
	if (Class->ROT > 0) {
		int max_speed = MaxSpeed;
		double speed = Velocity.Magnitude();
		if (Class->CourseLockDuration == 0) {
			if (MaxSpeed >= 40 || speed + 0.5 >= max_speed) {
				IsLaunching = false;
			}
		} else {
			if (CourseLockCounter < Class->CourseLockDuration) {
				CourseLockCounter++;
				if (CourseLockCounter >= Class->CourseLockDuration) {
					IsLaunching = false;
				}
			}
		}
		int acceleration = Class->Acceleration;
		if (IsLaunching && Class->CourseLockDuration == 0) {
			acceleration = (Frame % 2 == 0) ? 1 : 0;
		}
		if (speed < max_speed) {
			speed += acceleration;
			if (speed >= max_speed) {
				speed = max_speed;
			}
			Velocity.Set_Speed(speed);
		} else if (speed > max_speed) {
			speed -= acceleration / 2;
			if (speed <= 0) {
				speed = 0;
			}
			Velocity.Set_Speed(speed);
		}
		TVelocity3D<double> velocity = Velocity;
		Coord target_coord = TarCom != NULL ? TarCom->As_Coord() : COORD_NONE;
		if (TarCom != NULL && (TarCom->AbstractFlags & 2)) {
			target_coord = ((ObjectClass *)TarCom)->Target_Coord();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (GameExtensions::Sea::enabled && TarCom->Fetch_RTTI()==RTTI_UNIT &&
				GameExtensions::Sea::Tracks(WeaponType)) {
				const auto* boat=static_cast<const UnitClass*>(TarCom);
				if (boat->DiveDepth && GameExtensions::Sea::Submerged(*boat)) target_coord=boat->PositionCoord;
			}
#endif
		}
		double & rotvar = Rule->MissileROTVar;
		double phase = ((Frame + Fetch_ID()) % TICKS_PER_SECOND) * (1.0 / TICKS_PER_SECOND);
		int rot = (fastmath::sin(phase * DEG_TO_RAD(360)) * rotvar + (rotvar + 1)) * Class->ROT;
		if (Center_Coord().Distance_To(target_coord) < CELL_LEPTON) {
			rot *= 1.5;
		}
		Coord old_coord = coord;
		int is_aircraft;
		if (TarCom != NULL && TarCom->Fetch_RTTI() == RTTI_AIRCRAFT) {
			is_aircraft = true;
		} else {
			is_aircraft = false;
		}
		distance = Projectile_Motion(coord, velocity, target_coord, DirType((Dir256)(IsLaunching == false ? rot : 0)), (bool &)is_aircraft, Class->IsAirburst, Class->IsVeryHigh, Class->Level);
		CellClass * cellptr = &Map[coord];
		TVelocity3D<double> new_velocity = velocity;
		Velocity = new_velocity;
		double half_speed = Velocity.Magnitude() * 0.5;
		if (distance <= half_speed || HeightAGL <= 0) {
			forced = true;
			impact = IMPACT_NORMAL;
			if (HeightAGL > 0 && !Class->IsAirburst && target_coord != COORD_NONE) {
				coord = target_coord;
			}
		}
		if (target_coord == COORD_NONE && HeightAGL >= Rule->MissileSafetyAltitude) {
			forced = true;
			impact = IMPACT_NORMAL;
		}
		int delta = Coord_Dist(old_coord, target_coord) - Coord_Dist(coord, target_coord);
		if (!IsLaunching) {
			if (ClosureSamples < _limit) {
				ClosureSamples++;
				SmoothedClosure += delta;
			} else {
				SmoothedClosure = SmoothedClosure * ((4 * TICKS_PER_SECOND - 1.0) / (4 * TICKS_PER_SECOND)) + delta;
				if (SmoothedClosure >= 0 && SmoothedClosure < _limit) {
					if (!Class->IsAirburst && !Class->IsVeryHigh) {
						forced = true;
						impact = IMPACT_NORMAL;
					}
				}
			}
		}
		if (impact == IMPACT_NONE && (cellptr->IsUnderBridge || Map[old_coord].IsUnderBridge)) {
			int ground = Map.Get_Height_GL(coord);
			int bridge_height = ground + BRIDGE_LEPTON_HEIGHT;
			if (coord.Z > bridge_height && old_coord.Z < bridge_height) {
				impact = IMPACT_NORMAL;
				coord.Z = bridge_height;
				forced = true;
			} else if (coord.Z < bridge_height && old_coord.Z > bridge_height) {
				impact = IMPACT_NORMAL;
				coord.Z = bridge_height;
				forced = true;
			}
		}
	} else {
		TVelocity3D<double> new_velocity;
		TVelocity3D<double> const & previous = Velocity;
		TVelocity3D<double> captured(previous, previous.Z);
		new_velocity = captured;
		TVelocity3D<double> velocity;
		Set_Horizontal_Velocity(velocity, captured.X, captured.Y);
		velocity.Z = captured.Z;
		if (new_velocity.Speed() < 8) {
			impact = IMPACT_NORMAL;
		}
		TVelocity3D<double> position(coord.X, coord.Y, coord.Z);
		double gravity = Rule->Gravity;
		if (Class->IsFloater) {
			gravity = Get_Floater_Gravity();
		}
		if (Class->Vertical) {
			int speed = Velocity.Speed();
			if (speed < MaxSpeed) {
				Velocity.Set_Speed(speed + Class->Acceleration);
			}
			TVelocity3D<double> move_velocity = Velocity;
			Point3D displacement(move_velocity.X, move_velocity.Y, move_velocity.Z);
			Coord old_coord = coord;
			coord = old_coord + displacement;
			if (coord.Z > Class->DetonationAltitude) {
				impact = IMPACT_NORMAL;
				forced = true;
			} else if (HeightAGL < 0) {
				impact = IMPACT_NORMAL;
				forced = true;
			} else {
				int ground = Map.Get_Height_GL(coord);
				int bridge_height = ground + BRIDGE_LEPTON_HEIGHT;
				if (Map[coord].IsUnderBridge || Map[old_coord].IsUnderBridge) {
					if (coord.Z >= bridge_height) {
						if (old_coord.Z < bridge_height) {
							impact = IMPACT_NORMAL;
							forced = true;
						}
					} else if (old_coord.Z >= bridge_height) {
						impact = IMPACT_NORMAL;
						forced = true;
					}
				}
			}
		} else {
			coord = Ballistic_Move(position, velocity, gravity, Class->Elasticity, 0.0, Payback, impact, forced);
		}

		Cell cell = coord.As_Cell();
		Cell target_cell = TargetCoords.As_Cell();
		if (cell == target_cell && !Class->Vertical && HeightAGL < LEVEL_LEPTON_H * 2) {
			impact = IMPACT_NORMAL;
			forced = true;
			collided = true;
		} else {
			CellClass * cellptr = &Map[cell];
			CellClass * target_cellptr = &Map[target_cell];
			BuildingClass * building = cellptr->Cell_Building();
			BuildingClass * target_building = target_cellptr->Cell_Building();
			if (building != NULL && !Class->Vertical && building == target_building && HeightAGL < LEVEL_LEPTON_H * 2) {
				impact = IMPACT_NORMAL;
				forced = true;
				collided = true;
			} else {
				TechnoClass * techno = Map[coord].Cell_Techno();
				bool has_techno = techno != NULL;
				bool has_payback = Payback != NULL;
				bool is_payback = has_payback && techno == Payback;
				bool is_ally = has_techno && has_payback && Payback->House->Is_Ally(techno);
				bool nearby = has_techno && Coord_Dist(coord, techno->PositionCoord) < CELL_LEPTON / 2;
				if (!is_payback && !is_ally && nearby) {
					impact = IMPACT_NORMAL;
					forced = true;
					if (!Class->IsInaccurate) {
						coord = techno->PositionCoord;
					}
				} else if (!Map.In_Radar(coord)) {
					impact = IMPACT_EDGE;
					forced = true;
					coord = PositionCoord;
				} else {
					Set_Horizontal_Velocity(new_velocity, velocity.X, velocity.Y);
					if (!Class->Vertical) {
						TVelocity3D<double> updated_velocity = new_velocity;
						updated_velocity.Z = velocity.Z;
						Velocity = updated_velocity;
					}
					if (Velocity.Speed() < 10 && HeightAGL < 10) {
						impact = IMPACT_NORMAL;
						forced = true;
					}
				}
			}
		}
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	bool exhausted = false;
	if (Class->IsFueled && impact != IMPACT_EDGE) {
		const int step = coord.Distance_To(PositionCoord);
		if (Range <= step) {
			// End the segment at the limit, before checking any barrier beyond it.
			if (step > 0 && Range < step) {
				const auto advance = [remaining = MAX(0, Range), step](int start, int end) {
					return start + int((static_cast<long long>(end) - start) * remaining / step);
				};
				coord = Coord(advance(PositionCoord.X, coord.X), advance(PositionCoord.Y, coord.Y), advance(PositionCoord.Z, coord.Z));
				collided = false;
			}
			forced = exhausted = true;
			Range = 0;
		} else {
			Range -= step;
		}
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// An impact or an exhausted range would skip the ordinary obstacle check.
	// Check intermediate cells as well when a fast shot crosses more than one.
	if (Class->SubjectToBuildings && !Class->IsInvisible && impact != IMPACT_EDGE) {
		const Coord start = PositionCoord;
		const auto delta = coord - start;
		const int steps = MAX(1, (MAX(abs(delta.X), abs(delta.Y)) + CELL_LEPTON - 1) / CELL_LEPTON);
		auto source = &Map[SourceCoords];
		auto target = &Map[TargetCoords];
		for (int i = 1; i <= steps; ++i) {
			const auto point = i == steps ? coord : start + Coord(
				int((long long)delta.X * i / steps), int((long long)delta.Y * i / steps), int((long long)delta.Z * i / steps));
			auto cell = &Map[point];
			if (!AresDefence::Obstacle(source, target, cell, point.Z, Class, Payback ? Payback->House : nullptr)) continue;
			Assign_Target(cell->Cell_Building());
			coord = point;
			forced = true;
			collided = false;
			break;
		}
	}
#endif
	if (AresFirestorm::ActiveCount && !Class->IsIgnoresFirestorm) {
		const Coord hit = Map.Firestorm_On_Path(PositionCoord, coord, Payback ? Payback->House : nullptr);
		if (hit != COORD_NONE) {
			AresFirestorm::Impact(hit);
			Mark();
			Delete_Me();
			return;
		}
	}
#endif
	switch (impact) {
		case IMPACT_EDGE:
			Mark();
			Delete_Me();
			break;
		default:
		case IMPACT_NONE:
		case IMPACT_NORMAL: {
			Mark();
			PositionCoord = coord;
			if (!forced) {
				Coord cur_coord = PositionCoord;
				forced = Is_Forced_To_Explode(cur_coord);
				PositionCoord = cur_coord;
			}
			if (forced && HeightAGL < 0) {
				HeightAGL = 0;
			}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			FuseResultType fuse = !exhausted && (Is_Homing() || Class->IsFueled) ? Fuse.Fuse_Checkup(coord) : FUSE_WAIT;
#else
			FuseResultType fuse = (Is_Homing() || Class->IsFueled) ? Fuse.Fuse_Checkup(coord) : FUSE_WAIT;
#endif
			if (Payback != NULL && Payback->Techno_Type_Class()->JumpJet && fuse == FUSE_EXPLODE_FAR) {
				fuse = FUSE_EXPLODE_CLOSE;
			}
			if (!forced && (Class->IsDropping || fuse == FUSE_WAIT)) {
				if (Class->IsDegenerate && Strength > 5) {
					Strength--;
				}
			} else {
				if (TarCom != NULL) {
					if ((fuse == FUSE_EXPLODE_CLOSE || collided) && !Class->IsAirburst && !Class->IsInaccurate) {
						Coord midpoint = coord;
						Coord target_coord = TarCom->As_Coord();
						midpoint.Z = (midpoint.Z + target_coord.Z) / 2;
						int target_distance = midpoint.Distance_To(target_coord);
						if (collided) {
							target_distance /= 3;
						}
						if (fuse == FUSE_EXPLODE_CLOSE || target_distance <= MAX(CELL_LEPTON / 2, Velocity.Speed() * 2)) {
							PositionCoord = TarCom->Center_Coord();
						}
					}
				}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				const auto &impact = Warhead->Impact;
				const bool nuke = *Warhead == "NUKE";
				if (HeightAGL < 0 && (impact.Flash || impact.PreAnim || nuke)) HeightAGL = 0;
				if (impact.Flash) {
					AresPowers::FlashIndex = MissileIndex;
					FUN_0053AB70();
					NukeFlash::Duration = impact.Flash;
				}
				if (nuke) RadarEventClass::Create(RADAREVENT_SUPERWEAPON_ACTIVATED, PositionCell);
				auto const *pre = impact.PreAnim;
				if (nuke && !impact.HasPreAnim) {
					const auto index = AnimTypeClass::From_Name("NUKEBALL");
					if (index != ANIM_NONE) pre = AnimTypes[index];
				}
				if (pre) {
					NextAnim = new AnimClass(pre, PositionCoord, 0, 1, ShapeFlags_Type(0x2600), Get_Explosion_Z(PositionCoord));
					SpawnNextAnim = true;
					AnimPtrTracker.Add(this);
					break;
				}
#else
				if (*Warhead == "NUKE") {
					if (HeightAGL < 0) {
						HeightAGL = 0;
					}
					FUN_0053AB70();
					RadarEventClass::Create(RADAREVENT_SUPERWEAPON_ACTIVATED, PositionCell);
					AnimType anim = AnimTypeClass::From_Name("NUKEBALL");
					if (anim != ANIM_NONE) {
						AnimTypeClass * anim_type = AnimTypes[anim];
						if (anim_type != NULL) {
							NextAnim = new AnimClass(anim_type, PositionCoord, 0, 1, ShapeFlags_Type(0x2600), Get_Explosion_Z(PositionCoord));
							SpawnNextAnim = true;
							AnimPtrTracker.Add(this);
							break;
						}
					}
				}
#endif
				Bullet_Explodes(forced);
				Delete_Me();
			}
			break;
		}
	}
	LastMapCoords = coord.As_Cell();
}

// FUNCTION: GAMEMD 0x00468000
int BulletClass::Shape_Number(void) const
{
	int shapenum = 0;

	if (!Class->NoRotate) {
		shapenum = TechnoClass::BodyShape[DirType(fastmath::atan2(-Velocity.Y, Velocity.X)).As_Dir32()];
	}

	if (Class->AnimLow || Class->AnimHigh) {
		shapenum = AnimFrame;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	} else if (!Class->NoRotate && Class->AnimLength > 1) {
		const int rate = Class->AnimRate ? Class->AnimRate : 1;
		shapenum = shapenum * Class->AnimLength + (::Frame / rate) % Class->AnimLength;
#endif
	}

	return(shapenum);
}

// FUNCTION: GAMEMD 0x00468090
void BulletClass::Draw_It(Point2D const & point, Rect const & cliprect) const
{
	if (Scen->Special.IsFogOfWar && Map.Is_Fogged(Get_Coord())) return;

	if (Class->IsInvisible) return;

	if (SpawnNextAnim) return;

	if (Class->IsVoxel) {
		Matrix3D matrix(true);
		matrix.Rotate_Z(Velocity.Get_Yaw().As_Radian32());
		matrix.Rotate_Y(-Velocity.Get_Pitch().As_Radian32());
		Draw_Voxel(Class->Voxel, Get_Isometric_View_Matrix() * matrix, point, cliprect, 0, SHAPE_ALPHA, NORMAL_LIGHT);

	} else {
		ShapeSet const * shapeptr = (ShapeSet const *)Get_Image_Data();
		if (shapeptr == NULL) return;

		int shapenum = Shape_Number();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (shapenum < 0 || shapenum >= shapeptr->Get_Count()) return;
#endif

		int height_agl = HeightAGL;
		int height_gl = Map.Get_Height_GL(Get_Coord());

		if (!IsOnBridge && Map[Get_Coord()].IsUnderBridge && height_agl >= BRIDGE_LEPTON_HEIGHT) {
			height_agl -= BRIDGE_LEPTON_HEIGHT;
			height_gl += BRIDGE_LEPTON_HEIGHT;
		}

		if (height_agl > 0 && Class->IsShadow) {
			Point2D shadowpoint = point + Point2D(0, TacticalMap->Z_Lepton_To_Pixel(height_agl));
			Draw_Shape(*LogicalSurface, *NormalDrawer, shapeptr, shapenum, shadowpoint, cliprect, ShapeFlags_Type(SHAPE_DARKEN|SHAPE_CENTER|SHAPE_WIN_REL|SHAPE_ZGRAD), 0, -10 - TacticalMap->Z_Lepton_To_Pixel(height_gl));
		}

		ConvertClass * drawer = NormalDrawer;
		if (Class->IsAnimPalette) {
			drawer = AnimDrawer;
		} else if (Class->FirersPalette) {
			if (InheritedColor != -1) {
				drawer = ColorSchemes[InheritedColor]->Converter;
			} else {
				drawer = ColorSchemes[PlayerPtr->Scheme]->Converter;
			}
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (Class->CustomPalette[0]) drawer = AresUI::Palette(Class->CustomPalette, drawer);
#endif
		Draw_Shape(*LogicalSurface, *drawer, shapeptr, shapenum, point, cliprect, ShapeFlags_Type(SHAPE_CENTER|SHAPE_WIN_REL|SHAPE_ALPHA|SHAPE_ZGRAD), 0, -30 - TacticalMap->Z_Lepton_To_Pixel(Height));
	}
}

// FUNCTION: GAMEMD 0x00468430
void BulletClass::LoseTarget(void)
{
	Cell cell = TarCom->Center_Coord();
	if (!ScenarioInit && !TarCom->In_Air() && cell != CELL_NONE) {
		TarCom = &Map[cell];
	} else {
		TarCom = NULL;
	}
}

// FUNCTION: GAMEMD 0x004684E0
void BulletClass::Detach(AbstractClass const * target, bool all)
{
	BASECLASS::Detach(target, all);

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (all && Payback == target && !YR::Game::PassengerLimbo::Boarding(target)) {
#else
	if (Payback == target) {
#endif
		Payback = NULL;
	}
	if (TarCom == target) {
		LoseTarget();
	}
	if (Class == target) {
		Class = NULL;
	}
	if (WeaponType == target) {
		WeaponType = NULL;
	}
	if (NextAnim == target) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// Consume the final animation position on detach, without per-frame polling.
		if (NextAnim && Warhead && Warhead->Impact.Moves && Map.In_Radar(NextAnim->Get_Coord())) {
			PositionCoord = NextAnim->Get_Coord();
			Assign_Target(&Map[PositionCoord]);
		}
#endif
		NextAnim = NULL;
	}

#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
	if (all && target->Fetch_RTTI() == RTTI_BULLET) {
		BulletClass * bullet = (BulletClass *)target;
		if (bullet->Class->Scalable) {
			for (int i = 0; i < ScalableBullets.Count(); i++) {
				if (bullet == ScalableBullets[i]) {
					ScalableBullets.Delete(bullet);
					return;
				}
			}
		}
	}
#endif
}

// FUNCTION: GAMEMD 0x00468670
bool BulletClass::Unlimbo(Coord const & coord, TVelocity3D<double> const & velocity)
{
	if (BASECLASS::Unlimbo(coord)) {
		Velocity = velocity;
		SourceCoords = coord;
		LastMapCoords = SourceCoords.As_Cell();
		Map.Remove(this);

		Coord tcoord = TarCom->As_Coord();
		TargetCoords = tcoord;

		if (Class->FlakScatter && Class->IsInvisible) {
			TPoint3D<float> delta;
			delta.X = coord.X - tcoord.X;
			delta.Y = tcoord.Y - coord.Y;
			float vertical = coord.Z - tcoord.Z;
			delta.Z = vertical;
			float distance = delta.Length();
			int scatter = Random_Pick(0, Rule->BallisticScatter * 2);
			scatter *= (int)distance;
			scatter /= WeaponType->Range;
			double scatter_angle = Random_Double(0.0, M_PI * 2.0);
			tcoord = Move_Coord(tcoord, DirType(scatter_angle), scatter);
		}

		if (Class->IsInvisible) {
			HouseClass * house = Payback != NULL ? Payback->House : NULL;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			Coord firestorm_coord = Class->IsIgnoresFirestorm ? COORD_NONE : Map.Firestorm_On_Path(coord, tcoord, house);
#else
			Coord firestorm_coord = Map.Firestorm_On_Path(coord, tcoord, house);
#endif
			if (firestorm_coord != COORD_NONE) {
				firestorm_coord.Z = Map.Get_Height_GL(firestorm_coord);
				PositionCoord = firestorm_coord;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				AresFirestorm::Impact(firestorm_coord);
				// Let the creator release this projectile without arming or detonating it.
				return false;
#endif
			} else {
				CellClass * obstacle = TrajectoryHelper::FindFirstObstacle(coord, tcoord, Class, house);
				if (obstacle != NULL) {
					PositionCoord = obstacle->Center_Coord();
				} else {
					PositionCoord = tcoord;
				}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (obstacle && Class->SubjectToBuildings && obstacle->Cell_Building()) {
					Assign_Target(obstacle->Cell_Building());
					tcoord = PositionCoord;
					TargetCoords = tcoord;
				} else {
					PositionCoord = tcoord;
				}
#else
				// The target position replaces the obstacle position.
				PositionCoord = tcoord;
#endif
				MaxSpeed = 0;
				Velocity.Set_Speed(0);
			}
		}

		Fuse.Arm_Fuse(PositionCoord, tcoord, As_Aircraft(TarCom) != NULL ? 0 : Class->Arming);
		if (Is_Homing()) {
			Velocity.Set_Speed(1);
		}
		if (IsActive) {
			Map.Submit(this);
		}
		return(true);
	}
	return(false);
}

// FUNCTION: GAMEMD 0x00468B90
LayerType BulletClass::In_Which_Layer(void) const
{
	return(Class->Flat ? LAYER_SURFACE : LAYER_AIR);
}

// FUNCTION: GAMEMD 0x00468BB0
bool BulletClass::Is_Forced_To_Explode(Coord & coord) const
{
	coord = PositionCoord;
	CellClass * cell = &Map[coord];

	if (Class->SubjectToCliffs || Class->SubjectToWalls) {
		CellClass * source = &Map[SourceCoords];
		CellClass * target = &Map[TargetCoords];
		CellClass * current = &Map[LastMapCoords];
		HouseClass * owner = (HouseClass *)Payback;
		if (Payback != NULL) {
			owner = Payback->House;
		}
		if (TrajectoryHelper::GetObstacle(source, target, current, coord, Class, owner)) {
			return(true);
		}
	}

	if (HeightAGL <= -LEVEL_LEPTON_H * 4) {
		return(true);
	}

	if (TarCom != NULL && Class->FlakScatter) {
		Coord pos = PositionCoord;
		if (pos.Z < TarCom->As_Coord().Z && HeightAGL < 0) {
			return(true);
		}
	}

	if (Class->Level && cell->On_Ground()) {
		return(true);
	}

	if (Class->IsAntiAircraft && TarCom != NULL && TarCom->In_Air() && Distance(TarCom) < 128) {
		return(true);
	}

	return(false);
}

static inline int Coord_Dist(Coord const & a, Coord const & b)
{
	return(Coord(a - b).Length());
}

// FUNCTION: GAMEMD 0x00468D80
void BulletClass::Bullet_Explodes(bool forced)
{
	Coord coord = PositionCoord;
	TechnoClass * target = NULL;
	if (TarCom != NULL && TarCom->In_Air()) {
		target = (TechnoClass *)TarCom;
	}

	if (!Class->IsInaccurate) {
		if (TarCom != NULL) {
			if (Coord_Dist(coord, TarCom->Center_Coord()) < 32 && !Class->IsAirburst && !Class->IsInaccurate) {
				coord = TarCom->Center_Coord();
			}
		}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (!Warhead->IsEMEffect && !Class->IsAirburst && !Class->Splits) {
#else
		if (!Warhead->IsEMEffect && !Class->IsAirburst) {
#endif
			if (!forced && !Class->IsArcing && !Is_Homing() && Fuse.Fuse_Target() != COORD_NONE) {
				coord = Fuse.Fuse_Target();
			}

			if (target != NULL && target->In_Which_Layer() != LAYER_GROUND) {
				if (Distance(TarCom) < 128) {
					coord = target->Target_Coord();
				}
			} else if (TarCom != NULL && Distance(TarCom) < 42) {
				coord = TarCom->As_Coord();
				if (TarCom->Fetch_RTTI() == RTTI_BUILDING) {
					Point3D const & offset = ((BuildingClass *)TarCom)->Class->TargetCoordOffset;
					if (offset.X != 0 || offset.Y != 0 || offset.Z != 0) {
						coord = ((ObjectClass *)TarCom)->Target_Coord();
					}
				}
			}
		}
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!Class->IsAirburst && !Class->Splits) {
#else
	if (!Class->IsAirburst) {
#endif
		Coord newcoord = coord;
		for (int i = 0; i < Class->Cluster; i++) {
			Detonate(coord);
			if (!IsActive) {
				break;
			}
			coord = Coord_Scatter(newcoord, Random_Pick(CELL_LEPTON, CELL_LEPTON * 2));
		}
	} else {
		Detonate(coord);
	}
}

// FUNCTION: GAMEMD 0x004690B0
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
int GameExtensions::Directional::Bearing(double dx,double dy)
{
	if ((!dx && !dy) || !std::isfinite(dx) || !std::isfinite(dy)) return -1;
	// Y increases southwards. Reverse the flight vector before measuring
	// clockwise from north. Use a full 65536 step turn at sector boundaries.
	const double turns=fastmath::atan2(-dx,dy)*(65536.0/(2.*M_PI));
	return int(std::round(turns)) & 65535;
}
#endif
void BulletClass::Detonate(Coord const & coord)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (WeaponType && WeaponType->Abductor && Payback && TarCom && TarCom->Is_Foot() &&
		AresTriggers::Abduct(*static_cast<TechnoClass *>(TarCom), *Payback, *WeaponType, false)) return;
	if (GameExtensions::Environment::bound && Warhead)
		GameExtensions::Environment::Impact(coord,Warhead->Name(),-1,
			Strength,int(Warhead->SpreadFactor));
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Warhead->Impact.Cannon || Warhead->Impact.Frames()) {
		IonBlastClass::Launch(coord, *Warhead);
		if (!IsActive) return;
	}
#endif
	int result = 1;
	bool nullified = false;

	if (Warhead->ShakeXlo != 0 || Warhead->ShakeXhi != 0) {
		Map.ScreenX = Sim_Random_Pick(Warhead->ShakeXlo, Warhead->ShakeXhi);
	}
	if (Warhead->ShakeYlo != 0 || Warhead->ShakeYhi != 0) {
		Map.ScreenY = Sim_Random_Pick(Warhead->ShakeYlo, Warhead->ShakeYhi);
	}

	if (WeaponType != NULL && WeaponType->RadLevel > 0) {
		ApplyRadiationToCell(coord.As_Cell(), (int)WeaponType->WarheadPtr->SpreadFactor, WeaponType->RadLevel);
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// MindControlTransfer::OnDetonate acts on the projectile's direct
	// target only. CellSpread does not create additional transfers.
	if (Payback && TarCom && TarCom->Is_Techno() && Warhead &&
		GameExtensions::RulesActive()) {
		const auto* api=GameExtensions::Units::Policy();
		if (api && api->handoff) {
			const int mode=api->handoff(WeaponType ? WeaponType->Name() : nullptr,Warhead->Name());
			if (mode) GameExtensions::Units::Handoff(*Payback,*static_cast<TechnoClass*>(TarCom),mode);
		}
	}
#endif
	if (Warhead->MindControl) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (Payback && (Warhead->PermanentControl || Payback->CaptureManager)) {
#else
		if (Payback != NULL && Payback->CaptureManager != NULL) {
#endif
			ObjectClass * object = As_Object(TarCom);
			bool player = (TarCom != NULL && (TarCom->AbstractFlags & 1) && ((TechnoClass *)TarCom)->House->Is_Player_Control());
			if (object != NULL && object->IsActive && object->Tag != NULL) {
				object->Tag->Spring(TEVENT_ATTACKED, object, CELL_NONE, false, Payback);
				object->Tag->Spring(TEVENT_ATTACKED_BY, object, CELL_NONE, false, Payback);
			}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			auto *victim = As_Techno(TarCom);
			const bool captured = victim && victim == object && victim->IsActive &&
				(Warhead->PermanentControl ? Warhead->Take_Control(*victim, Payback->House) :
				 GameExtensions::Counters::Slots::Link(*Payback,*victim,WeaponType?WeaponType->Name():nullptr));
			if (captured && Rule->YuriMindControlSound != -1) {
#else
			if (Payback->CaptureManager->CaptureUnit(TarCom) && Rule->YuriMindControlSound != -1) {
#endif
				if (Payback->House->Is_Player_Control() || player) {
					VocClass::PlayAt(Rule->YuriMindControlSound, object->PositionCoord);
				}
			}
		}
	} else if (Warhead->IvanBomb) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		BombListInstance.Plant(Payback, As_Techno(TarCom), WeaponType);
#else
		BombListInstance.Plant(Payback, As_Techno(TarCom));
#endif
	} else if (Warhead->ElectricAssault) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (TarCom && TarCom->Fetch_RTTI() == RTTI_BUILDING && Payback &&
			(Payback->Fetch_RTTI() == RTTI_INFANTRY || Payback->Fetch_RTTI() == RTTI_UNIT)) {
			static_cast<BuildingClass *>(TarCom)->Rotate_Overpowerer(Payback);
#else
		if (TarCom != NULL && TarCom->Fetch_RTTI() == RTTI_BUILDING && Payback != NULL && Payback->Fetch_RTTI() == RTTI_INFANTRY) {
			((BuildingClass *)TarCom)->Rotate_Overpowerer((InfantryClass *)Payback);
#endif
		}
	} else if (Warhead->Parasite) {
		if (Payback != NULL) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			auto *source = As_Foot(Payback);
			if (source && source->ParasiteImUsing && As_Foot(TarCom)) source->ParasiteImUsing->TryInfect(As_Foot(TarCom));
#else
			((FootClass *)Payback)->ParasiteImUsing->TryInfect(As_Foot(TarCom));
#endif
		}
	} else if (Warhead->Temporal) {
		if (Payback != NULL && TarCom != NULL) {
			if (!(TarCom->AbstractFlags & 4) || As_Foot(TarCom)->In_Which_Layer() == LAYER_GROUND) {
				TechnoClass * techno = (TechnoClass *)TarCom;
				if (techno != NULL) {
					if (!(techno->AbstractFlags & 1)) {
						techno = NULL;
					} else if (techno->BunkerLinkedItem != NULL && techno->Fetch_RTTI() == RTTI_UNIT) {
						techno = techno->BunkerLinkedItem;
						Payback->Assign_Target(techno);
					}
				}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (techno && Payback->TemporalImUsing && Payback->TemporalImUsing->Owner == Payback)
					Payback->TemporalImUsing->Fire(techno);
#else
				Payback->TemporalImUsing->Fire(techno);
#endif
			}
		}
	} else if (Warhead->IsLocomotor) {
		if (Payback != NULL && Payback->LocomotorTarget != TarCom && Payback->LocomotorSource == NULL) {
			if (!As_Foot(Payback) || !As_Foot(Payback)->IsAttackedByLocomotor) {
				bool infactory = false;
				if (TarCom != NULL && TarCom->Fetch_RTTI() == RTTI_UNIT) {
					TechnoClass * contact = As_Unit(TarCom)->FUN_0065AD30(0);
					if (contact != NULL && contact->Fetch_RTTI() == RTTI_BUILDING && ((BuildingClass *)contact)->Class->IsWeaponsFactory) {
						if (Map[As_Unit(TarCom)->Get_Coord()].Cell_Building() == contact) {
							infactory = true;
						}
					}
				}

				if (Payback->LocomotorTarget != NULL) {
					Payback->ReleaseLocomotor(false);
				}

				if (TarCom != NULL && !infactory) {
					if (!As_Foot(TarCom) || As_Foot(TarCom)->In_Which_Layer() == LAYER_GROUND) {
						FootClass * foot = (FootClass *)TarCom;
						if (As_Foot(foot) && !foot->IsIronCurtained()) {
							if ((TarCom != NULL && TarCom->Fetch_RTTI() == RTTI_UNIT) || (TarCom != NULL && TarCom->Fetch_RTTI() == RTTI_AIRCRAFT)) {
								if (!foot->IsAttackedByLocomotor && foot->Techno_Type_Class()->Size < Strength) {
									Payback->ImbueLocomotor(foot, Warhead->Locomotor);
								}
							}
						}
					}
				}
			}
		}
	} else if (Warhead->Airstrike) {
		if (Payback != NULL && TarCom != NULL && (TarCom->AbstractFlags & 1) && Payback->Airstrike != NULL) {
			if (Payback->Airstrike->FUN_0041D7E0(As_Techno(TarCom))) {
				Payback->Airstrike->StartMission(As_Techno(TarCom));
			}
		}
	} else if (Warhead->DirectRocker && TarCom != NULL && TarCom->Fetch_RTTI() == RTTI_UNIT) {
		TechnoClass * techno = As_Techno(TarCom);
		if (Payback != NULL && techno != NULL && !techno->IsIronCurtained()) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			const auto scaled = (static_cast<long long>(DamageMultiplier) * Strength) >> 8;
			double force = MIN(scaled * Rule->DirectRockingCoefficient / DAT_0081AEF8, 4.0);
#else
			double force = MIN(((DamageMultiplier * Strength) >> 8) * Rule->DirectRockingCoefficient / DAT_0081AEF8, 4.0);
#endif
			Coord tcoord = techno->PositionCoord;
			Coord pcoord = Payback->PositionCoord;
			TPoint3D<float> dir((float)(pcoord.X - tcoord.X), (float)(pcoord.Y - tcoord.Y), (float)(pcoord.Z - tcoord.Z));
			dir = dir.Normalize() * 10.0f;
			tcoord += Coord(dir.X, dir.Y, dir.Z);
			techno->vt_entry_3D8(tcoord, (float)force, true);
			techno->DirectRockerLinkedUnit = (FootClass *)Payback;
			Payback->DirectRockerLinkedUnit = (FootClass *)techno;
		}
	} else if (Warhead->BombDisarm) {
		if (TarCom != NULL && (TarCom->AbstractFlags & 2) && ((ObjectClass *)TarCom)->AttachedBomb != NULL) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (auto *bomb = ((ObjectClass *)TarCom)->AttachedBomb; bomb->Detachable()) bomb->Disarm();
#else
			((ObjectClass *)TarCom)->AttachedBomb->Disarm();
#endif
		}
	} else if (Warhead->MakesDisguise) {
		if (Payback != NULL) {
			Payback->DisguiseAs(TarCom);
		}
	} else if (Warhead->NukeMaker) {
		NukeMaker();
	} else {
		if (Class->ShrapnelWeapon != NULL) {
			Shrapnel();
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// Unbounded prism chains may exceed 32 bits before the fixed-point shift.
		const auto scaled = (static_cast<long long>(DamageMultiplier) * Strength) >> 8;
		int damage = scaled > INT_MAX ? INT_MAX : scaled < INT_MIN ? INT_MIN : static_cast<int>(scaled);
#else
		int damage = (DamageMultiplier * Strength) >> 8;
#endif
		HouseClass * house = NULL;
		if (Payback != NULL) {
			house = Payback->House;
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (TarCom && TarCom->Fetch_RTTI() == RTTI_BUILDING &&
			Map[coord].Cell_Building() == TarCom &&
			AresDefence::HitOccupant(*this, *static_cast<BuildingClass *>(TarCom), damage, Payback, house))
			result = 1;
		else {
			GameExtensions::Directional::Shot shot;
			if (GameExtensions::Counters::Active(YR_CT_REBATE) && WeaponType && WeaponType->WarheadPtr==Warhead) {
				shot.weapon=WeaponType;
				shot.reflected=ReflectedShot;
				shot.attacker=Payback ? Payback->Fetch_ID() : 0;
			}
			const auto* policy=Warhead && GameExtensions::RulesActive() ? GameExtensions::Directional::Service() : nullptr;
			if (policy && policy->directional(Warhead->Name())) {
				const bool instant=Class && Class->IsInvisible;
				const double dx=instant ? double(TargetCoords.X)-SourceCoords.X : Velocity.X;
				const double dy=instant ? double(TargetCoords.Y)-SourceCoords.Y : Velocity.Y;
				shot.incoming=GameExtensions::Directional::Bearing(dx,dy);
				shot.weapon=WeaponType && WeaponType->WarheadPtr==Warhead ? WeaponType : nullptr;
				shot.reflected=ReflectedShot;
			}
			GameExtensions::Directional::Explosion context(shot);
			result = Explosion_Damage(coord, damage, Payback, Warhead, true, house);
		}
#else
		result = Explosion_Damage(coord, damage, Payback, Warhead, true, house);
#endif
		if (!IsActive) return;
		if (result == 2) {
			nullified = true;
		}
	}

	Coord blast = coord;
	if (Class->IsInvisible) {
		blast = Coord_Scatter(blast, CELL_LEPTON / 8, false);
	}

	LandType land = LAND_NONE;
	if (HeightAGL < LEVEL_LEPTON_H * 2) {
		land = Map[Get_Coord()].Land_Type();
		if (land == LAND_WATER && result == 0) {
			ObjectClass * occupier = Map[Get_Coord()].Cell_Occupier();
			if (occupier != NULL && occupier->Fetch_RTTI() == RTTI_UNIT) {
				UnitTypeClass * utype = ((UnitClass *)occupier)->Class;
				if (utype->Naval && !utype->Underwater) {
					land = LAND_NONE;
				}
			}
		}
	}

	AnimTypeClass const * anim = Combat_Anim(Strength, Warhead, land, PositionCoord);

	if (IsBright && !nullified) {
		unsigned int flags = 0;
		if (Warhead->CLDisableRed) flags = 2;
		if (Warhead->CLDisableGreen) flags |= 4;
		if (Warhead->CLDisableBlue) flags |= 8;
		Combat_Lighting(blast, Strength, Warhead, true, flags);
	}

	if (nullified) {
		AnimTypeClass const * nullanim = Rule->WeaponNullifyAnim;
		if (nullanim != NULL) {
			new AnimClass(nullanim, blast, 0, 1, ShapeFlags_Type(0x2600), Get_Explosion_Z(blast));
		}
		return;
	}

	if (anim != NULL) {
		AnimClass * aptr = new AnimClass(anim, blast, 0, 1, ShapeFlags_Type(0x2600), Get_Explosion_Z(blast));
		Mark_Bright_Anim(aptr, Warhead, IsBright);
		if (aptr == NULL && Warhead == Rule->NukeWarhead) {
			HousesType house = HOUSE_NONE;
			if (Payback != NULL) {
				house = Payback->House->Class->House;
			}
			AnimClass::Do_Atom_Damage(house, blast.As_Cell());
		}
	}

	if (Warhead->MaxDebris > 0) {
		int count = Random_Pick(Warhead->MinDebris, Warhead->MaxDebris - 1);
		if (Warhead->DebrisTypes.Count() > 0) {
			int index = 0;
			while (count > 0) {
				int number = abs((int)Scen->RandomNumber) % (Warhead->DebrisMaximums[index] + 1);
				if (number >= count) number = count;
				for (int i = 0; i < number; i++) {
					new VoxelAnimClass(Warhead->DebrisTypes[index], Center_Coord(), NULL);
				}
				count -= number;
				index++;
				if (index >= Warhead->DebrisTypes.Count()) {
					index = 0;
				}
			}
		}
		if (Warhead->DebrisTypes.Count() == 0) {
			for (; count > 0; count--) {
				new AnimClass(Rule->MetallicDebris[Random_Pick(0, Rule->MetallicDebris.Count() - 1)], Center_Coord() + Coord(0, 0, 20), 0, 1, ShapeFlags_Type(0x600), 0, false);
			}
		}
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!(Class->IsAirburst || Class->Splits)) return;
	auto *weapon = Class->AirburstWeapon;
	if (!weapon || !weapon->Bullet || !weapon->WarheadPtr) return;
	const Coord origin = PositionCoord;
	const Coord aim = Class->Around_Target() ? (TarCom ? TarCom->As_Coord() : TargetCoords) : origin;
	const Cell center = aim.As_Cell();
	auto launch = [&](AbstractClass *target) {
		auto *child = Create_Bullet(weapon->Bullet, target, Payback, weapon->Attack,
			weapon->WarheadPtr, weapon->MaxSpeed, weapon->IsBright);
		if (!child) return;
		child->Set_Weapon_Type(weapon);
		const DirType yaw((Dir256)(Random_Pick(0, 31) * 8));
		const TVelocity3D<double> velocity(yaw, DirType(DIR_S), weapon->MaxSpeed);
		const Coord endpoint=target ? target->Center_Coord() : aim;
		if (!child->Unlimbo(origin, velocity)) child->Release();
		else GameExtensions::Beams::ArcShot(weapon,origin,endpoint);
	};
	if (!Class->Splits) {
		AresFlight::AirburstCells(center, Class->AirburstSpread, [&](Cell cell) {
			if (Map.Is_Valid(cell)) launch(&Map[cell]);
		});
		return;
	}

	const int cluster = Class->Cluster;
	if (cluster <= 0) return;
	AresFlight::Candidates candidates;
	const auto *source = Payback ? Payback->House : nullptr;
	auto consider = [&](TechnoClass *unit, bool airborne) {
		if (!unit || !unit->IsActive || !unit->IsDown || unit->IsInLimbo || unit->Strength <= 0 ||
			(!Class->RetargetSelf && unit == Payback) || unit->In_Air() != airborne ||
			aim.Distance_To(unit->Get_Coord()) > 2 * CELL_LEPTON ||
			!weapon->WarheadPtr->Affects_House(source, unit->House)) return;
		candidates.Add(unit);
	};
	if (!TarCom || Class->RetargetAccuracy < 1.0) {
		// Only the occupied cell at a building's origin contributes. The two
		// decks and the aircraft tracker are disjoint by altitude.
		auto inspect = [&](Cell cell, ObjectClass *object) {
			for (; object; object = object->Next)
				if (object->Get_Cell() == cell) consider(As_Techno(object), false);
		};
		AresFlight::AirburstCells(center, 3.0, [&](Cell cell) {
			if (!Map.Is_Valid(cell)) return;
			inspect(cell, Map[cell].Cell_Occupier());
			inspect(cell, Map[cell].Cell_Bridge_Occupier());
		});
		if (weapon->Bullet->IsAntiAircraft) {
			const int lo = AircraftTracker.GetVectorIndex(Cell(center.X - 2, center.Y - 2));
			const int hi = AircraftTracker.GetVectorIndex(Cell(center.X + 2, center.Y + 2));
			for (int y = lo / 20; y <= hi / 20; ++y) {
				for (int x = lo % 20; x <= hi % 20; ++x) {
					auto &bin = AircraftTracker.TrackerVectors[x + y * 20];
					for (int j = 0; j < bin.Count(); ++j) consider(bin[j], true);
				}
			}
		}
	}
	int available = (std::max)(cluster, candidates.Count());
	for (int i = 0; i < cluster; ++i) {
		auto *target = TarCom;
		if (!target || Class->RetargetAccuracy <= 0.0 || Random_Double(0.0, 1.0) > Class->RetargetAccuracy) {
			int pick = Random_Pick(0, available - 1);
			if (Payback && candidates.Get(pick) == Payback && Random_Double(0.0, 1.0) > 0.5)
				pick = Random_Pick(0, available - 1);
			target = candidates.Take(pick);
			--available;
			if (!target) {
				const int dx = Random_Pick(-3, 3);
				Cell cell(center.X + dx, center.Y + Random_Pick(-3, 3));
				if (unsigned(cell.X) >= MAP_CELL_W || unsigned(cell.Y) >= MAP_CELL_H || !Map.Is_Valid(cell))
					cell = center;
				if (unsigned(cell.X) >= MAP_CELL_W || unsigned(cell.Y) >= MAP_CELL_H || !Map.Is_Valid(cell)) continue;
				target = &Map[cell];
			}
		}
		launch(target);
	}
#else
	if (Class->IsAirburst) {
		WeaponTypeClass * weapon = Class->AirburstWeapon;
		BulletTypeClass const * btype = weapon->Bullet;
		FacingType face = FACING_N;
		CellClass * cell = Get_Cell_Ptr();
		for (int i = 0; i < 8; i++) {
			CellClass * adjacent = &cell->Adjacent_Cell(face);
			face = Facing_Add(face, 1);
			BulletClass * bullet = Create_Bullet(btype, adjacent, Payback, weapon->Attack, weapon->WarheadPtr, 50, false);
			if (bullet != NULL) {
				TVelocity3D<double> velocity(DirType((Dir256)Random_Pick(DIR_MIN, DIR_NE)), DirType(DIR_S), weapon->MaxSpeed / 10);
				bullet->Unlimbo(PositionCoord, velocity);
			}
		}

		BulletClass * bullet = Create_Bullet(btype, cell, Payback, weapon->Attack, weapon->WarheadPtr, 50, false);
		if (bullet != NULL) {
			TVelocity3D<double> velocity(DirType((Dir256)Random_Pick(DIR_MIN, DIR_NE)), DirType(DIR_S), weapon->MaxSpeed / 10);
			bullet->Unlimbo(PositionCoord, velocity);
		}
	}
#endif
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/cell_spread.h"
#endif
namespace Unsorted { extern Cell CellSpreadTable[]; }

// FUNCTION: GAMEMD 0x0046A310
void BulletClass::Shrapnel(void)
{
	int configured = Class->ShrapnelCount;
	int count;
	if (configured < 0) {
		if (Payback == NULL) {
			count = 3;
		} else {
			count = -configured - ::Distance(Payback->Center_Coord(), PositionCoord) / CELL_LEPTON;
			if (count <= 0) {
				return;
			}
		}
	} else {
		count = configured;
	}

	if (Get_Cell_Ptr()->Cell_Occupier() == NULL ||
		Get_Cell_Ptr()->Cell_Occupier()->Fetch_RTTI() == RTTI_BUILDING) {
		return;
	}

	WeaponTypeClass * weapon = Class->ShrapnelWeapon;
	BulletTypeClass const * type = weapon->Bullet;
	Cell center = Get_Cell();
	int range = weapon->Range / CELL_LEPTON;
	int fired = 0;
	TVelocity3D<double> velocity;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	AreaDamage::Cells cells(center, range, 1);
	Cell next;
	while (cells.Next(next)) {
		if (!Map.Is_Valid(next)) continue;
		{
			CellClass * cellptr = &Map[next];
#else
	for (int radius = 1; radius <= range; radius++) {
		int end = MapClass::RadiusCount[radius];
		for (int index = MapClass::RadiusCount[radius - 1]; index < end; index++) {
			CellClass * cellptr = &Map[center + Unsorted::CellSpreadTable[index]];
#endif
			ObjectClass * object = cellptr->Cell_Occupier();
			if (object != NULL && object != Payback && Payback != NULL &&
				!Payback->House->Is_Ally(object)) {
				BulletClass * bullet = Create_Bullet(type, object, Payback,
					weapon->Attack, weapon->WarheadPtr, weapon->MaxSpeed, weapon->IsBright);
				if (bullet != NULL) {
					velocity.Set(0, 0, 0);
					velocity.Set_Yaw(::Direction(PositionCoord, object->Center_Coord()));
					velocity.Set_Pitch(DirType(DIR_NE));
					velocity.Set_Speed(weapon->MaxSpeed);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					const Coord end=object->Center_Coord();
					if (bullet->Unlimbo(PositionCoord, velocity)) GameExtensions::Beams::ArcShot(weapon,PositionCoord,end);
#else
					bullet->Unlimbo(PositionCoord, velocity);
#endif
					Coord source;
					source = PositionCoord;
					if (weapon->IsLaser && Payback != NULL) {
						Payback->CreateLaser(object, 0, weapon, source);
					}
					if (weapon->IsElectricBolt && Payback != NULL) {
						Payback->CreateEBolt(object, weapon, source);
					}
				}
				fired++;
				if (fired == count) {
					return;
				}
			}
		}
	}

	for (; fired < count; fired++) {
		Cell cell = Get_Cell();
		cell.X += Random_Pick(-2, 2);
		cell.Y += Random_Pick(-2, 2);
		BulletClass * bullet = Create_Bullet(type, &Map[cell], Payback,
			weapon->Attack, weapon->WarheadPtr, weapon->MaxSpeed, weapon->IsBright);
		if (bullet != NULL) {
			velocity.Set(0, 0, 0);
			CellClass & destination = Map[cell];
			velocity.Set_Yaw(::Direction(PositionCoord, destination.Center_Coord()));
			velocity.Set_Speed(weapon->MaxSpeed);
			velocity.Set_Pitch(DirType(DIR_NE));
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (bullet->Unlimbo(PositionCoord, velocity)) GameExtensions::Beams::ArcShot(weapon,PositionCoord,destination.Center_Coord());
#else
			bullet->Unlimbo(PositionCoord, velocity);
#endif
			Coord source;
			source = PositionCoord;
			if (weapon->IsLaser && Payback != NULL) {
				Payback->CreateLaser(&Map[cell], 0, weapon, source);
			}
			if (weapon->IsElectricBolt && Payback != NULL) {
				Payback->CreateEBolt(&Map[cell], weapon, source);
			}
		}
	}
}

// FUNCTION: GAMEMD 0x0046ADE0
void BulletClass::ApplyRadiationToCell(Cell cell, int radius, int amount)
{
	CellClass * cptr = &Map[cell];
	RadSiteClass * site = cptr->Get_Rad_Site();
	if (site == NULL) {
		site = new RadSiteClass();
		site->SetBaseCell(&cell);
		site->SetSpread(radius);
		site->SetRadLevel(amount);
		site->Activate();
		cptr->Set_Rad_Site(site);
	} else {
		site->Add(amount);
	}
}

// FUNCTION: GAMEMD 0x0046AE70
HRESULT STDMETHODCALLTYPE BulletClass::Load(IStream * stream)
{
	HRESULT result = BASECLASS::Load(stream);
	if (SUCCEEDED(result)) {
		new (this) BulletClass(NoInitClass());
		if (NextAnim != NULL) {
			AnimPtrTracker.Add(this);
		}

		Swizzle_Pointer(&Class);
		Swizzle_Pointer(&YR_RAW_LINK(Payback));
		Swizzle_Pointer(&Warhead);
		Swizzle_Pointer(&YR_RAW_LINK(TarCom));
		Swizzle_Pointer(&WeaponType);
		Swizzle_Pointer(&NextAnim);
	}
	return(result);
}

// FUNCTION: GAMEMD 0x0046AFB0
HRESULT STDMETHODCALLTYPE BulletClass::Save(IStream * stream, BOOL cleardirty)
{
	return(BASECLASS::Save(stream, cleardirty));
}

// FUNCTION: GAMEMD 0x0046AFD0
ULONG STDMETHODCALLTYPE BulletClass::AddRef(void)
{
	COMRefCount++;
	return(InterlockedIncrement(&RefCount));
}

// FUNCTION: GAMEMD 0x0046AFF0
ULONG STDMETHODCALLTYPE BulletClass::Release(void)
{
	COMRefCount--;
	ULONG count = InterlockedDecrement(&RefCount);
	if (count == 0) {
		delete this;
	}
	return(count);
}

// FUNCTION: GAMEMD 0x0046B030
bool BulletClass::Is_Homing(void) const
{
	if (Class->ROT > 0) {
		return(true);
	}
	return(false);
}

// FUNCTION: GAMEMD 0x0046B050
BulletClass * __fastcall Create_Bullet(BulletTypeClass const * type, AbstractClass * target, TechnoClass * payback, int strength, WarheadTypeClass const * warhead, int max_speed, bool bright)
{
	LPVOID unk = NULL;
	if (FAILED(CoCreateInstance(CLSID_BulletClass, NULL, CLSCTX_INPROC_SERVER | CLSCTX_INPROC_HANDLER | CLSCTX_LOCAL_SERVER, IID_IUnknown, &unk))) {
		return(NULL);
	}

	BulletClass * bullet = (BulletClass *)unk;
	bullet->Construct(type, target, payback, strength, warhead, max_speed, bright);
	return(bullet);
}

// FUNCTION: GAMEMD 0x0046B0C0
void BulletClass::Draw_Voxel(VoxelDataStruct const & voxeldata, Matrix3D const & transform, Point2D const & drawpoint, Rect const & cliprect, int frame, ShapeFlags_Type flags, int brightness) const
{
	VoxelLibrary * voxlib = voxeldata.VoxLib;
	MotionLibrary * motlib = voxeldata.MotLib;

	VoxelDrawSystem::Precalculate_Light(voxlib, 0, 0, transform, VoxelLightSource);
	VoxelDrawSystem::Reset();

	for (unsigned int i = 0; i < voxlib->Get_Layer_Count(); i++) {
		Matrix3D matrix;
		if (motlib != NULL) {
			Matrix3D hva_transform = motlib->Get_Layer_Matrix(i, frame);
			matrix = transform * hva_transform;
		}
		VoxelDrawSystem::Prep_For_Object(voxlib, i, 0, VoxelCameraMatrix * matrix);
	}

#if defined(YR_X64_DX11)
	// Keep bombs in painter order with the ships below them. Locking the
	// destination for a software blit resolves earlier draws without water tags.
	if (!Class->Flat && flags == SHAPE_ALPHA && YR::Display::Is_Sprite_Capture_Active(LogicalSurface)) {
		YR::Display::VoxelProjectionInput projection{};
		SurfaceRegion projected;
		if (VoxelDrawSystem::Prepare_Dx11_Projection(projection, projected)) {
			auto* convert = ColorSchemes[Class->Color]->Converter;
			const auto bounds = VoxelDrawSystem::Get_Surface()->Get_Rect();
			Rect source = projected.Bounds;
			Rect dest(projected.Point + drawpoint, source.Width, source.Height);
			if (XSurface::Clip_Software_Copy(dest, cliprect, LogicalSurface->Get_Rect(), source, bounds, bounds)
				&& Try_Queue_Voxel_Blit(*LogicalSurface, cliprect, dest.Top_Left(), source, projection,
					convert->Blitter_From_Flags(flags), 0, ZGRAD_90DEG, brightness, 0)) {
				convert->Set_Remap(nullptr);
				return;
			}
		}
	}
#endif
	SurfaceRegion region = VoxelDrawSystem::Render();
	int extra = 0;
	ShapeFlags_Type f = ShapeFlags_Type(flags & ~SHAPE_REMAP);
	if (Class->Flat) {
		extra = DAT_0081AF00;
		f = ShapeFlags_Type(f | 0x2000);
	}

	Blit_Block(*LogicalSurface, *ColorSchemes[Class->Color]->Converter, *VoxelDrawSystem::Get_Surface(), region.Bounds, region.Point + drawpoint, cliprect, NULL, ColorSchemes[Class->Color]->Converter->Blitter_From_Flags(f), extra, Class->Flat ? ZGRAD_GROUND : ZGRAD_90DEG, brightness, 0, 0);
}

// FUNCTION: GAMEMD 0x0046B260
void BulletClass::Set_Weapon_Type(WeaponTypeClass * weapon)
{
	WeaponType = weapon;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	Range = weapon ? weapon->Effects.ProjectileRange : 100000;
#endif
}

// FUNCTION: GAMEMD 0x0046B270
WeaponTypeClass * BulletClass::Get_Weapon_Type(void) const
{
	return(WeaponType);
}

// FUNCTION: GAMEMD 0x0046B280
void BulletClass::InitScalable(void)
{
	ScalableBullets.Add(this);
	int extra = ScalableBullets.Count() - 5;
	if (extra < 0) {
		extra = 0;
	}
	Class->SetScaledSpawnDelay(Class->SpawnDelay + extra / 3);
}

// FUNCTION: GAMEMD 0x0046B310
void BulletClass::NukeMaker(void)
{
	AbstractClass * target = TarCom;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!target || !WeaponType || !WeaponType->Bullet) return;
#endif
	CellClass * cptr = &Map[target->Center_Coord().As_Cell()];
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	auto sw = MissileIndex >= 0 && MissileIndex < SuperWeaponTypes.Count() ? SuperWeaponTypes[MissileIndex] : nullptr;
	int payload = sw && sw->Powers.Payload != -2 ? sw->Powers.Payload : int(WeaponTypeClass::From_Name("NukePayload"));
	if (payload < 0 || payload >= Weapons.Count() || !Weapons[payload]->Bullet) return;
	auto weapon = Weapons[payload];
#else
	WeaponTypeClass * weapon = Weapons[WeaponTypeClass::From_Name("NukePayload")];
#endif

	BulletTypeClass const * type = weapon->Bullet;
	WarheadTypeClass const * warhead = weapon->WarheadPtr;
	int speed = weapon->MaxSpeed;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (sw && sw->SW.Warhead >= 0 && sw->SW.Warhead < Warheads.Count()) warhead = Warheads[sw->SW.Warhead];
	int damage = sw && sw->SW.Damage != INT_MIN ? sw->SW.Damage : weapon->Attack;
	auto bullet = Create_Bullet(type, target, Payback, damage, warhead, speed, true);
	if (bullet) bullet->MissileIndex = MissileIndex;
#else
	BulletClass * bullet = Create_Bullet(type, target, Payback, weapon->Attack, warhead, speed, true);
#endif
	if (bullet != NULL) {
		bullet->Limbo();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		bullet->Set_Weapon_Type(weapon);
#else
		bullet->WeaponType = weapon;
#endif
		Coord coord = cptr->Center_Coord();
		coord = coord + Coord(0, 0, WeaponType->Bullet->DetonationAltitude);
		TVelocity3D<double> velocity(DIR_N, DIR_N, -1.0);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (!bullet->Unlimbo(coord, velocity)) bullet->Delete_Me();
#else
		bullet->Unlimbo(coord, velocity);
#endif
	}
}

// FUNCTION: GAMEMD 0x0046B540
int BulletClass::Fetch_Object_Size(void) const
{
	return(sizeof(*this));
}

// FUNCTION: GAMEMD 0x0046B550
RTTIType BulletClass::Fetch_RTTI(void) const
{
	return(RTTI_BULLET);
}

// FUNCTION: GAMEMD 0x0046B560
HRESULT STDMETHODCALLTYPE BulletClass::GetClassID(CLSID * retval)
{
	if (retval == NULL) return(E_POINTER);
	*retval = CLSID_BulletClass;
	return(S_OK);
}

// FUNCTION: GAMEMD 0x0046B5A0
void BulletClass::Assign_Target(AbstractClass * target)
{
	TarCom = target;
}

// FUNCTION: GAMEMD 0x0046B5B0
ObjectTypeClass const * BulletClass::Class_Of(void) const
{
	return(Class);
}

// SYNTHETIC: GAMEMD 0x0046B5C0
// ??_GBulletClass@@UAEPAXI@Z

// TEMPLATE: GAMEMD 0x0046B5E0
// ?Clear@?$DynamicVectorClass@PAVBulletClass@@@@UAEXXZ
// TEMPLATE: GAMEMD 0x0046B610
// ?ID@?$DynamicVectorClass@PAVBulletClass@@@@UAEHPBQAVBulletClass@@@Z
// TEMPLATE: GAMEMD 0x0046B630
// ?GetItem@?$VectorClass@PAVBulletClass@@@@UBEPAVBulletClass@@H@Z

// TEMPLATE: GAMEMD 0x0046B640
// ??0?$CDTimerClass@VFrameTimerClass@@@@QAE@H@Z

// TEMPLATE: GAMEMD 0x0046B660
// ??8?$VectorClass@PAVBulletClass@@@@UBE_NABV0@@Z
// TEMPLATE: GAMEMD 0x0046B6A0
// ?Resize@?$VectorClass@PAVBulletClass@@@@UAE_NHPBQAVBulletClass@@@Z
// TEMPLATE: GAMEMD 0x0046B750
// ?Clear@?$VectorClass@PAVBulletClass@@@@UAEXXZ

// TEMPLATE: GAMEMD 0x0046B780
// ?ID@?$VectorClass@PAVBulletClass@@@@UAEHABQAVBulletClass@@@Z
// TEMPLATE: GAMEMD 0x0046B7C0
// ?ID@?$VectorClass@PAVBulletClass@@@@UAEHPBQAVBulletClass@@@Z
// TEMPLATE: GAMEMD 0x0046B7E0
// ?Resize@?$DynamicVectorClass@PAVBulletClass@@@@UAE_NHPBQAVBulletClass@@@Z
// TEMPLATE: GAMEMD 0x0046B890
// ?ID@?$DynamicVectorClass@PAVBulletClass@@@@UAEHABQAVBulletClass@@@Z
// SYNTHETIC: GAMEMD 0x0046B8C0
// ??_G?$VectorClass@PAVBulletClass@@@@UAEPAXI@Z
// SYNTHETIC: GAMEMD 0x0046B910
// ??_G?$DynamicVectorClass@PAVBulletClass@@@@UAEPAXI@Z

// TEMPLATE: GAMEMD 0x0046B960
// ??Y?$TVelocity3D@N@@QAEAAV0@ABV0@@Z

// FUNCTION: GAMEMD 0x0046B990
// BulletClass::AddRef

// FUNCTION: GAMEMD 0x0046B9A0
// BulletClass::Release
