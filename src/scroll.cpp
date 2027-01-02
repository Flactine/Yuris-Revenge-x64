// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#include "always.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/extensions/extension_ui.h"
#include "game/extensions/mouse_control.h"
#include "game/extensions/client_presentation.h"
#include "game/extensions/group_order.h"
#include "game/extensions/heading.h"
#include "game/extensions/unit_runtime.h"
#include "game/client_options.h"
#endif
#include "scroll.h"
#include "_keyboar.h"
#include "_map.h"
#include "_rect.h"
#include "_rtti.h"
#include "_rules.h"
#include "_surface.h"
#include "_tactica.h"
#include "beacon.h"
#include "bound.h"
#include "building.h"
#include "cell.h"
#include "dbgprint.h"
#include "goptions.h"
#include "house.h"
#include "incdec.h"
#include "init.h"
#include "inline.h"
#include "misc.h"
#include "overtype.h"
#include "rules.h"
#include "suprtype.h"
#include "surface.h"
#include "dsurface.h"
#include "tactical.h"
#include "geometry.h"
#include "waypoint.h"
#include "special.hh"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "session.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/observer_visibility.h"
#endif
#include "game/ares_toggle_power.h"
#include "game/sidebar_scale.h"
#include "game/scroll_cursor.h"
#endif
#if defined(YR_X64_DX11)
#include "display/window_viewport.h"
#include "display/game_cursor_clip.h"
#include "game/battlefield_camera.h"
#include "game/battle_capture.h"
#include "game/render_pointer.h"
#include "game/pointer_read.h"
#include "game/extensions/placement_forms.h"
#endif

#include <math.h>

extern bool UserInputLocked;

// SYNTHETIC: GAMEMD 0x00692030 SYMBOL
// _$E2


extern FacingType Facing_Between_Points(Point2D const & pt1, Point2D const & pt2);
extern ObjectClass * __fastcall Best_Selected_Object(Cell const * cell, ObjectClass const * target);
extern BeaconManagerClass BeaconManager;
extern bool __fastcall Planning_Left_Press(Point2D point);
extern bool __stdcall Planning_Left_Up(Point2D point);
extern void __stdcall Planning_Mouse_Down(Point2D xy);
extern void __stdcall FUN_0063AB00(Point2D xy);
extern bool __stdcall Planning_Mouse_Move(int x, int y);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
extern void __fastcall FUN_00731CF0(void);
extern bool __fastcall Planning_Active(void);
extern bool __fastcall Is_Planning_Selection_Valid(void);
extern bool __fastcall Planning_Can_Add(void);
extern void __fastcall Unselect_All(void);
extern void Select_Mobile_Type(ObjectClass* object, int range);
#endif

#define SCROLL_DELAY 1

// SYNTHETIC: GAMEMD 0x00692050 SYMBOL
// _$E100
// SYNTHETIC: GAMEMD 0x00692080 SYMBOL
// _$E103
// SYNTHETIC: GAMEMD 0x006920A0 SYMBOL
// _$E106
// SYNTHETIC: GAMEMD 0x006920C0 SYMBOL
// _$E109
// SYNTHETIC: GAMEMD 0x006920E0 SYMBOL
// _$E112
// SYNTHETIC: GAMEMD 0x00692100 SYMBOL
// _$E115
// SYNTHETIC: GAMEMD 0x00692120 SYMBOL
// _$E118
// SYNTHETIC: GAMEMD 0x00692160 SYMBOL
// _$E121
// SYNTHETIC: GAMEMD 0x00692190 SYMBOL
// _$E124
// SYNTHETIC: GAMEMD 0x006921C0 SYMBOL
// _$E127
// SYNTHETIC: GAMEMD 0x006921F0 SYMBOL
// _$E130
// SYNTHETIC: GAMEMD 0x00692200 SYMBOL
// _$E133
// SYNTHETIC: GAMEMD 0x00692220 SYMBOL
// _$E136

// SYNTHETIC: GAMEMD 0x00692240 SYMBOL
// _$E142
// SYNTHETIC: GAMEMD 0x00692270 SYMBOL
// _$E139
CDTimerClass<SystemTimerClass> ScrollClass::Counter;

// FUNCTION: GAMEMD 0x00692290
ScrollClass::ScrollClass(void) :
	Inertia(0),
	IsCoastScrollAllowed(false),
	RightPressPoint(0, 0),
	IsDragOperation(false),
	IsEdgeScrollAllowed(true),
	IsMouseDown(false)
{
}

// FUNCTION: GAMEMD 0x006922E0
void ScrollClass::AI(KeyNumType &input, Point2D const & xy)
{
	Scroll_AI();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const bool coasting = IsMouseDown && IsDragOperation && IsCoastScrollAllowed;
	const auto cursor = coasting ? Get_Mouse_Shape() : MOUSE_NORMAL;
#endif
	BASECLASS::AI(input, xy);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (coasting && IsMouseDown && IsDragOperation && !UserInputLocked && GameActive &&
		(TacticalActive || Debug_Map) && Keyboard && Keyboard->Down(KN_RMOUSE)) {
#if defined(YR_X64_DX11)
		if (!WindowPresentation::DesktopCursor::Owns_Input(MainWindow)) return;
#endif
		Set_Default_Mouse(cursor, false);
	}
#endif
}

// FUNCTION: GAMEMD 0x00692300
bool ScrollClass::Resolve_Point(Point2D const & point, Cell & cell, Coord & coord, ObjectClass * & object, bool & fog, bool & shadow)
{
	object = NULL;
	cell = CELL_NONE;
	coord = COORD_NONE;
	fog = false;
	shadow = false;

	if (point.X < 0 || point.Y < 0) {
		return(false);
	}

#if defined(YR_X64_DX11)
	return YR::Display::Resolve_Battle_Point(point, cell, coord, object, fog, shadow);
#else
	// All callers pass physical positions relative to the tactical button.
	// Cell lookup needs absolute pixels, object picking uses local pixels.
	Point2D pixel = point + TacticalRect.Top_Left();
	Point2D local = point;
	Point2D ground = pixel;
	cell = (TacticalMap != NULL) ? TacticalMap->Pixel_To_Cell(pixel) : CELL_NONE;
	coord = (TacticalMap != NULL) ? TacticalMap->Pixel_To_Coord(ground) : COORD_NONE;

	if (TacticalMap != NULL && Map.In_Radar(coord)) {
		Coord coord_height_adjusted = Coord(cell, Map.Get_Height_GL(Coord(cell)));

		shadow = Map.Is_Shrouded(coord_height_adjusted) && MainWindow != NULL;
		fog = false;

		if (Scen->Special.IsFogOfWar) {
			BuildingClass * building = Map[coord_height_adjusted].Cell_Building();
			if (building != NULL) {
				fog = building->IsFogged;
			} else {
				fog = Map.Is_Fogged(coord_height_adjusted) && MainWindow != NULL;
			}
		}

		if (!shadow && !fog) {
			object = TacticalMap->Get_Selectable_Object(local);
			TechnoClass * techno = Dynamic_Cast<TechnoClass *>(object);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (techno && !YR::View::VisibleToPointer(*techno)) object = NULL;
#else
			if (techno != NULL) {
				if (!techno->IsOwnedByPlayer && ((techno->Cloak == CLOAKED && !Map[techno->Center_Coord()].Is_Sensed(PlayerPtr->HeapID)) || techno->TClass->IsInvisible)) {
					object = NULL;
				}
			}

			if (object != NULL && object->RTTI == RTTI_BUILDING) {
				BuildingClass * building = (BuildingClass *)object;
				if (!building->IsOwnedByPlayer && ((building->TranslucencyLevel == 15 && !Map[techno->Center_Coord()].Is_Sensed(PlayerPtr->HeapID)) || building->Class->IsInvisibleInGame)) {
					object = NULL;
				}
			}
#endif
		}
		return(true);
	}
	return(false);
#endif
}

// FUNCTION: GAMEMD 0x00692610
#if defined(YR_X64_DX11)
// Radar and direct callers never have a tactical sight receipt.
static ActionType Pointer_Action(Cell const& cell, ObjectClass* object, bool check_fog,
	YR::Display::BattlePointRead* read)
#else
ActionType ScrollClass::What_Action(Cell const & cell, ObjectClass * object, bool check_fog)
#endif
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Map.IsTargettingMode != SUPER_NONE && !Map.PendingObject) {
		auto slot = Map.IsTargettingMode;
		if (unsigned(slot) >= unsigned(SuperWeaponTypes.Count()) || !Map.In_Radar(cell))
			return ACTION_NO_FORCE_SHIELD;
		auto *type = SuperWeaponTypes[slot];
		if (GameExtensions::Heading::AwaitingDirection()) {
			AresSW::ResetHover();
			return ACTION_NONE;
		}
		if (!check_fog) AresSW::ResetHover();
		return type->What_Action(cell, object);
	}
	AresSW::ResetHover();
	if (Map.IsPowerMode && !Map.PendingObject) {
		return YR::TogglePower::CanClick(PlayerPtr, object, Session.MultiplayerObserver)
			? ACTION_TOGGLE_POWER : ACTION_NO_TOGGLE_POWER;
	}
#endif
	ActionType action = ACTION_NONE;
	bool visible;
	TechnoClass const * techno;
	WaypointClass * waypoint;

	if (CurrentObject.Count()) {
		if (object != NULL) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#if defined(YR_X64_DX11)
			action = GameExtensions::GroupOrder::Hover(object, read);
#else
			action = GameExtensions::GroupOrder::Hover(object);
#endif
#else
			action = Best_Selected_Object(NULL, object)->What_Action(object, false);
#endif
		} else {
#if defined(YR_X64_DX11)
			auto* representative = Best_Selected_Object(&cell, nullptr);
			if (!representative || (read && !read->Registered())) {
				if (read) read->Cancel();
				return ACTION_NONE;
			}
			action = representative->What_Action(cell, check_fog, false);
#else
			action = Best_Selected_Object(&cell, NULL)->What_Action(cell, check_fog, false);
#endif
		}

	} else {

		visible = true;
		techno = Dynamic_Cast<TechnoClass const *>((AbstractClass const *)object);

#if defined(YR_X64_DX11)
		if (!read && techno && !YR::View::VisibleToPointer(*techno)) visible = false;
#elif defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (techno && !YR::View::VisibleToPointer(*techno)) visible = false;
#else
		if (techno != NULL && !techno->IsOwnedByPlayer && ((techno->Cloak == CLOAKED && !Map[techno->Center_Coord()].Is_Sensed(PlayerPtr->HeapID)) || techno->TClass->IsInvisible)) {
			visible = false;
		}

		if (object != NULL && object->RTTI == RTTI_BUILDING) {
			BuildingClass * building = (BuildingClass *)object;
			if (!building->IsOwnedByPlayer && (building->TranslucencyLevel == 15 && !Map[techno->Center_Coord()].Is_Sensed(PlayerPtr->HeapID))) {
				visible = false;
			}
		}
#endif

		if (visible) {
			const bool selectable = object != NULL && object->CanBeSelected();
#if defined(YR_X64_DX11)
			if (read && object && !read->Registered()) return ACTION_NONE;
#endif
			if (selectable && (object->RTTI != RTTI_BUILDING || !((BuildingClass *)object)->IsFogged) && (techno == NULL || !techno->IsALoaner)) {
				action = ACTION_SELECT;
			}

			Coord beacon_coord = Coord(cell, Map[cell].Height * LEVEL_LEPTON_H);
			if (BeaconManager.FindBeaconAt(beacon_coord) != NULL) {
				action = ACTION_SELECT_BEACON;
			}
		}

		if (Map.IsRepairMode) {
			if (object != NULL && object->Owner_HouseClass() != NULL && object->Owner_HouseClass()->Is_Player_Control() && object->Can_Repair()) {
				action = ACTION_REPAIR;
			} else {
				action = ACTION_NO_REPAIR;
			}
		}

#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
		if (Map.IsPowerMode) {
			action = ACTION_NO_TOGGLE_POWER;
			if (object != NULL && object->Owner_HouseClass() != NULL && object->Owner_HouseClass()->Is_Player_Control() && object->RTTI == RTTI_BUILDING && object->CanBeSelected() && !object->IsStrange()) {
				BuildingTypeClass * bclass = ((BuildingClass *)object)->Class;
				if (bclass->IsCanTogglePower && (bclass->Drain > 0 || bclass->IsPowered)) {
					action = ACTION_TOGGLE_POWER;
				}
			}
		}
#endif
		waypoint = PlayerPtr->Waypoint_At(cell);
		if (Map.IsWaypointMode) {
			bool shiftdown = Keyboard->Down(Options.KeySelect1) || Keyboard->Down(Options.KeySelect2);
			PathType path = PATH_NONE;
			char waypoint_id;

			if (waypoint != NULL) {
				PlayerPtr->Fetch_Waypoint_Data(waypoint, path, waypoint_id);
			}

			if (Map.DraggedWaypoint != NULL) {
				action = ACTION_DRAG_WAYPOINT;
			} else if (shiftdown && waypoint != NULL && path == PlayerPtr->SelectedPath &&
					PlayerPtr->Can_Add_Waypoint_To_Path() && PlayerPtr->Paths[path]->Get_Next_Waypoint(waypoint) != NULL) {
				action = ACTION_LOOP_WAYPOINT_PATH;
			} else if (waypoint != NULL) {
				action = ACTION_SELECT_WAYPOINT;
			} else if (PlayerPtr->SelectedPath != PATH_NONE && PlayerPtr->Can_Add_Waypoint_To_Path() && Map.In_Local_Radar(cell, true)) {
				action = ACTION_PLACE_WAYPOINT;
			} else {
				action = ACTION_NO_PLACE_WAYPOINT;
			}
		}

		if (Map.PlaceBeaconMode) {
			action = ACTION_PLACE_BEACON;
		}

		if (Map.IsSellMode) {
			if (object != NULL && object->Owner_HouseClass() != NULL && object->Owner_HouseClass()->Is_Player_Control() && object->Can_Demolish()) {
				if (object->RTTI == RTTI_BUILDING) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					// A 1x1 deployable is still a vehicle for selection and base logic.
					if (object->IsStrange() && !static_cast<BuildingClass*>(object)->Class->CanSellUndeploy()) {
#else
					if (object->IsStrange()) {
#endif
						action = ACTION_NO_SELL;
					} else {
						action = ACTION_SELL;
					}
				} else {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					action = ACTION_SELL_UNIT;
#else
					action = ACTION_NO_SELL;
#endif
				}
			} else {
				Coord coord = cell;
				coord.Z = Map.Get_Height_GL(coord);
				if (!Map.Is_Shrouded(coord) && !Map.Is_Fogged(coord) &&
					Map[cell].Overlay != OVERLAY_NONE &&
					OverlayTypes[Map[cell].Overlay]->IsWall &&
					Map[cell].Owner != HOUSE_NONE && Houses[Map[cell].Owner]->Is_Player_Control()) {
					action = ACTION_SELL;
				} else {
					action = ACTION_NO_SELL;
				}
			}
		}

#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
		if (Map.IsTargettingMode != SUPER_NONE) {
			ActionType super_action = SuperWeaponTypes[Map.IsTargettingMode]->What_Action(cell, object);
			if (super_action != ACTION_NONE) {
				action = super_action;
			}
		}
#endif

		if (action == ACTION_NONE && waypoint != NULL) {
			action = ACTION_ENTER_WAYPOINT_MODE;
		}

		if (Map.PendingObject != NULL) {
			action = ACTION_NONE;
		}
	}

	return(action);
}

#if defined(YR_X64_DX11)
ActionType ScrollClass::What_Action(Cell const& cell, ObjectClass* object, bool check_fog)
{
	return Pointer_Action(cell, object, check_fog, nullptr);
}

bool YR::Display::BattlePointRead::Action(ObjectClass* object, bool checkFog, ActionType& result)
{
	if (object != target || !Registered()) return false;
	const auto action = Pointer_Action(hit, object, checkFog, this);
	if (!Current()) return false;
	result = action;
	return true;
}
#endif

// FUNCTION: GAMEMD 0x00692B60
void ScrollClass::Scroll_Edge(Point2D const & point)
{
	if (IsMouseDown != true) {
		Point2D p = TacticalRect.Top_Left() + point;
		int x = p.X;
		int y = p.Y;
#if defined(YR_X64_DX11)
		const int w = VisibleRect.Width - 1;
		const int h = VisibleRect.Height - 1;
#else
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		int w = (CompositeSurface->Get_Width() + YR::Display::Sidebar_Screen_Width()) - 1;
#else
		int w = (CompositeSurface->Get_Width() + SidebarSurface->Get_Width()) - 1;
#endif
		int h = CompositeSurface->Get_Height() - 1;
#endif

		bool at_screen_edge = (y <= 0 || x <= 0 || x >= w || y >= h);

		bool player_scrolled = false;

		static DirType dir;
		static Dir256 direction;

		if (Inertia || at_screen_edge) {
			if (at_screen_edge) {
				player_scrolled = true;

				int width = VideoModeWidth;
				int height = VideoModeHeight;

				static double wratio = 0.16;
				static double hratio = 0.21;

				int altx = x;
				if (altx < width * wratio) {
					altx = 0;
				} else if (altx > width * (1.0 - wratio)) {
					altx = width - 1;
				} else {
					altx = width / 2;
				}

				int alty = y;
				if (alty < height * hratio) {
					alty = 0;
				} else if (alty > height * (1.0 - hratio)) {
					alty = height - 1;
				} else {
					alty = height / 2;
				}

				dir = Direction(Point2D((VisibleRect.Width / 2), (VisibleRect.Height / 2)), Point2D(altx, alty));
				direction = dir.As_Dir256();
			}

			int control = Dir_Facing(direction);

			static int _rate[9] = {
				0x00E0*2,
				0x00C0*2,
				0x00A0*2,
				0x0080*2,
				0x0060*2,
				0x0040*2,
				0x0020*2,
				0x0010*2,
				0x0008*2
			};

			int rate = 8 - Inertia;

			if (rate < Options.ScrollRate + 1) {
				rate = Options.ScrollRate + 1;
				Inertia = 8 - rate;
			}

			if (Keyboard->Down(KN_RMOUSE)) {
				rate = Bound(rate + 1, 4, (int)(sizeof(_rate) / sizeof(_rate[0])) - 1);
			}

			FacingType facing = Dir_Facing(direction);

			int distance = 1;

			if (!Scroll_Map(facing, distance, false)) {
				Override_Mouse_Shape((MouseType)(MOUSE_NO_N + control), false);
			} else {
				Override_Mouse_Shape((MouseType)(MOUSE_N + control), false);

				distance = int(_rate[rate] * Rule->ScrollMultiplier);
				Scroll_Map(facing, distance, true);

				if (Counter == 0 && player_scrolled) {
					Counter = SCROLL_DELAY;
					Inertia++;
				}
			}
		}
		if (!player_scrolled) {
			if (!Counter) {
				Inertia--;
				if (Inertia < 0) Inertia++;
				Counter = SCROLL_DELAY;
			}
		}
	}
}

// SYNTHETIC: GAMEMD 0x00692F20 SYMBOL
// _$E145

#if defined(YR_X64_DX11)
namespace {
// A planner can consume the down message without taking Win32 capture.
// Both it and an ordinary drag are owned by the original input generation.
thread_local YR::Display::BattleCapture::InputStamp pressedView{};
enum class PressOwner { None, Left, Right, Planner, Formation };
thread_local PressOwner pressedBy{};
}
#endif

// FUNCTION: GAMEMD 0x00692F30
void ScrollClass::Scroll_AI(void)
{
#if defined(YR_X64_DX11)
	// The renderer can invalidate a press between messages. Do not advance
	// a stale drag from the polling path while waiting for WM_*BUTTONUP.
	if ((IsMouseDown || pressedBy == PressOwner::Planner) && !YR::Display::battleCapture.Accepts(pressedView)) {
		Inertia = 0;
		Abort_Drag_Select();
		return;
	}
	if (!YR::Display::battleCapture.InputReady()) return;
	// Map.Input can pump focus changes before reaching this point.
	if (!WindowPresentation::DesktopCursor::Owns_Input(MainWindow)) {
		// Only advance a recorded left drag. No edge scrolling, pointer
		// capture or physical cursor ownership on an isolated desktop.
		extern bool Isolated_Input_Playback();
		if (IsMouseDown && pressedBy == PressOwner::Left && !UserInputLocked && Isolated_Input_Playback() && Keyboard->Down(KN_LMOUSE))
			Map.Mouse_Left_Held(MouseCursor->Get_Mouse_Point() - TacticalRect.Top_Left());
		return;
	}
#endif
	if (!UserInputLocked) {
		Point2D tacti = TacticalRect.Top_Left();
		Point2D mouse = MouseCursor->Get_Mouse_Point();
		Point2D point = mouse - tacti;
		const auto canScrollEdge = [this]() {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (YR::Spawn::clientOptions.disableEdgeScrolling) return false;
#endif
			return IsEdgeScrollAllowed && !Debug_Map;
		};
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		bool overSWBar = false;
		if (!IsMouseDown && GameExtensions::UIInput(0, mouse.X, mouse.Y, &overSWBar)) {
			// Keep the map covered. Scroll_Edge also applies inertia off the edge.
			if (overSWBar && mouse.X == 0 && canScrollEdge() &&
#if defined(YR_X64_DX11)
				pressedBy == PressOwner::None &&
#endif
				!GetCapture() && !Keyboard->Down(KN_LMOUSE) && !Keyboard->Down(KN_RMOUSE)) {
				Scroll_Edge(point);
			} else {
				Set_Default_Mouse(MOUSE_NORMAL, Map.IsSmall);
			}
			return;
		}
#endif

		if (Planning_Mouse_Move(point.X, point.Y)) {
			return;
		}

		if (IsMouseDown == true) {
#if defined(YR_X64_DX11)
			if (pressedBy == PressOwner::Left && Keyboard->Down(KN_LMOUSE))
				Map.Mouse_Left_Held(point);
			else if (pressedBy == PressOwner::Right && Keyboard->Down(KN_RMOUSE))
				Map.Scroll_Coast(point);
#else
			if (Keyboard->Down(KN_LMOUSE)) {
				Map.Mouse_Left_Held(point);
			} else if (Keyboard->Down(KN_RMOUSE)) {
				Map.Scroll_Coast(point);
			}
#endif
			return;
		} else {
			Cell cell;
			Coord coord;
			ObjectClass * object;
			bool fog;
			bool shadow;
#if defined(YR_X64_DX11)
			YR::Display::BattlePointRead read;
			ActionType action;
			if (read.Resolve(point, cell, coord, object, fog, shadow) && read.Action(object, true, action))
				Map.Mouse_Left_Up(cell, shadow, object, action);
#else
			if (Resolve_Point(point, cell, coord, object, fog, shadow)) {
				Map.Mouse_Left_Up(cell, shadow, object, What_Action(cell, object, true));
			}
#endif
			if (canScrollEdge()) {
				Scroll_Edge(point);
			}
		}
	}
}

// FUNCTION: GAMEMD 0x00693060
bool ScrollClass::Is_Scrolling(void) const
{
	if (IsMouseDown || UserInputLocked) {
		return(true);
	}
	if (TacticalMap != NULL && TacticalMap->MoveSpeed != 0) {
		return(true);
	}
	return(false);
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
namespace {
bool BeyondCoastThreshold(Point2D const& press,Point2D const& point)
{
	return abs(point.X-press.X)>GetSystemMetrics(SM_CXDRAG)*2 ||
		abs(point.Y-press.Y)>GetSystemMetrics(SM_CYDRAG)*2;
}
}
#endif

// FUNCTION: GAMEMD 0x006930A0
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
void ScrollClass::Message_Handler(HWND hwnd, UINT & message, WPARAM & wParam, LPARAM & lParam)
#else
void ScrollClass::Message_Handler(HWND hwnd, UINT & message, UINT & wParam, LONG & lParam)
#endif
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// A cancelled gesture owns its matching release. Never turn the same
	// button pair into a formation, a planner click or an options hotkey.
	static bool headingLeft=false,headingRight=false,headingEscape=false;
	if (message==WM_CANCELMODE || message==WM_KILLFOCUS) {
		headingLeft=headingRight=headingEscape=false;
		GameExtensions::Heading::CancelAim();
	}
	if (message==WM_LBUTTONDOWN || message==WM_LBUTTONDBLCLK) headingLeft=false;
	if (message==WM_LBUTTONDBLCLK && GameExtensions::Heading::AwaitingDirection()) message=WM_LBUTTONDOWN;
	if (message==WM_LBUTTONUP && headingLeft) {
		headingLeft=false;
		if (!GameExtensions::Heading::Dragging()) {
			message=WM_NULL;
			return;
		}
	}
	if (message==WM_CAPTURECHANGED && reinterpret_cast<HWND>(lParam)!=MainWindow &&
		GameExtensions::Heading::Dragging()) GameExtensions::Heading::CancelAim();
	if ((message==WM_KEYDOWN || message==WM_KEYUP) && wParam==VK_ESCAPE) {
		if (message==WM_KEYDOWN && !(lParam&(1L<<30))) headingEscape=GameExtensions::Heading::CancelAim();
		if (headingEscape) {
			if (message==WM_KEYUP) headingEscape=false;
			message=WM_NULL;
			return;
		}
	}
	if (message==WM_RBUTTONDOWN || message==WM_RBUTTONDBLCLK) {
		headingRight=GameExtensions::Heading::CancelAim();
		if (headingRight) {
			if (IsMouseDown) Abort_Drag_Select();
			message=WM_NULL;
			return;
		}
	} else if (message==WM_RBUTTONUP && headingRight) {
		headingRight=false;
		message=WM_NULL;
		return;
	}
#endif
	if (TacticalActive == false) {
		return;
	}

	if (ScenarioActive == false && Debug_Map == false) {
		return;
	}

	if (GameActive == false) {
		return;
	}

	if (TacticalMap == NULL) {
		return;
	}

	if (MouseCursor == NULL) {
		return;
	}

#if defined(YR_X64_DX11)
	// WM_SIZE can be nested in DXGI, so release native capture here on
	// the next pointer message. A -> B -> A must cancel the old press too.
	const bool changed = (IsMouseDown || pressedBy == PressOwner::Planner) && message >= WM_MOUSEMOVE && message <= WM_MBUTTONDBLCLK &&
		!YR::Display::battleCapture.Accepts(pressedView);
	if (WindowPresentation::Cancels_Game_Pointer(message, wParam) || changed) {
		Inertia = 0;
		GameExtensions::Heading::CancelAim();
		if (GameExtensions::Heading::Forming()) GameExtensions::Heading::Cancel();
		if (IsDragOperation) Set_Default_Mouse(MOUSE_NORMAL, false);
		IsCoastScrollAllowed = IsDragOperation = false;
		if (IsMouseDown || pressedBy == PressOwner::Planner) Abort_Drag_Select();
		if (!changed || (message != WM_LBUTTONDOWN && message != WM_RBUTTONDOWN)) return;
	}
	if (message >= WM_MOUSEMOVE && message <= WM_MBUTTONDBLCLK && !YR::Display::battleCapture.InputReady())
		return;
	if (!IsMouseDown && pressedBy != PressOwner::Planner && (message == WM_LBUTTONDOWN || message == WM_RBUTTONDOWN || message == WM_LBUTTONDBLCLK))
		pressedView = YR::Display::battleCapture.Input();
#endif
	if (UserInputLocked != false && message != WM_CAPTURECHANGED) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		GameExtensions::Heading::CancelAim();
#endif
		return;
	}

	Cell cell;
	Coord coord;
	ObjectClass * object;
	bool fog;
	bool shadow;
	Point2D point;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (GameExtensions::Heading::Dragging()) {
		const auto p=MAKEPOINTS(lParam);
		if (message==WM_MOUSEMOVE) GameExtensions::Heading::MovePointer(p.x,p.y);
		else if (message==WM_LBUTTONUP) {
			const Point2D pos(p.x-TacticalRect.X,p.y-TacticalRect.Y);
			const bool picked=!GameExtensions::UIInput(0,p.x,p.y) &&
				Resolve_Point(pos,cell,coord,object,fog,shadow);
			GameExtensions::Heading::Release(picked ? cell : CELL_NONE);
			IsMouseDown=false;
			message=WM_NULL;
			if (GetCapture()==MainWindow) ReleaseCapture();
		}
		return;
	}
	if ((message==WM_LBUTTONDOWN || message==WM_LBUTTONDBLCLK) && !IsMouseDown && GameExtensions::Heading::WantsDrag()) {
		const auto p=MAKEPOINTS(lParam);
		const Point2D pos(p.x-TacticalRect.X,p.y-TacticalRect.Y);
		if (Resolve_Point(pos,cell,coord,object,fog,shadow)) {
			headingLeft=true;
			message=WM_NULL;
			GameExtensions::Heading::Press(cell,What_Action(cell,object,false),p.x,p.y);
			if (GameExtensions::Heading::Dragging()) {
				AresSW::ResetHover();
				IsMouseDown=true;
				SetCapture(MainWindow);
			}
			return;
		}
	}
	// This gesture never starts native capture. Consume only its matching
	// release so the planner cannot also select, connect or delete a node.
	static bool deploymentPress=false;
	if (message==WM_LBUTTONDOWN || message==WM_CAPTURECHANGED) deploymentPress=false;
	if (message==WM_LBUTTONUP && deploymentPress) {
		deploymentPress=false;
		return;
	}
	if (GameExtensions::Heading::Forming()) {
		if (message==WM_MOUSEMOVE) {
			const auto p=MAKEPOINTS(lParam);
			GameExtensions::Heading::MoveFormationPointer(p.x,p.y);
			return;
		}
		if (message==WM_CAPTURECHANGED && reinterpret_cast<HWND>(lParam)==MainWindow) return;
		if (message==WM_CAPTURECHANGED || message==WM_LBUTTONUP || message==WM_RBUTTONUP) {
			const auto p=MAKEPOINTS(lParam);
			const Point2D pos(p.x-TacticalRect.X,p.y-TacticalRect.Y);
			if (message==WM_CAPTURECHANGED || !Resolve_Point(pos,cell,coord,object,fog,shadow))
				GameExtensions::Heading::Cancel();
			else GameExtensions::Heading::EndFormation(cell,p.x,p.y);
#if defined(YR_X64_DX11)
			pressedBy = PressOwner::None;
#endif
			IsMouseDown=false;
			if (message!=WM_CAPTURECHANGED) ReleaseCapture();
		}
		return;
	}
	if ((message==WM_LBUTTONDOWN || message==WM_RBUTTONDOWN) &&
		(wParam&(MK_LBUTTON|MK_RBUTTON))==(MK_LBUTTON|MK_RBUTTON)) {
		const auto p=MAKEPOINTS(lParam);
		const Point2D pos(p.x-TacticalRect.X,p.y-TacticalRect.Y);
		if (Resolve_Point(pos,cell,coord,object,fog,shadow) && GameExtensions::Heading::BeginFormation(cell,p.x,p.y)) {
			if (IsDragOperation) Set_Default_Mouse(MOUSE_NORMAL,false);
			IsDragOperation=IsCoastScrollAllowed=false;
			BASECLASS::Abort_Drag_Select();
#if defined(YR_X64_DX11)
			if (pressedBy == PressOwner::Planner || pressedBy == PressOwner::Right)
				YR::Display::Cancel_Planning_Pointer();
			pressedBy = PressOwner::Formation;
#endif
			IsMouseDown=true;
			// The first button normally owns capture. Reacquiring it can
			// synchronously deliver WM_CAPTURECHANGED and cancel this line.
			if (GetCapture()!=MainWindow) SetCapture(MainWindow);
			return;
		}
	}
#endif
	switch (message) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		case WM_MOUSEMOVE:
			// A complete right drag can arrive between two simulation ticks.
			// Latch it here, including a return to the anchor before release.
			// Scroll_AI remains the only place that moves the camera.
			if (IsMouseDown && IsCoastScrollAllowed && !IsDragOperation && !IsRubberBand &&
				(wParam&(MK_LBUTTON|MK_RBUTTON))==MK_RBUTTON) {
				const auto p=MAKEPOINTS(lParam);
				if (BeyondCoastThreshold(RightPressPoint,{p.x-TacticalRect.X,p.y-TacticalRect.Y})) {
					IsDragOperation=true;
				}
			}
			break;
#endif
		case WM_LBUTTONDOWN: {
#if defined(YR_X64_DX11)
			if (IsMouseDown || pressedBy == PressOwner::Planner) break;
#endif
			POINTS pts = MAKEPOINTS(lParam);
			point.X = pts.x - TacticalRect.X;
			point.Y = pts.y - TacticalRect.Y;

#if defined(YR_X64_DX11)
			YR::Display::BattlePointRead read;
			if (read.Resolve(point, cell, coord, object, fog, shadow)) {
#else
			if (Resolve_Point(point, cell, coord, object, fog, shadow)) {
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (!IsMouseDown && Keyboard && Keyboard->Down(KN_D) && Planning_Active() &&
					!Map.IsRepairMode && !Map.IsSellMode && !Map.IsPowerMode && !Map.PlaceBeaconMode &&
					!Map.PendingObject && Map.IsTargettingMode==SUPER_NONE && GameExtensions::Units::ClickDeployment(cell)) {
					deploymentPress=true;
					return;
				}
#endif
#if defined(YR_X64_DX11)
				if (Planning_Left_Press(point)) {
					pressedBy = PressOwner::Planner;
					if (!YR::Display::battleCapture.Accepts(pressedView)) Abort_Drag_Select();
					break;
				}
				{
#else
				if (!Planning_Left_Press(point) && IsMouseDown == false) {
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#if defined(YR_X64_DX11)
					ActionType action;
					if (!read.Current() || !read.Action(object, true, action)) {
						Abort_Drag_Select();
						break;
					}
#else
					ActionType action = What_Action(cell, object, true);
#endif
					if (GameExtensions::MouseMode() == YR_MOUSE_RIGHT && Modern_Right_Click_Orders()
						&& action != ACTION_SELECT && action != ACTION_TOGGLE_SELECT) action = ACTION_NONE;
#if defined(YR_X64_DX11)
					if (!read.Current()) {
						Abort_Drag_Select();
						break;
					}
#endif
					Map.Mouse_Left_Up(cell, shadow, object, action);
#else
					Map.Mouse_Left_Up(cell, shadow, object, What_Action(cell, object, true));
#endif
#if defined(YR_X64_DX11)
					if (!YR::Display::battleCapture.Accepts(pressedView)) {
						Abort_Drag_Select();
						break;
					}
#endif
					Map.Mouse_Left_Press(point);
#if defined(YR_X64_DX11)
					pressedBy = PressOwner::Left;
					IsMouseDown = true;
					SetCapture(MainWindow);
#else
					SetCapture(MainWindow);
					IsMouseDown = true;
#endif
				}
			}
			break;
		}

		case WM_LBUTTONUP: {
			POINTS pts = MAKEPOINTS(lParam);
			point.X = pts.x - TacticalRect.X;
			point.Y = pts.y - TacticalRect.Y;

#if defined(YR_X64_DX11)
			// Ignore an unrelated release, including a press rejected over a
			// black border or HUD. A right drag owns no left planning action.
			if (pressedBy != PressOwner::Planner && pressedBy != PressOwner::Left) break;
			pressedBy = PressOwner::None;
			if (Planning_Left_Up(point)) {
				if (IsMouseDown) {
					BASECLASS::Abort_Drag_Select();
					IsMouseDown = false;
					if (GetCapture() == MainWindow) ReleaseCapture();
				}
				break;
			}
			if (IsMouseDown) {
#else
			if (!Planning_Left_Up(point) && IsMouseDown) {
#endif
#if defined(YR_X64_DX11)
				if (IsRubberBand) Map.Mouse_Left_Held(point);
				YR::Display::BattlePointRead read;
				if (!read.Resolve(point, cell, coord, object, fog, shadow)) {
					// Only a real captured box may finish over a panel. A
					// retired pick must never reach What_Action on CELL_NONE.
					if (IsRubberBand && YR::Display::battleCapture.Accepts(pressedView) &&
						!YR::Display::Battlefield_Contains(pts.x, pts.y)) {
						Map.Mouse_Left_Release(COORD_NONE, CELL_NONE, nullptr, ACTION_NONE);
					} else {
						Abort_Drag_Select();
						break;
					}
				} else
#endif
				{
#if !defined(YR_X64_DX11)
					Resolve_Point(point, cell, coord, object, fog, shadow);
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#if defined(YR_X64_DX11)
					ActionType action;
					if (!read.Action(object, false, action)) {
						Abort_Drag_Select();
						break;
					}
#else
					ActionType action = What_Action(cell, object, false);
#endif
					const auto* service = GameExtensions::MouseControl();
#if defined(YR_X64_DX11)
					const auto provider = service ? GameExtensions::ServiceRevision() : 0;
#endif
					const bool custom = service && service->mode(service->state) == YR_MOUSE_RIGHT;
					ObjectClass* clicked = object;
#if defined(YR_X64_DX11)
					if (service && (provider != GameExtensions::ServiceRevision() || !read.Current())) {
						Abort_Drag_Select();
						break;
					}
#endif
					if (custom && Modern_Right_Click_Orders() && action != ACTION_SELECT && action != ACTION_TOGGLE_SELECT
						&& (action != ACTION_NONE || CurrentObject.Count())) {
						const bool clear = GameExtensions::Client::Visual(YR_UI_CLEAR,1,1,action,CurrentObject.Count());
#if defined(YR_X64_DX11)
						if (!read.Current()) {
							Abort_Drag_Select();
							break;
						}
#endif
						if (clear) Unselect_All();
						action = ACTION_NONE;
						// Native ACTION_NONE would immediately reselect the cancelled target.
						object = nullptr;
					}
#if defined(YR_X64_DX11)
					if (custom && !read.Current()) {
						Abort_Drag_Select();
						break;
					}
#endif
					Map.Mouse_Left_Release(coord, cell, object, action);
#else
					Map.Mouse_Left_Release(coord, cell, object, What_Action(cell, object, false));
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#if defined(YR_X64_DX11)
					// Dispatch may have removed the unit or replaced the provider.
					if (custom && provider == GameExtensions::ServiceRevision() && read.Current() &&
						GameExtensions::MouseControl() == service) {
#else
					if (custom) {
#endif
						POINT pos{};
						int32_t range = -1;
						if (GetCursorPos(&pos) && service->release(service->state, pos.x, pos.y, GetTickCount(), GetDoubleClickTime(), &range)) {
#if defined(YR_X64_DX11)
							if (provider == GameExtensions::ServiceRevision() && read.Current())
#endif
								Select_Mobile_Type(clicked, range);
						}
					}
#endif
				}
				IsMouseDown = false;
				ReleaseCapture();
			}
			break;
		}

		case WM_RBUTTONDOWN: {
			POINTS pts = MAKEPOINTS(lParam);
#if defined(YR_X64_DX11)
			if (pressedBy == PressOwner::Planner || YR::Display::floatingRadar.Contains(pts.x, pts.y)) break;
#endif
			point.X = pts.x - TacticalRect.X;
			point.Y = pts.y - TacticalRect.Y;

#if !defined(YR_X64_DX11)
			Planning_Mouse_Down(point);
#endif
			if (IsMouseDown == false) {
				if (Resolve_Point(point, cell, coord, object, fog, shadow)) {
#if defined(YR_X64_DX11)
					Planning_Mouse_Down(point);
#endif
					Map.Mouse_Right_Press(point);
#if defined(YR_X64_DX11)
					if (!YR::Display::battleCapture.Accepts(pressedView)) {
						Abort_Drag_Select();
						break;
					}
					pressedBy = PressOwner::Right;
					IsMouseDown = true;
					SetCapture(MainWindow);
#else
					SetCapture(MainWindow);
					IsMouseDown = true;
#endif
				}
			}
			break;
		}

		case WM_RBUTTONUP: {
			POINTS pts = MAKEPOINTS(lParam);
#if defined(YR_X64_DX11)
			if (pressedBy != PressOwner::Right || !IsMouseDown) break;
			pressedBy = PressOwner::None;
#endif
			Point2D pos;
			pos.X = pts.x - TacticalRect.X;
			pos.Y = pts.y - TacticalRect.Y;

			FUN_0063AB00(pos);
			if (IsMouseDown) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				// Windows may coalesce the last motion into the release.
				if (IsCoastScrollAllowed && !IsDragOperation && BeyondCoastThreshold(RightPressPoint,pos))
					IsDragOperation=true;
				Map.Mouse_Right_Release(pos);
				IsCoastScrollAllowed=false;
#else
				Map.Mouse_Right_Release(point);
#endif
				BASECLASS::Abort_Drag_Select();
				IsMouseDown = false;
				ReleaseCapture();
			}
			break;
		}

		case WM_CAPTURECHANGED:
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (reinterpret_cast<HWND>(lParam) != MainWindow && IsMouseDown == true) {
#else
			if (((HWND &)lParam) != MainWindow && IsMouseDown == true) {
#endif
				Abort_Drag_Select();
			}
			break;
	}
}

static void Recenter_Scroll_Cursor(Point2D const & press)
{
	POINT pt{press.X + TacticalRect.X, press.Y + TacticalRect.Y};
#if defined(YR_X64_DX11)
	// RightPressPoint stays in the unzoomed interface. Reverse only the
	// client viewport transform when warping a captured drag back to it.
	RECT client{};
	if (!GetClientRect(MainWindow, &client)) return;
	const auto viewport = WindowPresentation::Fit_Viewport(
		{client.right, client.bottom}, {VisibleRect.Width, VisibleRect.Height});
	if (IsRectEmpty(&viewport)) return;
	pt.x = viewport.left + YR::Display::BattleCamera::Sample(pt.x, viewport.right - viewport.left, VisibleRect.Width);
	pt.y = viewport.top + YR::Display::BattleCamera::Sample(pt.y, viewport.bottom - viewport.top, VisibleRect.Height);
	if (ClientToScreen(MainWindow, &pt) && WindowPresentation::DesktopCursor::Owns_Input(MainWindow))
		SetCursorPos(pt.x, pt.y);
#else
	POINT origin = {0, 0};
	ClientToScreen(MainWindow, &origin);
	SetCursorPos(pt.x + origin.x, pt.y + origin.y);
#endif
}

// FUNCTION: GAMEMD 0x00693440
void ScrollClass::Scroll_Coast(Point2D const & point)
{
	if (!GameActive) {
		return;
	}

	if (!TacticalActive && !Debug_Map) {
		return;
	}

	if (!IsDragOperation) {
		if (abs(point.X - RightPressPoint.X) > GetSystemMetrics(SM_CXDRAG) * 2
		||	abs(point.Y - RightPressPoint.Y) > GetSystemMetrics(SM_CYDRAG) * 2) {
			IsDragOperation = true;
		}
	}

	if (IsDragOperation) {

		if (!IsCoastScrollAllowed) {
			if (IsRubberBand) {
				Mouse_Right_Release(Point2D(-1, -1));
			} else {
				IsCoastScrollAllowed = true;
			}
		}

		if (IsCoastScrollAllowed) {

			int posx = point.X - RightPressPoint.X;
			int posy = point.Y - RightPressPoint.Y;

#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
			static FacingType _facing[FACING_COUNT+1] = {
				FACING_NONE,
				FACING_NE,
				FACING_E,
				FACING_SE,
				FACING_S,
				FACING_SW,
				FACING_W,
				FACING_NW,
				FACING_COUNT
			};

			FacingType face = Facing_Between_Points(RightPressPoint, point);
			if (face != _facing[0]) {
				_facing[0] = face;
			}
#endif

			int distx;
			int disty;

			if (posx == 0) {
				if (RightPressPoint.X == 0) {
					posx = -1;
				} else if (RightPressPoint.X >= VideoModeWidth - 1) {
					posx = 1;
				}
			}
			if (posy == 0) {
				if (RightPressPoint.Y == 0) {
					posy = -1;
				} else if (RightPressPoint.Y >= VideoModeHeight) {
					posy = 1;
				}
			}

			if ((RightPressPoint.X < 10 && posx < 0) || (RightPressPoint.X > VideoModeWidth - 10 && posx > 0)) {
				if (posx < 0 && posx > -5) {
					posx = -5;
				}
				if (posx > 0 && posx < 5) {
					posx = 5;
				}
				posx *= 4;
			}
			if ((RightPressPoint.Y < 10 && posy < 0) || (RightPressPoint.Y > VideoModeHeight - 10 && posy > 0)) {
				if (posy < 0 && posy > -5) {
					posy = -5;
				}
				if (posy > 0 && posy < 5) {
					posy = 5;
				}
				posy *= 4;
			}

			switch (Options.Get_Scroll_Method()) {

				case 0:
					distx = abs(int((double)posx * (1.0 / (double)(Options.ScrollRate + 1))));
					disty = abs(int((double)posy * (1.0 / (double)(Options.ScrollRate + 1))));
					break;

				case 1:
					distx = abs(int((double)posx * (12.0 / (double)(Options.ScrollRate + 1))));
					disty = abs(int((double)posy * (12.0 / (double)(Options.ScrollRate + 1))));
					if (distx + disty > 0) {
						Recenter_Scroll_Cursor(RightPressPoint);
					}
					break;

				case 2:
					posx = -posx;
					posy = -posy;
					distx = abs(int((double)posx * (12.0 / (double)(Options.ScrollRate + 1))));
					disty = abs(int((double)posy * (12.0 / (double)(Options.ScrollRate + 1))));
					if (distx + disty > 0) {
						Recenter_Scroll_Cursor(RightPressPoint);
					}
					break;
			}

			// Only during a captured drag. Four non-moving probes distinguish
			// the interior, every edge and every corner even after recentering.
			int index = 0;
			for (int direction = FACING_FIRST; direction < FACING_COUNT; direction += FACING_90) {
				int dist = 1;
				if (!Map.Scroll_Map((FacingType)direction, dist, false)) {
					index |= 1 << (direction / 2);
				}
			}

			if (posx > 0) {
				Map.Scroll_Map(FACING_E, distx, true);
			} else if (posx < 0) {
				Map.Scroll_Map(FACING_W, distx, true);
			}
			if (posy > 0) {
				Map.Scroll_Map(FACING_S, disty, true);
			} else if (posy < 0) {
				Map.Scroll_Map(FACING_N, disty, true);
			}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			Set_Default_Mouse(GameInput::CoastCursor(index), false);
#else
			MouseType const MOUSE_SCROLL_COASTING = (MouseType)61;
			MouseType const MOUSE_SCROLL_COASTING_N = (MouseType)62;
			MouseType const MOUSE_SCROLL_COASTING_NE = (MouseType)63;
			MouseType const MOUSE_SCROLL_COASTING_E = (MouseType)64;
			MouseType const MOUSE_SCROLL_COASTING_SE = (MouseType)65;
			MouseType const MOUSE_SCROLL_COASTING_S = (MouseType)66;
			MouseType const MOUSE_SCROLL_COASTING_SW = (MouseType)67;
			MouseType const MOUSE_SCROLL_COASTING_W = (MouseType)68;
			MouseType const MOUSE_SCROLL_COASTING_NW = (MouseType)69;

			static MouseType _mouse[FACING_COUNT*2] = {
				MOUSE_SCROLL_COASTING,
				MOUSE_SCROLL_COASTING_N,
				MOUSE_SCROLL_COASTING_E,
				MOUSE_SCROLL_COASTING_NE,
				MOUSE_SCROLL_COASTING_S,
				MOUSE_SCROLL_COASTING,
				MOUSE_SCROLL_COASTING_SE,
				MOUSE_SCROLL_COASTING,
				MOUSE_SCROLL_COASTING_W,
				MOUSE_SCROLL_COASTING_NW,
				MOUSE_SCROLL_COASTING,
				MOUSE_SCROLL_COASTING,
				MOUSE_SCROLL_COASTING_SW,
				MOUSE_SCROLL_COASTING,
				MOUSE_SCROLL_COASTING,
				MOUSE_SCROLL_COASTING
			};

			Set_Default_Mouse(_mouse[index], true);
#endif
		}
	}
}

// FUNCTION: GAMEMD 0x00693840
void ScrollClass::Mouse_Right_Release(Point2D const & point)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (GameExtensions::MouseMode() == YR_MOUSE_RIGHT && Map.Is_Coasting_Cursor()) IsDragOperation = true;
#endif
	if (IsDragOperation) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		Set_Default_Mouse(MOUSE_NORMAL, false);
		IsCoastScrollAllowed = false;
#else
		Set_Default_Mouse(MOUSE_NORMAL, Map.IsSmall);
#endif
		IsDragOperation = false;
		return;
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!IsRubberBand && Modern_Right_Click_Orders() && CurrentObject.Count() > 0) {
		Cell cell;
		Coord coord;
		ObjectClass * object = NULL;
		bool fog = false;
		bool shadow = false;
#if defined(YR_X64_DX11)
		YR::Display::BattlePointRead read;
		if (read.Resolve(point, cell, coord, object, fog, shadow)) {
			const bool custom = GameExtensions::MouseMode() == YR_MOUSE_RIGHT;
			if (!read.Current()) return;
			ActionType action;
			if (custom) {
				if (read.Action(object, false, action)) Map.Mouse_Left_Release(coord, cell, object, action);
				return;
			}
			if (object && ScenarioActive && GameActive && !Debug_Map) {
				const bool hidden = object->Visual_Character() == VISUAL_HIDDEN;
				if (!read.Current()) return;
				if (hidden) object = nullptr;
			}
			if (!object) {
				// Native visual policy can intentionally target the ground.
				action = What_Action(cell, nullptr, false);
				if (!read.Current()) return;
			} else if (!read.Action(object, false, action)) return;
#else
		if (Resolve_Point(point, cell, coord, object, fog, shadow)) {
			if (GameExtensions::MouseMode() == YR_MOUSE_RIGHT) {
				// Reuse native action dispatch, outside the left-button gesture tracker.
				Map.Mouse_Left_Release(coord, cell, object, What_Action(cell, object, false));
				return;
			}
			if (object && ScenarioActive && GameActive && !Debug_Map
				&& object->Visual_Character() == VISUAL_HIDDEN) {
				object = NULL;
			}
			ActionType action = What_Action(cell, object, false);
#endif
			if (action != ACTION_NONE && action != ACTION_SELECT && action != ACTION_TOGGLE_SELECT
				&& action != ACTION_SELECT_BEACON && action != ACTION_SELECT_NODE) {
				if (Planning_Active()) {
					bool valid = Is_Planning_Selection_Valid();
					bool available = Planning_Can_Add();
					if (!valid || !available) {
						FUN_00731CF0();
						return;
					}
				}
#if defined(YR_X64_DX11)
				if (!read.Current()) return;
#endif
				Active_Click(object, cell, action);
				TechnoClass::Reset_Action_Line_Timer();
				FUN_00731CF0();
				return;
			}
		}
		return;
	}
#endif
	BASECLASS::Mouse_Right_Release(point);
}

// FUNCTION: GAMEMD 0x00693880
void ScrollClass::Mouse_Right_Press(Point2D const & point)
{
	if (!UserInputLocked) {
		BASECLASS::Mouse_Right_Press(point);
		RightPressPoint = point;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		IsCoastScrollAllowed=!IsRubberBand;
#endif
		IsDragOperation = false;
		Show_Mouse();
	}
}

// FUNCTION: GAMEMD 0x006938C0
void ScrollClass::Abort_Drag_Select(void)
{
#if defined(YR_X64_DX11)
	const bool hadCapture = IsMouseDown;
	pressedBy = PressOwner::None;
	YR::Display::Cancel_Planning_Pointer();
	// Already-issued formations can still have orders waiting for the
	// next event budget. Aborting another gesture must not drop that tail.
	// An interrupted drag has no confirmed endpoint. The normal button-up
	// path alone can issue a directional order. Leave two-click aiming intact.
	if (GameExtensions::Heading::Forming() || GameExtensions::Heading::Dragging())
		GameExtensions::Heading::Cancel();
	GameExtensions::Placing::ResetDrag(false);
#endif
	BASECLASS::Abort_Drag_Select();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (IsDragOperation && MouseCursor) Set_Default_Mouse(MOUSE_NORMAL, false);
	IsDragOperation = IsCoastScrollAllowed = false;
#endif
	IsMouseDown = false;
#if defined(YR_X64_DX11)
	// Planner presses do not take capture. An overlay may own the HWND now.
	if (!hadCapture) return;
#endif
	HWND hwnd = GetCapture();
	if (hwnd == MainWindow) {
		ReleaseCapture();
	}
}

// SYNTHETIC: GAMEMD 0x006938F0
// ??_GScrollClass@@UAEPAXI@Z
