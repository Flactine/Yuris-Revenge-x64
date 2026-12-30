// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#define INCLUDE_COM
#include "always.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/extensions/yrpp_b_native.h"
#endif
#include "ftimer.h"
#include "globals.h"
#include "geometry.h"
#include "partsys.h"
#include "_map.h"
#include "_rtti.h"
#include "ccrand.h"
#include "cell.h"
#include "foot.h"
#include "goptions.h"
#include "inline.h"
#include "laser.h"
#include "matrix3d.h"
#include "ovrlight.h"
#include "particle.h"
#include "psystype.h"
#include "ptype.h"
#include "scenario.h"
#include "sun.h"
#include "swizzle.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "persiststream.h"
#include "game/particle_cost.h"
#include "game/ecs/particle_turn.h"
#include "game/ecs/particle_draw.h"
#include "game/render_effect.h"
#ifdef YR_ECS_RAILGUN_TRACE
#include "game/ecs/railgun_probe.h"
#endif
#ifdef YR_ECS_RAILGUN_BATCH
#include "game/ecs/railgun_batch.h"
#endif
#endif
#include "techno.h"
#include "tracker.h"
#include "vector.h"
#include "wave.h"

// SYNTHETIC: GAMEMD 0x0062DA40 SYMBOL
// _$E2
// SYNTHETIC: GAMEMD 0x0062DA70 SYMBOL
// _$E5
// SYNTHETIC: GAMEMD 0x0062DA90 SYMBOL
// _$E8
// SYNTHETIC: GAMEMD 0x0062DAB0 SYMBOL
// _$E11
// SYNTHETIC: GAMEMD 0x0062DAD0 SYMBOL
// _$E14
// SYNTHETIC: GAMEMD 0x0062DAF0 SYMBOL
// _$E17
// SYNTHETIC: GAMEMD 0x0062DB10 SYMBOL
// _$E20
// SYNTHETIC: GAMEMD 0x0062DB50 SYMBOL
// _$E23
// SYNTHETIC: GAMEMD 0x0062DB80 SYMBOL
// _$E26
// SYNTHETIC: GAMEMD 0x0062DBB0 SYMBOL
// _$E29
// SYNTHETIC: GAMEMD 0x0062DBE0 SYMBOL
// _$E32
// SYNTHETIC: GAMEMD 0x0062DBF0 SYMBOL
// _$E35
// SYNTHETIC: GAMEMD 0x0062DC10 SYMBOL
// _$E38
// SYNTHETIC: GAMEMD 0x0062DC30 SYMBOL
// _$E41

static inline void _Add_System(ParticleSystemClass * system)
{
	ParticleSystems.Add(system);
}

// FUNCTION: GAMEMD 0x0062DC50
ParticleSystemClass::ParticleSystemClass(ParticleSystemTypeClass const * type, Coord const & coord, AbstractClass * target, AbstractClass * source, Coord const & spawn_coord, HouseClass * house
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	, bool explicitEndpoint
#endif
) :
	BASECLASS(),
	Class((ParticleSystemTypeClass *)type),
	CoordOffset(0, 0, 0),
	SystemParticles(),
	SpawnCoord(COORD_NONE),
	YR_RAW_LINK(Source)(NULL),
	YR_RAW_LINK(Target)(NULL),
	SpawnFrames(Class->SpawnFrames),
	Lifetime(Class->Lifetime),
	SparkSpawnFrames(Class->SparkSpawnFrames),
	SparkRadius(29),
	IsMarkedForDeletion(false),
	IsRandomSparkDirection(false),
	OwnerHouse(NULL)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	FrameCost::Local::ParticleTimer timing{FrameCost::Local::ParticleOp::NewSystem};
#endif
	Create_ID();
	_Add_System(this);

	SystemParticles.Clear();
	OwnerHouse = house;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (explicitEndpoint) {
		// Secondary shots retain their own destination. The actor may
		// already be targeting something else, or no longer exist.
		SpawnCoord = spawn_coord;
		Source = source;
		Target = target;
	} else {
#endif
	if (target != NULL) {
		SpawnCoord = target->Center_Coord();
		if (Map[target->Center_Coord()].IsUnderBridge && target->RTTI == RTTI_CELL) {
			SpawnCoord.Z += BRIDGE_LEPTON_HEIGHT;
		}
	} else {
		SpawnCoord = spawn_coord;
	}


	if (source != NULL) {
		Source = source;
		TechnoClass * techno = Dynamic_Cast<TechnoClass *>(source);
		if (techno != NULL) {
			Target = techno->TarCom;
		}
	} else {
		Source = NULL;
		Target = target;
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	}
#endif

	Unlimbo(coord);

	if (Source != NULL) {
		CoordOffset = Coord(Position) - Source->Center_Coord();
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Class && GameExtensions::Battle::Enabled(YR_B_SPAWN))
		GameExtensions::Battle::Life(YR_B_SPAWN,YR_B_SYSTEM,ID,Class->Fetch_ID(),
			{PositionCoord.X,PositionCoord.Y,PositionCoord.Z},Source,OwnerHouse);
#endif

#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
	ObjectPtrTracker.Add(this);
#endif
}

// FUNCTION: GAMEMD 0x0062DF20
ParticleSystemClass::ParticleSystemClass(void) :
	BASECLASS(),
	Class(NULL),
	SystemParticles(),
	SpawnCoord(COORD_NONE),
	YR_RAW_LINK(Source)(NULL),
	YR_RAW_LINK(Target)(NULL),
	SpawnFrames(0),
	Lifetime(0),
	SparkSpawnFrames(0),
	SparkRadius(0),
	IsMarkedForDeletion(false),
	IsRandomSparkDirection(false)
#if defined(YR_X64_DX11)
	, OwnerHouse(nullptr)
#endif
{
	SystemParticles.Clear();
	ParticleSystems.Add(this);
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
	ObjectPtrTracker.Add(this);
#endif
}

// FUNCTION: GAMEMD 0x0062E070
ParticleSystemClass::~ParticleSystemClass(void)
{
#if defined(YR_X64_DX11)
	YR::Display::RenderEffectScope::Retire(this);
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	YR::ECS::ParticleTurn::Emission::Retire(this);
	if (Class && GameExtensions::Battle::Enabled(YR_B_DESTROY))
		GameExtensions::Battle::Life(YR_B_DESTROY,YR_B_SYSTEM,ID,Class->Fetch_ID(),
			{PositionCoord.X,PositionCoord.Y,PositionCoord.Z});
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	FrameCost::Local::ParticleTimer timing{FrameCost::Local::ParticleOp::FreeSystem};
#endif
	Detach_This_From_All(this);
	Limbo();

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Each particle invalidates itself. Withdraw the entire list before the
	// first callback so it cannot shift the next entry or rebuild the list.
	const int count = SystemParticles.Count();
	if (count) {
		auto** slots = &SystemParticles[0];
		SystemParticles.Reset_Active();
		for (int i = 0; i < count; ++i) {
			if (!slots[i]) continue; // Discarded load, no resolved child.
			slots[i]->System = nullptr;
			delete slots[i];
		}
	}
#else
	while (SystemParticles.Count()) {
		delete SystemParticles[0];
		ObjectsToDelete.Delete(SystemParticles[0]);
		SystemParticles.Delete(SystemParticles[0]);
	}
#endif

	Class = NULL;

	ParticleSystems.Delete(this);
	AbstractTypePtrTracker.Delete(this);
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
	ObjectPtrTracker.Delete(this);
#endif
}

// FUNCTION: GAMEMD 0x0062E280
void ParticleSystemClass::Draw_It(Point2D const & point, Rect const & cliprect) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!Class) return;
	if (GameExtensions::Battle::Enabled(YR_B_VISIBLE) &&
		(!GameExtensions::Battle::Scene(YR_B_VISIBLE,YR_B_SYSTEM,ID,Class->Fetch_ID(),
			{point.X,point.Y,0},{},1,0,1) || !YR::Display::EffectCurrent(this))) return;
	FrameCost::Local::ParticleTimer timing{FrameCost::Local::ParticleOp::DrawSystem};
	if (timing.start) timing.name = Class->Name();
#endif
	if (Class->OneFrameLight) {
		if (Class->LightSize > 0 && SystemParticles.Count() > 0) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			const YR::ECS::ParticleLight sample{PositionCoord.X, PositionCoord.Y, PositionCoord.Z,
				YR::ECS::ParticleLight::Size(SystemParticles.Count(), Class->ParticleCap, Class->LightSize), SparkRadius};
			SpotLightClass light(Coord(sample.x, sample.y, sample.z), sample.size, 0);
			light.Set_Radius(sample.radius);
			light.Draw_It();
#else
			float cap = (float)SystemParticles.Count() / (float)Class->ParticleCap;
			float fullness = MAX(0.4, MIN(1, cap));
			int spotsize = (int)(fullness * Class->LightSize);
			SpotLightClass * spotlight = new SpotLightClass(PositionCoord, spotsize);
			spotlight->Set_Radius(SparkRadius);
			spotlight->Draw_It();
			delete spotlight;
#endif
		}
	}
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
// Resolve only the named slot. A missing definition must neither make a
// half-owned particle nor prevent the source from completing its turn.
static ParticleTypeClass* Particle_Definition(int slot)
{
	return slot >= 0 && slot < ParticleTypes.Count() ? ParticleTypes[slot] : nullptr;
}

static ParticleClass* Add_System_Particle(ParticleSystemClass& system,
	DynamicVectorClass<ParticleClass*>& group, ParticleTypeClass* type, Coord const& from, Coord const& to)
{
	if (!type) return nullptr;
	auto* particle = new ParticleClass(type, from, to, &system);
	if (!particle || group.Add(particle)) return particle;
	particle->System = nullptr;
	delete particle;
	return nullptr;
}
#endif

// FUNCTION: GAMEMD 0x0062E380
ParticleClass * ParticleSystemClass::Spawn_Held_Particle(Coord const & coord1, Coord const & coord2)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	return Add_System_Particle(*this, SystemParticles, Class ? Particle_Definition(Class->HoldsWhat) : nullptr, coord1, coord2);
#else
	if (Class->HoldsWhat == PARTICLE_NONE) {
		return(NULL);
	}

	ParticleClass * particle = new ParticleClass(ParticleTypes[Class->HoldsWhat], coord1, coord2, this);
	if (particle != NULL) {
		SystemParticles.Add(particle);
		return(particle);
	}
	return(NULL);
#endif
}

// FUNCTION: GAMEMD 0x0062E430
ParticleClass * ParticleSystemClass::Spawn_Particle(ParticleTypeClass * type, Coord const & coord)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	return Add_System_Particle(*this, SystemParticles, type, coord, COORD_NONE);
#else
	ParticleClass * particle = new ParticleClass(type, coord, COORD_NONE, this);
	if (particle != NULL) {
		SystemParticles.Add(particle);
		return(particle);
	}
	return(NULL);
#endif
}

// FUNCTION: GAMEMD 0x0062E4C0
ParticleClass * ParticleSystemClass::Spawn_Held_Particle_Random(Coord const & coord1, Coord const & coord2, int v)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (v <= 0) return nullptr;
	auto* particle = Spawn_Held_Particle(coord1, coord2);
	if (!particle) return nullptr;
#else
	if (Class->HoldsWhat == PARTICLE_NONE) {
		return(NULL);
	}

	ParticleClass * particle = new ParticleClass(ParticleTypes[Class->HoldsWhat], coord1, coord2, this);
	if (particle == NULL || v <= 0) {
		return(NULL);
	}

	SystemParticles.Add(particle);
#endif

	int active_count = SystemParticles.Count();
	ParticleClass **vector = &SystemParticles[0];

	int random_range = v;
	if (active_count < random_range) {
		random_range = active_count;
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	int random_offset = abs(Scen->RandomNumber() % random_range);
#else
	int random_offset = abs(Scen->RandomNumber()) % random_range;
#endif

	int source_index = active_count - 2;
	int stop_index = active_count - random_offset - 2;
	int insert_position = active_count - random_offset;

	if (source_index > stop_index) {
		ParticleClass **source = &vector[source_index];
		int move_count = source_index - stop_index;
		do {
			source[1] = *source;
			source--;
		} while (--move_count != 0);
	}
	vector[insert_position - 1] = particle;
	return(particle);
}

// FUNCTION: GAMEMD 0x0062E5D0
bool ParticleSystemClass::Delete_Particle(int index)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (index < 0 || index >= SystemParticles.Count()) return false;
	auto* particle = SystemParticles[index];
	SystemParticles.Delete_Index(index);
	if (!particle) return false;
	YR::ECS::ParticleTurn::Delivery::Retire(particle);
	particle->System = nullptr;
	particle->Delete_Me();
	return true;
#else
	if (index < SystemParticles.Count()) {
		SystemParticles[index]->Delete_Me();
		SystemParticles.Delete(SystemParticles[index]);
		return(true);
	}
	return(false);
#endif
}

// FUNCTION: GAMEMD 0x0062E650
void ParticleSystemClass::Clear_System(void)
{
	for (int i = SystemParticles.Count() - 1; i >= 0; i--) {
		Delete_Particle(i);
	}
}

// FUNCTION: GAMEMD 0x0062E6D0
void ParticleSystemClass::Gas_AI(void)
{
	int i;

	for (i = SystemParticles.Count()-1; i >= 0; i--) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		auto* particle = SystemParticles[i];
		if (!particle->Behavior_AI() || i >= SystemParticles.Count() || SystemParticles[i] != particle) return;
#else
		SystemParticles[i]->Behavior_AI();
#endif
	}

	for (i = SystemParticles.Count()-1; i >= 0; i--) {
		ParticleClass *spart = SystemParticles[i];
		if (spart->IsToDie) {
			ParticleType nt = spart->Class->NextParticle;
			if (nt != PARTICLE_NONE) {
				Coord const & coord = spart->PositionCoord;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (auto* npart = Spawn_Particle(Particle_Definition(nt), coord + spart->Class->NextParticleOffset)) {
#else
				ParticleTypeClass *next = ParticleTypes[nt];
				Coord ncoord = coord + spart->Class->NextParticleOffset;
				ParticleClass *npart = new ParticleClass(next, ncoord, COORD_NONE, this);
				if (npart != NULL) {
					SystemParticles.Add(npart);
#endif
					npart->Speed = spart->Speed;
					npart->GasDrift = spart->GasDrift;
				}
			}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			Delete_Particle(i);
#else
			spart->Delete_Me();
#endif
		} else {
			spart->Motion_AI();
		}
	}
}

// FUNCTION: GAMEMD 0x0062E840
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
// Select the common behavior once per system. NextParticle replacements
// of another type still use the full dispatcher in their original order.
template<int Behavior, void (ParticleClass::*Step)()>
static bool Update_Held_Particles(ParticleSystemClass &system, DynamicVectorClass<ParticleClass *> &particles)
{
	const auto* held = Particle_Definition(system.Class->HoldsWhat);
	const bool direct = held && held->BehavesLike == Behavior && !held->AlphaImageData && !held->UseLineTrail;
#ifdef YR_ECS_RAILGUN_BATCH
	if constexpr (Behavior == BEHAVIOR_RAILGUN) {
		if (direct && particles.Count() >= 4) {
			// Probe only: 0 packs the same four lanes in C++, 1 uses SSE2.
			YR::ECS::Railgun::Update<YR_ECS_RAILGUN_BATCH != 0>(particles, held);
			return true;
		}
	}
#endif
	for (int i = 0; i < particles.Count(); ++i) {
		auto *particle = particles[i];
		if (direct && particle->Class == held) {
			(particle->*Step)();
			if (YR::ECS::ParticleTurn::Tick(particle->RemainingEC)) particle->IsToDie = true;
		} else if (!particle->Behavior_AI() || i >= particles.Count() || particles[i] != particle) {
			return false;
		}
	}
	return true;
}
#endif

void ParticleSystemClass::Spark_AI(void)
{
	if (SparkSpawnFrames > 0) {

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		auto* held = Particle_Definition(Class->HoldsWhat);
		if (held && (SparkSpawnFrames == 1 || Random_Double(0.0, 1.0) <= Class->SpawnSparkPercentage)) {
#else
		if (SparkSpawnFrames == 1 || Random_Double(0.0, 1.0) <= Class->SpawnSparkPercentage) {
#endif

			int random = Scen->RandomNumber();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			const int half = Class->ParticleCap / 2;
			int count = half > 0 ? half + abs(YR::ECS::ParticleTurn::Modulo(random, half)) : 0;
#else
			int count = Class->ParticleCap / 2 + abs(random) % (Class->ParticleCap / 2);

			ParticleTypeClass * held = ParticleTypes[Class->HoldsWhat];
#endif

			Random2Class & rng = Scen->RandomNumber;
			int rand_a = rng();
			int rand_b = Scen->RandomNumber();

			Vector3 spark;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			float zvel = (float)(YR::ECS::ParticleTurn::Modulo(rng(), held->ZVelocityRange));
			spark.X = (float)(YR::ECS::ParticleTurn::Modulo(rand_b, held->XVelocity));
			spark.Y = (float)(YR::ECS::ParticleTurn::Modulo(rand_a, held->YVelocity));
#else
			float zvel = (float)(rng() % held->ZVelocityRange);
			spark.X = (float)(rand_b % held->XVelocity);
			spark.Y = (float)(rand_a % held->YVelocity);
#endif
			spark.Z = zvel;

			while (count > 0) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				auto* particle = Add_System_Particle(*this, SystemParticles, held, PositionCoord, PositionCoord);
				if (!particle) break;
#else
				ParticleClass * particle = Spawn_Held_Particle(PositionCoord, PositionCoord);
#endif

				ParticleTypeClass const * ptype = particle->Class;
				Vector3 & dir = particle->MovementDirection;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				particle->MovementDirection.X = (float)(YR::ECS::ParticleTurn::Modulo(Scen->RandomNumber, ptype->XVelocity));
				particle->MovementDirection.Y = (float)(YR::ECS::ParticleTurn::Modulo(Scen->RandomNumber, ptype->YVelocity));
				particle->MovementDirection.Z = (float)(ptype->MinZVelocity + abs(YR::ECS::ParticleTurn::Modulo(Scen->RandomNumber, ptype->ZVelocityRange)));
#else
				particle->MovementDirection.X = (float)(Scen->RandomNumber % ptype->XVelocity);
				particle->MovementDirection.Y = (float)(Scen->RandomNumber % ptype->YVelocity);
				particle->MovementDirection.Z = (float)(ptype->MinZVelocity + abs(Scen->RandomNumber) % ptype->ZVelocityRange);
#endif

				float speed = dir.Length();
				if (IsRandomSparkDirection) {
					dir = Vector3(spark.X + dir.X, spark.Y + dir.Y, spark.Z + dir.Z);
				} else {
					TPoint3D<float> const & spawndir = Class->SpawnDirection;
					dir = Vector3(spawndir.X + dir.X, spawndir.Y + dir.Y, spawndir.Z + dir.Z);
				}
				dir = Normalize(dir);
				dir = speed * dir;

				count--;
			}

			if (Options.DetailLevel == 2) {
				if (SparkSpawnFrames == Class->SparkSpawnFrames && Class->LightSize > 0 && !Class->OneFrameLight) {
					new SpotLightClass(PositionCoord, Class->LightSize);
				}
			}
		}

		SparkSpawnFrames--;
		if (SparkSpawnFrames <= 0) {
			IsMarkedForDeletion = true;
		}

		double chance = Random_Double(0.0, 1.0);
		if (chance < 0.3) {
			int radius;
			if (SparkRadius - 3 <= 17) {
				radius = 17;
			} else {
				radius = SparkRadius - 3;
			}
			SparkRadius = radius;
		} else if (chance < 0.6) {
			int radius = SparkRadius + 3;
			if (radius >= 41) {
				radius = 41;
			}
			SparkRadius = radius;
		}
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!Update_Held_Particles<BEHAVIOR_SPARK, &ParticleClass::Spark_Behavior_AI>(*this, SystemParticles)) return;
#else
	for (int i = 0; i < SystemParticles.Count(); i++) {
		SystemParticles[i]->Behavior_AI();
	}
#endif

	for (int j = SystemParticles.Count() - 1; j >= 0; j--) {
		ParticleClass * particle = SystemParticles[j];
		if (particle->IsToDie) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			Delete_Particle(j);
#else
			particle->Delete_Me();
#endif
		}
	}
}

#include "cast.h"

// FUNCTION: GAMEMD 0x0062ED40
void ParticleSystemClass::Smoke_AI(void)
{
	int i;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Source && Source->Is_Object() && Source->What_Am_I() != RTTI_BUILDING) {
#else
	if (Source->Is_Object() && Source->What_Am_I() != RTTI_BUILDING) {
#endif
		Set_Coord(Source->Center_Coord() + CoordOffset);
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!Update_Held_Particles<BEHAVIOR_SMOKE, &ParticleClass::Smoke_Behavior_AI>(*this, SystemParticles)) return;
#else
	for (i = 0; i < SystemParticles.Count(); i++) {
		SystemParticles[i]->Behavior_AI();
	}
#endif

	for (i = SystemParticles.Count() - 1; i >= 0; i--) {
		ParticleClass *spart = SystemParticles[i];
		if (spart->IsToDie) {
			if (spart->Class->NextParticle != PARTICLE_NONE) {
				Coord coord = spart->Get_Coord();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				int xrand = YR::ECS::ParticleTurn::Modulo(Scen->RandomNumber, spart->Class->Radius >> 3);
#else
				int xrand = Scen->RandomNumber % (spart->Class->Radius >> 3);
#endif
				if (xrand <= 0) {
					xrand = xrand - (spart->Class->Radius >> 3);
				} else {
					xrand = (spart->Class->Radius >> 3) + xrand;
				}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				int yrand = YR::ECS::ParticleTurn::Modulo(Scen->RandomNumber, spart->Class->Radius >> 3);
#else
				int yrand = Scen->RandomNumber % (spart->Class->Radius >> 3);
#endif
				if (yrand <= 0) {
					yrand = yrand - (spart->Class->Radius >> 3);
				} else {
					yrand = (spart->Class->Radius >> 3) + yrand;
				}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				auto* next = Particle_Definition(spart->Class->NextParticle);
#else
				ParticleTypeClass *next = ParticleTypes[spart->Class->NextParticle];
#endif
				Point2D offset(xrand, yrand);
				ParticleClass *npart = Spawn_Particle(next, coord + offset);
				if (npart != NULL) {
					npart->Speed = spart->Speed;
					npart->Translucency = spart->Translucency + (Scen->RandomNumber % 6 != 0 ? 25 : 0);
				}
				ParticleClass *ppart = Spawn_Particle(next, coord - offset);
				if (ppart != NULL) {
					ppart->Speed = spart->Speed;
					ppart->Translucency = spart->Translucency + (Scen->RandomNumber % 6 != 0 ? 25 : 0);
				}
			}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			Delete_Particle(i);
#else
			spart->Delete_Me();
#endif
		} else {
			spart->Motion_AI();
		}
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!IsMarkedForDeletion && IsActive && YR::ECS::ParticleTurn::Due(Frame, SpawnFrames)) {
#else
	if (!IsMarkedForDeletion && IsActive && (Frame % (int)SpawnFrames) == 0) {
#endif
		FootClass *foot = As_Foot(Source);
		if (foot == NULL || foot->CurrentTube < 0) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			Coord scoord = Get_Coord() + Coord(YR::ECS::ParticleTurn::SpawnOffset(Scen->RandomNumber, Class->SpawnRadius), YR::ECS::ParticleTurn::SpawnOffset(Scen->RandomNumber, Class->SpawnRadius), 10);
#else
			Coord scoord = Get_Coord() + Coord(Scen->RandomNumber % (Class->SpawnRadius + 1), Scen->RandomNumber % (Class->SpawnRadius + 1), 10);
#endif
			if (Class->HoldsWhat != PARTICLE_NONE) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (auto* npart = Spawn_Held_Particle(scoord, SpawnCoord)) {
#else
				ParticleClass *npart = new ParticleClass(ParticleTypes[Class->HoldsWhat], scoord, SpawnCoord, this);
				if (npart != NULL) {
					SystemParticles.Add(npart);
#endif
					if (SpawnFrames > Class->SpawnTranslucencyCutoff) {
						npart->Translucency += 25;
					}
					npart->Speed = npart->Speed - (SpawnFrames - Class->SpawnFrames) * 0.35f;
					if (npart->Speed < 2.0) {
						npart->Speed = 2.0f;
					}
				}
			}
		}
	}

	SpawnFrames = Class->Slowdown + SpawnFrames;
	if (SpawnFrames > Class->SpawnCutoff) {
		IsMarkedForDeletion = true;
	}
}

extern short SineTable[];

static int _FireStepX[FACING_COUNT] = { 1,  1,  0, -1, -1, -1,  0,  1 };
static int _FireStepY[FACING_COUNT] = { 0,  1,  1,  1,  0, -1, -1, -1 };

// FUNCTION: GAMEMD 0x0062F230
void ParticleSystemClass::Railgun_AI(void)
{
	int i;
	if (!IsMarkedForDeletion && SystemParticles.Count() == 0) {
		Point3D delta = SpawnCoord - Get_Coord();
		int dx = delta.X;
		int dy = delta.Y;
		int dz = delta.Z;
		int total_dist = (int)fastmath::sqrt(
			(double)dx * (double)dx +
			(double)dy * (double)dy +
			(double)dz * (double)dz);

		double dy_double = dy;
		double dx_double = dx;
		double horiz = dy_double * dy_double;
		int horiz_dist = (int)fastmath::sqrt(horiz + dx_double * dx_double);

		int clamped_z = dz;
		int clamped_x = dx;
		if (clamped_z >= total_dist) clamped_z = total_dist;
		if (clamped_z <= -total_dist) clamped_z = -total_dist;
		if (clamped_x >= horiz_dist) clamped_x = horiz_dist;
		if (clamped_x <= -horiz_dist) clamped_x = -horiz_dist;

		int num_particles = (int)((double)total_dist * Class->ParticlesPerCoord);
		float dist_f = (float)total_dist;
		float elevation = fastmath::asin((double)clamped_z / dist_f);
		float azimuth = fastmath::acos((double)clamped_x / horiz_dist);
		if (dy < 0) azimuth = -azimuth;

		Matrix3D mat;
		mat.Make_Identity();
		mat.Rotate_Z(azimuth);
		mat.Rotate_X(elevation);

		float velocity_accum = 0.0f;
		i = 0;
		if (num_particles > 0) {
			float num_particles_f = (float)num_particles;
			do {
				float frac = (float)i / num_particles_f;
				double angle = dist_f;
				angle *= frac;
				angle *= Class->SpiralDeltaPerCoord;
				double sine = fastmath::sin(angle);
				double cosine = fastmath::cos(angle);

				Vector3 spiral(0.0f, cosine, sine);
				spiral = mat * spiral;
				Vector3 scaled = (float)Class->SpiralRadius * spiral;

				Vector3 tmp(
					((Random_Pick(0, 0x7ffffffe) * 4.656612877414201e-10) - 0.5)
						* Class->PositionPerturbationCoefficient,
					((Random_Pick(0, 0x7ffffffe) * 4.656612877414201e-10) - 0.5)
						* Class->PositionPerturbationCoefficient,
					((Random_Pick(0, 0x7ffffffe) * 4.656612877414201e-10) - 0.5)
						* Class->PositionPerturbationCoefficient);
				scaled += tmp;

				Coord particle_pos;
				particle_pos = Point3D((int)scaled.X, (int)scaled.Y, (int)scaled.Z)
					+ Lerp(Get_Coord(), SpawnCoord, frac);
				ParticleClass *particle =
					Spawn_Held_Particle(particle_pos, particle_pos);

				particle->MovementDirection = spiral;
				Vector3 move(
					((Random_Pick(0, 0x7ffffffe) * 4.656612877414201e-10) - 0.5)
						* Class->MovementPerturbationCoefficient,
					((Random_Pick(0, 0x7ffffffe) * 4.656612877414201e-10) - 0.5)
						* Class->MovementPerturbationCoefficient,
					((Random_Pick(0, 0x7ffffffe) * 4.656612877414201e-10) - 0.5)
						* Class->MovementPerturbationCoefficient);
				particle->MovementDirection += move;
				particle->MovementDirection =
					Normalize(particle->MovementDirection);

				float vp =
					((Random_Pick(0, 0x7ffffffe) * 4.656612877414201e-10)
						+ velocity_accum - 0.5)
					* (Class->VelocityPerturbationCoefficient * 0.5);

				velocity_accum = (float)MAX(MIN(vp, Class->VelocityPerturbationCoefficient),
					-Class->MovementPerturbationCoefficient);

				particle->Speed = velocity_accum + particle->Class->Velocity;
				i++;
			} while (i < num_particles);
		}

		if (Class->IsLaser) {
			new LaserDrawClass(
				Get_Coord(), SpawnCoord, 0, true, Class->LaserColor,
				RGBClass(0, 0, 0), RGBClass(0, 0, 0),
				10, false, true, 0.5f, 0.0f);
		}
		IsMarkedForDeletion = true;
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!Update_Held_Particles<BEHAVIOR_RAILGUN, &ParticleClass::Railgun_Behavior_AI>(*this, SystemParticles)) return;
#ifdef YR_ECS_RAILGUN_TRACE
	YR::ECS::RailProbe::trace.Record(SystemParticles, YR::ECS::RailProbe::processed);
	YR::ECS::RailProbe::processed = 0;
#endif
#else
	for (i = 0; i < SystemParticles.Count(); i++) {
		SystemParticles[i]->Behavior_AI();
	}
#endif
	for (int j = SystemParticles.Count() - 1; j >= 0; j--) {
		ParticleClass *particle = SystemParticles[j];
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (particle->IsToDie) Delete_Particle(j);
#else
		if (particle->IsToDie) particle->Delete_Me();
#endif
	}
}

// FUNCTION: GAMEMD 0x0062F9A0
void ParticleSystemClass::Fire_AI(void)
{
	int i;

	for (i = SystemParticles.Count()-1; i >= 0; i--) {
		ParticleClass *spart = SystemParticles[i];
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (!spart->Behavior_AI() || i >= SystemParticles.Count() || SystemParticles[i] != spart) return;
#else
		spart->Behavior_AI();
#endif
		spart->Motion_AI();
	}

	for (i = SystemParticles.Count()-1; i >= 0; i--) {
		ParticleClass *spart = SystemParticles[i];
		if (spart->IsToDie) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			Delete_Particle(i);
#else
			spart->Delete_Me();
#endif
		}
	}

	bool reaimed = false;
	TechnoClass *source = Dynamic_Cast<TechnoClass *>(Source);
	if (source != NULL) {
		if (source->IsActive) {
			if (source->TarCom != NULL && source->PrimaryFacing.Is_Rotating()
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				&& (!GameExtensions::Battle::Enabled(YR_B_REAIM) ||
					GameExtensions::Battle::Scene(YR_B_REAIM,YR_B_SYSTEM,ID,Class->Fetch_ID(),
						{SpawnCoord.X,SpawnCoord.Y,SpawnCoord.Z},{0,0,0,0,0,0,-1,0,Class->Name()},1,0,1))
#endif
			) {
				Coord cc = source->TarCom->Center_Coord();
				Coord delta = cc - source->Get_Coord();
				int dist = (int)fastmath::sqrt((double)delta.X * (double)delta.X + (double)delta.Y * (double)delta.Y + (double)delta.Z * (double)delta.Z);
				Coord aim = Move_Coord(source->Get_Coord(), source->PrimaryFacing.Current(), dist);
				SpawnCoord = aim;
				Set_Coord(source->Fire_Coord(0, Coord(0, 0, 0)));
				reaimed = true;
			}
		}
		if (!source->IsActive) {
			Delete_Me();
		}
	} else {
		Delete_Me();
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!IsMarkedForDeletion && YR::ECS::ParticleTurn::FireDue(::Frame, Class->SpawnFrames, reaimed)) {
#else
	if (!IsMarkedForDeletion && (!(::Frame % Class->SpawnFrames) || (!(::Frame % 3) && reaimed))) {
#endif
		int index = ::Frame % 500;

		Coord delta = Get_Coord() - SpawnCoord;
		int distsq = delta.Dot_Product(delta);

		int divisor;
		if ((float)fastmath::sqrt((double)distsq) < 200.0f) {
			divisor = 3;
		} else {
			divisor = 1;
		}

		int offset = (int)((double)(12 * SineTable[index]) / ((float)divisor * 3.0f));

		FacingType face = Facing_Between_Points(Get_Coord(), SpawnCoord);

		Spawn_Held_Particle_Random(Get_Coord() + Coord(0, 0, 1), SpawnCoord + Coord(offset * _FireStepX[face], offset * _FireStepY[face], 0), 4);
	}
}

// FUNCTION: GAMEMD 0x0062FD60
void ParticleSystemClass::AI(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	YR::ECS::ParticleTurn::Emission emission(this);
	if (Class && GameExtensions::Battle::Enabled(YR_B_SYSTEM_MOVE)) {
		auto e=GameExtensions::Battle::Native(YR_B_SYSTEM_MOVE,0,OwnerHouse,Source,Target);
		e.kind=YR_B_SYSTEM;
		e.instance=ID;
		e.type_index=Class->Fetch_ID();
		e.position={PositionCoord.X,PositionCoord.Y,PositionCoord.Z};
		e.data.path.destination={SpawnCoord.X,SpawnCoord.Y,SpawnCoord.Z};
		e.data.path.range=Lifetime;
		const auto r=GameExtensions::Battle::Decide(e);
		if (!emission.Live()) return;
		if (r.value==YR_B_SEGMENT && unsigned(r.dx)<MAP_CELL_W*CELL_LEPTON &&
			unsigned(r.dy)<MAP_CELL_H*CELL_LEPTON && int32_t(r.count)>=-32767 && int32_t(r.count)<=32767 &&
			Map.Is_Valid(Coord(r.dx,r.dy,int32_t(r.count)).As_Cell()))
			SpawnCoord=Coord(r.dx,r.dy,int32_t(r.count));
	}
	if (Class && GameExtensions::Battle::Enabled(YR_B_UPDATE))
		GameExtensions::Battle::Life(YR_B_UPDATE,YR_B_SYSTEM,ID,Class->Fetch_ID(),
			{PositionCoord.X,PositionCoord.Y,PositionCoord.Z},Source,OwnerHouse);
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!emission.Live() || !Class) return;
	using FrameCost::Local::ParticleOp;
	static_assert(PSYS_BEHAVIOR_SMOKE == int(ParticleOp::Smoke) && PSYS_BEHAVIOR_GAS == int(ParticleOp::Gas) &&
		PSYS_BEHAVIOR_FIRE == int(ParticleOp::Fire) && PSYS_BEHAVIOR_SPARK == int(ParticleOp::Spark) &&
		PSYS_BEHAVIOR_RAILGUN == int(ParticleOp::Railgun) && PSYS_BEHAVIOR_COUNT == int(ParticleOp::Other));
	FrameCost::Local::ParticleTimer timing{ParticleOp::Other};
	if (timing.start) {
		if (unsigned(Class->BehavesLike) < PSYS_BEHAVIOR_COUNT) timing.op = ParticleOp(Class->BehavesLike);
		timing.name = Class->Name();
		timing.count = SystemParticles.Count();
	}
#endif
	switch (Class->BehavesLike) {
		case PSYS_BEHAVIOR_SMOKE:
			Smoke_AI();
			break;
		case PSYS_BEHAVIOR_GAS:
			Gas_AI();
			break;
		case PSYS_BEHAVIOR_FIRE:
			Fire_AI();
			break;
		case PSYS_BEHAVIOR_SPARK:
			Spark_AI();
			break;
		case PSYS_BEHAVIOR_RAILGUN:
			Railgun_AI();
			break;
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!emission.Live()) return;
	if (YR::ECS::ParticleTurn::Tick(Lifetime)) {
#else
	Lifetime--;
	if (Lifetime == 0) {
#endif
		Delete_Me();
	}
	if (IsActive && (IsMarkedForDeletion && SystemParticles.Count() == 0)) {
		Limbo();
		IsActive = false;
		ObjectsToDelete.Add(this);
	}
}

// FUNCTION: GAMEMD 0x0062FE60
bool ParticleSystemClass::Is_Inactive(void) const
{
	return(IsMarkedForDeletion && SystemParticles.Count() == 0);
}

// FUNCTION: GAMEMD 0x0062FE80
LayerType ParticleSystemClass::In_Which_Layer(void) const
{
	return(LAYER_GROUND);
}

// FUNCTION: GAMEMD 0x0062FE90
void ParticleSystemClass::Detach(AbstractClass const * target, bool all)
{
	BASECLASS::Detach(target, all);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (target && (target==Target || target==Source) && GameExtensions::Battle::Enabled(YR_B_UNLINK))
		GameExtensions::Battle::Life(YR_B_UNLINK,YR_B_SYSTEM,ID,Class ? Class->Fetch_ID() : -1,
			{PositionCoord.X,PositionCoord.Y,PositionCoord.Z},target,OwnerHouse,target==Source ? 1 : 2);
	if (target && target->RTTI == RTTI_PARTICLE) {
		auto* particle = (ParticleClass*)target;
		if (particle->System == this && SystemParticles.Delete(particle)) {
			YR::ECS::ParticleTurn::Delivery::Retire(particle);
			particle->System = nullptr;
		}
	}
#else
	SystemParticles.Delete((ParticleClass *)target);
#endif
	if (target == Class) {
		Class = NULL;
	}
	if (target == Target) {
		Target = NULL;
	}
	if (target == Source) {
		IsMarkedForDeletion = true;
		Source = NULL;
	}
}

// FUNCTION: GAMEMD 0x0062FF20
HRESULT STDMETHODCALLTYPE ParticleSystemClass::Load(IStream * stream)
{
	HRESULT result = BASECLASS::Load(stream);
	if (SUCCEEDED(result)) {
		new (this) ParticleSystemClass(NoInitClass());

		Swizzle_Pointer(&Class);
		Swizzle_Pointer(&YR_RAW_LINK(Target));
		Swizzle_Pointer(&YR_RAW_LINK(Source));

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		result = Load_Reference_Vector(stream, SystemParticles);
		// A failed fixup can leave saved IDs in the unread tail. The
		// destructor must never treat those slots as owned children.
		if (FAILED(result)) SystemParticles.Reset_Active();
#else
		int count = 0;
		result = stream->Read(&count, sizeof(count), NULL);
		if (FAILED(result)) {
			return(result);
		}

		while (count--) {
			ULONG pcbRead;
			ParticleClass *pptr = NULL;
			result = stream->Read(&pptr, sizeof(pptr), &pcbRead);
			if (FAILED(result)) {
				return(result);
			}
			SystemParticles.Add(pptr);
		}

		for (int index = 0; index < SystemParticles.Count(); index++) {
			Swizzle_Pointer(&SystemParticles[index]);
		}

		result = S_OK;
#endif
	}
	return(result);
}

// FUNCTION: GAMEMD 0x00630090
HRESULT STDMETHODCALLTYPE ParticleSystemClass::Save(IStream * stream, BOOL cleardirty)
{
	HRESULT result = BASECLASS::Save(stream, cleardirty);
	if (SUCCEEDED(result)) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		result = Save_Reference_Vector(stream, SystemParticles);
#else
		int count = SystemParticles.Count();
		result = stream->Write(&count, sizeof(count), NULL);
		if (FAILED(result)) {
			return(result);
		}

		for (int index = 0; index < count; index++) {
			result = stream->Write(&SystemParticles[index], sizeof(SystemParticles[index]), NULL);
			if (FAILED(result)) {
				return(result);
			}
		}
#endif
	}
	return(result);
}

// FUNCTION: GAMEMD 0x00630100
void ParticleSystemClass::Compute_CRC(CRCEngine & crc) const
{
	BASECLASS::Compute_CRC(crc);
	for (int i = 0; i < SystemParticles.Count(); i++) {
		crc(SystemParticles[i]->Fetch_ID());
	}
	if (Source != NULL) {
		crc(Source->Fetch_ID());
	}
	if (Target != NULL) {
		crc(Target->Fetch_ID());
	}
	crc(SpawnFrames);
	crc(Lifetime);
}

// FUNCTION: GAMEMD 0x006301A0
HRESULT STDMETHODCALLTYPE ParticleSystemClass::GetClassID(CLSID * retval)
{
	if (retval == NULL) return(E_POINTER);
	*retval = CLSID_ParticleSystemClass;
	return(S_OK);
}

// FUNCTION: GAMEMD 0x006301E0
void ParticleSystemClass::Delete_Me(void)
{
#if defined(YR_X64_DX11)
	YR::Display::RenderEffectScope::Retire(this);
#endif
	IsMarkedForDeletion = true;
}

// FUNCTION: GAMEMD 0x006301F0
void ParticleSystemClass::FUN_006301F0(int lifetime)
{
	Lifetime = lifetime;
}

// FUNCTION: GAMEMD 0x00630200
int ParticleSystemClass::Fetch_Object_Size(void) const
{
	return(sizeof(*this));
}

// FUNCTION: GAMEMD 0x00630210
RTTIType ParticleSystemClass::Fetch_RTTI(void) const
{
	return(RTTI_PARTICLESYSTEM);
}

// FUNCTION: GAMEMD 0x00630220
ObjectTypeClass const * ParticleSystemClass::Class_Of(void) const
{
	return(Class);
}

// SYNTHETIC: GAMEMD 0x00630230
// ??_GParticleSystemClass@@UAEPAXI@Z

// TEMPLATE: GAMEMD 0x00630250
// ?Add@?$DynamicVectorClass@PAVParticleClass@@@@QAE_NABQAVParticleClass@@@Z

// TEMPLATE: GAMEMD 0x006302A0
// ??0?$VectorClass@PAVParticleClass@@@@QAE@HPBQAVParticleClass@@@Z
