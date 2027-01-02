// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#define INCLUDE_COM
#include "always.h"
#include "../include/yr_cell_shadow.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/extensions/yrpp_b_native.h"
#include "game/extensions/yrpp_b2_ui.inc"
#include "game/extensions/yrpp_b2_details.inc"
namespace FPSCounter { extern unsigned CurrentFrameRate; }
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/spawn_playback.h"
#include "game/extensions/extension_sidebar.h"
#include "game/extensions/production_lines.h"
#include "game/extensions/mission_actions.h"
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/ares_ui.h"
#endif
#include "geometry.h"
#include "tactical.h"
#include "_alpha.h"
#include "_convert.h"
#include "_font.h"
#include "_map.h"
#include "_rect.h"
#include "_rtti.h"
#include "_rules.h"
#include "_surface.h"
#include "_tactica.h"
#include "_zbuffer.h"
#include "airstrike.h"
#include "alphashp.h"
#include "anim.h"
#include "animtype.h"
#include "beacon.h"
#include "bitfont.h"
#include "building.h"
#include "builtype.h"
#include "capmgr.h"
#include "cast.h"
#include "cell.h"
#include "convert.h"
#include "coord.h"
#include "data.h"
#include "dialog.h"
#include "display.h"
#include "draw.h"
#include "dsurface.h"
#include "ebolt.h"
#include "fog.h"
#include "font.h"
#include "foot.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/extensions/sea_coverage.h"
#endif
#include "globals.h"
#include "house.h"
#include "incdec.h"
#include "inline.h"
#include "ionblast.h"
#include "isotype.h"
#include "laser.h"
#include "layer.h"
#include "linetrail.h"
#include "mixfile.h"
#include "mouse.h"
#include "overtype.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "overlay.h"
#endif
#include "ovrlight.h"
#include "radbeam.h"
#include "rules.h"
#include "scenario.h"
#include "scheme.h"
#include "session.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/observer_visibility.h"
#include "game/common_presentation.h"
#include "game/extensions/placing.h"
#include "game/extensions/unit_runtime.h"
#include "game/extensions/rule_views.h"
#include "game/extensions/placement_forms.h"
#include "game/extensions/build_range.h"
#include "game/enhancer_preview.h"
#include "lightcon.h"
#include "game/extensions/unit_spawn.h"
#include "game/extensions/unit_parts.h"
#include "game/extensions/hub_geometry.h"
#include <unordered_map>
#include "game/extensions/slot_runtime.h"
#include "infantry.h"
#include "infatype.h"
#include "_keyboar.h"
#include "unit.h"
#include "unittype.h"
#endif
#include "shapeset.h"
#include "stimer.h"
#include "stringtable.h"
#include "sun.h"
#include "swap.h"
#include "swizzle.h"
#include "terrain.h"
#include "terrtype.h"
#include "vector.h"
#include "vein.h"
#include "waypoint.h"
#include "zbuffer.h"
#include "ramp.hh"
#include "scrspeed.hh"
#include "fastmath.h"
#include "goptions.h"
#include "suprtype.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/ares_sw.h"
#include "game/ground_redraw.h"
#include "game/extension_raster.h"
#include "game/render_effect.h"
#include "game/render_links.h"
#include "game/render_placement.h"
#include "game/render_pointer.h"
#include "game/pointer_hit_list.h"
#include "game/pointer_read.h"
#include "game/common_space.h"
#include "game/battle_view.h"
#include "game/shroud_changes.h"
#include "game/frame_cost.h"
#include "weapon.h"
#include "shroud_blit.h"
#endif
#if defined(YR_X64_DX11)
#include "game/battlefield_camera.h"
#include "game/battle_capture.h"
#include "display/game_display.h"
#include "palette_bank.h"
#include "game/battlefield_bounds.h"
#include "game/gpu_sprite_batch.h"
#include "game/actor_submit.h"
#include "display/bloom_settings.h"
#include "display/water_settings.h"
#include "display/lighting_controls.h"
#include "game/building_shadow.h"
#include "game/terrain_art.h"
#include "game/gpu_panel.h"
#include "game/gpu_shroud.h"
#include "game/view_cull.h"
#include "game/ground_view.h"
#include "game/terrain_camera.h"
#include "game/terrain_handoff.h"
#include "game/ecs/ground_roles.h"
#include "game/ecs/mobile_projection.h"
#include "game/ecs/building_view.h"
#include <typeinfo>
#include "game/ecs/foreground_view.h"
#include "game/ecs/spatial.h"
#include "game/ecs/parallel.h"
#include "game/draw_projection.h"
#include "game/render_actor.h"
#include "game/actor_motion.h"
#include "game/render_context.h"
#include "game/render_walk.h"
#include "game/ecs/tactical_markers.h"
#include "game/render_planning.h"
#include "game/ecs/navigation_view.h"
#include "game/render_sparkles.h"
#include "game/render_radial.h"
#include <utility>
#include "bullet.h"
#include "vanim.h"
#include "particle.h"
#include "partsys.h"
#include <optional>
#include "game/common_object.h"
#include <vector>
#endif
#include <wchar.h>
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/extensions/local_scene.inc"
#endif

Tactical * TacticalMap;

// SYNTHETIC: GAMEMD 0x006D1830 SYMBOL
// _$E2
// SYNTHETIC: GAMEMD 0x006D1860 SYMBOL
// _$E5
// SYNTHETIC: GAMEMD 0x006D1880 SYMBOL
// _$E8
// SYNTHETIC: GAMEMD 0x006D18A0 SYMBOL
// _$E11
// SYNTHETIC: GAMEMD 0x006D18C0 SYMBOL
// _$E14
// SYNTHETIC: GAMEMD 0x006D18E0 SYMBOL
// _$E17
// SYNTHETIC: GAMEMD 0x006D1900 SYMBOL
// _$E20
// SYNTHETIC: GAMEMD 0x006D1940 SYMBOL
// _$E23
// SYNTHETIC: GAMEMD 0x006D1970 SYMBOL
// _$E26
// SYNTHETIC: GAMEMD 0x006D19A0 SYMBOL
// _$E29
// SYNTHETIC: GAMEMD 0x006D19D0 SYMBOL
// _$E32
// SYNTHETIC: GAMEMD 0x006D19E0 SYMBOL
// _$E35
// SYNTHETIC: GAMEMD 0x006D1A00 SYMBOL
// _$E38
// SYNTHETIC: GAMEMD 0x006D1A20 SYMBOL
// _$E41
// SYNTHETIC: GAMEMD 0x006D1A40 SYMBOL
// _$E236

extern BeaconManagerClass BeaconManager;
bool __fastcall Building_Player_Detector_Covers_Target(TechnoClass * techno);
bool __fastcall Planning_Active(void);
void __fastcall Planning_Redraw(void);
void __fastcall Planning_Draw_All(void);
void __fastcall Planning_Draw_Remembered(void);

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
namespace {
using YR::ECS::LinkPixel;
using YR::ECS::PlacementSprite;
using YR::ECS::PlacementCorners;

using YR::Display::Submit_Preview;

PlacementCorners Deploy_Bounds(const BuildingTypeClass& form, Cell center)
{
    const int width = (std::max)(1, int(form.Width()));
    const int height = (std::max)(1, int(form.Height(false)));
    const Cell origin = width > 2 || height > 2 ? Adjacent_Cell(center, FACING_NW) : center;
    return {origin.X, origin.Y, width, height};
}

void Draw_Deploy_Site(Tactical& view, const UnitClass& unit, Cell center, const ShapeSet* tiles,
    BuildingTypeClass* form, const PlacementCorners& bounds)
{
	const Cell origin(bounds.x, bounds.y);
	if (!NormalDrawer || !LogicalSurface || !Map.In_Radar(origin)) return;
#if defined(YR_X64_DX11)
	YR::Display::SidebarPanelScope markers(YR::Display::SidebarPanelScope::TacticalMarker);
#endif
	const auto flags=ShapeFlags_Type(SHAPE_NONZERO_ALPHA|SHAPE_WIN_REL|SHAPE_CENTER|SHAPE_TRANSLUCENT75);
	const auto* style=GameExtensions::Placing::Style(unit.Class);
	auto* palette=NormalDrawer;
	if (style) {
		if (*style->shape) {
			const auto* art=static_cast<const ShapeSet*>(AresUI::Shape(style->shape));
			if (art && art->Get_Count()) tiles=art;
		}
		if (*style->palette) palette=AresUI::Palette(style->palette,NormalDrawer);
	}
	const auto offset=[&](Coord position) {
		if (style) {
			position.X+=style->x;
			position.Y+=style->y;
			position.Z+=style->z;
		}
		return position;
	};
	// Each footprint tile needs its own slope, altitude and live occupancy.
	// Use only this visible marker's native occupied cells, never its bounding box.
	if (tiles && tiles->Get_Count()) {
		for (const auto* p=form->Occupy_List(true); p && *p!=REFRESH_EOL; ++p) {
			const Cell cell=origin+*p;
			if (!Map.In_Radar(cell) || Map[cell].Is_Shrouded()) continue;
			auto& ground=Map[cell];
			Point2D point;
			if (!view.Coord_To_Pixel(offset(Coord_Whole(cell.As_Coord())),point)) continue;
			const int height=(ISO_TILE_PIXEL_H/2)*ground.Height;
			// A ramp has its own frame and never queries live occupancy.
			const int slope = int(ground.Ramp);
			const bool free = !slope && ground.Is_Clear_To_Build(form->Speed,form,nullptr,&unit);
			const auto tile = PlacementSprite::Tile({point.X, point.Y}, height, slope, free, tiles->Get_Count());
			Submit_Preview(*LogicalSurface, TacticalRect, *palette, *tiles, tile, flags);
		}
	}
	// Never issue synchronous art loads while moving the cursor.
	if (style && unsigned(style->anim)<unsigned(AnimTypes.Count()) && AnimTypes[style->anim]) {
		auto* anim=AnimTypes[style->anim];
		const auto* art=static_cast<const ShapeSet*>(anim->ImageData);
		auto* convert=AresUI::Palette(anim->CustomPalette,AnimDrawer);
		Point2D point;
		if (art && art->Get_Count()>0 && convert &&
			view.Coord_To_Pixel(offset(Map[center].Center_Coord()),point)) {
			const int frames=(std::max)(1,art->Get_Count()/2);
			Submit_Preview(*LogicalSurface, TacticalRect, *convert, *art,
				{{point.X, point.Y}, int(unsigned(Frame) % frames)}, flags);
		}
	}
	const auto* image=static_cast<const ShapeSet*>(form->BuildupData ? form->BuildupData : form->ImageData);
	if (!image || image->Get_Count()<=0) return;
	Cell visual=origin+Cell((bounds.width-1)/2-1,(bounds.height-1)/2-1);
	if (!Map.In_Radar(visual)) visual=origin;
	Coord anchor=Coord_Whole(visual.As_Coord());
	anchor.Z=Map.Get_Height_GL(anchor);
	Point2D point;
	if (!view.Coord_To_Pixel(offset(anchor),point)) return;
	// Carryall::DrawPlacementPreviewForType uses the deploying vehicle's
	// remap, independently of the footprint and planning animation palettes.
	// Both the cursor and a queued allied deployment come through here.
	auto* owner=unit.House;
	auto* remap=owner && unsigned(owner->Scheme)<unsigned(ColorSchemes.Count()) &&
		ColorSchemes[owner->Scheme] ? unit.GetRemapColour() : nullptr;
	Submit_Preview(*LogicalSurface, TacticalRect, remap ? *remap : *NormalDrawer, *image,
		{{point.X, point.Y}, PlacementSprite::Buildup(bool(form->BuildupData), image->Get_Count())},
		ShapeFlags_Type(SHAPE_NONZERO_ALPHA|SHAPE_WIN_REL|SHAPE_CENTER|SHAPE_TRANSLUCENT50));
}

using YR::ECS::DeploymentTail;
std::unordered_map<int, DeploymentTail> deployMarkers;
YR::ECS::BattleView deployViewer;

void Check_Deploy_Viewer()
{
    const auto current = YR::Display::CurrentBattleView();
    if (current != deployViewer) {
        deployMarkers.clear();
        deployViewer = current;
    }
}

bool Deploy_Visible(const Cell& cell)
{
    return Map.In_Radar(cell) && !Map[cell].Is_Shrouded();
}

template<class Actor, class Live>
void Draw_Deploy_Marker(Tactical& view, const Actor& actor, const ShapeSet* tiles,
    const UnitClass* vehicle, Live&& current)
{
    const int index = actor.AutoDeployCell - 1;
    if (index < 0 || index >= Map.Array.Length() || !Map.Array[index] || !PlayerPtr ||
        !actor.House || actor.AutoDeployOwner != actor.House->Fetch_ID() ||
        !PlayerPtr->Is_Ally(actor.House) || actor.IsInLimbo || actor.Strength <= 0) return;
    const auto cell = Map.Array[index]->CellID;
    if (!Deploy_Visible(cell)) return;
    const int id = actor.Fetch_ID(), owner = actor.AutoDeployOwner;
    const unsigned deadline = actor.AutoDeployDeadline;
#if defined(YR_X64_DX11)
    const YR::Display::LinkQuery query;
#endif
    // A duration provider may withdraw an occurrence, including a preview
    // with no persistent TargetTracker entry. Check the walk before reading
    // the actor again or submitting any of the preview.
    const unsigned duration = GameExtensions::Units::WaypointDuration();
#if defined(YR_X64_DX11)
    if (!query.Current()) return;
#endif
    const auto live = [&] {
        return current() && actor.House && actor.House->Fetch_ID() == owner &&
            actor.AutoDeployOwner == owner && actor.AutoDeployCell == index + 1 &&
            actor.AutoDeployDeadline == deadline && !actor.IsInLimbo && actor.Strength > 0;
    };
    if (!live()) return;
    PlacementCorners bounds{cell.X, cell.Y, 1, 1};
    if (vehicle && vehicle->Class && vehicle->Class->DeploysInto) {
        auto* form = GameExtensions::Placing::Deployment(*vehicle, cell);
        if (!form) return;
        bounds = Deploy_Bounds(*form, cell);
        Draw_Deploy_Site(view, *vehicle, cell, tiles, form, bounds);
#if defined(YR_X64_DX11)
        if (!query.Current()) return;
#endif
        if (!live()) return;
    }
    const auto* entry = TargetTracker.Find_Index(id);
    const auto registration = entry && entry->Data == &actor ? entry->Registration : 0;
    Check_Deploy_Viewer();
    deployMarkers[id] = {bounds, owner, unsigned(Frame),
        DeploymentTail::Margin(unsigned(Frame), duration, deadline), registration};
}

bool Deploy_Still_Allied(int id, const DeploymentTail& marker)
{
    // Unregistered preview objects have no durable identity.
    if (!marker.registration) return marker.last == unsigned(Frame);
    const auto* entry = TargetTracker.Find_Index(id);
    if (!entry || entry->Registration != marker.registration || !entry->Data) return false;
    const auto& actor = *static_cast<const TechnoClass*>(entry->Data);
    return actor.House && actor.House->Fetch_ID() == marker.owner && PlayerPtr &&
        PlayerPtr->Is_Ally(actor.House) && !actor.IsInLimbo && actor.Strength > 0;
}

void Draw_Corner_Pair(Surface& surface, const Rect& clip, LinkPixel p, LinkPixel a, LinkPixel b,
    int color, int highlight = -1)
{
    Point2D at(p.x, p.y), first(a.x, a.y), second(b.x, b.y);
    surface.Draw_Line(clip, at, first, color);
    surface.Draw_Line(clip, at, second, color);
    if (highlight < 0) return;
    --at.Y; --first.Y; --second.Y;
    surface.Draw_Line(clip, at, first, highlight);
    surface.Draw_Line(clip, at, second, highlight);
}
} // namespace

void GameExtensions::Units::ClearDeployMarkers() { deployMarkers.clear(); }

void YR::Display::Draw_Deploy_Corners(Tactical& view)
{
    Check_Deploy_Viewer();
    if (!LogicalSurface || deployMarkers.empty()) return;
#if defined(YR_X64_DX11)
    SidebarPanelScope markers(SidebarPanelScope::TacticalMarker);
#endif
    // Only the visible orders and their cancellation tails. Project each
    // distinct corner cell once even for a one-cell infantry deployment.
    for (auto it = deployMarkers.begin(); it != deployMarkers.end();) {
        const auto& marker = it->second;
        const int remaining = marker.Remaining(unsigned(Frame));
        if (!remaining || !Deploy_Still_Allied(it->first, marker)) {
            it = deployMarkers.erase(it);
            continue;
        }
        ++it;
        const int white = DSurface::Build_Hicolor_Pixel(216*remaining/10, 255*remaining/10, 255*remaining/10);
        const int cyan = DSurface::Build_Hicolor_Pixel(38*remaining/10, 223*remaining/10, 255*remaining/10);
        const int margin = int(marker.margin);
        marker.bounds.Draw(2*(ISO_TILE_PIXEL_W/4 + margin), 2*(ISO_TILE_PIXEL_H/4 + margin/2), 10,
            [&](int x, int y, LinkPixel& pixel) {
                const Cell corner(x, y);
                Point2D point;
                if (!Deploy_Visible(corner) || !view.Coord_To_Pixel(Map[corner].Center_Coord(), point)) return false;
                pixel = {point.X, point.Y};
                return true;
            }, [&](LinkPixel p, LinkPixel a, LinkPixel b) {
                Draw_Corner_Pair(*LogicalSurface, TacticalRect, p, a, b, cyan, white);
            });
    }
}

namespace {
bool Visible_Placement_Cell(Cell tile, Coord& center)
{
    if (!Deploy_Visible(tile)) return false;
    center = Map[tile].Center_Coord();
    return !Map.Is_Fogged(center);
}

// Check the actual list, including non-rectangular foundations. The origin
// must also be visible even if the custom shape leaves that cell empty.
// Nothing is submitted until every occupied cell has passed.
template<class Sample>
bool Visible_Foundation(const BuildingTypeClass& form, Cell at, const Coord& origin, Sample&& sample)
{
    for (auto* p = form.Occupy_List(true); p && *p != REFRESH_EOL; ++p) {
        Coord position = origin;
        if (*p != Cell(0, 0) && !Visible_Placement_Cell(at + *p, position)) return false;
        sample(p, position);
    }
    return true;
}

struct PlacementSight {
    Coord origin;
    bool tested = false, visible = false;

    // Local to one drawtrans call. A missing preview or direction asset
    // does not force a visibility pass and the two consumers share failures.
    bool Visible(const BuildingTypeClass& form, Cell at)
    {
        if (!tested) {
            tested = true;
            visible = Visible_Placement_Cell(at, origin) &&
                Visible_Foundation(form, at, origin, [](const Cell*, const Coord&) {});
        }
        return visible;
    }
};
} // namespace

void FUN_005F96B0(char* name,TheaterType theater);
void FUN_005F9710(char* name);
#include "game/extensions/range_paint.inc"
static void Draw_Form_Direction(Tactical& view,const BuildingTypeClass& form,Cell origin,PlacementSight& sight)
{
    if (!NormalDrawer || !Map.PendingObjectPtr || Map.PendingObjectPtr->RTTI!=RTTI_BUILDING) return;
    auto* job=static_cast<BuildingClass*>(Map.PendingObjectPtr);
    if (job->House!=PlayerPtr || !job->IsInLimbo || !GameExtensions::RuleViews::HasForms(job->Class)) return;
    const Cell center=origin+Cell((form.Width()-1)/2,(form.Height(false)-1)/2);
    if (!Map.In_Radar(center) || !Map.Is_Valid(center)) return;
    const auto art=GameExtensions::RuleViews::DirectionArt(job->Class,Map[center].Land_Type()==LAND_WATER,
        GameExtensions::Placing::CursorDirection());
    if (!art.shape || !sight.Visible(form,origin)) return;
    auto* image=static_cast<const ShapeSet*>(AresUI::Shape(art.shape));
    Point2D pixel;
    if (!image || image->Get_Count()<=0 || !view.Coord_To_Pixel(center == origin ? sight.origin : Map[center].Center_Coord(),pixel)) return;
    auto* drawer=*art.palette ? AresUI::Palette(art.palette,NormalDrawer) : NormalDrawer;
    Submit_Preview(*LogicalSurface, TacticalRect, *drawer, *image,
        {{pixel.X, pixel.Y}, (std::min)(art.frame, int(image->Get_Count())-1)},
        ShapeFlags_Type(SHAPE_WIN_REL|SHAPE_CENTER|SHAPE_NONZERO_ALPHA|SHAPE_TRANSLUCENT50));
}
static void Draw_Placement_Art(Tactical& view,const BuildingTypeClass& form,Cell origin,
    const GameExtensions::RuleViews::PlacementGrid& grid)
{
    if (grid.corners && form.Adjacent>=0 && form.Adjacent<MAP_CELL_W) {
        const int radius=form.Adjacent+1;
        const int color=DSurface::Build_Hicolor_Pixel(255,255,255);
        const PlacementCorners bounds{origin.X - radius, origin.Y - radius,
            form.Width() + 2*radius, form.Height(false) + 2*radius};
        bounds.Draw(ISO_TILE_PIXEL_W/2, ISO_TILE_PIXEL_H/2, 20,
            [&](int x, int y, LinkPixel& pixel) {
                Coord center;
                Point2D point;
                if (!Visible_Placement_Cell(Cell(x, y), center) || !view.Coord_To_Pixel(center, point)) return false;
                pixel = {point.X, point.Y};
                return true;
            }, [&](LinkPixel p, LinkPixel a, LinkPixel b) {
                Draw_Corner_Pair(*LogicalSurface, TacticalRect, p, a, b, color);
            });
    }
    if (const auto* art=GameExtensions::RuleViews::PreviewArt(&form))
        YR::Display::Draw_Cursor_Image(view, form, origin, *art);
}

// This is the player's cursor, independent of legality and sight on the
// rest of the footprint. No occupier, adjacency or hidden asset is sampled.
void YR::Display::Draw_Cursor_Image(Tactical& view, const BuildingTypeClass& form, Cell origin,
    const YR_PreviewV1& art)
{
    if (!NormalDrawer || !Map.Is_Valid(origin)) return;
    const auto* image=static_cast<const ShapeSet*>(AresUI::Shape(art.shape));
    int frame=0;
    if (!image) {
        // Get_Buildup_Data also sets the construction timing. A client-only
        // preview must never trigger that side effect.
        image=static_cast<const ShapeSet*>(form.BuildupData);
        if (!image && *form.BuildupFilename && Scen) {
            char file[MAX_PATH]{};
            std::snprintf(file,sizeof(file),"%s.SHP",static_cast<const char*>(form.BuildupFilename));
            FUN_005F96B0(file,Scen->Theater);
            image=static_cast<const ShapeSet*>(AresUI::Shape(file));
            if (!image) {
                FUN_005F9710(file);
                image=static_cast<const ShapeSet*>(AresUI::Shape(file));
            }
        }
        if (image) frame=(std::max)(0,int(image->Get_Count())/2-1);
        else image=static_cast<const ShapeSet*>(form.Get_Image_Data());
    }
    if (!image || image->Get_Count()<=0) return;
    if (art.frame>=0) frame=(std::min)(art.frame,int(image->Get_Count())-1);
    auto world=Map[origin].Center_Coord();
    world.Z+=art.z;
    Point2D pixel;
    if (!view.Coord_To_Pixel(world,pixel)) return;
    pixel.X+=art.x;
    pixel.Y+=art.y;
    ConvertClass* drawer=NormalDrawer;
    if (art.remap) {
        if (auto* pending=Map.PendingObjectPtr; pending && pending->RTTI==RTTI_BUILDING &&
            static_cast<BuildingClass*>(pending)->House)
            if (auto* own=pending->GetRemapColour()) drawer=own;
    } else if (*art.palette) drawer=AresUI::Palette(art.palette,NormalDrawer);
    const int alpha=art.alpha==75 ? SHAPE_TRANSLUCENT75 : art.alpha==50 ? SHAPE_TRANSLUCENT50 :
        art.alpha==25 ? SHAPE_TRANSLUCENT25 : 0;
    Submit_Preview(*LogicalSurface, TacticalRect, *drawer, *image, {{pixel.X, pixel.Y}, frame},
        ShapeFlags_Type(SHAPE_WIN_REL|SHAPE_CENTER|SHAPE_NONZERO_ALPHA|alpha));
}

namespace {
void Submit_Hub_Tile(Surface& target, const Rect& clip, LinkPixel center, int color)
{
    YR::ECS::HubOutline::Tile(center, [&](LinkPixel a, LinkPixel b) {
        target.Draw_Line(clip, Point2D(a.x, a.y), Point2D(b.x, b.y), color);
    });
}

bool Prepare_Hub(Tactical& camera, const BuildingTypeClass& form, Cell at, bool ghost, bool allowed, Point2D& center)
{
    Coord origin;
    if (!Visible_Placement_Cell(at, origin)) return false;
    const int width = form.Width(), height = form.Height(false);
    Coord world = origin;
    world.X += (width - 1)*128;
    world.Y += (height - 1)*128;
    if (!camera.Coord_To_Pixel(world, center)) return false;
    if (!ghost || !NormalDrawer)
        return Visible_Foundation(form, at, origin, [](const Cell*, const Coord&) {});

    YR::ECS::HubOutline outline;
    const Cell* suffix = nullptr;
    if (!Visible_Foundation(form, at, origin, [&](const Cell* offset, const Coord& position) {
        if (suffix) return;
        if (outline.count == outline.Prefix) {
            suffix = offset;
            return;
        }
        Point2D point = center;
        if ((width != 1 || height != 1 || *offset != Cell(0, 0)) &&
            !camera.Coord_To_Pixel(position, point)) return;
        outline.points[outline.count++] = {point.X, point.Y};
    })) return false;

    const auto* image = static_cast<const ShapeSet*>(form.BuildupData ? form.BuildupData : form.ImageData);
    if (image && image->Get_Count() > 0) {
        // Hub blueprints are local and have no spawned building to query yet.
        ConvertClass* drawer=NormalDrawer;
        if (PlayerPtr) {
            const int i=PlayerPtr->Scheme;
            const auto* custom=form.Palette;
            auto* ramp=custom && unsigned(i)<unsigned(custom->Count()) ? (*custom)[i] : nullptr;
            if ((!ramp || !ramp->Converter) && unsigned(i)<unsigned(ColorSchemes.Count())) ramp=ColorSchemes[i];
            if (ramp && ramp->Converter) drawer=ramp->Converter;
        }
        Submit_Preview(*LogicalSurface, TacticalRect, *drawer, *image,
            {{center.X, center.Y}, PlacementSprite::Buildup(bool(form.BuildupData), image->Get_Count())},
            ShapeFlags_Type(SHAPE_WIN_REL|SHAPE_CENTER|SHAPE_TRANSLUCENT50));
    }
    const int color = allowed ? DSurface::Build_Hicolor_Pixel(50,245,125) : DSurface::Build_Hicolor_Pixel(245,50,40);
    for (int i = 0; i < outline.count; ++i)
        Submit_Hub_Tile(*LogicalSurface, TacticalRect, outline.points[i], color);
    // Still inside this producer call. A large mod foundation needs no heap
    // buffer or hard cutoff. Its suffix was sight-checked before the sprite.
    for (auto* p = suffix; p && *p != REFRESH_EOL; ++p) {
        Point2D point;
        if (camera.Coord_To_Pixel(Map[at + *p].Center_Coord(), point))
            Submit_Hub_Tile(*LogicalSurface, TacticalRect, {point.X, point.Y}, color);
    }
    return true;
}

void Submit_Hub_Status(Surface& target, const Rect& clip, const YR::ECS::HubStatus& bar, ColorScheme* scheme)
{
    const int color = DSurface::Build_Hicolor_Pixel(50,245,125);
    const auto [x, y] = bar.at;
    const Rect frame(x-21, y-24, 42, 6);
    target.Fill_Rect(clip, frame, 0);
    target.Draw_Rect(clip, frame, color);
    if (bar.width) target.Fill_Rect(clip, Rect(x-20, y-23, bar.width, 4), color);
    if (!scheme || !BitFont::Instance || !BitText::Instance) return;
    wchar_t text[32]{};
    if (bar.blocked) wcscpy_s(text, L"\u7b49\u5f85\u7a7a\u95f4");
    else _snwprintf_s(text, 32, _TRUNCATE, L"%d:%02d", bar.seconds/60, bar.seconds%60);
    const Point2D point(x, y-38);
    Fancy_Text_Print_Wide(L"%ls", &target, &clip, &point, scheme, 0, TextPrintType(0x4618), text);
}
} // namespace

void YR::Display::Draw_Hub_Ghost(const BuildingTypeClass& form, const Cell& at, bool allowed)
{
    if (!TacticalMap || !LogicalSurface || !NormalDrawer) return;
    Point2D center;
    Prepare_Hub(*TacticalMap, form, at, true, allowed, center);
}

void YR::Display::Draw_Hub_Status(const BuildingTypeClass& form, const Cell& at, bool allowed,
    int64_t remaining, int total, const YR_UnitSpawnDisplayV1& style)
{
    Point2D center;
    if (!TacticalMap || !LogicalSurface || !PlayerPtr ||
        !Prepare_Hub(*TacticalMap, form, at, style.ghost != 0, allowed, center)) return;
    Submit_Hub_Status(*LogicalSurface, TacticalRect, {{center.X + style.offset_x, center.Y + style.offset_y},
        GameExtensions::Units::HubGeometry::Progress(remaining, total), int(remaining/15), !remaining && !allowed},
        unsigned(PlayerPtr->Scheme) < unsigned(ColorSchemes.Count()) ? ColorSchemes[PlayerPtr->Scheme] : nullptr);
}
static void Draw_Hub_Link(const Coord& host, const Coord& child, const YR_UnitSpawnDisplayV1& style)
{
    if (!TacticalMap || !LogicalSurface || (!style.line_base && !style.pulse)) return;
    Point2D from, to;
    if (!TacticalMap->Coord_To_Pixel(host, from) || !TacticalMap->Coord_To_Pixel(child, to)) return;
    YR::Display::SubmitHubLink({{from.X, from.Y}, {to.X, to.Y}, style.height, style.peak,
        style.thickness, bool(style.line_base), bool(style.pulse), unsigned(Frame)}, *LogicalSurface, TacticalRect);
}
static void Draw_Deploy_Cursor(Tactical& view,const ShapeSet* tiles)
{
	if (!MouseCursor) return;
	Point2D pixel=MouseCursor->Get_Mouse_Point();
#if defined(YR_X64_DX11)
	const auto input = YR::Display::Capture_Battlefield_Input_View();
	if (&view != TacticalMap || YR::Display::RenderContext::Changes() || !input.Contains(pixel.X, pixel.Y)) return;
	input.To_Render(pixel.X, pixel.Y);
#else
	if (!TacticalRect.Is_Point_Within(pixel)) return;
#endif
	if (GameExtensions::Units::planningHub) {
#if defined(YR_X64_DX11)
		YR::Display::SidebarPanelScope markers(YR::Display::SidebarPanelScope::TacticalMarker);
#endif
		GameExtensions::Units::PreviewHub(view.Pixel_To_Cell(pixel),YR::Display::Draw_Hub_Ghost);
		return;
	}
	const auto* object=GameExtensions::Units::DeploymentSelection(true);
	if (!object) return;
	const auto& unit=*static_cast<const UnitClass*>(object);
	if (!unit.House || !unit.House->Is_Player_Control()) return;
	const Cell center = view.Pixel_To_Cell(pixel);
	if (!unit.Class || !unit.Class->DeploysInto || unit.IsInLimbo || !unit.Strength ||
		!NormalDrawer || !Deploy_Visible(center)) return;
	if (auto* form = GameExtensions::Placing::Deployment(unit, center))
		Draw_Deploy_Site(view, unit, center, tiles, form, Deploy_Bounds(*form, center));
}
#endif

static inline int Draw_Super_Weapon_Timers(int index);

Rect TacticalDimensions(0,0,0,0);
void __fastcall SetNavCycleMode(int mode);
#include "filesystem.h"
#include "msanim.h"
Point2D Lerp(Point2D const & a, Point2D const & b, float t);


DynamicVectorClass<DirtyAreaStruct> Tactical::DirtyAreas;

Tactical::Selectable Tactical::SelectableObjects[Tactical::MAX_SELECTABLE_OBJECTS];

#if defined(YR_X64_DX11)
// One audience covers the entire hit list, including overflow storage.
// A presented gesture can legitimately span simulation ticks.
struct SelectableAudience {
    YR::ECS::BattleView viewer{};
    bool fog{}, revealed{};
    bool operator==(const SelectableAudience&) const noexcept = default;

    static bool Revealed() noexcept { return PlayerPtr && (PlayerPtr->IsVisionary || PlayerPtr->IsDefeated); }
    static SelectableAudience Read() noexcept
    {
        return {YR::Display::CurrentBattleView(), bool(Scen && Scen->Special.IsFogOfWar), Revealed()};
    }
};
namespace {
using HitBank = YR::Display::PointerHitList<SelectableAudience>;
Tactical::Selectable nextSelectables[Tactical::MAX_SELECTABLE_OBJECTS];
Tactical::Selectable flightSelectables[Tactical::MAX_SELECTABLE_OBJECTS];
HitBank bankA(Tactical::SelectableObjects), bankB(nextSelectables), bankC(flightSelectables);
HitBank* shown = &bankA;
HitBank* producing = &bankB;
HitBank* sealed = &bankC;
int pendingHits{}, sealedHits{};
unsigned selectablePass{};
bool recordingHits{};

// Promote before the next read or reuse. Copy or a queued flip alone is
// insufficient. A failed candidate cannot be promoted by a later ticket.
void Promote_Pointer_Image() noexcept
{
    if (!TacticalMap) return;
    const auto pixels = YR::Display::battleCapture.PresentedPixels();
    if (!pixels.world) return;
    if (!recordingHits && producing->image == pixels) {
        std::swap(shown, producing);
        TacticalMap->SelectableCount = std::exchange(pendingHits, 0);
        producing->image = {};
        sealed->image = {};
        sealedHits = 0;
    } else if (sealed->image == pixels) {
        std::swap(shown, sealed);
        TacticalMap->SelectableCount = std::exchange(sealedHits, 0);
        sealed->image = {};
    } else return;
    ++selectablePass;
}

void Retire_Pointer_Images() noexcept
{
    shown->Reset({});
    producing->Reset({});
    sealed->Reset({});
    pendingHits = sealedHits = 0;
    ++selectablePass;
}

Point2D Pointer_Origin(const Tactical& camera) noexcept
{
    return shown->image.world ? Point2D(shown->x, shown->y) : Point2D(camera.TacPixelX, camera.TacPixelY);
}
} // namespace
// Native code can synchronously enter another camera or detach an earlier
// candidate inside a read-only extension filter. Reject the entire pick
// before accessing any borrowed object or following a cell's Next link.
static bool Selectable_Fogged(const ObjectClass& object);
namespace {
struct PointerQuery {
    const CellClass* resolved{};
    bool borrowed{}, interrupted{};
    YR::View::PointerSight winner{};
};
}
namespace YR::Display {
static bool Hidden_Pointer_Building(const TechnoClass* actor) noexcept
{
    return actor && actor->RTTI == RTTI_BUILDING &&
        static_cast<const BuildingClass*>(actor)->TranslucencyLevel == 15;
}

PointerSubject::PointerSubject(const ObjectClass* object) noexcept
    : actor(object && object->Is_Techno() ? static_cast<const TechnoClass*>(object) : nullptr),
      owner(actor ? actor->House : nullptr), position(actor ? actor->PositionCoord : COORD_NONE),
      cloak(actor ? actor->Cloak : UNCLOAKED), owned(actor && actor->IsOwnedByPlayer),
      hiddenBuilding(Hidden_Pointer_Building(actor)) {}

bool PointerSubject::Current() const noexcept
{
    return !actor || (actor->IsActive && !actor->IsInLimbo &&
        actor->House == owner && actor->PositionCoord == position && actor->Cloak == cloak &&
        actor->IsOwnedByPlayer == owned && Hidden_Pointer_Building(actor) == hiddenBuilding &&
        !Selectable_Fogged(*actor));
}
} // namespace YR::Display
namespace {
using YR::Display::PointerSubject;
struct PointerFilter final {
    static inline thread_local PointerFilter* active{};
    const YR::Display::EffectFrame frame = YR::Display::EffectFrame::Capture(YR::Display::CurrentBattleView());
    const std::uint64_t sequence = TargetTracker.RegistrationSequence();
    const int live = TargetTracker.Count();
    const unsigned layers = YR::Display::displayLayerRevision;
    const YR::Display::BattleCapture::InputStamp input = YR::Display::battleCapture.Input();
    const bool revealed = SelectableAudience::Revealed();
    const HouseClass* viewer = PlayerPtr;
    const unsigned pass = selectablePass;
    const YR::Display::BattleCapture::Stamp pixels = YR::Display::battleCapture.PresentedPixels();
    bool detached{};

    PointerFilter() noexcept { active = this; }
    ~PointerFilter() { active = nullptr; }
    PointerFilter(const PointerFilter&) = delete;
    bool Current(const Tactical* camera) const noexcept
    {
        return !detached && camera == TacticalMap && viewer == PlayerPtr && pass == selectablePass &&
            pixels == YR::Display::battleCapture.PresentedPixels() &&
            layers == YR::Display::displayLayerRevision &&
            input == YR::Display::battleCapture.Input() &&
            sequence == TargetTracker.RegistrationSequence() && live == TargetTracker.Count() &&
            frame.Current() && revealed == SelectableAudience::Revealed();
    }
};
}
static bool Selectable_View_Current() noexcept
{
    if (PointerFilter::active || YR::Display::RenderContext::Changes()) return false;
    Promote_Pointer_Image();
    const auto& scene = YR::Display::battleCapture;
    if (!scene.InputReady() || shown->full) return false;
    if (shown->image.world) {
        if (shown->image != scene.PresentedPixels()) return false;
    } else if (producing->image.world || scene.OwnsPrimary()) {
        // The first scene has no previous list, even for a cell fallback.
        return false;
    }
    return !shown->audience.viewer.world || shown->audience == SelectableAudience::Read();
}

// Use the same live sight plane as Draw_Objects. A pointer may still be
// over the last exposed pixel when a unit has just entered fog. Call
// only after the native pixel/range test, never as a pass over the list.
static bool Selectable_Fogged(const ObjectClass& object)
{
    if (!Scen || !Scen->Special.IsFogOfWar) return false;
    if (object.Is_Foot()) return Map.Is_Fogged(object.PositionCoord);
    return object.RTTI == RTTI_BUILDING && YR::ECS::HiddenBuilding(
        static_cast<const BuildingClass&>(object).IsFogged, true, YR::Display::CurrentBattleView());
}

YR::ECS::PlanHits* YR::Display::Preparing_Plan_Hits() noexcept
{
    return recordingHits && producing->image.world && !RenderContext::Changes() ? &producing->plans : nullptr;
}

bool YR::Display::Presented_Plan_Hits(const ECS::PlanHits*& hits) noexcept
{
    hits = nullptr;
    if (!Selectable_View_Current()) return false;
    if (shown->image.world) hits = &shown->plans;
    return true;
}

bool YR::Display::Visit_Presented_Technos(void* state, bool (*collect)(void*, TechnoClass*))
{
    if (!TacticalMap || !Selectable_View_Current()) return false;
    const auto* camera = TacticalMap;
    const int count = camera->SelectableCount;
    const PointerFilter lease;
    for (int i = 0; i < count; ++i) {
        auto* object = shown->At(i).Object;
        if (!object || !object->Is_Techno() || Selectable_Fogged(*object)) continue;
        auto* item = static_cast<TechnoClass*>(object);
        if (!item->IsActive || item->IsInLimbo) continue;
        const PointerSubject subject(item);
        // A filter may run extension code or pump a presentation. Check the
        // registration before touching the candidate again or reading i+1.
        if (!collect(state, item) || !lease.Current(camera) || !subject.Current()) return false;
    }
    return true;
}

YR::Display::PointerFrame::PointerFrame(BattleCapture::Stamp source) noexcept
{
    if (recordingHits || RenderContext::Changes() || !TacticalMap || !source.world ||
        battleCapture.Read() != source || PointerFilter::active) return;
    Promote_Pointer_Image();
    // Keep the completed list until its own Present returns. Never copy
    // selectable objects or let the producer overwrite a visible list.
    const auto flight = battleCapture.InFlightPixels();
    if (flight.world && flight == producing->image) {
        std::swap(producing, sealed);
        sealedHits = pendingHits;
    } else if (!flight.world || flight != sealed->image) {
        sealed->image = {};
        sealedHits = 0;
    }
    image = source;
    owns = recordingHits = true;
    pendingHits = 0;
    producing->Reset(SelectableAudience::Read(), image, TacticalMap->TacPixelX, TacticalMap->TacPixelY);
}

YR::Display::PointerFrame::~PointerFrame()
{
    if (!owns) return;
    recordingHits = false;
    if (!TacticalMap || producing->full || producing->image != image || battleCapture.Read() != image ||
        producing->x != TacticalMap->TacPixelX || producing->y != TacticalMap->TacPixelY ||
        producing->audience != SelectableAudience::Read()) {
        producing->image = {};
        pendingHits = 0;
    }
}
#endif

static inline Tactical::Selectable & Selectable_At(int index)
{
#if defined(YR_X64_DX11)
	return shown->At(index);
#else
	return Tactical::SelectableObjects[index];
#endif
}

DynamicVectorClass<ShadowControlClass *> Tactical::ShadowControls;

static double PixelsPerLepton;
static double ZPixelsPerLepton = fastmath::sin(RAD_60) * (PixelsPerLepton = 60.0 / CELL_LEPTON_DIAG);
static double ZLeptonsPerPixel = CELL_LEPTON_DIAG / (fastmath::sin(RAD_60) * 60.0);

// SYNTHETIC: GAMEMD 0x006D1A60 SYMBOL
// _$E245

// SYNTHETIC: GAMEMD 0x006D1AA0 SYMBOL
// _$E242

// SYNTHETIC: GAMEMD 0x006D1B00 SYMBOL
// _$E248

// SYNTHETIC: GAMEMD 0x006D1B10 SYMBOL
// _$E254

// SYNTHETIC: GAMEMD 0x006D1B50 SYMBOL
// _$E251

// SYNTHETIC: GAMEMD 0x006D1BB0 SYMBOL
// _$E257

// SYNTHETIC: GAMEMD 0x006D1BF0 SYMBOL
// _$E260

// FUNCTION: GAMEMD 0x006D1C20
Tactical::Tactical(void) :
	LastAIFrame(-1),
	Flags(false, false),
	TacPixelX(0),
	TacPixelY(0),
	LastTacPixelX(0),
	LastTacPixelY(0),
	ZoomFactor(1.0),
	SelectableCount(0),
	MoveFrom(COORD_NONE),
	MoveTo(COORD_NONE),
	MoveSpeed(0),
	MoveFactor(0),
	CellRedrawCount(0),
	TacticalCoord(0,0),
	LastTacticalCoord(0,0),
	DesiredTacticalCoord(0,0),
	IsFirstRender(true),
	IsToRedraw(false),
	UnusedBool(false),
	VisibleCellRect(RECT_NONE),
	RubberBandStart(0,0),
	RubberBandEnd(0,0),
	WaypointAnimCounter(0),
	WaypointAnimTimer()
{
	for (int i = 0; i < ARRAY_SIZE(CellRedraw); i++) {
		CellRedraw[i] = NULL;
	}

	ScreenText[0] = '\0';
	EndGameGraphicsFrame = -1;

	CoordToPixelMatrix.Make_Identity();
	CoordToPixelMatrix.Rotate_X(RAD_60);
	CoordToPixelMatrix.Rotate_Z(RAD_45);
	CoordToPixelMatrix.Scale(60.0f / (float)CELL_LEPTON_DIAG);

	float x_scale = 8.5334f;
	float y_scale = 4.2667f;
	PixelToCoordMatrix.Set(
		 y_scale, x_scale, 0.0f, 0.0f,
		-y_scale, x_scale, 0.0f, 0.0f,
		 0.0f,    0.0f,    1.0f, 0.0f);

#if defined(YR_X64_DX11)
	YR::Display::groundView.ForgetCamera();
	Retire_Pointer_Images();
#endif
	TacticalMap = this;
}

// FUNCTION: GAMEMD 0x006D1E30
Tactical::Tactical(const NoInitClass &x) :
	BASECLASS(x)
{
}

// FUNCTION: GAMEMD 0x006D1E80
Tactical::~Tactical(void)
{
#if defined(YR_X64_DX11)
	YR::ECS::InvalidateBuildingView();
	YR::Display::groundView.ForgetCamera();
	if (YR::ECS::mobileProjection) YR::ECS::mobileProjection->Retire();
	Retire_Pointer_Images();
	bankA.overflow = std::vector<Selectable>();
	bankB.overflow = std::vector<Selectable>();
	bankC.overflow = std::vector<Selectable>();
	bankA.plans = {};
	bankB.plans = {};
	bankC.plans = {};
#endif
	TacticalMap = NULL;
}

// FUNCTION: GAMEMD 0x006D1EB0
Point2D Tactical::Rectangular_To_Isometric(Point2D point)
{
	Point2D iso;
	iso.X = point.X * 60 / 2;
	iso.Y = point.X * 30 / 2;
	iso.X += point.Y * 60 / -2;
	iso.Y += point.Y * 30 / 2;
	return(iso);
}

// The absolute projection is independent of the camera object. A link
// carries its own camera translation and can cross both viewport edges.
static Point2D World_Pixel_Absolute(Coord const& coord)
{
	Point2D pixel = Tactical::Rectangular_To_Isometric(Point2D(coord.X, coord.Y));
	pixel.X /= 256;
	pixel.Y /= 256;
	pixel.Y -= Tactical::Z_Lepton_To_Pixel(coord.Z);
	return pixel;
}

// FUNCTION: GAMEMD 0x006D1F10
Point2D Tactical::Coord_To_Pixel_Absolute(Coord const & coord)
{
	return World_Pixel_Absolute(coord);
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
void YR::Display::SubmitMindLink(const ECS::MindLink& link, DSurface& target, const Rect& clip)
{
    const RGBClass base(link.color.r, link.color.g, link.color.b), white(255, 255, 255);
    const int pixel = DSurface::Build_Hicolor_Pixel(link.color.r, link.color.g, link.color.b);
    link.Draw([&](ECS::LinkPosition world) {
        const auto p = World_Pixel_Absolute(Coord(world.x, world.y, world.z));
        return ECS::LinkPixel{p.X - link.cameraX, p.Y - link.cameraY + clip.Y};
    }, [&](ECS::LinkPixel from, ECS::LinkPixel to) {
        target.Fill_Rect(Intersect(clip, Rect(from.x - 2, from.y - 2, 3, 3)), pixel);
        target.Fill_Rect(Intersect(clip, Rect(to.x - 2, to.y - 2, 3, 3)), pixel);
    }, [&](ECS::LinkPixel from, ECS::LinkPixel to, unsigned phase) {
        Point2D a(from.x, from.y), b(to.x, to.y);
        if (!Clip_Line_To_Rect(a, b, clip)) return;
        auto color = base;
        if (phase && phase <= 248) color.Adjust(phase, white);
        target.Draw_Line(a, b, DSurface::Build_Hicolor_Pixel(color));
    });
}

void YR::Display::SubmitHubLink(const ECS::HubLink& link, Surface& target, const Rect& clip)
{
    const int line = DSurface::Build_Hicolor_Pixel(30, 120, 75);
    const int pulse = DSurface::Build_Hicolor_Pixel(200, 255, 225);
    link.Draw([&](ECS::LinkPixel from, ECS::LinkPixel to, bool bright) {
        target.Draw_Line(clip, Point2D(from.x, from.y), Point2D(to.x, to.y), bright ? pulse : line);
    });
}

void YR::Display::SubmitAirstrikeLink(const ECS::AirstrikeLink& link, DSurface& target, const Rect& clip)
{
    RGBClass color(link.color.r, link.color.g, link.color.b);
    const int pixel = link.tinted ? DSurface::Build_Hicolor_Pixel(link.color.r, link.color.g, link.color.b)
                                  : DSurface::Build_Hicolor_Pixel(255, 0, 0);
    link.Draw([&](ECS::LinkPixel from, ECS::LinkPixel to) {
        target.Draw_Line(Point2D(from.x, from.y), Point2D(to.x, to.y), pixel);
    }, [&](ECS::LinkPixel from, ECS::LinkPixel to, int alpha) {
        Point2D a(from.x, from.y), b(to.x, to.y);
        target.Draw_Trail_Line(clip, a, b, color, alpha, link.depth, link.depth);
    });
}
#endif

// FUNCTION: GAMEMD 0x006D1FE0
Point2D Tactical::Coord_To_Pixel_Absolute(Point2D const & point)
{
	Point2D pixel = Rectangular_To_Isometric(point);
	pixel.X /= 256;
	pixel.Y /= 256;
	return(pixel);
}

// FUNCTION: GAMEMD 0x006D2070
Point2D Tactical::Pixel_To_Lepton(Point2D const & pixel)
{
	Vector3 vector(pixel.X, pixel.Y, 0.0);
	vector = PixelToCoordMatrix * vector;
	return(Point2D(vector.X, vector.Y));
}

// FUNCTION: GAMEMD 0x006D20E0
int Tactical::Z_Lepton_To_Pixel(LEPTON lepton)
{
	int fudge = 0;
	if (lepton >= 728) {
		fudge = 1;
	}
	return(int(lepton * ZPixelsPerLepton + fudge + 0.5));
}

// FUNCTION: GAMEMD 0x006D2120
LEPTON Tactical::Pixel_To_Z_Lepton(int pixel)
{
	return(LEPTON(ZLeptonsPerPixel * (pixel - 0.5)));
}

// FUNCTION: GAMEMD 0x006D2140
bool Tactical::Coord_To_Pixel(Coord const & coord, Point2D & pixel)
{
	pixel = Coord_To_Pixel_Absolute(coord);
	pixel.TPoint2D<int>::operator-=(Point2D(TacPixelX, TacPixelY));

	if (pixel.X < -360) {
		return(false);
	}

	if (pixel.X > TacticalDimensions.Width + 360) {
		return(false);
	}

	if (pixel.Y < -180) {
		return(false);
	}

	if (pixel.Y > TacticalDimensions.Height + 180) {
		return(false);
	}

	return(true);
}

// FUNCTION: GAMEMD 0x006D2280
Coord Tactical::Pixel_To_Coord(Point2D const & pixel)
{
	if (pixel.X < TacticalDimensions.Width && pixel.Y < TacticalDimensions.Height + TacticalDimensions.Y) {
		Point2D lepton = Pixel_To_Lepton(pixel + Point2D(TacPixelX, TacPixelY));
		return(Coord(lepton.X, lepton.Y, 0));
	}

	return(COORD_NONE);
}

// FUNCTION: GAMEMD 0x006D2360
Coord Tactical::Pixel_To_Coord_Absolute(Point2D const & pixel)
{
	if (pixel.X < TacticalDimensions.Width && pixel.Y < TacticalDimensions.Height) {
		Point2D lepton = Pixel_To_Lepton(pixel);
		return(Coord(lepton.X, lepton.Y, 0));
	}

	return(COORD_NONE);
}

// FUNCTION: GAMEMD 0x006D2420
void Tactical::Setup_Trigger_Scroll(Coord const & coord, int speed)
{
	static float _speeds[SCROLL_SPEED_COUNT] = {
		0.0015f,
		0.0030f,
		0.0075f,
		0.0300f,
		0.0600f
	};

	MoveFactor = 0;
	MoveSpeed = _speeds[speed];

	Point2D to;
	Coord_To_Pixel(coord, to);
	to.X += TacPixelX;
	to.Y += TacPixelY;
	MoveTo = to;
	MoveFrom = TacticalCoord;
}

// FUNCTION: GAMEMD 0x006D2540
void Tactical::AI(void)
{
	bool coordchanged = false;

	if (Session.Play) {
		return;
	}

	if (LastAIFrame != Frame) {
		if (ScenarioActive) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (MoveTo != Point2D(0, 0) && MoveSpeed != 0) {
#else
			if (MoveTo != COORD_NONE && MoveSpeed != 0) {
#endif
				MoveFactor += MoveSpeed;
				if (MoveFactor > 1.0) {
					MoveFactor = 1.0;
				}

				Point2D move = Lerp(MoveFrom, MoveTo, MoveFactor);

				if (MoveFactor >= 1.0) {
					MoveTo = Point2D(0,0);
					MoveFrom = Point2D(0,0);
					MoveSpeed = 0;
					MoveFactor = 0;
				}

				Set_Tactical_Position(move);
				coordchanged = true;
			}
		}

		if (WaypointAnimTimer == 0) {
			WaypointAnimTimer = Rule->WaypointAnimationSpeed;
			WaypointAnimCounter++;
		}
	}

	LastAIFrame = Frame;

	if (DesiredTacticalCoord != TacticalCoord && !coordchanged) {
		Set_Tactical_Position(DesiredTacticalCoord);
	}
}

// FUNCTION: GAMEMD 0x006D2790
void Tactical::Register_Dirty_Area(Rect area, bool refresh_shroud)
{
#if defined(YR_X64_DX11)
	if (auto* inbox = YR::Display::TerrainInbox::Current()) {
		inbox->Register(YR::Display::Terrain_Stamp(*this), area, refresh_shroud);
		return;
	}
	if (YR::ECS::SimulationConfigured()) {
		int count = DirtyAreas.Count();
		const bool merged = YR::Display::MergeTerrainArea(DirtyAreas, count, area, refresh_shroud);
		if (count != DirtyAreas.Count()) DirtyAreas.Set_Active(count);
		if (!merged && !DirtyAreas.Add(DirtyAreaStruct(area, refresh_shroud)))
			YR::ECS::groundAudience.Invalidate();
		return;
	}
#endif
	int best_index = -1;
	int best = 0x7FFFFFFF;

	for (int i = 0; i < DirtyAreas.Count(); i++) {
		Rect rect = DirtyAreas[i].Area;
		Rect inter = Intersect(rect, area);
		Rect whole = Union(rect, area);

		if (inter.Is_Valid()) {
			if (inter == area) {
				if (!refresh_shroud || DirtyAreas[i].IsToRefreshShroud) {
					return;
				}
			} else if (inter == rect) {
				if (refresh_shroud || !DirtyAreas[i].IsToRefreshShroud) {
					DirtyAreas.Delete_Index(i);
					i--;
				}
			} else {
				int size = whole.Size();
				if (size < (rect.Size() + area.Size()) && size < best) {
					best = size;
					best_index = i;
				}
			}
		}
	}

	if (best_index == -1) {
		DirtyAreas.Add(DirtyAreaStruct(area, refresh_shroud));
	} else {
		DirtyAreas[best_index] = DirtyAreaStruct(Union(area, DirtyAreas[best_index].Area), refresh_shroud || DirtyAreas[best_index].IsToRefreshShroud);
	}
}

// FUNCTION: GAMEMD 0x006D2B50
void Tactical_noop(int, int, int, int)
{
}

#if defined(YR_X64_DX11)
namespace {
using YR::Display::TerrainWork;
using GroundPan = YR::Display::TerrainPan<Rect>;

using YR::Display::Terrain_Stamp;
using YR::Display::Mask_Origin;
using YR::Display::Tile_Area;

template<bool Mask>
auto Cell_Area(Tactical& map, int i)
{
	const auto id = map.CellRedraw[i]->Fetch_CellID();
	const auto* plan = TerrainWork::Current(TacticalRect);
	if (plan && plan->Camera(map.TacPixelX, map.TacPixelY)) {
		if (const auto* found = plan->FindCell(i, id.X, id.Y)) {
			if constexpr (Mask) return Point2D(found->maskX, found->maskY);
			else return found->tile;
		}
	}
	if constexpr (Mask) return Mask_Origin(map, id);
	else return Tile_Area(map, id);
}

struct GroundPatch { Rect area; int ordinal; };

GroundPatch Ground_Patch(int i)
{
	const auto& area = Tactical::DirtyAreas[i].Area;
	if (const auto* plan = TerrainWork::Current(TacticalRect)) {
		if (const auto* found = plan->Find(i, area, false)) return {found->world, i};
	}
	return {TerrainWork::World(area, TacticalRect), -1};
}

Rect Ground_Damage(int i)
{
	return Ground_Patch(i).area;
}
}

static void Draw_Ground_Tiles(Tactical&, const Rect&, const Rect&, int);
static void Draw_Ground_Shadows(Tactical&, const Rect&, const Rect&, int);
static void Draw_Ground_Overlays(Tactical&, const Rect&, int);
#endif

// FUNCTION: GAMEMD 0x006D2B60
void Tactical::Wipe_Depth(bool fullredraw, int xoff, int yoff, Rect const & cliprect)
{
	if (!fullredraw && DirtyAreas.Count()) {
		for (int i = DirtyAreas.Count() - 1; i >= 0; i--) {
#if defined(YR_X64_DX11)
			const auto* plan = TerrainWork::Current(TacticalRect);
			const auto& live = DirtyAreas[i].Area;
			const auto* hit = plan && plan->Delta(xoff, yoff) ? plan->Find(i, live, true) : nullptr;
			const Rect redraw = hit ? hit->local : TerrainWork::Shift(live, TacticalRect, xoff, yoff);
#else
			Rect redraw = DirtyAreas[i].Area;
			redraw += Point2D(xoff, yoff);
			redraw = Intersect(TacticalRect - TacticalRect.TopLeft, redraw);
#endif
			DirtyAreas[i].Area = redraw;

			if (!redraw.Is_Valid()) {
				DirtyAreas.Delete_Index(i);
			} else {
#if defined(YR_X64_DX11)
				// Read old color and depth dependencies before clearing their Z samples.
				YR::Display::SpriteAccessScope access(TileSurface, redraw + TacticalRect.Top_Left());
#endif
				DepthBuffer->Update(redraw);
			}
		}
	}

	if (CellRedrawCount > 0 && !fullredraw) {
		for (int i = 0; i < CellRedrawCount; i++) {
#if defined(YR_X64_DX11)
			Point2D at = Cell_Area<true>(*this, i);
#else
			Coord coord = CellRedraw[i]->Cell_Coord();
			coord.Z = 0;
			Point2D pixel;
			Coord_To_Pixel(coord, pixel);
			Point2D at = TacticalRect.TopLeft + (pixel + Point2D(-30, -15));
#endif

			if (MainWindow) {
				CellRedraw[i]->Wipe_Depth(at, cliprect);
			}
		}
	}
}

// FUNCTION: GAMEMD 0x006D2DE0
void Tactical::Render_Tiles(Rect const & xpanrect, Rect const & ypanrect, bool fullredraw)
{
#if defined(YR_X64_DX11)
	YR::Display::TerrainBatchScope terrain(LogicalSurface);
	// CellClass draws its smudge immediately after the tile and its extra.
	// Keep both capture paths open so the next tile can cover either one.
	YR::Display::SpriteBatchScope smudges(LogicalSurface);
#endif
	if (fullredraw) {
		Draw_Tiles(TacticalRect, TacticalRect);
	} else {
		if (xpanrect.Is_Valid()) {
			Draw_Tiles(xpanrect, xpanrect);
		}
		if (ypanrect.Is_Valid()) {
			Draw_Tiles(ypanrect, ypanrect);
		}
	}

	if (CellRedrawCount > 0 && !fullredraw) {
		for (int i = 0; i < CellRedrawCount; i++) {
#if defined(YR_X64_DX11)
			Rect rect = Cell_Area<false>(*this, i);
#else
			Coord coord = Coord_Whole(Coord(CellRedraw[i]->Fetch_CellID()));
			Point2D pixel;
			Coord_To_Pixel(coord, pixel);
			Rect rect;
			(Point2D &)rect = Point2D(pixel.X - 30, pixel.Y);
			((Point2D *)&rect)[1] = Point2D(60, 30);
			rect.Y += TacticalRect.Y;
#endif

			Rect inter = Intersect(TacticalRect, rect);

			if (inter.Is_Valid()) {
				Draw_Tiles(CellRedraw[i]->Fetch_CellID(), rect);
			}
		}
	}

	if (DirtyAreas.Count() && !fullredraw) {
		for (int j = DirtyAreas.Count() - 1; j >= 0; j--) {
#if defined(YR_X64_DX11)
			const auto [redraw, ordinal] = Ground_Patch(j);
			if (redraw.Is_Valid()) Draw_Ground_Tiles(*this, redraw, redraw, ordinal);
#else
			Rect redraw = DirtyAreas[j].Area;
			redraw.Y += TacticalRect.Y;
			redraw = Intersect(TacticalRect, redraw);
			if (redraw.Is_Valid()) Draw_Tiles(redraw, redraw);
#endif
		}
	}
}

// FUNCTION: GAMEMD 0x006D3040
void Tactical::Render_Tile_Shadows(Rect const & xpanrect, Rect const & ypanrect, bool fullredraw)
{
#if defined(YR_X64_DX11)
	YR::Display::SpriteBatchScope sprites(TileSurface);
#endif
	// Redraw the view or the strips exposed by panning.
	if (fullredraw) {
		Draw_Tile_Shadows(TacticalRect, TacticalRect);
	} else {
		if (xpanrect.Is_Valid()) {
			Draw_Tile_Shadows(xpanrect, xpanrect);
		}
		if (ypanrect.Is_Valid()) {
			Draw_Tile_Shadows(ypanrect, ypanrect);
		}
	}

	// Refresh cells flagged for redraw.
	if (CellRedrawCount > 0 && !fullredraw) {
		for (int i = 0; i < CellRedrawCount; i++) {
#if defined(YR_X64_DX11)
			Rect rect = Cell_Area<false>(*this, i);
#else
			Coord coord = Coord_Whole(Coord(CellRedraw[i]->Fetch_CellID()));
			Point2D pixel;
			Coord_To_Pixel(coord, pixel);

			Rect rect;
			(Point2D &)rect = Point2D(pixel.X - ISO_TILE_PIXEL_W / 2, pixel.Y);
			((Point2D *)&rect)[1] = Point2D(ISO_TILE_PIXEL_W, ISO_TILE_PIXEL_H);
			rect.Y += TacticalRect.Y;
#endif

			Rect inter = Intersect(TacticalRect, rect);

			if (inter.Is_Valid()) {
				Draw_Tile_Shadows(inter, inter);
			}
		}
	}

	// Refresh registered dirty areas.
	if (DirtyAreas.Count()) {
		for (int j = DirtyAreas.Count() - 1; j >= 0; j--) {
#if defined(YR_X64_DX11)
			const auto [redraw, ordinal] = Ground_Patch(j);
			if (redraw.Is_Valid()) Draw_Ground_Shadows(*this, redraw, redraw, ordinal);
#else
			Rect redraw = DirtyAreas[j].Area;
			redraw.Y += TacticalRect.Y;
			redraw = Intersect(TacticalRect, redraw);
			if (redraw.Is_Valid()) Draw_Tile_Shadows(redraw, redraw);
#endif
		}
	}
}

// FUNCTION: GAMEMD 0x006D3290
void Tactical::Render_Overlays(Rect const & xpanrect, Rect const & ypanrect, bool fullredraw)
{
#if defined(YR_X64_DX11)
	FrameCost::ReplayScope replay(FrameCost::OverlayReplay);
	YR::Display::SpriteBatchScope sprites(TileSurface);
#endif
	if (fullredraw) {
		Draw_Overlays(TacticalRect);
#if defined(YR_X64_DX11)
		// Just like Render_Tiles, don't resubmit dirty subrectangles after a full pass.
		return;
#endif
	} else {
		if (xpanrect.Is_Valid()) {
			Draw_Overlays(xpanrect);
		}
		if (ypanrect.Is_Valid()) {
			Draw_Overlays(ypanrect);
		}
	}

	if (CellRedrawCount > 0 && !fullredraw) {
		for (int i = 0; i < CellRedrawCount; i++) {
#if defined(YR_X64_DX11)
			Rect rect2 = Cell_Area<false>(*this, i);
#else
			Coord coord = Coord_Whole(Coord(CellRedraw[i]->Fetch_CellID()));
			Point2D pixel;
			Coord_To_Pixel(coord, pixel);

			Rect rect;
			rect.X = pixel.X - 30;
			rect.Width = 60;
			rect.Height = 30;
			rect.Y = pixel.Y;
			Rect rect2 = rect;
			rect2.Y += TacticalRect.Y;
#endif

			Draw_Overlays(rect2);
		}
	}

	if (DirtyAreas.Count()) {
		for (int i = DirtyAreas.Count() - 1; i >= 0; i--) {
#if defined(YR_X64_DX11)
			const auto [redraw, ordinal] = Ground_Patch(i);
			if (redraw.Is_Valid()) Draw_Ground_Overlays(*this, redraw, ordinal);
#else
			Rect redraw = DirtyAreas[i].Area;
			redraw.Y += TacticalRect.Y;
			redraw = Intersect(TacticalRect, redraw);
			if (redraw.Is_Valid()) Draw_Overlays(redraw);
#endif
		}
	}
}

// FUNCTION: GAMEMD 0x006D3470
void Tactical::Render_Fogged_Objects(Rect const & xpanrect, Rect const & ypanrect, bool fullredraw)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!LogicalSurface || !MainWindow || !Scen || !Scen->Special.IsFogOfWar || Debug_Map ||
		YR::Spawn::Replay::drawingFullMap || !FoggedObjectClass::FoggedObjectIndex.Count()) return;
	const Rect viewport = Intersect(TacticalRect, LogicalSurface->Get_Rect());
	if (!viewport.Is_Valid()) return;
	// Keep the original clip order, including dirty areas after a full redraw.
	static thread_local YR::Display::GroundRedraw<Rect> batch;
	const bool nested = batch.Active();
	auto draw = [&](const Rect& area) {
		if (nested) return Draw_Fogged_Objects(area);
		const Rect clip = Intersect(viewport, area);
		if (clip.Is_Valid()) batch.Add(clip);
	};
#else
	auto draw = [&](const Rect& area) { Draw_Fogged_Objects(area); };
#endif
#if defined(YR_X64_DX11)
	YR::Display::SpriteBatchScope sprites(TileSurface);
#endif
	if (fullredraw) {
		draw(TacticalRect);
	} else {
		if (xpanrect.Is_Valid()) {
			draw(xpanrect);
		}
		if (ypanrect.Is_Valid()) {
			draw(ypanrect);
		}
	}

	if (CellRedrawCount > 0 && !fullredraw) {
		for (int i = 0; i < CellRedrawCount; i++) {
#if defined(YR_X64_DX11)
			Rect rect2 = Cell_Area<false>(*this, i);
#else
			Coord coord = Coord_Whole(Coord(CellRedraw[i]->Fetch_CellID()));
			Point2D pixel;
			Coord_To_Pixel(coord, pixel);

			Rect rect;
			rect.X = pixel.X - 30;
			rect.Width = 60;
			rect.Height = 30;
			rect.Y = pixel.Y;
			Rect rect2 = rect;
			rect2.Y += TacticalRect.Y;
#endif

			draw(rect2);
		}
	}

	if (DirtyAreas.Count()) {
		for (int i = DirtyAreas.Count() - 1; i >= 0; i--) {
#if defined(YR_X64_DX11)
			Rect redraw = Ground_Damage(i);
#else
			Rect redraw = DirtyAreas[i].Area;
			redraw.Y += TacticalRect.Y;
			redraw = Intersect(TacticalRect, redraw);
#endif

			if (redraw.Is_Valid()) {
				draw(redraw);
			}
		}
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!nested) YR::Display::Draw_Fogged_Batch(batch);
#endif
}

// FUNCTION: GAMEMD 0x006D3660
void Tactical::Render_Shroud(Rect const & xpanrect, Rect const & ypanrect, Rect const & cliprect, bool fullredraw)
{
#if defined(YR_X64_DX11)
	auto *lights = AlphaBuffer && AlphaShapes.Count() ? Raster::Active_Shroud_Mask(*AlphaBuffer) : nullptr;
	auto draw_area = [&](Rect const & area) {
		if (lights) YR::Display::Capture_Lit_Shroud(*this, *lights, area);
		else Draw_Shroud(area);
	};
#endif
	if (CellRedrawCount > 0 && !fullredraw) {
		for (int i = 0; i < CellRedrawCount; i++) {
#if defined(YR_X64_DX11)
			Point2D pixel = Cell_Area<true>(*this, i);
#else
			Coord coord = CellRedraw[i]->Cell_Coord();
			coord.Z = 0;
			Point2D raw;
			Coord_To_Pixel(coord, raw);
			Point2D pixel = raw - Point2D(30, 15) + TacticalRect.TopLeft;
#endif

			if (MainWindow) {
				CellRedraw[i]->Draw_Shroud_And_Fog(pixel, cliprect);
			}
#if defined(YR_X64_DX11)
			if (lights) {
				YR::Display::Capture_Lit_Shroud(*this, *lights, cliprect, &pixel);
				continue;
			}
#endif
			AlphaShapeClass::Draw_In_Area(pixel, cliprect);
		}
	} else if (fullredraw) {
#if defined(YR_X64_DX11)
		draw_area(TacticalRect);
#else
		Draw_Shroud(TacticalRect);
#endif
	}

	if (xpanrect.Is_Valid() && !fullredraw) {
#if defined(YR_X64_DX11)
		draw_area(xpanrect);
#else
		Draw_Shroud(xpanrect);
#endif
	}
	if (ypanrect.Is_Valid() && !fullredraw) {
#if defined(YR_X64_DX11)
		draw_area(ypanrect);
#else
		Draw_Shroud(ypanrect);
#endif
	}

	for (int i = 0; i < DirtyAreas.Count(); i++) {
#if defined(YR_X64_DX11)
		const auto* plan = TerrainWork::Current(TacticalRect);
		const auto& live = DirtyAreas[i].Area;
		const auto* hit = plan && plan->Geometry().retained == cliprect ? plan->Find(i, live, false) : nullptr;
		Rect inter = hit ? hit->shroud : TerrainWork::Shroud(live, TacticalRect, cliprect);
#else
		Rect redraw = DirtyAreas[i].Area + Point2D(TacticalRect.X, TacticalRect.Y);
		Rect inter = Intersect(redraw, cliprect);
#endif

		if (DirtyAreas[i].IsToRefreshShroud) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (!inter.Is_Valid()) {
				continue;
			}
			// The alpha ring starts at the tactical top, while shroud uses surface coordinates.
			Raster::ClearShroudRect(*AlphaBuffer, inter - Point2D(0, TacticalRect.Y));
#else
			AlphaBuffer->Update(inter);
#endif
#if defined(YR_X64_DX11)
			draw_area(inter);
#else
			Draw_Shroud(inter);
#endif
		}
	}
}

#if defined(YR_X64_DX11)
namespace {
// No second pass to classify a layer. The first visitor records each
// immutable class in the order in which the engine already needs it.
// After a callback the slot is usable only while the original order lives.
struct StaticGroundPass {
	LayerClass& layer = DisplayClass::Layer[LAYER_GROUND];
	const int count = layer.Count();
	const unsigned revision = YR::Display::displayLayerRevision;
	const std::uint64_t world = YR::ECS::WorldLifetime();
	YR::ECS::GroundRoles* roles = YR::ECS::SimulationConfigured() ? YR::ECS::OpenGroundRoles(count) : nullptr;

	bool Current() const noexcept
	{
		if (revision == YR::Display::displayLayerRevision && count == layer.Count() &&
			world == YR::ECS::WorldLifetime()) return true;
		YR::ECS::groundAudience.Invalidate();
		return false;
	}

	template<bool Terrain>
	int Seek(int i) const noexcept
	{
		if (!Current()) return Terrain ? -1 : count;
		if (!roles) return i;
		if constexpr (Terrain) return roles->Terrain(i);
		else return roles->Building(i);
	}

	ObjectClass* Read(int slot) const noexcept
	{
		auto* object = layer[slot];
		if (roles) roles->Observe(slot, object->RTTI == RTTI_BUILDING, object->RTTI == RTTI_TERRAIN);
		return object;
	}
};
}

static void Paint_Ground_Site(BuildingClass& site, Rect clip, bool forced)
{
	// Render consumes the pending flag before entering any art callback.
	// A callback may request another repaint or even replace this slot.
	if (!YR::ECS::SimulationConfigured()) {
		site.Render(clip, forced, false);
		return;
	}
	const YR::Display::SiteDrawIdentity sample(site);
	YR::Display::RenderActorScope owner(site, YR::ECS::ActorPass::None, nullptr, &sample);
	site.Render(clip, forced, false);
	if (!YR::Display::ActorCurrent(&site)) YR::ECS::groundAudience.Invalidate();
}
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
// Sprite submission may alter IsToDisplay and the caller's clip, but neither
// determines membership of the forced static terrain/building passes.
template<bool Terrain>
static bool Render_Ground_Regions(Tactical & map, Rect const & xpan, Rect const & ypan, bool full)
{
	const int extra = full ? 1 : int(xpan.Is_Valid()) + int(ypan.Is_Valid());
	if (map.CellRedrawCount + map.DirtyAreas.Count() + extra < 2 || (full && !TacticalRect.Is_Valid())) {
		return false;
	}

	// Keep vector capacity between frames, never their contents. A nested draw
	// must not disturb the outer batch; use the direct path in that case.
	static thread_local YR::Display::GroundRedraw<Rect> batch;
	if (batch.Active()) return false;

	for (int i = 0; i < map.CellRedrawCount; ++i) {
#if defined(YR_X64_DX11)
		batch.Add(Cell_Area<false>(map, i));
#else
		Point2D pixel;
		map.Coord_To_Pixel(Coord_Whole(Coord(map.CellRedraw[i]->Fetch_CellID())), pixel);
		batch.Add(Rect(pixel.X - ISO_TILE_PIXEL_W / 2, pixel.Y + TacticalRect.Y, ISO_TILE_PIXEL_W, ISO_TILE_PIXEL_H));
#endif
	}
	for (int i = map.DirtyAreas.Count() - 1; i >= 0; --i) {
#if defined(YR_X64_DX11)
		Rect redraw = Ground_Damage(i);
#else
		Rect redraw = map.DirtyAreas[i].Area;
		redraw.Y += TacticalRect.Y;
		redraw = Intersect(TacticalRect, redraw);
#endif
		if (redraw.Is_Valid()) batch.Add(redraw);
	}
	if (full) {
		batch.Add(TacticalRect);
	} else {
		if (xpan.Is_Valid()) batch.Add(xpan);
		if (ypan.Is_Valid()) batch.Add(ypan);
	}

	LayerClass & layer = DisplayClass::Layer[LAYER_GROUND];
#if defined(YR_X64_DX11)
	const StaticGroundPass pass{};
#endif
	batch.Replay<Terrain>(layer.Count(), [&](int slot, Rect & bounds) {
#if defined(YR_X64_DX11)
		ObjectClass * obj = pass.Read(slot);
#else
		ObjectClass * obj = layer[slot];
#endif
		if constexpr (Terrain) {
			if (obj->RTTI != RTTI_TERRAIN || obj->Is_Inactive() || static_cast<TerrainClass *>(obj)->Is_Animating()) return false;
			if (Scen && Scen->Special.IsFogOfWar && Map[obj->Get_Cell()].IsFogged && !Debug_Map && !YR::Spawn::Replay::drawingFullMap) return false;
		} else {
			if (obj->RTTI != RTTI_BUILDING || (static_cast<BuildingClass *>(obj)->IsFogged && !Debug_Map && !YR::Spawn::Replay::drawingFullMap)) return false;
		}
		bounds = obj->Get_Render_Rect() + TacticalRect.Top_Left();
#if defined(YR_X64_DX11)
		return pass.Current();
#else
		return true;
#endif
	}, [&](int slot, Rect clip) {
#if defined(YR_X64_DX11)
		if (!pass.Current()) return;
		if constexpr (!Terrain) {
			auto* obj = layer[slot];
			if (obj->RTTI != RTTI_BUILDING) return;
			auto& site = *static_cast<BuildingClass*>(obj);
			if (!site.IsFogged || Debug_Map || YR::Spawn::Replay::drawingFullMap)
				Paint_Ground_Site(site, clip, true);
			return;
		}
#endif
		ObjectClass * obj = layer[slot];
		obj->Render(clip, true, false);
#if defined(YR_X64_DX11)
		if (!pass.Current()) return;
#endif
		obj->IsToDisplay = false;
#if defined(YR_X64_DX11)
	}, [&](int i) { return pass.Seek<Terrain>(i); });
#else
	});
#endif
	return true;
}
#endif

// FUNCTION: GAMEMD 0x006D3870
void Tactical::Render_Buildings(Rect const & xpanrect, Rect const & ypanrect, bool fullredraw)
{
#if defined(YR_X64_DX11)
	YR::Display::SpriteBatchScope sprites(TileSurface);
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Render_Ground_Regions<false>(*this, xpanrect, ypanrect, fullredraw)) return;
#endif
	if (CellRedrawCount > 0) {
		for (int i = 0; i < CellRedrawCount; i++) {
#if defined(YR_X64_DX11)
			Rect viewrect = Cell_Area<false>(*this, i);
#else
			Coord coord = Coord_Whole(Coord(CellRedraw[i]->Fetch_CellID()));
			Point2D pixel;
			Coord_To_Pixel(coord, pixel);

			Rect rect;
			rect.X = pixel.X - ISO_TILE_PIXEL_W / 2;
			rect.Width = ISO_TILE_PIXEL_W;
			rect.Height = ISO_TILE_PIXEL_H;
			rect.Y = pixel.Y;
			Rect viewrect = rect;
			viewrect.Y += TacticalRect.Y;
#endif

			Draw_Buildings(true, viewrect, Rect(viewrect));
		}
	}

	if (DirtyAreas.Count()) {
		for (int i = DirtyAreas.Count() - 1; i >= 0; i--) {
#if defined(YR_X64_DX11)
			Rect redraw = Ground_Damage(i);
#else
			Rect redraw = DirtyAreas[i].Area;
			redraw.Y += TacticalRect.Y;
			redraw = Intersect(TacticalRect, redraw);
#endif
			if (redraw.Is_Valid()) {
				Rect cliprect = redraw;
				Draw_Buildings(true, redraw, cliprect);
			}
		}
	}

	if (fullredraw) {
		Draw_Buildings(true, TacticalRect, TacticalRect);
	} else {
		if (xpanrect.Is_Valid()) {
			Draw_Buildings(true, xpanrect, xpanrect);
		}
		if (ypanrect.Is_Valid()) {
			Draw_Buildings(true, ypanrect, ypanrect);
		}
	}
}

// FUNCTION: GAMEMD 0x006D3AC0
void Tactical::Render_Terrain(Rect const & xpanrect, Rect const & ypanrect, bool fullredraw)
{
#if defined(YR_X64_DX11)
	// Static terrain objects draw into the tile layer before tile shadows and buildings.
	YR::Display::SpriteBatchScope sprites(TileSurface);
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Render_Ground_Regions<true>(*this, xpanrect, ypanrect, fullredraw)) return;
#endif
	if (CellRedrawCount > 0) {
		for (int i = 0; i < CellRedrawCount; i++) {
#if defined(YR_X64_DX11)
			Rect viewrect = Cell_Area<false>(*this, i);
#else
			Coord coord = Coord_Whole(Coord(CellRedraw[i]->Fetch_CellID()));
			Point2D pixel;
			Coord_To_Pixel(coord, pixel);

			Rect rect;
			rect.X = pixel.X - ISO_TILE_PIXEL_W / 2;
			rect.Width = ISO_TILE_PIXEL_W;
			rect.Height = ISO_TILE_PIXEL_H;
			rect.Y = pixel.Y;
			Rect viewrect = rect;
			viewrect.Y += TacticalRect.Y;
#endif

			Draw_Terrain(true, viewrect, Rect(viewrect));
		}
	}

	if (DirtyAreas.Count()) {
		for (int i = DirtyAreas.Count() - 1; i >= 0; i--) {
#if defined(YR_X64_DX11)
			Rect redraw = Ground_Damage(i);
#else
			Rect redraw = DirtyAreas[i].Area;
			redraw.Y += TacticalRect.Y;
			redraw = Intersect(TacticalRect, redraw);
#endif
			if (redraw.Is_Valid()) {
				Rect cliprect = redraw;
				Draw_Terrain(true, redraw, cliprect);
			}
		}
	}

	if (fullredraw) {
		Draw_Terrain(true, TacticalRect, TacticalRect);
	} else {
		if (xpanrect.Is_Valid()) {
			Draw_Terrain(true, xpanrect, xpanrect);
		}
		if (ypanrect.Is_Valid()) {
			Draw_Terrain(true, ypanrect, ypanrect);
		}
	}
}


#if defined(YR_MODERN_BUILD) && defined(_WIN64)
static void Draw_Timer_Value(int index, ColorScheme * scheme, int time, wchar_t const * text,
    unsigned __int64 * flashtime, bool * flashstate, wchar_t const * value);
#endif

// FUNCTION: GAMEMD 0x006D3D10
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
bool GameExtensions::Battle::InViewport(YR_BPointV1 p) noexcept {
	Point2D pt;
	return TacticalMap && TacticalMap->Coord_To_Pixel(Coord(p.x,p.y,p.z),pt) &&
		unsigned(pt.X)<unsigned(TacticalRect.Width) && unsigned(pt.Y)<unsigned(TacticalRect.Height);
}
bool YR::Display::Submit_Extension_Raster(Surface& dest, const Rect& view,
	const YR_BRasterV1* r, std::uint64_t& remaining) noexcept
{
	if (!r || r->struct_size < sizeof(*r) || !r->pixels || r->x < 0 || r->y < 0 ||
		r->width <= 0 || r->height <= 0 || view.X < 0 || view.Y < 0 || view.Width <= 0 || view.Height <= 0 ||
		r->width > view.Width - r->x || r->height > view.Height - r->y ||
		view.Width > dest.Get_Width() - view.X || view.Height > dest.Get_Height() - view.Y ||
		dest.Bytes_Per_Pixel() != 2 || uint64_t(r->width) * r->height != r->count || r->count > remaining) return false;

	const Rect area(view.X + r->x, view.Y + r->y, r->width, r->height);
#if defined(YR_X64_DX11)
	if (Try_Queue_Extension_Raster(dest, area, r->pixels)) {
		remaining -= r->count;
		return true;
	}
	SpriteLockScope lock(&dest);
#endif
	auto* base = static_cast<unsigned char*>(dest.Lock());
	if (!base) return false;
	const int pitch = dest.Stride();
	if (pitch / 2 < dest.Get_Width() || pitch % 2) { dest.Unlock(); return false; }
	{
#if defined(YR_X64_DX11)
		SpriteAccessScope access(&dest, area);
#endif
		const auto* in = r->pixels;
		for (int y = 0; y < area.Height; ++y, in += area.Width) {
			auto* dst = reinterpret_cast<uint16_t*>(base + size_t(y + area.Y) * pitch) + area.X;
			Blend_Extension_Row(dst, in, area.Width);
		}
	}
	dest.Unlock();
	remaining -= r->count;
	return true;
}

namespace {
// Callback capabilities are synchronous. Do not expose a live surface to
// a different thread calling a cached function address.
thread_local Surface* battleSurface;
#if defined(YR_X64_DX11)
// Only the global render callback borrows this viewport. Actor markers have
// their own owner and visibility guards. No DLL or worker sees this address.
struct BattleViewport {
	const YR::Display::EffectFrame& frame;
	const Tactical* camera;
	Rect area;
};
thread_local const BattleViewport* battleViewport;
thread_local const TechnoClass* canvasActor;
thread_local bool canvasSuspended;
#endif
bool CurrentBattleCanvas() noexcept
{
	if (!battleSurface) return false;
#if defined(YR_X64_DX11)
	if (canvasSuspended || LogicalSurface != battleSurface) return false;
	if (const auto* view = battleViewport)
		return view->camera == TacticalMap && view->area == TacticalRect && view->frame.Current();
	if (canvasActor && !YR::Display::ActorCurrent(canvasActor)) return false;
	if (const auto* scope = GameExtensions::Battle::Marker::details)
		return scope->left == TacticalRect.X && scope->top == TacticalRect.Y &&
			scope->width == TacticalRect.Width && scope->height == TacticalRect.Height;
#endif
	return true;
}

// Check the thread's borrow before touching the simulation-owned channel.
uint64_t CanvasProvider() noexcept
{
	return CurrentBattleCanvas() ? GameExtensions::Battle::LocalProvider() : 0;
}

bool markerPass;
uint64_t drawingProvider;
unsigned remainingPrimitives;
uint64_t rasterProvider,remainingPixels;
int32_t __cdecl BattleBlend(const YR_BRasterV1* r) noexcept {
	const auto key=CanvasProvider();
	if (!key) return 0;
	if (rasterProvider!=key) {
		rasterProvider=key;
		remainingPixels=markerPass ? 65536u : uint64_t(TacticalRect.Width)*TacticalRect.Height;
	}
	return YR::Display::Submit_Extension_Raster(*battleSurface,TacticalRect,r,remainingPixels);
}
int32_t __cdecl BattleProject(YR_BPointV1 p,YR_BPointV1* out) noexcept {
	if (!CanvasProvider() || !out || !TacticalMap ||
		unsigned(p.x)>=MAP_CELL_W*CELL_LEPTON || unsigned(p.y)>=MAP_CELL_H*CELL_LEPTON ||
		p.z< -32767 || p.z>32767) return 0;
	Point2D point;
	if (!TacticalMap->Coord_To_Pixel(Coord(p.x,p.y,p.z),point)) return 0;
	// Projected z is a local visibility bit. Legacy hosts return zero.
	const auto cell=Coord(p.x,p.y,p.z).As_Cell();
	const bool visible=PlayerPtr && Map.In_Radar(cell) && !Map[cell].Is_Shrouded() &&
		!Map.Is_Fogged(Map[cell].Center_Coord());
	*out={point.X,point.Y,visible ? 1 : 0};
	return 1;
}
int32_t BattleArt(const YR_BStampV1* rows,uint32_t n,ConvertClass* remap) noexcept {
	const auto key=CanvasProvider();
	if (!key || !rows || !n) return 0;
	if (drawingProvider!=key) { drawingProvider=key; remainingPrimitives=markerPass ? 128 : 4096; }
	if (n>remainingPrimitives) return 0;
	remainingPrimitives-=n;
	int accepted=0;
	// Only the explicitly submitted rows, with existing loaded animation art.
	// Do not create an AnimClass or advance simulation while painting weather.
	for (unsigned i=0;i<n;++i) {
		const auto& row=rows[i];
		if (unsigned(row.animation)>=unsigned(AnimTypes.Count()) || unsigned(row.brightness)>4000 ||
			row.x< -4096 || row.y< -4096 || row.x>TacticalRect.Width+4096 || row.y>TacticalRect.Height+4096 ||
			unsigned(row.translucency)>75 || row.translucency%25) continue;
		auto* type=AnimTypes[row.animation];
		const auto* art=type ? static_cast<const ShapeSet*>(type->ImageData) : nullptr;
		if (!art || unsigned(row.frame)>=unsigned(art->Get_Count())) continue;
		auto* drawer=remap ? remap : AresUI::Palette(type->CustomPalette,AnimDrawer);
		if (!drawer) continue;
		const int alpha=row.translucency==75 ? SHAPE_TRANSLUCENT75 : row.translucency==50 ?
			SHAPE_TRANSLUCENT50 : row.translucency==25 ? SHAPE_TRANSLUCENT25 : 0;
		Draw_Shape(*battleSurface,*drawer,art,row.frame,Point2D(row.x,row.y),TacticalRect,
			ShapeFlags_Type(SHAPE_CENTER|SHAPE_WIN_REL|alpha),nullptr,0,ZGRAD_NONE,row.brightness);
		++accepted;
	}
	return accepted;
}
int32_t __cdecl BattleStamps(const YR_BStampV1* rows,uint32_t n) noexcept {
	return BattleArt(rows,n,nullptr);
}
#if defined(YR_X64_DX11)
int32_t __cdecl DrawBattleLasers(const YR_BTrailSegmentV1* rows,uint32_t n) noexcept {
	const auto key=CanvasProvider();
	if (!key || !TacticalMap || !rows || !n || markerPass) return 0;
	if (drawingProvider!=key) { drawingProvider=key; remainingPrimitives=4096; }
	if (n>remainingPrimitives) return 0;
	remainingPrimitives-=n;
	YR::Display::BloomEmissionScope emission(YR::Display::bloomSettings.laser);
	const auto valid=[](const YR_BPointV1& p) {
		return p.x>=-4096 && p.x<=TacticalRect.Width+4096 && p.y>=-4096 &&
			p.y<=TacticalRect.Height+4096 && p.z>=-32767 && p.z<=32767;
	};
	// Only the submitted segments, once per presentation. The existing
	// depth-line queue clips the ribbon, with no per-width line allocation.
	int accepted=0;
	for (uint32_t i=0;i<n;++i) {
		const auto& p=rows[i];
		if (p.struct_size<sizeof(p) || p.rgb>0xffffff || !p.thickness || p.thickness>4096 ||
			!p.opacity || p.opacity>256 || !valid(p.a) || !valid(p.b)) continue;
		const int za=-TacticalMap->Z_Lepton_To_Pixel(p.a.z)-2;
		const int zb=-TacticalMap->Z_Lepton_To_Pixel(p.b.z)-2;
		YR::Display::Draw_Laser(*battleSurface,TacticalRect,Point2D(p.a.x,p.a.y),Point2D(p.b.x,p.b.y),
			za,zb,int(p.thickness),p.rgb,0,p.opacity/256.f);
		++accepted;
	}
	return accepted;
}
#endif
int32_t __cdecl DrawBattleBatch(const YR_BPrimitiveV1* rows,uint32_t n) noexcept {
	const auto key=CanvasProvider();
	if (!key || !rows || !n) return 0;
	if (drawingProvider!=key) { drawingProvider=key; remainingPrimitives=markerPass ? 128 : 4096; }
	if (n>remainingPrimitives) return 0;
	remainingPrimitives-=n;
	int accepted=0;
	// Each requested primitive has independent coordinates and color. This
	// consumes the caller's bounded buffer directly inside the existing batch.
	for (unsigned i=0;i<n;++i) {
		const auto& p=rows[i];
		if (p.color>65535 || unsigned(p.x)>=unsigned(TacticalRect.Width) ||
			unsigned(p.y)>=unsigned(TacticalRect.Height)) continue;
		// The clipped APIs apply the viewport origin. A callback pixel is
		// transient overlay art, never a persistent edit to the pan base.
		const Point2D a(p.x, p.y);
		if (p.shape==YR_B_PIXEL) accepted+=battleSurface->Fill_Rect(TacticalRect,Rect(a,1,1),p.color);
		else if (unsigned(p.x2)<unsigned(TacticalRect.Width) && unsigned(p.y2)<unsigned(TacticalRect.Height)) {
			const Point2D z(p.x2, p.y2);
			if (p.shape==YR_B_LINE) accepted+=battleSurface->Draw_Line(TacticalRect,a,z,p.color);
			else if (p.shape==YR_B_FILL && p.x2>=p.x && p.y2>=p.y)
				accepted+=battleSurface->Fill_Rect(TacticalRect,Rect(a,p.x2-p.x+1,p.y2-p.y+1),p.color);
		}
	}
	return accepted;
}
}
namespace GameExtensions::Battle {
int32_t __cdecl StampOwner(YR_BHouseV1 owner,const YR_BStampV1* rows,uint32_t n) noexcept {
	if (!CanvasProvider()) return 0;
	YR_BReplyV1 reply{};
	reply.owner=owner;
	auto* drawer=AnimPalette(reply);
	return drawer ? BattleArt(rows,n,drawer) : 0;
}
const wchar_t* ExistingLabel(const char*);
int32_t __cdecl Caption(const char* label,int32_t scheme,int32_t x,int32_t y,
    int32_t measure,int32_t* width,int32_t* height) noexcept {
    const auto key=CanvasProvider();
    if (!key || !width || !height || unsigned(measure)>1) return 0;
    if (scheme==-1 && PlayerPtr) scheme=PlayerPtr->Scheme;
    if (unsigned(scheme)>=unsigned(ColorSchemes.Count()) || !ColorSchemes[scheme] ||
        (!measure && (unsigned(x)>=unsigned(TacticalRect.Width) || unsigned(y)>=unsigned(TacticalRect.Height)))) return 0;
    if (drawingProvider!=key) { drawingProvider=key; remainingPrimitives=markerPass ? 128 : 4096; }
    if (!remainingPrimitives) return 0;
    --remainingPrimitives;
    try {
        const auto* text=ExistingLabel(label);
        if (!text || !*text || wcsnlen(text,512)>=512) return 0;
        const auto flags=TextPrintType(0x4618);
        auto* font=Font_From_TPF(flags);
        if (!font) return 0;
        int w=0,h=0;
        font->GetTextDimension(text,&w,&h,TacticalRect.Width);
        if (w<=0 || h<=0) return 0;
        if (!measure) {
            const Point2D at(TacticalRect.X+x,TacticalRect.Y+y);
            Simple_Text_Print_Wide(text,battleSurface,&TacticalRect,&at,ColorSchemes[scheme],0,flags,1);
        }
        *width=w;
        *height=h;
        return 1;
    } catch (...) { return 0; }
}
}
#include "game/extensions/yrpp_b2_widget.inc"
#include "game/extensions/visible_art.h"
#include "game/extensions/garrison_runtime.h"
#include "game/yrpp_b2_marker.inc"

// Still on the simulation owner. Bolt/beam retirement, visual randomness
// and provider calls happen once here, never during a replay of the frame.
void YR::Display::Draw_Tactical_Effects(Tactical& camera, Surface& target)
{
	FrameCost::Timer costEffects(FrameCost::Effects);
	FrameCost::Timer part(FrameCost::FxSpotlight);
#if defined(YR_X64_DX11)
	const auto frame = EffectFrame::Capture(CurrentBattleView());
	ECS::ActorPassScope pass(frame.source.generation ? &frame.source : nullptr, ECS::ActorPass::PostEffect);
#endif
	SpotLightClass::Draw_All();
	part.Next(FrameCost::FxLaser);
	LaserDrawClass::Draw_All();

	if (GameExtensions::Battle::Enabled(YR_B_RENDER) && !battleSurface) {
		auto e = GameExtensions::Battle::Native(YR_B_RENDER, sizeof(YR_BRenderV1), PlayerPtr);
		e.type_index = GameExtensions::Battle::Widget::TargetMode(Map.IsTargettingMode, SuperWeaponTypes.Count());
		e.kind = Session.MultiplayerObserver ? 1 : 0;
		e.data.render = {TacticalRect.Width, TacticalRect.Height, camera.TacPixelX, camera.TacPixelY,
			DrawBattleBatch, BattleStamps, BattleProject, BattleBlend};
#if defined(YR_X64_DX11)
		e.data.render.lasers = DrawBattleLasers;
		const BattleViewport viewport{frame, &camera, TacticalRect};
		battleViewport = &viewport;
		ECS::ActorPassScope canvas(ECS::ActorPass::BattleCanvas);
#endif
		battleSurface = &target;
		drawingProvider = rasterProvider = 0;
		GameExtensions::Battle::Reduce(e);
		battleSurface = nullptr;
#if defined(YR_X64_DX11)
		battleViewport = nullptr;
#endif
	}

	part.Next(FrameCost::FxBolt);
	EBolt::FUN_004C2830();
	part.Next(FrameCost::FxTrail);
	LineTrail::Process_All();
	part.Next(FrameCost::FxBeam);
	RadBeam::Update_All();
	part.Stop();
	costEffects.Stop();
}

#endif

#if defined(YR_X64_DX11)
namespace YR::Display {
// Only a reentrant camera takes a copy. Its native callbacks still see the
// inner visibility flags until the whole capture (including beams) finishes.
struct RenderContext::Saved {
    LocalLights lights = localLights;
    WaterView water = waterCamera;
    WaterReflectionScope reflection{-1};
    WaterWakeScope wake{-1};
    using Art = GameExtensions::Battle::Marker::ArtPass;
    Art* art = std::exchange(Art::active, nullptr);
    // Keep the host's recursion guard set while refusing a cached thunk
    // even for a nested view of the same surface, camera and unit.
    const bool suspended = std::exchange(canvasSuspended, battleSurface != nullptr);
    RenderActorScope::Pause actor;
    RenderEffectScope::Pause effect;
    ECS::VisibleDrawScope projection{nullptr};
    const ECS::BattleView viewer = CurrentBattleView();
    const int tick = ::Frame;
    struct Change {
        std::uint64_t registration;
        int id, slot;
        unsigned revision;
        unsigned char layer;
        bool visible, submitted;
    };
    std::vector<Change> changes;

    bool Remember(const ObjectClass& object, int layer, int slot) noexcept
    {
        const auto* node = object.Is_Techno() ? TargetTracker.Find_Index(object.ID) : nullptr;
        try {
            changes.push_back({node && node->Data == &object ? node->Registration : 0,
                object.ID, slot, displayLayerRevision, static_cast<unsigned char>(layer), bool(object.IsVisible),
                object.Layer != LAYER_NONE});
            return true;
        } catch (const std::bad_alloc&) {
            return false; // Do not write a flag that cannot be restored.
        }
    }
    ~Saved()
    {
        localLights = lights;
        waterCamera = water;
        Art::active = art;
        canvasSuspended = suspended;
        if (tick != ::Frame || viewer != CurrentBattleView()) return;
        // Reverse only writes from this capture. No world scan and no
        // native pointer survives a callback. A layer edit invalidates
        // ordinals, but registered actors can be resolved by serial.
        for (auto it = changes.rbegin(); it != changes.rend(); ++it) {
            const Change& change = *it;
            if (change.registration) {
                const auto* node = TargetTracker.Find_Index(change.id);
                if (!node || node->Registration != change.registration || !node->Data) continue;
                auto& unit = *static_cast<TechnoClass*>(node->Data);
                // A temporary camera cannot re-admit a member removed by a
                // real callback. Some native raw layer entries have no Layer.
                if (!change.visible || (!unit.IsInLimbo && (!change.submitted || unit.Layer != LAYER_NONE)))
                    unit.IsVisible = change.visible;
            } else if (change.revision == displayLayerRevision) {
                auto& layer = DisplayClass::Layer[change.layer];
                if (change.slot >= layer.Count()) continue;
                auto* object = layer[change.slot];
                if (object && object->ID == change.id) object->IsVisible = change.visible;
            }
        }
    }
};

RenderContext::RenderContext(Stage stage) noexcept
{
    // A provider can start a new object walk after the main world pass.
    // A native callback still owns a canvas with ECS publication disabled.
    if (stage <= current || (current == Screen && stage == Objects) || (PointerFilter::active && !nested) ||
        ECS::activeActorDraw || (battleSurface && !canvasSuspended)) {
        auto* state = new (std::nothrow) Saved;
        if (!state) { ready = false; return; }
        nested = state;
        localLights.Begin(unsigned(::Frame));
    }
    current = stage;
}

RenderContext::~RenderContext()
{
    if (nested != parent) {
        delete nested;
        nested = parent;
    }
    current = previous;
}
} // namespace YR::Display
#endif

static void Draw_Control_Links(CaptureManagerClass* manager)
{
#if !defined(YR_X64_DX11)
	if (!manager->NeedsToDrawLinks()) return;
#endif
	// DrawLinks already checks selection and the remaining timer per node.
	// Preserve each caller's place in Technos order without a pre-scan.
	manager->DrawLinks();
}

#if defined(YR_X64_DX11)
YR::ECS::MarkerDemand YR::Display::CurrentMarkerDemand(ECS::BattleView viewer)
{
	return {viewer,
		GameExtensions::Battle::Enabled(YR_B_ORDER_POLICY) ||
			(PlayerPtr && PlayerPtr->PsychicDetectionBuildings.Count()),
		PlayerPtr && PlayerPtr->Is_Player_Control()};
}

void YR::Display::Draw_Tactical_Markers(Tactical& camera, bool planning, bool preview, const ShapeSet* tiles)
#else
static void Draw_Tactical_Markers(Tactical& camera, bool planning, bool preview, const ShapeSet* tiles)
#endif
{
	constexpr int timeshift = 7;
#if defined(YR_X64_DX11)
	using Index = ECS::TacticalMarkers;
	const auto frame = EffectFrame::Capture(CurrentBattleView());
	const auto* const viewer = PlayerPtr;
	// The extension is entitled to an order-policy query even with no
	// powered detector. Do not suppress enemy callbacks or move their order.
	const auto demand = CurrentMarkerDemand(frame.source.view);
	if (!planning && ECS::tacticalMarkers) ECS::tacticalMarkers->EndRoutes();
	auto* const index = ECS::SimulationConfigured() && PlayerPtr && !RenderContext::Changes()
		? Index::Open(Technos.Count(), demand) : nullptr;
	Index::Walk walk;
	walk.Begin(0);
	unsigned visited = 0, skipped = 0;
	for (;;) {
		if (viewer != PlayerPtr) break;
		const int count = Technos.Count();
		const bool indexed = index && index->Matches(count, demand);
		const int slot = walk.Take(count, [&](int first) {
			const int next = indexed ? index->Next(first) : first;
			skipped += next - first;
			return next;
		});
		if (slot < 0) break;
		++visited;
		auto* const techno = Technos[slot];
		if (!techno || !techno->House) continue;
		const auto* const owner = techno->House;
		const auto current = [&] { return walk.Live() && viewer == PlayerPtr && techno->House == owner; };
		if (indexed && (!demand.psychic || (demand.controlsSelf && owner == PlayerPtr)) &&
			!techno->IsSelected && !techno->CaptureManager && !techno->MindControlledBy &&
			!techno->Airstrike &&
			!(techno->RTTI == RTTI_UNIT && static_cast<const UnitClass*>(techno)->AutoDeployCell) &&
			!(techno->RTTI == RTTI_INFANTRY && static_cast<const InfantryClass*>(techno)->AutoDeployCell)) {
			// An unrelated meter (ammo, heat, score...) needs no marker.
			// A real incoming link stays live even with the source in a
			// transport. Do not draw it twice or classify it while planning.
			if (!techno->CounterData || (!planning &&
				!GameExtensions::Counters::Slots::DrawContributors(*techno, true)))
				index->Idle(slot, techno->ID);
			continue;
		}
#else
	const int count = Technos.Count();
	for (int i = 0; i < count; i++) {
		TechnoClass * techno = Technos[i];
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#if !defined(YR_X64_DX11)
		const auto current = [] { return true; };
#endif
		// Reuse the existing action-line pass for fixed sites, including allies.
		if (preview && techno->Fetch_RTTI()==RTTI_UNIT) {
			const auto& unit=*static_cast<const UnitClass*>(techno);
			if (unit.AutoDeployCell) Draw_Deploy_Marker(camera,unit,tiles,&unit,current);
		} else if (preview && techno->Fetch_RTTI()==RTTI_INFANTRY) {
			const auto& infantry=*static_cast<const InfantryClass*>(techno);
			if (infantry.AutoDeployCell) Draw_Deploy_Marker(camera,infantry,tiles,nullptr,current);
		}
#endif
#if defined(YR_X64_DX11)
		if (!current()) continue;
#endif
		if (techno->House->Is_Player_Control()) {
			if (planning) continue;
			if (techno->IsSelected && TechnoClass::ActionLines) {
				techno->Draw_Action_Line(false, 0);
#if defined(YR_X64_DX11)
				if (!frame.Current()) break;
				if (!current()) continue;
#endif
			}
		} else {
#if defined(YR_X64_DX11)
			const bool covered = demand.psychic && Building_Player_Detector_Covers_Target(techno);
			if (!current()) continue;
			if (covered && techno->Is_Foot() && !techno->IsInLimbo) {
#else
			if (Building_Player_Detector_Covers_Target(techno) && techno->Is_Foot() && !techno->IsInLimbo) {
#endif
				((FootClass *)techno)->FUN_004DC340();
#if defined(YR_X64_DX11)
				if (!current()) continue;
#endif
			}
			if (planning) continue;
		}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (techno->CounterData) {
			GameExtensions::Counters::Slots::DrawContributors(*techno);
#if defined(YR_X64_DX11)
			if (!current()) continue;
#endif
		}
#endif
		if (techno->Strength && techno->CaptureManager) {
			Draw_Control_Links(techno->CaptureManager);
#if defined(YR_X64_DX11)
			if (!current()) continue;
#endif
		}
		if (techno->Strength && techno->MindControlledBy && techno->MindControlledBy->CaptureManager) {
			Draw_Control_Links(techno->MindControlledBy->CaptureManager);
#if defined(YR_X64_DX11)
			if (!current()) continue;
#endif
		}

		if (techno->Airstrike && techno->Airstrike->Owner == techno && techno->Airstrike->Target) {
			BuildingClass * target = As_Building(techno->Airstrike->Target);
			if (target != NULL) {
				DWORD phase = timeGetTime();
				phase >>= timeshift;
#if defined(YR_X64_DX11)
				const LinkQuery query;
				const auto* const strike = static_cast<const AirstrikeClass*>(techno->Airstrike);
				const auto* const victimOwner = target->House;
				const auto sourcePosition = techno->PositionCoord, endPosition = target->PositionCoord;
				const auto linked = [&] {
					return query.Current() && current() && techno->Airstrike == strike && strike->Owner == techno &&
						strike->Target == target && target->House == victimOwner &&
						techno->PositionCoord == sourcePosition && target->PositionCoord == endPosition;
				};
#endif
				Coord end = target->Center_Coord();
#if defined(YR_X64_DX11)
				if (!linked()) continue;
#endif
				double angle = phase;
				end.Z += fastmath::sin(angle) * 15.0;
				end.X += fastmath::cos(angle * 0.37) * 15.0;
				Coord start = techno->Fire_Coord(0, Coord(0, 0, 0));
#if defined(YR_X64_DX11)
				if (!linked()) continue;
#endif
				techno->FUN_00705860(start, end);
			}
		}
	}
#if defined(YR_X64_DX11)
	if (index) {
		auto& totals = ECS::tacticalMarkerTotals;
		++totals.passes;
		totals.visited += visited;
		totals.skipped += skipped;
	}
#endif
}

void Tactical::Render(Surface * surface, bool fullredraw, int drawpass)
{
#if defined(YR_X64_DX11)
    const bool standalone = !YR::Display::RenderContext::Active();
    YR::Display::RenderContext context(YR::Display::RenderContext::TacticalPass);
    if (!context) return;
#endif
#if !defined(YR_X64_DX11)
	static bool scrolled_off_screen = false;
#endif

#if defined(YR_X64_DX11)
	// Pan/background do not own actor hits. Standalone foreground draws
	// retain the direct path used by simulations without a window owner.
	if (standalone && !recordingHits && !YR::Display::RenderContext::Changes() &&
		(drawpass == DRAW_PASS_FULL || drawpass == DRAW_PASS_FOREGROUND)) {
		Retire_Pointer_Images();
		SelectableCount = 0;
		shown->Reset(SelectableAudience::Read());
	}
	unsigned redrawReasons = fullredraw ? FrameCost::Requested : 0u;
	YR::Display::localLights.Begin(unsigned(Frame));
	YR::Display::waterCamera = YR::Display::waterSettings.Camera(
		TacPixelX - TacticalRect.X, TacPixelY - TacticalRect.Y, unsigned(Frame));
	YR::Display::waterCamera.screenWidth = YR::Display::Battlefield_Screen_Width();
	YR::Display::waterCamera.screenHeight = YR::Display::Battlefield_Screen_Height();
	YR::Display::waterCamera.theater = Scen && unsigned(Scen->Theater) < THEATER_COUNT ? unsigned(Scen->Theater) + 1u : 0u;
#else
	SelectableCount = 0;
	bool has_selectable_buildings = Contains_Selectable_Buildings(TacticalRect);
#endif

#if defined(YR_X64_DX11)
	// Never negate INT_MIN on a camera jump. No partial copy is possible
	// when a signed pixel displacement cannot be represented.
	const auto deltaX = std::int64_t(LastTacPixelX) - TacPixelX;
	const auto deltaY = std::int64_t(LastTacPixelY) - TacPixelY;
	const bool large = deltaX <= -TacticalRect.Width || deltaX >= TacticalRect.Width ||
		deltaY <= -TacticalRect.Height || deltaY >= TacticalRect.Height;
	int xoffset = deltaX < -INT_MAX || deltaX > INT_MAX ? 0 : int(deltaX);
	int yoffset = deltaY < -INT_MAX || deltaY > INT_MAX ? 0 : int(deltaY);
	auto* plan = YR::Display::terrainPlan<Rect>.get();
	if (plan && !plan->Pending()) plan = nullptr;
	auto& handoff = YR::Display::terrainHandoff;
	TerrainWork::Stamp ground{};
	if (drawpass != DRAW_PASS_FOREGROUND) {
		ground = Terrain_Stamp(*this);
		const bool changed = YR::ECS::groundAudience.Begin(ground.audience, ground.fog);
		if (large) redrawReasons |= FrameCost::LargePan;
		if (changed) redrawReasons |= FrameCost::LostTerrain;
		fullredraw |= changed || large;
		const bool background = drawpass == DRAW_PASS_BACKGROUND;
		if (background && !changed && handoff.Take(*this, ground, fullredraw)) {
			if (fullredraw) redrawReasons |= FrameCost::PreviousPan;
		} else {
			// A skipped background cannot inherit a second translation. A
			// late reset after PAN must erase both rings before drawing.
			if (background || handoff.Pending()) {
				handoff.Abandon(*this, ground);
				surface = CompositeSurface;
				fullredraw = true;
				redrawReasons |= FrameCost::LostTerrain;
			}
			if (YR::Display::Begin_Terrain_Frame(TacticalRect, fullredraw)) {
				if (!fullredraw) redrawReasons |= FrameCost::LostTerrain;
				fullredraw = true;
			}
			YR::Display::Set_Scene_Pan(fullredraw ? 0 : xoffset, fullredraw ? 0 : yoffset);
			if (background) {
				DepthBuffer->Fill(0xFFFF);
				AlphaBuffer->Fill(0x7F);
			}
		}
	}
#else
	int xoffset = LastTacPixelX - TacPixelX;
	int yoffset = LastTacPixelY - TacPixelY;
	if (drawpass == DRAW_PASS_PAN) {
		if (abs(xoffset) < TacticalRect.Width && abs(yoffset) < TacticalRect.Height) {
			scrolled_off_screen = false;
		} else {
			fullredraw = true;
			scrolled_off_screen = true;
		}
	} else if (scrolled_off_screen) {
		fullredraw = true;
	}
#endif

#if defined(YR_X64_DX11)
	// Device changes, a lost terrain pair, a new viewer or a forced clear
	// take precedence over a perfectly matching camera.
	if (plan && (fullredraw || (drawpass != DRAW_PASS_PAN && drawpass != DRAW_PASS_BACKGROUND))) {
		plan->Reset();
		plan = nullptr;
	}
#endif
	if (fullredraw) {
		xoffset = 0;
		yoffset = 0;
	}

	if (drawpass != DRAW_PASS_FOREGROUND) {
#if defined(YR_X64_DX11)
		// A dirty view already needs this pass. Defer the read-only building
		// search until neither damage nor the original pan rules require it.
		const bool render = fullredraw || YR::Display::Ground_Needs_Redraw(
			IsToRedraw || DirtyAreas.Count() != 0 ||
			(CellRedrawCount && YR::ECS::SimulationConfigured()), IsFirstRender,
			TacticalCoord.X != LastTacticalCoord.X || TacticalCoord.Y != LastTacticalCoord.Y,
			TacPixelX != LastTacPixelX || TacPixelY != LastTacPixelY) ||
			Contains_Selectable_Buildings(TacticalRect);
#else
		bool render = fullredraw;
		bool moved = true;
		if (!render) {
			if (IsFirstRender) {
				render = has_selectable_buildings;
			} else if (has_selectable_buildings) {
				render = true;
			} else if (DirtyAreas.Count() == 0) {
				if (IsToRedraw) {
					render = true;
				} else {
					moved = TacticalCoord.X != LastTacticalCoord.X || TacticalCoord.Y != LastTacticalCoord.Y;
				}
			}
			if (!render && moved) {
				render = IsToRedraw || DirtyAreas.Count() != 0 || TacPixelX != LastTacPixelX || TacPixelY != LastTacPixelY;
			}
		}
#endif

		if (render) {
#if defined(YR_X64_DX11)
			const GroundPan* moving = plan && drawpass == DRAW_PASS_PAN ? plan->Pan(ground) : nullptr;
#else
			unsigned panwidth = abs(xoffset);
			int width = TacticalDimensions.Width - panwidth;
			unsigned panheight = abs(yoffset);
			int height = TacticalDimensions.Height - panheight;

			Rect sourcerect(TacticalDimensions.X + ((xoffset < 0) ? -xoffset : 0), TacticalDimensions.Y + ((yoffset < 0) ? -yoffset : 0), width, height);
			Rect destrect(TacticalDimensions.X + ((xoffset <= 0) ? 0 : xoffset), TacticalDimensions.Y + ((yoffset <= 0) ? 0 : yoffset), width, height);
#endif

			if (xoffset != 0 || yoffset != 0) {
				if (drawpass == DRAW_PASS_PAN || drawpass == DRAW_PASS_FULL) {
#if defined(YR_X64_DX11)
					const auto motion = moving ? *moving : GroundPan::Make(TacticalRect, TacticalDimensions, xoffset, yoffset);
					const bool copied = YR::Display::Move_Terrain_Color(motion.destination, motion.source);
#else
					CompositeSurface->Blit_From(destrect, *TileSurface, sourcerect);
					constexpr bool copied = true;
#endif
					if (copied) {
						DepthBuffer->Pan(-xoffset, -yoffset, 0xFFFF);
						AlphaBuffer->Pan(-xoffset, -yoffset, 0x7F);
						Surface * oldcomp = CompositeSurface;
						CompositeSurface = static_cast<DSurface *>(TileSurface);
						TileSurface = oldcomp;
						surface = CompositeSurface;
						LogicalSurface = surface;
					} else {
#if defined(YR_X64_DX11)
						redrawReasons |= FrameCost::CopyFailed;
#else
						scrolled_off_screen = true;
#endif
						fullredraw = true;
						xoffset = yoffset = 0;
#if defined(YR_X64_DX11)
						if (plan) plan->Reset();
#else
						panwidth = panheight = 0;
#endif
						DepthBuffer->Fill(0xFFFF);
						AlphaBuffer->Fill(0x7F);
					}
				}
			} else {
				if (fullredraw && (drawpass == DRAW_PASS_PAN || drawpass == DRAW_PASS_FULL)) {
					DepthBuffer->Fill(0xFFFF);
					AlphaBuffer->Fill(0x7F);
				}
			}

			if (drawpass == DRAW_PASS_PAN) {
#if defined(YR_X64_DX11)
				handoff.Publish(*this, ground, fullredraw, xoffset || yoffset);
				if (FrameCost::active) FrameCost::metrics[FrameCost::RedrawReasons] |= redrawReasons;
#endif
				return;
			}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			// A full pass draws all visible bodies and clears the entire Z plane.
			if (!Debug_Map && !fullredraw) {
#else
			if (!Debug_Map) {
#endif
				Register_Dirty_Buildings(Rect(TacticalRect.X - 64, TacticalRect.Y - 64, TacticalRect.Width + 128, TacticalRect.Height + 128));
			}

			Surface * prevlogical = LogicalSurface;
			LogicalSurface = TileSurface;
#if defined(YR_X64_DX11)
			{
				YR::Display::SpriteLockScope lock(TileSurface);
				TileSurface->Lock();
			}
#else
			TileSurface->Lock();
#endif

			if (drawpass == DRAW_PASS_BACKGROUND || drawpass == DRAW_PASS_FULL) {
#if defined(YR_X64_DX11)
				// Registration can still change individual rows. Each reader validates
				// its own row after the camera and device have been rechecked here.
				const bool prepared = plan && plan->Background(Terrain_Stamp(*this));
				TerrainWork::ReadScope reading(prepared ? plan : nullptr);
				// Late registrations must not change a list already read by the
				// depth or shroud pass. Normal building registration is above.
				YR::Display::TerrainInbox pending(YR::ECS::SimulationConfigured(), YR::ECS::WorldLifetime());
				const auto geometry = prepared ? plan->Geometry() :
					GroundPan::Make(TacticalRect, TacticalDimensions, xoffset, yoffset);
				Rect bounds = geometry.retained;
				Rect xpanrect = geometry.xStrip;
				Rect ypanrect = geometry.yStrip;
#else
				bool scrolled_left = LastTacPixelX > TacPixelX;
				bool scrolled_right = LastTacPixelX < TacPixelX;
				bool scrolled_up = LastTacPixelY > TacPixelY;
				bool scrolled_down = LastTacPixelY < TacPixelY;

				Rect leftstrip(TacticalRect.X, TacticalRect.Y, panwidth, TacticalRect.Height);
				Rect rightstrip(TacticalRect.X + TacticalRect.Width - panwidth, TacticalRect.Y, panwidth, TacticalRect.Height);
				Rect leftclip = Intersect(leftstrip, TacticalRect);
				Rect rightclip = Intersect(rightstrip, TacticalRect);

				Rect topstrip;
				Rect bottomstrip;
				if (scrolled_left) {
					int strip_x = TacticalRect.X + abs(xoffset);
					topstrip = Rect(strip_x, TacticalRect.Y, TacticalRect.Width - panwidth, panheight);
					bottomstrip = Rect(strip_x, TacticalRect.Y + TacticalRect.Height - panheight, TacticalRect.Width - panwidth, panheight);
				} else if (scrolled_right) {
					topstrip = Rect(TacticalRect.X, TacticalRect.Y, TacticalRect.Width - panwidth, panheight);
					bottomstrip = Rect(TacticalRect.X, TacticalRect.Y + TacticalRect.Height - panheight, TacticalRect.Width - panwidth, panheight);
				} else {
					topstrip = Rect(TacticalRect.X, TacticalRect.Y, TacticalRect.Width, panheight);
					bottomstrip = Rect(TacticalRect.X, TacticalRect.Y + TacticalRect.Height - panheight, TacticalRect.Width, panheight);
				}
				Rect topclip = Intersect(topstrip, TacticalRect);
				Rect bottomclip = Intersect(bottomstrip, TacticalRect);

				Point2D offset;
				offset.Y = scrolled_up ? panheight : 0;
				offset.X = scrolled_left ? panwidth : 0;
				Rect bounds(TacticalRect.X + offset.X, TacticalRect.Y + offset.Y, TacticalRect.Width - panwidth, TacticalRect.Height - panheight);


				Rect xpanrect(0, 0, 0, 0);
				Rect ypanrect(0, 0, 0, 0);
				if (scrolled_left) {
					xpanrect = leftclip;
				} else if (scrolled_right) {
					xpanrect = rightclip;
				}
				if (scrolled_up) {
					ypanrect = topclip;
				} else if (scrolled_down) {
					ypanrect = bottomclip;
				}
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				FrameCost::Add(FrameCost::DirtyRects, DirtyAreas.Count());
				FrameCost::Add(FrameCost::DirtyCells, CellRedrawCount);
				FrameCost::Add(FrameCost::FullRedraws, fullredraw ? 1 : 0);
#if defined(YR_X64_DX11)
				if (FrameCost::active) FrameCost::metrics[FrameCost::RedrawReasons] |= redrawReasons;
#endif
#endif
				Wipe_Depth(fullredraw, xoffset, yoffset, bounds);
#if defined(YR_X64_DX11)
				{
					FrameCost::Timer shroud_cost(FrameCost::DrawShroud);
					const auto mask = YR::Display::Capture_Shroud(AlphaBuffer, TacticalRect);
					Render_Shroud(xpanrect, ypanrect, bounds, fullredraw);
				}
#else
				Render_Shroud(xpanrect, ypanrect, bounds, fullredraw);
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				FrameCost::Timer tiles_cost(FrameCost::Tiles);
				FrameCost::Timer tile_part(FrameCost::TileBase);
#endif
				Render_Tiles(xpanrect, ypanrect, fullredraw);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				tile_part.Next(FrameCost::TileFog);
#endif
				Render_Fogged_Objects(xpanrect, ypanrect, fullredraw);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				tile_part.Next(FrameCost::TileOverlay);
#endif
				Render_Overlays(xpanrect, ypanrect, fullredraw);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				tile_part.Next(FrameCost::TileTerrain);
#endif
				Render_Terrain(xpanrect, ypanrect, fullredraw);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				tile_part.Next(FrameCost::TileShadow);
#endif
				Render_Tile_Shadows(xpanrect, ypanrect, fullredraw);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				tile_part.Stop();
				tiles_cost.Stop();
				FrameCost::Timer costBuildings(FrameCost::Buildings);
#endif
				Render_Buildings(xpanrect, ypanrect, fullredraw);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				costBuildings.Stop();
#endif

#if defined(YR_X64_DX11)
				// Retire this batch only. An explicit external reset also
				// invalidates pending requests, so do not call it here.
				DirtyAreas.Reset_Active();
#else
				for (int index = DirtyAreas.Count() - 1; index >= 0; index--) {
					DirtyAreas.Delete_Index(index);
				}
#endif

				LogicalSurface->Unlock();
				LogicalSurface = prevlogical;
				CellRedrawCount = 0;
#if defined(YR_X64_DX11)
				if (!pending.Finish([&] { return Terrain_Stamp(*this); },
					[&](const auto& batch) { return YR::Display::Publish_Terrain_Requests(*this, batch); }))
					YR::ECS::groundAudience.Invalidate();
#endif
			}
		}
#if defined(YR_X64_DX11)
		else if (plan) plan->Reset();
#endif
	}

	LastTacticalCoord.X = TacticalCoord.X;
	LastTacticalCoord.Y = TacticalCoord.Y;
	LastTacPixelX = TacPixelX;
	LastTacPixelY = TacPixelY;
#if defined(YR_X64_DX11)
	if (drawpass == DRAW_PASS_PAN) {
		// Even an idle PAN is a boundary. The background can still be
		// invalidated before it copies a retained image to the composite.
		ground.previousX = LastTacPixelX;
		ground.previousY = LastTacPixelY;
		handoff.Publish(*this, ground, false, false);
		return;
	}
#endif

	if (drawpass == DRAW_PASS_BACKGROUND || drawpass == DRAW_PASS_FULL) {
#if defined(YR_X64_DX11)
		YR::Display::SpriteCopyScope copy(LogicalSurface, TacticalRect, TileSurface, TacticalRect);
		if (copy.Copy_Terrain_Base() || LogicalSurface->Blit_From(TacticalRect, *TileSurface, TacticalRect)) copy.Commit();
#else
		LogicalSurface->Blit_From(TacticalRect, *TileSurface, TacticalRect);
#endif
		if (drawpass == DRAW_PASS_BACKGROUND) {
			return;
		}
	}

	if (drawpass == DRAW_PASS_FOREGROUND || drawpass == DRAW_PASS_FULL) {
		int i;

#if defined(YR_X64_DX11)
		{
			YR::Display::SpriteLockScope lock(surface);
			surface->Lock();
		}
#else
		Add_Buildings_To_Selectable(TacticalRect);
		surface->Lock();
#endif
		Surface * savedlogical = LogicalSurface;
		LogicalSurface = surface;
#if defined(YR_X64_DX11)
		// The foreground pass holds a lock but has not borrowed any pixel rows.
		YR::Display::PrimitiveBatchScope primitives(surface);
		{
			YR::Display::SpriteBatchScope sprites(surface);
			YR::Display::BuildingShadowScope shadows(*surface);
			if (YR::Display::sunLight.shadows) YR::Display::Draw_Fogged_Shadows(*surface);
			Add_Buildings_To_Selectable(TacticalRect);
			shadows.Flush();
		}
#endif
		Draw_Waypoints(false);
		Draw_Rally_Points(false);
		Draw_Placement(false);
		IonBlastClass::Draw_All();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		FrameCost::Timer costDrawObjects(FrameCost::DrawObjects);
#endif
		{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			FrameCost::Local::DrawWindow window;
#endif
			Draw_Objects(true);
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		costDrawObjects.Stop();
		YR::Display::Draw_Tactical_Effects(*this, *surface);
#else
		SpotLightClass::Draw_All();
		LaserDrawClass::Draw_All();
		EBolt::FUN_004C2830();
		LineTrail::Process_All();
		RadBeam::Update_All();
#endif
		Draw_Radial_Indicators();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		GameExtensions::LocalScene::Draw();
		AresBounty::Draw(*this);
		GameExtensions::Lines::DrawGroup(*this);
#endif
#if defined(YR_X64_DX11)
		{
			YR::Display::SidebarPanelScope markers(YR::Display::SidebarPanelScope::TacticalMarker);
			BeaconManager.Draw(LogicalSurface, TacticalRect);
		}
#else
		BeaconManager.Draw(LogicalSurface, TacticalRect);
#endif
		Draw_Rubber_Band();
		Draw_Waypoints(true);
		Draw_Rally_Points(true);
		Draw_Placement(true);

		bool planning = Planning_Active();
#if defined(YR_X64_DX11)
		YR::Display::PlanningPass plan;
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		const auto* settings=Map.PendingObject ? nullptr : GameExtensions::Units::Traits(nullptr);
		const bool preview=settings && (settings->flags&YR_DEPLOY_PREVIEW);
		const auto* tiles=static_cast<const ShapeSet*>(DisplayClass::PlacementShapes);
		if ((preview && planning) || GameExtensions::Units::planningHub) Draw_Deploy_Cursor(*this,tiles);
#endif
		if (planning) {
#if defined(YR_X64_DX11)
			YR::Display::SidebarPanelScope markers(YR::Display::SidebarPanelScope::TacticalMarker);
			plan = YR::Display::Draw_Planning_Overlay(timeGetTime());
#else
			Planning_Redraw();
			Planning_Draw_All();
#endif
		}

#if defined(YR_X64_DX11)
		YR::Display::Draw_Tactical_Markers(*this, planning, preview, tiles);
#elif defined(YR_MODERN_BUILD) && defined(_WIN64)
		Draw_Tactical_Markers(*this, planning, preview, tiles);
#else
		Draw_Tactical_Markers(*this, planning, false, nullptr);
#endif

		if (planning) {
#if defined(YR_X64_DX11)
			YR::Display::SidebarPanelScope markers(YR::Display::SidebarPanelScope::TacticalMarker);
			YR::Display::Draw_Planning_Focus(plan);
#else
			Planning_Draw_Remembered();
#endif
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		{
#if defined(YR_X64_DX11)
			YR::Display::SidebarPanelScope markers(YR::Display::SidebarPanelScope::TacticalMarker);
#endif
			GameExtensions::Units::DrawHubs(YR::Display::Draw_Hub_Status,Draw_Hub_Link);
		}
		if (!deployMarkers.empty()) {
			if (preview) YR::Display::Draw_Deploy_Corners(*this);
			else deployMarkers.clear();
		}
#endif

		Draw_Sparkles(TacticalRect, TacticalRect);
#if defined(YR_X64_DX11)
		// Cover terrain and effects before drawing the mission HUD.
		YR::Display::Mask_Native_Map_Edges(*surface);
#endif

		LogicalSurface = savedlogical;
		surface->Unlock();

		int line = 0;
		if (Scen->MissionTimer.Is_Active()) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			const int remaining = Scen->MissionTimer / 15;
			Draw_Timer_Value(0, ColorSchemes[PlayerPtr->Scheme], remaining, Scen->MissionTimerTextCSF,
				nullptr, nullptr, GameExtensions::MissionActions::TimerText(remaining));
#else
			DrawTimer(0, ColorSchemes[PlayerPtr->Scheme], Scen->MissionTimer / 15, Scen->MissionTimerTextCSF, NULL, NULL);
#endif
			++line;
		}
		line = Draw_Super_Weapon_Timers(line);
		int houses = Houses.Count();
		for (i = 0; i < houses; i++) {
			int time = Houses[i]->PowerBlackoutTimer;
			if (time > 0) {
#line 452 "D:\\ra2mdpost\\Tactical.CPP"
				DrawTimer(line, ColorSchemes[Houses[i]->Scheme], time / 15, StringTable::LoadString("MSG:BlackoutTimer", NULL, __FILE__, __LINE__), NULL, NULL);
				line++;
			}
		}

		Draw_Screen_Text(ScreenText);

		IsFirstRender = false;
		IsToRedraw = false;
	}
}

#include "audtimer.h"

// FUNCTION: GAMEMD 0x006D4B50
void Tactical::DrawTimer(int index, ColorScheme * scheme, int time, wchar_t const * text, unsigned __int64 * flashtime, bool * flashstate)
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
{
	Draw_Timer_Value(index, scheme, time, text, flashtime, flashstate, NULL);
}

static void Draw_Timer_Value(int index, ColorScheme * scheme, int time, wchar_t const * text,
    unsigned __int64 * flashtime, bool * flashstate, wchar_t const * value)
#endif
{
	wchar_t buf1[256];
	wchar_t buf2[256];
	wchar_t buf3[256];
	BitFont * font = Font_From_TPF((TextPrintType)0x4618);

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Never rescale formatted mission values or the percentage flash sentinel.
	if (!value) time = GameExtensions::Battle::LocalUI::Seconds(time, Options.GameSpeed,
		FPSCounter::CurrentFrameRate, Session.Type != GAME_NORMAL && Session.Type != GAME_SKIRMISH);
#endif
	int total_minutes = time / 60;
	int hours = total_minutes / 60;
	int seconds = time % 60;
	int minutes = total_minutes % 60;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (value) {
		_snwprintf_s(buf2, 256, _TRUNCATE, L"%ls  ", text ? text : L"");
		_snwprintf_s(buf3, 256, _TRUNCATE, L"%ls", value);
	} else if (hours) {
#else
	if (hours) {
#endif
		swprintf(buf1, L"%s  %d:%02d:%02d", text, hours, minutes, seconds);
		swprintf(buf2, L"%s  ", text);
		swprintf(buf3, L"%d:%02d:%02d", hours, minutes, seconds);
	} else {
		swprintf(buf1, L"%s  %02d:%02d", text, minutes, seconds);
		swprintf(buf2, L"%s  ", text);
		swprintf(buf3, L"%02d:%02d", minutes, seconds);
	}

	int width = 0;
	font->GetTextDimension(buf3, &width, NULL, TacticalRect.Width);

	ColorScheme * flash = scheme;
	if (time == 0 && flashtime && flashstate) {
		if (*flashtime <= AudioGetTime()) {
			*flashtime = AudioGetTime() + 1000;
			*flashstate = !*flashstate;
		}
		if (*flashstate) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			const int blink = GameExtensions::Battle::LocalUI::Blink(5, ColorSchemes.Count());
			if (blink >= 0 && ColorSchemes[blink]) flash = ColorSchemes[blink];
#else
			flash = ColorSchemes[5];
#endif
		}
	}

	Point2D pt1(TacticalRect.Width - width - 3, TacticalRect.Height - (font->field_1C + 2) * (index + 1));
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	{
		Rect textBounds = CompositeSurface->Get_Rect();
		Fancy_Text_Print_Wide(L"%ls", CompositeSurface, &textBounds, &pt1, scheme, 0, TextPrintType(0x4618), buf2);
	}
#else
	Fancy_Text_Print_Wide(buf2, CompositeSurface, &CompositeSurface->Get_Rect(), &pt1, scheme, 0, TextPrintType(0x4618));
#endif

	Point2D pt2(TacticalRect.Width - 3, TacticalRect.Height - (font->field_1C + 2) * (index + 1));
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	{
		Rect textBounds = CompositeSurface->Get_Rect();
		// Percentage text already contains a literal '%' and is not a format string.
		Fancy_Text_Print_Wide(L"%ls", CompositeSurface, &textBounds, &pt2, flash, 0, TextPrintType(0x4618), buf3);
	}
#else
	Fancy_Text_Print_Wide(buf3, CompositeSurface, &CompositeSurface->Get_Rect(), &pt2, flash, 0, TextPrintType(0x4618));
#endif
}

// FUNCTION: GAMEMD 0x006D4DB0
void Tactical::Set_Caption_Text(wchar_t const * text, int frame)
{
	if (!text) {
		Clear_Caption_Text();
	} else {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		wcsncpy_s(ScreenText, text, _TRUNCATE);
#else
		wcscpy(ScreenText, text);
#endif
	}
	EndGameGraphicsFrame = frame;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (text && frame >= 0 && !Debug_Map && CompositeSurface && VisibleSurface) {
		// A scenario may enter its speech wait before the next tactical render.
		Draw_Screen_Text(ScreenText);
		Update_Visible_Surface(false, CompositeSurface);
		static_cast<DSurface *>(VisibleSurface)->Present_Window_Frame();
	}
#endif
}

// FUNCTION: GAMEMD 0x006D4E00
void Tactical::Clear_Caption_Text(void)
{
	EndGameGraphicsFrame = -1;
	ScreenText[0] = L'\0';
}

// FUNCTION: GAMEMD 0x006D4E20
void Tactical::Draw_Screen_Text(wchar_t const * text)
{
	if (Debug_Map) {
		return;
	}
	if (text == NULL || wcslen(text) == 0) {
		if (EndGameGraphicsFrame == -1) {
			return;
		}
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!CompositeSurface || CompositeSurface->Bytes_Per_Pixel() != 2) {
#else
	if (!CompositeSurface->Is_Direct_Draw()) {
#endif
		return;
	}

	int frame = EndGameGraphicsFrame;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (frame >= 0 && AresUI::BannerColors()) {
		auto *shape = AresUI::Banner();
		if (shape && frame < shape->Get_Count() && shape->GetFrameBounds(frame).Is_Valid() && shape->GetPixels(frame)) {
#if defined(YR_X64_DX11)
			YR::Display::SidebarPanelScope banner(YR::Display::SidebarPanelScope::TacticalMarker);
#endif
			Point2D point(TacticalRect.X + (TacticalRect.Width - shape->Get_Width()) / 2,
				TacticalRect.Y + (TacticalRect.Height - shape->Get_Height()) / 2);
			Draw_Shape(*CompositeSurface, *AresUI::BannerColors(), (ShapeSet const *)shape, frame, point, TacticalRect);
			return;
		}
#else
	if (frame != -1 && FileSystem::GRFXTXT_Convert && FileSystem::GRFXTXT_SHP && FileSystem::GRFXTXT_SHP->Get_Count() > frame) {
		Point2D point((TacticalRect.Width - FileSystem::GRFXTXT_SHP->Get_Width()) / 2, (TacticalRect.Height - FileSystem::GRFXTXT_SHP->Get_Height()) / 2);
		Draw_Shape(*CompositeSurface, *FileSystem::GRFXTXT_Convert, (ShapeSet const *)FileSystem::GRFXTXT_SHP, frame, point, TacticalRect);
		return;
#endif
	}

	if (text && wcslen(text) > 0) {
		Rect rect = TacticalRect;
		unsigned color = DSurface::Build_Hicolor_Pixel(255, 255, 255);
		BitFont * font = BitFont::Instance;
		int width;
		int height;
		font->GetTextDimension(text, &width, &height, rect.Width);

		int x = rect.X + (rect.Width - width) / 2;
		int y = rect.Y + (rect.Height - height) / 2;
		LTRBStruct bounds = { rect.X, rect.Y, rect.X + rect.Width, rect.Y + rect.Height };
		font->SetClipMode(true);
		font->SetBounds(&bounds);
		font->SetColor(color);
		BitText::Instance->Print(font, CompositeSurface, text, x, y, 0, 0);
	}
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/render_placement_grid.inc"
#endif

// FUNCTION: GAMEMD 0x006D5030
void Tactical::Draw_Placement(bool drawtrans)
{
#if defined(YR_X64_DX11)
	YR::Display::SidebarPanelScope markers(YR::Display::SidebarPanelScope::TacticalMarker);
#endif
	Cell start = Cell(0, 0);
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
	Cell dims;
#endif
	if (Map.PendingObject != NULL) {
		Point2D mouse = MouseCursor->Get_Mouse_Point();
#if defined(YR_X64_DX11)
		if (!YR::Display::Battlefield_Contains(mouse.X, mouse.Y)) {
#else
		if (!TacticalRect.Is_Point_Within(mouse)) {
#endif
			return;
		}

		bool all_valid = true;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (!Debug_Map && PlayerPtr && Map.PendingObject->Fetch_RTTI()==RTTI_BUILDINGTYPE) {
			const auto& form = *static_cast<const BuildingTypeClass*>(Map.PendingObject);
			const Cell origin = Map.ZoneCell + Map.ZoneOffset;
			PlacementSight sight;
			if (drawtrans) Draw_Form_Direction(*this, form, origin, sight);
			if (const auto* grid=GameExtensions::RuleViews::GridStyle()) {
				if (!drawtrans && grid->fill)
					Draw_Placement_Range(*this,const_cast<BuildingTypeClass&>(form),*grid);
				if (!drawtrans && grid->expand)
					GameExtensions::BuildRange::PrepareGrid(*PlayerPtr,form,origin.X,origin.Y);
				if (drawtrans) Draw_Placement_Art(*this, form, origin, *grid);
			}
		}
		all_valid = YR::Display::Draw_Placement_Footprint(*this, *Map.PendingObject, Map.CursorSize,
			Map.ZoneCell + Map.ZoneOffset, drawtrans, start);
#else
		if (Map.PendingObject->Fetch_RTTI() == RTTI_BUILDINGTYPE && ((BuildingTypeClass const *)Map.PendingObject)->IsGate) {
			dims = Cell(3, 3);
			start = Cell(-1, -1);
		} else {
			dims = Map.Get_Occupy_Dimensions(Map.CursorSize);
		}

		for (int cx = start.X; cx < dims.X; cx++) {
			for (int cy = start.Y; cy < dims.Y; cy++) {
				Cell cell = Cell(cx, cy) + Map.ZoneCell + Map.ZoneOffset;
				Coord coord = Coord_Whole(Coord(cell));
				Point2D pixel;
				Coord_To_Pixel(coord, pixel);
				pixel.X = ISO_TILE_PIXEL_W / -2 + pixel.X;
				if (Map.In_Radar(cell)) {
					CellClass * cellptr = &Map[cell];
					all_valid = cellptr->Draw_Placement_Cursor(pixel, TacticalRect, drawtrans) && all_valid;
				}
			}
		}

#endif
		RTTIType rtti = Map.PendingObject->Fetch_RTTI();

		if (Debug_Map && Map.PendingObjectPtr != NULL) {
			Coord coord = Coord(start + Map.ZoneCell + Map.ZoneOffset, 0);
			if (rtti == RTTI_BUILDINGTYPE) {
				coord = Coord_Whole(coord);
			}
			coord.Z = Map.Get_Height_GL(coord);
			Map.PendingObjectPtr->Set_Coord(coord);
			Point2D pixel;
			Coord_To_Pixel(coord, pixel);
			if (rtti != RTTI_ISOTILETYPE) {
				Map.PendingObjectPtr->Editor_Draw_It(pixel, TacticalRect);
			}
		}

		if (all_valid && Map.PendingObjectPtr != NULL && Map.PendingObjectPtr->Fetch_RTTI() == RTTI_BUILDING) {
			BuildingClass * bptr = (BuildingClass *)Map.PendingObjectPtr;
			if (bptr->Class->IsLaserFencePost) {
				Draw_Fence_Placement(drawtrans, Cell(start.X, start.Y) + Map.ZoneCell + Map.ZoneOffset);
			} else if (bptr->Class->IsFirestormWall) {
				Draw_Firestorm_Wall_Placement(drawtrans, Cell(start.X, start.Y) + Map.ZoneCell + Map.ZoneOffset);
			} else if (bptr->Class->ToOverlay != NULL && bptr->Class->ToOverlay->IsWall) {
				Draw_Wall_Placement(drawtrans, Cell(start.X, start.Y) + Map.ZoneCell + Map.ZoneOffset);
			}
		}
	}

	if (!Debug_Map && Map.CurrentBuildingTypeCopy) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		YR::Display::Draw_Placement_Footprint(*this, *Map.CurrentBuildingTypeCopy, Map.CurrentFoundationCopy_Data,
			Map.CurrentFoundationCopy_CenterCell + Map.CurrentFoundationCopy_TopLeftOffset, drawtrans, start);
#else
		if (Map.CurrentBuildingTypeCopy->Fetch_RTTI() == RTTI_BUILDINGTYPE && ((BuildingTypeClass const *)Map.CurrentBuildingTypeCopy)->IsGate) {
			dims = Cell(3, 3);
			start = Cell(-1, -1);
		} else {
			dims = Map.Get_Occupy_Dimensions(Map.CurrentFoundationCopy_Data);
		}
		for (int cx = start.X; cx < dims.X; cx++) {
			for (int cy = start.Y; cy < dims.Y; cy++) {
				Cell cell = Cell(cx, cy) + Map.CurrentFoundationCopy_CenterCell + Map.CurrentFoundationCopy_TopLeftOffset;
				Coord coord = Coord_Whole(Coord(cell));
				Point2D pixel;
				Coord_To_Pixel(coord, pixel);
				pixel.X = ISO_TILE_PIXEL_W / -2 + pixel.X;
				if (Map.In_Radar(cell)) {
					CellClass * cellptr = &Map[cell];
					cellptr->Draw_Placement_Cursor(pixel, TacticalRect, drawtrans);
				}
			}
		}
#endif
	}
}

#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
// FUNCTION: GAMEMD 0x006D5730
void Tactical::Draw_Fence_Placement(bool drawtrans, Cell cell)
{
	for (int index = 0; index < FACING_COUNT; index += FACING_COUNT / 4) {
		Cell scan = cell;
		int count = 0;
		int range = ((BuildingClass *)Map.PendingObjectPtr)->Class->ThreatRange >> 8;
		if (range <= 0) {
			continue;
		}

		FacingType facing = (FacingType)index;
		BuildingClass * building;
		bool found = false;
		while (true) {
			scan = Adjacent_Cell(scan, facing);
			building = Map[scan].Cell_Building();
			if (building) {
				found = true;
				break;
			}
			CellClass * nearby = &Map[scan];
			if (nearby->Cell_Terrain(false) || nearby->Ramp > 0 || nearby->Passability != PASSABLE_LAND || ++count >= range) {
				break;
			}
		}
		if (found && building->Class->IsLaserFencePost && building->House->Is_Player_Control() && count > 0) {
			int flags = drawtrans ? (SHAPE_ZERO_ALPHA | SHAPE_WIN_REL | SHAPE_CENTER | SHAPE_TRANSLUCENT75)
				: (SHAPE_NONZERO_ALPHA | SHAPE_WIN_REL | SHAPE_CENTER | SHAPE_TRANSLUCENT75);
			Cell drawcell = Adjacent_Cell(cell, facing);
			for (int i = 0; i < count; ++i, drawcell = Adjacent_Cell(drawcell, facing)) {
				int height = (ISO_TILE_PIXEL_H / 2) * Map[drawcell].Height;
				int zheight = (ISO_TILE_PIXEL_H / 2) * Map[drawcell].Height;
				Point2D cursor_offset(ISO_TILE_PIXEL_W / 2, -1 - height);
				int zoff = -2 - zheight;
				Coord coord = Coord_Whole(drawcell.As_Coord());
				Point2D tile_origin;
				Coord_To_Pixel(coord, tile_origin);
				tile_origin.X -= ISO_TILE_PIXEL_W / 2;
				int px = tile_origin.X + cursor_offset.X;
				int py = cursor_offset.Y + tile_origin.Y;
				Point2D point(px, py);
				Draw_Shape(*LogicalSurface, *NormalDrawer, (ShapeSet const *)DisplayClass::PlacementShapes, 0, point,
					TacticalRect, (ShapeFlags_Type)flags, 0, zoff);
			}
		}
	}
}

// FUNCTION: GAMEMD 0x006D59D0
void Tactical::Draw_Firestorm_Wall_Placement(bool drawtrans, Cell cell)
{
	for (int index = 0; index < FACING_COUNT; index += FACING_COUNT / 4) {
		Cell scan = cell;
		int count = 0;
		BuildingTypeClass * type = ((BuildingClass *)Map.PendingObjectPtr)->Class;
		int range = type->ThreatRange >> 8;

		FacingType facing = (FacingType)index;
		bool found = false;
		for (; count < range; count++) {
			scan = Adjacent_Cell(scan, facing);
			BuildingClass * building = Map[scan].Cell_Building();
			if (building != NULL && building->Class->IsFirestormWall && building->House->Is_Player_Control()) {
				found = true;
				break;
			}
			if (!Map[scan].Is_Clear_To_Build(type->Speed, type, PlayerPtr)) {
				break;
			}
		}

		if (found && count > 0) {
			int flags = drawtrans ? (SHAPE_ZERO_ALPHA | SHAPE_WIN_REL | SHAPE_CENTER | SHAPE_TRANSLUCENT75)
				: (SHAPE_NONZERO_ALPHA | SHAPE_WIN_REL | SHAPE_CENTER | SHAPE_TRANSLUCENT75);
			Cell drawcell = Adjacent_Cell(cell, facing);
			for (int i = 0; i < count; ++i, drawcell = Adjacent_Cell(drawcell, facing)) {
				int height = (ISO_TILE_PIXEL_H / 2) * Map[drawcell].Height;
				int zheight = (ISO_TILE_PIXEL_H / 2) * Map[drawcell].Height;
				Point2D cursor_offset(ISO_TILE_PIXEL_W / 2, -1 - height);
				int zoff = -2 - zheight;
				Coord coord = Coord_Whole(Coord(drawcell));
				Point2D tile_origin;
				Coord_To_Pixel(coord, tile_origin);
				tile_origin.X -= ISO_TILE_PIXEL_W / 2;
				int px = tile_origin.X + cursor_offset.X;
				int py = cursor_offset.Y + tile_origin.Y;
				Point2D point(px, py);
				Draw_Shape(*LogicalSurface, *NormalDrawer, (ShapeSet const *)DisplayClass::PlacementShapes, 0, point,
					TacticalRect, (ShapeFlags_Type)flags, 0, zoff);
			}
		}
	}
}

// FUNCTION: GAMEMD 0x006D5C50
void Tactical::Draw_Wall_Placement(bool drawtrans, Cell cell)
{
	OverlayTypeClass const * to_overlay = ((BuildingClass *)Map.PendingObjectPtr)->Class->ToOverlay;
	if (to_overlay == 0) {
		return;
	}

	for (int index = 0; index < FACING_COUNT; index += FACING_COUNT / 4) {
		FacingType facing = (FacingType)index;
		Cell scan = cell;
		int count = 0;
		BuildingTypeClass * type = ((BuildingClass *)Map.PendingObjectPtr)->Class;
		int range = type->ThreatRange >> 8;
		if (range <= 0) {
			continue;
		}
		bool found = false;
		for (; count < range; count++) {
			scan = Adjacent_Cell(scan, facing);
			CellClass * cellptr = &Map[scan];
			if (cellptr->Overlay != OVERLAY_NONE && to_overlay->HeapID == cellptr->Overlay && PlayerPtr->HeapID == Map[scan].Owner) {
				found = true;
				break;
			}
			if (!Map[scan].Is_Clear_To_Build(type->Speed, type, PlayerPtr)) {
				break;
			}
		}

		if (found && count > 0) {
			int flags = drawtrans ? (SHAPE_ZERO_ALPHA | SHAPE_WIN_REL | SHAPE_CENTER | SHAPE_TRANSLUCENT75)
				: (SHAPE_NONZERO_ALPHA | SHAPE_WIN_REL | SHAPE_CENTER | SHAPE_TRANSLUCENT75);
			Cell drawcell = cell;
			drawcell = Adjacent_Cell(drawcell, facing);
			for (int i = 0; i < count; i++, drawcell = Adjacent_Cell(drawcell, facing)) {
				int height = (ISO_TILE_PIXEL_H / 2) * Map[drawcell].Height;
				int zoff = (ISO_TILE_PIXEL_H / 2) * Map[drawcell].Height;
				Point2D cursor_offset(ISO_TILE_PIXEL_W / 2, -1 - height);
				zoff = -2 - zoff;
				Coord coord = Coord_Whole(Coord(drawcell));
				Point2D tile_origin;
				Coord_To_Pixel(coord, tile_origin);
				tile_origin.X -= ISO_TILE_PIXEL_W / 2;
				Point2D point;
				point.X = tile_origin.X + cursor_offset.X;
				point.Y = tile_origin.Y + cursor_offset.Y;
				Draw_Shape(*LogicalSurface, *NormalDrawer, (ShapeSet const *)DisplayClass::PlacementShapes, 0, point,
					TacticalRect, (ShapeFlags_Type)flags, 0, zoff);
			}
		}
	}
}

#endif

// FUNCTION: GAMEMD 0x006D5F30
bool Tactical::Blit_Tiles(void)
{
	return(LogicalSurface->Blit_From(TacticalRect, *TileSurface, TacticalRect));
}

#if defined(YR_X64_DX11)
void Tactical::Retire_Viewport_Input(bool planes)
{
	if (this != TacticalMap) return;
	// Cropping changes the pointer transform but not the world-space hit
	// list. Replacing the drawing planes also retires that list's prefix.
	if (planes) {
		Retire_Pointer_Images();
		SelectableCount = 0;
	}
	if (Map.IsRubberBand || Map.IsTentative) {
		Map.IsRubberBand = Map.IsTentative = false;
		drag_select_aborted = true;
	}
	End_Rubber_Band();
	YR::Display::battleCapture.ChangeCamera(planes);
}
#endif

// FUNCTION: GAMEMD 0x006D5F60
void Tactical::Set_View_Dimensions(Rect const & dimensions)
{
#if defined(YR_X64_DX11)
	// DisplayClass has already assigned TacticalRect. Compare against the
	// last installed dimensions, never against that incoming rectangle.
	if (dimensions != TacticalDimensions) Retire_Viewport_Input(true);
#endif
	TacticalDimensions = dimensions;
	Set_Tactical_Position(DesiredTacticalCoord);
}

// FUNCTION: GAMEMD 0x006D6000
void Tactical::Set_Tactical_Position(Point2D const & point)
{
	Point2D clamped = point;
	Point2D result;
	if (Clamp_To_Tactical_Rect(clamped) && !Debug_Map) {
		result = clamped;
	} else {
		result = point;
	}
	TacticalCoord = result;
	DesiredTacticalCoord = result;
	Update_Visible_Cells();
	IsToRedraw = true;
}

// FUNCTION: GAMEMD 0x006D6070
void Tactical::Set_Tactical_Position(Coord const & coord)
{
	Point2D pixel;
	Coord_To_Pixel(coord, pixel);
	pixel.X += TacPixelX;
	pixel.Y += TacPixelY;
	Set_Tactical_Position(pixel);
}

// FUNCTION: GAMEMD 0x006D6170
Point2D Tactical::Get_Tactical_Position(void)
{
	return(TacticalCoord);
}

// FUNCTION: GAMEMD 0x006D6190
Point2D Tactical::Get_Relative_Tactical_Position(void)
{
	Point2D tac_offset = Point2D(TacPixelX, TacPixelY);
	return(TacticalCoord - tac_offset);
}

// FUNCTION: GAMEMD 0x006D61C0
void Tactical::Rectangular_To_Isometric(int xin, int yin, int & xout, int & yout)
{
	xout = xin * 60 / 2;
	yout = xin * 30 / 2;
	xout += yin * 60 / -2;
	yout += yin * 30 / 2;
}

// FUNCTION: GAMEMD 0x006D6220
void Tactical::Isometric_To_Rectangular(int xin, int yin, int & xout, int & yout)
{
	xout = ((60 / 2) * yin + (30 / 2) * xin) / 576 - (MAP_CELL_W * CELL_LEPTON_W / 2);
	yout = ((60 / 2) * yin - (30 / 2) * xin) / 576 + (MAP_CELL_W * CELL_LEPTON_W / 2);
}

// FUNCTION: GAMEMD 0x006D6280
void Tactical::Cell_To_Rectangular(int xin, int yin, int & xout, int & yout)
{
	int xsh = xin << 8;
	int ysh = yin << 8;
	xout = ((60 / 2) * ysh + (30 / 2) * xsh) / 576 - (MAP_CELL_W * CELL_LEPTON_W / 2);
	yout = ((60 / 2) * ysh - (30 / 2) * xsh) / 576 + (MAP_CELL_W * CELL_LEPTON_W / 2);
}

// FUNCTION: GAMEMD 0x006D62E0
void Tactical::Lepton_To_Map_Pixel(int xin, int yin, int & xout, int & yout)
{
	Rectangular_To_Isometric(xin, yin, xout, yout);

	xout = xout / 256;
	yout = yout / 256;

	// Keep the projected X nonnegative before preview pixels are divided by 60.
	xout += (60 / 2) * MAP_CELL_W;
}

// FUNCTION: GAMEMD 0x006D6370
void Tactical::Cell_To_Rectangular_Centered(int xin, int yin, int & xout, int & yout)
{
	static int xoff = -1;
	static int yoff = -1;

	int x, y;
	Cell_To_Rectangular(xin, yin, x, y);

	if (xoff == -1 && yoff == -1) {
		xoff = -(MAP_CELL_W * CELL_LEPTON_W / 2);
		yoff = (MAP_CELL_W * CELL_LEPTON_W / 2);
	}

	x -= xoff;
	y -= yoff;

	xout = x;
	yout = y;
}

static inline void Set_Ground_Position(Coord & coord, Point2D const & point)
{
	coord.X = point.X;
	coord.Y = point.Y;
	coord.Z = 0;
}

// FUNCTION: GAMEMD 0x006D6410
Cell Tactical::Coord_To_Cell(Coord const & coord)
{
	Cell cell = coord.As_Cell();
	Coord center(cell);

	bool isbridge = Map[cell].IsBridgeSurface;
	int baseheight = Map[cell].Height;

	Coord origin;
	Set_Ground_Position(origin, Point2D(center.X + CELL_LEPTON_W * 6, center.Y + CELL_LEPTON_H * 6));
	Coord scan = origin;

	Cell scancell = cell;
	while (true) {
		scan -= Coord(8, 8, 0);
		scancell = scan;

		CellClass *cellptr = &Map[scancell];
		int heightdiff = cellptr->Height - baseheight;
		if (isbridge) {
			heightdiff += BRIDGE_CELL_HEIGHT * cellptr->IsUnderBridge;
		}

		Cell projected = Coord(scan - Coord(heightdiff * (CELL_LEPTON_H / 2), heightdiff * (CELL_LEPTON_H / 2)));
		if (projected.X <= cell.X && projected.Y <= cell.Y) {
			return(scancell);
		}
		if (scancell == cell) {
			return(cell);
		}
	}
}

#if defined(YR_X64_DX11)
namespace {
thread_local YR::Display::PointerTotals pointerTotals;

inline bool Skip_Pointer_Group(int& index, int count, YR::ECS::PointerBands::Mask area) noexcept
{
    if (index % YR::ECS::PointerBands::stride) return false;
    const int skip = shown->bands.Reject(index, count, area);
    if (!skip) return false;
    pointerTotals.skipped += skip;
    index += skip - 1; // continue enters the next group in native order
    return true;
}

YR::ECS::PointerRay::Surface Read_Pointer_Surface(Tactical& camera, const Point2D& xy,
    const Point2D& scroll, YR::ECS::PointerRay::Tile position)
{
    using YR::Common::Space::Lookup;
    constexpr int step = ISO_TILE_PIXEL_H / 2;
    const auto* tile = Lookup(Map, Cell(position.x, position.y));
    if (!tile) return {};
    const int ground = int(tile->Height) * step;
    if (!tile->IsUnderBridge) return {ground};

    const bool horizontal = tile->IsBridgeEastWest;
    const auto adjacent = [&](FacingType dir) { return Lookup(Map, ::Adjacent_Cell(tile->CellID, dir)); };
    const Coord topCoord = Coord(tile->CellID) - Coord(CELL_LEPTON_W / 2, CELL_LEPTON_H / 2, 0);
    const Point2D absolute = camera.Coord_To_Pixel_Absolute(topCoord);
    Point2D top = absolute - scroll;
    top.Y -= ground;
    if (top.Y <= xy.Y) {
        // South exit precedes east, including a shallow approach to the deck.
        const auto* south = adjacent(FACING_S);
        if ((!south || !south->IsUnderBridge) &&
            (horizontal || abs(int(tile->Height) - (south ? int(south->Height) : 0)) <= 1)) return {0, 0, 1};
        const auto* east = adjacent(FACING_E);
        if ((!east || !east->IsUnderBridge) &&
            (!horizontal || abs(int(tile->Height) - (east ? int(east->Height) : 0)) <= 1)) return {0, 1, 0};
    }
    const auto* end = adjacent(horizontal ? FACING_N : FACING_W);
    const int dx = (xy.X - top.X) / 2, dy = xy.Y - top.Y;
    const bool deck = (end && end->IsUnderBridge) || (horizontal ? dy - dx : dy + dx) > step;
    return {ground + (deck ? BRIDGE_CELL_HEIGHT * step : 0)};
}

Cell Project_Pointer_Cell(Tactical& camera, const Point2D& local, const Point2D& scroll, Coord* ground)
{
    static_assert(CELL_LEPTON_W == CELL_LEPTON_H);
    using Ray = YR::ECS::PointerRay;
    const auto origin = local + scroll;
    const auto hit = Ray::Trace<CELL_LEPTON_W, ISO_TILE_PIXEL_H, 12>(
        [&](int d) {
            const auto p = camera.Pixel_To_Lepton(Point2D(origin.X, origin.Y + d));
            return Ray::Sample{p.X, p.Y};
        },
        [&](Ray::Tile at) { return Read_Pointer_Surface(camera, local, scroll, at); });
    ++pointerTotals.terrain;
    pointerTotals.terrainCells += hit.cells;
    pointerTotals.samples += hit.samples;
    if (ground) {
        // Exactly Pixel_To_Coord's bounds and unraised ground plane.
        *ground = local.X < TacticalDimensions.Width && local.Y < TacticalDimensions.Height + TacticalDimensions.Y
            ? Coord(hit.ground.x, hit.ground.y, 0) : COORD_NONE;
    }
    return Cell(hit.at.x, hit.at.y);
}
} // namespace

YR::Display::PointerTotals YR::Display::Read_Pointer_Totals() noexcept { return pointerTotals; }
#endif

// FUNCTION: GAMEMD 0x006D6590
Cell Tactical::Pixel_To_Cell(Point2D const &point)
{
#if defined(YR_X64_DX11)
    return Project_Pointer_Cell(*this, point - TacticalRect.Top_Left(), Point2D(TacPixelX, TacPixelY), nullptr);
#else
	Point2D lepton = Pixel_To_Lepton(point + Point2D(TacPixelX, TacPixelY) - TacticalRect.Top_Left());

	Cell fallback(lepton.X / CELL_LEPTON_W, lepton.Y / CELL_LEPTON_H);

	// Project the offset within the first cell before scanning the terrain.
	Point2D abspixel;
	Coord_To_Pixel(Coord(lepton.X & (CELL_LEPTON_W - 1), lepton.Y & (CELL_LEPTON_H - 1), 0), abspixel);
	Point2D xy = point - TacticalRect.Top_Left();

	Point2D scan = xy;
	const int scan_height = 12 * (ISO_TILE_PIXEL_H / 2);
	scan.Y += scan_height;

	int count = 0;
	while (count < scan_height) {
		abspixel = scan + Point2D(TacPixelX, TacPixelY);

		Point2D scanlepton = Pixel_To_Lepton(abspixel);
		Cell cell(scanlepton.X / CELL_LEPTON_W, scanlepton.Y / CELL_LEPTON_H);

		CellClass *cellptr = &Map[cell];
		int celly = scan.Y - cellptr->Height * (ISO_TILE_PIXEL_H / 2);

		if (cellptr->IsUnderBridge) {
			CellClass &east = cellptr->Adjacent_Cell(FACING_E);
			CellClass &south = cellptr->Adjacent_Cell(FACING_S);

			bool north_end = (cellptr->IsBridgeEastWest) && !(cellptr->Adjacent_Cell(FACING_N).IsUnderBridge);
			bool west_end = !(cellptr->IsBridgeEastWest) && !(cellptr->Adjacent_Cell(FACING_W).IsUnderBridge);
			bool south_end = (cellptr->IsBridgeEastWest) && !(south.IsUnderBridge);
			bool east_end = !(cellptr->IsBridgeEastWest) && !(east.IsUnderBridge);
			bool east_approach =
				(cellptr->IsBridgeEastWest) && abs(cellptr->Height - east.Height) <= 1 && !(east.IsUnderBridge);
			bool south_approach =
				!(cellptr->IsBridgeEastWest) && abs(cellptr->Height - south.Height) <= 1 && !(south.IsUnderBridge);

			Coord topcoord = Coord(cellptr->CellID) - Coord(CELL_LEPTON_W / 2, CELL_LEPTON_H / 2, 0);
			Point2D top;
			Coord_To_Pixel(topcoord, top);
			top.Y += ISO_TILE_PIXEL_H * cellptr->Height / -2;

			if (top.Y <= xy.Y) {
				if (south_end || south_approach) {
					fallback = cell + Cell(0, 1);
					break;
				}
				if (east_end || east_approach) {
					fallback = cell + Cell(1, 0);
					break;
				}
			}

			if (north_end || west_end) {
				int dx = xy.X - top.X;
				int dy = xy.Y - top.Y;
				if ((north_end && dy - dx / 2 > ISO_TILE_PIXEL_H / 2) ||
					(west_end && dx / 2 + dy > ISO_TILE_PIXEL_H / 2)) {
					celly -= ((cellptr->IsUnderBridge) ? BRIDGE_CELL_HEIGHT * (ISO_TILE_PIXEL_H / 2) : 0);
				}
			} else {
				celly -= ((cellptr->IsUnderBridge) ? BRIDGE_CELL_HEIGHT * (ISO_TILE_PIXEL_H / 2) : 0);
			}
		}

		if (celly <= xy.Y) {
			fallback = cell;
			break;
		}

		scan.Y--;
		count++;
	}

	return fallback;
#endif
}

// FUNCTION: GAMEMD 0x006D6A90
int Tactical::Get_Cell_Height(Coord const & coord)
{
	CellClass *cellptr = &Map[coord];
	return(cellptr->Get_Height(coord));
}

// FUNCTION: GAMEMD 0x006D6AD0
int Tactical::Get_Cell_Ramp(Coord const & coord)
{
	return(Map[coord].Ramp);
}

// FUNCTION: GAMEMD 0x006D6AF0
void Tactical::Add_Shadow_Control(ShadowControlClass control)
{
	ShadowControlClass *ctrl = new ShadowControlClass(control);
	ShadowControls.Add(ctrl);
}

// FUNCTION: GAMEMD 0x006D6BB0
CellClass * Tactical::Find_Bridge_Owner_Cell(Cell const & cell)
{
	CellClass * cellptr;
	Cell scan;
	int i;

	// Scan south along the two columns an east-west span could reach this cell from.
	scan = cell + Cell(2, 0);
	for (i = 0; i < 5; ++i) {
		cellptr = &Map[scan];
		if (cellptr->IsBridgeDeck && cellptr->Overlay && cellptr->IsBridgeEastWest) {
			return(cellptr);
		}
		scan.Y++;
	}

	scan = cell + Cell(1, 0);
	for (i = 0; i < 5; ++i) {
		cellptr = &Map[scan];
		if (cellptr->IsBridgeDeck && cellptr->Overlay && cellptr->IsBridgeEastWest) {
			return(cellptr);
		}
		scan.Y++;
	}

	// Then scan east along the two rows a north-south span could reach it from.
	scan = cell + Cell(0, 2);
	for (i = 0; i < 5; ++i) {
		cellptr = &Map[scan];
		if (cellptr->IsBridgeDeck && cellptr->Overlay && !cellptr->IsBridgeEastWest) {
			return(cellptr);
		}
		scan.X++;
	}

	scan = cell + Cell(0, 1);
	for (i = 0; i < 5; ++i) {
		cellptr = &Map[scan];
		if (cellptr->IsBridgeDeck && cellptr->Overlay && !cellptr->IsBridgeEastWest) {
			return(cellptr);
		}
		scan.X++;
	}

	return(NULL);
}

#if defined(YR_X64_DX11)
static void Draw_Ground_Overlays(Tactical& camera, const Rect& area, int ordinal)
{
	const Rect cliprect = Intersect(TacticalRect, area);
	if (!cliprect.Is_Valid()) return;
	// A shadow can hit the clip even when its body misses. Preserve the
	// reverse row order, with all shadows after all bodies.
	static thread_local std::vector<Cell> scratch;
	std::vector<Cell> nested;
	auto& shadowCells = scratch.empty() ? scratch : nested;
	const auto world = YR::ECS::WorldLifetime();
	YR::Display::Walk_Terrain<YR::ECS::GroundPass::Overlay>(camera, area, [&](const YR::Display::TerrainSample& site) {
		auto& tile = Map[site.id];
		if (tile.Overlay == OVERLAY_NONE) return;
		if (Scen && Scen->Special.IsFogOfWar && tile.IsFogged && !Debug_Map && !YR::Spawn::Replay::drawingFullMap) return;
		const auto* type = OverlayTypes[tile.Overlay];
		if (type->IsRubble && !tile.Rubble && !type->IsTiberium && !type->IsCrate) return;
		shadowCells.push_back(site.id);
		FrameCost::Timer body(type->IsTiberium ? FrameCost::OverlayResource : FrameCost::OverlayOther);
		FrameCost::Add(type->IsTiberium ? FrameCost::OverlayResources : FrameCost::OverlayOthers);
		if (!Intersect(cliprect, tile.Overlay_Render_Rect_At(site.Bounds(camera, tile))).Is_Valid()) return;
		tile.Draw_Overlay(site.Draw(camera), cliprect);
	}, ordinal);
	FrameCost::Timer shadows(FrameCost::OverlayShadow, !shadowCells.empty());
	const bool project = !shadowCells.empty() && YR::ECS::SimulationConfigured();
	for (const auto cell : shadowCells) {
		if (world != YR::ECS::WorldLifetime()) break;
		auto& tile = Map[cell];
		if (tile.Overlay == OVERLAY_NONE) continue;
		// Re-resolve the shadow's current coordinate. Only the short cell
		// ID crosses the gap between the two overlay passes.
		const Cell id = tile.Fetch_CellID();
		const auto site = project && id == cell
			? YR::Display::TerrainSample::At(camera, id, YR::ECS::TerrainBand::Point::From(id.X, id.Y))
			: YR::Display::TerrainSample{id, {0, 0}, false};
		if (!Intersect(cliprect, tile.Overlay_Shadow_Render_Rect_At(site.Bounds(camera, tile))).Is_Valid()) continue;
		tile.Draw_Overlay_Shadow(site.Draw(camera), cliprect);
		FrameCost::Add(FrameCost::OverlayShadows);
	}
	shadowCells.clear();
}
#endif

// FUNCTION: GAMEMD 0x006D6D10
void Tactical::Draw_Overlays(Rect const & area)
{
#if defined(YR_X64_DX11)
	Draw_Ground_Overlays(*this, area, -1);
#else
	Point2D leptons = Pixel_To_Lepton(area.Top_Left() + Point2D(TacPixelX, TacPixelY) - TacticalRect.Top_Left());
	Coord lepton(leptons.X, leptons.Y, 0);
	if (lepton.Y < 0) {
		lepton.Y = 0;
	}
	if (lepton.X < 0) {
		lepton.X = 0;
	}

	Cell origin = Map[lepton].Fetch_CellID();
	Cell base = origin;

	int ycount = area.Height / (ISO_TILE_PIXEL_H / 2) + 20;
	int xcount = area.Width / ISO_TILE_PIXEL_W + 4;

	Rect cliprect = Intersect(TacticalRect, area);
	base.X -= 4;
	base.Y -= 2;

	int ix, iy;
	for (iy = ycount + 1; iy >= 0; iy--) {
		Cell step(iy / 2, (iy + 1) / 2);
		Cell cell = base + step;

		for (ix = xcount; ix > 0; ix--, ++cell.X, --cell.Y) {
			if (Map.In_Radar(cell)) {
				CellClass * cellptr = &Map[cell];
				if (cellptr->Overlay != OVERLAY_NONE) {
					Rect render = cellptr->Overlay_Render_Rect();
					Rect visible = Intersect(cliprect, render);
					if (visible.Is_Valid()) {
						Point2D pixel;
						Coord coord = Coord_Whole(Coord(cell));
						Coord_To_Pixel(coord, pixel);
						pixel.X -= ISO_TILE_PIXEL_W / 2;
						cellptr->Draw_Overlay(pixel, cliprect);
					}
				}
			}
		}
	}

	// Draw shadows after all overlays in the band.
	for (iy = ycount + 1; iy >= 0; iy--) {
		Cell step(iy / 2, (iy + 1) / 2);
		Cell cell = base + step;

		for (ix = xcount; ix > 0; ix--) {
			if (Map.In_Radar(cell)) {
				CellClass * cellptr = &Map[cell];
				if (cellptr->Overlay != OVERLAY_NONE) {
					Rect shadow = cellptr->Overlay_Shadow_Render_Rect();
					Rect visible = Intersect(cliprect, shadow);
					if (visible.Is_Valid()) {
						Point2D pixel;
						Coord coord = Coord_Whole(Coord(cell));
						Coord_To_Pixel(coord, pixel);
						pixel.X -= ISO_TILE_PIXEL_W / 2;
						cellptr->Draw_Overlay_Shadow(pixel, cliprect);
					}
				}
			}
			++cell.X;
			--cell.Y;
		}
	}

#endif
}

// FUNCTION: GAMEMD 0x006D71E0
void Tactical::Draw_Shroud(Rect const & area)
{
#if defined(YR_X64_DX11)
	YR::Display::Draw_Shroud_Cells(*this, area);
	AlphaShapeClass::Draw_All(area);
#else
	Coord lepton(Pixel_To_Lepton(area.Top_Left() + Point2D(TacPixelX, TacPixelY) - TacticalRect.Top_Left()), 0);
	if (lepton.Y < 0) {
		lepton.Y = 0;
	}
	if (lepton.X < 0) {
		lepton.X = 0;
	}

	Cell base = Map[lepton].Fetch_CellID();

	int ycount = area.Height / (ISO_TILE_PIXEL_H / 2) + 17;
	int xcount = area.Width / ISO_TILE_PIXEL_W + 4;

	base.X -= 2;
	Cell cell = base;

	if (MainWindow != NULL) {
		int ix, iy;
		for (iy = 0; iy < ycount; iy++) {
			Cell step(iy / 2, (iy + 1) / 2);
			cell = base + step;

			for (ix = xcount; ix > 0; ix--) {
				if (Map.In_Radar(cell)) {
					CellClass * cellptr = &Map[cell];

					Coord coord = Coord_Whole(Coord(cell));
					Point2D pixel;
					Coord_To_Pixel(coord, pixel);
					pixel.X += ISO_TILE_PIXEL_W / -2;

					Rect cellrect;
					cellrect.X = pixel.X;
					cellrect.Y = TacticalRect.Y + pixel.Y;
					cellrect.Width = ISO_TILE_PIXEL_W;
					cellrect.Height = ISO_TILE_PIXEL_H;
					Rect inter = Intersect(cellrect, area);
					Rect drawrect = Intersect(TacticalRect, inter);

					if (drawrect.Is_Valid()) {
						cellptr->Draw_Shroud_And_Fog(pixel + TacticalRect.Top_Left(), drawrect);
					}
				}
				cell += Cell(1, -1);
			}
		}
	}

	AlphaShapeClass::Draw_All(area);
#endif
}

#if !defined(YR_X64_DX11)
static inline Point2D Pixel_To_Ground_Point(Matrix3D const & matrix, Point2D const & pixel)
{
	Vector3 ground;
	ground.X = pixel.X;
	ground.Y = pixel.Y;
	ground.Z = 0;
	ground = matrix * ground;
	return(Point2D(ground.X, ground.Y));
}
#endif

#if defined(YR_X64_DX11)
static void Draw_Ground_Tiles(Tactical& camera, const Rect& area, const Rect& cliprect, int ordinal)
{
	YR::Display::Walk_Terrain<YR::ECS::GroundPass::Tile>(camera, area, [&](const YR::Display::TerrainSample& site) {
		auto& tile = Map[site.id];
		// Smudges and the extra image may intersect even if the diamond does not.
		const Rect render = tile.Cell_Render_Rect_At(site.Bounds(camera, tile));
		if (!render.Is_Valid() || !Intersect(area, render).Is_Valid()) return;
		tile.Draw_It(site.Draw(camera), cliprect, 0);
	}, ordinal);
}
#endif

// FUNCTION: GAMEMD 0x006D7560
void Tactical::Draw_Tiles(Rect const & area, Rect const & cliprect)
{
#if defined(YR_X64_DX11)
	Draw_Ground_Tiles(*this, area, cliprect, -1);
#else
	Point2D point = Pixel_To_Ground_Point(PixelToCoordMatrix, area.Top_Left() + Point2D(TacPixelX, TacPixelY) - TacticalRect.Top_Left());
	Coord lepton(point.X, point.Y, 0);
	Cell origin(lepton.X / CELL_LEPTON_W, lepton.Y / CELL_LEPTON_H);
	Cell base = origin;

	int ycount = area.Height / (ISO_TILE_PIXEL_H / 2) + 17;
	int xcount = area.Width / ISO_TILE_PIXEL_W + 4;

	base.X -= 2;
	int ix, iy;
	for (iy = 0; iy < ycount; iy++) {
		Cell step(iy / 2, (iy + 1) / 2);
		Cell cell = base + step;

		for (ix = xcount; ix > 0; ix--, cell += Cell(1, -1)) {
			if (Map.In_Radar(cell)) {
				CellClass * cellptr = &Map[cell];
				Rect render = cellptr->Cell_Render_Rect();
				Rect inter = Intersect(area, render);
				Point2D pixel;
				Coord_To_Pixel(Coord_Whole(Coord(cell)), pixel);
				pixel.X -= ISO_TILE_PIXEL_W / 2;
				if (render.Is_Valid() && inter.Is_Valid()) {
					cellptr->Draw_It(pixel, cliprect, 0);
				}
			}
		}
	}
#endif
}

#include "pixelfx.h"
#if defined(YR_X64_DX11)
#include "game/render_sparkles.inc"
#endif

namespace FPSCounter { extern unsigned CurrentFrameRate; }
namespace Detail { unsigned GetMinFrameRate(void); }

// FUNCTION: GAMEMD 0x006D7840
void Tactical::Draw_Sparkles(Rect const & area, Rect const & cliprect)
{
	static unsigned _lasttime = 0;
#if defined(YR_X64_DX11)
	if (FPSCounter::CurrentFrameRate >= Detail::GetMinFrameRate() && LogicalSurface &&
		LogicalSurface->Bytes_Per_Pixel() == 2 && Options.DetailLevel != 0) {
		const unsigned now = timeGetTime();
		const unsigned elapsed = now - std::exchange(_lasttime, now);
		YR::Display::Draw_Terrain_Sparkles(*this, *LogicalSurface, area, cliprect, elapsed);
	}
#else
	Point2DStruct pixel = {0, 0};

	if (FPSCounter::CurrentFrameRate >= Detail::GetMinFrameRate() && LogicalSurface->Bytes_Per_Pixel() == 2 && Options.DetailLevel != 0) {
		unsigned short * buffer = (unsigned short *)LogicalSurface->Lock();
		if (buffer != NULL) {
			unsigned now = timeGetTime();
			unsigned elapsed = now - _lasttime;
			_lasttime = now;
			if (elapsed > 1000) {
				elapsed = 1000;
			}
			int pitch = LogicalSurface->Stride();

			Point2D lepton = Pixel_To_Lepton(area.Top_Left() + Point2D(TacPixelX, TacPixelY) - TacticalRect.Top_Left());
			Cell base = Cell(lepton.X / CELL_LEPTON_W, lepton.Y / CELL_LEPTON_H);

			int ycount = area.Height / (ISO_TILE_PIXEL_H / 2) + 17;
			int xcount = area.Width / ISO_TILE_PIXEL_W + 4;

			base.X -= 2;
			Cell cell;
			int ix, iy;
			for (iy = 0; iy < ycount; iy++) {
				Cell step(iy / 2, (iy + 1) / 2);
				cell = base + step;

				for (ix = xcount; ix > 0; ix--) {
					if (Map.In_Radar(cell)) {
						CellClass * cellptr = &Map[cell];
						int value = cellptr->Tiberium_Value();
						if (cellptr->IsVisible && !cellptr->Is_Shrouded() && (cellptr->Land_Type() == LAND_WATER || value != 0) && cellptr->Cell_Occupier() == NULL && !cellptr->IsBridgeSurface) {
							PixelFXClass * fx = cellptr->PixelFX;
							int type = (value != 0);
							if (fx == NULL) {
								fx = new PixelFXClass(type);
								cellptr->PixelFX = fx;
							} else {
								if (fx->Phase >= 0x2000) {
									fx->Init(type);
								}
							}
							if (fx != NULL && fx->Expire(elapsed)) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
								// Keep the sparkle at its original anchor when an extra widens the draw bounds.
								Rect render = cellptr->Cell_Render_Rect(/*include_full_extra_bounds=*/false);
#else
								Rect render = cellptr->Cell_Render_Rect();
#endif
								pixel.X = render.X + render.Width / 2;
								pixel.Y = render.Y + render.Height / 2;
								pixel.X += fx->OffsetX;
								pixel.Y += fx->OffsetY;
								if (cliprect.Is_Point_Within(Point2D(pixel))) {
									fx->Update(elapsed);
									((unsigned short *)((char *)buffer + pixel.Y * pitch))[pixel.X] = DSurface::Build_Hicolor_Pixel(fx->Current[0], fx->Current[1], fx->Current[2]);
								}
							}
						}
					}
					++cell.X;
					--cell.Y;
				}
			}
			LogicalSurface->Unlock();
		}
	}
#endif
}

static inline Coord Tile_Center(Cell const & cell)
{
	Coord center;
	center.X = cell.X * CELL_LEPTON_W + CELL_LEPTON_W / 2;
	center.Y = cell.Y * CELL_LEPTON_H + CELL_LEPTON_H / 2;
	center.Z = 0;
	return(center);
}

#if defined(YR_X64_DX11)
static void Draw_Ground_Shadows(Tactical& camera, const Rect& area, const Rect& cliprect, int ordinal)
{
	YR::Display::Walk_Terrain<YR::ECS::GroundPass::Shadow>(camera, area, [&](const YR::Display::TerrainSample& site) {
		// Unassigned tiles still use the native clear-tile fallback.
		auto& tile = Map[site.id];
		const auto id = tile.ITType;
		if (id != ISOTILE_NONE && id != ISOTILE_NONE_LEGACY &&
			unsigned(id) < unsigned(IsometricTileTypes.Count()) &&
			IsometricTileTypes[id] && !IsometricTileTypes[id]->IsShadowCaster) {
			FrameCost::Add(FrameCost::ShadowCulls);
			return;
		}
		tile.Draw_Shadow_Cast(site.Draw(camera), cliprect);
	}, ordinal);
}
#endif

// FUNCTION: GAMEMD 0x006D7C00
void Tactical::Draw_Tile_Shadows(Rect const & area, Rect const & cliprect)
{
#if defined(YR_X64_DX11)
	Draw_Ground_Shadows(*this, area, cliprect, -1);
#else
	Coord lepton(Pixel_To_Lepton(area.Top_Left() + Point2D(TacPixelX, TacPixelY) - TacticalRect.Top_Left()), 0);
	Cell base = lepton.As_Cell();
	base.X -= 2;
	Cell cell = base;

	lepton = Coord(Pixel_To_Lepton(area.Top_Left() + Point2D(TacPixelX, TacPixelY) - TacticalRect.Top_Left()), 0);
	base = Map[lepton].Fetch_CellID();
	int ycount = area.Height / (ISO_TILE_PIXEL_H / 2) + 20;
	int xcount = area.Width / ISO_TILE_PIXEL_W + 7;
	base.X -= 2;
	base.Y += 3;

	int ix, iy;
	for (iy = 0; iy < ycount; iy++) {
		Cell step(iy / 2, (iy + 1) / 2);
		cell = base + step;

		for (ix = xcount; ix > 0; ix--) {
			if (Map.In_Radar(cell)) {
				Coord coord = Coord_Whole(Tile_Center(cell));
				Point2D pixel;
				Coord_To_Pixel(coord, pixel);
				pixel.X += ISO_TILE_PIXEL_W / -2;
				Map[cell].Draw_Shadow_Cast(pixel, cliprect);
			}
			++cell.X;
			--cell.Y;
		}
	}
#endif
}

// FUNCTION: GAMEMD 0x006D7F20
void Tactical::Draw_Tiles(Cell const & cell, Rect const &)
{
	CellClass * basecell = &Map[cell];

	Point2D screen;
	Coord coord = Coord_Whole(Tile_Center(cell));
	Coord_To_Pixel(coord, screen);
	if (basecell->Height < 2) {
		Point2D pixel;
		pixel.X = screen.X - ISO_TILE_PIXEL_W / 2;
		pixel.Y = screen.Y;
		basecell->Draw_It(pixel, TacticalRect, 0);
	}

	int x = cell.X;
	int y = cell.Y;
	// Scan three cells across each diagonal of the redraw area.
	for (int row = 0; row < 12; ++row) {
		int level = row * 2;
		for (int col = 0; col < 3; col++) {
			int cx = x + ((col + 1) >> 1);
			int cy = y - (col >> 1) + 1;
			if (Map.In_Radar(Cell(cx, cy))) {
				CellClass * cellptr = &Map[Cell(cx, cy)];
				bool draw = false;
				int height;
				if (col != 1) {
					height = cellptr->Height;
					if (height == level + 1) {
						draw = true;
					}
				} else {
					height = cellptr->Height;
					if (height > level && height < level + 4) {
						draw = true;
					}
				}

				if (cellptr->Elevation > 0 && draw == false) {
					int diff = height - level;
					if (col != 1) {
						if (diff < 0 && cellptr->Elevation + diff >= 0) {
							draw = true;
						}
					} else if (diff + 1 <= 0) {
						if (cellptr->Elevation + diff + 1 > 0) {
							draw = true;
						}
					}
				}

				// A level tile can still overlap the redraw area through its extra graphics.
				if (height == level && !draw) {
					int subtile = cellptr->SubTile;
					int ittype = cellptr->ITType;
					if (ittype == ISOTILE_NONE || ittype == ISOTILE_NONE_LEGACY) {
						continue;
					}
					IsometricTileTypeClass * type = IsometricTileTypes[ittype];
					if (type == NULL) {
						continue;
					}
					IsoTileSet const * set = (IsoTileSet const *)type->Get_Image_Data();
					if (set == NULL) {
						continue;
					}
					if (subtile >= set->Tile_Count() - 1) {
						subtile = set->Tile_Count() - 1;
					}
					IsoTileRecord const * record = set->Fetch_Record_Pointer_Unsafe(subtile);
					if (record == NULL) {
						continue;
					}
					if (!record->IsHasExtraData) {
						continue;
					}
					draw = true;
				}
				if (!draw) {
					continue;
				}

				Cell above(cx, cy);
				coord = Coord_Whole(Coord(above));
				Point2D screen;
				Coord_To_Pixel(coord, screen);
				Point2D pixel = screen - Point2D(ISO_TILE_PIXEL_W / 2, 0);
				Map[above].Draw_It(pixel, TacticalRect, 0);
			}
		}
		x++;
		y++;
	}
}

// FUNCTION: GAMEMD 0x006D8260
void Tactical::Draw_Tile_Shadows(int, Rect const & area)
{
	Point2D sample = area.Top_Left() + Point2D(TacPixelX, TacPixelY) - TacticalRect.Top_Left();
	Coord lepton;
	Set_Ground_Position(lepton, Pixel_To_Lepton(sample));
	if (lepton.Y < 0) {
		lepton.X -= lepton.Y;
		lepton.Y = 0;
	}
	if (lepton.X < 0) {
		lepton.Y -= lepton.X;
		lepton.X = 0;
	}

	Cell base = Map[lepton].Fetch_CellID();
	int ycount = area.Height / (ISO_TILE_PIXEL_H / 2) + 20;
	int xcount = area.Width / ISO_TILE_PIXEL_W + 7;
	base.X -= 2;
	base.Y += 3;

	int ix, iy;
	for (iy = 0; iy < ycount; iy++) {
		Cell step(iy / 2, (iy + 1) / 2);
		Cell cell = base + step;

		for (ix = xcount; ix > 0; ix--) {
			if (Map.In_Radar(cell)) {
				Point2D pixel;
				Coord_To_Pixel(Coord_Whole(cell.As_Coord()), pixel);
				pixel.X += ISO_TILE_PIXEL_W / -2;
				Map[cell].Draw_Shadow_Cast(pixel, area);
			}
			++cell.X;
			--cell.Y;
		}
	}
}

// FUNCTION: GAMEMD 0x006D84D0
Point2D Tactical::Clamp_Pixel_To_Tactical(Point2D const & pixel)
{
	Point2D clamped = pixel;
	if (Clamp_To_Tactical_Rect(clamped) && !Debug_Map) {
		return(clamped);
	} else {
		return(pixel);
	}
}

// FUNCTION: GAMEMD 0x006D8530
void Tactical::Scroll_Map(FacingType facing, int distance)
{
	static Point2D _scroll[FACING_COUNT] = 	{
		Point2D(0, -1),
		Point2D(1, -1),
		Point2D(1, 0),
		Point2D(1, 1),
		Point2D(0, 1),
		Point2D(-1, 1),
		Point2D(-1, 0),
		Point2D(-1, -1)
	};

	int & old_x = TacticalCoord.X;
	int & old_y = TacticalCoord.Y;

	int new_x = old_x + distance * _scroll[facing].X;
	int new_y = old_y + distance * _scroll[facing].Y;

	if (old_x != new_x || old_y != new_y) {
		new_x = new_x - old_x;
		new_y = new_y - old_y;
		DesiredTacticalCoord.X += new_x;
		DesiredTacticalCoord.Y += new_y;
	}
}

// SYNTHETIC: GAMEMD 0x006D8630 SYMBOL
// _$E263

// FUNCTION: GAMEMD 0x006D8640
bool Tactical::Clamp_To_Tactical_Rect(Point2D & pixel)
{
	int xmin = TacticalRect.Width / 2 - (60 >> 1) * (Map.PlayRect.Width - 2 * Map.LocalRect.X);
	int xmax = xmin + 60 * Map.LocalRect.Width - TacticalRect.Width;

	int ymin = TacticalRect.Height / 2 + (30 >> 1) * (Map.PlayRect.Width + 2 * Map.LocalRect.Y - 5);
	int ymax = ymin + 30 * (2 * Map.LocalRect.Height + 9) / 2 - TacticalRect.Height;

#if defined(YR_X64_DX11)
	// With a wider or taller view the limits cross. Pin only that axis to
	// the map midpoint so repeated scrolls cannot alternate between edges.
	if (xmin > xmax) xmin = xmax = xmin + (xmax - xmin) / 2;
	if (ymin > ymax) ymin = ymax = ymin + (ymax - ymin) / 2;
#endif

	bool clamped = false;

	if (pixel.Y < ymin) {
		clamped = true;
		pixel.Y = ymin;
	} else if (pixel.Y > ymax) {
		pixel.Y = ymax;
		clamped = true;
	}

	if (pixel.X < xmin) {
		pixel.X = xmin;
		clamped = true;
	} else if (pixel.X > xmax) {
		pixel.X = xmax;
		clamped = true;
	}

	return(clamped);
}

// FUNCTION: GAMEMD 0x006D8700
int Tactical::Cell_Shadow(Cell const & cell, bool fog)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// A complete neighbourhood needs just one bounds check and no Cell temporaries.
	// On an edge or hole keep the ordered lookups below: a miss writes InvalidCell.CellID,
	// which may itself be the argument of this call.
	if (unsigned(cell.X - 1) < MAP_CELL_W - 2 && unsigned(cell.Y - 1) < MAP_CELL_H - 2) {
		const auto *p = &Map.Array[cell.X + cell.Y * MAP_CELL_H];
		if (const auto *center = p[0]) {
			if (fog ? !center->IsFogMapped : !center->IsMapped)
				return (fog ? center->IsFogVisible : center->IsVisible) ? -1 : -2;
			constexpr int row = MAP_CELL_H;
			if (p[-row-1] && p[-row] && p[-row+1] && p[-1] && p[1] && p[row-1] && p[row] && p[row+1]) {
				const auto frame = [p](auto hidden) {
					const int bits = int(hidden(p[-row+1])) | hidden(p[1]) << 1 | hidden(p[row+1]) << 2 |
						hidden(p[row]) << 3 | hidden(p[row-1]) << 4 | hidden(p[-1]) << 5 |
						hidden(p[-row-1]) << 6 | hidden(p[-row]) << 7;
					return int(CellShadow::Frames[bits]);
				};
				if (fog) return frame([](const CellClass *tile) { return !tile->IsFogMapped; });
				return frame([](const CellClass *tile) { return !tile->IsMapped; });
			}
		}
	}
#endif

	int index = 0, value = -1;

	CellClass const * cellptr = &Map[cell];

	if (fog) {
		// Presume solid black if that is what is here already.
		if (!cellptr->IsFogVisible && !cellptr->IsFogMapped) value = -2;

		if (cellptr->IsFogMapped) {
			// Index the lookup table by which of the 8 surrounding cells are black; bit 0x80 is
			// directly north and the bits run clockwise from the upper-right corner.
			Cell c;
			c = cell + Cell(-1, -1);
			if (!Map[c].IsFogMapped) index |= 0x40;
			c = cell + Cell(+0, -1);
			if (!Map[c].IsFogMapped) index |= 0x80;
			c = cell + Cell(+1, -1);
			if (!Map[c].IsFogMapped) index |= 0x01;
			c = cell + Cell(-1, +0);
			if (!Map[c].IsFogMapped) index |= 0x20;
			c = cell + Cell(+1, +0);
			if (!Map[c].IsFogMapped) index |= 0x02;
			c = cell + Cell(-1, +1);
			if (!Map[c].IsFogMapped) index |= 0x10;
			c = cell + Cell(+0, +1);
			if (!Map[c].IsFogMapped) index |= 0x08;
			c = cell + Cell(+1, +1);
			if (!Map[c].IsFogMapped) index |= 0x04;

			value = CellShadow::Frames[index];
		}
	} else {

		// Presume solid black if that is what is here already.
		if (!cellptr->IsVisible && !cellptr->IsMapped) value = -2;

		if (cellptr->IsMapped) {
			// Index the lookup table by which of the 8 surrounding cells are black; bit 0x80 is
			// directly north and the bits run clockwise from the upper-right corner.
			const auto mapped = [](const Cell& neighbor) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				return bool(ShroudChanges::ShadowTile<MAP_CELL_H, MAP_CELL_TOTAL>(Map, neighbor).IsMapped);
#else
				return bool(Map[neighbor].IsMapped);
#endif
			};
			Cell c;
			c = cell + Cell(-1, -1);
			if (!mapped(c)) index |= 0x40;
			c = cell + Cell(+0, -1);
			if (!mapped(c)) index |= 0x80;
			c = cell + Cell(+1, -1);
			if (!mapped(c)) index |= 0x01;
			c = cell + Cell(-1, +0);
			if (!mapped(c)) index |= 0x20;
			c = cell + Cell(+1, +0);
			if (!mapped(c)) index |= 0x02;
			c = cell + Cell(-1, +1);
			if (!mapped(c)) index |= 0x10;
			c = cell + Cell(+0, +1);
			if (!mapped(c)) index |= 0x08;
			c = cell + Cell(+1, +1);
			if (!mapped(c)) index |= 0x04;

			value = CellShadow::Frames[index];
		}
	}
	return(value);
}

// FUNCTION: GAMEMD 0x006D8AE0
bool Tactical::Is_Cell_Visible(Cell const & cell)
{
	Point2D point = Point2D(cell.X, cell.Y);
	if (VisibleCellRect.Is_Point_Within(point)) {
		return(true);
	}
	return(false);
}

// FUNCTION: GAMEMD 0x006D8B30
void Tactical::Update_Visible_Cells(void)
{
	TacPixelX = TacticalCoord.X;
	TacPixelY = TacticalCoord.Y;
	TacPixelX -= TacticalDimensions.Width / 2;
	TacPixelY -= TacticalDimensions.Height / 2;

	Point2D lepton;
	lepton = Pixel_To_Lepton(Point2D(TacPixelX - ISO_TILE_PIXEL_W, TacPixelY - ISO_TILE_PIXEL_H));

	VisibleCellRect.X = lepton.X / CELL_LEPTON;
	VisibleCellRect.Y = lepton.Y / CELL_LEPTON;
	VisibleCellRect.Width = TacticalDimensions.Width / ISO_TILE_PIXEL_W + 2;
	VisibleCellRect.Height = TacticalDimensions.Height / (ISO_TILE_PIXEL_H / 2) + 4;
}

static void Draw_Projected_Hooks(ObjectClass* object, Point2D pixel, Rect const& cliprect,
	const bool* liveSlot = nullptr)
{
	object->Draw_Pre_Render(pixel, cliprect);
#if defined(YR_X64_DX11)
	if ((liveSlot && !*liveSlot) || !YR::Display::ActorCurrent(object)) return;
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (object->IsSelected && object->Is_Techno() && GameExtensions::Battle::Enabled(YR_B_UNDERLAY)) {
		GameExtensions::Battle::Marker::Paint(*static_cast<TechnoClass*>(object),pixel.X,pixel.Y,false,0);
#if defined(YR_X64_DX11)
		if ((liveSlot && !*liveSlot) || !YR::Display::ActorCurrent(object)) return;
#endif
	}
#endif
#if defined(YR_X64_DX11)
	// Keep this first marker pass before the building's own Render call.
	YR::Display::SpriteBatchScope markers(LogicalSurface);
#endif
	object->Draw_Post_Render(pixel, cliprect);
}

// FUNCTION: GAMEMD 0x006D8C60
void Tactical::Draw_Render_Hooks(ObjectClass * object, Rect const & cliprect)
{
	Point2D pixel;
	if (TacticalMap->Coord_To_Pixel(object->Center_Coord(), pixel))
		Draw_Projected_Hooks(object, pixel, cliprect);
}

#if defined(YR_X64_DX11)
namespace YR::Display {
EffectFrame EffectFrame::Capture(ECS::BattleView view) noexcept
{
    const auto generation = ECS::SimulationConfigured() && Common::Detail::phase == Common::Phase::Running
        ? Common::Detail::current.generation : 0;
    return {{view, generation, ::Frame, TacticalMap->TacPixelX, TacticalMap->TacPixelY,
        TacticalDimensions.Width, TacticalDimensions.Height}, Scen && Scen->Special.IsFogOfWar};
}

bool EffectFrame::Current() const noexcept
{
    return source.view.world == ECS::WorldLifetime() && source.tick == ::Frame &&
        (!source.generation || (Common::Detail::phase == Common::Phase::Running &&
         Common::Detail::current.generation == source.generation)) &&
        TacticalMap && TacticalMap->TacPixelX == source.cameraX && TacticalMap->TacPixelY == source.cameraY &&
        TacticalDimensions.Width == source.width && TacticalDimensions.Height == source.height &&
        source.view == CurrentBattleView() && fog == bool(Scen && Scen->Special.IsFogOfWar);
}

LinkQuery::LinkQuery() noexcept
    : frame(EffectFrame::Capture(CurrentBattleView())), registration(TargetTracker.RegistrationSequence()),
      count(TargetTracker.Count()), layers(displayLayerRevision), viewer(PlayerPtr)
{
}

bool LinkQuery::Current() const noexcept
{
    return viewer == PlayerPtr && registration == TargetTracker.RegistrationSequence() &&
        count == TargetTracker.Count() && layers == displayLayerRevision && frame.Current();
}

RenderEffectScope::Identity RenderEffectScope::Identity::Read(const ObjectClass& object) noexcept
{
    Identity value{};
    value.id = object.ID;
    value.active = object.IsActive;
    value.limbo = object.IsInLimbo;
    value.x = object.PositionCoord.X;
    value.y = object.PositionCoord.Y;
    value.z = object.PositionCoord.Z;
    const auto kind = object.RTTI;
    if (kind == RTTI_ANIM) {
        const auto& anim = static_cast<const AnimClass&>(object);
        const ObjectClass* anchor = anim.OwnerObject;
        const BuildingClass* site = anim.ParentBuilding;
        value.type = anim.Type;
        value.host = anchor;
        value.parent = site;
        value.invoker = anim.AnimationInvoker;
        value.owner = anim.Owner;
        value.mode = anim.AnchorMode;
        value.attached = anim.IsBuildingAnim;
        value.fogged = anim.IsFogged;
        value.hidden = anim.Invisible;
        if (anchor) {
            value.hostX = anchor->PositionCoord.X;
            value.hostY = anchor->PositionCoord.Y;
            value.hostZ = anchor->PositionCoord.Z;
            if (anchor->Is_Techno()) value.hostHouse = static_cast<const TechnoClass*>(anchor)->House;
        } else if (site) {
            value.hostHouse = site->House;
        }
    } else if (kind == RTTI_BULLET) {
        const auto& shot = static_cast<const BulletClass&>(object);
        value.layer = ECS::ActorPass::Projectile;
        value.type = shot.Class;
        value.host = shot.Firing_Unit();
        value.parent = shot.TarCom;
        value.invoker = shot.NextAnim;
        value.owner = shot.Firing_Owner();
        value.mode = shot.AnimFrame;
        value.color = shot.InheritedColor;
        value.attached = shot.IsOnBridge;
        value.hidden = shot.SpawnNextAnim;
    } else if (kind == RTTI_VOXELANIM) {
        const auto& debris = static_cast<const VoxelAnimClass&>(object);
        value.layer = ECS::ActorPass::Debris;
        value.type = debris.Class;
        value.owner = debris.House;
        value.attached = debris.IsToDie;
        value.hidden = debris.IsInvisible;
    } else if (kind == RTTI_WAVE) {
        // Wave geometry, firing color and phase are resolved in one
        // callback-free draw. No native source survives that draw.
        value.layer = ECS::ActorPass::Wave;
    } else if (kind == RTTI_PARTICLE) {
        value.layer = ECS::ActorPass::Particle;
        const auto& particle = static_cast<const ParticleClass&>(object);
        value.type = particle.Class;
        value.host = particle.System;
        if (particle.System) {
            value.parent = particle.System->Target_Object();
            value.invoker = particle.System->Source_Object();
            value.owner = particle.System->OwnerHouse;
            value.hidden = particle.System->IsMarkedForDeletion;
        }
    } else if (kind == RTTI_PARTICLESYSTEM) {
        value.layer = ECS::ActorPass::Particle;
        const auto& system = static_cast<const ParticleSystemClass&>(object);
        value.type = system.Class;
        value.owner = system.OwnerHouse;
        value.host = system.Source_Object();
        value.parent = system.Target_Object();
        value.hidden = system.IsMarkedForDeletion;
    }
    return value;
}

RenderEffectScope::RenderEffectScope(const EffectFrame& view, const ObjectClass& object,
    const ECS::EffectProjection* point) noexcept
    : frame(view), subject(&object), identity(Identity::Read(object)), revision(displayLayerRevision),
      projection(point ? *point : ECS::EffectProjection{}), projected(point != nullptr),
      pass(view.source.generation ? &view.source : nullptr, identity.layer)
{ active = this; }

void RenderEffectScope::Revoke(const ObjectClass* object) noexcept
{
    for (auto* slot = active; slot; slot = slot->previous) {
        const auto& id = slot->identity;
        if (slot->subject == object || id.host == object || id.parent == object || id.invoker == object)
            slot->retired = true;
    }
}

bool RenderEffectScope::Attached() const noexcept
{
    return !retired && revision == displayLayerRevision && frame.source.view.world == ECS::WorldLifetime();
}

bool RenderEffectScope::Valid() const noexcept
{
    // Test cancellation and world identity before any native dereference.
    return !retired && revision == displayLayerRevision && frame.Current() &&
        identity == Identity::Read(*subject);
}

bool RenderEffectScope::Reuse(const Coord& coord, Point2D& pixel) const noexcept
{
    return revision == displayLayerRevision && frame.Current() && projection.Project(coord, pixel);
}
} // namespace YR::Display
#endif

// Camera geometry only. Re-evaluate at draw time in case a callback
// changed the tactical position, viewport dimensions or projection.
#if defined(YR_X64_DX11)
static YR::ECS::MobileProjection::Key Mobile_View_Key(const Tactical& camera) noexcept
{
	using namespace YR::Display;
	return {CurrentBattleView(), battleCapture.Viewport(), battleCapture.CoverRevision(),
		unsigned(Frame), displayLayerRevision, camera.TacPixelX, camera.TacPixelY,
		TacticalDimensions.Width, TacticalDimensions.Height};
}

static YR::Display::ObjectCamera Object_View_Camera(const Tactical& camera) noexcept
{
	const auto& x = camera.PixelToCoordMatrix[0];
	const auto& y = camera.PixelToCoordMatrix[1];
	return {camera.TacPixelX, camera.TacPixelY, TacticalRect.Width, TacticalRect.Height,
		{x.X, x.Y, x.Z, x.W, y.X, y.Y, y.Z, y.W}};
}
#endif

static Rect Object_View_Bounds(Tactical& camera)
{
	const int width = TacticalRect.Width;
	const int pixelx = camera.TacPixelX;
	const int pixely = camera.TacPixelY;
	const int height = TacticalRect.Height;
	const Point2D top = camera.Pixel_To_Lepton(Point2D(pixelx + width / 2, pixely - height));
	const Point2D right = camera.Pixel_To_Lepton(Point2D(pixelx + width * 2, pixely + height / 2));
	const Point2D left = camera.Pixel_To_Lepton(Point2D(pixelx - width, pixely + height / 2));
	return Rect(top.X, top.Y, (right.X - top.X) * 2, (left.Y - top.Y) * 2);
}

// FUNCTION: GAMEMD 0x006D8DB0
void Tactical::Draw_Objects(bool forced)
{
#if defined(YR_X64_DX11)
    YR::Display::RenderContext context(YR::Display::RenderContext::Objects);
    if (!context) return;
    auto* const nested = YR::Display::RenderContext::Changes();
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const bool icons=GameExtensions::Battle::Enabled(YR_B_VISIBLE_ART);
#endif
#if defined(YR_X64_DX11)
	const bool ecs = YR::ECS::SimulationConfigured();
	const auto view = ecs ? YR::Display::groundView.Resolve(Object_View_Camera(*this),
		[this]() { return Object_View_Bounds(*this); }) : Object_View_Bounds(*this);
#else
	const auto view = Object_View_Bounds(*this);
#endif
	Coord position;
#if defined(YR_X64_DX11)
	YR::Display::GroundView::DrawScope groundScope(YR::Display::groundView);
	YR::Display::ForegroundSlots<LAYER_COUNT> foreground;
	int waterActor = 0;
    YR::ECS::UnprojectedMarkers unprojected;
    const auto captureRevision = YR::Display::displayLayerRevision;
	const auto frameViewer = YR::Display::CurrentBattleView();
	const auto effectFrame = YR::Display::EffectFrame::Capture(frameViewer);
	YR::Display::RenderWalk<LAYER_COUNT> walk(!effectFrame.source.generation);
	YR::ECS::VisibleDrawFrameScope visibleFrame(ecs, frameViewer);
	// Only an outer draw following a live cross-tick handoff may consume
	// or supply mobile hints. A synchronous first frame needs no storage.
	auto* const staged = !nested && visibleFrame.active ? YR::ECS::mobileProjection.get() : nullptr;
	YR::ECS::MobileProjection::Draw mobiles(staged, staged ? Mobile_View_Key(*this) : YR::ECS::MobileProjection::Key{});
	// Publish center results in native order. Each record can also retain
	// one exact render origin. Neither projection authorizes visibility.
	const auto publishCenter = [&](int ordinal, const ObjectClass& object, const Coord& center,
		const Point2D& pixel, bool accepted = true) -> YR::ECS::VisibleDrawRecord* {
		if (!visibleFrame.active || ordinal < 0) return nullptr;
		const auto anchor = YR::ECS::SpatialPosition::Read(object);
		const auto& p = anchor.point;
		return visibleFrame.active->Publish(ordinal, {
			object.ID, int(object.RTTI), p.X, p.Y, p.Z, center.X, center.Y, center.Z, pixel.X, pixel.Y,
			TacPixelX, TacPixelY, TacticalDimensions.Width, TacticalDimensions.Height,
			YR::Display::displayLayerRevision, anchor.layer.deck, !accepted}, TargetTracker, YR::Display::CurrentBattleView());
	};
	// A migration before the body withdraws this slot's marker too.
	// Keep the original identity for a surviving but transferred actor
	// so the late owner check still rejects the old underlay.
	const auto retainMarker = [&](YR::ECS::VisibleDrawRecord* record,
		const std::optional<YR::Display::RenderActorScope>& binding, int layer, int slot) {
		if (!walk.Live()) {
			if (record) record->actor = {};
			return false;
		}
		if (binding && !record) binding->Remember(unprojected, layer, slot);
		return true;
	};
	YR::Display::ShroudCullScope cull(YR::Display::ShroudCullScope::world,
		MainWindow && !Debug_Map && !Scen->Special.IsFogOfWar && !YR::Spawn::Replay::drawingFullMap);
#endif

	for (int layer = LAYER_FIRST; layer < LAYER_COUNT; layer++) {
#if defined(YR_X64_DX11)
		auto& ground = YR::Display::groundView;
		if (layer == LAYER_GROUND && ground.Begin(DisplayClass::Layer[layer].Count(),
			view.X, view.Y, view.Width, view.Height)) FrameCost::Add(FrameCost::GroundViewRebuilds);
		const bool skip = layer == LAYER_GROUND && ground.Populated();
		unsigned skipped = 0;
		walk.Begin(layer);
		for (;;) {
			const int index = walk.Take(DisplayClass::Layer[layer].Count(), [&](int i) {
				const int next = skip ? ground.Next(i) : i;
				skipped += next - i;
				return next;
			});
			if (index < 0) break;
#else
		for (int index = 0; index < DisplayClass::Layer[layer].Count(); index++) {
#endif
			ObjectClass * obj = DisplayClass::Layer[layer][index];
#if defined(YR_X64_DX11)
            const bool remembered = nested && obj->IsVisible;
            if (remembered && !nested->Remember(*obj, layer, index)) return;
#endif
            // Only a far ground rejection needs the ID. Animations use
            // Center_Coord and never enter the position-based index.
            const auto inView = [&](const Coord& origin) {
                if (view.Is_Point_Within(Point2D(origin.X, origin.Y))) return true;
#if defined(YR_X64_DX11)
                if (layer == LAYER_GROUND && ground.Active() && !ground.Contains(origin.X, origin.Y))
                    ground.Exclude(index, ecs ? obj->ID : 0);
#endif
                return false;
            };
            const auto show = [&]() {
#if defined(YR_X64_DX11)
                if (nested && !remembered && !nested->Remember(*obj, layer, index)) return false;
#endif
                obj->IsVisible = true;
                return true;
            };
			obj->IsVisible = false;

			if (obj->Is_Foot()) {
				position = obj->PositionCoord;
				if (inView(position)) {
					obj->Destination_Coord();
#if defined(YR_X64_DX11)
					// Virtual coordinate queries precede the actor lease. The
					// current occurrence may have been withdrawn by the call.
					if (!walk.Live()) continue;
					// Moving in the same layer does not revoke the cursor.
					// Recheck a changed anchor without writing to what may now
					// be another object's ground-mask slot.
					if (position != obj->PositionCoord) {
						position = obj->PositionCoord;
						if (!view.Is_Point_Within(Point2D(position.X, position.Y))) continue;
					}
#endif
					if (Scen->Special.IsFogOfWar && Map.Is_Fogged(position)) {
						continue;
					}
					Point2D pixel;
					const Coord center = obj->Center_Coord();
#if defined(YR_X64_DX11)
					// The returned center may belong to either side of a move.
					// Do not submit a mixed projection or repeat a callback.
					if (!walk.Live() || position != obj->PositionCoord) continue;
					const auto live = [&]() { return TacticalMap->Coord_To_Pixel(center, pixel); };
					auto* const plan = mobiles.Active();
					if (plan ? plan->Center(Mobile_View_Key(*TacticalMap),
						{layer, index, obj->ID, int(obj->RTTI)}, position, center, pixel, live) : live()) {
#else
					if (TacticalMap->Coord_To_Pixel(center, pixel)) {
#endif
						if (!show()) return;
#if defined(YR_X64_DX11)
						auto* record = publishCenter(foreground.Add(index), *obj, center, pixel);
						YR::ECS::VisibleDrawScope visible(record);
						std::optional<YR::Display::RenderActorScope> binding;
						auto* actor = ecs ? static_cast<TechnoClass*>(obj) : nullptr;
						if (actor) binding.emplace(*actor, YR::ECS::ActorPass::Underlay, record, nullptr, walk.BorrowedSlot());
						const auto currentBody = [&]() {
							if (!walk.Live() || (actor && !YR::Display::ActorCurrent(actor))) return false;
							if (obj->PositionCoord == position) return true;
							obj->IsVisible = false;
							return false;
						};
#endif
						obj->Draw_Pre_Render(pixel, TacticalRect);
#if defined(YR_X64_DX11)
						bool current = currentBody();
#elif defined(YR_MODERN_BUILD) && defined(_WIN64)
						const bool current = true;
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						if (current && obj->IsSelected && GameExtensions::Battle::Enabled(YR_B_UNDERLAY)) {
							GameExtensions::Battle::Marker::Paint(*static_cast<TechnoClass*>(obj),pixel.X,pixel.Y,false,0);
#if defined(YR_X64_DX11)
							current = currentBody();
#endif
						}
#endif
#if defined(YR_X64_DX11)
						if (!retainMarker(record, binding, layer, index) || !current) continue;
						// The art pass ends after reflection and sprite scopes.
						GameExtensions::Battle::Marker::ArtPass art(icons ? static_cast<TechnoClass*>(obj) : nullptr,pixel.X,pixel.Y);
						// Keep SHP, cached blits and direct projections in native draw order.
						const bool sprite = obj->RTTI == RTTI_INFANTRY || obj->RTTI == RTTI_UNIT || obj->RTTI == RTTI_AIRCRAFT;
						using Profile = YR::Display::WaterProfile;
						Profile profile;
						if (YR::Display::waterCamera.reflection > 0 && sprite && !obj->IsOnBridge && !obj->In_Air()) {
							const auto* type = static_cast<TechnoClass*>(obj)->TClass;
							if (obj->RTTI == RTTI_UNIT && type && type->Naval) {
								profile = Profile::Mobile(Profile::Contact::Hull, waterActor++);
							} else if (obj->RTTI == RTTI_INFANTRY) {
								// Match the displayed pose, even while the locomotor
								// is crossing the beach or a save has just been loaded.
								const auto* soldier = static_cast<InfantryClass*>(obj);
								const int pose = soldier->Doing;
								if ((pose >= 0x10 && pose <= 0x16) || (pose == DO_NOTHING &&
									Map[soldier->Get_Cell()].Land_Type() == LAND_WATER)) {
									const int facing = pose == 0x11 ?
										InfantryClass::HumanShape[soldier->PrimaryFacing.Current().As_Dir32()] : -1;
									profile = Profile::Mobile(Profile::Contact::Swimmer, waterActor++, facing);
								} else {
									profile.y = pixel.Y + TacticalRect.Y + 2;
								}
							} else {
								profile.y = pixel.Y + TacticalRect.Y + 6;
							}
						}
						YR::Display::WaterReflectionScope reflection(profile);
						YR::Display::SpriteBatchScope sprites(sprite ? LogicalSurface : nullptr);
						const bool drawn = obj->Render(TacticalRect, forced, false);
						if (auto* motion = YR::ECS::RenderMotion::active; motion && drawn && !nested &&
							sprite && actor && record && currentBody() && YR::Display::MotionCandidate(*actor) &&
							record->Position(actor->PositionCoord, actor->IsOnBridge))
							motion->Confirm(*record);
						// A move inside Render cannot undo the body. Retire its
						// foreground before a link or status can follow it.
						if (walk.Live() && (!actor || YR::Display::RenderActorScope::SameRegistration(actor)) &&
							obj->PositionCoord != position) obj->IsVisible = false;
#else
						obj->Render(TacticalRect, forced, false);
#endif
					}
				}
			} else if (obj->Is_Techno()) {
				position = obj->PositionCoord;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (obj->RTTI == RTTI_BUILDING && static_cast<BuildingClass*>(obj)->IsFogged &&
					Scen && Scen->Special.IsFogOfWar && !Debug_Map && !YR::Spawn::Replay::drawingFullMap) continue;
#endif
				if (inView(position)) {
					if (!show()) return;
#if defined(YR_X64_DX11)
					Point2D anchor(0, 0);
					const auto center = obj->Center_Coord();
					if (!walk.Live()) continue;
					const int ordinal = foreground.Add(index);
					const bool projected = TacticalMap->Coord_To_Pixel(center, anchor);
					// Preserve both the pixel and rejection. Off-center sites
					// still have an ordinal and need no separate identity list.
					auto* record = publishCenter(ordinal, *obj, center, anchor, projected);
					YR::ECS::VisibleDrawScope visible(record);
					// The early Post_Render call is part of the world pass.
					// Only the second traversal publishes final foreground.
					std::optional<YR::Display::RenderActorScope> binding;
					if (ecs) {
						binding.emplace(*static_cast<TechnoClass*>(obj), YR::ECS::ActorPass::Underlay, record, nullptr, walk.BorrowedSlot());
						if (!YR::Display::ActorCurrent(obj)) continue;
					}
					if (projected) Draw_Projected_Hooks(obj, anchor, TacticalRect, walk.BorrowedSlot());
					if (!retainMarker(record, binding, layer, index) ||
						(projected && !YR::Display::ActorCurrent(obj))) continue;
					YR::ECS::ActorPassScope extras(YR::ECS::ActorPass::Body);
					// The native foundation can change independently of its projection.
					bool paint = false;
					if (icons) {
						const auto* const site = static_cast<TechnoClass*>(obj);
						const auto* const artOwner = site->House;
						const auto artCenter = obj->Center_Coord();
						if (!walk.Live() || site->House != artOwner) continue;
						paint = YR::Display::ProjectObject(*obj, artCenter, anchor);
					}
#else
					Draw_Render_Hooks(obj, TacticalRect);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					Point2D anchor(0,0);
					const bool paint=icons && TacticalMap->Coord_To_Pixel(obj->Center_Coord(),anchor);
#endif
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					GameExtensions::Battle::Marker::ArtPass art(paint ? static_cast<TechnoClass*>(obj) : nullptr,anchor.X,anchor.Y);
#endif
					obj->Render(TacticalRect, forced, true);
				}
			} else {
				RTTIType rtti = obj->Fetch_RTTI();
				if (rtti == RTTI_ANIM) {
					// Includes the current host, local attachment and optional ground
					// height. No callback separates these two culls from projection.
					position = obj->Center_Coord();
#if defined(YR_X64_DX11)
					if (!walk.Live()) continue;
#endif
					if (view.Is_Point_Within(Point2D(position.X, position.Y))) {
						AnimClass * anim = (AnimClass *)obj;
						if (!show()) return;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						if (!anim->Type) continue;
						if (anim->IsBuildingAnim && anim->IsFogged && Scen && Scen->Special.IsFogOfWar && !Debug_Map && !YR::Spawn::Replay::drawingFullMap) continue;
#endif
						if (!anim->IsBuildingAnim && anim->Type->ShouldFogRemove && Map.Is_Fogged(position)) {
							continue;
						}
#if defined(YR_X64_DX11)
						YR::Display::SpriteBatchScope sprites(LogicalSurface);
						YR::Display::RenderEffectScope effect(effectFrame, *obj);
						YR::Display::AnimationProjectionScope projection(*obj, YR::ECS::AnimationCenter::Capture(position));
#endif
						obj->Render(TacticalRect, forced, false);
					}
				} else if (rtti == RTTI_TERRAIN) {
#if defined(YR_X64_DX11)
					if (Scen && Scen->Special.IsFogOfWar && Map[obj->Get_Cell()].IsFogged && !Debug_Map && !YR::Spawn::Replay::drawingFullMap) continue;
					// Reuse the layer walk; no separate scan or dirty terrain on sun movement.
					const auto* terrain=static_cast<TerrainClass*>(obj);
					if (!terrain->Is_Animating()) {
						if (!YR::Display::sunLight.shadows || !DrawShapeShadows ||
							YR::Display::sunLight.opacity<=0 || !obj->IsDown || obj->IsInLimbo || obj->Is_Inactive()) continue;
						position=obj->PositionCoord;
						if (!inView(position) ||
							Map[obj->Get_Cell()].Is_Shrouded() || Map.Is_Fogged(position)) continue;
						Point2D point;
						const auto shadowCenter = terrain->Render_Coord();
						if (!walk.Live()) continue;
						Coord_To_Pixel(shadowCenter,point);
						if (terrain->Class->IsTiberiumSpawn) point.Y -= YR::Display::OreDrillLift;
						YR::Display::SpriteBatchScope sprites(LogicalSurface);
						YR::Display::Terrain_Shadow(LogicalSurface,TacticalRect,point,
							-Z_Lepton_To_Pixel(terrain->Height)-3,terrain->Get_Image_Data(),terrain->Strength<2 ? 1 : 0,terrain);
						continue;
					}
#endif
					if (((TerrainClass *)obj)->Is_Animating()) {
						position = obj->PositionCoord;
						if (inView(position)) {
							if (Map.Is_Fogged(position)) {
								continue;
							}
							if (!show()) return;
#if defined(YR_X64_DX11)
							YR::Display::SpriteBatchScope sprites(LogicalSurface);
#endif
							obj->Render(TacticalRect, forced, false);
						}
					}
				} else {
					position = obj->PositionCoord;
					if (inView(position)) {
						Point2D pixel;
						const auto center = obj->Center_Coord();
#if defined(YR_X64_DX11)
						if (!walk.Live()) continue;
						// Sample only after the native center and lifetime guard.
						// Effects share the bounded preparation walk but cannot evict
						// unit hints. All other kinds retain their original projection.
						const bool stagedEffect = rtti == RTTI_BULLET || rtti == RTTI_VOXELANIM || rtti == RTTI_PARTICLE;
						auto* const effectPlan = stagedEffect ? mobiles.Active() : nullptr;
						const auto project = [&] { return TacticalMap->Coord_To_Pixel(center, pixel); };
						const bool projected = effectPlan ? effectPlan->Center(Mobile_View_Key(*this),
							{layer,index,obj->ID,int(rtti)},position,center,pixel,project,true) : project();
						if (projected) {
#else
						if (TacticalMap->Coord_To_Pixel(center, pixel)) {
#endif
							if (!show()) return;
#if defined(YR_X64_DX11)
							const bool sprite = rtti == RTTI_BULLET || rtti == RTTI_VOXELANIM;
							if (sprite || rtti == RTTI_WAVE || rtti == RTTI_PARTICLE || rtti == RTTI_PARTICLESYSTEM) {
								const auto sample = YR::ECS::EffectProjection::Capture(center, pixel);
								YR::Display::RenderEffectScope effect(effectFrame, *obj, &sample);
								obj->Draw_Pre_Render(pixel, TacticalRect);
								if (!effect.Attached()) continue;
								// Voxel debris reuses the scratch surface between the shadow and body.
								YR::Display::SpriteBatchScope sprites(sprite ? LogicalSurface : nullptr);
								obj->Render(TacticalRect, forced, false);
								continue;
							}
#endif
							obj->Draw_Pre_Render(pixel, TacticalRect);
#if defined(YR_X64_DX11)
							if (!walk.Live()) continue;
#endif
							obj->Render(TacticalRect, forced, false);
						}
					}
				}
			}
		}

#if defined(YR_X64_DX11)
		if (skipped) FrameCost::Add(FrameCost::GroundViewSkipped, skipped);
		if (!walk.Valid()) return;
		foreground.Finish(layer, DisplayClass::Layer[layer].Count());
#endif
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
		if (layer == LAYER_GROUND) {
			for (int bindex = 0; bindex < Buildings.Count(); bindex++) {
				BuildingClass * bptr = Buildings[bindex];
				if (bptr->IsDown && bptr->IsVisible) {
					Point2D pixel;
					if (TacticalMap->Coord_To_Pixel(bptr->Render_Coord(), pixel)) {
						Rect rect = TacticalRect;
						if (rect.X > TacticalRect.X) pixel.X += TacticalRect.X - rect.X;
						if (rect.Y > TacticalRect.Y) pixel.Y += TacticalRect.Y - rect.Y;
						bptr->DrawInfoTipAndSpiedSelection(&pixel, &rect);
					}
				}
			}
		}
#endif
	}

#if defined(YR_X64_DX11)
	walk.Foreground();
	// Foreground markers follow all world layers, in the original object order.
	YR::Display::localLights.foreground = true;
	if (!effectFrame.Current()) return;
	std::optional<YR::ECS::ReorderedMarkers> reordered;
	unsigned indexedRevision = captureRevision;
	YR::Display::SpriteBatchScope markers(LogicalSurface);
#endif
	for (int layer2 = LAYER_FIRST; layer2 < LAYER_COUNT; layer2++) {
		int count = DisplayClass::Layer[layer2].Count();
#if defined(YR_X64_DX11)
		walk.Begin(layer2);
		const int total = count;
		const int* slots = foreground.Get(layer2, count);
		int prefix = 0, cursor = 0;
		for (;;) {
			if (!walk.Valid()) return;
			int index2, ordinal = -1;
			const YR::ECS::UnprojectedMarkers::Stamp* marker = nullptr;
			const auto revision = YR::Display::displayLayerRevision;
			if (revision == captureRevision) {
				if (cursor == count) {
					if (slots) FrameCost::Add(FrameCost::ForegroundBypassed, total - count);
					break;
				}
				index2 = slots ? slots[cursor] : cursor;
				ordinal = slots ? foreground.Ordinal(layer2, cursor) :
					foreground.Recover(layer2, index2, total, prefix);
				marker = unprojected.Take(layer2, index2);
				walk.Visit(index2);
				++cursor;
			} else {
				// Count only the sparse prefix already bypassed. The live
				// cursor follows further edits without replaying that prefix.
				if (slots) {
					if (cursor) FrameCost::Add(FrameCost::ForegroundBypassed, slots[cursor - 1] + 1 - cursor);
					slots = nullptr;
				}
				if (revision != indexedRevision) {
					if (!effectFrame.Current()) return;
					if (effectFrame.source.generation && !reordered &&
						!reordered.emplace().Prepare(layer2, foreground.StoredBefore(layer2),
							foreground.StoredBefore(LAYER_COUNT), unprojected, [&](int i) {
								return visibleFrame.active ? visibleFrame.active->Get(i, frameViewer) : nullptr;
							})) return;
					indexedRevision = revision;
				}
				index2 = walk.Take(DisplayClass::Layer[layer2].Count());
				if (index2 < 0) break;
			}
#else
		for (int index2 = 0; index2 < count; index2++) {
#endif
			ObjectClass * obj2 = DisplayClass::Layer[layer2][index2];
			if (obj2 != NULL && obj2->IsVisible && obj2->Is_Techno()) {
#if defined(YR_X64_DX11)
				// Validate ownership and registration before asking the live
				// subject for any virtual coordinates, including on overflow.
				const auto viewer = YR::Display::CurrentBattleView();
				if (frameViewer != viewer) return;
				auto* record = visibleFrame.active && ordinal >= 0 ?
					visibleFrame.active->Get(ordinal, viewer) : nullptr;
				YR::ECS::VisibleDrawScope visible(record);
				// Changing houses need not remove the unit from this layer.
				// A late marker belongs to the owner accepted before the queries,
				// including on the native path without an ECS actor lease.
				auto* const actor = static_cast<TechnoClass*>(obj2);
				const auto* const markerOwner = actor->House;
				const Coord markerOrigin = obj2->PositionCoord;
				const auto markerCurrent = [&]() {
					if (!walk.Live() || actor->House != markerOwner) return false;
					if (obj2->PositionCoord == markerOrigin) return true;
					obj2->IsVisible = false;
					return false;
				};
				std::optional<YR::Display::RenderActorScope> binding;
				if (ecs) {
					binding.emplace(*actor, YR::ECS::ActorPass::Status, record, nullptr, walk.BorrowedSlot());
					if (!binding->Accepted() || !YR::Display::ActorCurrent(actor)) continue;
					if (reordered) {
						if (!binding->Matches(*reordered) || !effectFrame.Current()) continue;
					} else if (marker) {
						if (!binding->Matches(*marker) || !effectFrame.Current()) continue;
					} else if (!record && unprojected.Missing()) continue;
				}
#endif
				if (obj2->Is_Foot()) {
					obj2->Destination_Coord();
#if defined(YR_X64_DX11)
					if (!markerCurrent()) continue;
#endif
					if (MainWindow && !Debug_Map && Scen->Special.IsFogOfWar && Map.Is_Fogged(obj2->PositionCoord)) {
						continue;
					}
				}
#if defined(YR_X64_DX11)
				if (obj2->RTTI == RTTI_BUILDING) {
					const auto& site = *static_cast<const BuildingClass*>(obj2);
					if (!site.Class || !site.House || site.IsInLimbo ||
						YR::ECS::HiddenBuilding(site.IsFogged, Scen && Scen->Special.IsFogOfWar, viewer)) continue;
				}
#endif
				Point2D pixel;
				const Coord center = obj2->Center_Coord();
#if defined(YR_X64_DX11)
				if (!markerCurrent()) continue;
				if (YR::Display::ProjectObject(*obj2, center, pixel)) {
#else
				if (TacticalMap->Coord_To_Pixel(center, pixel)) {
#endif
#if defined(YR_X64_DX11)
					const bool site = obj2->RTTI == RTTI_BUILDING;
#endif
					obj2->Draw_Post_Render(pixel, TacticalRect);
#if defined(YR_X64_DX11)
					if (!site || !walk.Live()) continue;
					if (viewer != YR::Display::CurrentBattleView()) return;
					if (!YR::Display::ActorCurrent(obj2)) continue;
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					// Reuse the foreground pass so roof animations cannot cover
					// the selection tip. No second pass over all buildings.
					if (obj2->IsSelected && obj2->IsDown && obj2->RTTI == RTTI_BUILDING) {
						auto* building = static_cast<BuildingClass*>(obj2);
#if !defined(YR_X64_DX11)
						const auto* type = building->Class;
						pixel.Y -= ISO_TILE_PIXEL_H * (type->Height(false) + type->ZHeight) / 4;
#endif
						Rect clip = TacticalRect;
						building->DrawInfoTipAndSpiedSelection(&pixel, &clip);
					}
#endif
				}
			}
		}
	}
}

// FUNCTION: GAMEMD 0x006D97D0
void Tactical::Draw_Terrain(bool forced, Rect const & area, Rect const & cliprect)
{
	Rect inter = Intersect(area, cliprect);
#if defined(YR_X64_DX11)
	const StaticGroundPass pass{};
	for (int i = pass.Seek<true>(pass.count - 1); i >= 0; i = pass.Seek<true>(i - 1)) {
		ObjectClass * obj = pass.Read(i);
#else
	for (int i = DisplayClass::Layer[LAYER_GROUND].Count() - 1; i >= 0; i--) {
		ObjectClass * obj = DisplayClass::Layer[LAYER_GROUND][i];
#endif
		if (obj->RTTI == RTTI_TERRAIN && !obj->Is_Inactive() && !((TerrainClass*)obj)->Is_Animating()) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (Scen && Scen->Special.IsFogOfWar && Map[obj->Get_Cell()].IsFogged && !Debug_Map && !YR::Spawn::Replay::drawingFullMap) continue;
#endif
			Rect render = obj->Get_Render_Rect() + Point2D(TacticalRect.X, TacticalRect.Y);
#if defined(YR_X64_DX11)
			if (!pass.Current()) return;
#endif
			if (render.Is_Overlapping(inter)) {
				Rect clip = cliprect;
				obj->Render(clip, forced, false);
#if defined(YR_X64_DX11)
				if (!pass.Current()) return;
#endif
				obj->IsToDisplay = false;
			}
		}
	}
}

// FUNCTION: GAMEMD 0x006D9910
void Tactical::Draw_Fogged_Objects(Rect const & area)
{
	::Draw_Fogged_Objects(area);
}

// FUNCTION: GAMEMD 0x006D9920
void Tactical::Draw_Buildings(bool forced, Rect const & area, Rect const & cliprect)
{
	Rect inter = Intersect(area, cliprect);
#if defined(YR_X64_DX11)
	const StaticGroundPass pass{};
	for (int i = pass.Seek<false>(0); i < pass.count; i = pass.Seek<false>(i + 1)) {
		ObjectClass * obj = pass.Read(i);
#else
	for (int i = 0; i < DisplayClass::Layer[LAYER_GROUND].Count(); i++) {
		ObjectClass * obj = DisplayClass::Layer[LAYER_GROUND][i];
#endif
		if (obj->RTTI == RTTI_BUILDING && (!((BuildingClass*)obj)->IsFogged || Debug_Map
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			|| YR::Spawn::Replay::drawingFullMap
#endif
		)) {
			Rect render = obj->Get_Render_Rect() + Point2D(TacticalRect.X, TacticalRect.Y);
#if defined(YR_X64_DX11)
			if (!pass.Current()) return;
#endif
			if (render.Is_Overlapping(inter)) {
				Rect clip = cliprect;
#if defined(YR_X64_DX11)
				Paint_Ground_Site(*static_cast<BuildingClass*>(obj), clip, forced);
#else
				obj->Render(clip, forced, false);
				obj->IsToDisplay = false;
#endif
			}
		}
	}
}

// FUNCTION: GAMEMD 0x006D9A50
void Tactical::Register_Dirty_Buildings(Rect area)
{
#if defined(YR_X64_DX11)
	const StaticGroundPass pass{};
	for (int i = pass.Seek<false>(0); i < pass.count; i = pass.Seek<false>(i + 1)) {
		ObjectClass * obj = pass.Read(i);
#else
	for (int i = 0; i < DisplayClass::Layer[LAYER_GROUND].Count(); i++) {
		ObjectClass * obj = DisplayClass::Layer[LAYER_GROUND][i];
#endif
		if (obj->RTTI == RTTI_BUILDING && obj->IsToDisplay) {
			Rect render = obj->Get_Render_Rect();
#if defined(YR_X64_DX11)
			if (!pass.Current()) return;
#endif
			if (area.Is_Overlapping(render + Point2D(TacticalRect.X, TacticalRect.Y))) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				// Get_Render_Rect already uses the new camera. Pending areas
				// are in the old view until Wipe_Depth shifts and clips them.
				Register_Dirty_Area(render + Point2D(TacPixelX - LastTacPixelX, TacPixelY - LastTacPixelY));
#else
				Register_Dirty_Area(render);
#endif
				obj->IsToDisplay = false;
			}
		}
	}
}

// FUNCTION: GAMEMD 0x006D9B50
bool Tactical::Contains_Selectable_Buildings(Rect rect)
{
	Point2D top_left;
	Point2D bottom_right;
	top_left.X = rect.X + TacPixelX;
	top_left.Y = rect.Y + TacPixelY;
	bottom_right.X = rect.X + TacPixelX + rect.Width;
	bottom_right.Y = rect.Y + TacPixelY + rect.Height;

	int first = 0;
#if defined(YR_X64_DX11)
	if (YR::ECS::SimulationConfigured()) {
		// BuildingClass::Render_Coord subtracts half a cell on both
		// axes. X is unchanged, and Y can only move upwards. Round the
		// margin outwards and still test the actual virtual origin.
		const auto offset = Rectangular_To_Isometric(Point2D(CELL_LEPTON / 2, CELL_LEPTON / 2));
		const YR::ECS::BuildingArea required{top_left.X, top_left.Y, bottom_right.X,
			std::int64_t(bottom_right.Y) + (offset.Y + 255) / 256};
		first = YR::ECS::CurrentBuildingView().Probe(required, Buildings.Count(),
			[&](int i, YR::ECS::BuildingRenderOrigin& origin) {
				auto* b = Buildings[i];
				if (!b->IsActive || !b->IsToDisplay || !b->IsDown) return false;
				const auto point = origin.Absolute(b->Render_Coord(),
					[this](const Coord& position) { return Coord_To_Pixel_Absolute(position); });
				return point.X >= top_left.X && point.X <= bottom_right.X &&
					point.Y >= top_left.Y && point.Y <= bottom_right.Y;
			});
		if (first < 0) return true;
	}
#endif
	for (int i = first; i < Buildings.Count(); i++) {
		BuildingClass * bptr = Buildings[i];
		if (bptr->IsActive && bptr->IsToDisplay && bptr->IsDown) {
			Point2D point = Coord_To_Pixel_Absolute(bptr->Render_Coord());
			if (point.X >= top_left.X && point.X <= bottom_right.X && point.Y >= top_left.Y && point.Y <= bottom_right.Y) {
				return(true);
			}
		}
	}
	return(false);
}

#if defined(YR_X64_DX11)
namespace {
// Shared by the optional input-side projection and the actual foreground.
// The selection point is PositionCoord, never the virtual shadow origin.
struct BuildingCandidates {
	Tactical& camera;
	YR::ECS::BuildingView& view = YR::ECS::CurrentBuildingView();
	bool prepareOrigins{};
	YR::ECS::BuildingArea originArea{};

	YR::ECS::BuildingArea Area(Rect rect) const noexcept
	{
		const bool shadows = YR::Display::sunLight.shadows && DrawShapeShadows;
		const int xpad = shadows ? 544 : 0, ypad = shadows ? 400 : 0;
		const auto x = std::int64_t(rect.X) + camera.TacPixelX;
		const auto y = std::int64_t(rect.Y) + camera.TacPixelY;
		return {x - xpad, y - ypad, x + rect.Width + xpad, y + rect.Height + ypad};
	}

	bool operator()(int index, int& x, int& y, YR::ECS::BuildingRenderOrigin* origin = nullptr) const noexcept
	{
		const auto* site = Buildings[index];
		const bool custom = site->IsDown && typeid(*site) != typeid(BuildingClass);
		view.RememberSlot(site->ID, index, custom);
		if (!site->IsDown) return false;
		const auto position = site->PositionCoord;
		const auto p = camera.Coord_To_Pixel_Absolute(position);
		x = p.X;
		y = p.Y;
		// Native Render_Coord uses this fixed offset. Never call a subtype
		// here. The shadow pass rechecks its real anchor before use.
		if (origin && prepareOrigins && !custom && originArea.Contains(x, y)) {
			const auto anchor = position - Coord(CELL_LEPTON/2, CELL_LEPTON/2, 0);
			origin->Absolute(anchor, [&](const Coord& at) { return camera.Coord_To_Pixel_Absolute(at); });
		}
		return true;
	}
};
}

void YR::Display::Prepare_Battlefield_View(const BattlePresentTail& previous, bool incremental) noexcept
{
	if (!TacticalMap || TacticalRect.Width <= 0 || TacticalRect.Height <= 0 ||
		!ECS::SimulationConfigured()) return;
	const auto more = [&]() noexcept { return previous.HasPreparationTime(); };
	if (incremental) Prepare_Terrain(*TacticalMap, more);
	if (const int count = Buildings.Count()) {
		BuildingCandidates project{*TacticalMap};
		const auto area = project.Area(TacticalRect);
		project.prepareOrigins = sunLight.shadows && DrawShapeShadows;
		project.originArea = area;
		project.view.Prepare(area, count, project, more);
	}

	// The ground mask already follows native insertion, erase, adjacent
	// swaps and moves. Classify cold runs at either edge in the same pass
	// as role observation. Leave visibility, fog and virtual calls to draw.
	auto& layer = DisplayClass::Layer[LAYER_GROUND];
	ECS::GroundRoles* roles = nullptr;
	if (groundView.Prepare(layer.Count(), Object_View_Camera(*TacticalMap),
		[] { return Object_View_Bounds(*TacticalMap); }, more,
		[&](int i, int& x, int& y, int& id) noexcept {
			const auto* object = layer[i];
			if (!i) roles = ECS::OpenGroundRoles(layer.Count());
			if (object && roles) roles->Observe(i, object->RTTI == RTTI_BUILDING, object->RTTI == RTTI_TERRAIN);
			if (!object || object->Layer != LAYER_GROUND || object->IsVisible ||
				(!object->Is_Foot() && !object->Is_Techno())) return false;
			id = object->ID;
			const Coord position = object->PositionCoord;
			x = position.X;
			y = position.Y;
			return true;
		})) FrameCost::Add(FrameCost::GroundViewRebuilds);

	// Revisit only the previous draw's bounded mobile hints. No live
	// pointers leave this call. No virtual center, fog, disguise, material
	// or draw callback can run before the device has been handed back.
	if (!ECS::mobileProjection && more())
		ECS::mobileProjection.reset(new (std::nothrow) ECS::MobileProjection);
	if (auto* plan = ECS::mobileProjection.get()) {
		using Projection = ECS::MobileProjection;
		plan->Prepare(Mobile_View_Key(*TacticalMap), more, [](Projection::Slot slot,
			Projection::Origin& value) noexcept {
			if (unsigned(slot.layer) >= unsigned(LAYER_COUNT)) return false;
			const auto& source = DisplayClass::Layer[slot.layer];
			if (unsigned(slot.index) >= unsigned(source.Count())) return false;
			const auto* object = source[slot.index];
			if (!object || object->ID != slot.id || int(object->RTTI) != slot.kind ||
				object->Layer != slot.layer || !object->IsActive || object->IsInLimbo) return false;
			const Coord position = object->PositionCoord;
			value = {position.X, position.Y, position.Z};
			return true;
		}, [](Projection::Origin position) noexcept {
			Point2D pixel;
			const bool accepted = TacticalMap->Coord_To_Pixel(Coord(position.x, position.y, position.z), pixel);
			return Projection::Point{pixel.X, pixel.Y, accepted};
		});
	}
	// Give existing projection work first use of the overlap. A stationary
	// camera, full repaint or nested render has no prospective clip pass.
	if (incremental) {
		const auto* terrain = terrainPlan<Rect>.get();
		if (terrain && terrain->Preparing_Pan())
			Prepare_Terrain_Pan(terrain->Geometry().source, terrain->Geometry().destination, previous);
	}
	// Remaining budget only. No visit to the actors or their art is needed.
	Prepare_Actor_Commands(previous);
}
#endif

// FUNCTION: GAMEMD 0x006D9CE0
void Tactical::Add_Buildings_To_Selectable(Rect rect)
{
	Point2D top_left;
	Point2D bottom_right;
	top_left.X = rect.X + TacPixelX;
	top_left.Y = rect.Y + TacPixelY;
	bottom_right.X = rect.X + TacPixelX + rect.Width;
	bottom_right.Y = rect.Y + TacPixelY + rect.Height;

#if defined(YR_X64_DX11)
	const auto consume = [&](BuildingClass *bptr, Point2D point, YR::ECS::BuildingRenderOrigin* origin) {
		if (YR::Display::sunLight.shadows && DrawShapeShadows &&
			point.X >= top_left.X-544 && point.X <= bottom_right.X+544 &&
			point.Y >= top_left.Y-400 && point.Y <= bottom_right.Y+400)
			YR::Display::Draw_Building_Shadow(*bptr,*LogicalSurface,origin);
		if (point.X >= top_left.X && point.X <= bottom_right.X && point.Y >= top_left.Y && point.Y <= bottom_right.Y)
			Add_To_Selectables(bptr, point - Point2D(TacPixelX, TacPixelY));
	};
	int first = 0;
	if (YR::ECS::SimulationConfigured()) {
		// Stable native ordinals plus absolute pixels only. Never let a
		// cached visibility/owner decision outlive a reveal or capture.
		const BuildingCandidates project{*this};
		first = project.view.Visit(project.Area(rect), Buildings.Count(), project,
			[&](int i, int x, int y, YR::ECS::BuildingRenderOrigin& origin) {
				auto* b = Buildings[i];
				if (b->IsActive && b->IsDown && !b->Class->IsInvisibleInGame)
					consume(b, Point2D(x, y), &origin);
			});
	}
	for (int i = first; i < Buildings.Count(); ++i) {
		auto* b = Buildings[i];
		if (b->IsActive && b->IsDown && !b->Class->IsInvisibleInGame)
			consume(b, Coord_To_Pixel_Absolute(b->PositionCoord), nullptr);
	}
#else
	for (int i = 0; i < Buildings.Count(); i++) {
		BuildingClass *bptr = Buildings[i];
		if (bptr->IsActive && bptr->IsDown && !bptr->Class->IsInvisibleInGame) {
			Point2D point = Coord_To_Pixel_Absolute(bptr->PositionCoord);
			if (point.X >= top_left.X && point.X <= bottom_right.X && point.Y >= top_left.Y && point.Y <= bottom_right.Y) {
				Add_To_Selectables(bptr, point - Point2D(TacPixelX, TacPixelY));
			}
		}
	}
#endif
}

// FUNCTION: GAMEMD 0x006D9EF0
bool Tactical::Add_To_Selectables(ObjectClass * object, Point2D point)
{
#if defined(YR_X64_DX11)
	if (PointerFilter::active || YR::Display::RenderContext::Changes() ||
		point.X < -32 || point.X > TacticalRect.Width + 32 || point.Y < -32 || point.Y > TacticalRect.Height + 32)
		return false;
	auto& bank = recordingHits ? *producing : *shown;
	int& count = recordingHits ? pendingHits : SelectableCount;
	if (recordingHits) {
		if (!bank.image.world || bank.audience != SelectableAudience::Read()) return false;
	} else {
		if (bank.image.world || producing->image.world || sealed->image.world) return false;
		if (!count && (!bank.audience.viewer.world || !YR::Display::RenderContext::Active()))
			bank.audience = SelectableAudience::Read();
		else if (bank.audience != SelectableAudience::Read()) return false;
	}
	if (!count) {
		bank.bands.Reset(YR::ECS::SimulationConfigured());
		if (!recordingHits) bank.full = false;
	}
	return bank.Add(count, object, point + Point2D(TacPixelX, TacPixelY));
#else
	if (SelectableCount != MAX_SELECTABLE_OBJECTS) {
		if (point.X >= -32 && point.X <= TacticalRect.Width + 32 && point.Y >= -32 && point.Y <= TacticalRect.Height + 32) {
			SelectableObjects[SelectableCount].Object = object;
			SelectableObjects[SelectableCount].Position = point + Point2D(TacPixelX, TacPixelY);
			SelectableCount++;
			return(true);
		}
	}
	return(false);
#endif
}

#if defined(YR_X64_DX11)
static bool Active_Pointer_Box(const Tactical& camera, bool dragging)
{
    return camera.RubberBandStart != Point2D(0, 0) ||
        (dragging && !Map.IsWaypointMode && !Map.PlaceBeaconMode);
}

static Rect Pointer_Box(const Tactical& camera)
{
    const auto& start = camera.RubberBandStart;
    const auto& end = camera.RubberBandEnd;
    const auto box = YR::ECS::PointerBox::Between(start.X, start.Y, end.X, end.Y);
    return Rect(box.x, box.y, box.width, box.height);
}

static YR::ECS::PointerBands::Mask Pointer_Box_Mask(const Point2D& scroll, const Rect& rect)
{
    return YR::ECS::PointerBands::Mask::Box(scroll.X, scroll.Y,
        {rect.X, rect.Y, rect.Width, rect.Height});
}
#endif

// FUNCTION: GAMEMD 0x006D9F80
void Tactical::Start_Rubber_Band(Point2D const & point)
{
	if (RubberBandStart == Point2D(0, 0)) {
		RubberBandStart = point;
		RubberBandEnd = point;
	}
}

// FUNCTION: GAMEMD 0x006D9FC0
void Tactical::Modify_Rubber_Band(Point2D const & point)
{
#if defined(YR_X64_DX11)
	// The top left pixel is a valid starting point, even at native scale.
	if (Map.IsRubberBand && !Map.IsWaypointMode && !Map.PlaceBeaconMode) {
		RubberBandEnd = point;
		return;
	}
#endif
	if (RubberBandStart != Point2D(0, 0)) {
		RubberBandEnd = point;
	}
}

// FUNCTION: GAMEMD 0x006D9FF0
void Tactical::Select_Rubber_Band(void (*select_callback)(ObjectClass * object))
{
#if defined(YR_X64_DX11)
	if (!Active_Pointer_Box(*this, Map.IsRubberBand)) return;
	const Rect box = Pointer_Box(*this);
	// Retire our endpoints before a callback can replace the camera.
	End_Rubber_Band();
	Select_These(box, select_callback);
#else
	if (RubberBandStart != Point2D(0, 0)) {

		Point2D start = RubberBandStart;
		Point2D end = RubberBandEnd;

		if (start.X > end.X) {
			swap(start.X, end.X);
		}
		if (start.Y > end.Y) {
			swap(start.Y, end.Y);
		}

		Select_These(Rect(start, end.X - start.X + 1, end.Y - start.Y + 1), select_callback);
		RubberBandStart = Point2D(0, 0);
	}
#endif
}

// FUNCTION: GAMEMD 0x006DA080
int Tactical::Rubber_Band_Contains_Selectable(void)
{
#if defined(YR_X64_DX11)
	if (!Selectable_View_Current()) return false;
	const Rect rect = Pointer_Box(*this);
	const auto scroll = Pointer_Origin(*this);
	const auto area = Pointer_Box_Mask(scroll, rect);
#else
	const Point2D scroll(TacPixelX, TacPixelY);
	Point2D start = RubberBandStart;
	Point2D end = RubberBandEnd;

	if (start.X > end.X) {
		swap(start.X, end.X);
	}
	if (start.Y > end.Y) {
		swap(start.Y, end.Y);
	}

	Rect rect(start, end.X - start.X + 1, end.Y - start.Y + 1);
#endif
	if (rect.Is_Valid()) {
		for (int index = 0; index < SelectableCount; index++) {
#if defined(YR_X64_DX11)
			if (Skip_Pointer_Group(index, SelectableCount, area)) continue;
#endif
			Selectable const & sel = Selectable_At(index);
			if (sel.Object != NULL && sel.Object->IsActive) {
				Point2D pos = sel.Position - scroll;
				if (rect.Is_Point_Within(pos)) {
#if defined(YR_X64_DX11)
					if (Selectable_Fogged(*sel.Object)) continue;
#endif
					return(true);
				}
			}
		}
	}
	return(false);
}

// FUNCTION: GAMEMD 0x006DA160
void Tactical::End_Rubber_Band(void)
{
	RubberBandStart = Point2D(0, 0);
	RubberBandEnd = Point2D(0, 0);
}

// FUNCTION: GAMEMD 0x006DA180
void Tactical::Draw_Rubber_Band(void)
{
#if defined(YR_X64_DX11)
	if (!Active_Pointer_Box(*this, Map.IsRubberBand) || YR::Display::RenderContext::Changes() ||
		!YR::Display::battleCapture.InputReady() || !LogicalSurface || !NormalDrawer) return;
	const auto rect = Pointer_Box(*this);
	const auto color = NormalDrawer->Convert_Pixel(15);
	LogicalSurface->Draw_Rect(TacticalRect, rect, color);
#else
	if (RubberBandStart != Point2D(0, 0)) {

		Point2D start = RubberBandStart;
		Point2D end = RubberBandEnd;

		if (end.X < start.X) {
			swap(start.X, end.X);
		}
		if (end.Y < start.Y) {
			swap(start.Y, end.Y);
		}

		int w = (end.X - start.X) + 1;
		int h = (end.Y - start.Y) + 1;
		int color = NormalDrawer->Convert_Pixel(15);
		Rect rect(start, w, h);
		LogicalSurface->Draw_Rect(TacticalRect, rect, color);
	}
#endif
}

// FUNCTION: GAMEMD 0x006DA230
FacingType Tactical::Scroll_Dir(FacingType dir)
{
	static Point2D _scroll[FACING_COUNT] = 	{
		Point2D(0, -1),
		Point2D(1, -1),
		Point2D(1, 0),
		Point2D(1, 1),
		Point2D(0, 1),
		Point2D(-1, 1),
		Point2D(-1, 0),
		Point2D(-1, -1)
	};

	static FacingType _newdir[9] = {
		FACING_NW, FACING_N, FACING_NE,
		FACING_W, FACING_NONE, FACING_E,
		FACING_SW, FACING_S, FACING_SE
	};

	Point2D oldpos = TacticalCoord;
	Point2D newpos = oldpos + _scroll[dir];

	if (newpos != oldpos) {
		Point2D diff = TacticalCoord - Clamp_Pixel_To_Tactical(newpos);
		return(_newdir[(diff.Y + 1) * 3 + diff.X + 1]);
	}
	return(dir);
}

// SYNTHETIC: GAMEMD 0x006DA350 SYMBOL
// _$E265

// FUNCTION: GAMEMD 0x006DA360
Cell Tactical::Clamp_Cursor_To_Tactical(Cell const & cell, Cell const * list)
{
	return(cell);
}

// FUNCTION: GAMEMD 0x006DA370
void Tactical::Noop(int)
{
}

#if defined(YR_X64_DX11)
static ObjectClass* Pick_Selectable(Tactical& camera, const Point2D& point, PointerQuery& query)
{
    ++pointerTotals.picks;
    auto& interrupted = query.interrupted;
    if (!Selectable_View_Current()) { interrupted = true; return nullptr; }
    const auto scroll = Pointer_Origin(camera);
    const int TacPixelX = scroll.X, TacPixelY = scroll.Y;
    const int SelectableCount = camera.SelectableCount;
#else
// FUNCTION: GAMEMD 0x006DA380
ObjectClass * Tactical::Get_Selectable_Object(Point2D const & point)
{
#endif
	ObjectClass * best = NULL;
	unsigned int bestdist = -1;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const bool filter=GameExtensions::Battle::Enabled(YR_B_POINTER);
#if !defined(YR_X64_DX11)
	bool interrupted=false;
#else
	BuildingClass* facade = nullptr;
	InfantryClass* occupier = nullptr;
	YR::View::PointerSight sight, bestSight, facadeSight;
#endif
	const auto allowed=[&](ObjectClass* obj) {
#if defined(YR_X64_DX11)
		sight = {};
		if (!obj) return false;
		const auto* actor = obj->Is_Techno() ? static_cast<const TechnoClass*>(obj) : nullptr;
		if (actor && (!actor->IsActive || actor->IsInLimbo || Selectable_Fogged(*actor) ||
			(actor->IsOwnedByPlayer && GameExtensions::Units::Parts::SkipPointer(*actor)))) return false;
		if (!filter && (!actor || actor->IsOwnedByPlayer)) return true;

		// Only a visibility or extension call borrows candidates.
		// A callback can withdraw the earlier hit or the wall fallback,
		// even when the candidate being queried itself survives.
		if (TacticalMap != &camera) { interrupted = true; return false; }
		query.borrowed = true;
		const PointerSubject subject(actor), prior(best), wall(facade), lead(occupier);
		PointerFilter lease;
		const auto current = [&]() {
			interrupted = !lease.Current(&camera) || !subject.Current() || !prior.Current() ||
				!wall.Current() || !lead.Current() || !sight.Current() ||
				!bestSight.Current() || !facadeSight.Current();
			return !interrupted;
		};
		// Keep the native virtual sensor query. It can detach an actor
		// before the extension has even received its first event.
		if (actor && !actor->IsOwnedByPlayer) {
			const bool visible = sight.Read(*actor);
			if (!current() || !visible) return false;
		}
		if (!filter) return true;
#else
		if (!obj) return false;
		if (!filter)
			return !obj->Is_Techno() || YR::View::VisibleToPointer(*static_cast<TechnoClass*>(obj));
#endif
		auto e=GameExtensions::Battle::Native(YR_B_POINTER,1,PlayerPtr,obj);
		e.position={point.X,point.Y,0};
		e.instance=obj->Fetch_ID();
		if (obj->Is_Techno()) {
			auto* tech=static_cast<TechnoClass*>(obj);
#if !defined(YR_X64_DX11)
			if (!YR::View::VisibleToPointer(*tech)) return false;
#endif
			if (!tech->TClass) return false;
			e.kind=6;
			e.type_index=tech->TClass->Fetch_Heap_ID();
			GameExtensions::Battle::Audience(e,*tech);
		} else if (obj->Fetch_RTTI()==RTTI_TERRAIN) {
			auto* terrain=static_cast<TerrainClass*>(obj);
			if (!terrain->Class) return false;
			e.kind=YR_B_GROUND;
			e.type_index=terrain->Class->Fetch_Heap_ID();
			e.data.audience.type_name=terrain->Class->Name();
		} else if (obj->Fetch_RTTI()==RTTI_OVERLAY) {
			auto* overlay=static_cast<OverlayClass*>(obj);
			if (!overlay->Class) return false;
			e.kind=0;
			e.type_index=overlay->Class->HeapID;
			e.data.audience.type_name=overlay->Class->Name();
		} else return true;
#if defined(YR_X64_DX11)
		const bool accepted = GameExtensions::Battle::Reduce(e,0,1)!=0;
		return current() && accepted;
#else
		return GameExtensions::Battle::Reduce(e,0,1)!=0;
#endif
	};
#endif

	int pixelx = point.X + TacPixelX;
	int pixely = point.Y + TacPixelY;

#if defined(YR_X64_DX11) && defined(YR_MODERN_BUILD) && defined(_WIN64)
	// A wall or roof can project over empty ground. Reuse this pointer pass,
	// never scan Buildings or the selection a second time. Native hits win.
	// Mixed selections must garrison through this wall-fallback regardless of
	// selection order: any selected occupier infantry qualifies, not just the
	// first selected object. The per-object click dispatch decides admission.
	const bool canGarrison = Keyboard && !Map.PendingObject && Map.IsTargettingMode == SUPER_NONE &&
		!Map.IsRepairMode && !Map.IsSellMode && !Map.IsPowerMode && !Map.IsWaypointMode && !Map.PlaceBeaconMode;
	for (int lead_index=0;canGarrison && lead_index<CurrentObject.Count();++lead_index) {
		auto* lead=CurrentObject[lead_index];
		if (lead && lead->RTTI==RTTI_INFANTRY && static_cast<InfantryClass*>(lead)->Class &&
			static_cast<InfantryClass*>(lead)->Class->Occupier) {
			occupier=static_cast<InfantryClass*>(lead); break;
		}
	}
	if (occupier && (Keyboard->Down(Options.KeyForceAttack1) || Keyboard->Down(Options.KeyForceAttack2) ||
		Keyboard->Down(Options.KeyForceMove1) || Keyboard->Down(Options.KeyForceMove2))) occupier=nullptr;
	int front=0;
	const auto area = YR::ECS::PointerBands::Mask::Around(pixelx, pixely);
#endif
	for (int index = 0; index < SelectableCount; index++) {
#if defined(YR_X64_DX11) && defined(YR_MODERN_BUILD) && defined(_WIN64)
		if ((best || !occupier) && Skip_Pointer_Group(index, SelectableCount, area)) continue;
#endif
		Tactical::Selectable & sel = Selectable_At(index);
#if defined(YR_X64_DX11) && defined(YR_MODERN_BUILD) && defined(_WIN64)
		const auto dist = YR::ECS::PointerDistance(sel.Position.X, sel.Position.Y, pixelx, pixely);
		// A garrison facade can be hit far from its marker. All other
		// off-cursor entries can be rejected before touching their owners.
		if ((dist >= bestdist || dist >= 200) && (best || !occupier)) continue;
#endif
		ObjectClass * obj = sel.Object;

		if (obj != NULL) {

			TechnoClass const * tech = Dynamic_Cast<TechnoClass const *>((AbstractClass const *)obj);
			bool pass = false;

			if (tech != NULL) {
				if (obj->IsActive && !tech->IsInLimbo) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					pass = true; // Only test visibility for candidates within pointer range.
#else
					if (tech->IsOwnedByPlayer || tech->Cloak != CLOAKED || Map[tech->Center_Coord()].Is_Sensed(PlayerPtr->HeapID)) {
						pass = true;
					}
#endif
				}
			}

			if (tech == NULL) {
				if (obj->Class_Of() != NULL && obj->Class_Of()->RTTI == RTTI_TERRAINTYPE) {
					TerrainTypeClass * type = (TerrainTypeClass *)obj->Class_Of();
					if (type->IsVeinhole) {
						pass = true;
					}
				}
			}

			if (pass) {
#if !defined(YR_X64_DX11) || !defined(YR_MODERN_BUILD) || !defined(_WIN64)
				Point2D pos = sel.Position - Point2D(pixelx, pixely);
				unsigned int dist = int(double(pos.X * pos.X) + double(pos.Y * pos.Y) * 0.5);
#endif
				if (dist < bestdist && dist < 200) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					if (!allowed(obj)) {
						if (interrupted) return nullptr;
						continue;
					}
#endif
					bestdist = dist;
					best = obj;
#if defined(YR_X64_DX11)
					bestSight = sight;
					facadeSight = {};
					facade = nullptr;
#endif
				}
#if defined(YR_X64_DX11) && defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (!best && occupier && obj->RTTI==RTTI_BUILDING && (!facade || sel.Position.Y>front)) {
					auto* site=static_cast<BuildingClass*>(obj);
					if (site->Class && site->Class->CanBeOccupied && YR::Display::Hits_Garrison_Art(*site,
						Point2D(pixelx - camera.TacPixelX, pixely - camera.TacPixelY)) &&
						allowed(site)) {
						const PointerSubject wall(site), lead(occupier), prior(facade);
						PointerFilter lease;
						query.borrowed = true;
						const auto current = [&]() {
							interrupted = !lease.Current(&camera) || !wall.Current() || !lead.Current() || !prior.Current() ||
								!sight.Current() || !facadeSight.Current();
							return !interrupted;
						};
						const auto center = site->Center_Coord();
						if (!current()) return nullptr;
						const bool admit = !Map[center.As_Cell()].Is_Shrouded() && site->CanBeOccupiedBy(occupier);
						if (!current()) return nullptr;
						if (admit) {
							facade=site;
							facadeSight = sight;
							front=sel.Position.Y;
						}
					}
					if (interrupted) return nullptr;
				}
#endif
			}
		}
	}
	if (best != NULL) {
#if defined(YR_X64_DX11)
		query.winner = bestSight;
#endif
		return(best);
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#if defined(YR_X64_DX11)
	const auto* tile = query.resolved ? query.resolved :
		YR::Common::Space::Lookup(Map, Project_Pointer_Cell(camera, point, scroll, nullptr));
	auto* obj = tile ? tile->Cell_Occupier() : nullptr;
#else
	auto* obj=Map[Cell(Pixel_To_Cell(TacticalRect.Top_Left()+point))].Cell_Occupier();
#endif
	// Only when a candidate was rejected, continue on the same cell's chain.
	// No extra radius scan or rebuilding of the selectable index.
	while (obj && !allowed(obj)) {
		if (interrupted) return nullptr;
		obj=obj->Next;
	}
#if defined(YR_X64_DX11)
	if (!obj && facade) {
		query.winner = facadeSight;
		return facade;
	}
	if (obj) query.winner = sight;
#endif
	return obj;
#else
	return(Map[Cell(Pixel_To_Cell(TacticalRect.Top_Left() + point))].Cell_Occupier());
#endif
}


#if defined(YR_X64_DX11)
ObjectClass* Tactical::Get_Selectable_Object(const Point2D& point)
{
    PointerQuery query;
    return Pick_Selectable(*this, point, query);
}

namespace {
struct PointerGround {
    Point2D local;
    Coord ground;
    Cell hit;
    const CellClass* tile{};

    bool Project(Tactical& camera, const YR::Display::BattleInputView& view, Point2D screen)
    {
        if (!view.Contains(screen.X, screen.Y)) return false;
        view.To_Local(screen.X, screen.Y);
        local = screen;
        hit = Project_Pointer_Cell(camera, local, Pointer_Origin(camera), &ground);
        if (ground == COORD_NONE || !Map.In_Radar(ground)) return false;
        tile = YR::Common::Space::Lookup(Map, hit);
        return tile != nullptr;
    }
};
}

bool YR::Display::Resolve_Battle_Cell(const Point2D& screen, Cell& cell)
{
    const auto view = Capture_Battlefield_Input_View();
    PointerGround point;
    if (!view.Valid() || !Selectable_View_Current() || !point.Project(*TacticalMap, view, screen)) return false;
    cell = point.hit;
    return true;
}

namespace {
// The one-shot legacy API does not retain a callback receipt.
struct ResolvedPointer {
    PointerGround point;
    YR::View::PointerSight sight{};
    ObjectClass* object{};
    int height{};
    bool fog{}, shadow{};

    bool Resolve(const Point2D& relative, const YR::Display::BattleInputView& view);
};

bool ResolvedPointer::Resolve(const Point2D& relative, const YR::Display::BattleInputView& view)
{
    using namespace YR::Display;
    if (relative.X < 0 || relative.Y < 0 || !view.Valid() || !Scen || !Selectable_View_Current()) return false;
    auto* camera = TacticalMap;
    if (!point.Project(*camera, view, relative + Point2D(view.tacticalX, view.tacticalY))) return false;
    const auto& [local, ground, hit, tile] = point;
    const Coord raised(hit, Map.Get_Height_GL(Coord(hit)));
    const auto shadowed = [&]() { return MainWindow && Map.Is_Shrouded(raised); };
    const auto fogged = [&]() {
        if (!Scen->Special.IsFogOfWar) return false;
        const auto* building = tile->Cell_Building();
        return building ? bool(building->IsFogged) : MainWindow && Map.Is_Fogged(raised);
    };
    const bool blocked = shadowed(), obscured = fogged();
    ObjectClass* target = nullptr;
    if (!blocked && !obscured) {
        const bool mapped = tile->IsMapped, underFog = tile->IsFogged;
        const auto fogFrame = tile->FogFrame;
        PointerQuery query{tile};
        target = Pick_Selectable(*camera, local, query);
        // An interrupted sprite hit is not a valid order on the ground.
        // Recheck the numeric mapping and the borrowed tile only on paths
        // which actually entered an extension or virtual sensing call.
        if (query.interrupted || (query.borrowed &&
            (!Battlefield_Input_View_Current(view) || camera != TacticalMap || !Scen ||
             !Selectable_View_Current() || YR::Common::Space::Lookup(Map, hit) != tile ||
             mapped != tile->IsMapped || underFog != tile->IsFogged || fogFrame != tile->FogFrame ||
             Map.Get_Height_GL(Coord(hit)) != raised.Z || shadowed() || fogged()))) return false;
        sight = query.winner;
    }
    height = raised.Z;
    object = target;
    fog = obscured;
    shadow = blocked;
    return true;
}
} // namespace

bool YR::Display::Resolve_Battle_Point(const Point2D& relative, Cell& cell, Coord& coord,
    ObjectClass*& object, bool& fog, bool& shadow)
{
    ResolvedPointer read;
    if (!read.Resolve(relative, Capture_Battlefield_Input_View())) return false;
    cell = read.point.hit;
    coord = read.point.ground;
    object = read.object;
    fog = read.fog;
    shadow = read.shadow;
    return true;
}

bool YR::Display::BattlePointRead::Resolve(const Point2D& relative, Cell& cell, Coord& coord,
    ObjectClass*& object, bool& underFog, bool& underShadow)
{
    if (tile) return false; // A receipt cannot be rebound to a second click.
    view = Capture_Battlefield_Input_View();
    ResolvedPointer read;
    if (!read.Resolve(relative, view)) return false;
    const auto source = SelectableAudience::Read();
    audience = source.viewer;
    revealed = source.revealed;
    fogRule = source.fog;
    pass = selectablePass;
    viewer = PlayerPtr;
    camera = TacticalMap;
    tile = read.point.tile;
    mapped = tile->IsMapped;
    obscured = tile->IsFogged;
    fogFrame = tile->FogFrame;
    height = read.height;
    cell = hit = read.point.hit;
    coord = read.point.ground;
    underFog = fog = read.fog;
    underShadow = shadow = read.shadow;
    object = read.object;
    if (object) {
        target = object;
        id = object->ID;
        sequence = TargetTracker.RegistrationSequence();
        live = TargetTracker.Count();
        subject = PointerSubject(object);
        sight = read.sight;
        previous = active;
        active = this;
    }
    return true;
}

YR::Display::BattlePointRead::~BattlePointRead()
{
    if (target) active = previous;
}

void YR::Display::BattlePointRead::Detach(const void* object) noexcept
{
    // Only simultaneously nested callbacks, never actors or hit entries.
    for (auto* read = active; read; read = read->previous)
        if (read->target == object) read->camera = nullptr;
}

bool YR::Display::BattlePointRead::Registered() const noexcept
{
    if (!camera || camera != TacticalMap || viewer != PlayerPtr || pass != selectablePass ||
        view.world != ECS::WorldLifetime()) return false;
    if (!target || (sequence == TargetTracker.RegistrationSequence() && live == TargetTracker.Count())) return true;
    if (id <= 0) return false;
    const auto* entry = TargetTracker.Find_Index(id);
    return entry && entry->Data == target && entry->Registration <= sequence;
}

bool YR::Display::BattlePointRead::Current() const noexcept
{
    if (!Registered() || !Scen || !Battlefield_Input_View_Current(view) || !Selectable_View_Current() ||
        pass != selectablePass || audience != CurrentBattleView() || revealed != SelectableAudience::Revealed() ||
        fogRule != Scen->Special.IsFogOfWar || Common::Space::Lookup(Map, hit) != tile ||
        mapped != tile->IsMapped || obscured != tile->IsFogged || fogFrame != tile->FogFrame) return false;
    if (!subject.Current() || !sight.Current()) return false;
    const Coord raised(hit, height);
    if (Map.Get_Height_GL(Coord(hit)) != height || shadow != bool(MainWindow && Map.Is_Shrouded(raised)))
        return false;
    if (!fogRule) return true;
    const auto* building = tile->Cell_Building();
    return fog == (building ? bool(building->IsFogged) : bool(MainWindow && Map.Is_Fogged(raised)));
}
#endif

// FUNCTION: GAMEMD 0x006DA560
void Tactical::Detach(AbstractClass const * target, bool all)
{
#if defined(YR_X64_DX11)
	YR::Display::BattlePointRead::Detach(target);
	if (PointerFilter::active) PointerFilter::active->detached = true;
	shown->Detach(target, SelectableCount);
	if (pendingHits) producing->Detach(target, pendingHits);
	if (sealedHits) sealed->Detach(target, sealedHits);
#else
	for (int index = 0; index < MAX_SELECTABLE_OBJECTS; index++) {
		Selectable & sel = Selectable_At(index);
		if (sel.Object == (ObjectClass *)target) {
			sel.Object = NULL;
		}
	}
#endif

	if (target == Map.CurrentBuildingCopy) {
		Map.FUN_004A8D50(NULL);
		Map.CurrentBuildingCopy = NULL;
		Map.CurrentBuildingTypeCopy = 0;
		Map.CurrentBuildingOwnerArrayIndexCopy = HOUSE_NONE;
	}
}

bool IsTypeSelecting(void);
namespace Game { void __fastcall UICommands_TypeSelect_7327D0(char const * name); }

// FUNCTION: GAMEMD 0x006DA5C0
void Tactical::Select_These(Rect const & rect, void (*select_callback)(ObjectClass * object))
{
	AllowVoice = true;
#if defined(YR_X64_DX11)
	if (!Selectable_View_Current()) return;
	const auto audience = SelectableAudience::Read();
	const auto pass = selectablePass;
	const auto input = YR::Display::battleCapture.Input();
	const int cameraX = TacPixelX, cameraY = TacPixelY;
	const auto pixels = YR::Display::battleCapture.PresentedPixels();
	const auto scroll = Pointer_Origin(*this);
	const auto area = Pointer_Box_Mask(scroll, rect);
#else
	const Point2D scroll(TacPixelX, TacPixelY);
#endif

	if (rect.Is_Valid()) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// Only a box gesture with low-priority types configured needs this
		// preflight. Stop at the first eligible normal object. A later match
		// must suppress earlier low objects before Select or a callback runs.
		bool filter=false;
		if (GameExtensions::RuleViews::FilterBox() || GameExtensions::Units::Parts::Filter()) {
			for (int i=0;i<SelectableCount;++i) {
#if defined(YR_X64_DX11)
				if (Skip_Pointer_Group(i, SelectableCount, area)) continue;
#endif
				const auto& sel=Selectable_At(i);
				auto* obj=sel.Object;
				if (!obj || !obj->IsActive || !obj->Is_Techno() || obj->IsInLimbo ||
					!rect.Is_Point_Within(sel.Position-scroll)) continue;
#if defined(YR_X64_DX11)
				if (Selectable_Fogged(*obj)) continue;
#endif
				auto* owner=obj->Owner_HouseClass();
				if (owner && owner->Is_Player_Control() && obj->CanBeSelected() && obj->CanBeSelectedNow() &&
					!GameExtensions::RuleViews::LowSelection(obj->Techno_Type_Class()) &&
					!GameExtensions::Units::Parts::Low(*static_cast<const TechnoClass*>(obj))) {
					filter=true;
					break;
				}
			}
		}
#endif

		for (int index = 0; index < SelectableCount; index++) {
#if defined(YR_X64_DX11)
			if (Skip_Pointer_Group(index, SelectableCount, area)) continue;
#endif
			Selectable const & sel = Selectable_At(index);
			ObjectClass * obj = sel.Object;

			if (obj == NULL || !obj->IsActive) {
				continue;
			}

			Point2D pos = sel.Position - scroll;

			if (!rect.Is_Point_Within(pos)) {
				continue;
			}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#if defined(YR_X64_DX11)
			if (Selectable_Fogged(*obj)) continue;
#endif
			if (filter && obj->Is_Techno() && (GameExtensions::RuleViews::LowSelection(obj->Techno_Type_Class()) ||
				GameExtensions::Units::Parts::Low(*static_cast<const TechnoClass*>(obj)))) continue;
#endif
			if (IsTypeSelecting()) {
				Game::UICommands_TypeSelect_7327D0(obj->Selection_Group());
			} else if (select_callback == NULL) {

				bool force = false;

				if (obj->RTTI == RTTI_BUILDING) {
					BuildingTypeClass * type = ((BuildingClass *)obj)->Class;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					if (type->CanMassSelect()) {
#else
					if (type->UndeploysInto && type->IsVehicle()) {
#endif
						force = true;
					}
				}

				HouseClass * hptr = obj->Owner_HouseClass();
				if (hptr != NULL && hptr->Is_Player_Control() &&
					obj->CanBeSelected() &&
					(obj->RTTI != RTTI_BUILDING || force)) {
					if (obj->Select()) {
						AllowVoice = false;
					}
				}
			} else {
				select_callback(obj);
			}
#if defined(YR_X64_DX11)
			// Select can fire a tag and replace the view, even rebuilding
			// a same-size list before control returns to this gesture.
			if (TacticalMap != this || pass != selectablePass || input != YR::Display::battleCapture.Input() ||
				pixels != YR::Display::battleCapture.PresentedPixels() || audience != SelectableAudience::Read() ||
				cameraX != TacPixelX || cameraY != TacPixelY) break;
#endif
		}
	}
	AllowVoice = true;
}

// FUNCTION: GAMEMD 0x006DA740
void __fastcall FUN_006DA740(Tactical * tactical)
{
	while (CurrentObject.Count()) {
		CurrentObject[0]->Unselect();
	}
	SetNavCycleMode(0);
}

// FUNCTION: GAMEMD 0x006DA770
bool __fastcall FUN_006DA770(Tactical *)
{
	if (CurrentObject.Count() == 1) {
		ObjectClass * object = CurrentObject[0];
		if (object->Owner_HouseClass() != NULL) {
			if (Session.Type == GAME_NORMAL) {
				if (!object->Owner_HouseClass()->IsPlayerControl) {
					object->Unselect();
					return true;
				}
			} else {
				if (!object->Owner_HouseClass()->Is_Player_Control()) {
					object->Unselect();
					return true;
				}
			}
		}
	}
	return false;
}

// FUNCTION: GAMEMD 0x006DA7D0
void Tactical::Flag_Cell(CellClass & cell)
{
	if (Map.DrawFlags == GS_REDRAW_DIRTY && cell.LastRedrawFrame != Frame && (cell.IsMapped || cell.VisibilityChanged
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		|| YR::Spawn::Replay::FullMap()
#endif
	)) {
		cell.LastRedrawFrame = Frame;

		Coord coord = cell.Cell_Coord();

		Coord ground = Coord(coord.X, coord.Y, 0);

		Point2D pixel;
		if (cell.IsMapped && cell.IsVisible) {
			Coord_To_Pixel(ground, pixel);
		} else {
			Coord_To_Pixel(ground, pixel);
		}

		if (pixel.X >= TacticalRect.X - 30
			&& pixel.Y >= -30
			&& pixel.X <= TacticalRect.X + TacticalRect.Width + 30
			&& pixel.Y <= TacticalRect.Y + TacticalRect.Height + 15) {

#if defined(YR_X64_DX11)
			if (auto* inbox = YR::Display::TerrainInbox::Current()) {
				const Cell id = cell.Fetch_CellID();
				inbox->Flag(Terrain_Stamp(*this), id.X, id.Y);
			} else
#endif
			if (CellRedrawCount < 799) {
				CellRedraw[CellRedrawCount] = &cell;
				CellRedrawCount++;
#if defined(YR_X64_DX11)
			} else {
				// A single complete view redraw supersedes this list and
				// suppresses further dirty-cell collection until it is drawn.
				CellRedrawCount = 0;
				Map.Flag_To_Redraw(GS_REDRAW_TACTICAL);
#endif
			}
			cell.VisibilityChanged = false;
			IsToRedraw = true;
		}
	}
}

// FUNCTION: GAMEMD 0x006DA980
void Tactical::Reset_Dirty_Rectangles(void)
{
#if defined(YR_X64_DX11)
	if (auto* inbox = YR::Display::TerrainInbox::Current()) inbox->Cancel();
	DirtyAreas.Reset_Active();
#else
	while (DirtyAreas.Count() > 0) {
		DirtyAreas.Delete_Index(0);
	}
#endif
}


#if defined(YR_X64_DX11)
#include "game/render_navigation.inc"
#else
// FUNCTION: GAMEMD 0x006DA9D0
void Tactical::Draw_Rally_Points(bool inshroud)
{
	static bool _pattern[16] = {true, true, true, true, true, false, false, false,
								true, true, true, true, true, false, false, false};
	int phase = (0x7FFFFFFF - Frame) % TICKS_PER_SECOND;
	int shadow = DSurface::Build_Hicolor_Pixel(BlackColor);
	for (int index = CurrentObject.Count() - 1; index >= 0; --index) {
		ObjectClass * object = CurrentObject[index];
		if (object->Fetch_RTTI() == RTTI_BUILDING && object->IsActive && object->IsSelected) {
			BuildingClass * building = (BuildingClass *)object;
            if (building->House != PlayerPtr) continue;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
            if (building->CurrentMission==MISSION_DECONSTRUCTION) continue;
#endif
            auto draw=[&](AbstractClass* target,bool secondary) {
                if (!target) return;
				Coord center = building->Center_Coord();
				Point2D start;
				Coord_To_Pixel(center, start);
				start += Point2D(TacticalRect.X, TacticalRect.Y);
				Coord rally = target->Center_Coord();
                if (!Map.Is_Valid(rally.As_Cell())) return;
				rally.Z = Map.Get_Height_GL(rally);
				if (Map[rally].IsUnderBridge) {
					rally.Z += BRIDGE_LEPTON_HEIGHT;
				}
				Point2D end;
				Coord_To_Pixel(rally, end);
				end += Point2D(TacticalRect.X, TacticalRect.Y);
				Point2D offset(0, 2);
				start += offset;
				end += offset;
				if (Clip_Line_To_Rect(start, end, TacticalRect)) {
					LogicalSurface->Draw_Masked_Dashed_Line(start, end, shadow, _pattern, phase, inshroud);
				}
				RGBClass rgb = secondary ? RGBClass(255,255,255) : building->House->RemapColorRGB;
				int color = DSurface::Build_Hicolor_Pixel(rgb);
				start.Y--;
				end.Y--;
				if (Clip_Line_To_Rect(start, end, TacticalRect)) {
					LogicalSurface->Draw_Masked_Dashed_Line(start, end, color, _pattern, phase, inshroud);
				}
				start.Y--;
				end.Y--;
				if (Clip_Line_To_Rect(start, end, TacticalRect)) {
					LogicalSurface->Draw_Masked_Dashed_Line(start, end, color, _pattern, phase, inshroud);
				}
            };
            if (building->Is_Move_Override()) draw(building->ArchiveTarget,false);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
            if (building->SecondaryRally && GameExtensions::RuleViews::HasSecondaryRallyPoint(building->Class))
                draw(building->SecondaryRally,true);
#endif
        }
    }
}

static bool WaypointLinePattern[16] = {
	true, true, true, true, true, false, false, false,
	true, true, true, true, true, false, false, false
};

// FUNCTION: GAMEMD 0x006DAD60
void Tactical::Draw_Waypoints(bool inshroud)
{
	int phase = (0x7FFFFFFF - Frame) % TICKS_PER_SECOND;
	MouseType cursor = MouseType(60);
	int start = Map.Get_Mouse_Start_Frame(cursor);
	int framecount = Map.Get_Mouse_Frame_Count(cursor);
	int frame = WaypointAnimCounter % framecount + start;

	if (Debug_Map) {
		return;
	}

	unsigned short * table = (unsigned short *)MouseDrawer->Get_Translate_Table();
	unsigned short saved_colors[8];
	memcpy(saved_colors, table + 1, sizeof(saved_colors));

	static ShapeSet const * mouseshapes = NULL;
	if (mouseshapes == NULL) {
		mouseshapes = (ShapeSet const *)FileSystem::LoadFile("MOUSE.SHA", false);
	}

	Point2D offset(0, TacticalRect.Y + 1);
	int coloridx = (Scen->Theater != THEATER_SNOW) ? LTGREY : BLACK;

	PathType path = PATH_FIRST;
	do {
		PlayerPtr->Ensure_Path(path);

		int count = PlayerPtr->Paths[path]->Waypoint_Count();
		if (count != 0) {
			Map.Update_Waypoint_Color(path);
		}

		for (int index = 0; index < count; index++) {
			WaypointClass * waypoint = PlayerPtr->Paths[path]->Get_Waypoint(index);

			Point2D pixel;
			bool onscreen = Coord_To_Pixel(waypoint->Location, pixel)
				&& ((inshroud && Map.Is_Shrouded(waypoint->Location))
					|| (!inshroud && !Map.Is_Shrouded(waypoint->Location)));
			pixel.Y += TacticalRect.Y;

			if (onscreen) {
				Draw_Shape(*LogicalSurface, *MouseDrawer, mouseshapes, frame, pixel - offset,
					TacticalRect, (ShapeFlags_Type)(SHAPE_CENTER | SHAPE_WIN_REL));

				static wchar_t buffer[4];
				swprintf(buffer, L"%d", index);
				Point2D relative = pixel - offset;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				{
					Point2D textPosition = Point2D(relative.X - 1, relative.Y - 25);
					Simple_Text_Print_Wide(buffer, LogicalSurface, &TacticalRect, &textPosition,
						ColorSchemes[coloridx], 0, (TextPrintType)(TPF_CENTER | TPF_EFNT), 1);
				}
#else
				Simple_Text_Print_Wide(buffer, LogicalSurface, &TacticalRect, &Point2D(relative.X - 1, relative.Y - 25),
					ColorSchemes[coloridx], 0, (TextPrintType)(TPF_CENTER | TPF_EFNT), 1);
#endif
			}

			WaypointClass * next = PlayerPtr->Paths[path]->Get_Next_Waypoint(waypoint);
			if (next != NULL) {
				Point2D nextpixel;
				Coord_To_Pixel(next->Location, nextpixel);
				nextpixel.Y += TacticalRect.Y;

				if (Clip_Line_To_Rect(pixel, nextpixel, TacticalRect)) {
					if (path == PlayerPtr->SelectedPath) {
						phase = LogicalSurface->Draw_Masked_Dashed_Line(pixel, nextpixel,
							MouseDrawer->Convert_Pixel(3), WaypointLinePattern, phase, inshroud);
					} else {
						LogicalSurface->Draw_Masked_Line(pixel, nextpixel,
							MouseDrawer->Convert_Pixel(3), inshroud);
					}
				}
			}
		}
	} while (++path < PATH_COUNT);

	memcpy(table + 1, saved_colors, sizeof(saved_colors));
}

#endif

// FUNCTION: GAMEMD 0x006DB210
void Tactical::Debug_Draw_Occupier_Links(void)
{
	Map.Reset_Iterator();
	CellClass * cellptr = Map.Iterate();
	int ocolor1 = DSurface::Build_Hicolor_Pixel(255, 255, 0);
	int lcolor = DSurface::Build_Hicolor_Pixel(255, 0, 255);
	int ocolor2 = DSurface::Build_Hicolor_Pixel(0, 255, 255);
	while (cellptr != NULL) {
		ObjectClass * object;

		object = cellptr->Cell_Occupier(false);
		if (object != NULL) {
			Coord coord1 = cellptr->Cell_Coord();
			Point2D start;
			Coord_To_Pixel(coord1, start);
			Coord coord2 = object->Center_Coord();
			Point2D end;
			Coord_To_Pixel(coord2, end);
			Rect rect(start.X - 1, start.Y - 1, 3, 3);
			LogicalSurface->Fill_Rect(TacticalRect, rect, ocolor1);
			LogicalSurface->Draw_Line(TacticalRect, start, end, ocolor1);
		}

		object = cellptr->Cell_Occupier(true);
		if (object != NULL) {
			Coord coord1 = cellptr->Cell_Coord();
			Point2D start;
			Coord_To_Pixel(coord1, start);
			start += Point2D(0, -60);
			Coord coord2 = object->Center_Coord();
			Point2D end;
			Coord_To_Pixel(coord2, end);
			Rect rect(start.X - 1, start.Y - 1, 3, 3);
			LogicalSurface->Fill_Rect(TacticalRect, rect, ocolor2);
			LogicalSurface->Draw_Line(TacticalRect, start, end, ocolor2);
		}
		cellptr = Map.Iterate();
	}

	for (int i = Objects.Count() - 1; i >= 0; i--) {
		ObjectClass * object = Objects[i];
		if (object->Next != NULL) {
			Coord coord1 = object->Center_Coord();
			Point2D start;
			Coord_To_Pixel(coord1, start);
			Coord coord2 = object->Next->Center_Coord();
			Point2D end;
			Coord_To_Pixel(coord2, end);
			LogicalSurface->Draw_Line(TacticalRect, start, end, lcolor);
		}
	}
}

// FUNCTION: GAMEMD 0x006DB620
void Tactical::Debug_Draw_Occupation_Flags(void)
{
	Map.Reset_Iterator();
	CellClass *cellptr = Map.Iterate();
	int color = DSurface::Build_Hicolor_Pixel(255, 255, 0);
	while (cellptr != NULL) {
		Rect render = cellptr->Cell_Render_Rect();
		Rect inter = Intersect(render, TacticalRect);
		if (inter.Is_Valid()) {
			Coord coord = cellptr->Cell_Coord();
			Point2D pixel;
			Coord_To_Pixel(coord, pixel);
			Rect rect;
			rect = Rect(pixel.X - 2, TacticalRect.Y + pixel.Y - 2, 4, 4);

			// Mark ground occupancy.
			if (cellptr->Flag.Occupy.NE) {
				LogicalSurface->Fill_Rect(rect + Point2D(10, 0), color);
			}
			if (cellptr->Flag.Occupy.SE) {
				LogicalSurface->Fill_Rect(rect + Point2D(0, 6), color);
			}
			if (cellptr->Flag.Occupy.SW) {
				LogicalSurface->Fill_Rect(rect + Point2D(-10, 0), color);
			}
			if (cellptr->Flag.Occupy.Building || cellptr->Flag.Occupy.Monolith || cellptr->Flag.Occupy.Vehicle) {
				LogicalSurface->Fill_Rect(rect, color);
			}

			// Mark bridge occupancy above ground.
			if (cellptr->BridgeFlag.Occupy.NE) {
				LogicalSurface->Fill_Rect(rect + Point2D(10, -60), color);
			}
			if (cellptr->BridgeFlag.Occupy.SE) {
				LogicalSurface->Fill_Rect(rect + Point2D(0, -66), color);
			}
			if (cellptr->BridgeFlag.Occupy.SW) {
				LogicalSurface->Fill_Rect(rect + Point2D(-10, -60), color);
			}
			if (cellptr->BridgeFlag.Occupy.Building || cellptr->BridgeFlag.Occupy.Monolith || cellptr->BridgeFlag.Occupy.Vehicle) {
				LogicalSurface->Fill_Rect(rect + Point2D(0, -60), color);
			}
		}
		cellptr = Map.Iterate();
	}
}

// FUNCTION: GAMEMD 0x006DBB60
bool Tactical::Draw_3D_Line(Coord const & coord1, Coord const & coord2, int color, bool write_depth)
{
	Point2D start;
	Coord_To_Pixel(coord1, start);
	Point2D end;
	Coord_To_Pixel(coord2, end);

	LogicalSurface->Draw_Depth_Shaded_Line(TacticalRect, start, end, color,
		14 - Z_Lepton_To_Pixel(coord1.Z), 14 - Z_Lepton_To_Pixel(coord2.Z), write_depth);
	return(true);
}

// FUNCTION: GAMEMD 0x006DBCE0
HRESULT STDMETHODCALLTYPE Tactical::GetClassID(CLSID * retval)
{
	if (retval == NULL) return(E_POINTER);
	*retval = CLSID_TacticalMapClass;
	return(S_OK);
}

// FUNCTION: GAMEMD 0x006DBD20
HRESULT STDMETHODCALLTYPE Tactical::Load(IStream * stream)
{
	HRESULT result = BASECLASS::Load(stream);
	if (SUCCEEDED(result)) {
		new (this) Tactical(NoInitClass());
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		AresBounty::Clear();
#endif

#if defined(YR_X64_DX11)
		Retire_Pointer_Images();
#endif
		SelectableCount = 0;
		for (int i = 0; i < CellRedrawCount; i++) {
			Swizzle_Pointer(&CellRedraw[i]);
		}

		Set_Tactical_Position(TacticalCoord);
		result = S_OK;
	}
	return(result);
}

// FUNCTION: GAMEMD 0x006DBE00
HRESULT STDMETHODCALLTYPE Tactical::Save(IStream * stream, BOOL cleardirty)
{
	HRESULT result = BASECLASS::Save(stream, cleardirty);
	if (SUCCEEDED(result)) {
		result = S_OK;
	}
	return(result);
}


#if defined(YR_X64_DX11)
#include "game/render_radial.inc"
#endif

// FUNCTION: GAMEMD 0x006DBE20
void Tactical::Draw_Radial_Indicators(void)
{
#if defined(YR_X64_DX11)
	static YR::Display::RadialPulses pulses;
	YR::Display::Draw_Radial_Views(pulses);
#else
	int count = CurrentObject.Count();
	for (int i = 0; i < count; ++i) {
		ObjectClass * object = CurrentObject[i];
		if (object->Class_Of() && object->Class_Of()->IsHasRadialIndicator) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (object->Fetch_RTTI() != RTTI_BUILDING && object->Is_Techno()) {
				auto unit = static_cast<TechnoClass *>(object);
				if (unit->Deactivated || !unit->House || !unit->House->Is_Player_Control()) continue;
				auto type = unit->Techno_Type_Class();
				int radius = type->RadialIndicatorRadius;
				if (radius < 0) {
					if (type->GapGenerator) radius = type->GapRadiusInCells;
					else if (auto slot = unit->GetTurretWeapon(); slot && slot->Weapon)
						radius = slot->Weapon->Range / 256;
				}
				if (radius > 0) DrawRadialIndicator(unit->Center_Coord(), unit->House->RemapColorRGB,
					float(radius), false, true, false, true);
				continue;
			}
#endif
			object->Draw_Radial_Indicator(1);
		}
	}
	if (!Options.ActionLines) return;
	BuildingClass * pending = (BuildingClass *)Map.PendingObjectPtr;
	if (pending && pending->Fetch_RTTI() == RTTI_BUILDING) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// One draw per resulting circle. No building search on repeated paints.
		if (PlayerPtr && pending->Class) {
			for (const auto& ring:BuildingIndex::EnhancerPreview(PlayerPtr,pending->Class->HeapID,Map.ZoneCell)) {
				Coord center=ring.origin;
				center.Z=Map.Get_Height_GL(center);
				DrawRadialIndicator(center,PlayerPtr->RemapColorRGB,float(ring.radius),false,true,false,true);
			}
		}
#endif
		if (pending->GetRadialIndicatorRange() > 0) {
			Cell zone = Map.ZoneCell;
			Coord center = Map[zone].Cell_Coord();
			static RGBClass black(0, 0, 0);
			static int pulse = 0;
			static int direction = 1;
			pulse += direction * 10;
			if (pulse >= 100) direction = -1;
			else if (pulse <= 0) direction = 1;
			RGBClass color = pending->House->RemapColorRGB;
			color.Adjust(pulse, black);
			int range = pending->GetRadialIndicatorRange();
			DrawRadialIndicator(center, color, (float)range, false, true, false, true);
			int nearest = INT_MAX;
			int buildings = PlayerPtr->Buildings.Count();
			for (int j = 0; j < buildings; ++j) {
				BuildingClass * building = PlayerPtr->Buildings[j];
				if (building && building->IsActive && building != pending && building->Class == pending->Class) {
					Cell zone = Map.ZoneCell;
					int distance = zone.Distance_To(building->Center_Coord().As_Cell());
					if (distance <= range * 2 && distance < nearest) nearest = distance;
				}
			}
			for (int k = 0; k < buildings; ++k) {
				BuildingClass * building = PlayerPtr->Buildings[k];
				if (building && building->IsActive && building != pending && building->Class == pending->Class) {
					Cell zone = Map.ZoneCell;
					int distance = zone.Distance_To(building->Center_Coord().As_Cell());
					if (distance == nearest) building->Draw_Radial_Indicator(0);
				}
			}
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	} else if (unsigned(Map.IsTargettingMode) < unsigned(SuperWeaponTypes.Count())) {
#else
	} else if (Map.IsTargettingMode != -1) {
#endif
		SuperWeaponTypeClass * type = SuperWeaponTypes[Map.IsTargettingMode];
		float range = type->Range;
		if (range > 0) {
			Cell zone = Map.ZoneCell;
			Coord position = Map[zone].Cell_Coord();
			Coord center(position.X + (2 - CELL_LEPTON_W / 2), position.Y + (2 - CELL_LEPTON_H / 2), position.Z);
			static RGBClass black(0, 0, 0);
			static int pulse = 0;
			static int direction = 1;
			pulse += direction * 10;
			if (pulse >= 100) direction = -1;
			else if (pulse <= 0) direction = 1;
			int shade = pulse;
			int step = direction;
			RGBClass color = Houses[PlayerPtr->HeapID]->RemapColorRGB;
			RGBClass faded;
			if (type->LineMultiplier > 0) {
				for (int line = 0; line <= type->LineMultiplier * range; ++line) {
					faded = color;
					shade += step * 10;
					if (shade >= 100) step = -1;
					else if (shade <= 0) step = 1;
					faded.Adjust(shade, black);
					DrawRadialIndicator(center, faded, (float)line / type->LineMultiplier, false, true, false, false);
				}
			} else {
				color.Adjust(shade, black);
				DrawRadialIndicator(center, color, range, false, true, false, true);
			}
		}
	}
#endif
}


// SYNTHETIC: GAMEMD 0x006DC400 SYMBOL
// _$E268

// SYNTHETIC: GAMEMD 0x006DC410 SYMBOL
// _$E267

// FUNCTION: GAMEMD 0x006DC420
int Tactical::Selectable_Count(void)
{
#if defined(YR_X64_DX11)
	if (!Selectable_View_Current()) return 0;
#endif
	return(SelectableCount);
}

// FUNCTION: GAMEMD 0x006DC430
ObjectClass * Tactical::Selectable_Object(int index)
{
#if defined(YR_X64_DX11)
	if (index < 0 || index >= Selectable_Count()) return nullptr;
	auto* object = Selectable_At(index).Object;
	return object && !Selectable_Fogged(*object) ? object : nullptr;
#else
	return(Selectable_At(index).Object);
#endif
}

// FUNCTION: GAMEMD 0x006DC450
// Tactical::Fetch_RTTI

// FUNCTION: GAMEMD 0x006DC460
// Tactical::Fetch_Object_Size

// SYNTHETIC: GAMEMD 0x006DC470
// ??_GTactical@@UAEPAXI@Z

// TEMPLATE: GAMEMD 0x006DC4C0
// ??Z?$TPoint2D@H@@QAEABV0@ABV0@@Z

// TEMPLATE: GAMEMD 0x006DC4E0
// ?Clear@?$DynamicVectorClass@UDirtyAreaStruct@@@@UAEXXZ

// TEMPLATE: GAMEMD 0x006DC510
// ?ID@?$DynamicVectorClass@UDirtyAreaStruct@@@@UAEHPBUDirtyAreaStruct@@@Z

// TEMPLATE: GAMEMD 0x006DC540
// ?GetItem@?$VectorClass@UDirtyAreaStruct@@@@UBE?AUDirtyAreaStruct@@H@Z

// TEMPLATE: GAMEMD 0x006DC580
// ?Clear@?$DynamicVectorClass@PAVShadowControlClass@@@@UAEXXZ

// TEMPLATE: GAMEMD 0x006DC5B0
// ?ID@?$DynamicVectorClass@PAVShadowControlClass@@@@UAEHPBQAVShadowControlClass@@@Z

// TEMPLATE: GAMEMD 0x006DC5D0
// ?GetItem@?$VectorClass@PAVShadowControlClass@@@@UBEPAVShadowControlClass@@H@Z

// TEMPLATE: GAMEMD 0x006DC5E0
// ??8?$VectorClass@UDirtyAreaStruct@@@@UBE_NABV0@@Z
// TEMPLATE: GAMEMD 0x006DC660
// ?Resize@?$VectorClass@UDirtyAreaStruct@@@@UAE_NHPBUDirtyAreaStruct@@@Z

// TEMPLATE: GAMEMD 0x006DC780
// ?Clear@?$VectorClass@UDirtyAreaStruct@@@@UAEXXZ

// TEMPLATE: GAMEMD 0x006DC7B0
// ?ID@?$VectorClass@UDirtyAreaStruct@@@@UAEHABUDirtyAreaStruct@@@Z

// TEMPLATE: GAMEMD 0x006DC820
// ?ID@?$VectorClass@UDirtyAreaStruct@@@@UAEHPBUDirtyAreaStruct@@@Z

// TEMPLATE: GAMEMD 0x006DC850
// ?Resize@?$DynamicVectorClass@UDirtyAreaStruct@@@@UAE_NHPBUDirtyAreaStruct@@@Z

// TEMPLATE: GAMEMD 0x006DC970
// ?ID@?$DynamicVectorClass@UDirtyAreaStruct@@@@UAEHABUDirtyAreaStruct@@@Z

// TEMPLATE: GAMEMD 0x006DC9D0
// ??8?$VectorClass@PAVShadowControlClass@@@@UBE_NABV0@@Z

// TEMPLATE: GAMEMD 0x006DCA10
// ?Resize@?$VectorClass@PAVShadowControlClass@@@@UAE_NHPBQAVShadowControlClass@@@Z

// TEMPLATE: GAMEMD 0x006DCAC0
// ?Clear@?$VectorClass@PAVShadowControlClass@@@@UAEXXZ

// TEMPLATE: GAMEMD 0x006DCAF0
// ?ID@?$VectorClass@PAVShadowControlClass@@@@UAEHABQAVShadowControlClass@@@Z

// TEMPLATE: GAMEMD 0x006DCB30
// ?ID@?$VectorClass@PAVShadowControlClass@@@@UAEHPBQAVShadowControlClass@@@Z

// TEMPLATE: GAMEMD 0x006DCB50
// ?Resize@?$DynamicVectorClass@PAVShadowControlClass@@@@UAE_NHPBQAVShadowControlClass@@@Z

// TEMPLATE: GAMEMD 0x006DCC00
// ?ID@?$DynamicVectorClass@PAVShadowControlClass@@@@UAEHABQAVShadowControlClass@@@Z

// SYNTHETIC: GAMEMD 0x006DCC30
// ??_G?$VectorClass@UDirtyAreaStruct@@@@UAEPAXI@Z

// SYNTHETIC: GAMEMD 0x006DCC80
// ??_G?$DynamicVectorClass@UDirtyAreaStruct@@@@UAEPAXI@Z

// SYNTHETIC: GAMEMD 0x006DCCD0
// ??_G?$VectorClass@PAVShadowControlClass@@@@UAEPAXI@Z

// SYNTHETIC: GAMEMD 0x006DCD20
// ??_G?$DynamicVectorClass@PAVShadowControlClass@@@@UAEPAXI@Z



#include "super.h"

static inline int Draw_Super_Weapon_Timers(int index)
{
	int supers = ShowTimers.Count();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const bool styled = supers && PlayerPtr && GameExtensions::PrepareTimers(*PlayerPtr);
	for (int row = 0; row < supers; ++row) {
		const int s = styled ? GameExtensions::TimerIndex(row) : row;
		auto* timer = ShowTimers[s];
		if (!timer || !AresSW::TimerVisible(*timer)) continue;
		if (styled && GameExtensions::TimerPercentage(row)) {
			const int left = timer->Control;
			const int total = timer->GetRechargeTime();
			if (!timer->IsSuspended || Session.Type != GAME_NORMAL || left != total) {
				Draw_Timer_Value(index++, ColorSchemes[timer->House->Scheme], left > 0 && total > 0 ? 1 : 0,
					timer->Class->UIName, &timer->BlinkTimer, &timer->BlinkState,
					GameExtensions::TimerText(row, left, total));
			}
			continue;
		}
#else
	for (int s = 0; s < supers; s++) {
#endif
		bool suspended = ShowTimers[s]->IsSuspended;
		if (!suspended || Session.Type != GAME_NORMAL || ShowTimers[s]->Control != ShowTimers[s]->GetRechargeTime()) {
			Tactical::DrawTimer(index, ColorSchemes[ShowTimers[s]->House->Scheme], ShowTimers[s]->Control / 15, ShowTimers[s]->Class->UIName, &ShowTimers[s]->BlinkTimer, &ShowTimers[s]->BlinkState);
			index++;
		}
	}
	return(index);
}
