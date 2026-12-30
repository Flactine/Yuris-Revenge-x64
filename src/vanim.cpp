// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#define INCLUDE_COM
#include "always.h"
#ifdef YR_UNIT_GLB
#include "game/glb/rigid.h"
#endif
#include "geometry.h"
#include "vanim.h"
#include "_convert.h"
#include "_rect.h"
#include "_rules.h"
#include "_surface.h"
#include "_tactica.h"
#include "_vanim.h"
#include "anim.h"
#include "cell.h"
#include "combat.h"
#include "crc.h"
#include "draw.h"
#include "house.h"
#include "inline.h"
#include "lightcon.h"
#include "notify.h"
#include "overlay.h"
#include "overtype.h"
#include "partsys.h"
#include "rect.h"
#include "rules.h"
#include "scheme.h"
#include "sun.h"
#include "swizzle.h"
#include "tactical.h"
#include "techno.h"
#include "tiberium.h"
#include "tracker.h"
#include "vanimtype.h"
#include "voc.h"
#include "voxdrsys.h"
#include "_voxel.h"

#include <math.h>
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/extensions/yrpp_b_native.h"
#include "game/ecs/debris_turn.h"
#include "game/render_effect.h"
#include "voxlib.h"
#include "game/engine_bounce_hits.h"
#include "persistence/load_reference.h"
namespace {
void DebrisNotice(const VoxelAnimClass& obj,unsigned stage) noexcept
{
    using namespace GameExtensions::Battle;
    if (!obj.Class || !Enabled(stage)) return;
    auto e=Native(stage,0,obj.House);
    e.kind=YR_B_DEBRIS;
    e.instance=obj.Fetch_ID();
    e.type_index=obj.Class->Fetch_Heap_ID();
    const auto p=obj.Get_Coord();
    e.position={p.X,p.Y,p.Z};
    e.data.scene.resource=obj.AttachedParticleSys ? obj.AttachedParticleSys->Fetch_ID() : -1;
    e.data.scene.flags=obj.IsInvisible;
    e.data.scene.type_name=obj.Class->Name();
    Reduce(e);
}
}
#endif

// SYNTHETIC: GAMEMD 0x007491A0 SYMBOL
// _$E2
// SYNTHETIC: GAMEMD 0x007491D0 SYMBOL
// _$E5
// SYNTHETIC: GAMEMD 0x007491F0 SYMBOL
// _$E8
// SYNTHETIC: GAMEMD 0x00749210 SYMBOL
// _$E11
// SYNTHETIC: GAMEMD 0x00749230 SYMBOL
// _$E14
// SYNTHETIC: GAMEMD 0x00749250 SYMBOL
// _$E17
// SYNTHETIC: GAMEMD 0x00749270 SYMBOL
// _$E20
// SYNTHETIC: GAMEMD 0x007492B0 SYMBOL
// _$E23
// SYNTHETIC: GAMEMD 0x007492E0 SYMBOL
// _$E26
// SYNTHETIC: GAMEMD 0x00749310 SYMBOL
// _$E29
// SYNTHETIC: GAMEMD 0x00749340 SYMBOL
// _$E32
// SYNTHETIC: GAMEMD 0x00749350 SYMBOL
// _$E35
// SYNTHETIC: GAMEMD 0x00749370 SYMBOL
// _$E38
// SYNTHETIC: GAMEMD 0x00749390 SYMBOL
// _$E41

// FUNCTION: GAMEMD 0x007493B0
VoxelAnimClass::VoxelAnimClass(VoxelAnimTypeClass const * type, Coord const & coord, HouseClass * house) :
	BASECLASS(),
	Class((VoxelAnimTypeClass *)type),
	Unused1(-1),
	YR_RAW_LINK(AttachedParticleSys)(NULL),
	House(house),
	IsToDie(false),
	IsInvisible(false),
	ECCounter(0)
{
	Create_ID();
	Audio3.Init();
	Audio4.Init();
	ECCounter = Class->Duration;
	VoxelAnims.Add(this);

	Vector3 velocity;
	if (!Class->IsMeteor) {
		Unlimbo(coord);
		Coord center = Center_Coord() + Coord(0, 0, 10);
		int r1 = Scen->RandomNumber;
		int r2 = Scen->RandomNumber;
		int r3 = Scen->RandomNumber;
		int r4 = Scen->RandomNumber;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		using namespace YR::ECS::DebrisTurn;
		velocity.Set(Horizontal(r4, Class->MaxXYVel), Horizontal(r3, Class->MaxXYVel),
			float(PickOffset(r2, Class->MaxZVel - Class->MinZVel + 1.) + Class->MinZVel));
		BounceClass::Init(center, Class->Elasticity, 1.4f, 0.0, velocity,
			PickOffset(r1, Class->MaxAngularVelocity - Class->MinAngularVelocity + 1.) + Class->MinAngularVelocity);
#else
		float y = (abs(r3) % int(Class->MaxXYVel + Class->MaxXYVel)) - Class->MaxXYVel;

		velocity.Set((float)((abs(r4) % int(Class->MaxXYVel + Class->MaxXYVel)) - Class->MaxXYVel),
						 y, (float)((abs(r2) % int(Class->MaxZVel - Class->MinZVel + 1.0)) + Class->MinZVel));
		BounceClass::Init(center, Class->Elasticity, 1.4f, 0.0, velocity, (abs(r1) % int(Class->MaxAngularVelocity - Class->MinAngularVelocity + 1.0)) + Class->MinAngularVelocity);

#endif
	} else {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		using namespace YR::ECS::DebrisTurn;
		// MSVC evaluates the original Set arguments from right to left.
		const float dy = Horizontal(Scen->RandomNumber, Class->MaxXYVel);
		const float dx = Horizontal(Scen->RandomNumber, Class->MaxXYVel);
		velocity.Set(dx, dy, Class->MinZVel);
#else
		velocity.Set((abs(Scen->RandomNumber) % int(Class->MaxXYVel + Class->MaxXYVel)) - Class->MaxXYVel,
						 (float)((abs(Scen->RandomNumber) % int(Class->MaxXYVel + Class->MaxXYVel)) - Class->MaxXYVel), Class->MinZVel);
#endif

		if (velocity.X < -velocity.Y) {
			velocity.X = -velocity.X;
			velocity.Y = -velocity.Y;
		}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		ECCounter = MeteorLife(ECCounter, Scen->RandomNumber);
#else
		ECCounter -= abs(Scen->RandomNumber % 20);
#endif
		Unlimbo(Coord(coord.X - ECCounter * velocity.X, coord.Y - ECCounter * velocity.Y, coord.Z - ECCounter * velocity.Z));
		int rnd = Scen->RandomNumber;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		BounceClass::Init(Center_Coord(), Class->Elasticity, 1.4f, 0.0, velocity,
			PickOffset(rnd, Class->MaxAngularVelocity - Class->MinAngularVelocity + 1.) + Class->MinAngularVelocity);
#else
		BounceClass::Init(Center_Coord(), Class->Elasticity, 1.4f, 0.0, velocity, (abs(rnd) % int(Class->MaxAngularVelocity - Class->MinAngularVelocity + 1.0)) + Class->MinAngularVelocity);
#endif
	}

	if (Class->StartSound != -1) {
		VocClass::PlayAt(Class->StartSound, coord, &Audio3);
	} else {
		Audio3.EndLooping();
	}
	Audio4.End();

	if (Class->AttachedSystem) {
		AttachedParticleSys = new ParticleSystemClass(Class->AttachedSystem, coord, &Map[coord], this);
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    DebrisNotice(*this,YR_B_SPAWN);
#endif
}

// FUNCTION: GAMEMD 0x007498D0
VoxelAnimClass::VoxelAnimClass(void) :
	BASECLASS(),
	Class(NULL),
	Unused1(-1),
	YR_RAW_LINK(AttachedParticleSys)(NULL),
	House(NULL),
	IsToDie(false),
	IsInvisible(false),
	ECCounter(0)
{
	Create_ID();
	Audio3.Init();
	Audio4.Init();
	VoxelAnims.Add(this);
}

// FUNCTION: GAMEMD 0x007499F0
VoxelAnimClass::~VoxelAnimClass(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    YR::ECS::DebrisTurn::Voxel::Retire(this);
    if (ObjectLinks::Unresolved(this)) {
        Class = nullptr;
        House = nullptr;
        YR_RAW_LINK(AttachedParticleSys) = nullptr;
    }
    if (Class && GameExtensions::Battle::Enabled(YR_B_TRAIL_PLAN))
        GameExtensions::Battle::TrailStep(YR_B_DEBRIS,Fetch_ID(),Class->Fetch_Heap_ID(),Class->Name(),
            nullptr,{},{},true);
    DebrisNotice(*this,YR_B_DESTROY);
#endif
	Detach_This_From_All(this);
	VoxelAnims.Delete(this);
	if (AttachedParticleSys != NULL) {
		AttachedParticleSys->Delete_Me();
		AttachedParticleSys = NULL;
	}
	if (GameActive) {
		Limbo();
	}
	Audio3.EndLooping();
	Audio4.EndLooping();
	Audio3.FUN_00405C00();
	Audio4.FUN_00405C00();
	AbstractTypePtrTracker.Delete(this);
	Class = NULL;
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
void VoxelAnimClass::Detach(AbstractClass const* target, bool all)
{
	BASECLASS::Detach(target, all);
	if (all && target && target == AttachedParticleSys) AttachedParticleSys = nullptr;
}

void VoxelAnimClass::Delete_Me()
{
	if (!IsActive) return;
	BASECLASS::Delete_Me();
	YR::ECS::DebrisTurn::Voxel::Retire(this);
}
#endif

// FUNCTION: GAMEMD 0x00749B20
bool VoxelAnimClass::Render(Rect &cliprect, bool forced, bool extras_only) const
{
	if (Map[Center_Coord()].IsVisible) {
		IsToDisplay = true;
	}
	return(BASECLASS::Render(cliprect, forced, false));
}

// FUNCTION: GAMEMD 0x00749B70
void VoxelAnimClass::Draw_It(Point2D const & xpoint, Rect const & cliprect) const
{
	int x, y;
	Coord pos;
	int z;
	Point2D pixel;
	Rect fromrect;
	Matrix3D matrix;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (IsInvisible || !Scen || !Class || !TacticalMap || !LogicalSurface) return;
#endif
	if (Scen->Special.IsFogOfWar && Map.Is_Fogged(Coord(Position))) {
		return;
	}

	Point2D point = xpoint;
#if defined(YR_X64_DX11)
#ifdef YR_UNIT_GLB
	const VoxelDataStruct* native=&Class->Voxel;
	int fragment=-1;
	auto* mesh=YR::Glb::Debris(Class,fragment,native);
	auto* voxlib=native ? native->VoxLib : nullptr;
	if (!mesh && (!voxlib || unsigned(Class->VoxelIndex)>=voxlib->Get_Layer_Count())) return;
#else
	auto* voxlib = Class->Voxel.VoxLib;
	if (!voxlib || unsigned(Class->VoxelIndex) >= voxlib->Get_Layer_Count()) return;
#endif
	const bool shadow = GameExtensions::Battle::ExtraShadow(YR_B_DEBRIS,Class->Fetch_Heap_ID(),Class->Name());
	if (!YR::Display::EffectCurrent(this)) return;
	matrix = BounceClass::Get_Matrix();
#ifdef YR_UNIT_GLB
	if (!mesh) {
#endif
	if (shadow && VoxelDrawer) {
		YR::ECS::ActorPassScope stage(YR::ECS::ActorPass::Shadow);
		pos = Position;
		const int ground = Map.Get_Height_GL(pos);
		const int deck = YR::ECS::EffectAltitude::DebrisDeck(pos.Z, ground, Map[pos].IsUnderBridge);
		z = ground + deck;
		pos.Z = z + (deck != 0);
		TacticalMap->Coord_To_Pixel(pos, pixel);
#else
	pos = Position;
	pos.Z = Map.Get_Height_GL(pos);

	if (Map[pos].IsUnderBridge && Coord(Position).Z >= pos.Z + BRIDGE_LEPTON_HEIGHT) {
		z = pos.Z + BRIDGE_LEPTON_HEIGHT;
		Coord coord = pos + Coord(0, 0, BRIDGE_LEPTON_HEIGHT + 1);
		TacticalMap->Coord_To_Pixel(coord, pixel);
	} else {
		z = pos.Z;
		TacticalMap->Coord_To_Pixel(pos, pixel);
	}

	if (IsInvisible) {
		return;
	}
	VoxelLibrary * voxlib = Class->Voxel.VoxLib;
	if (voxlib == NULL) {
		return;
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (GameExtensions::Battle::ExtraShadow(YR_B_DEBRIS,Class->Fetch_Heap_ID(),Class->Name()))
#endif
	{
		matrix = BounceClass::Get_Matrix();
#endif
		VoxelDrawSystem::Reset();
		VoxelDrawSystem::Prep_For_Shadow(voxlib, Class->VoxelIndex, 0, VoxelCameraMatrix, matrix, VoxelShadowLightVector);

		VoxelDrawSystem::Render(fromrect, x, y);

		{
			Point2D drawpoint;
			drawpoint.X = pixel.X + x;
			drawpoint.Y = y + pixel.Y;

			Blit_Block(*LogicalSurface, *VoxelDrawer, *VoxelDrawSystem::Get_Surface(), fromrect, drawpoint, cliprect, 0, VoxelDrawer->Blitter_From_Flags(ShapeFlags_Type(SHAPE_DARKEN|SHAPE_ZGRAD)), -4 - TacticalMap->Z_Lepton_To_Pixel(z));
		}
	}

#if !defined(YR_X64_DX11)
	matrix = BounceClass::Get_Matrix();
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	VoxelDrawSystem::Precalculate_Light(voxlib, 0, 0, matrix, VoxelCameraMatrix, VoxelLightSource, 3.0f);
#else
	VoxelDrawSystem::Precalculate_Light(voxlib, 0, 0, matrix, VoxelLightSource);
#endif
	VoxelDrawSystem::Reset();
	VoxelDrawSystem::Prep_For_Object(voxlib, Class->VoxelIndex, 0, VoxelCameraMatrix * matrix);

	VoxelDrawSystem::Render(fromrect, x, y);

#ifdef YR_UNIT_GLB
	}
#endif
	ShapeFlags_Type flags = ShapeFlags_Type(SHAPE_ALPHA|SHAPE_ZGRAD);
	if (Class->IsTranslucent) {
		flags = ShapeFlags_Type(SHAPE_TRANSLUCENT50|SHAPE_ALPHA|SHAPE_ZGRAD);
	}

	int brightness = Map[Coord(Position)].Brightness;

	ConvertClass * drawer;
	if (House != NULL) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (unsigned(House->Scheme) >= unsigned(ColorSchemes.Count()) || !ColorSchemes[House->Scheme]) return;
#endif
		drawer = ColorSchemes[House->Scheme]->Converter;
	} else if (Class->IsTiberium) {
		drawer = TiberiumDrawer;
	} else {
		drawer = VoxelDrawer;
		brightness = NORMAL_LIGHT;
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!drawer) return;
#endif
#ifdef YR_UNIT_GLB
	if (mesh) {
		pos = Position;
		const int ground = Map.Get_Height_GL(pos);
		const int deck = YR::ECS::EffectAltitude::DebrisDeck(pos.Z, ground, Map[pos].IsUnderBridge);
		z = ground + deck;
		pos.Z = z + (deck != 0);
		const bool hidden=Map[pos].Is_Shrouded();
		const bool cast=!hidden && VoxelDrawer && DrawShapeShadows && shadow;
		auto& img=YR::Glb::Rigid(*mesh,Get_Isometric_View_Matrix()*matrix,0,nullptr,cast,false,fragment);
		if (cast) {
			YR::ECS::ActorPassScope stage(YR::ECS::ActorPass::Shadow);
			TacticalMap->Coord_To_Pixel(pos,pixel);
			auto* shade=VoxelDrawer->Blitter_From_Flags(ShapeFlags_Type(SHAPE_DARKEN|SHAPE_ZGRAD));
			YR::Glb::Cast(*mesh,img,pixel,cliprect,shade,-4-TacticalMap->Z_Lepton_To_Pixel(z),Coord(Position).Z-z);
		}
		YR::Glb::Paint(*mesh,img.image,point,cliprect,drawer->Blitter_From_Flags(flags),
			-2-TacticalMap->Z_Lepton_To_Pixel(Height),ZGRAD_GROUND,brightness,0,hidden);
		return;
	}
#endif
	{
		Point2D drawpoint;
		drawpoint.X = point.X + x;
		drawpoint.Y = y + point.Y;

		Blit_Block(*LogicalSurface, *drawer, *VoxelDrawSystem::Get_Surface(), fromrect, drawpoint, cliprect, 0, drawer->Blitter_From_Flags(flags), -2 - TacticalMap->Z_Lepton_To_Pixel(Height), ZGRAD_GROUND, brightness);
	}
}

// FUNCTION: GAMEMD 0x00749F00
void VoxelAnimClass::Init_Clear(void)
{
	while (VoxelAnims.Count()) {
		delete VoxelAnims[0];
	}
}

AudioEvent * __fastcall FUN_00750D40(Coord const & coord, AudioController * controller);

// FUNCTION: GAMEMD 0x00749F30
void VoxelAnimClass::AI(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	namespace D = YR::ECS::DebrisTurn;
	D::Voxel turn(this);
	if (!turn.Live() || !Class || !IsActive) return;
#endif
	if (Class->StartSound != -1) {
		FUN_00750D40(Center_Coord(), &Audio3);
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const auto work = D::Begin(IsToDie, ECCounter);
	if (work == D::Work::Remove) {
		Delete_Me();
		return;
	}
	if (work == D::Work::Land) {
#else
	if (IsToDie) {
		Delete_Me();
		return;
	}
	if (ECCounter != 0) {
		ECCounter--;
	}
	if (ECCounter <= 0) {
#endif
		bool water = Map[Coord(Position)].Land_Type() == LAND_WATER;
		bool bridge = Coord(Position).Z >= Map.Get_Height_GL(Coord(Position)) + BRIDGE_LEPTON_HEIGHT;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		const auto at=Get_Bounce_Coord();
		const int handled=GameExtensions::Battle::DebrisImpact(YR_B_DEBRIS,Class->Fetch_Heap_ID(),
			Class->Name(),House,nullptr,{at.X,at.Y,at.Z},water && !bridge,Class->IsMeteor,
			Class->Damage,Class->Warhead,Class->ExpireAnim);
		if (!turn.Live()) return;
		if (handled>=0) {
			water=handled==0;
		} else if (water && !bridge) {
			if (!Class->IsMeteor && Rule->Wake) new AnimClass(Rule->Wake,Coord(Position));
			if (!turn.Live()) return;
			const int n=Rule->SplashList.Count();
			if (n>0) {
				const auto* splash=Rule->SplashList[Class->IsMeteor ? n-1 : 0];
				if (splash) new AnimClass(splash,Coord(Position)+Coord(0,0,Class->IsMeteor ? 5 : 10));
			}
#else
		if (water && !bridge) {
			if (Class->IsMeteor) {
				new AnimClass(Rule->SplashList[Rule->SplashList.Count() - 1], Coord(Position) + Coord(0, 0, 5), 0, 1, ShapeFlags_Type(SHAPE_WIN_REL|SHAPE_CENTER), 0);
			} else {
				new AnimClass(Rule->Wake, Coord(Position), 0, 1, ShapeFlags_Type(SHAPE_WIN_REL|SHAPE_CENTER), 0);
				new AnimClass(Rule->SplashList[0], Coord(Position) + Coord(0, 0, 10), 0, 1, ShapeFlags_Type(SHAPE_WIN_REL|SHAPE_CENTER), 0);
			}
#endif
		} else if (Class->ExpireAnim != 0) {
			new AnimClass(Class->ExpireAnim,
				Coord(MyCoord.X, MyCoord.Y, MyCoord.Z),
				0, 1, ShapeFlags_Type(SHAPE_ZGRAD|SHAPE_WIN_REL|SHAPE_CENTER), -30);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (!turn.Live()) return;
			if (Class->Warhead != NULL && Class->Damage != 0) {
#endif
			Explosion_Damage(Get_Bounce_Coord(), Class->Damage, 0, Class->Warhead, 1);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (!turn.Live()) return;
#endif
			Combat_Lighting(Get_Bounce_Coord(), Class->Damage, Class->Warhead, 0, 0);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			}
#endif
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (!turn.Live()) return;
#endif
		if (!water || bridge) {
			Rect dirty(0, 0, 0, 0);
			if (Class->IsMeteor) {
				Coord center = Get_Bounce_Coord();
				if (Class->Spawns != 0 && Class->SpawnCount > 0) {
					int count = Random_Pick(0, Class->SpawnCount) + Random_Pick(0, Class->SpawnCount);
					for (int index = 0; index < count; index++) {
						new VoxelAnimClass(Class->Spawns, center, 0);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						if (!turn.Live()) return;
#endif
					}
				}
				if (Class->IsTiberium && !bridge) {
					for (int facing = 0; facing < 8; facing++) {
						CellClass &cell = Map[Adjacent_Cell(Cell(center), (FacingType)facing)];
						if (cell.Can_Tiberium_Germinate(0)) {
							TiberiumClass *tiberium = Tiberiums[Which_Tiberium_Type(OVERLAY_TIBERIUM2_01)];
							if (cell.Ramp != 0) {
								new OverlayClass(OverlayTypes[tiberium->Overlay->HeapID + cell.Ramp * 2 + tiberium->Variety + Random_Pick(0, 1) - 2], Cell(cell.CellID), HOUSE_NONE);
							} else {
								new OverlayClass(OverlayTypes[tiberium->Overlay->HeapID + Random_Pick(0, 11)], Cell(cell.CellID), HOUSE_NONE);
							}
							tiberium->Queue_Growth(cell.CellID);
							cell.OverlayData = 0;
							Rect rect = cell.Overlay_Render_Rect();
							rect.Y -= TacticalRect.Y;
							dirty = Union(dirty, rect);
							Map.Radar_Background(cell.CellID);
						}
					}
					TacticalMap->Register_Dirty_Area(dirty, 0);
				}
			} else if (Class->IsTiberium && !bridge) {
				CellClass &cell = Map[Get_Bounce_Coord()];
				if (cell.Can_Tiberium_Germinate(0)) {
					TiberiumClass *tiberium = Tiberiums[Which_Tiberium_Type(OVERLAY_TIBERIUM2_01)];
					if (cell.Ramp != 0) {
						new OverlayClass(OverlayTypes[tiberium->Overlay->HeapID + cell.Ramp * 2 + tiberium->Variety + Random_Pick(0, 1) - 2], Cell(cell.CellID), HOUSE_NONE);
					} else {
						new OverlayClass(OverlayTypes[tiberium->Overlay->HeapID + Random_Pick(0, 11)], Cell(cell.CellID), HOUSE_NONE);
					}
					tiberium->Queue_Growth(cell.CellID);
					cell.OverlayData = 0;
					dirty = cell.Overlay_Render_Rect();
					Map.Radar_Background(cell.CellID);
				}
			}
		}
		Delete_Me();
		return;
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Class->TrailerAnim) {
		using namespace GameExtensions::Battle;
		int period=-1;
		if (Enabled(YR_B_TRAILER_DELAY)) {
			auto e=Native(YR_B_TRAILER_DELAY,-1,House);
			e.kind=YR_B_DEBRIS;
			e.instance=Fetch_ID();
			e.type_index=Class->Fetch_Heap_ID();
			const auto point=Get_Bounce_Coord();
			e.position={point.X,point.Y,point.Z};
			e.data.scene.frame=Unused1;
			e.data.scene.type_name=Class->Name();
			e.data.scene.resource=Class->TrailerAnim->Fetch_Heap_ID();
			period=Reduce(e,-1,INT32_MAX);
			if (!turn.Live()) return;
		}
		if (D::TrailDue(Frame, period, Unused1)) {
			// Position is already in world leptons. Converting Z again lifts the trail.
			auto* trail=new AnimClass(Class->TrailerAnim, Position,
				1, 1, ShapeFlags_Type(SHAPE_WIN_REL|SHAPE_CENTER), 0);
			if (!turn.Live()) return;
			if (trail && House) trail->FUN_00424CA0(House);
		}
	}
#else
	if (Class->TrailerAnim != 0 && Frame % 2 == 0) {
		new AnimClass(Class->TrailerAnim,
			Coord(MyCoord.X, MyCoord.Y, (MyCoord.Z * CELL_LEPTON_DIAG * 0.019245008972988385 + 0.5)),
			1, 1, ShapeFlags_Type(SHAPE_WIN_REL|SHAPE_CENTER), 0);
	}
#endif
	int result = BounceClass::AI();
	if (Class->IsMeteor) {
		Velocity.Z += Gravity;
	}
	switch (result) {
		case 1:
			if (Map[Coord(Position)].Land_Type() == LAND_WATER) {
				ECCounter = 0;
			} else {
				if (Class->BounceAnim != 0) {
					new AnimClass(Class->BounceAnim, Coord(Position), 0, 1, ShapeFlags_Type(SHAPE_WIN_REL|SHAPE_CENTER), 0);
				}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (!turn.Live()) return;
				if (Class->Warhead && Class->Damage && Class->DamageRadius >= 0) {
					const Coord point = Get_Bounce_Coord();
					if (!D::Contacts(Map[point].Cell_Occupier(), point, Class->DamageRadius,
						[](ObjectClass& obj) { return Coord(obj.Position); },
						[&](ObjectClass& obj, int distance) {
							int damage = Class->Damage;
							obj.Take_Damage(damage, Tactical::Z_Lepton_To_Pixel(distance), Class->Warhead, 0, 0, 0);
							return turn.Live();
						})) return;
				}
#else
				for (ObjectClass *object = Map[Get_Bounce_Coord()].Cell_Occupier(); object; object = object->Next) {
					Coord delta = Get_Bounce_Coord() - Coord(object->Position);
					int distance = abs(delta.Y) + abs(delta.X);
					if (distance <= Class->DamageRadius) {
						object->Take_Damage(Class->Damage, Tactical::Z_Lepton_To_Pixel(distance), Class->Warhead, 0, 0, 0);
					}
				}
#endif
			}
			break;
		case 2:
			ECCounter = 0;
			break;
	}
	Set_Coord(Get_Bounce_Coord());
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    DebrisNotice(*this,YR_B_UPDATE);
    if (!turn.Live()) return;
    if (Class && GameExtensions::Battle::Enabled(YR_B_TRAIL_PLAN)) {
        const auto at=Get_Coord();
        GameExtensions::Battle::TrailStep(YR_B_DEBRIS,Fetch_ID(),Class->Fetch_Heap_ID(),Class->Name(),
            House,{},{at.X,at.Y,at.Z},false,IsInvisible);
    }
#endif
}

// FUNCTION: GAMEMD 0x0074A960
LayerType VoxelAnimClass::In_Which_Layer(void) const
{
	return(LAYER_AIR);
}

// FUNCTION: GAMEMD 0x0074A970
HRESULT STDMETHODCALLTYPE VoxelAnimClass::Load(IStream * stream)
{
	HRESULT result = BASECLASS::Load(stream);
	if (SUCCEEDED(result)) {
		new (this) VoxelAnimClass(NoInitClass());
		Audio3.Init();
		Audio4.Init();

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		result = NativeSave::RequestReference(Class, RTTI_VOXELANIMTYPE);
		if (SUCCEEDED(result)) result = NativeSave::RequestReference(YR_RAW_LINK(AttachedParticleSys), RTTI_PARTICLESYSTEM);
		if (SUCCEEDED(result)) result = NativeSave::RequestReference(House, RTTI_HOUSE);
#else
		Swizzle_Pointer(&Class);
		Swizzle_Pointer(&AttachedParticleSys);
		Swizzle_Pointer(&House);
#endif
	}
	return(result);
}

// FUNCTION: GAMEMD 0x0074AA10
HRESULT STDMETHODCALLTYPE VoxelAnimClass::Save(IStream * stream, BOOL cleardirty)
{
	return(BASECLASS::Save(stream, cleardirty));
}

// FUNCTION: GAMEMD 0x0074AA30
void VoxelAnimClass::Compute_CRC(CRCEngine & crc) const
{
	BASECLASS::Compute_CRC(crc);
	crc(Unused1);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	crc(Class ? Class->Fetch_ID() : -1);
#else
	crc(Class->Fetch_ID());
#endif
	if (AttachedParticleSys != NULL) {
		crc(AttachedParticleSys->Fetch_ID());
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	crc(House ? House->Fetch_ID() : -1);
#else
	crc(House->Fetch_ID());
#endif
	crc(IsToDie);
	crc(IsInvisible);
	crc(ECCounter);
}

// FUNCTION: GAMEMD 0x0074AAD0
HRESULT STDMETHODCALLTYPE VoxelAnimClass::GetClassID(CLSID * retval)
{
	if (retval == NULL) return(E_POINTER);
	*retval = CLSID_VoxelAnimClass;
	return(S_OK);
}

// FUNCTION: GAMEMD 0x0074AB10
int VoxelAnimClass::Fetch_Object_Size(void) const
{
	return(sizeof(*this));
}

// FUNCTION: GAMEMD 0x0074AB20
RTTIType VoxelAnimClass::Fetch_RTTI(void) const
{
	return(RTTI_VOXELANIM);
}

// FUNCTION: GAMEMD 0x0074AB30
ObjectTypeClass const * VoxelAnimClass::Class_Of(void) const
{
	return(Class);
}

// FUNCTION: GAMEMD 0x0074AB40
Cell const * VoxelAnimClass::Occupy_List(bool placement) const
{
	return(NULL);
}

// SYNTHETIC: GAMEMD 0x0074AB50
// ??_GVoxelAnimClass@@UAEPAXI@Z
