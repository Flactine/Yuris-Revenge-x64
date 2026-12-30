// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#define INCLUDE_COM
#include "always.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/extensions/yrpp_b_native.h"
#include "game/ecs/terrain_turn.h"
#include "scheme.h"
#include "house.h"
#include "tiberium.h"
#include "animtype.h"
#include "voc.h"
#include "partsys.h"
#include "ptype.h"
#include "_logic.h"
#include "logic.h"
#include <memory>
#endif
#include "geometry.h"
#include "terrain.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/extensions/construction_cover.h"
#include "techno.h"
#endif
#if defined(YR_X64_DX11)
#include "game/building_shadow.h"
#endif
#include "_convert.h"
#include "_map.h"
#include "_rules.h"
#include "_surface.h"
#include "_tactica.h"
#include "anim.h"
#include "ccrand.h"
#include "cell.h"
#include "combat.h"
#include "draw.h"
#include "findmake.h"
#include "globals.h"
#include "incdec.h"
#include "inline.h"
#include "lightcon.h"
#include "msanim.h"
#include "overlay.h"
#include "overtype.h"
#include "rect.h"
#include "rules.h"
#include "scenario.h"
#include "shapeset.h"
#include "sun.h"
#include "swizzle.h"
#include "tactical.h"
#include "terrtype.h"
#include "tracker.h"
#include "warhead.h"
#include "draw.hh"
#if defined(YR_X64_DX11)
#include "game/terrain_art.h"
#endif
#include <cstdio>

// SYNTHETIC: GAMEMD 0x0071B5A0 SYMBOL
// _$E2
// SYNTHETIC: GAMEMD 0x0071B5D0 SYMBOL
// _$E5
// SYNTHETIC: GAMEMD 0x0071B5F0 SYMBOL
// _$E8
// SYNTHETIC: GAMEMD 0x0071B610 SYMBOL
// _$E11
// SYNTHETIC: GAMEMD 0x0071B630 SYMBOL
// _$E14
// SYNTHETIC: GAMEMD 0x0071B650 SYMBOL
// _$E17
// SYNTHETIC: GAMEMD 0x0071B670 SYMBOL
// _$E20
// SYNTHETIC: GAMEMD 0x0071B6B0 SYMBOL
// _$E23
// SYNTHETIC: GAMEMD 0x0071B6E0 SYMBOL
// _$E26
// SYNTHETIC: GAMEMD 0x0071B710 SYMBOL
// _$E29
// SYNTHETIC: GAMEMD 0x0071B740 SYMBOL
// _$E32
// SYNTHETIC: GAMEMD 0x0071B750 SYMBOL
// _$E35
// SYNTHETIC: GAMEMD 0x0071B770 SYMBOL
// _$E38
// SYNTHETIC: GAMEMD 0x0071B790 SYMBOL
// _$E41

// FUNCTION: GAMEMD 0x0071B7B0
TerrainClass::~TerrainClass(void)
{
	Detach_This_From_All(this);
	Terrains.Delete(this);

	if (GameActive && Class) {
		IsActive = true;
		TerrainClass::Limbo();
	}

	TargetTracker.Remove_Index(Fetch_ID());
}


#if defined(YR_MODERN_BUILD) && defined(_WIN64)
namespace {
int Terrain_Event(const TerrainClass& tree,uint32_t stage,int frames,int low,int high)
{
    using namespace GameExtensions::Battle;
    if (!tree.Class || high<low) return -1;
    const auto& p=tree.PositionCoord;
    return Scene(stage,YR_B_GROUND,tree.Fetch_ID(),tree.Class->Fetch_Heap_ID(),
        {p.X,p.Y,p.Z},{frames},-1,low,high);
}
int Crumble_First(const TerrainClass& tree,const ShapeSet* art)
{
    if (!art || !GameExtensions::Battle::Enabled(YR_B_CRUMBLE)) return -1;
    return Terrain_Event(tree,YR_B_CRUMBLE,art->Get_Count(),1,art->Get_Count()/2-1);
}
int Crumble_Length(const TerrainClass& tree,const ShapeSet* art,int first)
{
    using namespace GameExtensions::Battle;
    auto event=Native(YR_B_CRUMBLE,-1);
    event.kind=YR_B_GROUND;event.instance=tree.Fetch_ID();event.type_index=tree.Class->Fetch_Heap_ID();
    const auto& p=tree.PositionCoord;event.position={p.X,p.Y,p.Z};
    event.data.scene={art->Get_Count()};event.data.scene.flags=2;
    const auto reply=Decide(event);
    // Old providers interpret unknown flags as the starting frame. Only the
    // explicit CRM1 duration marker negotiates the new existing-event query.
    if(reply.count==0x43524d31u && reply.value>0 && reply.value<=art->Get_Count()/2)return reply.value;
    return art->Get_Count()/2-first;
}
enum class CrumbleCause { Damage, FireOut };
bool Begin_Crumble(TerrainClass& tree, CrumbleCause cause)
{
    if (!tree.IsActive || !tree.Class) return false;
    const auto* art = GameExtensions::Battle::Enabled(YR_B_CRUMBLE)
        ? static_cast<const ShapeSet*>(tree.Get_Image_Data()) : nullptr;
    const bool custom = Crumble_First(tree, art) > 0;
    // A direct kill without a custom sequence still breaks immediately.
    // Fire_Out always starts a sequence, even for dormant native scenery.
    if (!custom && cause == CrumbleCause::Damage) return false;
    if (!tree.IsActive || !tree.Class || !Logic.Submit(&tree, false)) return false;
    tree.Start_To_Crumble();
    if (custom) {
        const int sound = Terrain_Event(tree, YR_B_CRUMBLE_SOUND, art->Get_Count(), -1, VocArray.Count()-1);
        if (sound >= 0) VocClass::PlayAt(sound, tree.PositionCoord);
    }
    return true;
}
void Terrain_Break(const TerrainClass& tree)
{
    const int sound=Terrain_Event(tree,YR_B_BREAK_SOUND,0,-1,VocArray.Count()-1);
    if (sound>=0) VocClass::PlayAt(sound,tree.PositionCoord);
    const int anim=Terrain_Event(tree,YR_B_BREAK_ANIM,0,-1,AnimTypes.Count()-1);
    if (anim>=0 && AnimTypes[anim]) new AnimClass(AnimTypes[anim],tree.PositionCoord,0,1);
}
}
#endif

// FUNCTION: GAMEMD 0x0071B920
ResultType TerrainClass::Take_Damage(int & damage, int distance, WarheadTypeClass const * warhead, TechnoClass * source, bool forced, bool no_crew, HouseClass * house)
{
	ResultType res = RESULT_NONE;

	if (!warhead) return(RESULT_NONE);

	if (warhead->IsWoodDestroyer && !Class->IsImmune) {

		res = BASECLASS::Take_Damage(damage, distance, warhead, source, forced, no_crew, house);

		if (res == RESULT_ALREADY_DESTROYED) {
			return(res);
		}

		if (res == RESULT_DESTROYED) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			const bool delay=!IsCrumbling && Begin_Crumble(*this, CrumbleCause::Damage);
			if (!delay) Terrain_Break(*this);
			if (IsActive && Class && GameExtensions::Battle::Enabled(YR_B_DESTROY))
				GameExtensions::Battle::Life(YR_B_DESTROY,YR_B_GROUND,ID,Class->Fetch_Heap_ID(),
					{PositionCoord.X,PositionCoord.Y,PositionCoord.Z},source,house);
			if (!IsActive) return res;
#endif

			if (Class->IsTiberiumSpawn) {

				static int const _damage = 100;

				Mark_Bright_Anim(new AnimClass(Combat_Anim(_damage, Rule->C4Warhead, Map[Get_Coord()].Land_Type(), Get_Coord()), Get_Coord(), 0, 1,
					ShapeFlags_Type(SHAPE_CENTER|SHAPE_WIN_REL|SHAPE_ZGRAD), Get_Explosion_Z(Get_Coord())), Rule->C4Warhead);
				Explosion_Damage(Get_Coord(), _damage, NULL, Rule->C4Warhead, true, NULL);
				Chain_Reaction_Damage(Get_Cell());
			} else if (IsOnFire) {
				Shorten_Attached_Anims(this);
			} else {
				Start_To_Crumble();
			}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (!IsActive) return res;
			if (delay) {
				Mark(MARK_CHANGE);
				return res;
			}
#endif
			TacticalMap->Register_Dirty_Area(Get_Render_Rect(), false);

			Detach_All();
			Delete_Me();
		}
	}
	return(res);
}


// FUNCTION: GAMEMD 0x0071BB90
TerrainClass::TerrainClass(TerrainTypeClass const * type, Cell const & cell) :
	BASECLASS(),
	Class((TerrainTypeClass *)type),
	IsOnFire(false),
	IsCrumbling(false),
	Unused1(0),
	Unused2(0),
	RenderPixelPos(0,0)
{
	Create_ID();
	Strength = Class->MaxStrength;
	if (cell != CELL_NONE) {
		if (!Unlimbo(Coord(cell))) {
			Delete_Me();
		}
	}

	Set_Rate(0);
	Terrains.Add(this);
	TargetTracker.Add_Index(Fetch_ID(), this);
}


// FUNCTION: GAMEMD 0x0071BDF0
TerrainClass::TerrainClass(void) :
	BASECLASS(),
	Class(NULL),
	IsOnFire(false),
	IsCrumbling(false),
	Unused1(0),
	Unused2(0),
	RenderPixelPos(0,0)
{
	Terrains.Add(this);
	TargetTracker.Add_Index(Fetch_ID(), this);
}


// FUNCTION: GAMEMD 0x0071BFB0
bool TerrainClass::Mark(MarkType mark)
{
	if (BASECLASS::Mark(mark)) {
		Cell cell = Get_Cell();

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (Class && Class->CustomCells &&
			(mark==MARK_DOWN || mark==MARK_DOWN_FORCED || mark==MARK_UP)) {
			const bool down = mark!=MARK_UP;
			const auto* offsets = Class->Occupy_List();
			for (unsigned i=0;i<Class->CustomCells;++i) {
				const Cell pos=cell+offsets[i];
				if (!Map.Is_Valid(pos)) continue;
				auto& tile=Map[pos];
				if (down) tile.Occupy_Down(this,IsOnBridge);
				else {
					auto* item=tile.Cell_Occupier(IsOnBridge);
					while (item && item!=this) item=item->Next;
					if (!item) continue;
					tile.Occupy_Up(this,IsOnBridge);
				}
				tile.Recalc_Attributes();
				if (!i) continue; // Unlimbo and Limbo own the anchor.
				for (FacingType dir=FACING_FIRST;dir<FACING_COUNT;dir++) {
					const Cell other=Adjacent_Cell(pos,dir);
					if (Map.Is_Valid(other)) {
						auto& count=Map[other].AdjacentObjectCount;
						if (down) ++count;
						else if (count) --count;
					}
				}
			}
			if (down) {
				TacticalMap->Coord_To_Pixel(Render_Coord(),RenderPixelPos);
				RenderPixelPos+=Point2D(TacticalMap->TacPixelX,TacticalMap->TacPixelY);
			} else if (!ScenarioInit) {
				// Recompute connectivity only after all occupied cells are clear.
				for (unsigned i=1;i<Class->CustomCells;++i) {
					const Cell pos=cell+offsets[i];
					if (!Map.Is_Valid(pos)) continue;
					Map.Update_Cell_Zone(pos);
					Map.Update_Cell_Subzones(pos);
					Map.Radar_Background(pos);
				}
			}
			return true;
		}
#endif
		switch (mark) {
			case MARK_UP:
				Map.RemoveContentAt(&cell, (TechnoClass *)this);
				break;

			case MARK_DOWN:
			case MARK_DOWN_FORCED:
				Map.AddContentAt(&cell, (TechnoClass *)this);
				TacticalMap->Coord_To_Pixel(Render_Coord(), RenderPixelPos);
				RenderPixelPos += Point2D(TacticalMap->TacPixelX, TacticalMap->TacPixelY);
				break;

			default:
				break;
		}
		return(true);
	}
	return(false);
}


// FUNCTION: GAMEMD 0x0071C070
void TerrainClass::Clear_Occupy_Bit(Coord const & coord)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (GameExtensions::RuleViews::PassableTerrain(this)) return;
#endif
	int bits = Scen->Theater != THEATER_SNOW ? Class->TemperateOccupationBits : Class->SnowOccupationBits;

	CellClass &cell = Map[coord.As_Cell()];

	if (bits & 1) {
		cell.Flag.Composite &= ~(1 << 2);
	}

	if (bits & 2) {
		cell.Flag.Composite &= ~(1 << 3);
	}

	if (bits & 4) {
		cell.Flag.Composite &= ~(1 << 4);
	}
}


// FUNCTION: GAMEMD 0x0071C110
void TerrainClass::Set_Occupy_Bit(Coord const & coord)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (GameExtensions::RuleViews::PassableTerrain(this)) return;
#endif
	int bits = Scen->Theater != THEATER_SNOW ? Class->TemperateOccupationBits : Class->SnowOccupationBits;

	CellClass &cell = Map[coord.As_Cell()];

	if (bits & 1) {
		cell.Flag.Composite |= (1 << 2);
	}

	if (bits & 2) {
		cell.Flag.Composite |= (1 << 3);
	}

	if (bits & 4) {
		cell.Flag.Composite |= (1 << 4);
	}
}


// FUNCTION: GAMEMD 0x0071C1B0
void TerrainClass::Draw_It(Point2D const & point, Rect const & cliprect) const
{
	ShapeSet const * shapedata;

	Cell cell = Get_Cell();
	CellClass & cellptr = Map[cell];

	shapedata = (ShapeSet const *)Get_Image_Data();
	if (shapedata) {
		int	shapenum = 0;

		if (Class->IsAnimated) {
			shapenum = Fetch_Stage();
		} else if (IsCrumbling) {
			shapenum = Fetch_Stage() + IsCrumbling;
		} else {
			if (Strength < 2) {
				shapenum++;
			}
		}

		Point2D drawpoint = point;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (IsCrumbling) {
			const int first=Crumble_First(*this,shapedata);
			if (first>0 && unsigned(Fetch_Stage())<unsigned(Crumble_Length(*this,shapedata,first)))
				shapenum=first+Fetch_Stage();
		}
		if (GameExtensions::Battle::Enabled(YR_B_DRAW))
			shapenum=GameExtensions::Battle::Scene(YR_B_DRAW,YR_B_GROUND,ID,Class->Fetch_Heap_ID(),
				{point.X,point.Y,0},{shapenum},shapenum,0,shapedata->Get_Count()/2-1);
#endif
		int zadjust = -TacticalMap->Z_Lepton_To_Pixel(Height);

		if (cellptr.Drawer == NULL) {
			cellptr.Init_Drawer();
		}

#if defined(YR_X64_DX11)
		const auto art = YR::Display::Terrain_Art(*Class, cellptr);
		auto* drawer = art.drawer;
		if (!drawer || !cellptr.Drawer) return;
		int tint = art.brightness;
		drawpoint.Y -= art.lift;
#else
		int tint;
		ConvertClass * drawer;

		if (Class->IsTiberiumSpawn) {
			drawer = TiberiumDrawer;
			tint = cellptr.Brightness;
			drawpoint -= Point2D(0,16);
		} else {
			drawer = cellptr.Drawer;
			tint = cellptr.TileBrightness;
		}
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
        GameExtensions::Battle::ScaleScope bScale;
        if (GameExtensions::Battle::Enabled(YR_B_SPRITE)) {
            const auto* owner=unsigned(cellptr.Owner)<unsigned(Houses.Count()) ? Houses[cellptr.Owner] : nullptr;
            const auto r=GameExtensions::Battle::Sprite(YR_B_GROUND,ID,Class->Fetch_Heap_ID(),
                shapenum,drawpoint.X,drawpoint.Y,tint,owner,this,IsCrumbling ? 1 : 0);
            if (r.value<0) return;
            const int image=int(r.vz)-1;
            auto* replacement=unsigned(image)<unsigned(TerrainTypes.Count()) && TerrainTypes[image] ?
                static_cast<const ShapeSet*>(TerrainTypes[image]->Get_Image_Data()) : nullptr;
            if (replacement && r.value<replacement->Get_Count()/2) shapedata=replacement;
            if (r.value<shapedata->Get_Count()/2) shapenum=r.value;
            drawer=GameExtensions::Battle::SpritePalette(r,drawer);
            drawpoint.X+=r.dx; drawpoint.Y+=r.dy;
            bScale.set(shapedata,int(r.vx));
            if (r.vy) tint=int(r.vy)-1;
        }
#endif
		ShapeFlags_Type flags = ShapeFlags_Type(SHAPE_CENTER|SHAPE_WIN_REL|SHAPE_ALPHA);
		if (Is_Animating()) {
			flags = ShapeFlags_Type(flags | SHAPE_ZGRAD);
		} else {
			flags = ShapeFlags_Type(flags | SHAPE_ZWRITE);
		}
		Draw_Shape(*LogicalSurface, *drawer, shapedata, shapenum, drawpoint, cliprect, flags, NULL, zadjust - 12, ZGRAD_90DEG, tint);
		if (DrawShapeShadows) {
#if defined(YR_X64_DX11)
			// Animated frames are already in the foreground. Static bodies stay
			// on the tile plane, but their moving shadows belong to Draw_Objects.
			if (YR::Display::Terrain_Shadow(Is_Animating() ? LogicalSurface : nullptr,
				cliprect,drawpoint,zadjust-3,shapedata,shapenum,this)) return;
#endif
			Draw_Shape(*LogicalSurface, *cellptr.Drawer, shapedata, shapenum + shapedata->Get_Count() / 2, drawpoint, cliprect, ShapeFlags_Type(flags|SHAPE_DARKEN), NULL, zadjust - 3);
		}
	}
}


// FUNCTION: GAMEMD 0x0071C360
void TerrainClass::Editor_Draw_It(Point2D const & point, Rect const & cliprect) const
{
	ShapeSet const * shapedata;

	Cell cell = Get_Cell();
	CellClass & cellptr = Map[cell];

	shapedata = (ShapeSet const *)Get_Image_Data();
	if (shapedata) {
		int	shapenum = 0;

		if (IsCrumbling) {
			shapenum = Fetch_Stage() + IsCrumbling;
		}

		Point2D drawpoint = point;
		int zadjust = -TacticalMap->Z_Lepton_To_Pixel(Height);

		if (cellptr.Drawer == NULL) {
			cellptr.Init_Drawer();
		}


		int tint;
		ConvertClass * drawer;

		if (Class->IsTiberiumSpawn) {
			drawer = TiberiumDrawer;
			tint = cellptr.Brightness;
			drawpoint -= Point2D(0,16);
		} else {
			drawer = cellptr.Drawer;
			tint = cellptr.TileBrightness;
		}

		ShapeFlags_Type flags = ShapeFlags_Type(SHAPE_CENTER|SHAPE_WIN_REL|SHAPE_ALPHA);
		Draw_Shape(*LogicalSurface, *drawer, shapedata, shapenum, drawpoint, cliprect, flags, NULL, zadjust - 4, ZGRAD_90DEG, tint);
		if (DrawShapeShadows) {
			flags = ShapeFlags_Type(flags & ~SHAPE_ALPHA);
			Draw_Shape(*LogicalSurface, *cellptr.Drawer, shapedata, shapenum + shapedata->Get_Count() / 2, drawpoint, cliprect, ShapeFlags_Type(flags|SHAPE_DARKEN), NULL, zadjust - 2);
		}
	}
}


// FUNCTION: GAMEMD 0x0071C4D0
MoveType TerrainClass::Can_Enter_Cell(CellClass const * cell, FacingType, int cell_height, CellClass const *, bool) const
{
	Cell const * offset = Occupy_List();
	Cell location = cell->CellID;

	while (*offset != REFRESH_EOL) {
		if (Class->IsWaterBased) {
			if (!Map[location + *offset++].Is_Clear_To_Build(SPEED_FLOAT)) {
				return(MOVE_NO);
			}
		} else {
			if (!Map[location + *offset++].Is_Clear_To_Build()) {
				return(MOVE_NO);
			}
		}
	}
	return(MOVE_OK);
}


// FUNCTION: GAMEMD 0x0071C5B0
bool TerrainClass::Catch_Fire(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!Class || !Rule) return false;
#endif
	if (!IsCrumbling && !IsOnFire && Class->Armor == ARMOR_WOOD && !Class->IsTiberiumSpawn) {
		int randomnum = Scen->RandomNumber();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		const int slot = YR::ECS::TerrainTurn::FireSlot(Rule->TreeFire.Count(), randomnum);
		if (slot < 0 || !Rule->TreeFire[slot]) return false;
		auto* anim = new AnimClass(Rule->TreeFire[slot], Center_Coord() + Coord(0, 0, 80), 0, 255);
		if (!anim || !anim->IsActive) return false;
		anim->Attach_To(this);
#else
		AnimClass * anim = new AnimClass(Rule->TreeFire[randomnum & 1], Center_Coord() + Coord(0, 0, 80), 0, 255);
		if (anim) {
			anim->Attach_To(this);
		}
#endif
		anim->ZAdjust -= 20;
		IsOnFire = true;
		return(true);
	}
	return(false);
}


// FUNCTION: GAMEMD 0x0071C6B0
void TerrainClass::Fire_Out(void)
{
	if (IsOnFire) {
		IsOnFire = false;
		if (!IsCrumbling && !Strength) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (!IsActive || IsInLimbo || !Class) return;
#endif
			Detach_All();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (!IsActive || IsInLimbo || !Class) return;
			Mark(MARK_CHANGE);
			if (!Begin_Crumble(*this, CrumbleCause::FireOut) && IsActive) Delete_Me();
#else
			Mark(MARK_CHANGE);
			Start_To_Crumble();
#endif
		}
	}
}


#if defined(YR_MODERN_BUILD) && defined(_WIN64)
static bool Sow_Resource(TerrainClass& tree)
{
    using namespace GameExtensions::Battle;
    auto e=Native(YR_B_SOW,0);
    e.kind=YR_B_GROUND;
    e.type_index=tree.Class->Fetch_Heap_ID();
    e.instance=tree.Fetch_ID();
    e.position={tree.PositionCoord.X,tree.PositionCoord.Y,tree.PositionCoord.Z};
    e.data.scene.resource=Tiberiums.Count();
    const auto reply=Decide(e);
    if (reply.value!=1 || !reply.sow) return false;
    const auto plan=*reply.sow;
    if (plan.resource>=Tiberiums.Count() || plan.particle>=ParticleTypes.Count()) return false;
    auto* ore=Tiberiums[plan.resource];
    if (!ore || !ore->Overlay || ore->FrameCount<1 || ore->FrameCount>256 ||
        ore->Variety<12 || int(ore->Overlay->HeapID)<0 ||
        int(ore->Overlay->HeapID)>OverlayTypes.Count()-12) return false;
    // Validate the native flat bank once before any random placement.
    // No draw may resolve to a missing or non-resource overlay.
    for (int i=0;i<12;++i) {
        const auto* image=OverlayTypes[int(ore->Overlay->HeapID)+i];
        if (!image || !image->IsTiberium) return false;
    }
    // Placement can re-enter a provider through ramp checks. Copy only this
    // producer's offsets before the first draw, packing relative cells to 4 B.
    Cell local[64];
    std::unique_ptr<Cell[]> overflow;
    if (plan.count>64) overflow.reset(new (std::nothrow) Cell[plan.count]);
    Cell* offsets=plan.count<=64 ? local : overflow.get();
    if (!offsets) return false;
    for (unsigned i=0;i<plan.count;++i) {
        const auto& p=plan.offsets[i];
        if (p.z || p.x<=-MAP_CELL_W || p.x>=MAP_CELL_W || p.y<=-MAP_CELL_H || p.y>=MAP_CELL_H)
            return false;
        offsets[i]=Cell(p.x,p.y);
    }
    const auto center=tree.Get_Cell();
    const int count=plan.min_cells==plan.max_cells ? plan.min_cells : Random_Pick(plan.min_cells,plan.max_cells);
    for (int attempt=0;attempt<count;++attempt) {
        unsigned at=Random_Pick(0,int(plan.count)-1);
        bool planted=false;
        for (unsigned left=plan.count;left;--left) {
            const Cell pos=center+offsets[at];
            if (++at==plan.count) at=0;
            if (!Map.Is_Valid(pos)) continue;
            auto& cell=Map[pos];
            if (!cell.Can_Tiberium_Germinate(ore)) continue;
            const int raw=plan.min_stage==plan.max_stage ? plan.min_stage : Random_Pick(plan.min_stage,plan.max_stage);
            const int level=MIN(raw,ore->FrameCount-1);
            planted=cell.Place_Tiberium(ore->HeapID,level);
            if (planted && level==ore->FrameCount-1) ore->Queue_Spread(pos);
            break;
        }
        if (!planted) break;
    }
    if (plan.particle>=0 && GasSystem && ParticleTypes[plan.particle])
        GasSystem->Spawn_Particle(ParticleTypes[plan.particle],tree.PositionCoord);
    return true;
}
#endif

// FUNCTION: GAMEMD 0x0071C730
void TerrainClass::AI(void)
{
	BASECLASS::AI();

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!IsActive || !Class) return;
	if (YR::ECS::TerrainTurn::Advance(*this, *Class, Scen->RandomNumber)) {
#else
	if (Class->IsAnimated) {
		if (Fetch_Rate() == 0) {
			double r = (abs(Scen->RandomNumber()) % 1000000) / 1000000.0;
			if (r < Class->AnimationProbability) {
				Set_Stage(0);
				Set_Rate(Class->AnimationRate);
			}
		}
	}

	if (StageClass::Graphic_Logic()) {
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (IsCrumbling) {
			const auto* image=static_cast<const ShapeSet*>(Class->Get_Image_Data());
			const int first=Crumble_First(*this,image);
			if (first>0) {
				if (unsigned(Fetch_Stage())<unsigned(Crumble_Length(*this,image,first))) {
					Mark(MARK_CHANGE);
					return;
				}
				Terrain_Break(*this);
				if (IsActive) Delete_Me();
				return;
			}
			if (!image || Fetch_Stage()>=image->Get_Count()-1) {
				Delete_Me();
				return;
			}
			if (!Class->IsTiberiumSpawn) return;
		}
#else
		if (IsCrumbling && Fetch_Stage() == (((ShapeSet const *)Class->Get_Image_Data())->Get_Count())-1) {
			Delete_Me();
			return;
		}
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (Class->IsAnimated && (Class->IsTiberiumSpawn || (!IsCrumbling && GameExtensions::Battle::Enabled(YR_B_TERRAIN_CYCLE)))) {
            const auto* image=static_cast<const ShapeSet*>(Class->Get_Image_Data());
            if (!image || image->Get_Count()<2) return;
            const int frames=image->Get_Count();
#else
		if (Class->IsTiberiumSpawn && Class->IsAnimated) {
            const int frames=static_cast<const ShapeSet*>(Class->Get_Image_Data())->Get_Count();
#endif
            int end=frames/2;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
            if (Class->IsTiberiumSpawn && GameExtensions::Battle::Enabled(YR_B_RESOURCE))
                end=GameExtensions::Battle::Scene(YR_B_RESOURCE,YR_B_GROUND,ID,Class->Fetch_Heap_ID(),
                    {PositionCoord.X,PositionCoord.Y,PositionCoord.Z},{frames},end,1,frames);
            if (GameExtensions::Battle::Enabled(YR_B_TERRAIN_CYCLE)) {
                YR_BSceneV1 scene{frames};
                scene.flags=Class->IsTiberiumSpawn;
                end=GameExtensions::Battle::Scene(YR_B_TERRAIN_CYCLE,YR_B_GROUND,ID,Class->Fetch_Heap_ID(),
                    {PositionCoord.X,PositionCoord.Y,PositionCoord.Z},scene,Class->IsTiberiumSpawn ? end : 0,1,frames/2);
                if (!end) return;
            }
#endif
            if (Fetch_Stage()!=end) return;
			Set_Stage(0);
			Set_Rate(0);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (!Class->IsTiberiumSpawn) return;
			if (GameExtensions::Battle::Enabled(YR_B_SOW) && Sow_Resource(*this)) return;
			if (GameExtensions::Battle::Enabled(YR_B_SEED)) {
				auto event=GameExtensions::Battle::Native(YR_B_SEED,-1);
				event.kind=YR_B_GROUND;
				event.instance=ID;
				event.type_index=Class->Fetch_Heap_ID();
				event.position={PositionCoord.X,PositionCoord.Y,PositionCoord.Z};
				event.data.scene.resource=Tiberiums.Count();
				const auto r=GameExtensions::Battle::Decide(event);
				if (r.value>=0 && r.value<Tiberiums.Count() && Tiberiums[r.value] &&
					unsigned(r.dx)<MAP_CELL_W && unsigned(r.dy)<MAP_CELL_H && Map.Is_Valid(Cell(r.dx,r.dy))) {
					auto& cell=Map[Cell(r.dx,r.dy)];
					if (cell.Can_Tiberium_Germinate(Tiberiums[r.value]))
						cell.Place_Tiberium(TiberiumType(r.value),int(r.count));
					return; // A valid choice owns the attempt, even on blocked ground.
				}
			}
			if (!GameExtensions::Battle::Enabled(YR_B_TERRAIN) ||
				GameExtensions::Battle::Scene(YR_B_TERRAIN,YR_B_GROUND,ID,Class->Fetch_Heap_ID(),
					{PositionCoord.X,PositionCoord.Y,PositionCoord.Z},{},1,0,1))
#endif
				Map[Get_Coord()].Spread_Tiberium(true);
		}
	}
}


// FUNCTION: GAMEMD 0x0071C8E0
void TerrainClass::Start_To_Crumble(void)
{
	if (!IsCrumbling) {
		IsCrumbling = true;
		Set_Rate(2);
		Set_Stage(0);
	}
}


// FUNCTION: GAMEMD 0x0071C930
bool TerrainClass::Limbo(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (IsCrumbling && IsSubmittedToLayer) Logic.Remove(this);
#endif
	if (!IsInLimbo) {
		Cell cell = Get_Cell();
		FacingType facing = FACING_FIRST;
		while (facing < FACING_COUNT) {
			CellClass & c = Map[Adjacent_Cell(cell, facing)];
			c.AdjacentObjectCount--;
			facing++;
		}
		Map[Get_Coord()].Flag.Occupy.Monolith = false;
	}
	Cell cell = Get_Cell();
	bool result = BASECLASS::Limbo();
	Map[cell].Recalc_Attributes();
	if (!ScenarioInit) {
		Map.Update_Cell_Zone(cell);
		Map.Update_Cell_Subzones(cell);
		Map.Radar_Background(cell);
	}
	return(result);
}


// FUNCTION: GAMEMD 0x0071CA70
void TerrainClass::Read_INI(CCINIClass const & ini)
{
	TerrainClass * tptr;

	const_cast<CCINIClass &>(ini).Reset();
	int len = ini.Entry_Count(INI_NAME);

	for (int index = 0; index < len; index++) {
		char const * entry = ini.Get_Entry(INI_NAME, index);
		TerrainTypeClass const * terrain = TGet_Class<TerrainTypeClass>(ini, INI_NAME, entry, NULL);

		Cell cell;
		if (NewINIFormat >= 4) {
			int val = atoi(entry);
			cell = Cell(val % 1000, val / 1000);
		} else {
			int val = atoi(entry);
			cell = Cell(val % 128, val / 128);
		}

		if (terrain != NULL) {
			tptr = new TerrainClass(terrain, cell);
		}
	}
}


// FUNCTION: GAMEMD 0x0071CB90
void TerrainClass::Write_INI(CCINIClass & ini)
{
	ini.Clear(INI_NAME);

	for (int index = 0; index < Terrains.Count(); index++) {
		TerrainClass * terrain;

		terrain = Terrains[index];
		if (terrain != NULL && !terrain->IsInLimbo && terrain->IsActive) {
			char	uname[10];
			Cell cell = terrain->Get_Cell();
			sprintf(uname, "%d", cell.X + cell.Y * 1000);
			TPut_Class<TerrainTypeClass>(ini, INI_NAME, uname, terrain->Class);
		}
	}
}


// FUNCTION: GAMEMD 0x0071CC50
bool TerrainClass::Render(Rect & cliprect, bool forced, bool extras_only) const
{
	if (Debug_Map || !MainWindow || ((forced || IsToDisplay) && IsDown && !IsInLimbo)) {
		IsToDisplay = false;

		Point2D point;

		cliprect = Intersect(cliprect, TacticalRect);

		Rect rect = ((TerrainClass *)this)->Get_Render_Rect() + TacticalRect.Top_Left();

		if (cliprect.Is_Overlapping(rect)) {

			TacticalMap->Coord_To_Pixel(Render_Coord(), point);

			if (cliprect.X > TacticalRect.X) {
				point.X += TacticalRect.X - cliprect.X;
			}
			if (cliprect.Y > TacticalRect.Y) {
				point.Y += TacticalRect.Y - cliprect.Y;
			}

			Draw_It(point, cliprect);

			return(true);
		}
	}

	return(false);
}


// FUNCTION: GAMEMD 0x0071CDA0
HRESULT STDMETHODCALLTYPE TerrainClass::Load(IStream * stream)
{
	TargetTracker.Remove_Index(Fetch_ID());
	HRESULT result = BASECLASS::Load(stream);
	if (SUCCEEDED(result)) {
		new (this) TerrainClass(NoInitClass());

		TargetTracker.Add_Index(Fetch_ID(), this);
		Swizzle_Pointer(&Class);
	}
	return(result);
}


// FUNCTION: GAMEMD 0x0071CF30
HRESULT STDMETHODCALLTYPE TerrainClass::Save(IStream * stream, BOOL cleardirty)
{
	return(BASECLASS::Save(stream, cleardirty));
}

// FUNCTION: GAMEMD 0x0071CF50
void TerrainClass::Compute_CRC(CRCEngine &crc) const
{
	BASECLASS::Compute_CRC(crc);

	crc((RTTIType)Class->RTTI);
	crc(Class->Fetch_ID());
	crc(IsOnFire);
	crc(IsCrumbling);
	crc(Unused1);
	crc(Unused2);
}


// FUNCTION: GAMEMD 0x0071CFD0
void TerrainClass::Detach(AbstractClass const * target, bool all)
{
	BASECLASS::Detach(target, all);
	if (Class == target) {
		Class = NULL;
	}
}


// FUNCTION: GAMEMD 0x0071D000
bool TerrainClass::Unlimbo(Coord const & coord, Dir256 dir)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!Class) return false;
	const bool custom = Class->CustomCells != 0;
	const Cell anchor = coord.As_Cell();
	for (auto* offset=Class->Occupy_List(); *offset!=REFRESH_EOL; ++offset) {
		const Cell c = anchor + *offset;
		if (!Map.Is_Valid(c)) {
			if (custom) return false;
			continue;
		}
		// ScenarioInit skips Can_Enter_Cell. Neither layer may already have
		// a shared tail. Mobile occupants can remain ahead of this object.
		const auto blocked = [custom](const ObjectClass* item) {
			for (;item;item=item->Next) {
				if (item->RTTI==RTTI_BUILDING && custom) return true;
				if (item->RTTI==RTTI_TERRAIN &&
					(custom || static_cast<const TerrainClass*>(item)->Class->CustomCells)) return true;
			}
			return false;
		};
		const auto& tile = Map[c];
		if (blocked(tile.OccupierPtr) || blocked(tile.BridgeOccupierPtr)) return false;
	}
#endif
	if (BASECLASS::Unlimbo(coord, dir)) {
		Cell cell = coord.As_Cell();
		for (FacingType facing = FACING_FIRST; facing < FACING_COUNT; facing++) {
			CellClass * cptr = &Map[Adjacent_Cell(cell, facing)];
			cptr->AdjacentObjectCount++;
		}

		TacticalMap->Coord_To_Pixel(Render_Coord(), RenderPixelPos);
		RenderPixelPos += Point2D(TacticalMap->TacPixelX, TacticalMap->TacPixelY);

		if (Map[coord].Overlay != OVERLAY_NONE && OverlayTypes[Map[coord].Overlay]->IsTiberium) {
			Map[coord].Overlay = OVERLAY_NONE;
			Map[coord].OverlayData = 0;
		}
		return(true);
	}
	return(false);
}


// FUNCTION: GAMEMD 0x0071D150
ObjectTypeClass const * TerrainClass::Class_Of(void) const
{
	return(Class);
}


// FUNCTION: GAMEMD 0x0071D160
Rect TerrainClass::Get_Render_Rect(void)
{
	Point2D drawpoint = RenderPixelPos - Point2D(TacticalMap->TacPixelX, TacticalMap->TacPixelY);
	SHPStruct const * sdata = (SHPStruct const *)TerrainClass::Get_Image_Data();
	if (sdata == NULL) {
		return(RECT_NONE);
	}

	Rect rect1 = sdata->GetFrameBounds(0);
	Rect rect2 = sdata->GetFrameBounds(sdata->Get_Count() / 2);

	int width = sdata->Get_Width();
	int height = sdata->Get_Height();

	Rect a = Union(rect1, rect2);
	return(Rect(drawpoint.X + a.X - width / 2, drawpoint.Y + a.Y - height / 2, a.Width, a.Height));
}



// FUNCTION: GAMEMD 0x0071D2F0
int TerrainClass::Fetch_Object_Size(void) const
{
	return(sizeof(*this));
}


// FUNCTION: GAMEMD 0x0071D300
RTTIType TerrainClass::Fetch_RTTI(void) const
{
	return(RTTI_TERRAIN);
}

// FUNCTION: GAMEMD 0x0071D310
HRESULT STDMETHODCALLTYPE TerrainClass::GetClassID(CLSID * retval)
{
	if (retval == NULL) return(E_POINTER);
	*retval = CLSID_TerrainClass;
	return(S_OK);
}


// SYNTHETIC: GAMEMD 0x0071D350
// ??_GTerrainClass@@UAEPAXI@Z

char const * const TerrainClass::INI_NAME = "Terrain";
