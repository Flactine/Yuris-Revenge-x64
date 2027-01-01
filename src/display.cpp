// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#include "always.h"
#if defined(YR_X64_DX11)
#include "game/battlefield_camera.h"
#include "game/render_pointer.h"
#include "game/pointer_read.h"
#include "game/extensions/extension_ui.h"
#include "palette_bank.h"
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/shroud_changes.h"
#include "game/ecs/parallel.h"
#include "game/distribution.h"
#include "game/hotkey_settings.h"
#include "voc.h"
#include "cast.h"
#include "techtype.h"
#include "builtype.h"
#include "houstype.h"
#include <unordered_set>
#include <bit>
#include "infantry.h"
#include "unit.h"
#ifdef YR_PATH_BENCHMARK
#include "game/traffic_probe.h"
#endif
#include "game/frame_cost.h"
#include "game/extensions/mouse_control.h"
#include "game/extensions/tooltip_ui.h"
#include "game/extensions/yrpp_b_commands.h"
#include "game/extensions/yrpp_a.h"
#include "game/extensions/group_order.h"
#include "game/extensions/rules_session.h"
#include "game/extensions/techno_ref.h"
#include "game/extensions/yrpp_b2_intent.inc"
#include "game/extensions/yrpp_b2_share.inc"
#include "game/extensions/heading.h"
#include "game/extensions/control_session.h"
#include "game/extensions/production_lines.h"
#include "game/extensions/line_placement.h"
#include "game/extensions/placement_forms.h"
#include "game/extensions/build_range.h"
#include "game/extensions/range_policy.h"
#include "game/extensions/techno_policy.h"
#include "game/phobos_ai.h"
#include "game/map_pack.h"
#if defined(YR_X64_DX11)
#include "game/view_cull.h"
#include "game/render_walk.h"
#include "game/ground_view.h"
#include "game/ecs/ground_roles.h"
#endif
#include "b64pipe.h"
#include <stdexcept>
#include <vector>
#endif
#include "rect.h"
#include "geometry.h"
#include "display.h"
#include "_alpha.h"
#include "_astar.h"
#include "_convert.h"
#include "_keyboar.h"
#include "_map.h"
#include "_mixfile.h"
#include "_palette.h"
#include "_rect.h"
#include "_rtti.h"
#include "_rules.h"
#include "_surface.h"
#include "_tactica.h"
#include "_tooltip.h"
#include "_xmouse.h"
#include "_zbuffer.h"
#include "airctype.h"
#include "animtype.h"
#include "astar.h"
#include "beacon.h"
#include "bsurface.h"
#include "building.h"
#include "builtype.h"
#include "bullettype.h"
#include "cctooltip.h"
#include "cell.h"
#include "conquer.h"
#include "convert.h"
#include "data.h"
#include "dbgprint.h"
#include "dsurface.h"
#include "effects.h"
#include "foot.h"
#include "globals.h"
#include "goptions.h"
#include "incdec.h"
#include "infatype.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/extensions/unit_runtime.h"
#include "game/extensions/unit_spawn.h"
#endif
#include "inline.h"
#include "isotype.h"
#include "keyboard.h"
#include "language\language.h"
#include "logic.h"
#include "mixfile.h"
#include "overtype.h"
#include "palette.h"
#include "queue.h"
#include "rules.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "mouse.h"
#include "weapon.h"
#endif
#include "session.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/observer_visibility.h"
#endif
#include "smudtype.h"
#include "sidebar.h"
#include "suprtype.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "super.h"
#include "game/ares_sw.h"
#include "game/common_sync.h"
#include "game/common_presentation.h"
#endif
#include "surface.h"
#include "tactical.h"
#include "tag.h"
#include "tagtype.h"
#include "terrtype.h"
#include "unittype.h"
#include "vein.h"
#include "vector3.h"
#include "vox.h"
#include "waypoint.h"
#include "xpipe.h"
#include "xstraw.h"
#include "zbuffer.h"
#include "color.hh"
#include "super.hh"
#include "cast.h"
#undef LoadString
#include "stringtable.h"

#include <cmath>

namespace Unsorted {
}
extern bool Debug_ForceScenario;

void __fastcall Unselect_All(void);
extern BeaconManagerClass BeaconManager;
void __fastcall Bandbox_Selection_Callback(ObjectClass * object);
bool __fastcall Is_Planning_Selection_Valid(void);
bool __fastcall Planning_Can_Add(void);
void __fastcall FUN_00731CF0(void);
bool __fastcall IsTypeSelecting(void);
void __fastcall Unselect_Units_Of_Type(char const * name);
namespace Game { void __fastcall UICommands_TypeSelect_7327D0(char const * name); }
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
bool __fastcall FUN_00731BF0(void);
bool __fastcall Planning_Active(void);
void __fastcall Modern_Type_Select_Visible(TechnoClass * primary, char const * name, char const * deploys_into, char const * undeploys_into);
static DWORD ModernLeftClickTime = 0;
static ObjectClass * ModernLeftClickObject = nullptr;
static bool ModernLeftClickValid = false;

static bool Modern_Is_Unit_Object(ObjectClass const * object)
{
	return object && (object->RTTI == RTTI_UNIT || object->RTTI == RTTI_INFANTRY
		|| object->RTTI == RTTI_AIRCRAFT);
}

void Select_Mobile_Type(ObjectClass* object, int range)
{
	if (!Modern_Is_Unit_Object(object) || !TacticalMap) return;
	const auto* type = object->Techno_Type_Class();
	const Cell center = object->Center_Coord().As_Cell();
	// Coord_To_Pixel tolerates a 360 x 180 margin for rendering. Multi-click
	// without a cell range is confined to the visible tactical crop.
	Rect visible(0,0,TacticalRect.Width,TacticalRect.Height);
#if defined(YR_X64_DX11)
	if (range<0) {
		const auto crop=YR::Display::Battlefield_Visible_View();
		visible=Rect(crop.x,crop.y,crop.width,crop.height);
	}
#endif
	// Only on a multi-click. Visible selection groups are not an exact type
	// match and would exclude off-screen units inside the configured bounds.
	for (int i = 0; i < Technos.Count(); ++i) {
		auto* t = Technos[i];
		if (!Modern_Is_Unit_Object(t) || t->IsSelected || !t->IsOwnedByPlayer || t->IsInLimbo
			|| t->Techno_Type_Class() != type || !t->CanBeSelected() || !t->CanBeSelectedNow()) continue;
		if (range >= 0) {
			const Cell cell = t->Center_Coord().As_Cell();
			if (std::abs(int(cell.X) - center.X) > range || std::abs(int(cell.Y) - center.Y) > range) continue;
		} else {
			Point2D pixel;
			if (!TacticalMap->Coord_To_Pixel(t->Center_Coord(), pixel) || !visible.Is_Point_Within(pixel)) continue;
		}
		t->Select();
	}
}
#endif

// SYNTHETIC: GAMEMD 0x004A8420 SYMBOL
// _$E2
// SYNTHETIC: GAMEMD 0x004A8440 SYMBOL
// _$E5
// SYNTHETIC: GAMEMD 0x004A8470 SYMBOL
// _$E8
// SYNTHETIC: GAMEMD 0x004A8490 SYMBOL
// _$E11
// SYNTHETIC: GAMEMD 0x004A84B0 SYMBOL
// _$E14
// SYNTHETIC: GAMEMD 0x004A84D0 SYMBOL
// _$E17
// SYNTHETIC: GAMEMD 0x004A84F0 SYMBOL
// _$E20
// SYNTHETIC: GAMEMD 0x004A8510 SYMBOL
// _$E23
// SYNTHETIC: GAMEMD 0x004A8550 SYMBOL
// _$E26
// SYNTHETIC: GAMEMD 0x004A8580 SYMBOL
// _$E29
// SYNTHETIC: GAMEMD 0x004A85B0 SYMBOL
// _$E32
// SYNTHETIC: GAMEMD 0x004A85E0 SYMBOL
// _$E35
// SYNTHETIC: GAMEMD 0x004A85F0 SYMBOL
// _$E38
// SYNTHETIC: GAMEMD 0x004A8610 SYMBOL
// _$E41

// SYNTHETIC: GAMEMD 0x004A8630 SYMBOL
// _$E235
// SYNTHETIC: GAMEMD 0x004A8680 SYMBOL
// _$E232
LayerClass DisplayClass::Layer[LAYER_COUNT];

void const * DisplayClass::ShadowShapes;
void const * DisplayClass::PlacementShapes;
void const * DAT_008A0418;

// SYNTHETIC: GAMEMD 0x004A86E0 SYMBOL
// _$E241
// SYNTHETIC: GAMEMD 0x004A8710 SYMBOL
// _$E238
DisplayClass::TacticalClass DisplayClass::TacButton;

// FUNCTION: GAMEMD 0x004A8730
DisplayClass::DisplayClass(void) :
	ZoneCell(CELL_NONE),
	ZoneOffset(0,0),
	CursorSize(0),
	ProximityCheck(false),
	ShroudCheck(false),
	CurrentFoundationCopy_CenterCell(CELL_NONE),
	CurrentFoundationCopy_TopLeftOffset(0,0),
	CurrentFoundationCopy_Data(0),
	CurrentBuildingCopy(0),
	CurrentBuildingTypeCopy(0),
	CurrentBuildingOwnerArrayIndexCopy(HOUSE_NONE),
	FollowingObject(false),
	FollowingObjectPtr(NULL),
	PendingObjectPtr(0),
	PendingObject(0),
	PendingHouse(HOUSE_NONE),
	IsRepairMode(false),
	IsSellMode(false),
	IsPowerMode(false),
	IsWaypointMode(false),
	PlaceBeaconMode(false),
	IsTargettingMode(SUPER_NONE),
	DraggedWaypoint(NULL),
	DraggedWaypointCoord(0,0,0),
	IsRubberBand(false),
	IsTentative(false),
	IsShadowPresent(false),
	Band(),
	NewX(0),
	NewY(0)
{
	ShadowShapes = NULL;
	PlacementShapes = NULL;
	DAT_008A0418 = NULL;
}

#include "filesystem.h"
extern Rect __fastcall Get_Title_Screen_Area(void);

// FUNCTION: GAMEMD 0x004A8850
void DisplayClass::One_Time(void)
{
	BASECLASS::One_Time();

	PlacementShapes = FileSystem::LoadFile("PLACE.SHP", false);
	ShadowShapes = FileSystem::LoadFile("SHADOW.SHP", false);

	Rect rect = Get_Title_Screen_Area();
	Set_View_Dimensions(rect);
}

// FUNCTION: GAMEMD 0x004A88C0
void DisplayClass::Init_Clear(void)
{
	BASECLASS::Init_Clear();

	PendingObjectPtr = 0;
	PendingObject = 0;
	PendingHouse = HOUSE_NONE;
	CursorSize = 0;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	ModernLeftClickTime = 0;
	if (const auto* service = GameExtensions::MouseControl()) service->clear_clicks(service->state);
	ModernLeftClickObject = nullptr;
	ModernLeftClickValid = false;
	CurrentBuildingCopy = nullptr;
	CurrentBuildingTypeCopy = nullptr;
	CurrentBuildingOwnerArrayIndexCopy = HOUSE_NONE;
	CurrentFoundationCopy_Data = nullptr;
	CurrentFoundationCopy_CenterCell = CELL_NONE;
	CurrentFoundationCopy_TopLeftOffset = Cell(0, 0);
#endif
	IsTargettingMode = SUPER_NONE;
	IsRepairMode = false;
	IsRubberBand = false;
	IsTentative = false;
	IsSellMode = false;
	IsPowerMode = false;

#if defined(YR_X64_DX11)
	YR::Display::RenderWalk<LAYER_COUNT>::Invalidate();
	++YR::Display::displayLayerRevision;
	YR::Display::groundView.Reset();
	YR::ECS::ClearGroundRoles();
#endif
	for (LayerType layer = LAYER_FIRST; layer < LAYER_COUNT; layer++) {
		Layer[layer].Init();
	}
}

// FUNCTION: GAMEMD 0x004A8930
void DisplayClass::Init_IO(void)
{
	BASECLASS::Init_IO();
	if (!Debug_Map) {
		TacButton.Zap();
		Add_A_Button(TacButton);
	}
}

// FUNCTION: GAMEMD 0x004A8960
#if defined(YR_X64_DX11)
void DisplayClass::Set_Tactical_Input_Rect(Rect const & area)
{
	TacButton.Set_Position(area.X, area.Y);
	TacButton.Set_Size(area.Width, area.Height);
}
#endif
void DisplayClass::Set_View_Dimensions(Rect const & dimensions)
{
	DebugString("Set_View_Dimensions(%d,%d,%d,%d)\n", dimensions.X, dimensions.Y, dimensions.Width, dimensions.Height);

	TacticalRect = dimensions;

	if (TacticalMap != NULL) {
		TacticalMap->Set_View_Dimensions(TacticalRect);

		Hide_Mouse();

		if (DepthBuffer != NULL) {
			DebugString("Deleting ZBuffer\n");
			delete DepthBuffer;
			DepthBuffer = NULL;
		}

		DepthBuffer = new ZBuffer(TacticalRect);
		DepthBuffer->Set_Scroll(ZBUFFER_MAX);
		DebugString("Allocating ZBuffer (%dx%d)\n", TacticalRect.Width, TacticalRect.Height);

		if (AlphaBuffer != NULL) {
			DebugString("Deleting ABuffer\n");
			delete AlphaBuffer;
			AlphaBuffer = NULL;
		}

		AlphaBuffer = new ABuffer(TacticalRect);
		DebugString("Allocating ABuffer (%dx%d)\n", TacticalRect.Width, TacticalRect.Height);

		Show_Mouse();
	}

	Map.Reposition_Sidebar();

	Rect button = TacticalRect;
#if defined(YR_X64_DX11)
	if (YR::Display::Battlefield_Active()) {
		button = Rect(YR::Display::Battlefield_Screen_Left(), 0,
			YR::Display::Battlefield_Screen_Width(), YR::Display::Battlefield_Screen_Height());
	}
#endif
	TacButton.X = button.X;
	TacButton.Y = button.Y;
	TacButton.Width = button.Width;
	TacButton.Height = button.Height;

	if (ToolTips != NULL) {
		ToolTip tooltip;
		tooltip.ID = 500;
		tooltip.Text = TXT_NONE;
		tooltip.Region = button;
		ToolTips->Remove(500);
		ToolTips->Add(&tooltip);
	}

	Session.Messages.Init(
		TacticalRect.X + 3, TacticalRect.Y,
		6,
		MAX_MESSAGE_LENGTH-14,
		7 * 2,
		-1, -1,
		0,
		20,
		MAX_MESSAGE_LENGTH - 14,
		TacticalRect.Width - 6);

	Session.Messages.Set_Width(TacticalRect.Width);

	DebugString("Set_View_Dimensions(exit)\n");
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
// Placement and the pending network order may have different lifetimes.
static Cell const *Copy_Footprint(std::vector<Cell> &buffer, Cell const *list)
{
	if (list != buffer.data()) {
		Cell const *end = list;
		while (*end != REFRESH_EOL) ++end;
		buffer.assign(list, end + 1);
	}
	return buffer.data();
}
#endif

// FUNCTION: GAMEMD 0x004A8BF0
void DisplayClass::Set_Cursor_Shape(Cell const * list)
{
	if (CursorSize) {
		Cursor_Mark(ZoneCell+ZoneOffset, false);
	}
	ZoneOffset = CELL_NONE;

	if (list) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		static std::vector<Cell> storage;
		CursorSize = Copy_Footprint(storage, list);
#else
		static Cell _list[120];

		memcpy(_list, list, sizeof(_list));
		CursorSize = _list;
#endif
		Cell dim = Get_Occupy_Dimensions(CursorSize);
		dim -= Cell(1,1);
		ZoneOffset = -dim / 2;
		Cursor_Mark(ZoneCell+ZoneOffset, true);
	} else {
		CursorSize = 0;
	}
}

// SYNTHETIC: GAMEMD 0x004A8D40 SYMBOL
// _$E247
// FUNCTION: GAMEMD 0x004A8D50
void DisplayClass::FUN_004A8D50(Cell const * list)
{
	if (CurrentFoundationCopy_Data) {
		Mark_Foundation_Copy(CurrentFoundationCopy_CenterCell+CurrentFoundationCopy_TopLeftOffset, false);
	}
	CurrentFoundationCopy_TopLeftOffset = CELL_NONE;

	if (list) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		static std::vector<Cell> storage;
		CurrentFoundationCopy_Data = Copy_Footprint(storage, list);
#else
		static Cell _list[50];

		memcpy(_list, list, sizeof(_list));
		CurrentFoundationCopy_Data = _list;
#endif
		Cell dim = Get_Occupy_Dimensions(CurrentFoundationCopy_Data);
		dim -= Cell(1,1);
		CurrentFoundationCopy_TopLeftOffset = -dim / 2;
		Mark_Foundation_Copy(CurrentFoundationCopy_CenterCell+CurrentFoundationCopy_TopLeftOffset, true);
	} else {
		CurrentFoundationCopy_Data = 0;
	}
}

// SYNTHETIC: GAMEMD 0x004A8EA0 SYMBOL
// _$E249

// FUNCTION: GAMEMD 0x004A8EB0
bool DisplayClass::Passes_Proximity_Check(ObjectTypeClass const * object, HousesType house, Cell const * list, Cell const & trycell) const
{
	if (house != PlayerPtr->HeapID) {
		return(true);
	}

	if (Debug_Map) {
		return(true);
	}

	if (list == NULL || trycell == CELL_NONE) {
		return(true);
	}

	if (object == NULL || object->RTTI != RTTI_BUILDINGTYPE) {
		return(true);
	}

	BuildingTypeClass const * building = static_cast<BuildingTypeClass const *>(object);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const auto decision=GameExtensions::BuildRange::Proximity(*PlayerPtr,*building,trycell.X,trycell.Y);
	if (decision!=GameExtensions::BuildRange::Decision::Native)
		return decision==GameExtensions::BuildRange::Decision::Allow;
#endif
	Rect footprint(trycell.X, trycell.Y, building->Width(), building->Height());
	int adj = building->Adjacent + 1;
	Rect range(footprint.X - adj, footprint.Y - adj, footprint.Width + adj * 2, footprint.Height + adj * 2);
	bool retval = false;

	for (int x = range.X; x < range.X + range.Width; x++) {
		for (int y = range.Y; y < range.Y + range.Height; y++) {
			Cell newcell(x, y);

			if (!footprint.Is_Point_Within(Point2D(newcell.X, newcell.Y))) {
				BuildingClass * newbase = Map[newcell].Cell_Building();
				if (newbase) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					if (newbase->DeliveryNoBase) continue;
#endif
					if (newbase->House->HeapID == house && newbase->Class->IsBase) {
						retval = true;
					}
					if (Session.Options.BuildOffAlly && newbase->House->Is_Ally(Houses[house]) && newbase->Class->EligibleForAllyBuilding) {
						retval = true;
					}
				}
			}
		}
	}

	return(retval);
}

// FUNCTION: GAMEMD 0x004A9070
bool DisplayClass::Passes_Shroud_Check(ObjectTypeClass const * object, HousesType house, Cell const * list, Cell const & trycell) const
{
	if (house != PlayerPtr->HeapID || Debug_Map) {
		return(true);
	}
	if (list == NULL || trycell == CELL_NONE || object == NULL || object->RTTI != RTTI_BUILDINGTYPE) {
		return(true);
	}

	BuildingTypeClass const * building = static_cast<BuildingTypeClass const *>(object);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (GameExtensions::BuildRange::Unlimited(PlayerPtr,building)) return true;
	if (building->CustomFoundation && !building->ToTile) {
		for (; *list != REFRESH_EOL; ++list) {
			Cell c = trycell + *list;
			if (!Map.In_Radar(c)) return false;
			Coord coord = c.As_Coord();
			coord.Z = Map.Get_Height_GL(coord);
			if (Map.Is_Shrouded(coord)) return false;
		}
		return true;
	}
#endif
	Rect footprint(trycell.X, trycell.Y, building->Width(), building->Height());
	int x = footprint.X;
	if (x < footprint.X + footprint.Width) {
		do {
			for (int y = footprint.Y; y < footprint.Y + footprint.Height; ++y) {
				Coord coord = Cell(x, y).As_Coord();
				coord.Z = Map.Get_Height_GL(coord);
				if (Map.Is_Shrouded(coord)) {
					if (building->ToTile == NULL) {
						return(false);
					}
					goto done;
				}
			}
		} while (++x < footprint.X + footprint.Width);
	}
done:
	return(true);
}

// FUNCTION: GAMEMD 0x004A91B0
Cell DisplayClass::Set_Cursor_Pos(Cell const & xpos)
{
	Cell result;
	Cell pos = xpos;

	if (pos == CELL_NONE) {
#if defined(YR_X64_DX11)
		if (!MouseCursor || !YR::Display::Resolve_Battle_Cell(MouseCursor->Get_Mouse_Point(), pos))
			return ZoneCell;
#else
		Point2D const & current = MouseCursor->Get_Mouse_Point();
		Rect bounds = TacticalRect;
		if (bounds.Is_Point_Within(current)) {
			result = Map.Click_Cell_Calc(Get_Mouse_Point());
			if (result != CELL_NONE) {
				pos = result;
			}
		} else {
			pos = TacticalMap->Pixel_To_Cell(Get_Mouse_Point() - bounds.TopLeft);
		}
#endif
	}

	if (CursorSize == NULL) {
		result = ZoneCell;
		ZoneCell = pos;
		return(result);
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const auto* previousShape=PendingObject;
	if (PendingObjectPtr && !Debug_Map) pos=GameExtensions::Placing::Cursor(pos);
#endif
	Cell cursor;
	if (!Debug_Map) {
		cursor = TacticalMap->Clamp_Cursor_To_Tactical(pos + ZoneOffset, CursorSize) - ZoneOffset;
	} else {
		cursor = pos;
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (cursor == ZoneCell && previousShape==PendingObject) return cursor;
#else
	if (cursor == ZoneCell) return(cursor);
#endif

	result = ZoneCell;
	if (CursorSize != NULL) {
		if (cursor != ZoneCell && ZoneCell != CELL_NONE) {
			Cursor_Mark(ZoneCell+ZoneOffset, false);
		}
		if (cursor != CELL_NONE) {
			Cursor_Mark(cursor+ZoneOffset, true);
		}
	}
	ZoneCell = cursor;
	ProximityCheck = Passes_Proximity_Check(PendingObject, PendingHouse, CursorSize, ZoneCell+ZoneOffset);
	ShroudCheck = Passes_Shroud_Check(PendingObject, PendingHouse, CursorSize, ZoneCell+ZoneOffset);

	return(result);
}

// FUNCTION: GAMEMD 0x004A94F0
Cell DisplayClass::Get_Occupy_Dimensions(Cell const * list) const
{
	int min_x = MAP_CELL_W;
	int max_x = -MAP_CELL_W;
	int min_y = MAP_CELL_H;
	int max_y = -MAP_CELL_H;
	int x,y;

	Cell cell(0, 0);

	if (list != NULL) {
		while (*list != REFRESH_EOL) {
			x = list->X;
			y = list->Y;

			max_x = MAX(max_x, x);
			min_x = MIN(min_x, x);
			max_y = MAX(max_y, y);
			min_y = MIN(min_y, y);

			list++;
		}

		cell.X = MAX(1, max_x - min_x + 1);
		cell.Y = MAX(1, max_y - min_y + 1);
	}
	return(cell);
}

// FUNCTION: GAMEMD 0x004A95A0
void DisplayClass::Cursor_Mark(Cell const & pos, bool on)
{
	Cell const * ptr;
	CellClass * cellptr;

	if (pos == CELL_NONE) return;

	ptr = CursorSize;
	while (*ptr != REFRESH_EOL) {
		Cell cell = Cell(pos + *ptr++);
		if (In_Radar(cell)) {
			cellptr = &(*this)[cell];
			if (on) {
				cellptr->IsCursorHere = true;
			} else {
				cellptr->IsCursorHere = false;
			}
		}
	}
}

// FUNCTION: GAMEMD 0x004A9650
void DisplayClass::Mark_Foundation_Copy(Cell const & pos, bool on)
{
	Cell const * ptr;
	CellClass * cellptr;

	if (pos == CELL_NONE) return;

	ptr = CurrentFoundationCopy_Data;
	while (*ptr != REFRESH_EOL) {
		Cell cell = Cell(pos + *ptr++);
		if (In_Radar(cell)) {
			cellptr = &(*this)[cell];
			if (on) {
				cellptr->IsFoundationCopyHere = true;
			} else {
				cellptr->IsFoundationCopyHere = false;
			}
		}
	}
}

// FUNCTION: GAMEMD 0x004A9700
void DisplayClass::AI(KeyNumType & input, Point2D const & xy)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	GameExtensions::Distribution::Poll();
#endif
	BASECLASS::AI(input, xy);
}

// FUNCTION: GAMEMD 0x004A9720
void DisplayClass::Submit(ObjectClass const * object)
{
	if (object) {
#if defined(YR_X64_DX11)
		YR::Display::RenderWalk<LAYER_COUNT>::Move move(object);
		// Only a synchronous transfer can carry a body that was painted
		// in the old layer. A new occurrence waits for its first draw.
		const bool carried = object->Layer != LAYER_NONE && object->IsVisible;
#endif
		if (object->Layer != LAYER_NONE) {
			void (DisplayClass::*remove)(ObjectClass const *) = &DisplayClass::Remove;
			(this->*remove)(object);
		}
		LayerType layer = object->In_Which_Layer();
		if (layer != LAYER_NONE) {
			if (Layer[layer].Submit(object, (layer == LAYER_GROUND))) {
				((ObjectClass *)object)->Layer = layer;
#if defined(YR_X64_DX11)
				const_cast<ObjectClass*>(object)->IsVisible = carried;
#endif
			}
		}
	}
}

// FUNCTION: GAMEMD 0x004A9770
void DisplayClass::Remove(ObjectClass const * object)
{
	if (object) {
		if (object->Layer != LAYER_NONE) {
#if defined(YR_X64_DX11)
			++YR::Display::displayLayerRevision;
			// No later walk will clear an absent slot. Withdraw visibility
			// here, even on the repair path and on a failed re-submission.
			const_cast<ObjectClass*>(object)->IsVisible = false;
			// Delete normally looks up this slot itself. Share that lookup
			// with the ground index and keep the original first-match rule.
			auto& layer = Layer[object->Layer];
			const int slot = layer.ID(const_cast<ObjectClass*>(object));
			if (slot >= 0 && layer.Delete_Index(slot)) {
				YR::Display::RenderWalk<LAYER_COUNT>::Erase(object->Layer, slot, layer.Count() + 1, object);
				if (object->Layer == LAYER_GROUND) {
					YR::Display::groundView.Erase(slot, layer.Count() + 1);
					if (auto* roles = YR::ECS::groundRoles.get()) roles->Erase(slot, layer.Count() + 1);
				}
#else
			if (Layer[object->Layer].Delete((ObjectClass *)object)) {
#endif
				((ObjectClass *)object)->Layer = LAYER_NONE;
			}

			if (object->Layer != LAYER_NONE) {
#if defined(YR_X64_DX11)
				YR::Display::RenderWalk<LAYER_COUNT>::Invalidate();
				YR::Display::groundView.Reset();
				YR::ECS::ClearGroundRoles();
#endif
				for (int l = LAYER_FIRST; l < LAYER_COUNT; l++) {
					while (Layer[l].Delete((ObjectClass *)object)) { }
				}
				((ObjectClass *)object)->Layer = LAYER_NONE;
			}
		}
	}
}

// FUNCTION: GAMEMD 0x004A9840
bool DisplayClass::Scroll_Map(FacingType facing, int & distance, bool really)
{
	if (distance == 0 && !really) return(false);

#if defined(YR_X64_DX11)
	if (YR::Display::Battlefield_Fixed()) return false;
	const bool east = facing == FACING_E || facing == FACING_NE || facing == FACING_SE;
	const bool west = facing == FACING_W || facing == FACING_NW || facing == FACING_SW;
	if (distance > 0 && (east || west) && YR::Display::Battlefield_Edge_Scroll(east, really)) {
		if (!really || facing == FACING_E || facing == FACING_W) return true;
		// Keep the vertical part of diagonal scrolling while the trim moves.
		facing = facing == FACING_NE || facing == FACING_NW ? FACING_N : FACING_S;
	}
#endif
	if (!really) {
		return(TacticalMap->Scroll_Dir(facing) != FACING_NONE);
	}

	TacticalMap->Scroll_Map(facing, distance);
	return(true);
}

// FUNCTION: GAMEMD 0x004A9890
bool DisplayClass::Map_Cell(Cell const & cell, HouseClass * house)
{
	CellClass * cellptr = &(*this)[cell];

	bool wasfogged = cellptr->IsFogMapped == false;
	bool changed = !cellptr->IsFogMapped || !cellptr->IsMapped;
	bool newlymapped = changed;

	cellptr->IsToFog = false;

	cellptr->IsFogMapped = true;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	ShroudChanges::state.FogChanged(*this,cell);
	if (!cellptr->IsMapped || (wasfogged && Scen->Special.IsFogOfWar)) ShroudChanges::state.Changed(cell);
#endif
	cellptr->IsMapped = true;

	signed char sframe = TacticalMap->Cell_Shadow(cell, false);
	if (sframe != cellptr->ShadowFrame) {
		changed = true;
		cellptr->ShadowFrame = sframe;
	}
	if (cellptr->ShadowFrame == -1) {
		cellptr->IsVisible = true;
	}

	signed char fframe = TacticalMap->Cell_Shadow(cell, true);
	if (fframe != cellptr->FogFrame) {
		changed = true;
		cellptr->FogFrame = fframe;
	}
	if (cellptr->FogFrame == -1) {
		cellptr->IsFogVisible = true;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		ShroudChanges::state.FogChanged(*this,cell);
#endif
	}

	if (changed) {
		TacticalMap->Flag_Cell(*cellptr);
	}

	for (FacingType dir = FACING_FIRST; dir < FACING_COUNT; dir++) {
		int	shadow;
		int fog;

		Cell c = AdjacentCell[(int)dir & 7] + cell;
		CellClass * cptr = &(*this)[c];

		if (c != cell && !cptr->IsVisible) {
			shadow = TacticalMap->Cell_Shadow(c, false);

			if (shadow == -1) {
				if (!cptr->IsMapped) {
					Map_Cell(c, house);
				} else {
					cptr->IsVisible = true;
					TacticalMap->Flag_Cell(*cptr);
					for (FacingType dir2 = FACING_FIRST; dir2 < FACING_COUNT; dir2++) {
						Cell cc = AdjacentCell[(int)dir2 & 7] + c;
						CellClass * scptr = &(*this)[cc];
						signed char sframe = TacticalMap->Cell_Shadow(cc, false);
						if (sframe != scptr->ShadowFrame) {
							scptr->ShadowFrame = sframe;
							TacticalMap->Flag_Cell(*scptr);
						}
					}
				}
			} else {
				if (shadow != -2 && !cptr->IsMapped) {
					Map_Cell(c, house);
				} else {
					if (shadow >= 0 && shadow != cptr->ShadowFrame) {
						cptr->ShadowFrame = shadow;
						TacticalMap->Flag_Cell(*cptr);
					}
				}
			}
		}

		if (c != cell && !cptr->IsFogVisible) {
			fog = TacticalMap->Cell_Shadow(c, true);

			if (fog == -1) {
				if (!cptr->IsFogMapped) {
					Map_Cell(c, house);
				} else {
					cptr->IsFogVisible = true;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					ShroudChanges::state.FogChanged(*this,c);
#endif
					TacticalMap->Flag_Cell(*cptr);
					for (FacingType dir2 = FACING_FIRST; dir2 < FACING_COUNT; dir2++) {
						Cell cc = AdjacentCell[(int)dir2 & 7] + c;
						CellClass * fcptr = &(*this)[cc];
						signed char fframe = TacticalMap->Cell_Shadow(cc, true);
						if (fframe != fcptr->FogFrame) {
							fcptr->FogFrame = fframe;
							TacticalMap->Flag_Cell(*fcptr);
						}
					}
				}
			} else {
				if (fog != -2 && !cptr->IsFogMapped) {
					Map_Cell(c, house);
				} else {
					if (fog >= 0 && fog != cptr->FogFrame) {
						cptr->FogFrame = fog;
						TacticalMap->Flag_Cell(*cptr);
					}
				}
			}
		}
	}

	if (changed) {
		Map.Reveal_Nearby_Technos(cellptr, house, newlymapped);
	}

	if (cellptr->IsFogMapped && wasfogged && Scen->Special.IsFogOfWar) {
		cellptr->Unfog_Cell();
	}

	return(changed);
}

// FUNCTION: GAMEMD 0x004A9CA0
bool DisplayClass::RevealFogShroud(Cell const & cell, HouseClass * house, bool increase)
{
	CellClass * cellptr = &(*this)[cell];

	bool wasfogged = cellptr->IsFogMapped == false;
	bool changed = !cellptr->IsFogMapped || !cellptr->IsMapped;
	bool newlymapped = changed;

	cellptr->IsToFog = false;
	cellptr->IsFogMapped = true;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	ShroudChanges::state.FogChanged(*this,cell);
	if (wasfogged && Scen->Special.IsFogOfWar) ShroudChanges::state.Changed(cell);
#endif

	if (increase) {
		cellptr->IncreaseShroudCounter();
	} else {
		cellptr->ReduceShroudCounter();
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Always apply the counter transition above, even for overlapping sight disks.
	static_assert(MAP_CELL_W == ShroudChanges::Pitch && MAP_CELL_H == ShroudChanges::Pitch);
	if (!changed && (!Scen->Special.IsFogOfWar || !cellptr->IsFogged) && cellptr->ShadowFrame == -1 && cellptr->FogFrame == -1 &&
		ShroudChanges::state.open.FullyMapped(Map, cell, cellptr, Frame)) {
		cellptr->IsVisible = true;
		cellptr->IsFogVisible = true;
		ShroudChanges::state.FogChanged(*this,cell);
		return false;
	}
#endif
	signed char sframe = TacticalMap->Cell_Shadow(cell, false);
	if (sframe != cellptr->ShadowFrame) {
		changed = true;
		cellptr->ShadowFrame = sframe;
	}
	if (cellptr->ShadowFrame == -1) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (!cellptr->IsMapped && !cellptr->IsVisible) ShroudChanges::state.Changed(cell);
#endif
		cellptr->IsVisible = true;
	}

	signed char fframe = TacticalMap->Cell_Shadow(cell, true);
	if (fframe != cellptr->FogFrame) {
		changed = true;
		cellptr->FogFrame = fframe;
	}
	if (cellptr->FogFrame == -1) {
		cellptr->IsFogVisible = true;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		ShroudChanges::state.FogChanged(*this,cell);
#endif
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Scen->Special.IsFogOfWar && cellptr->IsMapped) {
		// Only the eight neighbours use this cell in their occlusion mask.
		// Refresh them even when the camera and black shroud are stationary.
		if (wasfogged || changed) {
			for (FacingType dir = FACING_FIRST; dir < FACING_COUNT; dir++) {
				const Cell next = Adjacent_Cell(cell, dir);
				if (!Map.Is_Valid(next)) continue;
				auto& other = (*this)[next];
				if (!other.IsFogMapped) continue;
				const auto frame = TacticalMap->Cell_Shadow(next, true);
				if (other.FogFrame == frame && (frame != -1 || !other.IsFogged)) continue;
				other.FogFrame = frame;
				other.IsFogVisible = frame == -1;
				ShroudChanges::state.FogChanged(*this,next);
				if (frame == -1 && other.IsFogged) other.Unfog_Cell();
				TacticalMap->Flag_Cell(other);
			}
		}
		if (!wasfogged && cellptr->FogFrame == -1 && cellptr->IsFogged) {
			cellptr->Unfog_Cell();
			changed = true;
		}
	}
#endif
	if (changed) {
		TacticalMap->Flag_Cell(*cellptr);
		Map.Reveal_Nearby_Technos(cellptr, house, newlymapped);
	}

	if (cellptr->IsFogMapped && wasfogged && Scen->Special.IsFogOfWar) {
		cellptr->Unfog_Cell();
	}

	return(changed);
}

// FUNCTION: GAMEMD 0x004A9DD0
bool DisplayClass::Fog_Map_Cell(Cell const & cell, HouseClass * house)
{
	CellClass * cellptr = &(*this)[cell];

	bool wasfogged = cellptr->IsFogMapped == false;
	bool changed = !cellptr->IsFogMapped;
	bool newlymapped = changed;

	cellptr->IsToFog = false;

	cellptr->IsFogMapped = true;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	ShroudChanges::state.FogChanged(*this,cell);
	if (wasfogged && Scen->Special.IsFogOfWar) ShroudChanges::state.Changed(cell);
#endif

	signed char fframe = TacticalMap->Cell_Shadow(cell, true);
	if (fframe != cellptr->FogFrame) {
		changed = true;
		cellptr->FogFrame = fframe;
	}
	if (cellptr->FogFrame == -1) {
		cellptr->IsFogVisible = true;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		ShroudChanges::state.FogChanged(*this,cell);
#endif
	}

	if (changed) {
		TacticalMap->Flag_Cell(*cellptr);
	}

	for (int dir = FACING_FIRST; dir < FACING_COUNT; dir++) {
		int fog;

		Cell c = Adjacent_Cell(cell, (FacingType)dir);
		CellClass * cptr = &(*this)[c];

		if (c != cell && !cptr->IsFogVisible) {
			fog = TacticalMap->Cell_Shadow(c, true);

			if (fog == -1) {
				if (!cptr->IsFogMapped) {
					Fog_Map_Cell(c, house);
				} else {
					cptr->IsFogVisible = true;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					ShroudChanges::state.FogChanged(*this,c);
#endif
					TacticalMap->Flag_Cell(*cptr);
					for (int dir2 = FACING_FIRST; dir2 < FACING_COUNT; dir2++) {
						Cell cc = Adjacent_Cell(c, (FacingType)dir2);
						CellClass * fcptr = &(*this)[cc];
						signed char fframe = TacticalMap->Cell_Shadow(cc, true);
						if (fframe != fcptr->FogFrame) {
							fcptr->FogFrame = fframe;
							TacticalMap->Flag_Cell(*fcptr);
						}
					}
				}
			} else {
				if (fog != -2 && !cptr->IsFogMapped) {
					Fog_Map_Cell(c, house);
				} else {
					if (fog >= 0 && fog != cptr->FogFrame) {
						cptr->FogFrame = fog;
						TacticalMap->Flag_Cell(*cptr);
					}
				}
			}
		}
	}

	if (changed) {
		Map.Reveal_Nearby_Technos(cellptr, house, newlymapped);
	}

	if (cellptr->IsFogMapped && wasfogged && Scen->Special.IsFogOfWar) {
		cellptr->Unfog_Cell();
	}

	return(changed);
}

// FUNCTION: GAMEMD 0x004AA050
bool DisplayClass::Shadow_Map_Cell(Cell const & cell, HouseClass * house)
{
	const auto tile = [this](Cell const & pos) -> CellClass * {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		return &ShroudChanges::ShadowTile<MAP_CELL_H, MAP_CELL_TOTAL>(*this, pos);
#else
		return &(*this)[pos];
#endif
	};
	CellClass * cellptr = tile(cell);

	bool changed = !cellptr->IsMapped;
	bool newlymapped = changed;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!cellptr->IsMapped) ShroudChanges::state.Changed(cell);
#endif
	cellptr->IsMapped = true;

	signed char sframe = TacticalMap->Cell_Shadow(cell, false);
	if (sframe != cellptr->ShadowFrame) {
		changed = true;
		cellptr->ShadowFrame = sframe;
	}
	if (cellptr->ShadowFrame == -1) {
		cellptr->IsVisible = true;
	}

	if (changed) {
		TacticalMap->Flag_Cell(*cellptr);
	}

	for (int dir = FACING_FIRST; dir < FACING_COUNT; dir++) {
		int shadow;

		Cell c = AdjacentCell[dir & 7] + cell;
		CellClass * cptr = tile(c);

		if (c != cell && !cptr->IsVisible) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			// The tile lookup above already established that this neighbor is
			// invisible. An unmapped one returns -2 and has no shadow update.
			if (!cptr->IsMapped && this == &Map) continue;
#endif
			shadow = TacticalMap->Cell_Shadow(c, false);

			if (shadow == -1) {
				if (!cptr->IsMapped) {
					Shadow_Map_Cell(c, house);
				} else {
					cptr->IsVisible = true;
					TacticalMap->Flag_Cell(*cptr);
					for (int dir2 = FACING_FIRST; dir2 < FACING_COUNT; dir2++) {
						Cell cc = Adjacent_Cell(c, (FacingType)dir2);
						CellClass * scptr = tile(cc);
						signed char sframe = TacticalMap->Cell_Shadow(cc, false);
						if (sframe != scptr->ShadowFrame) {
							scptr->ShadowFrame = sframe;
							TacticalMap->Flag_Cell(*scptr);
						}
					}
				}
			} else {
				if (shadow != -2 && !cptr->IsMapped) {
					Shadow_Map_Cell(c, house);
				} else {
					if (shadow >= 0 && shadow != cptr->ShadowFrame) {
						cptr->ShadowFrame = shadow;
						TacticalMap->Flag_Cell(*cptr);
					}
				}
			}
		}
	}

	if (changed) {
		Map.Reveal_Nearby_Technos(cellptr, house, newlymapped);
	}

	return(changed);
}

// FUNCTION: GAMEMD 0x004AA290
ObjectClass * DisplayClass::Cell_Object(Cell const & cell, Point2D const & point) const
{
	return(*this)[cell].Cell_Object(point);
}

// FUNCTION: GAMEMD 0x004AA2B0
ObjectClass * DisplayClass::Next_Object(ObjectClass * object) const
{
	ObjectClass * firstobj = NULL;
	bool foundmatch = false;

	if (object == NULL) {
		foundmatch = true;
	}

	static LayerType _layers[] = {
		LAYER_GROUND,
		LAYER_AIR,
		LAYER_TOP
	};

	for (int lindex = 0; lindex < ARRAY_SIZE(_layers); lindex++) {
		for (int uindex = 0; uindex < Layer[_layers[lindex]].Count(); uindex++) {
			ObjectClass * obj = Layer[_layers[lindex]][uindex];

			if (obj != NULL) {
				TechnoClass * techno = (obj->AbstractFlags & 1) ? (TechnoClass *)obj : NULL;
				if (obj->Is_Players_Army() && techno != NULL && techno->CanBeSelectedNow()) {
					if (firstobj == NULL) firstobj = obj;
					if (foundmatch) return(obj);
					if (object == obj) foundmatch = true;
				}
			}
		}
	}
	return(firstobj);
}

// FUNCTION: GAMEMD 0x004AA380
ObjectClass * DisplayClass::Prev_Object(ObjectClass * object) const
{
	ObjectClass * firstobj = NULL;
	bool foundmatch = false;

	if (object == NULL) {
		foundmatch = true;
	}

	static LayerType _layers[] = {
		LAYER_TOP,
		LAYER_AIR,
		LAYER_GROUND
	};

	for (int lindex = 0; lindex < ARRAY_SIZE(_layers); lindex++) {
		for (int uindex = Layer[_layers[lindex]].Count() - 1; uindex >= 0; uindex--) {
			ObjectClass * obj = Layer[_layers[lindex]][uindex];

			if (obj != NULL) {
				TechnoClass * techno = (obj->AbstractFlags & 1) ? (TechnoClass *)obj : NULL;
				if (obj->Is_Players_Army() && techno != NULL && techno->CanBeSelectedNow()) {
					if (firstobj == NULL) firstobj = obj;
					if (foundmatch) return(obj);
					if (object == obj) foundmatch = true;
				}
			}
		}
	}
	return(firstobj);
}

// FUNCTION: GAMEMD 0x004AA440
Cell DisplayClass::Calculated_Cell(SourceType dir, Cell const & waypoint, Cell const & cell, SpeedType loco, bool zonecheck, MZoneType mzone) const
{
	bool vert = false;
	bool horz = false;
	int x;
	int y;
	int start;
	Cell fallback;
	int zone = -1;

	Cell trycell(0, 0);
	if (waypoint != CELL_NONE) {
		trycell = waypoint;
	}
	if (trycell == CELL_NONE) {
		trycell = cell;
	}

	if (dir == SOURCE_NONE) {
		dir = SOURCE_NORTH;
	}
	if (zonecheck && trycell != CELL_NONE) {
		zone = Map.Get_Cell_Zone(&trycell, mzone, true);
	}

	Point2D trypoint = Cell_To_LocalRect_Point(Point2D(trycell.X, trycell.Y));

	if (trycell != CELL_NONE) {
		int left = trypoint.X - LocalRect.X;
		x = (left < LocalRect.X + (LocalRect.Width - trypoint.X)
			? left : LocalRect.X + (LocalRect.Width - trypoint.X)) * 2;
		y = trypoint.Y - 2 * LocalRect.Y;
		y = min(y, -trypoint.Y + 2 * (LocalRect.Y + LocalRect.Height));

		if (x < y) {
			vert = true;
			horz = false;
			if ((trypoint.X - LocalRect.X) < LocalRect.Width / 2) {
				x = -1;
				dir = SOURCE_WEST;
			} else {
				x = LocalRect.Width;
				dir = SOURCE_EAST;
			}
			y = 0;
			start = trypoint.Y - LocalRect.Y;
		} else {
			vert = false;
			horz = true;
			if ((trypoint.Y - 2 * LocalRect.Y) < (2 * LocalRect.Height) / 2) {
				y = -1;
				dir = SOURCE_NORTH;
			} else {
				y = 2 * LocalRect.Height;
				dir = SOURCE_SOUTH;
			}
			x = 0;
			start = trypoint.X - LocalRect.X;
		}
	} else {
		y = x = 0;
		switch (dir) {
			default:
			case SOURCE_NORTH:
				horz = true;
				start = Random_Pick(1, LocalRect.Width) - 1;
				break;

			case SOURCE_SOUTH:
				horz = true;
				y = 2 * LocalRect.Height + 2;
				start = Random_Pick(1, LocalRect.Width) - 1;
				break;

			case SOURCE_EAST:
				vert = true;
				x = LocalRect.Width;
				start = Random_Pick(1, 2 * LocalRect.Height) - 1;
				break;

			case SOURCE_WEST:
				vert = true;
				start = Random_Pick(0, 2 * LocalRect.Height) - 1;
				break;
		}
	}

	Point2D defaultPoint = LocalRect_To_Cell_Point(Point2D(1, LocalRect.Width / 2));
	fallback = Cell(defaultPoint.X, defaultPoint.Y);

	if (vert) {
		int modifier = (dir != SOURCE_EAST) ? 1 : -1;

		for (int index = 0; index < LocalRect.Height * 2; index++) {
			int yy = (start + index) % (LocalRect.Height * 2);

			Point2D outcellPoint = LocalRect_To_Cell_Point(Point2D(x, yy));
			Cell outcell(outcellPoint.X, outcellPoint.Y);
			Point2D incellPoint = LocalRect_To_Cell_Point(Point2D(x + modifier, yy));

			if (!In_Local_Radar(outcell, true)
				&& Good_Reinforcement_Cell(outcell, Cell(incellPoint.X, incellPoint.Y), loco, zone, mzone)) {
				return outcell;
			}
		}
	} else if (horz) {
		int modifier = (dir == SOURCE_NORTH) ? 1 : -1;

		if (dir == SOURCE_SOUTH) {
			DynamicVectorClass<Cell> cells;

			for (x = 0; x < LocalRect.Width; x++) {
				for (y = 0; y < 15; y++) {
					Point2D newcellPoint = LocalRect_To_Cell_Point(Point2D(x, y + 2 * LocalRect.Height));
					Cell newcell(newcellPoint.X, newcellPoint.Y);
					if (!In_Local_Radar(newcell, true)
						&& Good_Reinforcement_Cell(newcell, trycell, loco, zone, mzone)) {
						cells.Add(newcell);
						break;
					}
				}
			}
			int count = cells.Count();

			if (trycell == CELL_NONE) {
				if (count > 0) {
					fallback = cells[Random_Pick(0, count - 1)];
				} else {
					fallback = CELL_NONE;
				}
			} else {
				int dist = -1;
				Cell best = CELL_NONE;
				for (int i = 0; i < count; i++) {
					int d = trycell.Distance_To(cells[i]);
					if (dist == -1 || d < dist) {
						best = cells[i];
						dist = d;
					}
				}
				fallback = best;
			}

		} else {
			for (int index = 0; index < LocalRect.Width; index++) {
				int xx = (start + index) % LocalRect.Width;

				Point2D outcellPoint = LocalRect_To_Cell_Point(Point2D(xx, y));
				Cell outcell(outcellPoint.X, outcellPoint.Y);
				Point2D incellPoint = LocalRect_To_Cell_Point(Point2D(xx, y + modifier));

				if (!In_Local_Radar(outcell, true)
					&& Good_Reinforcement_Cell(outcell, Cell(incellPoint.X, incellPoint.Y), loco, zone, mzone)) {
					return outcell;
				}
			}
		}
	}

	return fallback;
}

// FUNCTION: GAMEMD 0x004AAB30
bool DisplayClass::Good_Reinforcement_Cell(Cell const & outcell, Cell const & incell, SpeedType loco, int zone, MZoneType mzone) const
{
	if (loco == SPEED_WINGED) {
		return(true);
	}

	if (!(*this)[outcell].Is_Clear_To_Move(loco, true, true)) {
		return(false);
	}

	if (!(*this)[incell].Is_Clear_To_Move(loco, true, true, zone, mzone)) {
		return(false);
	}

	if ((*this)[outcell].Cell_Techno() != NULL) {
		return(false);
	}
	if ((*this)[incell].Cell_Techno() != NULL) return(false);

	return(true);
}

// FUNCTION: GAMEMD 0x004AAC10
int DisplayClass::TacticalClass::Action(unsigned flags, KeyNumType & key, int modifier)
{
#if defined(YR_X64_DX11)
	const auto screen = flags & (LEFTPRESS|LEFTRELEASE|RIGHTPRESS|RIGHTRELEASE)
		? Point2D(Keyboard->MouseQX, Keyboard->MouseQY) : Get_Mouse_Point();
	Cell cell;
	if (!YR::Display::Resolve_Battle_Cell(screen, cell)) return false;
#else
	int x, y;
	bool fog, shadow;
	ObjectClass * object = NULL;
	Point2D pixel(0, 0);

	if (flags & (LEFTPRESS|LEFTRELEASE|RIGHTPRESS|RIGHTRELEASE)) {
		x = Keyboard->MouseQX;
		y = Keyboard->MouseQY;
		pixel = Point2D(x, y);
	} else {
		x = Get_Mouse_X();
		y = Get_Mouse_Y();
		pixel = Get_Mouse_Point();
	}

	Coord coord;
	Cell cell;
	TacticalMap->Pixel_To_Coord(pixel);

	pixel -= TacticalRect.Top_Left();

	Map.Resolve_Point(pixel, cell, coord, object, fog, shadow);
#endif

	if (cell != Map.ZoneCell) {
		Map.Set_Cursor_Pos(cell);
	}

	return(GadgetClass::Action(0, key, 0));
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
bool DisplayClass::Modern_Right_Click_Orders(void) const
{
	const int mode = GameExtensions::MouseMode();
	if (mode == YR_MOUSE_CLASSIC || Debug_Map) return false;
	if (mode == YR_MOUSE_RIGHT) {
		return !Planning_Active() && !IsRepairMode && !IsSellMode && !IsPowerMode && !IsWaypointMode
			&& !PlaceBeaconMode && IsTargettingMode == SUPER_NONE && !PendingObjectPtr;
	}
	if (!Options.RightClickCommand) return false;
	if (PendingObject != NULL || PendingObjectPtr != NULL) return false;
	if (IsRepairMode || IsSellMode || IsPowerMode || IsWaypointMode || PlaceBeaconMode ||
		IsTargettingMode != SUPER_NONE) return false;
	if (FUN_00731BF0()) return false;
	return true;
}

bool DisplayClass::Modern_Controls_Active(void) const
{
	return !Planning_Active() && Modern_Right_Click_Orders();
}
#endif

// FUNCTION: GAMEMD 0x004AAD20
void DisplayClass::Mouse_Right_Press(Point2D const & point)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	ModernLeftClickValid = false;
	ModernLeftClickObject = nullptr;
#endif
}

// FUNCTION: GAMEMD 0x004AAD30
void DisplayClass::Mouse_Right_Release(Point2D const & point)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    if (GameExtensions::Units::planningHub && GameExtensions::Units::UndoHub(false)) return;
#endif
	if (PendingObjectPtr && PendingObjectPtr->Is_Techno()) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		GameExtensions::Placing::ResetDrag(false);
#endif
		PendingObjectPtr = NULL;
		PendingObject = NULL;
		PendingHouse = HOUSE_NONE;
		Set_Cursor_Shape(NULL);
		Set_Default_Mouse(MOUSE_NORMAL, Map.IsSmall);
		return;
	}
	if (IsRepairMode) {
		Repair_Mode_Control(0);
		Set_Default_Mouse(MOUSE_NORMAL, Map.IsSmall);
		return;
	}
	if (IsSellMode) {
		Sell_Mode_Control(0);
		Set_Default_Mouse(MOUSE_NORMAL, Map.IsSmall);
		return;
	}
	if (IsPowerMode) {
		Power_Mode_Control(0);
		Set_Default_Mouse(MOUSE_NORMAL, Map.IsSmall);
		return;
	}
	if (IsTargettingMode != SUPER_NONE) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		GameExtensions::Heading::Cancel();
#endif
		IsTargettingMode = SUPER_NONE;
		Set_Default_Mouse(MOUSE_NORMAL, Map.IsSmall);
		return;
	}
	if (IsWaypointMode) {
		Waypoint_Mode_Control(0);
		Set_Default_Mouse(MOUSE_NORMAL, Map.IsSmall);
		return;
	}
	if (PlaceBeaconMode) {
		Place_Beacon_Mode_Control(0);
		Set_Default_Mouse(MOUSE_NORMAL, Map.IsSmall);
		return;
	}
	Unselect_All();
	Set_Default_Mouse(MOUSE_NORMAL, Map.IsSmall);
}

int __fastcall Attack_Move_Action(int action, Cell const & cell, ObjectClass * object);
int FUN_00731CB0(void);
int FUN_00731CC0(void);

// FUNCTION: GAMEMD 0x004AAE90
void DisplayClass::Mouse_Left_Up(Cell const & cell, bool shadow, ObjectClass * object, ActionType action, bool wsmall)
{
	enum {
		MOUSE_IVAN_BOMB = 38,
		MOUSE_PARA_DROP = 47,
		MOUSE_LIGHTNING_STORM = 50,
		MOUSE_DEMOLITIONS = 52,
		MOUSE_NUCLEAR_BOMB = 53,
		MOUSE_IRON_CURTAIN = 57,
		MOUSE_CHRONOSPHERE = 58,
		MOUSE_DISARM = 59,
		MOUSE_DISALLOWED = 60,
		MOUSE_BEACON = 78,
		MOUSE_FORCE_SHIELD = 79,
		MOUSE_NO_FORCE_SHIELD = 80,
		MOUSE_GENETIC_CONVERTER = 81,
		MOUSE_AIR_STRIKE = 82,
		MOUSE_PSYCHIC_DOMINATOR = 83,
		MOUSE_PSYCHIC_REVEAL = 84,
		MOUSE_SPY_PLANE = 85,
	};

	IsTentative = false;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	MouseClass::MiniBlocked = false;
#endif

	AbstractClass * target = NULL;
	if (object != NULL) {
		target = object;
	} else {
		if (cell != CELL_NONE) {
			target = &Map[cell];
		}
	}

	if (object != NULL) {
		TechnoClass * techno = Dynamic_Cast<TechnoClass *>(object);
		if (techno && (techno->Fetch_RTTI() != RTTI_BUILDING ||
			!((BuildingClass *)techno)->Class->IsInvisibleInGame) && !Debug_Map) {
			techno->IsMouseHovering = true;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			GameExtensions::Modules::LocalHover(techno);
#endif
		}
	}

	if (IsWaypointMode && DraggedWaypoint != NULL) {
		if (PlayerPtr->Waypoint_At(cell) == NULL && Map.In_Local_Radar(cell)) {
			DraggedWaypoint->Location = cell.As_Coord();
			DraggedWaypoint->Location.Z = Map.Get_Height_GL(DraggedWaypoint->Location) + (Map[cell].IsUnderBridge ? BRIDGE_LEPTON_HEIGHT : 0);
		}
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (action == ACTION_TOGGLE_POWER || action == ACTION_NO_TOGGLE_POWER) {
		const bool allowed = !shadow && action == ACTION_TOGGLE_POWER;
		const int id = allowed ? AresNamedCursor::TogglePower : AresNamedCursor::NoTogglePower;
		// The TS MouseType enum numbers differ from the YR Power and Disallowed slots.
		if (!MouseClass::Use_Custom(AresNamedCursor::At(id), wsmall)) {
			const int stock = allowed ? 55 : int(MOUSE_DISALLOWED);
			if (!MouseClass::Use_Custom(MouseClass::Stock_Cursor(stock), wsmall))
				Set_Default_Mouse(MOUSE_NORMAL, wsmall);
		}
		return;
	}
	if (unsigned(IsTargettingMode) < unsigned(SuperWeaponTypes.Count())) {
		if (GameExtensions::Heading::AwaitingDirection()) {
			Set_Default_Mouse(MOUSE_NORMAL, wsmall);
			return;
		}
		auto const &type = *SuperWeaponTypes[IsTargettingMode];
		bool blocked = action == ACTION_NO_FORCE_SHIELD;
		if (MouseClass::Use_Custom(blocked ? type.SW.NoCursor : type.SW.Cursor, wsmall)) return;
		// The new powers share a targeting action. Their stock cursors still differ.
		if (blocked) {
			MouseType cursor = MouseType(MOUSE_DISALLOWED);
			if (type.Type == SUPER_FORCE_SHIELD) cursor = MouseType(MOUSE_NO_FORCE_SHIELD);
			if (type.Type == SUPER_EMPULSE) cursor = MOUSE_CAN_ATTACK;
			Set_Default_Mouse(cursor, wsmall);
			return;
		}
		switch (type.Type) {
			case SUPER_DROP_POD:
				Set_Default_Mouse(MouseType(MOUSE_PARA_DROP), wsmall);
				return;
			case SUPER_UNIT_DELIVERY:
			case SUPER_GENERIC_WARHEAD:
			case SUPER_SONAR_PULSE:
			case SUPER_EMPULSE:
				Set_Default_Mouse(MOUSE_STAY_ATTACK, wsmall);
				return;
			default: break;
		}
	}
#endif
	ActionType waypoint_action = Action_To_Waypoint_Action(action, cell);

	if (WaypointColor == RGBClass(0, 0, 0)) {
		unsigned short color = ((unsigned short *)MouseDrawer->Get_Translate_Table())[1];
		WaypointColor = RGBClass((color >> DSurface::RedRight) << DSurface::RedLeft,
								(color >> DSurface::GreenRight) << DSurface::GreenLeft,
								(color >> DSurface::BlueRight) << DSurface::BlueLeft
								);
	}

	switch (waypoint_action) {
		default: {
			unsigned short * table = (unsigned short *)MouseDrawer->Get_Translate_Table();
			table[1] = DSurface::Build_Hicolor_Pixel(WaypointColor.Get_Red(), WaypointColor.Get_Green(), WaypointColor.Get_Blue());
			Update_Waypoint_Color(-1);
			if (!IsWaypointMode) {
				PlayerPtr->SelectedPath = PATH_NONE;
			}
			break;
		}
		case ACTION_PLACE_WAYPOINT:
		case ACTION_NO_PLACE_WAYPOINT:
		case ACTION_LOOP_WAYPOINT_PATH:
			Update_Waypoint_Color(PlayerPtr->SelectedPath);
			break;

		case ACTION_ENTER_WAYPOINT_MODE:
		case ACTION_FOLLOW_WAYPOINT:
		case ACTION_SELECT_WAYPOINT:
		case ACTION_ATTACK_WAYPOINT:
		case ACTION_ENTER_WAYPOINT:
		case ACTION_PATROL_WAYPOINT: {
			PathType path = PATH_NONE;
			char waypt_id;
			WaypointClass * waypt = PlayerPtr->Waypoint_At(cell);
			PlayerPtr->Fetch_Waypoint_Data(waypt, path, waypt_id);
			if (!IsWaypointMode) {
				PlayerPtr->SelectedPath = path;
			}
			Update_Waypoint_Color(path);
			break;
		}


	}

	waypoint_action = (ActionType)Attack_Move_Action(waypoint_action, cell, object);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Mixed selection resolves only the cursor. Each recipient checks its own deployment eligibility.
	auto *selected = YR::Common::PrimarySelection();
	auto *actor = selected ? selected->Techno_Type_Class() : nullptr;
	if (actor && waypoint_action==ACTION_MOVE && Keyboard && Keyboard->Down(KN_D) && Planning_Active() &&
		GameExtensions::Units::WaypointDuration() && GameExtensions::Units::DeploymentSelection(false)) {
		Set_Default_Mouse(MOUSE_DEPLOY,wsmall);
		return;
	}
	auto *hover = !shadow && object ? object->Techno_Type_Class() : nullptr;
	auto named = [wsmall](int id) { return MouseClass::Use_Custom(AresNamedCursor::At(id), wsmall); };
	auto custom = [wsmall](AresCursorRef ref) { return ref.Id && MouseClass::Use_Custom(ref, wsmall); };
	if (actor && (waypoint_action == ACTION_MOVE || waypoint_action == ACTION_NOMOVE ||
		waypoint_action == ACTION_NO_IVAN_BOMB || (shadow && waypoint_action == ACTION_ATTACK))) {
		const bool move = waypoint_action == ACTION_MOVE || (shadow &&
			(waypoint_action == ACTION_ATTACK || (waypoint_action == ACTION_NOMOVE && actor->IsMoveToShroud)));
		if (custom(move ? actor->Cursors.Move : actor->Cursors.NoMove)) return;
	}
	if (actor && waypoint_action == ACTION_NO_DEPLOY && custom(actor->Cursors.NoDeploy)) return;
	if (!shadow) {
		switch (waypoint_action) {
		case ACTION_SELF:
		case ACTION_AREA_ATTACK:
			if (hover && hover->Fetch_RTTI() == RTTI_BUILDINGTYPE && static_cast<BuildingTypeClass const *>(hover)->Bunker) {
				if (custom(hover->Cursors.Deploy)) return;
			} else if (actor && custom(actor->Cursors.Deploy)) return;
			break;
		case ACTION_REPAIR:
			if (IsRepairMode) break;
			[[fallthrough]];
		case ACTION_ENTER:
		case ACTION_EATEN:
			if (hover && custom(hover->Cursors.Enter)) return;
			break;
		case ACTION_NO_ENTER:
			if (hover && custom(hover->Cursors.NoEnter)) return;
			break;
		case ACTION_CAPTURE:
			if (actor && actor->Fetch_RTTI() == RTTI_INFANTRYTYPE && hover && hover->Fetch_RTTI() == RTTI_BUILDINGTYPE) {
				auto const *inf = static_cast<InfantryTypeClass const *>(actor);
				if (inf->Saboteur && inf->IsCapture && !(inf->IsAgent && static_cast<BuildingTypeClass const *>(hover)->Spyable) &&
					named(AresNamedCursor::Sabotage)) return;
			}
			if (actor && actor->Fetch_RTTI() == RTTI_INFANTRYTYPE &&
				static_cast<InfantryTypeClass const *>(actor)->IsAgent &&
				hover && hover->Fetch_RTTI() == RTTI_BUILDINGTYPE && custom(hover->Cursors.Spy)) return;
			break;
		case ACTION_TOTE:
			if (named(AresNamedCursor::Tote)) return;
			break;
		case ACTION_HEAL:
			if (named(hover && (hover->Organic || hover->Fetch_RTTI() == RTTI_INFANTRYTYPE)
				? AresNamedCursor::InfantryHeal : AresNamedCursor::UnitRepair)) return;
			break;
		case ACTION_GREPAIR:
			if (hover && hover->Fetch_RTTI() == RTTI_BUILDINGTYPE) {
				if (static_cast<BuildingTypeClass const *>(hover)->Fort.Intact.Enabled() &&
					named(AresNamedCursor::RepairTrench)) return;
			} else if (hover && named(AresNamedCursor::UnitRepair)) return;
			break;
		case ACTION_DETONATE:
		case ACTION_DETONATE_ALL:
			Set_Default_Mouse(MouseType(51), wsmall);
			return;
		default: break;
		}
	}
#endif
	if (shadow) {
		switch (waypoint_action) {
		case ACTION_NO_ENTER:
		case ACTION_NO_ENTER_TUNNEL:
			Set_Default_Mouse(MOUSE_NO_ENTER, wsmall);
			break;
		case ACTION_TOTE:
			Set_Default_Mouse((MouseType)MOUSE_DISALLOWED, wsmall);
			break;
		case ACTION_DAMAGE:
			Set_Default_Mouse(MOUSE_NORMAL, wsmall);
			break;
		case ACTION_GREPAIR:
			Set_Default_Mouse(MOUSE_NORMAL, wsmall);
			break;
		case ACTION_NO_DEPLOY:
			Set_Default_Mouse(MOUSE_NO_DEPLOY, wsmall);
			break;
		case ACTION_GUARD_AREA:
			Set_Default_Mouse((MouseType)FUN_00731CC0(), wsmall);
			break;
		case ACTION_NONE:
			Set_Default_Mouse(MOUSE_NORMAL, wsmall);
			break;
		case ACTION_NO_SELL:
		case ACTION_SELL:
		case ACTION_SELL_UNIT:
			Set_Default_Mouse(MOUSE_NO_SELL_BACK, wsmall);
			break;
		case ACTION_NUKE_BOMB:
			Set_Default_Mouse((MouseType)MOUSE_NUCLEAR_BOMB, wsmall);
			break;
		case ACTION_TOGGLE_POWER:
		case ACTION_NO_TOGGLE_POWER:
			Set_Default_Mouse((MouseType)MOUSE_DISALLOWED, wsmall);
			break;
		case ACTION_HEAL:
			Set_Default_Mouse((MouseType)MOUSE_DISALLOWED, wsmall);
			break;
		case ACTION_PLACE_WAYPOINT:
			Set_Default_Mouse((MouseType)MOUSE_DISALLOWED, wsmall);
			break;
		case ACTION_NO_PLACE_WAYPOINT:
			Set_Default_Mouse((MouseType)MOUSE_DISALLOWED, wsmall);
			break;
		case ACTION_ENTER_WAYPOINT_MODE:
			Set_Default_Mouse((MouseType)MOUSE_DISALLOWED, wsmall);
			break;
		case ACTION_SELECT_WAYPOINT:
			Set_Default_Mouse((MouseType)MOUSE_DISALLOWED, wsmall);
			break;
		case ACTION_LOOP_WAYPOINT_PATH:
			Set_Default_Mouse((MouseType)MOUSE_DISALLOWED, wsmall);
			break;
		case ACTION_ATTACK_WAYPOINT:
			Set_Default_Mouse((MouseType)MOUSE_DISALLOWED, wsmall);
			break;
		case ACTION_PATROL_WAYPOINT:
			Set_Default_Mouse((MouseType)MOUSE_DISALLOWED, wsmall);
			break;
		case ACTION_FOLLOW_WAYPOINT:
			Set_Default_Mouse((MouseType)MOUSE_DISALLOWED, wsmall);
			break;
		case ACTION_DISARM_BOMB:
			Set_Default_Mouse((MouseType)MOUSE_DISARM, wsmall);
			break;
		case ACTION_SELECT_BEACON:
			Set_Default_Mouse(MOUSE_CAN_SELECT, wsmall);
			break;
		case ACTION_NO_GREPAIR:
		case ACTION_NO_REPAIR:
		case ACTION_REPAIR:
			Set_Default_Mouse(MOUSE_NO_REPAIR, wsmall);
			break;
		case ACTION_IRON_CURTAIN:
			Set_Default_Mouse((MouseType)MOUSE_IRON_CURTAIN, wsmall);
			break;
		case ACTION_FORCE_SHIELD:
			Set_Default_Mouse((MouseType)MOUSE_FORCE_SHIELD, wsmall);
			break;
		case ACTION_NO_FORCE_SHIELD:
			Set_Default_Mouse((MouseType)MOUSE_NO_FORCE_SHIELD, wsmall);
			break;
		case ACTION_LIGHTNING_STORM:
			Set_Default_Mouse((MouseType)MOUSE_LIGHTNING_STORM, wsmall);
			break;
		case ACTION_CHRONOSPHERE:
		case ACTION_CHRONO_WARP:
			Set_Default_Mouse((MouseType)MOUSE_CHRONOSPHERE, wsmall);
			break;
		case ACTION_PARA_DROP:
		case ACTION_AMER_PARA_DROP:
			Set_Default_Mouse((MouseType)MOUSE_PARA_DROP, wsmall);
			break;
		case ACTION_PSYCHIC_DOMINATOR:
			Set_Default_Mouse((MouseType)MOUSE_PSYCHIC_DOMINATOR, wsmall);
			break;
		case ACTION_SPY_PLANE:
			Set_Default_Mouse((MouseType)MOUSE_SPY_PLANE, wsmall);
			break;
		case ACTION_GENETIC_CONVERTER:
			Set_Default_Mouse((MouseType)MOUSE_GENETIC_CONVERTER, wsmall);
			break;
		case ACTION_PSYCHIC_REVEAL:
			Set_Default_Mouse((MouseType)MOUSE_PSYCHIC_REVEAL, wsmall);
			break;
		case ACTION_ENTER_WAYPOINT:
			Set_Default_Mouse((MouseType)MOUSE_DISALLOWED, wsmall);
			// Fall through to the beacon cursor.
		case ACTION_PLACE_BEACON:
			Set_Default_Mouse((MouseType)MOUSE_BEACON, wsmall);
			break;
		case ACTION_NOMOVE:
			if (CurrentObject.Count() && CurrentObject[0]->Is_Techno() &&
				((TechnoClass *)CurrentObject[0])->TClass->IsMoveToShroud) {
				Set_Default_Mouse(MOUSE_CAN_MOVE, wsmall);
				break;
			}
			Set_Default_Mouse(MOUSE_NO_MOVE, wsmall);
			break;
		case ACTION_MOVE:
		case ACTION_ATTACK:
			Set_Default_Mouse(MOUSE_CAN_MOVE, wsmall);
			break;
		default:
			Set_Default_Mouse(MOUSE_NORMAL, wsmall);
			break;
		case ACTION_ATTACK_MOVE_NAV:
		case ACTION_ATTACK_MOVE_TAR:
			Set_Default_Mouse((MouseType)FUN_00731CB0(), wsmall);
			break;
		}
	} else {
		switch (waypoint_action) {
		case ACTION_TOTE:
			Set_Default_Mouse((MouseType)MOUSE_DISALLOWED, wsmall);
			break;
		case ACTION_NO_ENTER:
			Set_Default_Mouse(MOUSE_NO_ENTER, wsmall);
			break;
		case ACTION_MOVE:
			Set_Default_Mouse(MOUSE_CAN_MOVE, wsmall);
			break;
		case ACTION_NO_TOGGLE_POWER:
		case ACTION_TOGGLE_POWER:
			Set_Default_Mouse((MouseType)MOUSE_DISALLOWED, wsmall);
			break;
		case ACTION_HEAL:
			Set_Default_Mouse((MouseType)MOUSE_DISALLOWED, wsmall);
			break;
		case ACTION_PLACE_WAYPOINT:
			Set_Default_Mouse((MouseType)MOUSE_DISALLOWED, wsmall);
			break;
		case ACTION_NO_PLACE_WAYPOINT:
			Set_Default_Mouse((MouseType)MOUSE_DISALLOWED, wsmall);
			break;
		case ACTION_ENTER_WAYPOINT_MODE:
			Set_Default_Mouse((MouseType)MOUSE_DISALLOWED, wsmall);
			break;
		case ACTION_SELECT_WAYPOINT:
			Set_Default_Mouse((MouseType)MOUSE_DISALLOWED, wsmall);
			break;
		case ACTION_LOOP_WAYPOINT_PATH:
			Set_Default_Mouse((MouseType)MOUSE_DISALLOWED, wsmall);
			break;
		case ACTION_ATTACK_WAYPOINT:
			Set_Default_Mouse((MouseType)MOUSE_DISALLOWED, wsmall);
			break;
		case ACTION_PATROL_WAYPOINT:
			Set_Default_Mouse((MouseType)MOUSE_DISALLOWED, wsmall);
			break;
		case ACTION_FOLLOW_WAYPOINT:
			Set_Default_Mouse((MouseType)MOUSE_DISALLOWED, wsmall);
			break;
		case ACTION_ENTER_WAYPOINT:
			Set_Default_Mouse((MouseType)MOUSE_DISALLOWED, wsmall);
			break;
		case ACTION_NO_DEPLOY:
			Set_Default_Mouse(MOUSE_NO_DEPLOY, wsmall);
			break;
		case ACTION_DISARM_BOMB:
			Set_Default_Mouse((MouseType)MOUSE_DISARM, wsmall);
			break;
		case ACTION_GREPAIR:
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			Set_Default_Mouse(MouseType(34), wsmall);
#else
			Set_Default_Mouse(MOUSE_GREPAIR, wsmall);
#endif
			break;
		case ACTION_TOGGLE_SELECT:
		case ACTION_SELECT:
		case ACTION_SELECT_BEACON:
			Set_Default_Mouse(MOUSE_CAN_SELECT, wsmall);
			break;
		case ACTION_NO_REPAIR:
		case ACTION_NO_GREPAIR:
			Set_Default_Mouse(MOUSE_NO_REPAIR, wsmall);
			break;
		case ACTION_GUARD_AREA:
			Set_Default_Mouse((MouseType)FUN_00731CC0(), wsmall);
			break;
		case ACTION_ATTACK:
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (target && CurrentObject.Count() == 1 && CurrentObject[0]->Is_Techno()) {
				auto *unit = static_cast<TechnoClass *>(CurrentObject[0]);
				const int which = unit->What_Weapon_Should_I_Use(target);
				const auto *slot = which >= 0 ? unit->Get_Class_Weapon_Data(which) : nullptr;
				const bool close = slot && unit->In_Range(target, which);
				if (slot && slot->Weapon && MouseClass::Use_Custom(close ? slot->Weapon->AttackCursor : slot->Weapon->DistantCursor, wsmall)) break;
				if (close) {
					Set_Default_Mouse(MOUSE_STAY_ATTACK, wsmall);
					break;
				}
			}
#else
			if (target != NULL && CurrentObject.Count() == 1 && CurrentObject[0]->Is_Techno() &&
				((TechnoClass *)CurrentObject[0])->IsCloseEnoughToAttack(target)) {
				Set_Default_Mouse(MOUSE_STAY_ATTACK, wsmall);
				break;
			}
#endif
			// Fall through to the out-of-range attack cursor.
		case ACTION_HARVEST:
			Set_Default_Mouse(MOUSE_CAN_ATTACK, wsmall);
			break;
		case ACTION_ENTER:
		case ACTION_CAPTURE:
		case ACTION_EATEN:
		case ACTION_ENTER_TUNNEL:
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (waypoint_action == ACTION_CAPTURE && object &&
				(object->Fetch_RTTI() == RTTI_UNIT || object->Fetch_RTTI() == RTTI_AIRCRAFT) &&
				MouseClass::Use_Custom(Rule->TakeVehicle, wsmall)) break;
#endif
			Set_Default_Mouse(MOUSE_ENTER, wsmall);
			break;
		case ACTION_NO_SELL:
			Set_Default_Mouse(MOUSE_NO_SELL_BACK, wsmall);
			break;
		case ACTION_SELF:
		case ACTION_AREA_ATTACK:
			Set_Default_Mouse(MOUSE_DEPLOY, wsmall);
			break;
		case ACTION_IVAN_BOMB:
			Set_Default_Mouse((MouseType)MOUSE_IVAN_BOMB, wsmall);
			break;
		case ACTION_NOMOVE:
		case ACTION_NO_IVAN_BOMB:
			Set_Default_Mouse(MOUSE_NO_MOVE, wsmall);
			break;
		case ACTION_SABOTAGE:
		case ACTION_DETONATE:
		case ACTION_DETONATE_ALL:
		case ACTION_DEMOLISH:
			Set_Default_Mouse((MouseType)MOUSE_DEMOLITIONS, wsmall);
			break;
		case ACTION_AIRSTRIKE:
			Set_Default_Mouse((MouseType)MOUSE_AIR_STRIKE, wsmall);
			break;
		case ACTION_REPAIR:
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			Set_Default_Mouse(MouseType(IsRepairMode ? 33 : MOUSE_ENTER), wsmall);
#else
			Set_Default_Mouse(MOUSE_REPAIR, wsmall);
#endif
			break;
		case ACTION_SELL_UNIT:
			Set_Default_Mouse(MOUSE_SELL_UNIT, wsmall);
			break;
		case ACTION_SELL:
			Set_Default_Mouse(MOUSE_SELL_BACK, wsmall);
			break;
		case ACTION_NUKE_BOMB:
			Set_Default_Mouse((MouseType)MOUSE_NUCLEAR_BOMB, wsmall);
			break;
		case ACTION_IRON_CURTAIN:
			Set_Default_Mouse((MouseType)MOUSE_IRON_CURTAIN, wsmall);
			break;
		case ACTION_FORCE_SHIELD:
			Set_Default_Mouse((MouseType)MOUSE_FORCE_SHIELD, wsmall);
			break;
		case ACTION_NO_FORCE_SHIELD:
			Set_Default_Mouse((MouseType)MOUSE_NO_FORCE_SHIELD, wsmall);
			break;
		case ACTION_LIGHTNING_STORM:
			Set_Default_Mouse((MouseType)MOUSE_LIGHTNING_STORM, wsmall);
			break;
		case ACTION_CHRONOSPHERE:
		case ACTION_CHRONO_WARP:
			Set_Default_Mouse((MouseType)MOUSE_CHRONOSPHERE, wsmall);
			break;
		case ACTION_PARA_DROP:
		case ACTION_AMER_PARA_DROP:
			Set_Default_Mouse((MouseType)MOUSE_PARA_DROP, wsmall);
			break;
		case ACTION_PSYCHIC_DOMINATOR:
			Set_Default_Mouse((MouseType)MOUSE_PSYCHIC_DOMINATOR, wsmall);
			break;
		case ACTION_SPY_PLANE:
			Set_Default_Mouse((MouseType)MOUSE_SPY_PLANE, wsmall);
			break;
		case ACTION_GENETIC_CONVERTER:
			Set_Default_Mouse((MouseType)MOUSE_GENETIC_CONVERTER, wsmall);
			break;
		case ACTION_PSYCHIC_REVEAL:
			Set_Default_Mouse((MouseType)MOUSE_PSYCHIC_REVEAL, wsmall);
			break;
		case ACTION_PLACE_BEACON:
			Set_Default_Mouse((MouseType)MOUSE_BEACON, wsmall);
			break;
		case ACTION_ATTACK_MOVE_NAV:
		case ACTION_ATTACK_MOVE_TAR:
			Set_Default_Mouse((MouseType)FUN_00731CB0(), wsmall);
			break;
		case ACTION_DAMAGE:
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (!MouseClass::Use_Custom(Rule->EngineerDamageCursor, wsmall))
				Set_Default_Mouse(MouseType(51), wsmall);
#endif
			break;
		default:
			Set_Default_Mouse(MOUSE_NORMAL, wsmall);
			break;
		}
	}
}

// FUNCTION: GAMEMD 0x004AB9B0
void DisplayClass::Mouse_Left_Release(Coord const & coord, Cell const & cell, ObjectClass * object, ActionType action, bool wsmall)
{
	if (object && ScenarioActive && GameActive && !Debug_Map && object->Visual_Character() == VISUAL_HIDDEN) {
		object = NULL;
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!PendingObjectPtr && GameExtensions::Units::planningHub) {
		Cell anchor=cell;
		bool complete=false;
		if (GameExtensions::Units::PlanHub(nullptr,nullptr,cell,anchor,false,complete)) return;
	}
	const bool modern_left_click = !wsmall && Options.RightClickCommand && GameExtensions::MouseMode() == YR_MOUSE_NATIVE;
	DWORD modern_click_time = 0;
	DWORD modern_previous_time = 0;
	ObjectClass * modern_previous_object = nullptr;
	bool modern_previous_valid = false;
	if (modern_left_click) {
		modern_click_time = static_cast<DWORD>(GetMessageTime());
		modern_previous_time = ModernLeftClickTime;
		modern_previous_object = ModernLeftClickObject;
		modern_previous_valid = ModernLeftClickValid;
	}
	ModernLeftClickValid = false;
	ModernLeftClickObject = nullptr;
#endif
	if (PendingObjectPtr) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		const Cell center=Debug_Map ? cell : GameExtensions::Placing::Cursor(cell);
		GameExtensions::Placing::ResetDrag(false);
#else
		const Cell& center=cell;
#endif
		if (PendingObject->RTTI == RTTI_BUILDINGTYPE) {
			ProximityCheck = Passes_Proximity_Check(PendingObject, PendingHouse, CursorSize,
				center + ZoneOffset);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (PlayerPtr && PendingObjectPtr->RTTI==RTTI_BUILDING && !Debug_Map)
				ProximityCheck &= GameExtensions::Placing::CheckRange(*PlayerPtr,
					*static_cast<BuildingClass*>(PendingObjectPtr)->Class,center);
#endif
#if defined(YR_X64_DX11)
			// The camera (or pointer) may have moved since the last hover.
			// Validate both placement conditions against the released footprint.
			ShroudCheck = Passes_Shroud_Check(PendingObject, PendingHouse, CursorSize, center + ZoneOffset);
#endif
		}
		if (PendingObject->RTTI == RTTI_BUILDINGTYPE && object && object->RTTI == RTTI_BUILDING) {
			BuildingClass * building = (BuildingClass *)object;
			if (building->Can_Upgrade((BuildingTypeClass const *)PendingObject, PlayerPtr)) {
				ProximityCheck = true;
			}
		}
		Cell placement=center+ZoneOffset;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		bool completeHub=false;
		if (PendingObjectPtr->RTTI==RTTI_BUILDING && GameExtensions::Units::PlanHub(
			static_cast<BuildingClass*>(PendingObjectPtr),object && object->RTTI==RTTI_BUILDING ?
			static_cast<BuildingClass*>(object) : nullptr,cell,placement,ProximityCheck && ShroudCheck,completeHub)) return;
		if (completeHub || (ProximityCheck && ShroudCheck)) {
#else
		if (ProximityCheck && ShroudCheck) {
#endif
			TechnoTypeClass const * type = dynamic_cast<TechnoTypeClass const *>(PendingObject);
			bool naval = type && type->Naval;
			int placementId = PendingObject->Fetch_Heap_ID();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			BuildingClass* formJob=nullptr;
			int previous=-1;
			if (!Debug_Map && PendingObjectPtr->RTTI==RTTI_BUILDING) {
				auto* job=static_cast<BuildingClass*>(PendingObjectPtr);
				if (GameExtensions::RuleViews::HasForms(job->Class)) {
					formJob=job;
					previous=job->PlacementForm;
					if (!GameExtensions::Placing::Prepare(*job,GameExtensions::Placing::SelectAt(*job->Class,center))) return;
					placementId=job->Class->HeapID;
					naval=job->Class->Naval;
				}
			}
			if (PendingObjectPtr && PendingObjectPtr->RTTI == RTTI_BUILDING &&
				GameExtensions::Lines::ManagedBuilding(*PlayerPtr, PendingObjectPtr->Fetch_ID())) {
				placementId = GameExtensions::Lines::EncodePlacement(PendingObjectPtr->Fetch_ID());
				if (placementId == -1) { if (formJob) formJob->PlacementForm=previous; return; }
			}
#endif
			const bool queued = OutList.Add(EventClass(PlayerPtr->HeapID, EventClass::PLACE, PendingObjectPtr->RTTI,
				placementId, naval, placement));
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (formJob && !queued) { formJob->PlacementForm=previous; return; }
			if (completeHub) {
				GameExtensions::Units::CommitHub(queued);
				if (!queued) return;
			}
			if (!queued && placementId <= -2) return;
#else
			(void)queued;
#endif
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
			ObjectClass * pending = PendingObjectPtr;
			BuildingClass * building;
			if (pending == NULL) {
				building = NULL;
			} else {
				building = pending->RTTI == RTTI_BUILDING ? (BuildingClass *)pending : NULL;
			}
			building->ClearSidebarTabObject();
#endif
			if (!Debug_Map) {
				CurrentBuildingTypeCopy = PendingObject;
				CurrentBuildingCopy = PendingObjectPtr;
				CurrentFoundationCopy_CenterCell = placement-ZoneOffset;
				CurrentFoundationCopy_TopLeftOffset = ZoneOffset;
				CurrentFoundationCopy_Data = CursorSize;
				CurrentBuildingOwnerArrayIndexCopy = PendingHouse;
				if (CurrentBuildingTypeCopy) {
					Map.FUN_004A8D50(CurrentBuildingTypeCopy->Occupy_List(true));
				}
				Map.Set_Cursor_Shape(NULL);
				Map.PendingObjectPtr = NULL;
				Map.PendingObject = NULL;
				Map.PendingHouse = HOUSE_NONE;
			}
		} else {
			VoxClass::Play("EVA_CannotDeployHere", -1, -1);
		}
		FUN_00731CF0();
		return;
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// An action is a cursor, not a unique super weapon. Carry the selected
	// slot through the normal event queue, including the second chrono click.
	if (IsTargettingMode != SUPER_NONE) {
		const auto slot = IsTargettingMode;
		if (!PlayerPtr || unsigned(slot) >= unsigned(PlayerPtr->SuperWeapon.Count())) {
			IsTargettingMode = SUPER_NONE;
		} else if (Map.In_Radar(cell)) {
			auto *sw = PlayerPtr->SuperWeapon[slot];
			// The second click only sets a bearing. Target restrictions belong
			// to the first point, which the event carries through to dispatch.
			if (!GameExtensions::Heading::AwaitingDirection() &&
				(action == ACTION_NO_FORCE_SHIELD || action == ACTION_NONE || action != sw->Class->Action)) {
				AresSW::Notify(*sw, AresSW::CannotFire);
			} else {
				EventClass order(PlayerPtr->HeapID,EventClass::SPECIAL_PLACE,slot,cell);
				if (GameExtensions::Heading::Aim(order) && OutList.Add(order)) {
					GameExtensions::Heading::Cancel();
					IsTargettingMode = SUPER_NONE;
					Set_Default_Mouse(MOUSE_NORMAL, wsmall);
				}
			}
		}
		IsTentative = false;
		FUN_00731CF0();
		return;
	}
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Power clicks are house commands. Never dispatch them as orders to a
	// group selected by hotkey after entering the mode.
	if (action == ACTION_TOGGLE_POWER || action == ACTION_NO_TOGGLE_POWER) {
		if (IsPowerMode && action == ACTION_TOGGLE_POWER &&
			object && object->RTTI == RTTI_BUILDING) {
			auto *site = static_cast<BuildingClass *>(object);
			if (YR::Common::QueueTogglePower(PlayerPtr, YR::Common::Reference(*site)) ==
				YR::Common::CommandResult::QueueFull) DebugString("Power command queue full\n");
		}
		IsTentative = false;
		FUN_00731CF0();
		return;
	}
#endif
	int empty_band = 0;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const bool modern_rubber_band = IsRubberBand;
#endif
	if (IsRubberBand) {
		TacticalMap->IsToRedraw = true;
		if (!Keyboard->Down(KN_LSHIFT)) {
			if (TacticalMap->Rubber_Band_Contains_Selectable()) {
				Unselect_All();
			} else {
				empty_band = 1;
			}
		}
		TacticalMap->Select_Rubber_Band(Bandbox_Selection_Callback);
		TechnoClass::Reset_Action_Line_Timer();
		IsRubberBand = false;
		Set_Default_Mouse(MOUSE_NORMAL, wsmall);
		IsTentative = false;
		drag_select_aborted = true;
		if (!empty_band) {
			FUN_00731CF0();
			return;
		}
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (modern_rubber_band && modern_left_click && Modern_Controls_Active()) {
		IsTentative = false;
		FUN_00731CF0();
		return;
	}
	if (modern_left_click && Modern_Controls_Active()) {
		if (modern_previous_valid && object && object == modern_previous_object
			&& Modern_Is_Unit_Object(object) && object->CanBeSelected()
			&& modern_click_time - modern_previous_time <= static_cast<DWORD>(GetDoubleClickTime())) {
			TechnoClass * techno = static_cast<TechnoClass *>(object);
			TechnoTypeClass const * type = techno->Techno_Type_Class();
			char const * deploys_into = NULL;
			char const * undeploys_into = NULL;
			if (Rule && Rule->TypeSelectUseDeploy && type) {
				if (type->DeploysInto) deploys_into = type->DeploysInto->Selection_Group();
				if (type->UndeploysInto) undeploys_into = type->UndeploysInto->Selection_Group();
			}
			Modern_Type_Select_Visible(techno, object->Selection_Group(), deploys_into, undeploys_into);
			Set_Default_Mouse(MOUSE_NORMAL, wsmall);
			TechnoClass::Reset_Action_Line_Timer();
			IsTentative = false;
			FUN_00731CF0();
			return;
		}
		const bool shift_held = Keyboard->Down(Options.KeySelect1) || Keyboard->Down(Options.KeySelect2);
		if (object != NULL) {
			const bool grouped = object->IsSelected && CurrentObject.Count() > 1;
			if (action != ACTION_SELECT && action != ACTION_TOGGLE_SELECT
				&& action != ACTION_SELECT_BEACON && action != ACTION_SELECT_NODE) {
				if (action == ACTION_MOVE || grouped) {
					action = ACTION_SELECT;
				} else {
					action = ACTION_NONE;
				}
			}
		} else if (action != ACTION_SELECT && action != ACTION_TOGGLE_SELECT
			&& action != ACTION_SELECT_BEACON && action != ACTION_SELECT_NODE) {
			if (!shift_held) {
				Unselect_All();
			}
			action = ACTION_NONE;
		}
	}
#endif

	if (action == ACTION_TOGGLE_SELECT) {
		if (!object || !CurrentObject.Count() || (!CurrentObject[0]->Owner_HouseClass()->Is_Player_Control()
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			&& !GameExtensions::Battle::SharedOrders::Local(CurrentObject[0])
#endif
		)) {
			action = ACTION_SELECT;
		} else if (object->IsSelected) {
			if (IsTypeSelecting()) {
				Unselect_Units_Of_Type(object->Selection_Group());
			} else {
				object->Unselect();
			}
		} else {
			if (IsTypeSelecting()) {
				Game::UICommands_TypeSelect_7327D0(object->Selection_Group());
			} else {
				object->Select();
			}
		}
	}
	if ((action == ACTION_SELECT && object != NULL) ||
		(action == ACTION_NONE && object && object->CanBeSelected() && !object->IsSelected)) {
		BuildingClass * building = (BuildingClass *)object;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (object->RTTI != RTTI_BUILDING || YR::View::VisibleToPointer(*building)) {
			if (!wsmall && !modern_rubber_band && PlayerPtr && PlayerPtr->LocalControl.Mode==YR_CONTROL_TEST &&
				object->Is_Techno() && object->IsActive && !object->IsInLimbo && !IsTypeSelecting() &&
				object->CanBeSelectedNow() && !Map.Is_Shrouded(object->Get_Coord()) &&
				(!Scen->Special.IsFogOfWar || !Map.Is_Under_Fog(object->Get_Coord())))
				GameExtensions::Control::FocusTest(object->Owner_HouseClass());
#else
		if (building->RTTI != RTTI_BUILDING || building->House->Is_Player_Control() || building->TranslucencyLevel != 15 || building->Is_Sensed_By_Player()) {
#endif
			Unselect_All();
			if (IsTypeSelecting()) {
				Game::UICommands_TypeSelect_7327D0(object->Selection_Group());
			} else {
				object->Select();
			}
			Set_Default_Mouse(MOUSE_NORMAL, wsmall);
			TechnoClass::Reset_Action_Line_Timer();
		}
	}
	if (action == ACTION_SELECT_BEACON) {
		Coord spot = cell.As_Coord(Map[cell].Height * LEVEL_LEPTON_H);
		BeaconManager.SelectBeacon(spot);
	} else if (action != ACTION_NONE && action != ACTION_SELECT) {
		if (action != ACTION_TOGGLE_SELECT &&
			action != ACTION_REPAIR &&
			action != ACTION_SELL &&
			action != ACTION_SELL_UNIT &&
			action != ACTION_NO_SELL &&
			action != ACTION_NO_REPAIR &&
			action != ACTION_TOGGLE_POWER &&
			action != ACTION_NO_TOGGLE_POWER &&
			action != ACTION_NUKE_BOMB &&
			action != ACTION_IRON_CURTAIN &&
			action != ACTION_FORCE_SHIELD &&
			action != ACTION_NO_FORCE_SHIELD &&
			action != ACTION_LIGHTNING_STORM &&
			action != ACTION_CHRONOSPHERE &&
			action != ACTION_CHRONO_WARP &&
			action != ACTION_PARA_DROP &&
			action != ACTION_AMER_PARA_DROP &&
			action != ACTION_PSYCHIC_DOMINATOR &&
			action != ACTION_SPY_PLANE &&
			action != ACTION_GENETIC_CONVERTER &&
			action != ACTION_PSYCHIC_REVEAL &&
			action != ACTION_SELECT_NODE &&
			action != ACTION_PLACE_BEACON) {
			bool valid = Is_Planning_Selection_Valid();
			bool available = Planning_Can_Add();
			if (!valid || !available) {
				goto done;
			}
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if ((action == ACTION_REPAIR || action == ACTION_SELL || action == ACTION_SELL_UNIT) &&
			object && object->Is_Techno() && !YR::Common::Orders::CanOrder(*static_cast<TechnoClass *>(object))) goto done;
#endif
		Active_Click(object, cell, action);
		TechnoClass::Reset_Action_Line_Timer();

#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
		if (action == ACTION_TOGGLE_POWER && object->RTTI == RTTI_BUILDING) {
			BuildingClass * building = (BuildingClass *)object;
			if (building->IsOn) {
				OutList.Add(EventClass(PlayerPtr->HeapID, EventClass::POWEROFF, TargetClass(building)));
			} else {
				OutList.Add(EventClass(PlayerPtr->HeapID, EventClass::POWERON, TargetClass(building)));
			}
		} else
#endif
		if (action == ACTION_PLACE_BEACON) {
			if (!Session.MultiplayerObserver) {
				BeaconManager.PlaceBeacon(PlayerPtr->HeapID, cell.As_Coord(Map[cell].Height * LEVEL_LEPTON_H));
			}
			Map.Place_Beacon_Mode_Control(0);
			Set_Default_Mouse(MOUSE_NORMAL, wsmall);
		} else if (action == ACTION_REPAIR && object->RTTI == RTTI_BUILDING) {
			OutList.Add(EventClass(PlayerPtr->HeapID, EventClass::REPAIR, TargetClass(object)));
		} else if (action == ACTION_SELL_UNIT && object) {
			RTTIType type = object->RTTI;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (IsSellMode && (type == RTTI_UNIT || type == RTTI_AIRCRAFT) && object->Can_Demolish()) {
#else
			if (type > RTTI_NONE && type <= RTTI_AIRCRAFT) {
#endif
				OutList.Add(EventClass(PlayerPtr->HeapID, EventClass::SELL, TargetClass(object)));
			}
		} else if (action == ACTION_SELL) {
			if (object) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				// An earlier rally point must not turn an explicit sale into a move.
				// Clear it through the same synchronized queue as a move destination.
				if (object->RTTI == RTTI_BUILDING && static_cast<BuildingClass*>(object)->Class->CanSellUndeploy())
					OutList.Add(EventClass(PlayerPtr->HeapID, EventClass::ARCHIVE, TargetClass(object), TargetClass()));
#endif
				OutList.Add(EventClass(PlayerPtr->HeapID, EventClass::SELL, TargetClass(object)));
			} else {
				OutList.Add(EventClass(PlayerPtr->HeapID, EventClass::SELLCELL, cell));
			}
		}
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
		SuperWeaponTypeClass * stype = SuperWeaponTypeClass::From_Action(action);
		if (stype) {
			OutList.Add(EventClass(PlayerPtr->HeapID, EventClass::SPECIAL_PLACE, stype->HeapID, cell));
		}
#endif
	}
done:
	IsTentative = false;
	FUN_00731CF0();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (modern_left_click && Modern_Controls_Active()
		&& object && Modern_Is_Unit_Object(object) && object->CanBeSelected()) {
		ModernLeftClickTime = modern_click_time;
		ModernLeftClickObject = object;
		ModernLeftClickValid = true;
	}
#endif
}

// FUNCTION: GAMEMD 0x004AC2B0
void __fastcall Bandbox_Selection_Callback(ObjectClass * object)
{
	HouseClass * owner = object->Owner_HouseClass();
	if (owner && (owner->Is_Player_Control()
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		|| GameExtensions::Battle::SharedOrders::Local(object)
#endif
		) && object->CanBeSelected() && object->CanBeSelectedNow() && !object->IsInLimbo && object->Select()) {
		AllowVoice = false;
	}
}

// FUNCTION: GAMEMD 0x004AC310
void DisplayClass::Mouse_Left_Press(Point2D const & point)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (PendingObjectPtr && !Debug_Map) GameExtensions::Placing::Press(ZoneCell);
#endif
	if (!IsRepairMode && !IsPowerMode && !IsSellMode && IsTargettingMode == SUPER_NONE && !PendingObject) {
		IsTentative = true;
		Band.BandX = point.X;
		Band.BandY = point.Y;
		NewX = point.X;
		NewY = point.Y;
	}
}

#if defined(YR_X64_DX11)
// Measure the drag threshold in physical pixels. Map endpoints only when
// handing a rectangle to Tactical, which tracks selectable objects in pixels
// relative to the rendered map.
static Point2D Selection_Pixel(const YR::Display::BattleInputView& view, Point2D point)
{
	point += Point2D(view.tacticalX, view.tacticalY);
	view.To_Local(point.X, point.Y);
	point.X = std::clamp(point.X, 0, TacticalRect.Width - 1);
	point.Y = std::clamp(point.Y, 0, TacticalRect.Height - 1);
	return point;
}
#endif

// FUNCTION: GAMEMD 0x004AC380
void DisplayClass::Mouse_Left_Held(Point2D const & point)
{
#if defined(YR_X64_DX11)
	if (!IsRubberBand && !IsTentative) return;
	const auto input = YR::Display::Capture_Battlefield_Input_View();
	if (!input.Valid() || TacticalRect.Width <= 0 || TacticalRect.Height <= 0) return;
	const bool starting = !IsRubberBand;
	if (starting) {
		if ((point - Point2D(Band.BandX, Band.BandY)).Length() <= 4) return;
		IsRubberBand = true;
		IsTentative = false;
	}
	if (IsWaypointMode || PlaceBeaconMode) return;
	// Press and end use one published crop. Drag endpoints can lie outside
	// the half-open battlefield and are clipped after mapping.
	if (starting) TacticalMap->Start_Rubber_Band(Selection_Pixel(input, Point2D(Band.BandX, Band.BandY)));
	const auto end = Selection_Pixel(input, point);
	if (starting || end != TacticalMap->RubberBandEnd) {
		TacticalMap->IsToRedraw = true;
		TacticalMap->Modify_Rubber_Band(end);
	}
	if (starting && MouseCursor) Map.Override_Mouse_Shape(MOUSE_NORMAL);
#else
	if (IsRubberBand && !IsWaypointMode && !PlaceBeaconMode) {
		Rect rect = TacticalRect;
		Point2D npoint = point;
		int x = npoint.X;
		if (x < 0) x = 0;
		if (x >= rect.Width) x = rect.Width - 1;
		int y = npoint.Y;
		if (y < 0) y = 0;
		if (y >= rect.Height) y = rect.Height - 1;
		npoint.X = x;
		npoint.Y = y;
		if (npoint != (Point2D &)NewX) {
			TacticalMap->IsToRedraw = true;
			TacticalMap->Modify_Rubber_Band(npoint);
		}
	} else {
		if (IsTentative) {
			if ((point - (Point2D &)Band).Length() > 4) {
				IsRubberBand = true;
				IsTentative = false;
				if (!IsWaypointMode && !PlaceBeaconMode) {
					TacticalMap->IsToRedraw = true;
					TacticalMap->Start_Rubber_Band((Point2D &)Band);
					Map.Override_Mouse_Shape(MOUSE_NORMAL);
				}
			}
		}
	}
#endif
}

// FUNCTION: GAMEMD 0x004AC4F0
void DisplayClass::Compute_Start_Pos(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	long long x = 0, y = 0;
#endif
	Coord coord(0, 0, 0);
	int num = 0;
	for (int i = 0; i < Technos.Count(); i++) {
		TechnoClass * tech = Technos[i];
		if (!tech->IsInLimbo && tech->IsOwnedByPlayer) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			const Coord pos = tech->PositionCoord;
			if (!YR::AI::Valid_Start_Position(pos)) continue;
			if (GameExtensions::TechnoPolicy::IgnoreForBaseCenter(tech->Techno_Type_Class())) continue;
			x += pos.X;
			y += pos.Y;
#else
			coord += tech->PositionCoord;
#endif
			num++;
		}
	}

	coord.Z = 0;

	if (num != 0) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		coord = Coord(int(x / num), int(y / num));
#else
		coord /= num;
#endif
	} else {
		coord.X = PlayerPtr->FUN_0050DF30().X;
		coord.Y = PlayerPtr->FUN_0050DF30().Y;
	}

	Scen->Views[0] = Scen->Views[1] = Scen->Views[2] = Scen->Views[3] = Cell(coord);
	Scen->AltHome = Scen->Home;

	if (TacticalMap != NULL) {
		TacticalMap->Set_Tactical_Position(coord);
	}
}

// FUNCTION: GAMEMD 0x004AC660
void DisplayClass::Sell_Mode_Control(int control)
{
	bool mode = IsSellMode;
	switch (control) {
		case 0:
			mode = false;
			break;

		case -1:
			mode = (IsSellMode == false);
			break;

		case 1:
			mode = true;
			break;
	}

	if (mode != IsSellMode && !PendingObject) {
		Set_Default_Mouse(MOUSE_NORMAL, false);
		IsRepairMode = false;
		IsPowerMode = false;
		IsWaypointMode = false;
		PlaceBeaconMode = false;
		if (mode && PlayerPtr->CurBuildings > 0) {
			IsSellMode = true;
			Unselect_All();
		} else {
			IsSellMode = false;
			Revert_Mouse_Shape();
		}
	}
}

// FUNCTION: GAMEMD 0x004AC700
void DisplayClass::Waypoint_Mode_Control(int control, bool edit_selected_path)
{
	bool mode = IsWaypointMode;
	switch (control) {
		case 0:
			mode = false;
			break;

		case -1:
			mode = (mode == false);
			break;

		case 1:
			mode = true;
			break;
	}

	if (mode != IsWaypointMode && !PendingObject) {
		IsRepairMode = false;
		IsSellMode = false;
		IsPowerMode = false;
		PlaceBeaconMode = false;
		PathType path = PlayerPtr->New_Waypoint_Path();
		if (mode) {
			if (path == PATH_NONE && (!edit_selected_path || PlayerPtr->SelectedPath == PATH_NONE)) {
				IsWaypointMode = false;
				Revert_Mouse_Shape();
				DraggedWaypoint = NULL;
			} else {
				IsWaypointMode = true;
				if (!edit_selected_path) {
					PlayerPtr->SelectedPath = path;
				}
				Unselect_All();
			}
		} else {
			IsWaypointMode = false;
			Revert_Mouse_Shape();
			WaypointClass *wptr = DraggedWaypoint;
			if (wptr != NULL) {
				DraggedWaypoint->Location = DraggedWaypointCoord;
				DraggedWaypoint = NULL;
				MouseCursor->Show_Mouse();
			}
		}
	}
}

// FUNCTION: GAMEMD 0x004AC820
void DisplayClass::Power_Mode_Control(int control)
{
	bool mode = IsPowerMode;
	switch (control) {
		case 0:
			mode = false;
			break;

		case -1:
			mode = (IsPowerMode == false);
			break;

		case 1:
			mode = true;
			break;
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (mode && (!Rule || !Rule->TogglePowerAllowed || !PlayerPtr ||
		PlayerPtr->IsDefeated || Session.MultiplayerObserver)) return;
	if (mode && !PendingObject) IsTargettingMode = SUPER_NONE;
#endif
	if (mode != IsPowerMode && !PendingObject) {
		Set_Default_Mouse(MOUSE_NORMAL, false);
		IsRepairMode = false;
		IsSellMode = false;
		IsWaypointMode = false;
		PlaceBeaconMode = false;
		if (mode && PlayerPtr->CurBuildings > 0) {
			IsPowerMode = true;
			Unselect_All();
		} else {
			IsPowerMode = false;
			Revert_Mouse_Shape();
		}
	}
}

// FUNCTION: GAMEMD 0x004AC8C0
void DisplayClass::Repair_Mode_Control(int control)
{
	bool mode = IsRepairMode;
	switch (control) {
		case 0:
			mode = false;
			break;

		case -1:
			mode = (IsRepairMode == false);
			break;

		case 1:
			mode = true;
			break;
	}

	if (mode != IsRepairMode && !PendingObject) {
		IsSellMode = false;
		IsPowerMode = false;
		IsWaypointMode = false;
		PlaceBeaconMode = false;
		Set_Default_Mouse(MOUSE_NORMAL, false);
		if (mode && PlayerPtr->CurBuildings > 0) {
			IsRepairMode = true;
			Unselect_All();
		} else {
			IsRepairMode = false;
			Revert_Mouse_Shape();
		}
	}
}

// FUNCTION: GAMEMD 0x004AC960
void DisplayClass::Place_Beacon_Mode_Control(int control)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	bool mode = PlaceBeaconMode;
#else
	bool mode = IsRepairMode;
#endif
	switch (control) {
		case 0:
			mode = false;
			break;

		case -1:
			mode = (mode == false);
			break;

		case 1:
			mode = true;
			break;
	}

	if (mode != PlaceBeaconMode && !PendingObject) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (mode && (!PlayerPtr || (!BeaconManager.CanPlaceBeacon(PlayerPtr->HeapID) &&
			!GameExtensions::Battle::OpenBeaconSlot(PlayerPtr->HeapID)))) mode = false;
#else
		if (mode && !BeaconManager.CanPlaceBeacon(PlayerPtr->HeapID)) {
			mode = false;
		}
#endif
		IsSellMode = false;
		IsPowerMode = false;
		IsWaypointMode = false;
		IsRepairMode = false;
		Set_Default_Mouse(MOUSE_NORMAL, false);
		if (mode) {
			PlaceBeaconMode = true;
			Unselect_All();
		} else {
			PlaceBeaconMode = false;
			Revert_Mouse_Shape();
		}
	}
}

// FUNCTION: GAMEMD 0x004ACA10
Coord DisplayClass::Closest_Free_Spot(Coord const & coord, bool any) const
{
	CellClass *cellptr = &Map[coord];
	return(cellptr->Closest_Free_Spot(coord, any, (cellptr->IsUnderBridge && coord.Z >= LEVEL_LEPTON_H * (cellptr->Height + BRIDGE_CELL_HEIGHT))));
}

// FUNCTION: GAMEMD 0x004ACA90
bool DisplayClass::Is_Spot_Free(Coord const & coord, bool bridge) const
{
	return(Map[coord].Is_Spot_Free(CellClass::Spot_Index(coord), bridge));
}

// FUNCTION: GAMEMD 0x004ACAC0
void DisplayClass::Encroach_Shadow(void)
{
	int x;
	int y;
	Cell cell;

	for (y = 0; y < MAP_CELL_H; y++) {
		for (x = 0; x < MAP_CELL_W; x++) {
			cell.X = x;
			cell.Y = y;
			if (!In_Radar(cell)) continue;
			Cell c;
			c.X = x;
			c.Y = y;
			CellClass * cellptr = &(*this)[c];
			if (cellptr->IsVisible || !cellptr->IsMapped) continue;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			ShroudChanges::state.Pending(cell);
#endif
			cellptr->IsToShroud = true;
		}
	}

	for (y = 0; y < MAP_CELL_H; y++) {
		for (x = 0; x < MAP_CELL_W; x++) {
			cell.X = x;
			cell.Y = y;
			if (!In_Radar(cell)) continue;

			if ((*this)[cell].IsToShroud) {
				(*this)[cell].IsToShroud = false;
				Shroud_Cell(cell);
			}
		}
	}

	All_To_Look();

	Flag_To_Redraw(GS_REDRAW_TACTICAL);
}

// FUNCTION: GAMEMD 0x004ACBC0
void DisplayClass::Encroach_Fog(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!PlayerPtr || PlayerPtr->IsDefeated || Session.MultiplayerObserver || PlayerPtr->IsVisionary) return;

	// Only the owner resolves keys to live cells. Look may cancel pending marks
	// and Fog_Cell can affect later neighbours, so both paths share one commit.
	static thread_local std::vector<CellClass*> scratch;
	std::vector<CellClass*> pending;
	pending.swap(scratch);
	auto& updates = ShroudChanges::state;
	const bool prepared = YR::ECS::SimulationConfigured() &&
		updates.GatherFog(*this, Rule->IsShroudGrow, pending, [](unsigned count, auto&& compute) {
			YR::ECS::ParallelFor(count, YR::ECS::FogCandidates::WordsPerJob, compute, &YR::ECS::fogWork);
		});
	if (prepared) {
		for (auto* tile : pending) {
			tile->IsToFog = true;
			updates.FogChanged(*this, tile->CellID);
		}
	} else {
		// Populate on the existing first walk, never through an extra scan.
		Reset_Iterator();
		for (auto* tile = Iterate(); tile; tile = Iterate()) {
			if (tile->IsFogMapped && (Rule->IsShroudGrow || !tile->IsFogVisible))
				tile->IsToFog = true;
			if (tile->IsToFog) pending.push_back(tile);
			if (updates.fog.ready) updates.IncludeFog(*this, *tile);
		}
	}
	All_To_Look(false, true);
	for (auto* candidate : pending) {
		if (!candidate->IsToFog) continue;
		candidate->IsToFog = false;
		updates.FogChanged(*this, candidate->CellID);
		Fog_Cell(candidate->Fetch_CellID());
	}
	pending.clear();
	pending.swap(scratch);
#else
	Reset_Iterator();
	CellClass *cellptr = Iterate();
	while (cellptr) {
		if (!cellptr->IsFogVisible && cellptr->IsFogMapped) {
			cellptr->IsToFog = true;
		}
		cellptr = Iterate();
	}
	All_To_Look(false, true);
	Reset_Iterator();
	cellptr = Iterate();
	while (cellptr) {
		if (cellptr->IsToFog) {
			cellptr->IsToFog = false;
			Fog_Cell(cellptr->Fetch_CellID());
		}
		cellptr = Iterate();
	}
#endif
}

// FUNCTION: GAMEMD 0x004ACC50
void DisplayClass::Fog_Cell(Cell const & cell)
{
	if (!In_Radar(cell)) return;

	CellClass * cellptr = &(*this)[cell];
	bool fog = false;

	if (cellptr->IsFogMapped || cellptr->IsFogVisible) {
		fog = true;
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (fog) ShroudChanges::state.Changed(cell);
	else ShroudChanges::state.open.ForgetAround(cell);
#endif
	cellptr->IsFogMapped = false;
	cellptr->IsFogVisible = false;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	ShroudChanges::state.FogChanged(*this,cell);
#endif
	cellptr->FogFrame = -2;

	if (cellptr->IsMapped) {
		TacticalMap->Flag_Cell(*cellptr);
	}

	for (FacingType dir = FACING_FIRST; dir < FACING_COUNT; dir++) {
		Cell c = Adjacent_Cell(cell, dir);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (!Map.Is_Valid(c)) continue;
#endif
		CellClass * cptr = &(*this)[c];
		int fog = TacticalMap->Cell_Shadow(cptr->Fetch_CellID(), true);

		if (fog == -2 && cptr->FogFrame != -2) {
			Fog_Cell(c);
		} else {
			if ((cptr->IsFogVisible || fog != cptr->FogFrame) && fog >= 0 && cptr->FogFrame >= -1) {
				cptr->FogFrame = fog;
				cptr->IsFogMapped = true;
				cptr->IsFogVisible = false;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				ShroudChanges::state.FogChanged(*this,c);
#endif
				TacticalMap->Flag_Cell(*cptr);
			}
		}
	}
	if (fog) {
		cellptr->Fog_Cell();
	}
}

// FUNCTION: GAMEMD 0x004ACDA0
void DisplayClass::Shroud_Cell(Cell const & cell)
{
	if (!In_Radar(cell)) return;

	CellClass * cellptr = &(*this)[cell];
	if (cellptr->IsMapped) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		ShroudChanges::state.Changed(cell);
#endif
		cellptr->IsMapped = false;
		cellptr->IsVisible = false;
		TacticalMap->Flag_Cell(*cellptr);

		for (FacingType dir = FACING_FIRST; dir < FACING_COUNT; dir++) {
			Cell c = Adjacent_Cell(cell, dir);
			CellClass * cptr = &(*this)[c];
			if (c != cell) {
				cptr->IsVisible = false;
				TacticalMap->Flag_Cell(*cptr);
			}
		}
	}
}

// FUNCTION: GAMEMD 0x004ACE70
void DisplayClass::Read_INI(CCINIClass & ini)
{
	ini.Reset();

	char const * const name = "Map";

	Rect rect = ini.Get_Rect(name, "Size", Rect(1, 1, 50, 50));

	Init_Cells();

	Set_Map_Dimensions(rect, true, 0, true);

	int cell_height = ini.Get_Int(name, "Level", 0);

	char fill[32];
	IsometricTileType ittype = IsometricTileTypeClass::ClearTile;
	int variants = 0;
	ini.Get_String(name, "Fill", "Clear", fill, sizeof(fill));
	if (stricmp(fill, "Water") == 0) {
		variants = 3;
		ittype = IsometricTileTypeClass::WaterSet;
	}

	Reset_Iterator();
	CellClass *cptr = Iterate();
	while (cptr != NULL) {
		cptr->ITType = (IsometricTileType)(ittype + Random_Pick(0, variants));
		cptr->SubTile = 0;
		cptr->Height += cell_height;
		cptr = Iterate();
	}

	Scen->Theater = ini.Get_TheaterType(name, "Theater", THEATER_TEMPERATE);

	Init(Scen->Theater);

	Session.Update_Progress(63);
	Call_Back();

	int uniqueid = Scen->UniqueID;
	TerrainTypeClass::Init(Scen->Theater);
	if (Scen->Theater != LastTheater) {
		IsometricTileTypeClass::Read_Control_File(Scen->Theater, true);
	} else {
		IsometricTileTypeClass::Clear_Use_Counts();
	}
	Scen->UniqueID = uniqueid + 10000;
	OverlayTypeClass::Init(Scen->Theater);
	BuildingTypeClass::Init(Scen->Theater);
	AnimTypeClass::Init(Scen->Theater);
	SmudgeTypeClass::Init(Scen->Theater);

	Session.Update_Progress(65);
	Call_Back();

	Scen->Read_Waypoints(ini);

	if (!Scen->Is_Valid_Waypoint(Scen->Home)) {
		Scen->Set_Waypoint(Scen->Home, Cell((PlayRect.Width + PlayRect.Height) / 2, (PlayRect.Width + PlayRect.Height) / 2));
	}

	Cell homecell = Scen->Get_Waypoint_Cell(Scen->GlobalFlags[0].Value ? Scen->AltHome : Scen->Home);
	Scen->Views[0] = Scen->Views[1] = Scen->Views[2] = Scen->Views[3] = homecell;
	Coord homecoord = homecell;
	TacticalMap->Set_Tactical_Position(homecoord);

	char const * const celltags = "CellTags";
	int len = ini.Entry_Count(celltags);
	for (int index = 0; index < len; index++) {
		char const * cellentry = ini.Get_Entry(celltags, index);
		TagTypeClass * tp;
		Cell cell;

		char buffer[128];
		if (ini.Get_String(celltags, cellentry, "", buffer, sizeof(buffer))) {
			tp = TagTypeClass::Find_Or_Make(buffer);
		} else {
			tp = NULL;
		}

		int val = atoi(cellentry);

		if (NewINIFormat >= 4) {
			cell = Cell(val % 1000, val / 1000);
		} else {
			cell = Cell(val % 128, val / 128);
		}

		if (tp != NULL && !(*this)[cell].Tag) {
			TagClass * tt = Find_Or_Make(tp);
			if (tt) {
				tt->Set_Position(cell);
				(*this)[cell].Attach_Tag(tt);
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
				TaggedCells.Add(cell);
#endif
			}
		}
	}
	Session.Update_Progress(67);
	Call_Back();

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    class PackPipe final : public Pipe {
    public:
        MapPack::Buffer Buffer;
        int Put(void const *source, int length) override { return Buffer.Append(source, length); }
    };
    // Each section is consumed only during map loading. Storage follows actual
    // compressed size, is bounded independently of the current display mode,
    // and is released before the next pack is read.
    static char const *const packs[] = {"IsoMapPack", "IsoMapPack2", "IsoMapPack3", "IsoMapPack4", "IsoMapPack5"};
    for (int format = 1; format <= 5; ++format) {
        auto section = ini.Find_Section(packs[format - 1]);
        if (!section) continue;
        PackPipe output;
        Base64Pipe decoder(Base64Pipe::DECODE);
        decoder.Put_To(output);
        for (auto entry = section->EntryList.First(); entry && entry->Is_Valid(); entry = entry->Next()) {
            decoder.Put(entry->Value, int(strlen(entry->Value)));
            if (output.Buffer.Failed) break;
        }
        decoder.End();
        if (output.Buffer.Failed)
            throw std::runtime_error(std::string("Invalid or oversized terrain data in ") + packs[format - 1]);
        BufferStraw input(output.Buffer.Bytes.data(), int(output.Buffer.Bytes.size()));
        bool valid = false;
        switch (format) {
        case 1: valid = Map.Read_Binary_1(input); break;
        case 2: valid = Map.Read_Binary_2(input); break;
        case 3: valid = Map.Read_Binary_3(input); break;
        case 4: valid = Map.Read_Binary_4(input); break;
        case 5: valid = Map.Read_Binary_5(input); break;
        }
        if (!valid) throw std::runtime_error(std::string("Malformed terrain records in ") + packs[format - 1]);
    }
#else
	BSurface staging_buffer(640, 400, 2);

	int size = (staging_buffer.Width * staging_buffer.BBP) * staging_buffer.Height;

	static char const * const ISOMAPPACK1 = "IsoMapPack";
	len = ini.Get_UUBlock(ISOMAPPACK1, staging_buffer.Lock(), size);
	if (len > 0) {
		BufferStraw bstraw(staging_buffer.Lock(), len);
		Map.Read_Binary_1(bstraw);
		staging_buffer.Unlock();
	}
	staging_buffer.Unlock();

	static char const * const ISOMAPPACK2 = "IsoMapPack2";
	len = ini.Get_UUBlock(ISOMAPPACK2, staging_buffer.Lock(), size);
	if (len > 0) {
		BufferStraw bstraw(staging_buffer.Lock(), len);
		Map.Read_Binary_2(bstraw);
		staging_buffer.Unlock();
	}
	staging_buffer.Unlock();

	static char const * const ISOMAPPACK3 = "IsoMapPack3";
	len = ini.Get_UUBlock(ISOMAPPACK3, staging_buffer.Lock(), size);
	if (len > 0) {
		BufferStraw bstraw(staging_buffer.Lock(), len);
		Map.Read_Binary_3(bstraw);
		staging_buffer.Unlock();
	}
	staging_buffer.Unlock();

	static char const * const ISOMAPPACK4 = "IsoMapPack4";
	len = ini.Get_UUBlock(ISOMAPPACK4, staging_buffer.Lock(), size);
	if (len > 0) {
		BufferStraw bstraw(staging_buffer.Lock(), len);
		Map.Read_Binary_4(bstraw);
		staging_buffer.Unlock();
	}
	staging_buffer.Unlock();

	static char const * const ISOMAPPACK5 = "IsoMapPack5";
	len = ini.Get_UUBlock(ISOMAPPACK5, staging_buffer.Lock(), size);
	if (len > 0) {
		BufferStraw bstraw(staging_buffer.Lock(), len);
		Map.Read_Binary_5(bstraw);
		staging_buffer.Unlock();
	}
	staging_buffer.Unlock();

#endif

	Session.Update_Progress(68);
	Call_Back();

	IsometricTileTypeClass::Load_Tiles(Debug_Map || Debug_ForceScenario, Scen->IsRandom);

	Session.Update_Progress(69);
	Call_Back();

	LocalRect = ini.Get_Rect(name, "LocalSize", PlayRect);

	Map.Set_Local_Dimensions(LocalRect);
	Map.Get_Max_Level();

	LastTheater = Scen->Theater;
}

// FUNCTION: GAMEMD 0x004AD7E0
void DisplayClass::Write_INI(CCINIClass & ini)
{
	char entry[20];

	static char const * const NAME = "Map";
	ini.Clear(NAME);
	ini.Put_TheaterType(NAME, "Theater", Scen->Theater);
	ini.Put_Rect(NAME, "Size", PlayRect);
	ini.Put_Rect(NAME, "LocalSize", LocalRect);

	Scen->Write_Waypoints(ini);

	static char const * const CELLTRIG = "CellTags";
	ini.Clear(CELLTRIG);
	for (int y = 0; y < MAP_CELL_H; y++) {
		for (int x = 0; x < MAP_CELL_W; x++) {
			if ((*this)[Cell(x,y)].Tag != NULL) {
				TagClass * tp = (*this)[Cell(x,y)].Tag;
				if (tp != NULL && tp->Class != NULL) {
					wsprintf(entry, "%d", x + (y * 1000));
					ini.Put_String(CELLTRIG, entry, tp->Class->Name());
				}
			}
		}
	}

	static char const * const MAPPACK1 = "IsoMapPack";
	static char const * const MAPPACK2 = "IsoMapPack2";
	static char const * const MAPPACK3 = "IsoMapPack3";
	static char const * const MAPPACK4 = "IsoMapPack4";
	static char const * const MAPPACK5 = "IsoMapPack5";
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    class PackPipe final : public Pipe {
    public:
        MapPack::Buffer Buffer;
        int Put(void const *source, int length) override { return Buffer.Append(source, length); }
    } output;
    Map.Write_Binary_5(output);
    if (output.Buffer.Failed || !MapPack::Validate(output.Buffer.Bytes, 5))
        throw std::runtime_error("Unable to serialize complete IsoMapPack5 terrain");
    ini.Clear(MAPPACK1);
    ini.Clear(MAPPACK2);
    ini.Clear(MAPPACK3);
    ini.Clear(MAPPACK4);
    ini.Clear(MAPPACK5);
    ini.Put_UUBlock(MAPPACK5, output.Buffer.Bytes.data(), int(output.Buffer.Bytes.size()));
#else
	BufferPipe bpipe(AlternateSurface->Lock(), AlternateSurface->Get_Width() * AlternateSurface->Get_Height() * AlternateSurface->Bytes_Per_Pixel());
	int len = Map.Write_Binary_5(bpipe);
	ini.Clear(MAPPACK1);
	ini.Clear(MAPPACK2);
	ini.Clear(MAPPACK3);
	ini.Clear(MAPPACK4);
	ini.Clear(MAPPACK5);
	if (len > 0) {
		ini.Put_UUBlock(MAPPACK5, AlternateSurface->Lock(), len);
		AlternateSurface->Unlock();
	}
	AlternateSurface->Unlock();
#endif
}

// FUNCTION: GAMEMD 0x004ADA30
int DisplayClass::Stash_Map_State(void * stash, int)
{
	unsigned char *data = (unsigned char *)stash;

	(*(unsigned int *)data) = Scen->Theater;
	data += sizeof(Scen->Theater);

	(*(Rect *)data) = PlayRect;
	data += sizeof(PlayRect);

	(*(Rect *)data) = LocalRect;
	data += sizeof(LocalRect);

	int *wcount = ((int *)data);
	data += sizeof(*wcount);

	int count = 0;

	for (int i = 0; i < WAYPT_COUNT; i++) {
		if (Scen->Is_Valid_Waypoint((WAYPOINT)i)) {
			(*(int *)data) = i;
			data += sizeof(i);

			int val = Scen->Get_Waypoint_Cell((WAYPOINT)i).X + Scen->Get_Waypoint_Cell((WAYPOINT)i).Y * 1000;
			(*(int *)data) = val;
			data += sizeof(val);

			count++;
		}
	}

	int *nptr = (int *)data;

	*wcount = count;

	data += sizeof(*nptr);

	int cnum = 0;
	Reset_Iterator();
	CellClass * cptr = Iterate();
	while (cptr != NULL) {
		(*(Cell *)data) = cptr->CellID;
		data += sizeof(cptr->CellID);

		(*(IsometricTileType *)data) = cptr->ITType;
		data += sizeof(cptr->ITType);

		(*(unsigned char *)data) = cptr->SubTile;
		data += sizeof(cptr->SubTile);

		(*(unsigned char *)data) = cptr->Height;
		data += sizeof(cptr->Height);

		(*(unsigned char *)data) = cptr->Ramp;
		data += sizeof(cptr->Ramp);

		(*(OverlayType *)data) = cptr->Overlay;
		data += sizeof(cptr->Overlay);

		(*(unsigned char *)data) = cptr->OverlayData;
		data += sizeof(cptr->OverlayData);

		(*(unsigned char *)data) = cptr->IsIceGrowthAllowed;
		data += sizeof(cptr->IsIceGrowthAllowed);

		unsigned int tag = 0;
		if (cptr->Tag != NULL) {
			if (cptr->Tag->Class != NULL) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				tag = static_cast<unsigned int>(cptr->Tag->Class->HeapID);
#else
				tag = (unsigned int)cptr->Tag->Class;
#endif
			}
		}

		(*(unsigned int *)data) = tag;
		data += sizeof(tag);

		cnum++;
		cptr = Iterate();
	}
	*nptr = cnum;

	return(data - (unsigned char *)stash);
}

// FUNCTION: GAMEMD 0x004ADBA0
void DisplayClass::Restore_Map_State(void * stash)
{
	unsigned char *data = (unsigned char *)stash;

	Scen->Theater = (TheaterType)(*(unsigned int *)data);
	data += sizeof(Scen->Theater);

	PlayRect = (*(Rect *)data);
	data += sizeof(PlayRect);

	LocalRect = (*(Rect *)data);
	data += sizeof(LocalRect);

	int wcount = (*(int *)data);
	data += sizeof(int);

	while (wcount > 0) {
		int wp = (*(int *)data);
		data += sizeof(wp);

		int val = (*(int *)data);
		data += sizeof(val);

		Cell cell(val % 1000, val / 1000);
		Scen->Set_Waypoint(wp, cell);
		wcount--;
	}

	int num = (*(int *)data);
	data += sizeof(num);

	Reset_Iterator();
	CellClass * cptr = Iterate();
	while (cptr != NULL) {
		data += sizeof(cptr->CellID);

		cptr->ITType = (*(IsometricTileType *)data);
		data += sizeof(cptr->ITType);

		cptr->SubTile = (*(unsigned char *)data);
		data += sizeof(cptr->SubTile);

		cptr->Height = (*(unsigned char *)data);
		data += sizeof(cptr->Height);

		cptr->Ramp = (*(unsigned char *)data);
		data += sizeof(cptr->Ramp);

		cptr->Overlay = (*(OverlayType *)data);
		data += sizeof(cptr->Overlay);

		cptr->OverlayData = (*(unsigned char *)data);
		data += sizeof(cptr->OverlayData);

		cptr->IsIceGrowthAllowed = (*(unsigned char *)data);
		data += sizeof(cptr->IsIceGrowthAllowed);

		int tag = (*(unsigned int *)data);
		data += sizeof(tag);

		cptr = Iterate();
	}
}


// FUNCTION: GAMEMD 0x004ADCD0
void DisplayClass::Reveal_Technos(bool units_only, bool is_fog)
{
	int count = Technos.Count();
	for (int index = 0; index < count; index++) {
		TechnoClass * tech = Technos[index];
		if (tech != NULL && !tech->IsInLimbo) {
			if (tech->Fetch_RTTI() == RTTI_BUILDING && units_only) continue;

			if (tech->House->Is_Player_Control()) {
				if (tech->IsDiscoveredByPlayer) {
					tech->UpdateSight(false, false, false, NULL, 0);
					Coord c = tech->Position;
					Map.RevealArea3(c, 0, tech->LastSightRange + 3, 0);
					if (tech->Techno_Type_Class()->GapGenerator) {
						tech->CreateGap();
					}
				}
			} else if (tech->Fetch_RTTI() == RTTI_BUILDING && Rule->IsAllyReveal && tech->House->Is_Ally(PlayerPtr)) {
				tech->UpdateSight(false, is_fog, false, NULL, 0);
				Coord c = tech->Position;
					Map.RevealArea3(c, 0, tech->LastSightRange + 3, 0);
			} else if (tech->Fetch_RTTI() == RTTI_BUILDING && tech->Techno_Type_Class()->RevealToAll && !tech->House->Is_Player_Control()) {
				tech->UpdateSight(false, false, true, PlayerPtr, 0);
				Coord c = tech->Position;
					Map.RevealArea3(c, 0, tech->LastSightRange + 3, 0);
			} else if (tech->Techno_Type_Class()->GapGenerator) {
				tech->CreateGap();
			}
		}
	}
}

// FUNCTION: GAMEMD 0x004ADEE0
void DisplayClass::Update_Technos_Visibility(bool units_only, bool is_fog)
{
	int count = Technos.Count();
	for (int index = 0; index < count; index++) {
		TechnoClass * tech = Technos[index];
		if (tech != NULL && !tech->IsInLimbo) {
			if (tech->Fetch_RTTI() == RTTI_BUILDING && units_only) continue;

			if (tech->House->Is_Player_Control()) {
				if (tech->IsDiscoveredByPlayer) {
					tech->vt_entry_48C(false, false, false, NULL);
					if (tech->Techno_Type_Class()->GapGenerator) {
						tech->DestroyGap();
					}
				}
			} else if (tech->Fetch_RTTI() == RTTI_BUILDING && Rule->IsAllyReveal && tech->House->Is_Ally(PlayerPtr)) {
				tech->vt_entry_48C(false, is_fog, false, NULL);
			} else if (tech->Techno_Type_Class()->GapGenerator) {
				tech->DestroyGap();
			}
		}
	}
}

// FUNCTION: GAMEMD 0x004ADFF0
void DisplayClass::All_To_Look(bool units_only, bool is_fog)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (is_fog) {
		// The ground layer omits aircraft and stationary jumpjets. Use the
		// live techno list instead of running a second pass for each layer.
		for (int i = 0; i < Technos.Count(); ++i) {
			auto* tech = Technos[i];
			if (!tech || tech->IsInLimbo || !tech->IsDown || !tech->House ||
				(units_only && tech->RTTI == RTTI_BUILDING)) continue;
			if (tech->House->Is_Player_Control() ? tech->IsDiscoveredByPlayer :
				(Rule->IsAllyReveal && tech->House->Is_Ally(PlayerPtr))) tech->Look(false, true);
		}
		return;
	}
#endif
	for (int index = 0; index < Layer[LAYER_GROUND].Count(); index++) {
		ObjectClass * object = Layer[LAYER_GROUND][index];
		if (object != NULL && (object->AbstractFlags & 1)) {
			TechnoClass * tech = (TechnoClass *)object;
			if (tech->Fetch_RTTI() == RTTI_BUILDING && units_only) continue;

			if (tech->House->Is_Player_Control()) {
				if (tech->IsDiscoveredByPlayer) {
					tech->Look(false, is_fog);
				}
			} else if (tech->Fetch_RTTI() == RTTI_BUILDING && Rule->IsAllyReveal && tech->House->Is_Ally(PlayerPtr)) {
				tech->Look(is_fog, false);
			}
		}
	}
}

// FUNCTION: GAMEMD 0x004AE0B0
void DisplayClass::Constrained_Look(Coord const & center, LEPTON distance)
{
	for (int index = 0; index < Layer[LAYER_GROUND].Count(); index++) {
		TechnoClass * tech = Dynamic_Cast<TechnoClass *>(Layer[LAYER_GROUND][index]);
		if (tech != NULL) {
			if (tech->House->Is_Player_Control()) {
				if (tech->IsDiscoveredByPlayer && Distance(center, tech->Center_Coord()) <= (tech->Techno_Type_Class()->SightRange * CELL_LEPTON_W) + distance) {
					tech->Look();
				}
			} else {
				if (tech->Fetch_RTTI() == RTTI_BUILDING && Rule->IsAllyReveal && tech->House->Is_Ally(PlayerPtr) &&
					Distance(tech->Center_Coord(), center) <= (tech->Techno_Type_Class()->SightRange * CELL_LEPTON_W) + distance) {
					tech->Look();
				}
			}
		}
	}
}

// FUNCTION: GAMEMD 0x004AE290
void DisplayClass::Center_Map(void)
{
	int index;

	if (CurrentObject.Count() > 0) {

		Coord center(0,0,0);
		for (index = 0; index < CurrentObject.Count(); index++) {
			Coord pos = CurrentObject[index]->Position;
			center += pos;
		}

		Coord coord = center;

		center /= CurrentObject.Count();

		if (CurrentObject.Count() > 2) {
			Coord bestc(0,0,0);
			int bestd = 0;
			for (index = 0; index < CurrentObject.Count(); index++) {
				Coord pos = CurrentObject[index]->Position;
				int d = center.Distance_To(pos);
				if (d > bestd) {
					bestc = CurrentObject[index]->Position;
					bestd = d;
				}
			}

			coord -= bestc;
			center = coord / (CurrentObject.Count() - 1);
		}

		TacticalMap->Set_Tactical_Position(center);
	}
}

// FUNCTION: GAMEMD 0x004AE450
void DisplayClass::Reinit_Cell_Drawers(void)
{
	IsometricTileTypeClass::Init_Drawers();
	Map.Reset_Iterator();
	CellClass * cptr = Map.Iterate();
	InvalidCell.Drawer = NULL;
	while (cptr != NULL) {
		cptr->Init_Drawer();
		cptr = Map.Iterate();
	}
	Flag_To_Redraw(GS_REDRAW_TACTICAL);
}

// FUNCTION: GAMEMD 0x004AE4C0
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
void DisplayClass::Update_Cell_Colors(bool retint)
#else
void DisplayClass::Update_Cell_Colors(void)
#endif
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	FrameCost::Timer cell_cost(FrameCost::TintCells);
#endif
	Map.Reset_Iterator();
	CellClass * cptr = Map.Iterate();
	while (cptr != NULL) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (retint) cptr->Init_Drawer();
		else
#endif
			cptr->Recalc_Light();
		cptr = Map.Iterate();
	}
}

extern bool DAT_00A8F7D8;
wchar_t DAT_008A0630[100];

// FUNCTION: GAMEMD 0x004AE4F0
char const * DisplayClass::Help_Text(int id)
{
	if (id < 500 || id > 900 || Is_Scrolling()) {
		return(NULL);
	}

	Cell cell;
	Coord coord;
	ObjectClass * object;
	bool fog, shadow;

	int bx = TacticalRect.X;
	int by = TacticalRect.Y;
	Point2D const & mp = MouseCursor->Get_Mouse_Point();
	Point2D point(mp.X - bx, mp.Y - by);
#if defined(YR_X64_DX11)
	if (GameExtensions::UIBlocksBattleTip(mp.X, mp.Y)) return NULL;
	YR::Display::BattlePointRead read;
	if (!read.Resolve(point, cell, coord, object, fog, shadow)) return NULL;
#else
	Map.Resolve_Point(point, cell, coord, object, fog, shadow);
#endif

	if (DAT_00A8F7D8) {
		swprintf(DAT_008A0630, L"(%d,%d)", coord.X / 256, coord.Y / 256);
		return((char const *)DAT_008A0630);
	}

	if (!Map[coord].IsMapped && MainWindow) {
		return((char const *)StringTable::LoadString("TXT_SHADOW", NULL, "D:\\ra2mdpost\\Display.CPP", 0x13B8));
	}

	if (object == NULL) {
		return(NULL);
	}
	TechnoClass * techno = As_Techno(object);
#if defined(YR_X64_DX11)
	// Resolve_Point already performed the guarded sight query for this hit.
#elif defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (techno && !YR::View::VisibleToPointer(*techno)) return NULL;
#else
	if (techno != NULL && !techno->IsOwnedByPlayer) {
		if (techno->Cloak == CLOAKED && !Map[techno->Center_Coord()].Is_Sensed(PlayerPtr->HeapID)) {
			return(NULL);
		}
		if (techno->Techno_Type_Class()->IsInvisible) {
			return(NULL);
		}
	}
#endif

	if (object != NULL) {
		wchar_t const * text = object->Full_Name();
#if defined(YR_X64_DX11)
		if (!read.Current()) return NULL;
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (techno) text=GameExtensions::Tips::CargoText(*techno,text);
#endif
		if (techno != NULL) return((char const *)text);
		return((char const *)(*this)[cell].Tiberium_Name());
	}
	return(NULL);
}

// FUNCTION: GAMEMD 0x004AE6B0
void DisplayClass::Reposition_Sidebar(void)
{
	if (UnusedWindow) {
		CloseWindow(UnusedWindow);
		UnusedWindow = 0;
	}
}

// FUNCTION: GAMEMD 0x004AE6D0
LRESULT DisplayClass::Windows_Message_Proc(HWND hWnd, UINT Msg, WPARAM wParam, LPARAM lParam)
{
	return(DefWindowProc(hWnd, Msg, wParam, lParam));
}

// FUNCTION: GAMEMD 0x004AE6F0
HRESULT DisplayClass::Load(IStream * stream)
{
#if defined(YR_X64_DX11)
	YR::Display::RenderWalk<LAYER_COUNT>::Invalidate();
	++YR::Display::displayLayerRevision;
	YR::Display::groundView.Reset();
	YR::ECS::ClearGroundRoles();
#endif
	HRESULT result = S_OK;
	for (LayerType layer = LAYER_FIRST; layer < LAYER_COUNT; layer++) {
		result = Layer[layer].Load(stream);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (FAILED(result)) return result;
#endif
	}
	return(result);
}

// FUNCTION: GAMEMD 0x004AE720
HRESULT DisplayClass::Save(IStream * stream)
{
	HRESULT result = S_OK;
	for (LayerType layer = LAYER_FIRST; layer < LAYER_COUNT; layer++) {
		result = Layer[layer].Save(stream);
		if (FAILED(result)) break;
	}
	return(result);
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/group_cells.inc"
#include "game/yrpp_b2_click.inc"
#include "game/cell_spread.h"
#include "game/distribution.inc"
#endif

// FUNCTION: GAMEMD 0x004AE750
void DisplayClass::Active_Click(ObjectClass * object, Cell cell, ActionType action)
{
	int index;
	ObjectClass * selected;
	PathType waypoint_path = PATH_NONE;
	char waypoint_id = 0;
	if (Debug_Map) {
		return;
	}
	cell = Map.Clip_To_Map(cell);
	WaypointClass * waypoint = PlayerPtr->Waypoint_At(cell);
	if (waypoint) {
		PlayerPtr->Fetch_Waypoint_Data(waypoint, waypoint_path, waypoint_id);
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	GameExtensions::Distribution::Orders split(object,action);
	if (!split.Active() && GameExtensions::GroupOrder::Dispatch(object,action,waypoint_path,waypoint_id)) return;
#endif
	for (index = 0; index < CurrentObject.Count(); index++) {
		selected = CurrentObject[index];
		selected->Set_Waypoint_Path(waypoint_path, waypoint_id);
		if (CurrentObject[index] && CurrentObject[index]->Is_Foot()) {
			selected = CurrentObject[index];
			static_cast<TechnoClass *>(selected)->IsOnPatrol = false;
		}
	}
	if (object) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		const bool distribute=GameExtensions::Battle::Enabled(YR_B_CLICK) &&
			GameExtensions::Battle::Intent::Permit(GameExtensions::OfflineSession(),Planning_Active(),
				Session.MultiplayerObserver,PlayerPtr!=nullptr);
#endif
		for (index = 0; index < CurrentObject.Count(); index++) {
			selected = CurrentObject[index];
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (auto* assigned=split.Pick(selected)) {
				selected->Active_Click_With(action,assigned,false);
			} else {
				const auto nativeAction=selected->What_Action(object);
				if (!distribute || !GameExtensions::Battle::Intent::Click(selected,object,nativeAction,action,index))
					selected->Active_Click_With(nativeAction,object,false);
			}
#else
			CurrentObject[index]->Active_Click_With(selected->What_Action(object), object, false);
#endif
			AllowVoice = false;
		}
	} else if (action == ACTION_MOVE || action == ACTION_PATROL_WAYPOINT) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		const int firstOrder = OutList.Count;
#endif
		for (index = 0; index < CurrentObject.Count(); index++) {
			selected = CurrentObject[index];
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			// Both classes delegate to FootClass, which recomputes the
			// cell action unconditionally before using it.
			const bool recheck = action == ACTION_MOVE &&
				(selected->RTTI == RTTI_UNIT || selected->RTTI == RTTI_INFANTRY);
			selected->Active_Click_With(recheck ? action : selected->What_Action(cell), cell, cell, false);
#else
			CurrentObject[index]->Active_Click_With(selected->What_Action(cell), cell, cell, false);
#endif
			AllowVoice = false;
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (action == ACTION_MOVE && !waypoint && !Planning_Active())
			Assign_Group_Cells(firstOrder, cell);
#endif
	} else if (action == ACTION_NOMOVE) {
		int count = CurrentObject.Count();
		for (index = 0; index < count; index++) {
			selected = CurrentObject[index];
			CurrentObject[index]->Active_Click_With(selected->What_Action(cell), cell, cell, false);
			AllowVoice = false;
		}
	} else {
		for (index = 0; index < CurrentObject.Count(); index++) {
			Cell empty(-1, -1);
			selected = CurrentObject[index];
			CurrentObject[index]->Active_Click_With(selected->What_Action(cell), cell, empty, false);
			AllowVoice = false;
		}
	}
	AllowVoice = true;
}

// FUNCTION: GAMEMD 0x004AE9B0
ActionType DisplayClass::Action_To_Waypoint_Action(ActionType action, Cell const & cell)
{
	if (PlayerPtr->Waypoint_At(cell) != NULL) {
		switch (action) {
			case ACTION_MOVE:
			case ACTION_NOMOVE:
				return(ACTION_FOLLOW_WAYPOINT);
			case ACTION_ATTACK:
			case ACTION_HARVEST:
				return(ACTION_ATTACK_WAYPOINT);
			case ACTION_ENTER:
			case ACTION_CAPTURE:
			case ACTION_EATEN:
				return(ACTION_ENTER_WAYPOINT);
			default:
				return(action);
		}
	}
	return(action);
}

// FUNCTION: GAMEMD 0x004AEA20
void DisplayClass::Update_Waypoint_Color(int index)
{
	int offset;
	if (index == -1) {
		offset = 0;
	} else {
		offset = 8 * (index % 12);
	}
	unsigned short * table = (unsigned short *)MouseDrawer->Get_Translate_Table();
	for (int i = 0; i < 8; i++) {
		const RGBClass rgb = WaypointPalette[i + offset];
		table[i + 1] = DSurface::Build_Hicolor_Pixel(rgb.Get_Red(), rgb.Get_Green(), rgb.Get_Blue());
	}
#if defined(YR_X64_DX11)
	if (auto* bank = YR::Display::PaletteBank888::Active()) {
		bank->PatchFlat(table, 1, {&WaypointPalette[offset], 8});
	}
#endif
}


// FUNCTION: GAMEMD 0x004AEAD0
void DisplayClass::Abort_Drag_Select(void)
{
	if (TacticalMap != NULL) {
		TacticalMap->End_Rubber_Band();
	}

	IsRubberBand = false;
	IsTentative = false;
	drag_select_aborted = true;
	Set_Default_Mouse(MOUSE_NORMAL, false);
}

// FUNCTION: GAMEMD 0x004AEB10
ObjectClass * DisplayClass::Object_To_Follow(void) const
{
	if (FollowingObject && FollowingObjectPtr != NULL) {
		return(FollowingObjectPtr);
	}
	return(NULL);
}

// FUNCTION: GAMEMD 0x004AEB30
void DisplayClass::Set_To_Follow(ObjectClass * object)
{
	FollowingObjectPtr = object;
	FollowingObject = object != NULL ? true : false;
}

// SYNTHETIC: GAMEMD 0x004AEB50
// ??_GLayerClass@@UAEPAXI@Z

// FUNCTION: GAMEMD 0x004AEBA0
// GadgetClass::Get_ID

// SYNTHETIC: GAMEMD 0x004AEBB0
// ??_GTacticalClass@DisplayClass@@UAEPAXI@Z

// FUNCTION: GAMEMD 0x004AEBD0
// GScreenClass::Draw_It

// FUNCTION: GAMEMD 0x004AEBE0
// MapClass::Is_Scrolling

// SYNTHETIC: GAMEMD 0x004AEBF0
// ??_GDisplayClass@@UAEPAXI@Z

// SYNTHETIC: GAMEMD 0x004AEC10
// ??_GStraw@@UAEPAXI@Z

// SYNTHETIC: GAMEMD 0x004AEC30
// ??_GBufferStraw@@UAEPAXI@Z

// FUNCTION: GAMEMD 0x004AEC60
// Surface::Surface

// SYNTHETIC: GAMEMD 0x004AEC80
// ??_GPipe@@UAEPAXI@Z

// SYNTHETIC: GAMEMD 0x004AECA0
// ??_GBufferPipe@@UAEPAXI@Z
