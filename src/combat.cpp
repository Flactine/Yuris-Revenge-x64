// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#include "always.h"
#include "_map.h"
#include "geometry.h"
#include "combat.h"
#if defined(YR_X64_DX11)
#include "game/water_impacts.h"
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/engine_combat.h"
#include "game/extensions/directional_hit.h"
#include "game/extensions/counter_runtime.h"
#endif
#include "_rtti.h"
#include "_rules.h"
#include "_tactica.h"
#include "aircraft.h"
#include "anim.h"
#include "bound.h"
#include "building.h"
#include "builtype.h"
#include "ccrand.h"
#include "cell.h"
#include "globals.h"
#include "goptions.h"
#include "incdec.h"
#include "infantry.h"
#include "infatype.h"
#include "inline.h"
#include "isotype.h"
#include "mouse.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/cell_spread.h"
#include "game/extensions/unit_runtime.h"
#include "game/extensions/sling_index.h"
#include "game/ares_emp.h"
#include "game/ares_operator.h"
#include "game/extensions/techno_policy.h"
#endif
#include "overtype.h"
#include "ovrlight.h"
#include "partsys.h"
#include "psystype.h"
#include "rules.h"
#include "scenario.h"
#include "stimer.h"
#include "tactical.h"
#include "team.h"
#include "teamtype.h"
#include "tiberium.h"
#include "unit.h"
#include "unittype.h"
#include "vanim.h"
#include "vein.h"
#include "warhead.h"
#include "mph.hh"
#include <windef.h>

// SYNTHETIC: GAMEMD 0x00488F70 SYMBOL
// _$E2
// SYNTHETIC: GAMEMD 0x00488F90 SYMBOL
// _$E44
// SYNTHETIC: GAMEMD 0x00488FC0 SYMBOL
// _$E47
// SYNTHETIC: GAMEMD 0x00488FE0 SYMBOL
// _$E50
// SYNTHETIC: GAMEMD 0x00489000 SYMBOL
// _$E53
// SYNTHETIC: GAMEMD 0x00489020 SYMBOL
// _$E56
// SYNTHETIC: GAMEMD 0x00489040 SYMBOL
// _$E59
// SYNTHETIC: GAMEMD 0x00489060 SYMBOL
// _$E62
// SYNTHETIC: GAMEMD 0x004890A0 SYMBOL
// _$E65
// SYNTHETIC: GAMEMD 0x004890D0 SYMBOL
// _$E68
// SYNTHETIC: GAMEMD 0x00489100 SYMBOL
// _$E71
// SYNTHETIC: GAMEMD 0x00489130 SYMBOL
// _$E74
// SYNTHETIC: GAMEMD 0x00489140 SYMBOL
// _$E77
// SYNTHETIC: GAMEMD 0x00489160 SYMBOL
// _$E80

// FUNCTION: GAMEMD 0x00489180
int Modify_Damage(int damage, WarheadTypeClass const * warhead, ArmorType armor, int distance)
{
	if (!damage || Scen->Special.IsInert || warhead == NULL) return(0);

	if (damage < 0) {
		if (distance < 8) return(damage);
		return(0);
	}

	float fdamage = (float)damage;
	float fmin = fdamage * warhead->PercentAtMax;
	int spread = (int)(warhead->SpreadFactor * 256.0f);
	if (fmin != fdamage && spread) {
		damage = (int)((fdamage - fmin) * (spread - distance) / spread + fmin);
	}

	damage = MAX(damage, 0);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	damage = (int)(damage * warhead->Versus(armor));
#else
	damage = (int)(damage * warhead->Modifier[armor]);
#endif
	return(MIN(damage, Rule->MaxDamage));
}

// FUNCTION: GAMEMD 0x00489270
void Chain_Reaction_Damage(Cell const & cell)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (unsigned(cell.X) >= MAP_CELL_W || unsigned(cell.Y) >= MAP_CELL_H || !Map.Is_Valid(cell)) return;
	auto &tile = Map[cell];
	if (tile.Overlay < 0 || tile.OverlayData <= 1 || !OverlayTypes[tile.Overlay]->IsChainReaction) return;
	const int id = tile.Tiberium_Type_Here();
	if (id < 0 || id >= Tiberiums.Count() || Scen->RandomNumber(0, 99) >= 5 * tile.OverlayData) return;
	const auto *ore = Tiberiums[id];
	const int levels = tile.OverlayData / 2;
	const auto *warhead = ore->ExplosionWarhead ? ore->ExplosionWarhead : Rule->C4Warhead;
	const auto pos = tile.Center_Coord();
	tile.Reduce_Tiberium(levels); // also schedules regrowth of previously full cells
	const auto power = static_cast<long long>(ore->Power) * levels;
	if (warhead && power > 0) {
		const int damage = power > INT_MAX ? INT_MAX : int(power);
		if (const auto *anim = Combat_Anim(damage > INT_MAX / 4 ? INT_MAX : damage * 4, warhead, tile.Land_Type(), pos))
			Mark_Bright_Anim(new AnimClass(anim, pos, 0, 1, ShapeFlags_Type(0x600), 0), warhead);
		Explosion_Damage(pos, damage, nullptr, warhead, false);
	}
	if (!Rule->ChainReactionAnim) return;
	// Independent delayed propagation for each of the eight adjacent ore cells.
	for (int dir = 0; dir < 8; ++dir) {
		const Cell next = ::Adjacent_Cell(cell, FacingType(dir));
		if (unsigned(next.X) >= MAP_CELL_W || unsigned(next.Y) >= MAP_CELL_H || !Map.Is_Valid(next)) continue;
		auto &neighbor = Map[next];
		if (neighbor.OverlayData > 2 && neighbor.Tiberium_Type_Here() != TIBERIUM_NONE && Scen->RandomNumber(0, 99) < 80)
			new AnimClass(Rule->ChainReactionAnim, neighbor.Center_Coord(), Scen->RandomNumber(15, 120), 1, ShapeFlags_Type(0x600), 0);
	}
#endif
}

namespace Unsorted { extern Cell CellSpreadTable[]; }

struct DamageGroup {
	ObjectClass *Target;
	int Distance;
};

// FUNCTION: GAMEMD 0x00489280
int __fastcall Explosion_Damage(
	Coord const &coord,
	int strength,
	TechnoClass *source,
	WarheadTypeClass const *warhead,
	bool chain,
	HouseClass *house)
{
	int distance;
	ObjectClass *object;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	AreaDamage::Hits groups;
	const auto* projectile=GameExtensions::Directional::Explosion::Take();
#else
	DynamicVectorClass<DamageGroup *> groups;
#endif
	int i;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!warhead || (!strength && !warhead->AllowZeroDamage && !warhead->EMPDuration && !warhead->CurtainDuration) || Scen->Special.IsInert) {
#else
	if (!strength || Scen->Special.IsInert || warhead == 0) {
#endif
		return 1;
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const int rings = AreaDamage::Radius(warhead->SpreadFactor);
	HouseClass *curtainOwner = warhead->CurtainDuration && source && source->House ? source->House : house;
	int range = (int)(warhead->SpreadFactor * 256.0f);
#else
	int range = (int)(warhead->SpreadFactor * 256.0f);
#endif
	bool crush = false;

	if (warhead == Rule->CrushWarhead) {
		crush = true;
	}

	Cell cell = coord.As_Cell();
	CellClass *cptr = &Map[cell];
	bool isbridge = false;
	bool hit = false;
	bool blocked = false;
	bool close = true;

	if (warhead->SpreadFactor > 0.5f) {
		close = false;
	}

	int cell_height = Map.Get_Height_GL(cell);

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const bool trackedAir = warhead->Affects_Air(coord.Z - cell_height, cptr->IsUnderBridge, Rule->DamageAirConsiderBridges);
	// Exact eligibility and distance are shared by spatially indexed sling candidates.
	auto collectPayload=[&](ObjectClass* candidate) {
		if (candidate->Fetch_RTTI()!=RTTI_UNIT) return;
		auto& carrier=*static_cast<UnitClass*>(candidate);
		if (carrier.LiftedUnit<0 || carrier.IsInLimbo || !carrier.IsActive ||
			!carrier.IsDown || carrier.Strength<=0 || !warhead->MaxAffect) return;
		auto* link=TargetTracker.Find_Index(carrier.LiftedUnit);
		if (!link || !link->Data || link->Data->Fetch_RTTI()!=RTTI_UNIT) return;
		auto* cargo=static_cast<UnitClass*>(link->Data);
		if (cargo->Transporter!=&carrier || !cargo->IsInLimbo || !cargo->IsActive ||
			!cargo->Class || cargo->Strength<=0 || !GameExtensions::Units::IsPayload(*cargo)) return;
		if (cargo==source && !GameExtensions::AreaDamageAllowsSelf(cargo->Class->DamageSelf,
			GameExtensions::WarheadPolicy::AllowDamageOnSelf(warhead),crush)) return;
		if (Scen->Special.IsHarvesterImmune && Rule->HarvesterUnit.Is_In_List(cargo->Class)) return;
		const int d=coord.Distance_To(GameExtensions::Units::SlingPosition(carrier));
		if (d>range) return;
		if (close && d<0x55 && cargo->IsIronCurtained() && !cargo->ForceShielded) blocked=true;
		groups.Add(cargo,d,1,warhead->CurtainDuration!=0,carrier.Fetch_ID());
	};
	if (trackedAir) {
#else
	if (cell_height < coord.Z) {
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// Visit each overlapping aircraft bin once, including off-diagonal
		// bins outside the small native stencil. Do not drain shared scratch.
		const int extent = MAX(1, rings);
		const int lo = AircraftTracker.GetVectorIndex(Cell(cell.X - extent, cell.Y - extent));
		const int hi = AircraftTracker.GetVectorIndex(Cell(cell.X + extent, cell.Y + extent));
		for (int y = lo / 20; y <= hi / 20; ++y) {
			for (int x = lo % 20; x <= hi % 20; ++x) {
				auto& bin = AircraftTracker.TrackerVectors[x + y * 20];
				for (int index = 0; index < bin.Count(); ++index) {
					auto* techno = bin[index];
					if (!techno || !techno->IsActive || !techno->IsDown || techno->Strength <= 0) continue;
					collectPayload(techno);
					if (techno == source && !GameExtensions::AreaDamageAllowsSelf(
						source->Techno_Type_Class()->DamageSelf,
						GameExtensions::WarheadPolicy::AllowDamageOnSelf(warhead), false)) continue;
					distance = coord.Distance_To(techno->PositionCoord);
					if (distance > range) continue;
					if (close && distance < 0x55 && techno->IsIronCurtained() && !techno->ForceShielded) blocked = true;
					groups.Add(techno, distance, warhead->MaxAffect, warhead->CurtainDuration != 0);
				}
			}
		}
#else
		AircraftTracker.FillCurrentVector(
			cptr, (int)warhead->SpreadFactor);

		TechnoClass *techno;
		while ((techno = AircraftTracker.Get()) != 0) {
			if (techno->IsActive &&
				techno->IsDown &&
				techno->Strength > 0) {
				distance = coord.Distance_To(techno->PositionCoord);

				if (distance <= range) {
					if (close &&
						distance < 0x55 &&
						techno->IsIronCurtained() &&
						!techno->ForceShielded) {
						blocked = true;
					}

					DamageGroup *group = new DamageGroup;
					group->Target = techno;
					group->Distance =
						coord.Distance_To(techno->PositionCoord);
					groups.Add(group);
				}
			}
		}
#endif
	}

	if (cptr->IsUnderBridge &&
		coord.Z > Map.Get_Height_GL(coord) +
			BRIDGE_LEPTON_HEIGHT / 2) {
		isbridge = true;
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	AreaDamage::Cells cells(cell, rings);
	Cell tcell;
	while (cells.Next(tcell)) {
		const int m = tcell == cell ? 0 : 1;
		if (!Map.Is_Valid(tcell)) continue;
#else
	int rings = (int)(warhead->SpreadFactor + 0.99);

	for (int m = 0; m < MapClass::RadiusCount[rings]; m++) {
		Cell tcell = cell + Unsorted::CellSpreadTable[m];
#endif
		cptr = &Map[tcell];

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if ((strength || warhead->AllowZeroDamage) && cptr->Overlay != -1) {
#else
		if (cptr->Overlay != -1) {
#endif
			OverlayTypeClass *overlay = OverlayTypes[cptr->Overlay];

			if (overlay->IsChainReaction &&
				(!overlay->IsTiberium ||
				 warhead->IsTiberiumDestroyer) &&
				chain) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				Chain_Reaction_Damage(tcell);
#else
				cptr->Reduce_Tiberium(strength / 10);
#endif
			}

			if (overlay->IsWall) {
				if (warhead->WallAbsoluteDestroyer) {
					cptr->Reduce_Wall(-1);
				} else if (
					warhead->IsWallDestroyer ||
					(warhead->IsWoodDestroyer &&
					 overlay->Armor == ARMOR_WOOD)) {
					cptr->Reduce_Wall(strength);
				}
			}

			if (cptr->Overlay == -1) {
				cptr->BecomeUntargetable();
			}
		}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// The deck and ground have independent occupant chains. Keep the
		// original 3D distance test and process terrain only once per cell.
		ObjectClass *deck = cptr->Cell_Bridge_Occupier();
		for (object = cptr->Cell_Occupier(); object || deck; object = object->Next) {
			if (!object) {
				object = deck;
				deck = nullptr;
			}
			// During takeoff a tracked aircraft can still be linked to its cell.
			// The bin pass already considered it. Don't consume another hit.
			if (trackedAir && object->Is_Techno() &&
				static_cast<TechnoClass *>(object)->GetLastFlightMapCoords() != CELL_NONE) continue;
#else
		object = cptr->Cell_Occupier(isbridge);

		for (; object; object = object->Next) {
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			collectPayload(object);
			const bool selfDamageAllowed = object != source || GameExtensions::AreaDamageAllowsSelf(
				source->Techno_Type_Class()->DamageSelf,warhead &&
				GameExtensions::WarheadPolicy::AllowDamageOnSelf(warhead),crush);
#else
			const bool selfDamageAllowed = object != source ||
				source->Techno_Type_Class()->DamageSelf || crush;
#endif
			if (selfDamageAllowed && object->IsActive) {
				if (object->Fetch_RTTI() == RTTI_UNIT &&
					Scen->Special.IsHarvesterImmune) {
					if (Rule->HarvesterUnit.Is_In_List(
							(UnitTypeClass *)object->Class_Of())) {
						continue;
					}
				}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				DamageGroup item{object, 0};
				DamageGroup* group = &item;
#else
				DamageGroup *group = new DamageGroup;
				group->Target = object;
#endif

				if (object->Fetch_RTTI() == RTTI_BUILDING) {
					if (m == 0) {
						if (coord.Z - cptr->Center_Coord().Z >
							LEVEL_LEPTON_H * 2) {
							group->Distance =
								Distance(coord, cptr->Center_Coord()) -
								LEVEL_LEPTON_H * 2;
						} else {
							group->Distance = 0;
						}
					} else {
						group->Distance =
							Distance(coord, cptr->Center_Coord());
					}
				} else {
					group->Distance =
						Distance(coord, object->Target_Coord());
				}

				if (close && m == 0 && object) {
					if (object->Is_Techno() &&
						((TechnoClass *)object)->IsIronCurtained() &&
						!((TechnoClass *)object)->ForceShielded &&
						group->Distance < 0x55) {
						blocked = true;
					}
				}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				groups.Add(object, group->Distance, warhead->MaxAffect, warhead->CurtainDuration &&
					(group->Distance <= range || (object->Fetch_RTTI() == RTTI_AIRCRAFT && object->In_Air() && group->Distance / 2 <= range)));
#else
				groups.Add(group);
#endif
			}
		}
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Per explosion, supplement the native hit order using only overlapping sling bins;
	// the one-hit cap deduplicates visited carriers without widening their search or scanning all carriers.
	if (warhead->MaxAffect && GameExtensions::Units::HasIndexedPayloads()) {
		for (int y=GameExtensions::Transport::SlingAxis(int64_t(coord.Y)-range);y<=GameExtensions::Transport::SlingAxis(int64_t(coord.Y)+range);++y) {
			for (int x=GameExtensions::Transport::SlingAxis(int64_t(coord.X)-range);x<=GameExtensions::Transport::SlingAxis(int64_t(coord.X)+range);++x) {
				for (const int id:GameExtensions::Units::PayloadBin(x+y*32)) {
					auto* entry=TargetTracker.Find_Index(id);
					if (!entry || !entry->Data || entry->Data->Fetch_ID()!=id || entry->Data->Fetch_RTTI()!=RTTI_UNIT) continue;
					auto* carrier=static_cast<UnitClass*>(entry->Data);
					if (trackedAir || carrier->GetLastFlightMapCoords()==CELL_NONE) collectPayload(carrier);
				}
			}
		}
	}
	const YR::Common::Combat::Engine::Identity attacker(source);
#endif
	for (int j = 0; j < groups.Count(); j++) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		object = groups[j].LiveTarget();
		if (source && !attacker.Matches(source)) source = nullptr;
		if (!object) continue;
		distance = groups[j].Distance;
#else
		object = groups[j]->Target;
		distance = groups[j]->Distance;
#endif

		if (object->IsActive &&
			(object->Fetch_RTTI() != RTTI_BUILDING ||
			 !((BuildingClass *)object)->Class->IsInvisibleInGame)) {
			if (!blocked ||
				(object &&
				 object->Is_Techno() &&
				 ((TechnoClass *)object)->IsIronCurtained())) {
				if (object->Fetch_RTTI() == RTTI_AIRCRAFT && object->In_Air()) {
					distance /= 2;
				}

				bool present=object->IsDown && !object->IsInLimbo;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (groups[j].carrier>=0) {
					const auto* host=TargetTracker.Find_Index(groups[j].carrier);
					const auto* cargo=static_cast<UnitClass*>(object);
					const auto* carrier=host && host->Data && host->Data->Fetch_RTTI()==RTTI_UNIT
						? static_cast<const UnitClass*>(host->Data) : nullptr;
					present=carrier && cargo->Transporter==carrier && cargo->IsInLimbo &&
						carrier->IsActive && carrier->IsDown && !carrier->IsInLimbo && carrier->Strength>0 &&
						GameExtensions::Units::IsPayload(*cargo);
				}
#endif
				if (object->Strength > 0 && present && distance <= range) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					if (warhead->EMPDuration && object->Is_Techno() && groups.FirstPulse(object, warhead->MaxAffect)) {
						hit = true;
						if (AresEMP::Apply(*static_cast<TechnoClass*>(object), *warhead, source, house) || !groups[j].LiveTarget()) continue;
						if (source && !attacker.Matches(source)) source = nullptr;
					}
					if (warhead->CurtainDuration && object->Is_Techno() && groups.LastCurtain(object, j)) {
						hit = true;
						if (strength || warhead->AllowZeroDamage) {
							int damage = strength;
							GameExtensions::Directional::Hit bearing(projectile,object,damage);
							GameExtensions::Counters::BlastLocation center(object,warhead,coord.As_Cell().X,coord.As_Cell().Y);
							const auto result = object->Take_Damage(damage, distance, warhead, source, false, false, house);
							if (result == RESULT_DESTROYED || result == RESULT_ALREADY_DESTROYED || !groups[j].LiveTarget()) continue;
						}
						AresOperator::Curtain(*static_cast<TechnoClass*>(object), *warhead, curtainOwner);
						continue;
					}
					if (!strength && !warhead->AllowZeroDamage) continue;
#endif
					int damage = strength;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					GameExtensions::Directional::Hit bearing(projectile,object,damage);
					GameExtensions::Counters::BlastLocation center(object,warhead,coord.As_Cell().X,coord.As_Cell().Y);
#endif
					object->Take_Damage(
						damage, distance, warhead,
						source, false, false, house);
					hit = true;
				}
			}
		}
	}

#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
	for (int k = 0; k < groups.Count(); k++) {
		delete groups[k];
	}

	groups.Delete_All();
#else
	if (source && !attacker.Matches(source)) source = nullptr;
#endif

	if (blocked) {
		return 2;
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!strength && !warhead->AllowZeroDamage) return hit ? 0 : 1;
#endif
	double force =
		strength * 0.01 < 4.0 ? strength * 0.01 : 4.0;

	if (warhead->IsRocker && force > 0.3) {
		for (int x = cell.X - 3; x <= cell.X + 3; x++) {
			for (int y = cell.Y - 3; y <= cell.Y + 3; y++) {
				object = isbridge
					? Map[Cell(x, y)].Cell_Bridge_Occupier()
					: Map[Cell(x, y)].Cell_Occupier(false);

				for (; object; object = object->Next) {
					TechnoClass *techno =
						Dynamic_Cast<TechnoClass *>(object);

					if (techno) {
						if ((short)x == cell.X &&
							(short)y == cell.Y &&
							source) {
							Coord tcoord = techno->PositionCoord;
							Coord scoord = source->PositionCoord;

							TPoint3D<float> dir(
								(float)(scoord.X - tcoord.X),
								(float)(scoord.Y - tcoord.Y),
								(float)(scoord.Z - tcoord.Z));

							dir = dir.Normalize() * 10.0f;
							tcoord += Coord(dir.X, dir.Y, dir.Z);

							techno->vt_entry_3D8(
								tcoord, (float)force, false);
						} else if (warhead->SpreadFactor > 0.0f) {
							techno->vt_entry_3D8(
								coord, (float)force, false);
						}
					}
				}
			}
		}
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// The original wave and particle paths have their own collapse rolls.
	if (Rule->FixDestroyableCliffs && Map[cell].Is_Tile_Destroyable_Cliff() && Percent_Chance(Rule->CollapseChance)) {
		Map.Collapse_Cliff(&Map[cell]);
	}
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const bool ion = warhead->Impact.DestroysBridge(warhead == Rule->IonCannonWarhead);
#else
	bool ion = warhead == Rule->IonCannonWarhead;
#endif
	cptr = &Map[cell];

#if defined(YR_X64_DX11)
	// One visual impulse per unblocked blast, regardless of target count.
	// Leave Combat_Anim and the mod's SplashList entirely in charge of spray.
	if (strength > 0 && YR::Display::waterSettings.enabled.load(std::memory_order_relaxed) &&
		YR::Display::waterSettings.waves.load(std::memory_order_relaxed) > 0 &&
		coord.Z < cell_height + LEVEL_LEPTON_H * 2 && !cptr->IsUnderBridge && !cptr->IsBridgeDeck &&
		cptr->Land_Type() == LAND_WATER && !cptr->IsFogged && !cptr->Is_Shrouded() && TacticalMap) {
		const auto at = TacticalMap->Coord_To_Pixel_Absolute(Coord(coord.X, coord.Y, cell_height));
		YR::Display::waterImpacts.Add(at.X, at.Y, strength, unsigned(Frame));
	}
#endif

	if (Scen->Special.IsDestroyBridges &&
		warhead->IsWallDestroyer) {
		int ittype =
			cptr->ITType - IsometricTileTypeClass::BridgeSet + 1;

		CellClass *bcptr = 0;
		if (cptr->IsUnderBridge) {
			if (cptr->IsBridgeDeck) {
				bcptr = &Map[cptr->Fetch_CellID()];
			} else {
				bcptr = &Map[cptr->BridgeDeckCell->Fetch_CellID()];
			}
		}

		if (bcptr && bcptr->Is_Overlay_Bridge() ||
			ittype == IsometricTileTypeClass::BridgeMiddle1 + 0 ||
			ittype == IsometricTileTypeClass::BridgeMiddle1 + 1 ||
			ittype == IsometricTileTypeClass::BridgeMiddle1 + 2 ||
			ittype == IsometricTileTypeClass::BridgeMiddle1 + 3 ||
			ittype == IsometricTileTypeClass::BridgeMiddle2 + 0 ||
			ittype == IsometricTileTypeClass::BridgeMiddle2 + 1 ||
			ittype == IsometricTileTypeClass::BridgeMiddle2 + 2 ||
			ittype == IsometricTileTypeClass::BridgeMiddle2 + 3) {
			if (!cptr->IsUnderBridge ||
				(coord.Z <= BRIDGE_LEPTON_HEIGHT +
					LEVEL_LEPTON_H * (cptr->Height + 1) &&
				 coord.Z > BRIDGE_LEPTON_HEIGHT +
					LEVEL_LEPTON_H * (cptr->Height - 2))) {
				if (warhead->IsWallDestroyer &&
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					(ion ||
#else
					(warhead == Rule->IonCannonWarhead ||
#endif
					 Random_Pick(1, Rule->BridgeStrength) < strength)) {
					bool damaged = Map.Damage_Bridge(cell);
					int tries = 3;

					while (!damaged && ion && tries > 0) {
						damaged = Map.Damage_Bridge(cell);
						tries--;
					}

					if (damaged) {
						cptr->BecomeUntargetable();
					}

					Point2D point;
					TacticalMap->Coord_To_Pixel(coord, point);
					TacticalMap->Register_Dirty_Area(
						Rect(point.X - 128, point.Y - 128, 256, 256),
						false);
				}
			}
		}

		int ittype2 =
			cptr->ITType - IsometricTileTypeClass::TrainBridgeSet + 1;

		if (bcptr && bcptr->Is_Overlay_Rail_Bridge() ||
			ittype2 == IsometricTileTypeClass::BridgeMiddle1 + 0 ||
			ittype2 == IsometricTileTypeClass::BridgeMiddle1 + 1 ||
			ittype2 == IsometricTileTypeClass::BridgeMiddle1 + 2 ||
			ittype2 == IsometricTileTypeClass::BridgeMiddle1 + 3 ||
			ittype2 == IsometricTileTypeClass::BridgeMiddle2 + 0 ||
			ittype2 == IsometricTileTypeClass::BridgeMiddle2 + 1 ||
			ittype2 == IsometricTileTypeClass::BridgeMiddle2 + 2 ||
			ittype2 == IsometricTileTypeClass::BridgeMiddle2 + 3) {
			if (!cptr->IsUnderBridge ||
				(coord.Z <= BRIDGE_LEPTON_HEIGHT +
					LEVEL_LEPTON_H * (cptr->Height + 1) &&
				 coord.Z > BRIDGE_LEPTON_HEIGHT +
					LEVEL_LEPTON_H * (cptr->Height - 2))) {
				if (warhead->IsWallDestroyer &&
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					(ion ||
#else
					(warhead == Rule->IonCannonWarhead ||
#endif
					 Random_Pick(1, Rule->BridgeStrength) < strength)) {
					bool damaged = Map.Damage_Bridge(cell);
					int tries = 3;

					while (!damaged && ion && tries > 0) {
						damaged = Map.Damage_Bridge(cell);
						tries--;
					}

					if (damaged) {
						cptr->BecomeUntargetable();
					}

					Point2D point;
					TacticalMap->Coord_To_Pixel(coord, point);
					TacticalMap->Register_Dirty_Area(
						Rect(point.X - 96, point.Y - 96, 192, 192),
						false);
				}
			}
		}

		if (cptr->Overlay >= OVERLAY_LOWBRIDGE_01 && cptr->Overlay <= OVERLAY_LOWBRIDGE_26) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (ion ||
#else
			if (warhead == Rule->IonCannonWarhead ||
#endif
				Random_Pick(1, Rule->BridgeStrength) < strength) {
				if (Map.Damage_Low_Bridge(cell)) {
					cptr->BecomeUntargetable();
				}
			}
		}

		if (cptr->Overlay >= 0xCD && cptr->Overlay <= 0xE6) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (ion ||
#else
			if (warhead == Rule->IonCannonWarhead ||
#endif
				Random_Pick(1, Rule->BridgeStrength) < strength) {
				if (Map.FUN_0057CCF0(cell)) {
					cptr->BecomeUntargetable();
				}
			}
		}
	}

	if (cptr->Overlay != -1 &&
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		strength > Rule->OverlayExplodeThreshold &&
#endif
		OverlayTypes[cptr->Overlay]->IsExplosive) {
		cptr->Register_For_Redraw();
		cptr->Overlay = OVERLAY_NONE;
		cptr->Recalc_Attributes(-1);
		Map.Update_Cell_Zone(cptr->CellID);
		Map.Update_Cell_Subzones(cptr->CellID);
		cptr->BecomeUntargetable();

		Mark_Bright_Anim(new AnimClass(
			Rule->BarrelExplode, coord, 0, 1,
			ShapeFlags_Type(SHAPE_WIN_REL | SHAPE_CENTER),
			0, false), Rule->C4Warhead);

		Explosion_Damage(
			coord, Rule->AmmoCrateDamage, (TechnoClass *)0,
			Rule->C4Warhead, true, house);

		for (i = 0; i < Rule->BarrelDebris.Count(); i++) {
			if (Percent_Chance(15)) {
				new VoxelAnimClass(Rule->BarrelDebris[i], coord, 0);
				break;
			}
		}

		if (Percent_Chance(25)) {
			(new ParticleSystemClass(
				Rule->BarrelParticle, coord, 0, 0, COORD_NONE))
				->Spawn_Held_Particle(coord, coord);
		}
	}

	if (warhead->Particle != 0) {
		ParticleSystemClass *psys = new ParticleSystemClass(
			warhead->Particle, coord, 0, 0, COORD_NONE, house);
		psys->Spawn_Held_Particle(coord, coord);
	}

	return !hit;
}


// FUNCTION: GAMEMD 0x0048A4F0
AnimTypeClass const * Combat_Anim(int damage, WarheadTypeClass const * warhead, LandType land, Coord const & coord)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (damage < 0) damage = damage == INT_MIN ? INT_MAX : -damage;
#endif
	if (damage == 0 || warhead == NULL) {
		return(NULL);
	}

	if (land == LAND_WATER && warhead->IsConventional && !Map[coord].IsUnderBridge && coord.Z < Map.Get_Height_GL(coord) + LEVEL_LEPTON_H * 2) {
		if (Rule->SplashList.Count()) {
			int val = MIN(damage, 35 * Rule->SplashList.Count() - 1);
			return(Rule->SplashList[val / 35]);
		}
		return(NULL);
	}

	if (warhead == Rule->LightningWarhead) {
		return(Rule->WeatherConBoltExplosion);
	}

	if (warhead->ExplosionSet.Count()) {
		if (warhead->IsEMEffect) {
			return(warhead->ExplosionSet[Random_Pick(0, warhead->ExplosionSet.Count() - 1)]);
		}
		int val = MIN(damage, 25 * warhead->ExplosionSet.Count() - 1);
		return(warhead->ExplosionSet[val / 25]);
	}

	return(NULL);
}

namespace FPSCounter { extern unsigned CurrentFrameRate; }
namespace Detail { unsigned GetMinFrameRate(void); }

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
AnimClass * Mark_Bright_Anim(AnimClass * anim, WarheadTypeClass const * warhead, bool weapon_bright)
{
	if (anim) {
		anim->BloomFromCombat = true;
		anim->BloomFromBright = weapon_bright || (warhead && warhead->IsBright);
	}
	return anim;
}
#endif

// FUNCTION: GAMEMD 0x0048A620
void Combat_Lighting(Coord coord, int damage, WarheadTypeClass const * warhead, bool forced, unsigned int disable_flags)
{
	if ((Options.DetailLevel && FPSCounter::CurrentFrameRate >= Detail::GetMinFrameRate()) || (disable_flags & 0xF)) {
		if (forced || warhead != NULL && warhead->IsBright) {
			int size;
			float scale = warhead->CombatLightSize;
			if (scale > 0.0f) {
				if (scale > 1.0f) scale = 1.0f;
				size = (int)(scale * 63.0f);
			} else {
				size = (damage << 6) >> 8;
				if (size >= 63) {
					size = 63;
				} else if (size <= 21) {
					size = 21;
				}
			}
			SpotLightClass * light = new SpotLightClass(coord, size);
			light->Disable(disable_flags);
		}
	}
}

// FUNCTION: GAMEMD 0x0048A700
void Wide_Area_Damage(Coord const & coord, LEPTON radius, int rawdamage, TechnoClass * source, WarheadTypeClass const * warhead)
{
	if (warhead == NULL) return;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const YR::Common::Combat::Engine::Identity attacker(source);
#endif
	int cell_radius = (radius + CELL_LEPTON_W-1) / CELL_LEPTON_W;
	Cell cell = coord.As_Cell();

	for (int x = -cell_radius; x <= cell_radius; x++) {
		for (int y = -cell_radius; y <= cell_radius; y++) {
			int xpos = cell.X + x;
			int ypos = cell.Y + y;
			if ((unsigned)xpos > MAP_CELL_W) {
				continue;
			}
			if ((unsigned)ypos > MAP_CELL_H) {
				continue;
			}
			Cell tcell = Cell(xpos, ypos);
			if (!Map.In_Radar(tcell)) continue;

			int dist_from_center = Distance(Coord(x+cell_radius, y+cell_radius), Coord(cell_radius, cell_radius));
			double damagemod = 1;
			if (dist_from_center > 0) {
				damagemod = 1.0 / ((double)cell_radius / dist_from_center);
			}
			Coord tcoord(tcell, coord.Z);
			Explosion_Damage(tcoord, rawdamage * damagemod, source, warhead);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (source && !attacker.Matches(source)) source = nullptr;
#endif
		}
	}
}

// FUNCTION: GAMEMD 0x0048A8D0
bool Calculate_Projectile_Pitch(bool high_arc, int speed, int distance, int height, double gravity, DirType & pitch)
{
	double angle;
	if (Calculate_Projectile_Angle(high_arc, speed, distance, height, gravity, angle)) {
		if (high_arc) {
			pitch = DirType(angle);
			return(true);
		}

		double test;
		Calculate_Projectile_Angle(false, speed, distance + 1, height, gravity, test);
		if (test < angle) {
			pitch = DirType(-angle);
		} else {
			pitch = DirType(angle);
		}
		return(true);
	}
	return(false);
}

// FUNCTION: GAMEMD 0x0048A9D0
bool Calculate_Projectile_Angle(bool high_arc, int speed, int distance, int height, double gravity, double & angle)
{
	if (height > 0) {
		angle = 0.7853822499999998;
		return(true);
	}

	if ((double)distance == 0.0) {
		distance = 0;
	}

	double dx = (double)distance;
	double velocity = (double)speed;
	double dy = (double)height;
	double v = velocity;

	double vsq = v * v;
	double base = vsq - ((double)height * gravity);
	double g2 = gravity * gravity;
	double dx2 = (dx * dx);

	double value = (v * v * vsq)
				 - (2 * vsq * dy * gravity)
				 - (g2 * dx2);

	double denominator = (((dy * dy) / dx2) + 1.0) * 2;

	if (value < 0.0 || denominator == 0.0) {
		return(false);
	}

	double numerator = !high_arc ? base + fastmath::sqrt(value)
								  : base - fastmath::sqrt(value);

	value = numerator / denominator;

	if (value >= 0.0) {
		angle = fastmath::acos(fastmath::sqrt(value) / v);
		return(true);
	}
	return(false);
}

// FUNCTION: GAMEMD 0x0048AB20
bool Calculate_Projectile_Dir(int speed, int distance, int height, double gravity, DirType & dir)
{
	double angle;
	if (Calculate_Projectile_Angle(false, speed, distance, height, gravity, angle)) {
		if (angle < 0.0) {
			angle += M_PI * 2;
		}
		dir = DirType(angle);
		return(true);
	}
	return(false);
}

// FUNCTION: GAMEMD 0x0048AB90
MPHType Calculate_Projectile_Speed(int range, double gravity)
{
	return((MPHType)(int)fastmath::sqrt((double)range * gravity * 1.2));
}

// FUNCTION: GAMEMD 0x0048ABC0
bool Is_Projectile_Trajectory_Valid(int speed, int distance, int height, double gravity)
{
	double v = (double)speed;
	double dx = (double)distance;
	if (dx == 0.0) dx = 0.001;
	double dy = (double)height;

	double y2 = dy * dy;
	double vsq = v * v;
	double g2 = gravity * gravity;
	double x2 = dx * dx;

	double discriminant = (v * v * vsq)
						- (2 * vsq * dy * gravity)
						- (g2 * x2);

	if (discriminant < 0.0) {
		return(false);
	}

	double denominator = 2 * ((y2 / x2) + 1.0);
	if (denominator == 0.0) {
		return(false);
	}

	double base = vsq - (dy * gravity);

	if (((base + fastmath::sqrt(discriminant)) / denominator) >= 0.0 ||
		((base - fastmath::sqrt(discriminant)) / denominator) >= 0.0) {
		return(true);
	}
	return(false);
}

// FUNCTION: GAMEMD 0x0048ACE0
int Get_Explosion_Z(Coord coord)
{
	return(-15);
}

// FUNCTION: GAMEMD 0x0048ACF0
double Get_Floater_Gravity(void)
{
	return(Rule->Gravity * 0.5);
}

// TEMPLATE: GAMEMD 0x0048AD10
// ?Clear@?$DynamicVectorClass@PAUDamageGroup@@@@UAEXXZ
// TEMPLATE: GAMEMD 0x0048AD40
// ?ID@?$DynamicVectorClass@PAUDamageGroup@@@@UAEHPBQAUDamageGroup@@@Z

// TEMPLATE: GAMEMD 0x0048AD60
// ?GetItem@?$VectorClass@PAUDamageGroup@@@@UBEPAUDamageGroup@@H@Z

// TEMPLATE: GAMEMD 0x0048AD70
// ??8?$VectorClass@PAUDamageGroup@@@@UBE_NABV0@@Z
// TEMPLATE: GAMEMD 0x0048ADB0
// ?Resize@?$VectorClass@PAUDamageGroup@@@@UAE_NHPBQAUDamageGroup@@@Z
// TEMPLATE: GAMEMD 0x0048AE60
// ?Clear@?$VectorClass@PAUDamageGroup@@@@UAEXXZ
// TEMPLATE: GAMEMD 0x0048AE90
// ?ID@?$VectorClass@PAUDamageGroup@@@@UAEHABQAUDamageGroup@@@Z
// TEMPLATE: GAMEMD 0x0048AED0
// ?ID@?$VectorClass@PAUDamageGroup@@@@UAEHPBQAUDamageGroup@@@Z
// TEMPLATE: GAMEMD 0x0048AEF0
// ?Resize@?$DynamicVectorClass@PAUDamageGroup@@@@UAE_NHPBQAUDamageGroup@@@Z
// TEMPLATE: GAMEMD 0x0048AFA0
// ?ID@?$DynamicVectorClass@PAUDamageGroup@@@@UAEHABQAUDamageGroup@@@Z
// SYNTHETIC: GAMEMD 0x0048AFD0
// ??_G?$VectorClass@PAUDamageGroup@@@@UAEPAXI@Z
// SYNTHETIC: GAMEMD 0x0048B020
// ??_G?$DynamicVectorClass@PAUDamageGroup@@@@UAEPAXI@Z
// TEMPLATE: GAMEMD 0x0048B070
// ??0?$VectorClass@PAUDamageGroup@@@@QAE@HPBQAUDamageGroup@@@Z
