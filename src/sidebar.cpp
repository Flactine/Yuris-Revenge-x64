// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#include "always.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/extensions/phase3_rules.h"
#include "game/extensions/rule_views.h"
#include "game/extensions/yrpp_a.h"
#include "game/extensions/yrpp_b2_advice.inc"
#include "game/extensions/yrpp_b2_cameo.inc"
#include "game/extensions/placing.h"
#include "game/extensions/placement_forms.h"
#include "game/extensions/yrpp_b2_followup_access.h"
#include "game/extensions/client_site.h"
#include "cell.h"
#include "game/production_admission.h"
#include "game/extensions/line_placement.h"
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/extensions/extension_ui.h"
#include "game/extensions/observer_sidebar.h"
#include "game/extensions/heading.h"
#include "game/extensions/yard_ui.h"
#include "game/extensions/rules_session.h"
#include "game/extensions/site.h"
#include "game/production_index.h"
#include "game/extensions/core_delivery.h"
#include "game/extensions/production_lines.h"
#include "game/extensions/airport.h"
#include "game/extensions/line_sidebar.h"
#include <algorithm>
#include "game/extensions/tooltip_ui.h"
#include "game/extensions/sw_sidebar.h"
#include "game/extensions/cameo_order.h"
#include "game/extensions/collection_ui.h"
#include "bsurface.h"
#include "game/extensions/service_lookup.h"
#include "game/hud_input.h"
#include <unordered_map>
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/extensions/extension_sidebar.h"
#endif
#if defined(YR_X64_DX11)
#include "game/battlefield_camera.h"
#include "game/sidebar_modules.h"
#include "display/battle_presentation.h"
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/ares_ui.h"
#include "game/extensions/cameo_fallback.h"
#include "game/sidebar_scale.h"
#if defined(YR_X64_DX11)
#include "game/ui_tutorial.h"
#include "game/ui_tutorial_layout.h"
#endif
#endif
#include "ftimer.h"
#include "rect.h"
#include "geometry.h"
#include "sidebar.h"
#include "_bench.h"
#include "_convert.h"
#include "_map.h"
#include "_mixfile.h"
#include "_rtti.h"
#include "_rules.h"
#include "_surface.h"
#include "_tooltip.h"
#include "bench.h"
#include "building.h"
#include "cctooltip.h"
#include "conquer.h"
#include "convert.h"
#include "data.h"
#include "dialog.h"
#include "draw.h"
#if defined(YR_X64_DX11)
#include "game/gpu_panel.h"
#include "game/gpu_sprite_batch.h"
#include "display/game_movie.h"
#endif
#include "dsurface.h"
#include "event.h"
#include "factory.h"
#include "font.h"
#include "globals.h"
#include "goptions.h"
#include "house.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/spawn.h"
#include "game/spawn_playback.h"
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "unittype.h"
#include "infatype.h"
#include "airctype.h"
#endif
#include "houstype.h"
#include "incdec.h"
#include "language\language.h"
#include "map.h"
#include "mixfile.h"
#include "movie.h"
#include "palette.h"
#include "queue.h"
#include "rect.h"
#include "_rect.h"
#include "rules.h"
#include "scenario.h"
#include "session.h"
#include "scheme.h"
#include "shapeset.h"
#include "smartptr.h"
#include "cast.h"
#undef LoadString
#include "stringtable.h"
#include "super.h"
#include "suprtype.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/ares_sw.h"
#include "game/engine_production.h"
#include "game/common_counts.h"
#include "game/cameo_statistics.h"
extern RGBClass DAT_00B0FA1C;
#include "game/common_presentation.h"
#include "game/common_draw.h"
#endif
#include "surface.h"
#include "voc.h"
#include "vox.h"
#include "wolapi/wolapi.h"
#include "bench.hh"
#include "color.hh"
#include <cmath>

bool SidebarClass::IsToBlitSidebar;

// SYNTHETIC: GAMEMD 0x006A4A00 SYMBOL
// _$E2
// SYNTHETIC: GAMEMD 0x006A4A20 SYMBOL
// _$E5
// SYNTHETIC: GAMEMD 0x006A4A50 SYMBOL
// _$E8
// SYNTHETIC: GAMEMD 0x006A4A70 SYMBOL
// _$E11
// SYNTHETIC: GAMEMD 0x006A4A90 SYMBOL
// _$E14
// SYNTHETIC: GAMEMD 0x006A4AB0 SYMBOL
// _$E17
// SYNTHETIC: GAMEMD 0x006A4AD0 SYMBOL
// _$E20
// SYNTHETIC: GAMEMD 0x006A4AF0 SYMBOL
// _$E23
// SYNTHETIC: GAMEMD 0x006A4B30 SYMBOL
// _$E26
// SYNTHETIC: GAMEMD 0x006A4B60 SYMBOL
// _$E29
// SYNTHETIC: GAMEMD 0x006A4B90 SYMBOL
// _$E32
// SYNTHETIC: GAMEMD 0x006A4BC0 SYMBOL
// _$E35
// SYNTHETIC: GAMEMD 0x006A4BD0 SYMBOL
// _$E38
// SYNTHETIC: GAMEMD 0x006A4BF0 SYMBOL
// _$E41

// SYNTHETIC: GAMEMD 0x006A4C10 SYMBOL
// _$E168
// SYNTHETIC: GAMEMD 0x006A4C40 SYMBOL
// _$E165
SidebarClass::SBGadgetClass SidebarClass::Background;

// FUNCTION: GAMEMD 0x006A4E40
SidebarClass::SBGadgetClass::SBGadgetClass(void) :
	GadgetClass(0, 0, 1, 1, LEFTUP)
{
}

// SYNTHETIC: GAMEMD 0x006A4C60 SYMBOL
// _$E174
// SYNTHETIC: GAMEMD 0x006A4C80 SYMBOL
// _$E171
ShapeButtonClass SidebarClass::Power;
// SYNTHETIC: GAMEMD 0x006A4CA0 SYMBOL
// _$E179
// SYNTHETIC: GAMEMD 0x006A4CC0 SYMBOL
// _$E177
ShapeButtonClass SidebarClass::Repair;
// SYNTHETIC: GAMEMD 0x006A4CE0 SYMBOL
// _$E184
// SYNTHETIC: GAMEMD 0x006A4D10 SYMBOL
// _$E182
ShapeButtonClass SidebarClass::TabButtons[4];
// SYNTHETIC: GAMEMD 0x006A4D40 SYMBOL
// _$E189
// SYNTHETIC: GAMEMD 0x006A4D60 SYMBOL
// _$E187
ShapeButtonClass SidebarClass::Upgrade;
// SYNTHETIC: GAMEMD 0x006A4D80 SYMBOL
// _$E194
// SYNTHETIC: GAMEMD 0x006A4DA0 SYMBOL
// _$E192
ShapeButtonClass SidebarClass::Waypoint;

// SYNTHETIC: GAMEMD 0x006A4DC0 SYMBOL
// _$E199
// SYNTHETIC: GAMEMD 0x006A4E10 SYMBOL
// _$E197
SidebarClass::StripClass::SelectClass SidebarClass::StripClass::SelectButton[SidebarClass::StripClass::SELECT_BUTTONS];

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
namespace GameExtensions::LineSidebar {
namespace {
constexpr int infantry = 2, vehicles = 3;
int selected = -1, priorTab = 0, priorTop[SidebarClass::STRIPS]{};
StripView views[SidebarClass::STRIPS];
bool mapped{}, selectionOnly{};
}
bool Filtered() { return selected != -1; }
int Visible(int tab, int count) {
	return unsigned(tab) < SidebarClass::STRIPS ? views[tab].Visible(count) : 0;
}
int Source(int tab, int index, int count) {
	return unsigned(tab) < SidebarClass::STRIPS ? views[tab].Source(index,count) : count;
}
static int Selection() {
	return PlayerPtr && RulesActive() ? Lines::SelectionKey(*PlayerPtr) : -1;
}
static bool Routed(const TechnoTypeClass* product) {
	if (!product || !PlayerPtr || !RulesActive()) return false;
	const auto kind = product->Fetch_RTTI();
	if (kind != RTTI_INFANTRYTYPE && kind != RTTI_UNITTYPE && kind != RTTI_AIRCRAFTTYPE && kind != RTTI_BUILDINGTYPE) return false;
	return Lines::Available(*PlayerPtr,*product) || Lines::Count(*PlayerPtr,*product) > 0;
}
static bool NativeReady(const TechnoTypeClass& product, FactoryClass* factory) {
	return !Filtered() && factory && product.Fetch_RTTI()==RTTI_BUILDINGTYPE &&
		factory->Has_Completed() && !Core::AwaitingExit(*factory) && factory->Is_Currently_Producing(&product);
}
static bool Click(const TechnoTypeClass& product, FactoryClass* native, bool right, bool shift) {
	// This path is restricted to unrecorded offline games. Bind to the
	// current selection now, before an ordinary event could change targets.
	// A card can become ineligible before the next repaint. A targeted
	// order must never escape to the ordinary house queue in that gap.
	if (!Routed(&product)) return Filtered();
	if (!right && NativeReady(product,native)) return false;
	auto* active = Lines::Current(*PlayerPtr,product);
	if (!right && active && Core::AwaitingExit(*active)) return true;
	if (!right && product.Fetch_RTTI()==RTTI_BUILDINGTYPE && active &&
		Site::Prompt(active,product.Fetch_Heap_ID())) return true;
	if (!right && product.Fetch_RTTI() == RTTI_BUILDINGTYPE && active && active->Has_Completed()) {
        auto* object = active->Get_Object();
        if (object) {
            const auto placement = Lines::ReadyBuilding(*PlayerPtr, object->Fetch_ID());
            if (placement.producer && placement.producer->Fetch_RTTI() == RTTI_BUILDING && placement.factory == active && object->Fetch_RTTI() == RTTI_BUILDING) {
                PlayerPtr->Manual_Place(static_cast<BuildingClass*>(placement.producer), static_cast<BuildingClass*>(object));
                return true;
            }
        }
        VoxClass::Play("EVA_UnableToComply", -1, -1);
        return true;
    }
    const bool pause = right && active && !active->Is_Suspended() && !active->Has_Completed();
	const auto action = !right ? Lines::Action::Order : pause ? Lines::Action::Pause : Lines::Action::Cancel;
	const int batch = shift && !right ? 5 : 1;
	int accepted = 0;
	for (; accepted < batch; ++accepted) {
		const int result = Lines::Command(*PlayerPtr,product,action,shift && right);
		if (result < 0 && !accepted) return Filtered();
		if (result < 1) break;
	}
	if (accepted) {
		VocClass::PlayGlobal(Rule->GUIBuildSound, 1.0f, 0x2000, NULL);
		const bool troop = product.Fetch_RTTI() == RTTI_INFANTRYTYPE;
		const char* begin = troop ? "EVA_Training" : "EVA_Building";
		VoxClass::Play(!right ? begin : pause ? "EVA_OnHold" : "EVA_Canceled", -1, -1);
		if (product.Fetch_RTTI() == RTTI_BUILDINGTYPE) {
			if (!right) Site::Prompt(Lines::Current(*PlayerPtr,product),product.Fetch_Heap_ID());
			Map.RepaintSidebar(0);
			Map.RepaintSidebar(1);
		}
        else Map.RepaintSidebar(troop ? infantry : vehicles);
	} else if (!right) VoxClass::Play("EVA_UnableToComply", -1, -1);
	return true;
}
}
namespace LineUI = GameExtensions::LineSidebar;
#endif

// FUNCTION: GAMEMD 0x006A4E60
SidebarClass::SidebarClass(void) :
	BASECLASS(),
	ActiveTabIndex(0),
	unknown_53A0(0),
	IsCameoText(false),
	IsSidebarActive(false),
	IsToRedraw(true),
	IsToRedrawCredits(false),
	IsRepairActive(false),
	unknown_bool_5515(false)
{
	for (int index = 0; index < STRIPS; index++) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		Column[index].~StripClass();
#endif
		new (&Column[index]) StripClass(InitClass());
	}
}

// FUNCTION: GAMEMD 0x006A4F20
SidebarClass::SidebarClass(NoInitClass const & x) :
	BASECLASS(x)
{
}

// FUNCTION: GAMEMD 0x006A4FF0
void SidebarClass::Toggle_Cameo_Text(bool state)
{
}


struct FileSystem {
	static void const * LoadFile(char const * name, bool flag);
	static void const * DARKEN_SHP;
	static void * GCLOCK2_SHP;
	static void * __fastcall LoadWholeFileEx(char const * name, bool & allocated);
};

// FUNCTION: GAMEMD 0x006A5000
void SidebarClass::One_Time(void)
{
	BASECLASS::One_Time();

	for (int index = 0; index < STRIPS; index++) {
		Column[index].One_Time(index);
	}
}

// FUNCTION: GAMEMD 0x006A5030
void SidebarClass::Init_Clear(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	LineUI::selected = -1;
	LineUI::mapped = false;
	for (auto& view : LineUI::views) view.Reset();
#endif
#if defined(YR_X64_DX11)
	YR::Display::quickBar = {};
	YR::Display::vehiclePages = {};
#endif
	BASECLASS::Init_Clear();

	IsToRedraw = true;
	unknown_bool_5515 = false;
	IsRepairActive = false;

	for (int index = 0; index < STRIPS; index++) {
		Column[index].Init_Clear();
	}

	ActiveTabIndex = 0;
	unknown_53A0 = 0;
	Activate(false);
}

int DAT_00B0B4E0;
int DAT_00B0B4E4;
int DAT_00B0B4EC;
int DAT_00B0B4F0;
int DAT_00B0B4F8;
int DAT_00B0B4FC;
int DAT_00B0B500;

// FUNCTION: GAMEMD 0x006A5090
void SidebarClass::FUN_006A5090(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	int side = AresUI::Style(Scen->PlayerSideIndex);
#else
	int side = Scen->PlayerSideIndex;
#endif

	if (side == 0) {
		int y = SidebarRect.Y;
		DAT_00B0B4E4 = 0x40;
		DAT_00B0B4F0 = 0x1d;
		DAT_00B0B4FC = 0x3f;
		int repair_y = y + 8;
		DAT_00B0B4E0 = repair_y;
		int tabs_y = DAT_00B0B4E0 + 0x1f;
		DAT_00B0B4EC = tabs_y;
		int cameos_y = DAT_00B0B4EC + 0x1e;
		DAT_00B0B4F8 = cameos_y;
	} else {
		int y;
		if (side == 1) {
			y = SidebarRect.Y + 7;
		} else {
			y = SidebarRect.Y + 7;
		}
		DAT_00B0B4E0 = y;
		int tabs_y = y + 0x20;
		DAT_00B0B4EC = tabs_y;
		DAT_00B0B4E4 = 0x34;
		DAT_00B0B4F0 = 0x20;
		int cameos_y = DAT_00B0B4EC + 0x1e;
		DAT_00B0B4F8 = cameos_y;
		DAT_00B0B4FC = 0x40;
	}
}

namespace Unsorted { }
extern HouseClass * DAT_00AC1198;

static bool Observer_Sidebar()
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// A replay viewer has no additional house. Keep the recorded roster intact.
	if ((Session.MultiplayerObserver || YR::Spawn::Replay::Spectating()) && Session.Type == GAME_SKIRMISH) return true;
	if (PlayerPtr != DAT_00AC1198 && GameExtensions::ObserverCards::RosterObserver()) return true;
#endif
	return PlayerPtr == DAT_00AC1198;
}

int DAT_00B0B4DC;
int DAT_00B0B4E8;
int DAT_00B0B4F4;
int DAT_00B0B504;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
// A larger cameo grid shrinks cells inside the sidebar's original width.
// Each cell keeps its native drawing in a small surface and is copied scaled.
static DSurface * Sidebar_GridCell = nullptr;
static DSurface * Sidebar_GridFrame = nullptr;
static DSurface * Sidebar_GridLeft = nullptr;
static DSurface * Sidebar_GridRight = nullptr;
static bool Sidebar_GridFailed = false;
static bool Sidebar_GridFrameReady = false;
static int Sidebar_CameoTooltips = 0;
static int Sidebar_GridColumns = 2;
static DSurface * Sidebar_GridScreen = nullptr;
static int Sidebar_GridScreenRows = -1;
static int Sidebar_GridScreenColumns = 0;
static int Sidebar_GridScreenScale = 0;
static int Sidebar_GridScreenBase = 0;
static int Sidebar_GridScreenArt = 0;
static int Sidebar_GridArtVersion = 0;
static bool Sidebar_GridScreenActive = false;
extern RGBClass DAT_00B0FA1C;

static bool Sidebar_Grid_Temps(void)
{
	if (Sidebar_GridFailed) return false;
	if (!Sidebar_GridCell) Sidebar_GridCell = DSurface::Create_Memory_Surface(64, 50);
	if (!Sidebar_GridFrame) Sidebar_GridFrame = DSurface::Create_Memory_Surface(64, 50);
	if (!Sidebar_GridLeft) Sidebar_GridLeft = DSurface::Create_Memory_Surface(22, 50);
	if (!Sidebar_GridRight) Sidebar_GridRight = DSurface::Create_Memory_Surface(20, 50);
	if (!Sidebar_GridCell || !Sidebar_GridFrame || !Sidebar_GridLeft || !Sidebar_GridRight) {
		Sidebar_GridFailed = true;
		return false;
	}
	return true;
}

static int Sidebar_Grid_Resolve_Columns(void)
{
	const auto& layout = GameExtensions::Yard::Layout();
	const int columns = layout.enabled && !layout.overlay ? layout.columns : YR::Display::Sidebar_Columns_Configured();
	if (columns == YR::Display::SidebarColumnsMin) return 2;
	if (Debug_Map || (PlayerPtr != nullptr && Observer_Sidebar())) return 2;
	if (!Sidebar_Grid_Temps()) return 2;
	return columns;
}

static int Sidebar_Grid_Columns(void)
{
	return Sidebar_GridColumns;
}

static int Sidebar_Grid_Row_Height(void)
{
	return YR::Display::Sidebar_Grid_Row_Height(Sidebar_Grid_Columns());
}

static bool Sidebar_Grid_Scaled(void)
{
	return Sidebar_Grid_Columns() != YR::Display::SidebarColumnsMin;
}

static int Sidebar_Grid_Frame_Width(void)
{
	return DAT_00B0B4FC;
}

static int Sidebar_Visible_Rows(void)
{
	int side = AresUI::Style(Scen->PlayerSideIndex);
	int reserved = side == 0 ? 0x1a : 0x12;
	const int columns = Sidebar_Grid_Columns();
	const int rowHeight = Sidebar_Grid_Row_Height();
	int rows = (SidebarRect.Y - DAT_00B0B4F8 - reserved + SidebarRect.Height - 7) / rowHeight;
	// Keep one more row of button slots for the scrolling row.
	const int capacity = SidebarClass::StripClass::SELECT_STRIDE / columns - 1;
	if (rows > capacity) rows = capacity;
	if (rows < 0) rows = 0;
	return rows;
}

static int Sidebar_Cameo_Width(int column)
{
	return YR::Display::Sidebar_Cameo_Width(DAT_00B0B4FC, Sidebar_Grid_Columns(), column);
}

static int Sidebar_Cameo_Height(void)
{
	return YR::Display::Sidebar_Cameo_Height(DAT_00B0B500);
}

static void Sidebar_Grid_Reset_Frame(void)
{
	Sidebar_GridFrameReady = false;
	++Sidebar_GridArtVersion;
}

static void Sidebar_Grid_Ensure_Frame(void)
{
	if (Sidebar_GridFrameReady) return;
	if (!Sidebar_GridFrame || !SidebarClass::SidebarMiddleShape || !SidebarDrawer) return;
	Sidebar_GridFrame->Fill(0);
	Draw_Shape(*Sidebar_GridFrame, *GameExtensions::Yard::PanelPalette(), GameExtensions::Yard::PanelShape(SidebarClass::SidebarMiddleShape), 0,
		Point2D(-22, 0), Rect(0, 0, DAT_00B0B4FC, 50), SHAPE_WIN_REL);
	Sidebar_GridFrameReady = true;
}

static void Sidebar_Grid_Prepare_Edges(void)
{
	if (!Sidebar_GridLeft || !Sidebar_GridRight || !SidebarClass::SidebarMiddleShape || !SidebarDrawer) return;
	const int rightX = 22 + 2 * DAT_00B0B4FC;
	const int rightWidth = YR::Display::SidebarDesignWidth - rightX;
	Sidebar_GridLeft->Fill(0);
	Draw_Shape(*Sidebar_GridLeft, *GameExtensions::Yard::PanelPalette(), GameExtensions::Yard::PanelShape(SidebarClass::SidebarMiddleShape), 0,
		Point2D(0, 0), Rect(0, 0, 22, 50), SHAPE_WIN_REL);
	Sidebar_GridRight->Fill(0);
	Draw_Shape(*Sidebar_GridRight, *GameExtensions::Yard::PanelPalette(), GameExtensions::Yard::PanelShape(SidebarClass::SidebarMiddleShape), 0,
		Point2D(-rightX, 0), Rect(0, 0, rightWidth, 50), SHAPE_WIN_REL);
}

static bool Sidebar_Grid_Screen_Active(void)
{
	if (!Sidebar_GridScreenActive || !Sidebar_GridScreen) return false;
	return Sidebar_GridScreenColumns == Sidebar_Grid_Columns()
		&& Sidebar_GridScreenScale == YR::Display::Sidebar_Scale_Percent()
		&& Sidebar_GridScreenBase == DAT_00B0B4FC;
}

static void Sidebar_Grid_Ensure_Screen(int rows)
{
	const int columns = Sidebar_Grid_Columns();
	const int scale = YR::Display::Sidebar_Scale_Percent();
	const bool wanted = columns != YR::Display::SidebarColumnsMin && !YR::Display::Sidebar_Scale_Native()
		&& DAT_00B0B4FC > 0 && DAT_00B0B4F8 > 0 && rows > 0;
	if (!wanted) {
		Sidebar_GridScreenActive = false;
		Sidebar_GridScreenRows = -1;
		return;
	}
	const int originX = YR::Display::Sidebar_To_Screen(22);
	const int originY = YR::Display::Sidebar_To_Screen(DAT_00B0B4F8);
	const int width = YR::Display::Sidebar_To_Screen(22 + 2 * DAT_00B0B4FC) - originX;
	const int height = YR::Display::Sidebar_To_Screen(DAT_00B0B4F8 + rows * DAT_00B0B500) - originY;
	if (width <= 0 || height <= 0) {
		Sidebar_GridScreenActive = false;
		Sidebar_GridScreenRows = -1;
		return;
	}
	bool recreate = false;
	if (!Sidebar_GridScreen || Sidebar_GridScreen->Get_Width() != width
		|| Sidebar_GridScreen->Get_Height() != height) {
		delete Sidebar_GridScreen;
		Sidebar_GridScreen = DSurface::Create_Memory_Surface(width, height);
		recreate = true;
	}
	if (!Sidebar_GridScreen) {
		Sidebar_GridScreenActive = false;
		Sidebar_GridScreenRows = -1;
		return;
	}
	const bool refill = recreate || Sidebar_GridScreenRows != rows
		|| Sidebar_GridScreenColumns != columns || Sidebar_GridScreenScale != scale
		|| Sidebar_GridScreenBase != DAT_00B0B4FC || Sidebar_GridScreenArt != Sidebar_GridArtVersion;
	Sidebar_GridScreenRows = rows;
	Sidebar_GridScreenColumns = columns;
	Sidebar_GridScreenScale = scale;
	Sidebar_GridScreenBase = DAT_00B0B4FC;
	Sidebar_GridScreenArt = Sidebar_GridArtVersion;
	Sidebar_GridScreenActive = true;
	if (refill) Map.IsForceCompleteRedraw = true;
}

static void Sidebar_Grid_Update_Cell(int row, int column, Surface & source, bool hover)
{
	if (!Sidebar_Grid_Screen_Active() || row < 0 || row >= Sidebar_GridScreenRows) return;
	const int originX = YR::Display::Sidebar_To_Screen(22);
	const int originY = YR::Display::Sidebar_To_Screen(DAT_00B0B4F8);
	const int cellLeft = YR::Display::Sidebar_To_Screen(22 + SidebarClass::Cameos_Width(column)) - originX;
	const int cellRight = YR::Display::Sidebar_To_Screen(22 + SidebarClass::Cameos_Width(column + 1)) - originX;
	const int cellTop = YR::Display::Sidebar_To_Screen(DAT_00B0B4F8 + row * DAT_00B0B500) - originY;
	const int cellBottom = YR::Display::Sidebar_To_Screen(DAT_00B0B4F8 + (row + 1) * DAT_00B0B500) - originY;
	if (cellLeft < 0 || cellTop < 0 || cellRight > Sidebar_GridScreen->Get_Width()
		|| cellBottom > Sidebar_GridScreen->Get_Height()) return;
	if (cellRight <= cellLeft || cellBottom <= cellTop) return;
	const Rect cell(cellLeft, cellTop, cellRight - cellLeft, cellBottom - cellTop);
	Sidebar_GridScreen->Blit_From(cell, source, Rect(0, 0, Sidebar_Grid_Frame_Width(), 50), false, true);
	if (hover) {
		const int cameoWidth = YR::Display::Sidebar_Cameo_Width_In_Cell(cell.Width, Sidebar_Grid_Frame_Width());
		const int top = (cell.Height + 49) / 50;
		const int bottom = (49 * cell.Height + 49) / 50;
		Rect box(cell.X, cell.Y + top, cameoWidth, bottom - top);
		RGBClass color = DAT_00B0FA1C;
		int pixel = DSurface::Build_Hicolor_Pixel(color.Get_Red(), color.Get_Green(), color.Get_Blue());
		Sidebar_GridScreen->Draw_Rect(Sidebar_GridScreen->Get_Rect(), box, pixel);
	}
}

static void Sidebar_Grid_Blit_Overlay(int left, int top, Rect const & blitted)
{
	if (!Sidebar_Grid_Screen_Active() || !VisibleSurface) return;
	const int originX = left + YR::Display::Sidebar_To_Screen(22);
	const int originY = top + YR::Display::Sidebar_To_Screen(DAT_00B0B4F8);
	const Rect grid(originX, originY, Sidebar_GridScreen->Get_Width(), Sidebar_GridScreen->Get_Height());
	Rect region = Intersect(blitted, grid);
	region = Intersect(region, VisibleSurface->Get_Rect());
	if (!region.Is_Valid()) return;
	const auto copy = [&](Rect const & rect) {
		if (!rect.Is_Valid()) return;
		VisibleSurface->Blit_From(rect, *Sidebar_GridScreen,
			Rect(rect.X - originX, rect.Y - originY, rect.Width, rect.Height), false, true);
	};
	const auto & box = YR::Display::sidebarTooltipBox;
	Rect cut;
	if (box.Valid) {
		const int x0 = left + YR::Display::Sidebar_To_Screen(box.X);
		const int y0 = top + YR::Display::Sidebar_To_Screen(box.Y);
		const int x1 = left + YR::Display::Sidebar_To_Screen(box.X + box.Width);
		const int y1 = top + YR::Display::Sidebar_To_Screen(box.Y + box.Height);
		cut = Intersect(region, Rect(x0, y0, x1 - x0, y1 - y0));
	}
	if (cut.Is_Valid()) {
		copy(Rect(region.X, region.Y, region.Width, cut.Y - region.Y));
		copy(Rect(region.X, cut.Y + cut.Height, region.Width, region.Y + region.Height - (cut.Y + cut.Height)));
		copy(Rect(region.X, cut.Y, cut.X - region.X, cut.Height));
		copy(Rect(cut.X + cut.Width, cut.Y, region.X + region.Width - (cut.X + cut.Width), cut.Height));
		return;
	}
	copy(region);
}
#endif

#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
inline HouseClass * Nth_Valid_House(int n)
{
	int found = 0;
	for (int index = 0; index < Houses.Count(); index++) {
		HouseClass * house = Houses[index];
		if (house && house->Class->IsMultiplayPassive != true && house != DAT_00AC1198 && house->IsHuman) {
			if (found == n) {
				return(house);
			}
			found++;
		}
	}
	return(NULL);
}

#endif

inline int Kills_Of(HouseClass * house)
{
	if (house == NULL) {
		return(0);
	}
	int kills = 0;
	for (int j = 0; j < 20; j++) {
		kills += house->UnitsKilled[j];
	}
	for (int b = 0; b < 20; b++) {
		kills += house->BuildingsKilled[b];
	}
	return(kills);
}

inline int Owned_Of(HouseClass * house)
{
	if (house == NULL) {
		return(0);
	}
	return(house->CurAircraft + house->CurInfantry + house->CurBuildings + house->CurUnits);
}

inline int Money_Of(HouseClass * house)
{
	if (house == NULL) {
		return(0);
	}
	int money = house->Available_Money();
	if (money < 0) {
		money = 0;
	}
	return(money);
}

inline ColorScheme * Color_Of(HouseClass * house)
{
	if (house == NULL) {
		return(Fetch_Scheme_By_Name("Grey", 1));
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (YR::Spawn::IsInitialObserver(house)) {
#else
	if (house == DAT_00AC1198) {
#endif
		return(Fetch_Scheme_By_Name("LightGrey", 1));
	}
	if (house->IsDefeated) {
		return(Fetch_Scheme_By_Name("Grey", 1));
	}
	return(ColorSchemes[house->Scheme]);
}

Ladder * __fastcall FUN_0077DA50(wchar_t const * name);

// FUNCTION: GAMEMD 0x006A5310
void SidebarClass::Init_IO(void)
{
	BASECLASS::Init_IO();
	FUN_006A5090();
	FUN_006A5130(false);

	if (!Debug_Map) {
		Repair.IsSticky = 1;
		Repair.ID = 101;
		Repair.X = DAT_00B0B4DC;
		Repair.Y = DAT_00B0B4E0;
		Repair.DrawOffset.X = -480;
		Repair.DrawOffset.Y = 0;
		Repair.DrawOnSidebar = 1;
		Repair.ShapeDrawer = SidebarDrawer;
		Repair.IsOn = false;
		Repair.IsToggleType = 1;
		Repair.ReflectButtonState = 1;
		Repair.StopFlashing();

		Power.X = DAT_00B0B4E4 + Repair.X;
		Power.IsSticky = 1;
		Power.ID = 102;
		Power.Y = Repair.Y;
		Power.DrawOffset.X = -480;
		Power.DrawOffset.Y = 0;
		Power.DrawOnSidebar = 1;
		Power.ShapeDrawer = SidebarDrawer;
		Power.IsOn = false;
		Power.IsToggleType = 1;
		Power.ReflectButtonState = 1;
		Power.StopFlashing();

		for (int index = 0; index < STRIPS; index++) {
			TabButtons[index].IsSticky = 1;
			TabButtons[index].ID = 203 + index;
			TabButtons[index].X = DAT_00B0B4E8 + DAT_00B0B4F0 * index;
			TabButtons[index].Y = DAT_00B0B4EC;
			TabButtons[index].DrawOffset.X = -480;
			TabButtons[index].DrawOffset.Y = 0;
			TabButtons[index].DrawOnSidebar = 1;
			TabButtons[index].ShapeDrawer = SidebarDrawer;
			TabButtons[index].IsOn = false;
			TabButtons[index].IsToggleType = 2;
			TabButtons[index].ReflectButtonState = 1;
			TabButtons[index].Disable();
			TabButtons[index].StopFlashing();
		}

		Upgrade.IsSticky = 1;
		Upgrade.ID = 201;
		Upgrade.DrawOnSidebar = 1;
		Upgrade.ShapeDrawer = SidebarDrawer;
		Upgrade.Set_Flags(0x55);
		Upgrade.StopFlashing();

		Waypoint.IsSticky = 1;
		Waypoint.ID = 200;
		Waypoint.DrawOnSidebar = 1;
		Waypoint.ShapeDrawer = SidebarDrawer;
		Waypoint.Set_Flags(0x55);
		Waypoint.StopFlashing();

		for (int strip = 0; strip < STRIPS; strip++) {
			Column[strip].X = DAT_00B0B4F4;
			Column[strip].Y = DAT_00B0B4F8;
			Column[strip].ObjectRect = Rect(0, 0, 60, DAT_00B0B504);
			Column[strip].Init_IO(strip);
		}

		Reposition_Sidebar();
		FUN_006A5130(true);

		if (IsSidebarActive) {
			Activate(false);
			Activate(true);
		}

		DiplomacyNumHouses = 0;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		const auto* lobby = YR::Spawn::Current();
		const bool observing = Session.Type == GAME_SKIRMISH && Session.MultiplayerObserver;
		if (observing || Session.Type == GAME_IPX || Session.Type == GAME_INTERNET ||
			(Session.Type == GAME_SKIRMISH && lobby && (lobby->mode == YR::Spawn::Mode::Network || lobby->observerShowAI || lobby->replaySpectator))) {
			// Build the rows once in house order. Don't restart from house 0
			// per row or append a ninth sentinel when all slots are occupied.
			for (int index = 0; index < Houses.Count() && DiplomacyNumHouses < 8; ++index) {
				HouseClass* house = Houses[index];
				if (!house || !house->Class || house->Class->IsMultiplayPassive) continue;
				if (lobby && lobby->HasRoster()) {
					if (!lobby->ShowOnObserverSidebar(house->HeapID, house->IsHuman)) continue;
				} else if (YR::Spawn::IsInitialObserver(house) || (observing && house == DAT_00AC1198) ||
					(!house->IsHuman && !(lobby ? lobby->observerShowAI || lobby->replaySpectator : observing))) {
					continue;
				}
				DiplomacyHouses[DiplomacyNumHouses] = house;
#else
		if (Session.Type == GAME_IPX || Session.Type == GAME_INTERNET) {
			DiplomacyHouses[0] = Nth_Valid_House(0);

			while (DiplomacyNumHouses < 8 && DiplomacyHouses[DiplomacyNumHouses] != NULL) {
				HouseClass * house = DiplomacyHouses[DiplomacyNumHouses];
#endif

				DiplomacyKills[DiplomacyNumHouses] = Kills_Of(house);
				DiplomacyOwned[DiplomacyNumHouses] = Owned_Of(house);
				DiplomacyCredits[DiplomacyNumHouses] = Money_Of(house);
				DiplomacyColors[DiplomacyNumHouses] = Color_Of(house);

				DiplomacyRung[DiplomacyNumHouses] = 0;
				DiplomacyPoints[DiplomacyNumHouses] = 0;
				DiplomacyWins[DiplomacyNumHouses] = 0;
				DiplomacyLosses[DiplomacyNumHouses] = 0;
				DiplomacyDisconnects[DiplomacyNumHouses] = 0;
				DiplomacyWinStreak[DiplomacyNumHouses] = 0;

				if (Session.Type == GAME_INTERNET) {
					Ladder * stats = FUN_0077DA50(house->UIName);
					if (stats) {
						DiplomacyRung[DiplomacyNumHouses] = stats->rung;
						DiplomacyPoints[DiplomacyNumHouses] = stats->points;
						DiplomacyWins[DiplomacyNumHouses] = stats->wins;
						DiplomacyLosses[DiplomacyNumHouses] = stats->losses;
						DiplomacyDisconnects[DiplomacyNumHouses] = stats->disconnects;
						DiplomacyWinStreak[DiplomacyNumHouses] = stats->win_streak;
						delete stats;
					}
				}

				DiplomacyNumHouses++;
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
				DiplomacyHouses[DiplomacyNumHouses] = Nth_Valid_House(DiplomacyNumHouses);
#endif
			}
		}
		unknown_550C = 0;
	}
}

void * DAT_00B0B490;
bool DAT_00B0B4CC;
void * DAT_00B0B494;
bool DAT_00B0B4CD;
void * DAT_00B0B498;
bool DAT_00B0B4CE;
void * DAT_00B0B49C;
bool DAT_00B0B4CF;
void * DAT_00B0B4A0;
bool DAT_00B0B4D0;
void * DAT_00B0B4A4;
bool DAT_00B0B4D1;
void * DAT_00B0B4A8;
bool DAT_00B0B4D2;
void * DAT_00B0B4AC;
bool DAT_00B0B4D3;
void * DAT_00B0B4B0;
bool DAT_00B0B4D4;
void * DAT_00B0B4B4;
bool DAT_00B0B4D5;
void * DAT_00B0B4B8;
bool DAT_00B0B4D6;
void * DAT_00B0B4BC;
bool DAT_00B0B4D7;
void * DAT_00B0B4C0;
bool DAT_00B0B4D8;
void * DAT_00B0B4C4;
bool DAT_00B0B4D9;
void * DAT_00B0B4C8;
bool DAT_00B0B4DA;
void * DAT_00B0B474;
bool DAT_00B0B488;
bool DAT_00B0B489;
bool DAT_00B0B48A;
bool DAT_00B0B48B;
bool DAT_00B0B48F;
ConvertClass * DAT_0087F6D0;

PaletteClass * __fastcall FUN_0072F4A0(void);
PaletteClass * __fastcall FUN_0072F4E0(void);

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
namespace {
struct ProgressArt {
	const ShapeSet* shapes[4]{};
	bool owned[4]{};
	YR_TabV2 tabs[4]{};
	bool loaded = false, any = false;

	void Clear() {
		if (!loaded) return;
		for (int i = 0; i < 4; ++i)
			if (owned[i]) delete[] reinterpret_cast<const char*>(shapes[i]);
		*this = {};
	}

	bool Update(const HouseClass& player) {
		if (!GameExtensions::ProgressEnabled(player)) {
			const bool erase = loaded;
			Clear();
			return erase;
		}
		const bool fresh = !loaded;
		if (fresh) {
			for (int i = 0; i < 4; ++i) {
				char name[] = "TAB00PP.SHP";
				name[4] += char(i);
				shapes[i] = static_cast<const ShapeSet*>(FileSystem::LoadWholeFileEx(name, owned[i]));
				tabs[i].frames = shapes[i] ? shapes[i]->Get_Count() : 0;
				any |= tabs[i].frames > 0;
			}
			loaded = true;
		}
		return any && GameExtensions::UpdateTabs(player, tabs, fresh);
	}

	void Draw(int i, const Rect& window) const {
		const auto& t = tabs[i];
		if (shapes[i] && t.frame >= 0 && t.frame < shapes[i]->Get_Count() &&
			t.x >= -32768 && t.x <= 32767 && t.y >= -32768 && t.y <= 32767)
			Draw_Shape(*SidebarSurface, *SidebarDrawer, shapes[i], t.frame, Point2D(t.x, t.y), window, SHAPE_WIN_REL);
	}
};
ProgressArt progressArt;
}
#endif

// FUNCTION: GAMEMD 0x006A5840
void SidebarClass::Init_For_House(void)
{
#if defined(YR_X64_DX11)
	YR::Display::Reset_Sidebar_Modules();
#endif
	BASECLASS::Init_For_House();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	Sidebar_Grid_Reset_Frame();
	GameExtensions::ResetUI();
	progressArt.Clear();
#endif

	PaletteClass palette = *FUN_0072F4A0();
	if (SidebarDrawer) {
		delete SidebarDrawer;
		SidebarDrawer = NULL;
	}
	SidebarDrawer = new ConvertClass(palette, palette, *VisibleSurface, 1, false);

	FileSystem::GCLOCK2_SHP = FileSystem::LoadWholeFileEx("GCLOCK2.SHP", DAT_00B0B48F);

	bool loaded = false;
	Power.Set_Shape((ShapeSet const *)FileSystem::LoadWholeFileEx("SELL.SHP", loaded), 0, 0);
	Power.SetLoadedStatus(loaded);
	Power.ShapeDrawer = SidebarDrawer;

	Repair.Set_Shape((ShapeSet const *)FileSystem::LoadWholeFileEx("REPAIR.SHP", loaded), 0, 0);
	Repair.SetLoadedStatus(loaded);
	Repair.ShapeDrawer = SidebarDrawer;

	for (int index = 0; index < STRIPS; index++) {
		char name[256];
		sprintf(name, "TAB%02d.SHP", index);
		TabButtons[index].Set_Shape((ShapeSet const *)FileSystem::LoadWholeFileEx(name, loaded), 0, 0);
		TabButtons[index].SetLoadedStatus(loaded);
		TabButtons[index].ShapeDrawer = SidebarDrawer;
	}

	Upgrade.Set_Shape((ShapeSet const *)FileSystem::LoadWholeFileEx("R-DN.SHP", loaded), 0, 0);
	Upgrade.SetLoadedStatus(loaded);
	Upgrade.ShapeDrawer = SidebarDrawer;

	Waypoint.Set_Shape((ShapeSet const *)FileSystem::LoadWholeFileEx("R-UP.SHP", loaded), 0, 0);
	Waypoint.SetLoadedStatus(loaded);
	Waypoint.ShapeDrawer = SidebarDrawer;

	SidebarShape = (ShapeSet const *)FileSystem::LoadWholeFileEx("SIDE1.SHP", DAT_00B0B488);
	SidebarMiddleShape = (ShapeSet const *)FileSystem::LoadWholeFileEx("SIDE2.SHP", DAT_00B0B489);
	SidebarBottomShape = (ShapeSet const *)FileSystem::LoadWholeFileEx("SIDE3.SHP", DAT_00B0B48A);
	DAT_00B0B474 = FileSystem::LoadWholeFileEx("ADDON.SHP", DAT_00B0B48B);

	PaletteClass observer = *FUN_0072F4E0();
	if (DAT_0087F6D0) {
		delete DAT_0087F6D0;
		DAT_0087F6D0 = NULL;
	}
	DAT_0087F6D0 = new ConvertClass(observer, observer, *VisibleSurface, 1, false);

	DAT_00B0B490 = FileSystem::LoadWholeFileEx("OBSALLI.SHP", DAT_00B0B4CC);
	DAT_00B0B494 = FileSystem::LoadWholeFileEx("OBSSOVI.SHP", DAT_00B0B4CD);
	DAT_00B0B498 = FileSystem::LoadWholeFileEx("OBSYURI.SHP", DAT_00B0B4CE);
	DAT_00B0B49C = FileSystem::LoadWholeFileEx("RANI.SHP", DAT_00B0B4CF);
	DAT_00B0B4A0 = FileSystem::LoadWholeFileEx("OBSI.SHP", DAT_00B0B4D0);
	DAT_00B0B4A4 = FileSystem::LoadWholeFileEx("USAI.SHP", DAT_00B0B4D1);
	DAT_00B0B4A8 = FileSystem::LoadWholeFileEx("JAPI.SHP", DAT_00B0B4D2);
	DAT_00B0B4AC = FileSystem::LoadWholeFileEx("FRAI.SHP", DAT_00B0B4D3);
	DAT_00B0B4B0 = FileSystem::LoadWholeFileEx("GERI.SHP", DAT_00B0B4D4);
	DAT_00B0B4B4 = FileSystem::LoadWholeFileEx("GBRI.SHP", DAT_00B0B4D5);
	DAT_00B0B4B8 = FileSystem::LoadWholeFileEx("DJBI.SHP", DAT_00B0B4D6);
	DAT_00B0B4BC = FileSystem::LoadWholeFileEx("ARBI.SHP", DAT_00B0B4D7);
	DAT_00B0B4C0 = FileSystem::LoadWholeFileEx("LATI.SHP", DAT_00B0B4D8);
	DAT_00B0B4C4 = FileSystem::LoadWholeFileEx("RUSI.SHP", DAT_00B0B4D9);
	DAT_00B0B4C8 = FileSystem::LoadWholeFileEx("YRII.SHP", DAT_00B0B4DA);
}

void * DAT_00B0B478;

void * DAT_00B0B47C;
void * DAT_00B0B480;
bool DAT_00B0B48C;
bool DAT_00B0B48D;
bool DAT_00B0B48E;

// FUNCTION: GAMEMD 0x006A5BF0
void SidebarClass::DisposeOfArt(void)
{
#if defined(YR_X64_DX11)
	YR::Display::Reset_Sidebar_Modules();
#endif
	BASECLASS::DisposeOfArt();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	Sidebar_Grid_Reset_Frame();
	GameExtensions::ResetUI();
	progressArt.Clear();
#endif

	if (DAT_00B0B488) { delete (unsigned char *)SidebarShape; DAT_00B0B488 = false; }
	if (DAT_00B0B489) { delete (unsigned char *)SidebarMiddleShape; DAT_00B0B489 = false; }
	if (DAT_00B0B48A) { delete (unsigned char *)SidebarBottomShape; DAT_00B0B48A = false; }
	if (DAT_00B0B48B) { delete DAT_00B0B474; DAT_00B0B48B = false; }
	if (DAT_00B0B48C) { delete DAT_00B0B478; DAT_00B0B48C = false; }
	if (DAT_00B0B48D) { delete DAT_00B0B47C; DAT_00B0B48D = false; }
	if (DAT_00B0B48E) { delete DAT_00B0B480; DAT_00B0B48E = false; }
	if (DAT_00B0B48F) { delete FileSystem::GCLOCK2_SHP; DAT_00B0B48F = false; }
	if (DAT_00B0B4CC) { delete DAT_00B0B490; DAT_00B0B4CC = false; }
	if (DAT_00B0B4CD) { delete DAT_00B0B494; DAT_00B0B4CD = false; }
	if (DAT_00B0B4CE) { delete DAT_00B0B498; DAT_00B0B4CE = false; }
	if (DAT_00B0B4CF) { delete DAT_00B0B49C; DAT_00B0B4CF = false; }
	if (DAT_00B0B4D1) { delete DAT_00B0B4A4; DAT_00B0B4D1 = false; }
	if (DAT_00B0B4D2) { delete DAT_00B0B4A8; DAT_00B0B4D2 = false; }
	if (DAT_00B0B4D3) { delete DAT_00B0B4AC; DAT_00B0B4D3 = false; }
	if (DAT_00B0B4D4) { delete DAT_00B0B4B0; DAT_00B0B4D4 = false; }
	if (DAT_00B0B4D5) { delete DAT_00B0B4B4; DAT_00B0B4D5 = false; }
	if (DAT_00B0B4D6) { delete DAT_00B0B4B8; DAT_00B0B4D6 = false; }
	if (DAT_00B0B4D7) { delete DAT_00B0B4BC; DAT_00B0B4D7 = false; }
	if (DAT_00B0B4D8) { delete DAT_00B0B4C0; DAT_00B0B4D8 = false; }
	if (DAT_00B0B4D9) { delete DAT_00B0B4C4; DAT_00B0B4D9 = false; }
	if (DAT_00B0B4D0) { delete DAT_00B0B4A0; DAT_00B0B4D0 = false; }
	if (DAT_00B0B4DA) { delete DAT_00B0B4C8; DAT_00B0B4DA = false; }

	Power.ClearShape();
	Repair.ClearShape();
	for (int index = 0; index < STRIPS; index++) {
		TabButtons[index].ClearShape();
	}
	Upgrade.ClearShape();
	Waypoint.ClearShape();
}

// FUNCTION: GAMEMD 0x006A5ED0
void SidebarClass::FUN_006A5ED0(void)
{
	IsToRedraw = true;
	Column[ActiveTabIndex].IsToRedraw = true;
	Map.Flag_To_Redraw();
	if (unknown_53A0 <= ::Frame) {
		unknown_53A0 = ::Frame + 2;
	}
}

// FUNCTION: GAMEMD 0x006A5F20
void SidebarClass::OnTechnoDestroyed(TechnoClass * techno)
{
	if (IsSidebarActive && techno) {
		TechnoTypeClass const * type = techno->Techno_Type_Class();
		if (PlayerPtr) {
			RTTIType rtti = techno->Fetch_RTTI();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (!type) return;
			// Objects inherit AbstractClass's zero heap ID. Use the actual
			// building category without looking up another type in the heap.
			int tab = rtti == RTTI_BUILDING
				? GetObjectTabIdxByCat(RTTI_BUILDINGTYPE, static_cast<BuildingTypeClass const *>(type)->BuildCat, type->Naval)
				: GetObjectTabIdx(rtti, type->Fetch_Heap_ID(), type->Naval);
#else
			int tab = GetObjectTabIdx(rtti, techno->Fetch_Heap_ID(), false);
#endif
			if (tab == ActiveTabIndex) {
				if (PlayerPtr->FUN_0050B370(type)) {
					FUN_006A5ED0();
				}
			} else if (rtti == RTTI_BUILDING) {
				if (((BuildingClass *)techno)->Class->IsHelipad && ActiveTabIndex == 3) {
					FUN_006A5ED0();
				}
			}
		}
	}
}

// FUNCTION: GAMEMD 0x006A60A0
void SidebarClass::RepaintSidebar(int tab)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (YR::Common::RefreshTab(tab, ActiveTabIndex, STRIPS)) {
#else
	if (tab == ActiveTabIndex) {
#endif
		IsToRedraw = true;
		Column[tab].IsToRedraw = true;
		Map.Flag_To_Redraw();
	}
}

// FUNCTION: GAMEMD 0x006A60E0
void SidebarClass::FUN_006A60E0(int tab)
{
	if (tab == ActiveTabIndex) {
		FUN_006A5ED0();
	}
}

int __fastcall Build_Category(RTTIType type, int id);

// FUNCTION: GAMEMD 0x006A6140
bool SidebarClass::Factory_Link(FactoryClass * factory, RTTIType type, int id)
{
	return Column[GetObjectTabIdx(type, id, false)].Factory_Link(factory, type, id);
}

// FUNCTION: GAMEMD 0x006A6220
bool SidebarClass::FUN_006A6220(int control)
{
	bool old = unknown_bool_5515;
	if (control == -1) {
		control = unknown_bool_5515 ? 0 : 1;
	}
	switch (control) {
		case 1:
			unknown_bool_5515 = true;
			break;

		default:
		case 0:
			unknown_bool_5515 = false;
			break;
	}
	if (old != unknown_bool_5515) {
		Flag_To_Redraw();
		IsToRedraw = true;
		if (!unknown_bool_5515) {
			Set_Default_Mouse(MOUSE_NORMAL, false);
		}
	}
	return old;
}

// FUNCTION: GAMEMD 0x006A6290
bool SidebarClass::FUN_006A6290(int control)
{
	bool old = IsRepairActive;
	if (control == -1) {
		control = IsRepairActive ? 0 : 1;
	}
	switch (control) {
		case 1:
			IsRepairActive = true;
			break;

		default:
		case 0:
			IsRepairActive = false;
			break;
	}
	if (old != IsRepairActive) {
		Flag_To_Redraw();
		IsToRedraw = true;
		if (!IsRepairActive) {
			Set_Default_Mouse(MOUSE_NORMAL, false);
		}
	}
	return old;
}

// FUNCTION: GAMEMD 0x006A6300
bool SidebarClass::Add(RTTIType type, int id)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!Debug_Map && type==RTTI_BUILDINGTYPE && GameExtensions::UpgradeWork::Hidden(id) &&
		PlayerPtr && !PlayerPtr->Factory_Producing_This(BuildingTypes[id])) return false;
#endif
	if (!Debug_Map) {
		int previous = FUN_006ABD10();
		int tab = GetObjectTabIdx(type, id, false);
		if (Column[tab].Add(type, id)) {
			FUN_006A67A0(tab);
			Activate(true);

			if (previous == -1) {
				SetTab(FUN_006ABD10());
			}

			IsToRedraw = true;
			Flag_To_Redraw();
			if (tab == ActiveTabIndex) {
				IsToBlitSidebar = true;
			}
			return true;
		}
	}
	return false;
}


// FUNCTION: GAMEMD 0x006A6610
void SidebarClass::UpdateScrollButtons(void)
{
	if (!Observer_Sidebar()) {
		int visible = GetVisibleCameoCount();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (LineUI::Visible(ActiveTabIndex, Column[ActiveTabIndex].BuildableCount) > visible) {
#else
		if (Column[ActiveTabIndex].BuildableCount > visible) {
#endif
			if (!Upgrade.Is_Enabled()) {
				Upgrade.Enable();
			}
			if (!Waypoint.Is_Enabled()) {
				Waypoint.Enable();
			}
		} else {
			if (Upgrade.Is_Enabled()) {
				Upgrade.Disable();
			}
			if (Waypoint.Is_Enabled()) {
				Waypoint.Disable();
			}
		}
	} else {
		int visible = GetVisibleCameoCount();
		if (Map.DiplomacyNumHouses * 4 > visible) {
			if (!Upgrade.Is_Enabled()) {
				Upgrade.Enable();
			}
			if (!Waypoint.Is_Enabled()) {
				Waypoint.Enable();
			}
		} else {
			if (Upgrade.Is_Enabled()) {
				Upgrade.Disable();
			}
			if (Waypoint.Is_Enabled()) {
				Waypoint.Disable();
			}
		}
	}
}

// FUNCTION: GAMEMD 0x006A67A0
void SidebarClass::FUN_006A67A0(int tab)
{
	if (FUN_006ABD10() == -1 && DAT_00B0B478) {
		unknown_5398 = 1;
		unknown_5394 = 0;
	}
	if (!TabButtons[tab].Is_Enabled()) {
		TabButtons[tab].Enable();
	}
	if (tab == ActiveTabIndex) {
		UpdateScrollButtons();
	}
}

// FUNCTION: GAMEMD 0x006A6820
void SidebarClass::FUN_006A6820(int tab)
{
	if (Column[tab].BuildableCount > 0) {
		UpdateScrollButtons();
		return;
	}
	TabButtons[tab].Disable();

	int first = FUN_006ABD10();
	if (first == -1) {
		UpdateScrollButtons();
		if (DAT_00B0B478) {
			unknown_5398 = -1;
			unknown_5394 = ((short *)DAT_00B0B478)[3];
		}
	} else {
		SetTab(first);
	}
}

// FUNCTION: GAMEMD 0x006A6A00
bool SidebarClass::Scroll(bool up, int column)
{
	if (_dialog_count) return false;
	if (column == -1) column = ActiveTabIndex;
	if (Column[column].Scroll(up)) {
		Flag_To_Redraw();
		return true;
	}
	return false;
}

static inline int Max_Visible_Cameos(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	return Sidebar_Visible_Rows();
#else
	int side = Scen->PlayerSideIndex;
	int reserved;
	if (side == 0) {
		reserved = 0x1a;
	} else if (side == 1) {
		reserved = 0x12;
	} else {
		reserved = 0x12;
	}
	return (SidebarRect.Y - DAT_00B0B4F8 - reserved + SidebarRect.Height - 7) / 50;
#endif
}

extern CCToolTip * ToolTips;

#if defined(YR_X64_DX11)
namespace {
struct CameoPulses {
	std::vector<YR::Display::SidebarPulse> cells;
	uint64_t revision{};
	unsigned pass{};
	int tab{-1};
	bool repaint{}, inproduction{};
} pulses;
}
static bool Is_Sidebar_Command(ShapeButtonClass& button)
{
	return !GameExtensions::Yard::CustomPanel() && SidebarSurface && SidebarDrawer && button.DrawOnSidebar && !button.DrawFaded &&
		button.ShapeDrawer == SidebarDrawer && button.Get_Shape_Data() && YR::Display::Can_Queue_Sidebar(*SidebarSurface);
}

// This call is always followed by RadarClass::Draw_It(true). Keep the original
// control/peer notifications here and paint the two indexed buttons once
// at their final position in the draw order, after the radar animation.
static void Prepare_Sidebar_Command(ShapeButtonClass& button, bool forced)
{
	if (!Is_Sidebar_Command(button)) {
		button.Draw_Me(forced);
	} else if (button.ControlClass::Draw_Me(forced)) {
		button.ShapeDrawer->Set_Remap(NULL);
		button.IsDrawn = true;
	}
}

void YR::Display::Draw_Sidebar_Commands(ShapeButtonClass& repair, ShapeButtonClass& sell)
{
	bool retained = SidebarSurface && Begin_Sidebar_Commands(*SidebarSurface, true);
	const auto replace = [&] {
		if (retained && SidebarSurface) Begin_Sidebar_Commands(*SidebarSurface);
		retained = false;
	};
	const auto paint = [&](ShapeButtonClass& button, unsigned slot) {
		if (!Is_Sidebar_Command(button)) {
			replace();
			button.Draw_Me(true);
			return;
		}
		if (!button.ControlClass::Draw_Me(true)) return;
		if (!SidebarSurface || !button.ShapeDrawer) return;
		// Same state selection as ShapeButtonClass::Draw_Me, including flash frames 3/4.
		const int frame = !button.Is_Enabled() ? ShapeButtonClass::DISABLED_SHAPE :
			button.ReflectButtonState ? (button.IsToFlash ? 3 : 0) + int(button.IsOn) : int(button.IsPressed);
		const Point2D at(button.X + button.DrawOffset.X, button.Y + button.DrawOffset.Y);
		const Rect bounds = SidebarSurface->Get_Rect();
		const auto* shape = button.Get_Shape_Data();
		if (!retained || !Try_Retain_Sidebar_Button(*SidebarSurface, *button.ShapeDrawer, shape, frame, at, bounds, slot)) {
			// A matching first draw is already present in the old pair if
			// the second button requires the ordinary ordered replay.
			replace();
			if (!Try_Queue_Sidebar_Button(*SidebarSurface, *button.ShapeDrawer, shape, frame, at, bounds)) {
				YR::Common::LocalCanvas(SidebarSurface, bounds).Image(button.ShapeDrawer, shape, frame, at);
				button.IsDrawn = true;
				return;
			}
		}
		button.ShapeDrawer->Set_Remap(NULL);
		button.IsDrawn = true;
	};
	paint(repair, 0);
	paint(sell, 1);
}
#endif

// FUNCTION: GAMEMD 0x006A6C30
void SidebarClass::Draw_It(bool complete)
{
	Map.LastDrawRect = RECT_NONE;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	YR::Display::Clear_Sidebar_Tooltip_Bounds();
#endif
#if defined(YR_X64_DX11)
	// The player may finish and change state inside BASECLASS::Draw_It.
	YR::Display::Begin_Radar_Movie(!Debug_Map && Map.Is_Playing_Movie());
	if (IsSidebarActive && !Debug_Map && GameExtensions::Yard::PreparePanel(VisibleRect.Height)) {
		IsToBlitSidebar = IsForceCompleteRedraw = true;
		Sidebar_Grid_Reset_Frame();
		YR::Display::battleHud.mask &= ~(1u << YR::Display::BattleHud::DrawerSlot);
	}
#endif

	Surface * old = LogicalSurface;
	LogicalSurface = SidebarSurface;
	bool redrawn = false;

	Rect window(0, 0, SidebarSurface->Get_Width(), SidebarSurface->Get_Height());

	complete = complete || IsToRedraw || IsForceCompleteRedraw;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	bool drawTabs = complete;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// A changed tab frame must not force the radar or production grid to refresh.
	if (IsSidebarActive && !Debug_Map && PlayerPtr && progressArt.Update(*PlayerPtr)) drawTabs = true;
#endif
	if (IsSidebarActive && drawTabs && !Debug_Map) {
#else
	if (IsSidebarActive && complete && !Debug_Map) {
#endif
		if (IsForceCompleteRedraw) {
			redrawn = true;

#if defined(YR_X64_DX11)
			YR::Display::SidebarPanelScope head(YR::Display::SidebarPanelScope::Head);
#endif
#if defined(YR_X64_DX11)
			GameExtensions::Yard::PaintPanel(SidebarShape, SidebarRect.Y);
#else
			Draw_Shape(*SidebarSurface, *SidebarDrawer, SidebarShape, 0, Point2D(0, SidebarRect.Y), window, SHAPE_WIN_REL);
#endif

#if defined(YR_X64_DX11)
			YR::Display::SidebarPanelScope body(YR::Display::SidebarPanelScope::Body);
#endif
			int y = DAT_00B0B4F8;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (Sidebar_Grid_Scaled()) {
				// Cells paint their own frames; the row keeps the panel edges.
				Sidebar_Grid_Prepare_Edges();
				const int row_height = Sidebar_Grid_Row_Height();
				const int right_x = 22 + 2 * DAT_00B0B4FC;
				const int right_width = YR::Display::SidebarDesignWidth - right_x;
				for (int i = 0; i < Max_Visible_Cameos(); i++) {
					if (Sidebar_GridLeft && Sidebar_GridRight) {
						SidebarSurface->Blit_From(Rect(0, y, 22, row_height), *Sidebar_GridLeft,
							Rect(0, 0, 22, 50), false, true);
						SidebarSurface->Blit_From(Rect(right_x, y, right_width, row_height), *Sidebar_GridRight,
							Rect(0, 0, right_width, 50), false, true);
					}
					y += row_height;
				}
			} else
#endif
			{
				for (int i = 0; i < Max_Visible_Cameos(); i++) {
#if defined(YR_X64_DX11)
					GameExtensions::Yard::PaintPanel(SidebarMiddleShape, y);
#else
					Draw_Shape(*SidebarSurface, *SidebarDrawer, SidebarMiddleShape, 0, Point2D(0, y), window, SHAPE_WIN_REL);
#endif
					y += (SidebarMiddleShape)->Get_Height();
				}
			}

#if defined(YR_X64_DX11)
			GameExtensions::Yard::PaintPanel(SidebarBottomShape, y);
#else
			Draw_Shape(*SidebarSurface, *SidebarDrawer, SidebarBottomShape, 0, Point2D(0, y), window, SHAPE_WIN_REL);
#endif
#if defined(YR_X64_DX11)
			if (!GameExtensions::Yard::PaintPart(GameExtensions::Yard::Part::Addon, *SidebarSurface, *SidebarDrawer,
				(ShapeSet const *)DAT_00B0B474, 0, 0, y + SidebarBottomShape->Get_Height(), window))
#endif
				Draw_Shape(*SidebarSurface, *SidebarDrawer, (ShapeSet const *)DAT_00B0B474, 0, Point2D(0, y + (SidebarBottomShape)->Get_Height()), window, SHAPE_WIN_REL);
		}

#if defined(YR_X64_DX11)
		Prepare_Sidebar_Command(Power, redrawn);
		Prepare_Sidebar_Command(Repair, redrawn);
		YR::Display::SidebarPanelScope tabs(YR::Display::SidebarPanelScope::Tabs);
#else
		Power.Draw_Me(redrawn);
		Repair.Draw_Me(redrawn);
#endif
		for (int index = 0; index < STRIPS; index++) {
			TabButtons[index].Draw_Me(true);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (progressArt.any) progressArt.Draw(index, window);
#endif
		}
		Upgrade.Draw_Me(redrawn);
		Waypoint.Draw_Me(redrawn);

		if (unknown_5398 != 0) {
			Draw_Shape(*SidebarSurface, *SidebarDrawer, (ShapeSet const *)DAT_00B0B478, unknown_5394, Point2D(0, DAT_00B0B4F8), window, SHAPE_WIN_REL);
			Draw_Shape(*SidebarSurface, *SidebarDrawer, (ShapeSet const *)DAT_00B0B47C, unknown_5394, Point2D(0, DAT_00B0B4F8), window, SHAPE_WIN_REL);
			Draw_Shape(*SidebarSurface, *SidebarDrawer, (ShapeSet const *)DAT_00B0B480, unknown_5394, Point2D(0, DAT_00B0B4F8), window, SHAPE_WIN_REL);
		}
		IsToBlitSidebar = true;
	}

#if defined(YR_X64_DX11)
	const auto& grid = YR::Display::buildGrid;
	const unsigned extra = grid.upper.count ? YR::Display::quickBar.tabs & ~(1u << ActiveTabIndex) : 0;
	if (pulses.tab != ActiveTabIndex || pulses.revision != GameExtensions::Yard::SettingsRevision() ||
		(!pulses.cells.empty() && !GameExtensions::Yard::Effects())) {
		if (pulses.repaint) Column[ActiveTabIndex].IsToRedraw = true;
		pulses = {};
		pulses.tab = ActiveTabIndex;
		pulses.revision = GameExtensions::Yard::SettingsRevision();
	}
	if (grid.columns && (complete || Column[ActiveTabIndex].IsToRedraw || pulses.repaint))
		YR::Display::battleHud.mask &= ~(1u << YR::Display::BattleHud::DrawerSlot);
#endif
	Column[ActiveTabIndex].Draw_It(IsForceCompleteRedraw);
#if defined(YR_X64_DX11)
	// Only contributing strips can supply native progress/queue artwork.
	// Visit at most three additional dirty strips, never all buildable types.
	for (unsigned pending = extra; pending; pending &= pending - 1) {
		auto& strip = Column[std::countr_zero(pending)];
		if (strip.IsToRedraw || IsForceCompleteRedraw) {
			YR::Display::battleHud.mask &= ~(1u << YR::Display::BattleHud::DrawerSlot);
			strip.Draw_It(IsForceCompleteRedraw);
		}
	}
#endif
	BASECLASS::Draw_It(complete || redrawn);

	if (Power.IsDrawn) {
		Power.IsDrawn = false;
		IsToBlitSidebar = true;
	}
	if (Repair.IsDrawn) {
		Repair.IsDrawn = false;
		IsToBlitSidebar = true;
	}
	for (int index = 0; index < STRIPS; index++) {
		if (TabButtons[index].IsDrawn) {
			IsToBlitSidebar = true;
			TabButtons[index].IsDrawn = false;
		}
	}
	if (Upgrade.IsDrawn) {
		Upgrade.IsDrawn = false;
		IsToBlitSidebar = true;
	}
	if (Waypoint.IsDrawn) {
		Waypoint.IsDrawn = false;
		IsToBlitSidebar = true;
	}
	if (ToolTips != NULL) {
		ToolTips->Draw_Current(true);
	}

	Blit_Sidebar(IsToBlitSidebar || IsForceCompleteRedraw);
	IsToRedraw = false;
	IsForceCompleteRedraw = false;
	LogicalSurface = old;
}


#if defined(YR_X64_DX11)
static inline void Blit_Sidebar_Pixels(const Rect& dest, const Rect& source)
{
	if (YR::Display::Blit_Sidebar_Hud(*VisibleSurface, dest, *SidebarSurface, source)) {
		YR::Display::Copy_Radar_Movie(source.X, source.Y, source.Width, source.Height,
			dest.X - source.X, dest.Y - source.Y);
	}
}

#endif
// FUNCTION: GAMEMD 0x006A70E0
void SidebarClass::Blit_Sidebar(bool complete)
{
	if (IsSidebarActive && GameActive && ScenarioActive) {
#if defined(YR_X64_DX11)
		if (YR::Display::Floating_Radar()) {
			const bool changed = complete || IsToBlitSidebar || IsToRedrawCredits || Map.LastDrawRect != RECT_NONE;
			IsToBlitSidebar = !YR::Display::Draw_Floating_Radar(changed,
				PlayerPtr ? PlayerPtr->Power_Output() : 0, PlayerPtr ? PlayerPtr->Power_Drain() : 0);
			if (!IsToBlitSidebar) IsToRedrawCredits = false;
			return;
		}
#endif

		RECT crect;
		GetClientRect(MainWindow, &crect);

		POINT scrnpt;
		scrnpt.x = crect.left;
		scrnpt.y = crect.top;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		DSurface::Client_To_Surface(MainWindow, &scrnpt);
#else
		ClientToScreen(MainWindow, &scrnpt);
#endif

		// The surface holds the original layout. Its destination is the whole
		// scaled strip, so every part (radar, cameos, money) grows together.
#if defined(YR_X64_DX11)
		const int left = scrnpt.x + (Options.IsSidebarOnRight
			? TacticalRect.X + MAX(TacticalRect.Width, YR::Display::Battlefield_Screen_Width()) : 0);
#else
		const int left = scrnpt.x + (Options.IsSidebarOnRight ? TacticalRect.X + TacticalRect.Width : 0);
#endif
		const int top = scrnpt.y;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		const int screen_height = VisibleRect.Height;
		const int screen_width = YR::Display::Sidebar_Screen_Width();
		const auto scaled = [](int design) { return YR::Display::Sidebar_To_Screen(design); };
#else
		const int screen_height = SidebarSurface->Get_Height();
		const int screen_width = SidebarRect.Width;
		const auto scaled = [](int design) { return design; };
#endif
		const auto blit = [&](Rect const & dest, Rect const & source) {
#if defined(YR_X64_DX11)
			// Finish the old swap before borrowing either surface. A revoked
			// handoff must also suppress grid and extension decorations.
			if (!YR::Display::SpriteFrameScope::BeforePrimary(true)) return;
			Blit_Sidebar_Pixels(dest, source);
#else
			VisibleSurface->Blit_From(dest, *SidebarSurface, source, false, true);
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			Sidebar_Grid_Blit_Overlay(left, top, dest);
#if defined(YR_X64_DX11)
			if (VisibleSurface) GameExtensions::Yard::Decorate(*VisibleSurface,dest.X,dest.Y,dest.Width,dest.Height,-top);
#endif
#endif
		};
		const Rect credits_source(0, 0, SidebarRect.Width, 16);
		const Rect credits_dest(left, top, screen_width, scaled(16));

		if (!IsToBlitSidebar && !complete) {
			IsToBlitSidebar = false;
			if (Map.LastDrawRect == RECT_NONE) {
				if (IsToRedrawCredits) {
					MouseCursor->Draw_Mouse(SidebarSurface, true);
					blit(credits_dest, credits_source);
					IsToRedrawCredits = false;
					SidebarClass::IsToEraseSidebarMouse = true;
				}
				IsToBlitSidebar = false;
				return;
			}
		} else {
			IsToBlitSidebar = true;
		}

		MouseCursor->Draw_Mouse(SidebarSurface, true);
		if (Map.LastDrawRect == RECT_NONE && !complete) {
			if (IsToRedrawCredits) {
				blit(credits_dest, credits_source);
				IsToRedrawCredits = false;
			}
			blit(
				Rect(left, top + scaled(SidebarRect.Y), screen_width, screen_height - scaled(SidebarRect.Y)),
				Rect(0, SidebarRect.Y, SidebarRect.Width, SidebarSurface->Get_Height() - SidebarRect.Y)
			);
		} else if (IsToBlitSidebar) {
			Rect sb_rect = SidebarSurface->Get_Rect();
			blit(Rect(left, top, screen_width, screen_height), Rect(0, 0, sb_rect.Width, sb_rect.Height));
		} else {
			Rect const & source = Map.LastDrawRect;
			const int x1 = left + scaled(source.X);
			const int y1 = top + scaled(source.Y);
			const int x2 = left + scaled(source.X + source.Width);
			const int y2 = top + scaled(source.Y + source.Height);
			blit(Rect(x1, y1, x2 - x1, y2 - y1), source);
		}
		SidebarClass::IsToEraseSidebarMouse = true;
	}
#if defined(YR_X64_DX11)
	else {
		YR::Display::Clear_Radar_Movie();
		YR::Display::Hide_Sidebar_Hud();
	}
#endif
	IsToBlitSidebar = false;
}

// FUNCTION: GAMEMD 0x006A74A0
void SidebarClass::FUN_006A74A0(int tab)
{
	ActiveTabIndex = tab;
	TabButtons[tab].Turn_On();
	StripClass & current = Column[ActiveTabIndex];
	current.AllowedToDraw = true;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	int count = GetVisibleCameoCount();
#else
	int count = Max_Visible() * 2;
#endif
	for (int added = 0; added < count; added++) {
		StripClass::SelectButton[current.ID * StripClass::SELECT_STRIDE + added].Zap();
		Map.Add_A_Button(StripClass::SelectButton[current.ID * StripClass::SELECT_STRIDE + added]);
	}
	Map.IsForceCompleteRedraw = true;
	UpdateScrollButtons();
}

// FUNCTION: GAMEMD 0x006A7590
void SidebarClass::SetTab(int tab)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if ((LineUI::Filtered() || LineUI::mapped) &&
		(unsigned(tab) >= STRIPS || !LineUI::Visible(tab,Column[tab].BuildableCount))) return;
#endif
	if (tab != ActiveTabIndex) {
		TabButtons[ActiveTabIndex].Turn_Off();
		Column[ActiveTabIndex].RemoveButtons();
		ActiveTabIndex = tab;
		TabButtons[tab].Turn_On();
		Column[ActiveTabIndex].AddButtons();
		UpdateScrollButtons();
		IsForceCompleteRedraw = true;
	}
}

// FUNCTION: GAMEMD 0x006A76F0
void SidebarClass::Start_Tab_Flash(int tab)
{
	int delay = 10 - ::Frame % 10;
	TabButtons[tab].StartFlashing(10, delay, (::Frame + delay) / 10 % 2 == 0);
	Map.IsForceCompleteRedraw = true;
	Map.Flag_To_Redraw();
}

// FUNCTION: GAMEMD 0x006A7760
void SidebarClass::Stop_Tab_Flash(int tab)
{
	TabButtons[tab].StopFlashing();
}

// FUNCTION: GAMEMD 0x006A7780
void SidebarClass::AI(KeyNumType & input, Point2D const & xy)
{
	Point2D const sidebar_origin(SidebarRect.X, SidebarRect.Y);
	Point2D relative = xy - Point2D(sidebar_origin.X, 0);
	if (!Debug_Map) {
		Activate(1);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (PlayerPtr && (GameExtensions::SWBar::SyncRouting() || LineUI::Selection() != LineUI::selected)) {
			// A UI selection is not a technology change and must not produce
			// ABANDON events for jobs belonging to another queue.
			LineUI::selectionOnly = true;
			Recalc();
			LineUI::selectionOnly = false;
		}
#endif
		for (int index = 0; index < STRIPS; index++) {
			Column[index].AI(input, relative);
		}
	}
	if (IsSidebarActive) {
		if (unknown_5398 == 1) {
			int frame = ++unknown_5394;
			if (frame > ((ShapeSet const *)DAT_00B0B478)->Get_Count()) {
				unknown_5398 = 0;
				unknown_5394 = 0;
			}
		} else if (unknown_5398 == -1) {
			int frame = --unknown_5394;
			if (frame < 0) {
				unknown_5398 = 0;
				unknown_5394 = 0;
			}
		}
		FUN_006A6290(PlayerPtr->CurBuildings > 0);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		const auto button = YR::Common::SidebarButton(input, KN_BUTTON, 101, 2);
		const auto tab = YR::Common::SidebarButton(input, KN_BUTTON, 203, STRIPS);
		const auto play = [](int id) { YR::Common::PlaySound(id); };
#else
		const int button = input == (102 | KN_BUTTON) ? 1 : input == (101 | KN_BUTTON) ? 0 : -1;
		const int tab = input >= (203 | KN_BUTTON) && input < (207 | KN_BUTTON) ? input - (203 | KN_BUTTON) : -1;
		const auto play = [](int id) { VocClass::PlayGlobal(id, 1.0f, 0x2000, NULL); };
#endif
		if (button >= 0) {
			play(Rule->GUIMainButtonSound);
			if (button == 1) Sell_Mode_Control(-1);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			else if (!GameExtensions::Battle::Advice::Toggle(GameExtensions::Battle::Advice::RepairState(PlayerPtr),GameExtensions::Modules::Input)) Repair_Mode_Control(-1);
#else
			else Repair_Mode_Control(-1);
#endif
		} else if (tab >= 0) {
			SetTab(tab);
			play(Rule->GUITabSound);
		} else {
			const int key = input & ~KN_UNK;
			if (key == (Upgrade.ID | KN_BUTTON)) {
				Upgrade.IsPressed = false;
				play(Column[ActiveTabIndex].Page(false) ? Rule->GUITabSound : Rule->ScoldSound);
			} else if (key == (Waypoint.ID | KN_BUTTON)) {
				Waypoint.IsPressed = false;
				play(Column[ActiveTabIndex].Page(true) ? Rule->GUITabSound : Rule->ScoldSound);
			}
		}
		bool redraw = false;
		for (int index = 0; index < STRIPS; index++) {
			if (TabButtons[index].AI()) redraw = true;
		}
		if (redraw) {
			IsToRedraw = true;
			IsToBlitSidebar = true;
			Map.IsForceCompleteRedraw = true;
			Flag_To_Redraw();
		}
	}
	if (!IsSellMode && Power.IsOn) Power.Turn_Off();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const int automatic=GameExtensions::Battle::Advice::RepairState(PlayerPtr);
	if (automatic==1 && !Repair.IsOn) Repair.Turn_On();
	else if ((automatic==0 || (automatic<0 && !IsRepairMode)) && Repair.IsOn) Repair.Turn_Off();
#else
	if (!IsRepairMode && Repair.IsOn) Repair.Turn_Off();
#endif
	BASECLASS::AI(input, xy);
}

// FUNCTION: GAMEMD 0x006A7D20
void SidebarClass::Recalc(void)
{
	bool redraw = false;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	GameExtensions::SWBar::SyncRouting();
	const bool previous = LineUI::Filtered();
	const bool mapped = LineUI::mapped;
	const int selected = LineUI::Selection();
	const bool changed = selected != LineUI::selected;
	LineUI::selected = selected;
	if (!previous && LineUI::Filtered()) LineUI::priorTab = ActiveTabIndex;
	const int initial = ActiveTabIndex;
	LineUI::mapped = false;
	if (PlayerPtr && GameExtensions::RulesActive()) GameExtensions::Lines::AddIcons(*PlayerPtr);
#if defined(YR_X64_DX11)
	YR::Display::vehiclePages.Begin();
#endif
#endif
	for (int index = 0; index < STRIPS; index++) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (!previous && LineUI::Filtered()) LineUI::priorTop[index] = Column[index].TopIndex;
		LineUI::views[index].Reset();
#if defined(YR_X64_DX11)
		GameExtensions::Collections::ClearTab(index);
#endif
#endif
		if (Column[index].Recalc() && index == ActiveTabIndex) {
			Column[index].IsToRedraw = true;
			redraw = true;
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		LineUI::mapped |= LineUI::views[index].Mapped();
#endif
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#if defined(YR_X64_DX11)
	if (GameExtensions::Yard::Layout().six)
		YR::Display::vehiclePages.Finish(LineUI::Visible(3,Column[3].BuildableCount));
#endif
	if (previous || LineUI::Filtered() || mapped || LineUI::mapped) {
#if defined(YR_X64_DX11)
		if (changed) YR::Display::quickBar.drag = -1;
#endif
		const int rows = Map.Max_Visible(), columns = Sidebar_Grid_Columns();
		int first = -1;
		for (int tab = 0; tab < STRIPS; ++tab) {
			auto& strip = Column[tab];
			if (changed) {
				strip.IsScrolling = false;
				strip.Scroller = 0;
				strip.TopIndex = LineUI::Filtered() ? 0 : LineUI::priorTop[tab];
			}
			const int count = LineUI::Visible(tab,strip.BuildableCount);
			const int last = (count + columns - 1) / columns - rows;
			strip.TopIndex = (std::min)(strip.TopIndex,(std::max)(0,last));
			if (count) {
				if (first < 0) first = tab;
				TabButtons[tab].Enable();
			} else TabButtons[tab].Disable();
		}
		auto visible = [&](int tab) {
			return unsigned(tab) < STRIPS && LineUI::Visible(tab,Column[tab].BuildableCount) > 0;
		};
		// Prefer the producer's own pages when entering, but keep the
		// player's current page (including public powers) on later refreshes.
		int target = previous && !LineUI::Filtered() ? LineUI::priorTab : initial;
		if (LineUI::Filtered() && !visible(target)) {
			target = first;
		}
		if (visible(target)) SetTab(target);
		else if (first >= 0) SetTab(first);
		UpdateScrollButtons();
		IsForceCompleteRedraw = true;
		redraw = true;
	}
#endif
	if (redraw) {
		IsToRedraw = true;
		Flag_To_Redraw();
	}
}

void Stop_Ingame_Movie(void);

// FUNCTION: GAMEMD 0x006A7D70
bool SidebarClass::Activate(int control)
{
	bool old = IsSidebarActive;

	if (Session.Play && Session.Type != GAME_NORMAL && Session.Type != GAME_SKIRMISH) {
		return(old);
	}

	switch (control) {
		case -1:
			IsSidebarActive = IsSidebarActive == false;
			break;

		case 1:
			IsSidebarActive = true;
			break;

		default:
		case 0:
			IsSidebarActive = false;
			break;
	}

	bool changed = IsSidebarActive != old;
	if (changed) {
		Set_Buttons(IsSidebarActive);
		if (IsSidebarActive) {
			Reposition_Sidebar();
			IsToRedraw = true;
			Power.Zap();
			Add_A_Button(Power);
			Repair.Zap();
			Add_A_Button(Repair);
			for (int index = 0; index < STRIPS; index++) {
				TabButtons[index].Zap();
				TabButtons[index].IsPressed = false;
				Add_A_Button(TabButtons[index]);
			}
			Upgrade.Zap();
			Map.Add_A_Button(Upgrade);
			Waypoint.Zap();
			Map.Add_A_Button(Waypoint);
			Background.Zap();
			Add_A_Button(Background);
			RadarButton.Zap();
			Add_A_Button(RadarButton);
			for (int strip = 0; strip < STRIPS; strip++) {
				Column[strip].TopIndex = 0;
				if (Column[strip].BuildableCount > 0) {
					TabButtons[strip].Enable();
				}
			}
			TabButtons[ActiveTabIndex].Turn_On();
			StripClass & current = Column[ActiveTabIndex];
			current.AllowedToDraw = true;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			int count = GetVisibleCameoCount();
#else
			int count = Max_Visible() * 2;
#endif
			for (int added = 0; added < count; added++) {
				StripClass::SelectButton[current.ID * StripClass::SELECT_STRIDE + added].Zap();
				Map.Add_A_Button(StripClass::SelectButton[current.ID * StripClass::SELECT_STRIDE + added]);
			}
			Map.IsForceCompleteRedraw = true;
			UpdateScrollButtons();
		} else {
			Stop_Ingame_Movie();
			Remove_A_Button(Power);
			Remove_A_Button(Repair);
			Remove_A_Button(Background);
			for (int index = 0; index < STRIPS; index++) {
				Remove_A_Button(TabButtons[index]);
			}
			Remove_A_Button(Upgrade);
			Remove_A_Button(Waypoint);
			StripClass & current = Column[ActiveTabIndex];
			for (int slot = 0; slot < StripClass::SELECT_STRIDE; slot++) {
				Map.Remove_A_Button(StripClass::SelectButton[current.ID * StripClass::SELECT_STRIDE + slot]);
			}
			Remove_A_Button(RadarButton);
		}
		Flag_To_Redraw(GS_REDRAW_ALL);
	}
	return(changed);
}

// FUNCTION: GAMEMD 0x006A8080
int SidebarClass::Cameos_Width(int count)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	return YR::Display::Sidebar_Column_Position(DAT_00B0B4FC, Sidebar_Grid_Columns(), count);
#else
	return DAT_00B0B4FC * count;
#endif
}

// FUNCTION: GAMEMD 0x006A8090
int SidebarClass::Cameos_Height(int count)
{
	return DAT_00B0B500 * count + 1;
}

// FUNCTION: GAMEMD 0x006A80A0
SidebarClass::StripClass::StripClass(InitClass const &) :
	X(0),
	Y(0),
	ObjectRect(RECT_NONE),
	ID(0),
	IsToRedraw(true),
	IsBuilding(false),
	IsScrollingDown(false),
	IsScrolling(false),
	Flasher(-1),
	TopIndex(0),
	Scroller(0),
	Slid(0),
	LastSlid(0),
	BuildableCount(0)
{
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
	for (int index = 0; index < MAX_BUILDABLES; index++) {
		Buildables[index].BuildableID = 0;
		Buildables[index].BuildableType = RTTI_NONE;
		Buildables[index].IsAlt = 0;
		Buildables[index].Factory = NULL;
	}
#endif
}

// FUNCTION: GAMEMD 0x006A8160
void SidebarClass::StripClass::One_Time(int)
{
	FileSystem::DARKEN_SHP = FileSystem::LoadFile("DARKEN.SHP", false);
}

// FUNCTION: GAMEMD 0x006A8180
ShapeSet const * SidebarClass::StripClass::Get_Special_Cameo(SuperWeaponType type)
{
	if ((unsigned)type < (unsigned)SuperWeaponTypes.Count()) {
		return SuperWeaponTypes[type]->CameoData;
	}
	return NULL;
}

// FUNCTION: GAMEMD 0x006A81B0
void SidebarClass::StripClass::Init_Clear(void)
{
	IsScrollingDown = false;
	IsScrolling = false;
	IsBuilding = false;
	Flasher = -1;
	TopIndex = 0;
	Slid = 0;
	BuildableCount = 0;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	Buildables.clear();
#else
	for (int index = 0; index < MAX_BUILDABLES; index++) {
		Buildables[index].BuildableID = 0;
		Buildables[index].BuildableType = RTTI_NONE;
		Buildables[index].IsAlt = 0;
		Buildables[index].Factory = NULL;
		Buildables[index].unknown_10 = 0;
		Buildables[index].Progress.Set_Rate(0);
		Buildables[index].Progress.Set_Stage(0);
		Buildables[index].FlashEndFrame = 0;
	}
#endif
}

// FUNCTION: GAMEMD 0x006A8220
void SidebarClass::StripClass::Init_IO(int id)
{
	ID = id;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	int columns = Sidebar_Grid_Columns();
#else
	const int columns = 2;
#endif
	int rows = Map.Max_Visible();
	for (int row = 0; row < rows; row++) {
		for (int col = 0; col < columns; col++) {
			int slot = row * columns + col;
			SelectClass & g = SelectButton[ID * SELECT_STRIDE + slot];
			g.ID = 202;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			g.X = Map.Column[ID].X + SidebarClass::Cameos_Width(col);
			g.Width = Sidebar_Cameo_Width(col);
			g.Height = Sidebar_Cameo_Height();
#else
			g.X = Map.Column[ID].X + DAT_00B0B4FC * col;
			g.Width = 60;
			g.Height = 48;
#endif
			g.Y = Map.Column[ID].Y + Cameos_Height(row);
			g.Set_Owner(*this, slot);
		}
	}
}

// FUNCTION: GAMEMD 0x006A8330
void SidebarClass::StripClass::Activate(void)
{
	int count = Map.GetVisibleCameoCount();
	for (int index = 0; index < count; index++) {
		SelectButton[ID * SELECT_STRIDE + index].Zap();
		Map.Add_A_Button(SelectButton[ID * SELECT_STRIDE + index]);
	}
	Map.IsForceCompleteRedraw = true;
}

// FUNCTION: GAMEMD 0x006A83E0
void SidebarClass::StripClass::Deactivate(void)
{
	for (int index = 0; index < SELECT_STRIDE; index++) {
		Map.Remove_A_Button(SelectButton[ID * SELECT_STRIDE + index]);
	}
}

TechnoTypeClass const * __fastcall Fetch_Techno_Type(RTTIType type, int id);

#if defined(YR_X64_DX11)
// Use the same visible entries as StripClass::Draw_It, including pinned
// shortcuts and production-line filters. No scan over types or world objects.
YR::Tutorial::Box YR::Tutorial::SidebarTarget(const Target& t,Box screen,bool& enabled) noexcept
{
	using namespace YR::Display;
	using Strip = SidebarClass::StripClass;
	if (!Map.IsSidebarActive || Debug_Map || !PlayerPtr || !Scen) return {};
	const auto& radar = floatingRadar;
	const auto& grid = buildGrid;
	const bool detached = Floating_Radar();
	const int left = Sidebar_Screen_Left();
	const int lift = int(battlePresentation.radarLift);
	auto project = [&](Box b) { return detached ? Floating(b,radar,lift) : Docked(b,left); };
	auto gadget = [](const GadgetClass& b) { return Box{b.X-SidebarRect.X,b.Y,b.Width,b.Height}; };
	enabled = true;
	if (t.kind==Kind::Sidebar) {
		if (detached) {
			if (grid.columns && !grid.slide) return {grid.left,grid.top,grid.width,grid.height};
			return radar.hidden ? Box{} : Box{radar.left,-lift,radar.width,radar.height};
		}
		return {left,0,Sidebar_Screen_Width(),screen.h};
	}
	if (t.kind==Kind::Radar) {
		const auto& r = Map.RadarRect;
		return project({r.X,r.Y,r.Width,r.Height});
	}
	if (t.kind==Kind::Credits) return project({0,0,SidebarDesignWidth,38});
	if (Observer_Sidebar()) return {};
	if (t.kind==Kind::Power) {
		if (detached) return radar.hidden || lift ? Box{} : Box{radar.left,0,radar.width,radar.gauge};
		return project({AresUI::Style(Scen->PlayerSideIndex)==0 ? 5 : 0,SidebarRect.Y+69,8,DAT_00B0B504});
	}
	if (t.kind==Kind::Repair || t.kind==Kind::Sell) {
		const auto& b = t.kind==Kind::Repair ? SidebarClass::Repair : SidebarClass::Power;
		enabled = b.Is_Enabled();
		return project(gadget(b));
	}
	if (t.kind==Kind::Tab) {
		if (detached && grid.six) {
			enabled = (grid.available & (1u<<t.id))!=0;
			return Tab({},grid,t.id,radar.sourceHeight);
		}
		if (unsigned(t.id)>=4) return {};
		const auto& b = SidebarClass::TabButtons[t.id];
		enabled = b.Is_Enabled();
		return detached ? Tab(gadget(b),grid,t.id,radar.sourceHeight) : project(gadget(b));
	}
	if (t.kind!=Kind::Cameo || (detached && (!grid.columns || grid.slide))) return {};
	const int count = detached ? grid.lower.first + grid.lower.count : Map.GetVisibleCameoCount();
	auto at = [&](int slot) -> Box {
		if (slot<0 || slot>=count || slot>=Strip::SELECT_STRIDE) return {};
		const auto item = detached ? grid.Entry(slot) : GridEntry{Map.ActiveTabIndex,slot};
		if (unsigned(item.tab)>=SidebarClass::STRIPS) return {};
		const auto& strip = Map.Column[item.tab];
		if (!detached && strip.IsScrolling) return {};
		int index = detached ? item.index : int(item.index)+strip.TopIndex*Sidebar_Grid_Columns();
		if (!detached || slot>=grid.upper.count) index=LineUI::Source(item.tab,index,strip.BuildableCount);
		if (unsigned(index)>=unsigned(strip.BuildableCount) || size_t(index)>=strip.Buildables.size()) return {};
		const auto& entry=strip.Buildables[index];
		if (entry.BuildableType==RTTI_SPECIAL || entry.BuildableID<0) return {};
		const auto* type=Fetch_Techno_Type(entry.BuildableType,entry.BuildableID);
		if (!type || !Equal(t.key,type->Name())) return {};
		if (detached) return Icon(grid,slot);
		return project(gadget(Strip::SelectButton[item.tab*Strip::SELECT_STRIDE+slot]));
	};
	// Cache a slot number, never a type/strip pointer. Revalidate its identity
	// after scrolling, production changes, filters and sidebar layout changes.
	if (auto hit=at(observed.lastSlot)) return hit;
	observed.lastSlot=-1;
	if (observed.searched) return {};
	observed.searched=true;
	for (int slot=0;slot<count && slot<Strip::SELECT_STRIDE;++slot) {
		if (auto hit=at(slot)) {
			observed.lastSlot=slot;
			return hit;
		}
	}
	return {};
}
#endif

// FUNCTION: GAMEMD 0x006A8420
bool SidebarClass::StripClass::SortsBefore(RTTIType type, int id, RTTIType otherType, int otherId)
{
	TechnoTypeClass const * left = Fetch_Techno_Type(type, id);
	TechnoTypeClass const * right = Fetch_Techno_Type(otherType, otherId);

	if (otherType == RTTI_NONE) {
		return true;
	}

	bool leftSpecial = (type == RTTI_SPECIAL || type == RTTI_SUPERWEAPON || type == RTTI_SUPERWEAPONTYPE);
	bool rightSpecial = (otherType == RTTI_SPECIAL || otherType == RTTI_SUPERWEAPON || otherType == RTTI_SUPERWEAPONTYPE);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const AbstractTypeClass* leftEntry = left;
	const AbstractTypeClass* rightEntry = right;
	if (leftSpecial && unsigned(id) < unsigned(SuperWeaponTypes.Count())) leftEntry = SuperWeaponTypes[id];
	if (rightSpecial && unsigned(otherId) < unsigned(SuperWeaponTypes.Count())) rightEntry = SuperWeaponTypes[otherId];
	if (!leftEntry || !rightEntry) return leftEntry != nullptr;
	const int country = PlayerPtr && PlayerPtr->Class ? int(PlayerPtr->Class->House) : -1;
	if (const auto rank = GameExtensions::CameoOrder::Priority(*leftEntry, *rightEntry, country)) return rank < 0;
#endif
	bool leftTech, leftAir, leftNaval, leftNormal, rightTech, rightAir, rightNaval, rightNormal;
	int leftCost, rightCost;
	wchar_t const * leftName;
	wchar_t const * rightName;

	if (leftSpecial && rightSpecial) {
		SuperWeaponTypeClass * a = SuperWeaponTypes[id];
		SuperWeaponTypeClass * b = SuperWeaponTypes[otherId];
		if (a->RechargeTime < b->RechargeTime) {
			return true;
		}
		if (a->RechargeTime > b->RechargeTime) {
			return false;
		}
		leftName = a->UIName;
		rightName = b->UIName;
		goto compare_names;
	}

	if (!leftSpecial && !rightSpecial) {
		int side = PlayerPtr->Class->Side;
		bool leftOwn = (side == left->AIBasePlanningSide);
		bool rightOwn = (side == right->AIBasePlanningSide);
		if (leftOwn && !rightOwn) {
			return true;
		}
		if (!leftOwn && rightOwn) {
			return false;
		}
	}

	leftTech = (type == RTTI_UNITTYPE || type == RTTI_AIRCRAFTTYPE);
	leftAir = leftTech && left->ConsideredAircraft;
	leftNaval = leftTech && left->Naval;
	leftNormal = !leftAir && !leftNaval;

	rightTech = (otherType == RTTI_UNITTYPE || otherType == RTTI_AIRCRAFTTYPE);
	rightAir = rightTech && right->ConsideredAircraft;
	rightNaval = rightTech && right->Naval;
	rightNormal = !rightAir && !rightNaval;

	if (leftSpecial) {
		if (rightAir || rightNaval || rightNormal) {
			return true;
		}
	} else if (leftNormal) {
		if (rightSpecial) {
			return false;
		}
		if (rightAir || rightNaval) {
			return true;
		}
	} else if (leftAir) {
		if (rightSpecial) {
			return false;
		}
		if (rightNormal) {
			return false;
		}
		if (rightNaval) {
			return true;
		}
	} else if (leftNaval) {
		if (rightSpecial) {
			return false;
		}
		if (rightNormal || rightAir) {
			return false;
		}
	}

	if (left->Level < right->Level) {
		return true;
	}
	if (left->Level > right->Level) {
		return false;
	}
	leftCost = left->Cost_Of(PlayerPtr);
	rightCost = right->Cost_Of(PlayerPtr);
	if (leftCost < rightCost) {
		return true;
	}
	if (leftCost > rightCost) {
		return false;
	}
	leftName = left->UIName;
	rightName = right->UIName;
compare_names:
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (const auto rank = GameExtensions::CameoOrder::Name(*leftEntry, *rightEntry)) return rank < 0;
#endif
	if (wcscmp(leftName, rightName) > 0) {
		return false;
	}
	return true;
}

// FUNCTION: GAMEMD 0x006A87F0
bool SidebarClass::StripClass::Add(RTTIType type, int id)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (type == RTTI_SPECIAL && (!PlayerPtr || unsigned(id) >= unsigned(PlayerPtr->SuperWeapon.Count()) ||
		!AresSW::Visible(*PlayerPtr->SuperWeapon[id]))) return false;
	{
#else
	if (BuildableCount <= MAX_BUILDABLES) {
#endif
		for (int index = 0; index < BuildableCount; index++) {
			if (Buildables[index].BuildableType == type && Buildables[index].BuildableID == id) {
				return false;
			}
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (type != RTTI_SPECIAL) {
			auto *choice = Fetch_Techno_Type(type, id);
			// A native airport Jumpjet keeps its UnitType ID on the card but
			// uses the same producer category here as admission and PLACE.
			auto *count = choice && PlayerPtr ?
				PlayerPtr->Factory_Counter(GameExtensions::Airport::Kind(*choice), choice->Naval) : nullptr;
			if ((!count || *count <= 0) && !LineUI::Routed(choice)) return false;
		}
#endif
		if (!ScenarioInit && type != RTTI_SPECIAL) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			YR::Common::Announce("EVA_NewConstructionOptions");
#else
			VoxClass::Play("EVA_NewConstructionOptions");
#endif
		}
		FUN_006A8710(type, id);
		IsToRedraw = true;
		Map.IsForceCompleteRedraw = true;
		return true;
	}
	return false;
}

// FUNCTION: GAMEMD 0x006A8860
bool SidebarClass::StripClass::Scroll(bool up, int amount)
{
	if (up) {
		if (!TopIndex) {
			return false;
		}
		Scroller -= amount;
	} else {
		int rows = Map.Max_Visible();
		if (Observer_Sidebar()) {
			if (TopIndex + rows / 2 >= Map.DiplomacyNumHouses) {
				return false;
			}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		} else if ((TopIndex + rows) * Sidebar_Grid_Columns() >= LineUI::Visible(ID, BuildableCount)) {
#else
		} else if ((TopIndex + rows) * 2 >= BuildableCount) {
#endif
			return false;
		}
		Scroller += amount;
	}
	return true;
}

// FUNCTION: GAMEMD 0x006A8920
bool SidebarClass::StripClass::Scroll(bool up)
{
	return Scroll(up, 1);
}

// FUNCTION: GAMEMD 0x006A89E0
bool SidebarClass::StripClass::Page(bool up)
{
	int amount = Map.Max_Visible();
	if (Observer_Sidebar()) {
		amount = 1;
	}
	return Scroll(up, amount);
}

// FUNCTION: GAMEMD 0x006A8B10
void SidebarClass::StripClass::Flag_To_Redraw(void)
{
	IsToRedraw = true;
	Map.Flag_To_Redraw();
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
wchar_t DAT_00B07BC4[66];
#else
unsigned short DAT_00B07BC4[66];
#endif

int DAT_00B0B514;
void __fastcall FUN_00734250(BuildingClass * building);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
// Probe the perimeter of owned anchors, newest first by default. Only a completed local
// order requests this. Invalid candidates never change the cursor or order.
static Cell AutomaticSite(HouseClass& owner,BuildingTypeClass& part,int gap)
{
	if (gap<0 || gap>=MAP_CELL_W || gap>=MAP_CELL_H) return CELL_NONE;
	const auto* cells=part.Occupy_List(true);
	if (!cells || *cells==REFRESH_EOL) return CELL_NONE;
	const int w=part.Width(), h=part.Height(false);
	if (w<=0 || h<=0) return CELL_NONE;
	const bool forms=GameExtensions::RuleViews::HasForms(&part);
	auto legal=[&](Cell origin) {
		auto* shape=&part;
		if (forms) {
			const auto center=origin+Cell((w-1)/2,(h-1)/2);
			shape=GameExtensions::Placing::SelectAt(part,center);
			if (!GameExtensions::Placing::CheckRange(owner,part,center)) return false;
			origin=center-Cell((shape->Width()-1)/2,(shape->Height(false)-1)/2);
		}
		const auto* footprint=shape->Occupy_List(true);
		const int width=shape->Width(),height=shape->Height(false);
		if (!footprint || *footprint==REFRESH_EOL || width<=0 || height<=0 || !Map.In_Radar(origin) ||
			!Map.In_Radar(origin+Cell(width-1,height-1)) || !shape->Legal_Placement(origin,&owner) ||
			!Map.Passes_Shroud_Check(shape,HousesType(owner.HeapID),footprint,origin) ||
			!Map.Passes_Proximity_Check(shape,HousesType(owner.HeapID),footprint,origin)) return false;
		if (!gap) return true;
		// A concave footprint may contain a perfectly legal courtyard.
		// Only occupied offsets contribute to the Chebyshev margin.
		if (shape->CustomFoundation) {
			for (auto* p=footprint;*p!=REFRESH_EOL;++p) {
				const auto cell=origin+*p;
				for (int y=-gap;y<=gap;++y) for (int x=-gap;x<=gap;++x) {
					const auto at=cell+Cell(x,y);
					if ((x || y) && Map.Is_Valid(at) && Map[at].Cell_Building()) return false;
				}
			}
			return true;
		}
		for (int dy=-gap;dy<height+gap;++dy) {
			for (int dx=-gap;dx<width+gap;++dx) {
				if (dx>=0 && dx<width && dy>=0 && dy<height) continue;
				const auto at=origin+Cell(dx,dy);
				if (Map.Is_Valid(at) && Map[at].Cell_Building()) return false;
			}
		}
		return true;
	};
	const int count=owner.Buildings.Count();
	const int order=GameExtensions::B2::SiteOrder(part.Fetch_Heap_ID(),owner.HeapID,count);
    // A yard rally is a preference, never authority to bypass placement checks.
    // Restrict the search to the existing roster and legal building perimeters.
    // No rally keeps the original first-success order and early exit.
    Cell desired=CELL_NONE;
    for (int i=0;i<owner.ConYards.Count();++i) {
        auto* yard=owner.ConYards[i];
        if (!yard || yard->House!=&owner || !yard->Class || !yard->IsActive || yard->IsInLimbo ||
            yard->Strength<=0 || yard->Get_Mission()==MISSION_DECONSTRUCTION) continue;
        const bool secondary=part.BuildCat==5 && GameExtensions::RuleViews::HasSecondaryRallyPoint(yard->Class);
        AbstractClass* target=secondary ? yard->SecondaryRally : yard->ArchiveTarget;
        // Defense falls back to this yard rather than the civilian rally.
        if (!target && secondary) target=yard;
        if (!target || !Map.In_Radar(target->Center_Coord())) continue;
        if (desired==CELL_NONE || yard->IsLeader) desired=target->Center_Coord().As_Cell();
        if (yard->IsLeader) break;
    }
    Cell best=CELL_NONE;
    int bestDistance=INT_MAX;
    if (desired!=CELL_NONE) {
        desired=desired-Cell(w/2,h/2);
        if (legal(desired)) return desired;
    }
	for (int n=0;n<count;++n) {
		auto* base=owner.Buildings[GameExtensions::Client::Anchor(order,n,count)];
		if (!base || base->House!=&owner || !base->Class || !base->IsActive || base->IsInLimbo ||
			base->Strength<=0 || base->Get_Mission()==MISSION_DECONSTRUCTION ||
			(!base->Class->IsBase && !part.IsCanPlaceAnywhere)) continue;
		const auto pos=base->Get_Cell();
		const int left=pos.X-w-gap, right=pos.X+base->Class->Width()+gap;
		const int top=pos.Y-h-gap, bottom=pos.Y+base->Class->Height(false)+gap;
        if (desired!=CELL_NONE && best!=CELL_NONE) {
            // Lower bound from the anchor rectangle skips entire farther perimeters.
            const int dx=std::clamp(int(desired.X),left,right)-desired.X;
            const int dy=std::clamp(int(desired.Y),top,bottom)-desired.Y;
            if (dx*dx+dy*dy>=bestDistance) continue;
        }
		Cell found=CELL_NONE;
		if (GameExtensions::Client::Perimeter(order,left,right,top,bottom,[&](int x,int y) {
			found=Cell(x,y);
            if (desired==CELL_NONE) return legal(found);
            const int dx=x-desired.X,dy=y-desired.Y;
            const int distance=dx*dx+dy*dy;
            if (distance<bestDistance && legal(found)) {
                best=found;
                bestDistance=distance;
                return distance<=1;
            }
            return false;
		})) return found;
	}
	return best;
}
bool ProductionAdmission::AutoPlace(FactoryClass& f,bool independent)
{
	using namespace GameExtensions;
	if (!PlayerPtr || f.Get_House()!=PlayerPtr || Session.Play || Map.PendingObjectPtr || !RulesActive() ||
		!f.Has_Completed() || Core::AwaitingExit(f) || Core::Fabricating(f)) return false;
	auto* product=f.Get_Object();
	if (!product || !product->IsInLimbo || product->House!=PlayerPtr || product->Fetch_RTTI()!=RTTI_BUILDING) return false;
	auto* job=static_cast<BuildingClass*>(product);
	auto* part=job->Class;
	if (!part || Placing::Waiting(*job)) return false;
	const bool upgrade=RuleViews::AutoUpgrade(*part);
	const int gap=RuleViews::AutoBuildingGap(*part);
	if (!upgrade && gap<0) return false;
	const int id=independent ? Lines::EncodePlacement(job->Fetch_ID()) : part->HeapID;
	if (id==-1 || (independent && Lines::ReadyBuilding(*PlayerPtr,job->Fetch_ID()).factory!=&f)) return false;
	Cell host=upgrade ? PlayerPtr->Where_To_Place_Upgrade(part) : AutomaticSite(*PlayerPtr,*part,gap);
	if (host==CELL_NONE) return false;
	const int previous=job->PlacementForm;
	if (!upgrade && RuleViews::HasForms(part)) {
		const auto center=host+Cell((part->Width()-1)/2,(part->Height(false)-1)/2);
		auto* form=Placing::SelectAt(*part,center);
		host=center-Cell((form->Width()-1)/2,(form->Height(false)-1)/2);
		if (!Placing::CheckRange(*PlayerPtr,*part,center) || !form->Legal_Placement(host,PlayerPtr) ||
			!Map.Passes_Shroud_Check(form,HousesType(PlayerPtr->HeapID),form->Occupy_List(true),host) ||
			!Placing::Prepare(*job,form)) return false;
	}
	if (OutList.Add(EventClass(job->Owner(),EventClass::PLACE,RTTI_BUILDING,id,part->Naval,host))) return true;
	job->PlacementForm=previous;
	return false;
}
#endif

// FUNCTION: GAMEMD 0x006A8B30
bool SidebarClass::StripClass::AI(KeyNumType & input, Point2D const & xy)
{
	bool redraw = false;
	if (!IsScrolling && Scroller) {
		int rows = Map.Max_Visible();
		int count = BuildableCount;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		count = LineUI::Visible(ID,count);
		int columns = Sidebar_Grid_Columns();
		int visible = rows * columns;
#else
		int columns = 2;
		int visible = rows * 2;
#endif
		if (Observer_Sidebar()) {
			count = Map.DiplomacyNumHouses;
			rows /= 2;
			columns = 1;
			visible = rows;
		}
		if (count <= visible) {
			Scroller = 0;
		} else if (Scroller < 0) {
			if (!TopIndex) {
				Scroller = 0;
			} else {
				Scroller++;
				IsScrollingDown = false;
				IsScrolling = true;
				TopIndex--;
				Slid = 0;
			}
		} else if ((TopIndex + rows) * columns >= count) {
			Scroller = 0;
		} else {
			Scroller--;
			Slid = DAT_00B0B500;
			IsScrollingDown = true;
			IsScrolling = true;
		}
	}
	if (IsScrolling) {
		if (IsScrollingDown) {
			Slid -= DAT_00B0B514;
			if (Slid <= 0) {
				IsScrolling = false;
				Slid = 0;
				TopIndex++;
			}
		} else {
			Slid += DAT_00B0B514;
			if (Slid >= DAT_00B0B500) {
				IsScrolling = false;
				Slid = 0;
			}
		}
		redraw = true;
	}
	if (Flasher != -1) {
		if (Graphic_Logic()) {
			redraw = true;
			if (Fetch_Stage() >= 7) {
				Set_Rate(0);
				Set_Stage(0);
				Flasher = -1;
			}
		}
	}
	bool flash_active = Map.unknown_53A0 > Frame;
	if (flash_active) {
		redraw = true;
	}
	bool building_tab = ID == 0 || ID == 1;
	if (building_tab) {
		for (int index = 0; index < BuildableCount; index++) {
			if (Buildables[index].BuildableType == RTTI_SPECIAL) {
				SuperClass * super = PlayerPtr->SuperWeapon[Buildables[index].BuildableID];
				if (super && super->ShouldFlashTab()) {
					goto flash;
				}
			} else {
				FactoryClass * factory = Buildables[index].Factory;
				if (factory && factory->Has_Completed()) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					if (GameExtensions::Core::AwaitingExit(*factory)) continue;
#endif
					TechnoClass * object = factory->Get_Object();
					if (object && object->Fetch_RTTI() == RTTI_BUILDING) {
						goto flash;
					}
				}
			}
		}
		TabButtons[ID].StopFlashing();
	}
	goto building;
flash:
	{
		int frame = Frame;
		int length = 10 - frame % 10;
		TabButtons[ID].StartFlashing(10, length, ((frame + length) / 10) % 2 == 0);
		Map.IsForceCompleteRedraw = true;
		Map.Flag_To_Redraw();
	}
building:
	if (IsBuilding) {
		for (int index = 0; index < BuildableCount; index++) {
			FactoryClass * factory = Buildables[index].Factory;
			bool changed = factory && factory->Has_Changed();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (!changed && factory && Frame%90==0 && Buildables[index].BuildableType==RTTI_BUILDINGTYPE)
				ProductionAdmission::AutoPlace(*factory,false);
#endif
			if (changed) {
				redraw = true;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
                bool completed = !GameExtensions::Core::AwaitingExit(*factory) &&
                    YR::Common::Production::Engine::Orders::State(*factory) == YR::Common::Production::Phase::Ready;
#else
                bool completed = factory->Has_Completed();
#endif
				if (completed) {
					TechnoClass * pending = factory->Get_Object();
					if (pending) {
						switch (pending->Fetch_RTTI()) {
						case RTTI_BUILDING: {
							VoxClass::Play("EVA_ConstructionComplete");
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
							if (ProductionAdmission::AutoPlace(*factory,false)) break;
							if (pending->IsInLimbo)
#endif
								FUN_00734250(As_Building(pending));
							break;
						}
						case RTTI_UNIT:
						case RTTI_AIRCRAFT:
						case RTTI_INFANTRY:
							// PLACE with id -1 names a queue, not a product.
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
							OutList.Add(EventClass(pending->Owner(), EventClass::PLACE,
								GameExtensions::Airport::Native(*pending->Techno_Type_Class()) ? RTTI_AIRCRAFT : pending->Fetch_RTTI(), -1,
#else
							OutList.Add(EventClass(pending->Owner(), EventClass::PLACE, pending->Fetch_RTTI(), -1,
#endif
								pending->Techno_Type_Class()->Naval, CELL_NONE));
							Buildables[index].unknown_10 = 0;
							break;
						}
					}
				}
			}
		}
	}
	for (int index = 0; index < BuildableCount; index++) {
		if (Buildables[index].unknown_10 == 1) {
			FactoryClass * factory = Buildables[index].Factory;
			if (factory && (!factory->Is_Building() || factory->Is_On_Hold())) {
				Buildables[index].Progress.Set_Rate(0);
				Buildables[index].Progress.Set_Stage(0);
			}
			bool advanced = Buildables[index].Progress.Graphic_Logic();
			if (advanced) {
				redraw = true;
				if (Buildables[index].Progress.Fetch_Stage() >= 53) {
					Buildables[index].Progress.Set_Rate(0);
				}
			}
		}
	}
	if (AllowedToDraw && Observer_Sidebar()) {
		for (int index = 0; index < Map.DiplomacyNumHouses; index++) {
			HouseClass * house = Map.DiplomacyHouses[index];
			if (house) {
				if (Map.unknown_550C && Session.Type == GAME_INTERNET) {
					Ladder * stats = FUN_0077DA50(house->UIName);
					if (stats) {
						Map.DiplomacyRung[index] = stats->rung;
						Map.DiplomacyPoints[index] = stats->points;
						Map.DiplomacyWins[index] = stats->wins;
						Map.DiplomacyLosses[index] = stats->losses;
						Map.DiplomacyDisconnects[index] = stats->disconnects;
						Map.DiplomacyWinStreak[index] = stats->win_streak;
						delete stats;
						redraw = true;
					}
				}
				if (Map.DiplomacyKills[index] != Kills_Of(house) ||
					Map.DiplomacyOwned[index] != Owned_Of(house) ||
					Map.DiplomacyCredits[index] != Money_Of(house) ||
					Map.DiplomacyColors[index] != Color_Of(house)) {
					redraw = true;
					Map.DiplomacyKills[index] = Kills_Of(house);
					Map.DiplomacyOwned[index] = Owned_Of(house);
					Map.DiplomacyCredits[index] = Money_Of(house);
					Map.DiplomacyColors[index] = Color_Of(house);
				}
			}
		}
		Map.unknown_550C = false;
	}
	if (redraw) {
		Map.RepaintSidebar(Map.ActiveTabIndex);
		Flag_To_Redraw();
		Map.IsForceCompleteRedraw = true;
		IsToBlitSidebar = true;
	}
	return redraw;
}

#if defined(YR_X64_DX11)
// Resolve by slot, matching Help_Text including the floating, grouped build grid.
bool GameExtensions::Tips::Cameo(int slot, const TechnoTypeClass*& type, int& special)
{
	if (slot < 0 || slot >= Sidebar_CameoTooltips) return false;
	int tab = Map.ActiveTabIndex;
	int index = slot;
	const auto& grid = YR::Display::buildGrid;
	if (grid.columns) {
		const auto entry = grid.Entry(slot);
		tab = entry.tab;
		index = entry.index;
	}
	if (unsigned(tab) >= 4) return false;
	const auto& owner = Map.Column[tab];
	if (!grid.columns) index += owner.TopIndex * Sidebar_Grid_Columns();
	if (!grid.columns || slot >= grid.upper.count) index = LineUI::Source(tab,index,owner.BuildableCount);
	if (unsigned(index) >= unsigned(owner.BuildableCount)) return false;
	const auto& item = owner.Buildables[index];
	if (item.BuildableType == RTTI_SPECIAL) special = item.BuildableID;
	else type = Fetch_Techno_Type(item.BuildableType, item.BuildableID);
	return type || special >= 0;
}
#endif

// FUNCTION: GAMEMD 0x006A92E0
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
wchar_t const * SidebarClass::StripClass::Help_Text(int id)
#else
unsigned short const * SidebarClass::StripClass::Help_Text(int id)
#endif
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	int i = LineUI::Source(ID,id + TopIndex * Sidebar_Grid_Columns(),BuildableCount);
#else
	int i = id + TopIndex * 2;
#endif
	if (GameActive) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (i >= 0 && i < BuildableCount) {
#else
		if (i < BuildableCount && BuildableCount < MAX_BUILDABLES) {
#endif
			if (Buildables[i].BuildableType == RTTI_SPECIAL) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				const auto *type = SuperWeaponTypes[Buildables[i].BuildableID];
				if (type->SW.Amount < 0) {
					int cost = type->SW.Amount == INT_MIN ? INT_MAX : -type->SW.Amount;
					if (Map.IsCameoText)
						_snwprintf_s(DAT_00B07BC4, _TRUNCATE, StringTable::LoadString("TXT_MONEY_FORMAT_1", NULL, __FILE__, __LINE__), cost);
					else
						_snwprintf_s(DAT_00B07BC4, _TRUNCATE, StringTable::LoadString("TXT_MONEY_FORMAT_2", NULL, __FILE__, __LINE__), type->UIName, cost);
					return DAT_00B07BC4;
				}
#endif
				return SuperWeaponTypes[Buildables[i].BuildableID]->UIName;
			}
			TechnoTypeClass const * choice = Fetch_Techno_Type(Buildables[i].BuildableType, Buildables[i].BuildableID);
			if (choice) {
				if (Map.IsCameoText) {
					swprintf(DAT_00B07BC4, StringTable::LoadString("TXT_MONEY_FORMAT_1", NULL, "D:\\ra2mdpost\\Sidebar.CPP", 3180), choice->Cost_Of(PlayerPtr));
				} else {
					swprintf(DAT_00B07BC4, StringTable::LoadString("TXT_MONEY_FORMAT_2", NULL, "D:\\ra2mdpost\\Sidebar.CPP", 3182), choice->UIName, choice->Cost_Of(PlayerPtr));
				}
				int n = wcslen(DAT_00B07BC4);
				if (n > 0) {
					wchar_t * text = DAT_00B07BC4;
					do {
						if (*text == L' ') {
							*text = L'\n';
						}
						text++;
					} while (--n);
				}
				return DAT_00B07BC4;
			}
		}
	}
	return NULL;
}

// FUNCTION: GAMEMD 0x006A93F0
void SidebarClass::StripClass::AddButtons(void)
{
	AllowedToDraw = true;
	Activate();
}

// FUNCTION: GAMEMD 0x006A94B0
void SidebarClass::StripClass::RemoveButtons(void)
{
	AllowedToDraw = false;
	Deactivate();
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
// A preview can stay open indefinitely. Its time is unrelated to either
// the foundation clock or the carrier's separate fabrication/deploy clocks.
static bool Uses_Site_Clock(const TechnoTypeClass* type)
{
	return PlayerPtr && type && GameExtensions::Site::UsesSiteClock(*PlayerPtr,*type);
}
#endif

// FUNCTION: GAMEMD 0x006A94F0
int SidebarClass::StripClass::FUN_006A94F0(int index)
{
	int progress = 0;
	if (Buildables[index].Factory) {
		progress = Buildables[index].Factory->Completion();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		auto* f=Buildables[index].Factory;
		auto* obj=f->Get_Object();
		if (GameExtensions::Core::Fabricating(*f) ||
			(obj && obj->Fetch_RTTI()==RTTI_BUILDING && (!obj->IsInLimbo || GameExtensions::Site::Waiting(f))))
			return progress;
#endif
	}
	if (Buildables[index].unknown_10 == 1) {
		int stage = Buildables[index].Progress.Fetch_Stage();
		if (stage > progress) {
			progress = (progress + stage) / 2;
		}
	}
	return progress;
}

extern RGBClass DAT_00B0FA1C;
wchar_t DAT_00B078B0[128];
ConvertClass * FUN_0072F4D0(void);
void __fastcall Print_Cameo_Text(wchar_t const * text, Point2D const & point, Rect const & window, int width);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
static void Print_Cameo_Text_On(Surface * surface, wchar_t const * text, Point2D const & point, Rect const & window, int width);
#endif
void __fastcall ODFillRectTrans(Rect * rect, Surface * surface, unsigned short color, int alpha);

#if defined(YR_X64_DX11)
extern unsigned short ODRComponentMask, ODGComponentMask, ODBComponentMask;

static void Draw_Cameo_Backdrop(Surface & target, Rect box)
{
	if (&target == SidebarSurface && ODRComponentMask == 0xf800 && ODGComponentMask == 0x07e0 &&
		ODBComponentMask == 0x001f && YR::Display::Try_Queue_Cameo_Backdrop(*SidebarSurface, box)) return;
	// Long translated labels and partially scrolled rows can straddle the edge.
	box = Intersect(box, target.Get_Rect());
	if (box.Is_Valid()) ODFillRectTrans(&box, &target, 0, 0xaf);
}
#endif

static void ActivateProduct(SidebarClass::StripClass* owner, int index, unsigned& flags, int modifier);
#if defined(YR_X64_DX11)
#include "game/extensions/collection_ui.inc"
#endif

// FUNCTION: GAMEMD 0x006A9540
void SidebarClass::StripClass::Draw_It(bool complete)
{
#if defined(YR_X64_DX11)
	const auto& grid = YR::Display::buildGrid;
	const bool grouped = grid.columns && !Observer_Sidebar();
	if (grouped || AllowedToDraw) {
		const auto* flash = ID == Map.ActiveTabIndex ? GameExtensions::Yard::Effects() : nullptr;
		if (flash && ((!flash->cameos && !flash->supers) || !flash->boost)) flash = nullptr;
		const bool animate = flash && pulses.repaint && !IsToRedraw && !complete;
		if (animate) IsToRedraw = true;
#else
	if (AllowedToDraw) {
#endif
		if (IsToRedraw || complete) {
			IsToRedraw = false;
			IsToBlitSidebar = true;
			Rect cliprect;
			cliprect.X = 0;
			cliprect.Y = 0;
			cliprect.Width = SidebarSurface->Get_Width();
			cliprect.Height = SidebarSurface->Get_Height();

			bool inproduction = false;
			int scan = 0;
#if defined(YR_X64_DX11)
			const unsigned now = flash ? GetTickCount() : 0;
			if (flash) {
				++pulses.pass;
				pulses.repaint = false;
				// A pulse-only frame has no state change. Reuse the last real
				// redraw's in-production result, skipping the strip-wide scan.
				if (animate) {
					inproduction = pulses.inproduction;
					scan = BuildableCount;
				}
			}
#endif
			if (Observer_Sidebar()) {
				scan = BuildableCount;
			}
			for (; scan < BuildableCount; scan++) {
				if (Buildables[scan].unknown_10 == 1 || Buildables[scan].unknown_10 == 2) {
					inproduction = true;
					break;
				}
			}

#if defined(YR_X64_DX11)
			if (flash) pulses.inproduction = inproduction;
#endif
			int rows = Map.Max_Visible() + (IsScrolling ? 1 : 0);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			int columns = Sidebar_Grid_Columns();
#else
			int columns = 2;
#endif
			int row = 0;
#if defined(YR_X64_DX11)
			if (grouped) {
				columns = 2;
				const int end = grid.upper.count + (ID == grid.lower.tab ? grid.lower.count : 0);
				rows = (end + 1) / 2;
			}
#endif

			if (Observer_Sidebar()) {
				row = rows;
			}
			for (; row < rows; row++) {
				for (int col = 0; col < columns; col++) {
					bool redraw = complete;
					int stage = 0;
					ShapeSet const * shapefile = NULL;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					const AresUI::Cameo* icon = nullptr;
					bool lockedIcon = false;
					bool alternate = false;
#endif
					FactoryClass * factory = NULL;
					wchar_t const * state = NULL;
					int index = (row + TopIndex) * columns + col;
#if defined(YR_X64_DX11)
					const int slot = row * columns + col;
					bool charged = false;
					if (animate && (size_t(slot) >= pulses.cells.size() || !pulses.cells[slot].running ||
						pulses.cells[slot].pass + 1 != pulses.pass)) continue;
					if (grouped) {
						const auto item = grid.Entry(slot);
						if (item.tab != ID || unsigned(item.index) >= unsigned(BuildableCount)) continue;
						index = item.index;
						redraw = true;
					}
#endif
					bool production = false;
					bool completed = false;
					bool darken = false;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#if defined(YR_X64_DX11)
					// Pinned entries already hold the native strip index.
					if (!grouped || slot >= grid.upper.count)
#endif
						index = LineUI::Source(ID,index,BuildableCount);
					bool independent = false;
					int lineCount = 0;
#endif
					int x = X + SidebarClass::Cameos_Width(col) - SidebarRect.X;
					int y = Y + SidebarClass::Cameos_Height(row);
					bool hover = false;
#if defined(YR_X64_DX11)
					if (grouped) {
						x = X - SidebarRect.X + col * grid.pitch;
						y = Y + row * YR::Display::SidebarRowHeight + 1;
					}
					SelectClass & button = SelectButton[(grouped ? Map.ActiveTabIndex : ID) * SELECT_STRIDE + slot];
					if (!grouped && IsScrolling) {
#else
					SelectClass & button = SelectButton[ID * SELECT_STRIDE + row * columns + col];
					if (IsScrolling) {
#endif
						y -= DAT_00B0B500 - Slid;
					}

					wchar_t const * name = NULL;
					TechnoTypeClass const * obj = NULL;

					if (index < BuildableCount) {
						hover = button.Is_Hover_Live();

						if (Buildables[index].BuildableType != RTTI_SPECIAL) {
							obj = Fetch_Techno_Type(Buildables[index].BuildableType, Buildables[index].BuildableID);
							if (obj != NULL) {
								name = obj->UIName;

								bool isbusy = false;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
                                using namespace YR::Common::Production;
                                independent = LineUI::Routed(obj) && !LineUI::NativeReady(*obj,Buildables[index].Factory);
                                const auto reason = independent ? Reason::Allowed :
                                    YR::Common::Production::Sidebar(*PlayerPtr, *obj, inproduction);
                                lockedIcon=reason==Reason::Restricted || reason==Reason::MissingPrerequisite;
                                if (reason != Reason::BuildingBusy && reason != Reason::NoFactory)
                                    production = reason == Reason::AtLimit;
                                isbusy = reason != Reason::Allowed ||
                                    (!independent && GameExtensions::Core::Darken(*PlayerPtr,*obj));
#else
								if (obj->Fetch_RTTI() == RTTI_BUILDINGTYPE && inproduction) {
									isbusy = true;
								} else if (obj->Who_Can_Build_Me(true, true, true, PlayerPtr) == NULL) {
									isbusy = true;
								} else {
									TechnoTypeClass const * type = Fetch_Techno_Type(Buildables[index].BuildableType, Buildables[index].BuildableID);
									production = PlayerPtr->Can_Build(type, false, false) == -1;
									bool limited = PlayerPtr->FUN_0050B370(type);
									if (production || limited) {
										isbusy = true;
									}
								}
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
								icon = &obj->Icon;
								alternate = Buildables[index].InitialVeteran || (icon->veteran[0] && obj->Use_Alternate_Icon());
								shapefile = static_cast<ShapeSet const *>(Buildables[index].InitialVeteran && obj->AltCameoData
									? obj->AltCameoData : obj->Get_Cameo_Data());
#else
								shapefile = (ShapeSet const *)obj->Get_Cameo_Data();
#endif
								factory = Buildables[index].Factory;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
								if (independent) {
									// Do not write this pointer back to Buildables. The native
									// factory link issues PLACE events and owns its own lifetime.
									lineCount = GameExtensions::Lines::Count(*PlayerPtr,*obj);
									factory = GameExtensions::Lines::Current(*PlayerPtr,*obj);
									if (!lineCount && !factory) isbusy=GameExtensions::Core::Full(*PlayerPtr,*obj);
									redraw = true;
								}
#endif
								if (factory != NULL) {
									production = true;
									completed = factory->Has_Completed();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
									// Presentation only. Keep the actual unpaid order at zero.
									if (!completed && !factory->Is_Suspended() && GameExtensions::Site::Waiting(factory)) {
										completed = true;
										redraw = true;
									}
#endif
									if (completed) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
										if (!GameExtensions::Core::AwaitingExit(*factory))
#endif
										state = StringTable::LoadString("TXT_READY", NULL, "D:\\ra2mdpost\\Sidebar.CPP", 3411);
									} else {
										redraw = true;
									}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
									stage = independent ? factory->Completion() : FUN_006A94F0(index);
#else
									stage = FUN_006A94F0(index);
#endif
									darken = false;
								} else {
									darken = isbusy;
									production = false;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
									const int deployed=obj->Fetch_RTTI()==RTTI_BUILDINGTYPE ?
										ProductionIndex::DeploymentStage(*PlayerPtr,*obj) : -1;
									if (deployed >= 0) {
										production = true;
										redraw = true;
										stage = deployed;
									} else if (!independent)
#endif
									switch (Buildables[index].unknown_10) {
										case 1:
											redraw = true;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
											// The PRODUCE command has not been accepted yet.
											if (Uses_Site_Clock(obj)) break;
#endif
											production = true;
											stage = FUN_006A94F0(index);
											darken = false;
											break;

										case 3:
											production = true;
											completed = true;
											darken = false;
											break;

										case 2:
											production = true;
											completed = false;
											darken = true;
											stage = FUN_006A94F0(index);
											break;

										case 0:
											if (!complete) {
												continue;
											}
											break;
									}
								}
							} else {
								darken = false;
							}
						} else {
							SuperWeaponType spc = SuperWeaponType(Buildables[index].BuildableID);
							name = SuperWeaponTypes[spc]->UIName;
							shapefile = Get_Special_Cameo(spc);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
							icon = &SuperWeaponTypes[spc]->Icon;
#endif

							production = true;
							completed = PlayerPtr->SuperWeapon[spc]->ShouldDrawProgress() == false;
							state = PlayerPtr->SuperWeapon[spc]->NameReadiness();
							stage = PlayerPtr->SuperWeapon[spc]->Anim_Stage();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
							auto *sw = PlayerPtr->SuperWeapon[spc];
#if defined(YR_X64_DX11)
							charged = sw->Is_Ready();
#endif
							darken = sw->Is_Ready() && !sw->CanFire();
							redraw = true;
#else
							darken = false;
							redraw = true;
#endif
						}
					} else {
						production = false;
					}

#if defined(YR_X64_DX11)
					double brightness = 1.0;
					if (flash && unsigned(slot) < SELECT_STRIDE && unsigned(index) < unsigned(BuildableCount)) {
						const auto& entry = Buildables[index];
						const bool special = flash->supers && entry.BuildableType == RTTI_SPECIAL;
						const bool ready = special ? charged : flash->cameos && obj && (completed || stage >= 54);
						if ((ready || special) && size_t(slot) >= pulses.cells.size()) pulses.cells.resize(slot + 1);
						if (size_t(slot) < pulses.cells.size()) {
							auto& pulse = pulses.cells[slot];
							const uint64_t key = (uint64_t(entry.BuildableType) << 32) | unsigned(entry.BuildableID);
							redraw |= pulse.running;
							brightness = pulse.Sample(*flash, now, pulses.pass, key, ready,
								entry.BuildableType == RTTI_BUILDINGTYPE, special);
							redraw |= pulse.running;
							pulses.repaint |= pulse.running;
						}
					}
#endif
					Rect rect(0, 0, x + 60, y + 48);
					if (!redraw) {
						continue;
					}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					// A smaller cell draws at native size into its own surface;
					// the finished cell is then copied to its scaled rectangle.
					const bool scaled_cells = Sidebar_Grid_Scaled()
#if defined(YR_X64_DX11)
						&& !grouped
#endif
						;
					const int design_x = x;
					const int design_y = y;
					Surface * target = SidebarSurface;
					Rect text_clip = cliprect;
					if (scaled_cells) {
						Sidebar_Grid_Ensure_Frame();
						if (!Sidebar_GridCell || !Sidebar_GridFrame) continue;
						Sidebar_GridCell->Blit_From(Rect(0, 0, Sidebar_Grid_Frame_Width(), 50),
							*Sidebar_GridFrame, Rect(0, 0, Sidebar_Grid_Frame_Width(), 50), false, true);
						target = Sidebar_GridCell;
						x = 0;
						y = 1;
						text_clip = Rect(0, 0, Sidebar_Grid_Frame_Width(), 50);
					}
#else
					Surface * target = SidebarSurface;
					Rect const & text_clip = cliprect;
#endif
					rect.Set(0, 0, x + 60, y + 48);

#if defined(YR_X64_DX11)
					YR::Display::SidebarPanelScope cameo(YR::Display::SidebarPanelScope::Cameo(slot));
					// Snapshot the same entry whose artwork is about to be resolved.
					// Do not read it back after calling the external cameo provider.
					YR::Display::BattlefieldCameo product{};
					if (PlayerPtr && unsigned(index)<unsigned(BuildableCount)) {
						const auto& entry=Buildables[index];
						product={PlayerPtr->ID,ID,int(entry.BuildableType),entry.BuildableID,entry.IsAlt};
					}
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					int iconFrame=0;
					auto* iconImage=icon ? icon->Image(alternate) : nullptr;
					if (!iconImage && index<BuildableCount) {
						const auto& entry=Buildables[index];
						const auto art=GameExtensions::Battle::Cameo::Resolve(nullptr,shapefile,PlayerPtr,
							entry.BuildableType,entry.BuildableID,false,darken,lockedIcon);
						iconImage=art.picture;
						shapefile=art.shape;
						iconFrame=art.frame;
					}
					if (auto* image = iconImage) {
#if defined(YR_X64_DX11)
						if (target != SidebarSurface ||
							!YR::Display::Try_Queue_Panel_Image(*SidebarSurface, *image, Rect(x, y, 60, 48), false))
#endif
							target->Blit_From(Rect(x, y, 60, 48), *image, image->Get_Rect(), false, true);
					} else if (shapefile) {
						auto drawer = icon ? AresUI::Palette(icon->palette, CameoDrawer) : CameoDrawer;
						Draw_Shape(*target, *drawer, shapefile, iconFrame, Point2D(x, y), rect, SHAPE_WIN_REL);
					}
#else
					if (shapefile != NULL) {
						Draw_Shape(*target, *CameoDrawer, shapefile, 0, Point2D(x, y), rect, SHAPE_WIN_REL);
					}
#endif

					if (hover) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						if (!scaled_cells)
#endif
						{
							Rect box(x, y, 60, 48);
							RGBClass color = DAT_00B0FA1C;
							int pixel = DSurface::Build_Hicolor_Pixel(color.Get_Red(), color.Get_Green(), color.Get_Blue());
							SidebarSurface->Draw_Rect(rect, box, pixel);
						}
					}

					if (darken) {
						Draw_Shape(*target, *SidebarDrawer, (ShapeSet const *)FileSystem::DARKEN_SHP, 0, Point2D(x, y), rect, ShapeFlags_Type(SHAPE_WIN_REL|SHAPE_DARKEN));
					}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/yrpp_b2_icon.inc"
					if (index < BuildableCount && Buildables[index].FlashEndFrame > Frame && Frame % 16 > 8) {
#else
					if (Buildables[index].FlashEndFrame > Frame && Frame % 16 > 8) {
#endif
						Draw_Shape(*target, *SidebarDrawer, (ShapeSet const *)FileSystem::DARKEN_SHP, 0, Point2D(x, y), rect, ShapeFlags_Type(SHAPE_WIN_REL|SHAPE_TRANSLUCENT50));
					}

					if (name != NULL) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						if (scaled_cells) {
							Print_Cameo_Text_On(target, name, Point2D(x, y + 36), text_clip, 60);
						} else
#endif
						{
							Print_Cameo_Text(name, Point2D(x, y + 36), cliprect, 60);
						}
					}

					int color = DSurface::Build_Hicolor_Pixel(DAT_00B0FA1C);
					bool hasqueuecount = false;
					if (obj != NULL) {
						int lane = 0;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						if (obj->Fetch_RTTI() == RTTI_BUILDINGTYPE && GameExtensions::QueueBuildings())
							lane = Buildables[index].IsAlt;
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						auto* builder = independent ? factory : PlayerPtr->Fetch_Factory(GameExtensions::Airport::Kind(*obj), obj->Naval, lane);
						if (builder || lineCount) {
							const int total = independent ? lineCount : builder->Total(obj);
							if ((total > 1 || (total > 0 && (!builder || !builder->Is_Currently_Producing(obj))))
#if defined(YR_X64_DX11)
								&& !GameExtensions::Collections::Parent(ID,index,obj)
#endif
							) {
#else
						FactoryClass * builder = PlayerPtr->Fetch_Factory(obj->Fetch_RTTI(), obj->Naval, lane);
						if (builder != NULL) {
							int total = builder->Total(obj);
							if (total > 1 || total > 0 && !builder->Is_Currently_Producing(obj)) {
#endif
								wchar_t buffer[256];
								swprintf(buffer, L"%d", total);
								TextPrintType style = TextPrintType(0x242);
								Point2D pt(x + 60, y + 1);
								Rect box = Drawing_GetTextDimensions(buffer, pt, style, 2, 1);
#if defined(YR_X64_DX11)
								Draw_Cameo_Backdrop(*target, box);
#else
								ODFillRectTrans(&box, target, 0, 0xaf);
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
								YR::Common::LocalCanvas(target, text_clip).Text(buffer, pt, color, style);
#else
								Fancy_Text_Print_Wide(L"%d", target, &text_clip, &pt, color, 0, style, total);
#endif
								hasqueuecount = true;
							}
						}
					}

					if (production) {
						if (state != NULL) {
							TextPrintType style = TextPrintType(0x142);
							Point2D pt(x + 30, y + 1);
							Rect box = Drawing_GetTextDimensions(state, pt, style, 2, 1);
#if defined(YR_X64_DX11)
							Draw_Cameo_Backdrop(*target, box);
#else
							ODFillRectTrans(&box, target, 0, 0xaf);
#endif
							Fancy_Text_Print_Wide(state, target, &text_clip, &pt, color, 0, style);
						}

						if (!completed) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
							if (GameExtensions::Site::SidebarClock(factory))
#endif
								Draw_Shape(*target, *SidebarDrawer, (ShapeSet const *)FileSystem::GCLOCK2_SHP, stage + 1, Point2D(x, y), rect, ShapeFlags_Type(SHAPE_WIN_REL|SHAPE_TRANSLUCENT50));

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
							if ((factory && !factory->Is_Building()) || (!independent && index < BuildableCount && Buildables[index].unknown_10 == 2)) {
#else
							if (factory && !factory->Is_Building() || Buildables[index].unknown_10 == 2) {
#endif
								wchar_t const * hold = StringTable::LoadString("TXT_HOLD", NULL, "D:\\ra2mdpost\\Sidebar.CPP", 3636);
								if (hasqueuecount) {
									TextPrintType style = TextPrintType(0x42);
									Point2D pt(x + 2, y + 1);
									Rect box = Drawing_GetTextDimensions(hold, pt, style, 2, 1);
#if defined(YR_X64_DX11)
									Draw_Cameo_Backdrop(*target, box);
#else
									ODFillRectTrans(&box, target, 0, 0xaf);
#endif
									Fancy_Text_Print_Wide(hold, target, &text_clip, &pt, color, 0, style);
								} else {
									TextPrintType style = TextPrintType(0x142);
									Point2D pt(x + 30, y + 1);
									Rect box = Drawing_GetTextDimensions(hold, pt, style, 2, 1);
#if defined(YR_X64_DX11)
									Draw_Cameo_Backdrop(*target, box);
#else
									ODFillRectTrans(&box, target, 0, 0xaf);
#endif
									Fancy_Text_Print_Wide(hold, target, &text_clip, &pt, color, 0, style);
								}
							}
						}
					}

#if defined(YR_X64_DX11)
					if (brightness > 1.0) GameExtensions::Yard::Brighten(*target, Rect(x, y, 60, 48), brightness);
					if (obj) GameExtensions::Collections::Badge(*target,ID,index,*obj,x,y);
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					if (scaled_cells) {
						const int cell_x = design_x;
						const int cell_y = design_y - 1;
						const int cell_width = SidebarClass::Cameos_Width(col + 1) - SidebarClass::Cameos_Width(col);
						SidebarSurface->Blit_From(Rect(cell_x, cell_y, cell_width, DAT_00B0B500), *target,
							Rect(0, 0, Sidebar_Grid_Frame_Width(), 50), false, true);
						if (hover) {
							Rect box(design_x, design_y, Sidebar_Cameo_Width(col), Sidebar_Cameo_Height());
							RGBClass hover_color = DAT_00B0FA1C;
							int pixel = DSurface::Build_Hicolor_Pixel(hover_color.Get_Red(),
								hover_color.Get_Green(), hover_color.Get_Blue());
							SidebarSurface->Draw_Rect(SidebarSurface->Get_Rect(), box, pixel);
						}
						Sidebar_Grid_Update_Cell(row, col, *target, hover);
					}
#if defined(YR_X64_DX11)
					YR::Display::Record_Battlefield_Cameo(slot,product);
#endif
#endif
				}
			}

			if (Observer_Sidebar()) {
#if defined(YR_X64_DX11)
				YR::Display::SidebarPanelScope observer(YR::Display::SidebarPanelScope::Observer);
#endif
				int count = rows / 2;
				for (row = 0; row < count; row++) {
					int index = row + TopIndex;
					int x = X - SidebarRect.X;
					int y = Y + SidebarClass::Cameos_Height(row * 2);
					if (index >= Map.DiplomacyNumHouses) {
						break;
					}
					HouseClass * house = Map.DiplomacyHouses[index];
					if (house == NULL) {
						break;
					}

					if (house->Class != NULL) {
						ShapeSet const * logo = NULL;
						switch (house->Class->Side) {
							case 0:
								logo = (ShapeSet const *)DAT_00B0B490;
								break;
							case 1:
								logo = (ShapeSet const *)DAT_00B0B494;
								break;
							case 2:
								logo = (ShapeSet const *)DAT_00B0B498;
								break;
						}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						const auto& ui = house->Class->UI;
						const char* file = ui.observer;
						const char* ext = strrchr(file, '.');
						if (ext && !_stricmp(ext, ".shp")) {
							if (auto shp = AresUI::Shape(file)) {
								logo = static_cast<const ShapeSet*>(shp);
							}
						} else if (ext && !_stricmp(ext, ".pcx")) {
							if (auto picture = AresUI::Picture(file)) {
								auto area = picture->Get_Rect();
								if (area.Width <= 121 && area.Height <= 96) {
									const Rect dest(x, y, area.Width, area.Height);
#if defined(YR_X64_DX11)
									if (!YR::Display::Try_Queue_Panel_Image(*SidebarSurface, *picture, dest, true))
#endif
										SidebarSurface->Blit_From(dest, *picture, area, true, true);
									logo = nullptr;
								}
							}
						}
#endif
						if (logo != NULL) {
							Rect rect(0, 0, x + logo->Get_Width(), y + logo->Get_Height());
							Draw_Shape(*SidebarSurface, *DAT_0087F6D0, logo, 0, Point2D(x, y), rect, SHAPE_WIN_REL);
						}
					}

					if (house->Class != NULL) {
						ShapeSet const * flag = NULL;
						int country = house->Class->House;
						switch (country) {
							case -2: flag = (ShapeSet const *)DAT_00B0B49C; break;
							case 0: flag = (ShapeSet const *)DAT_00B0B4A4; break;
							case 1: flag = (ShapeSet const *)DAT_00B0B4A8; break;
							case 2: flag = (ShapeSet const *)DAT_00B0B4AC; break;
							case 3: flag = (ShapeSet const *)DAT_00B0B4B0; break;
							case 4: flag = (ShapeSet const *)DAT_00B0B4B4; break;
							case 5: flag = (ShapeSet const *)DAT_00B0B4B8; break;
							case 6: flag = (ShapeSet const *)DAT_00B0B4BC; break;
							case 7: flag = (ShapeSet const *)DAT_00B0B4C0; break;
							case 8: flag = (ShapeSet const *)DAT_00B0B4C4; break;
							case -3: flag = (ShapeSet const *)DAT_00B0B4A0; break;
							case 9: flag = (ShapeSet const *)DAT_00B0B4C8; break;
						}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						const auto& ui = house->Class->UI;
						const char* file = ui.flag;
						const char* ext = strrchr(file, '.');
						if (ext && !_stricmp(ext, ".shp")) {
							if (auto shp = AresUI::Shape(file)) {
								flag = static_cast<const ShapeSet*>(shp);
								country = ui.altFlag ? 9 : 0;
							}
						} else if (ext && !_stricmp(ext, ".pcx")) {
							if (auto picture = AresUI::CountryFlag(file)) {
								auto area = picture->Get_Rect();
								if (area.Width <= 51 && area.Height <= 26) {
									const Rect dest(x + 70, y + 70, area.Width, area.Height);
#if defined(YR_X64_DX11)
									if (!YR::Display::Try_Queue_Panel_Image(*SidebarSurface, *picture, dest, true))
#endif
										SidebarSurface->Blit_From(dest, *picture, area, true, true);
									flag = nullptr;
								}
							}
						}
#endif
						if (flag != NULL) {
							if (country == 9) {
								ConvertClass * drawer = FUN_0072F4D0();
								Rect rect(0, 0, x + flag->Get_Width() + 70, y + flag->Get_Height() + 70);
								Draw_Shape(*SidebarSurface, *drawer, flag, 0, Point2D(x + 70, y + 70), rect, SHAPE_WIN_REL);
							} else {
								Rect rect(0, 0, x + flag->Get_Width() + 70, y + flag->Get_Height() + 70);
								Draw_Shape(*SidebarSurface, *DAT_0087F6D0, flag, 0, Point2D(x + 70, y + 70), rect, SHAPE_WIN_REL);
							}
						}
					}

					wchar_t text[64];
					wchar_t rank[20];
					wchar_t kills[20];
					wchar_t owned[20];
					wchar_t money[20];

					wcscpy(DAT_00B078B0, house->UIName);
					if (Session.Type == GAME_INTERNET) {
						_itow(Map.DiplomacyRung[index], rank, 10);
					}
					_itow(Map.DiplomacyKills[index], kills, 10);
					_itow(Map.DiplomacyOwned[index], owned, 10);
					_itow(Map.DiplomacyCredits[index], money, 10);
					ColorScheme * scheme = Map.DiplomacyColors[index];

					if (IsScrolling) {
						y -= DAT_00B0B500 - Slid;
					}

					Point2D pt(x + 8, y + 4);
					Fancy_Text_Print_Wide(DAT_00B078B0, SidebarSurface, &cliprect, &pt, scheme, 0, TextPrintType(0x42));

					if (Session.Type == GAME_INTERNET) {
						pt.Y += 17;
						if (Map.DiplomacyRung[index] < 1) {
							wcscpy(text, StringTable::LoadString("TXT_UNRANKED", NULL, "D:\\ra2mdpost\\Sidebar.CPP", 3781));
						} else {
							swprintf(text, StringTable::LoadString("GUI:ObsRank", NULL, "D:\\ra2mdpost\\Sidebar.CPP", 3785), rank);
						}
						Fancy_Text_Print_Wide(text, SidebarSurface, &cliprect, &pt, scheme, 0, TextPrintType(0x42));
					}

					pt.Y += 17;
					swprintf(text, StringTable::LoadString("GUI:ObsKills", NULL, "D:\\ra2mdpost\\Sidebar.CPP", 3807), kills);
					Fancy_Text_Print_Wide(text, SidebarSurface, &cliprect, &pt, scheme, 0, TextPrintType(0x42));

					pt.Y += 17;
					swprintf(text, StringTable::LoadString("GUI:ObsUnits", NULL, "D:\\ra2mdpost\\Sidebar.CPP", 3822), owned);
					Fancy_Text_Print_Wide(text, SidebarSurface, &cliprect, &pt, scheme, 0, TextPrintType(0x42));

					pt.Y += 17;
					swprintf(text, StringTable::LoadString("GUI:ObsCredits", NULL, "D:\\ra2mdpost\\Sidebar.CPP", 3835), money);
					Fancy_Text_Print_Wide(text, SidebarSurface, &cliprect, &pt, scheme, 0, TextPrintType(0x42));
				}
			}

			LastSlid = Slid;
		}
	}
}

extern bool UserInputLocked;

// FUNCTION: GAMEMD 0x006AA600
bool SidebarClass::StripClass::Recalc(void)
{
	int ok;

	if (Debug_Map || !BuildableCount) {
		return(false);
	}

	bool scroll = false;
	int max_visible = Map.GetVisibleCameoCount();
#if defined(YR_X64_DX11)
	const bool classify = ID == 3 && GameExtensions::Yard::Layout().six;
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const int columns = Sidebar_Grid_Columns();
#else
	const int columns = 2;
#endif
	SmartPtr<BuildType> unshifted(new BuildType[max_visible]);

	for (int i = 0; i < max_visible; i++) {
		if (i + columns * TopIndex < BuildableCount) {
			unshifted[i] = Buildables[i + columns * TopIndex];
		}
	}

	bool redraw = false;
	for (int index = 0; index < BuildableCount; index++) {
		TechnoTypeClass const * tech = Fetch_Techno_Type(Buildables[index].BuildableType, Buildables[index].BuildableID);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		const bool offered = LineUI::Routed(tech);
#endif
		if (tech != NULL) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
            using namespace YR::Common::Production;
            const auto reason = YR::Common::Production::Visible(*PlayerPtr, *tech);
            // Selection changes only hide cards; they must not abandon another
            // producer's live order or the ordinary factory's queue.
            ok = offered || reason == Reason::Allowed || reason == Reason::AtLimit ||
                GameExtensions::Lines::HasOrder(*PlayerPtr,*tech) ||
                ((reason==Reason::Restricted || reason==Reason::MissingPrerequisite) &&
                    GameExtensions::Battle::Cameo::IsLockedCard(PlayerPtr,tech->Fetch_RTTI(),tech->Fetch_Heap_ID()));
#else
			BuildingClass const * who = tech->Who_Can_Build_Me(true, false, false, PlayerPtr);
			ok = who != NULL && who->House->Can_Build(tech, false, true);
#endif
		} else {
			if ((unsigned)Buildables[index].BuildableID < (unsigned)PlayerPtr->SuperWeapon.Count()) {
				ok = PlayerPtr->SuperWeapon[Buildables[index].BuildableID]->Is_Present();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				ok = ok && AresSW::Visible(*PlayerPtr->SuperWeapon[Buildables[index].BuildableID]);
#endif
			} else {
				ok = false;
			}
		}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// Only game-rule reconciliation may remove a native slot. In
		// particular SelectedOnly is a view filter, not a build restriction.
		if (ok || LineUI::selectionOnly) {
			const bool hidden = tech && GameExtensions::RulesActive() && GameExtensions::Lines::SelectedOnly(*tech);
			const auto kind = Buildables[index].BuildableType;
			const bool special = kind == RTTI_SPECIAL || kind == RTTI_SUPERWEAPON || kind == RTTI_SUPERWEAPONTYPE;
			const bool visible = ok && !(special && GameExtensions::SWBar::Routed(Buildables[index].BuildableID)) &&
				LineUI::Show(LineUI::Filtered(),special,offered,hidden);
			LineUI::views[ID].Observe(index,visible);
#if defined(YR_X64_DX11)
			// Piggyback on native reconciliation, after selected-line filtering.
			// An unknown vehicle type leaves the four native pages intact.
			if (visible && tech && classify && !GameExtensions::Collections::Enabled())
				YR::Display::vehiclePages.Add(YR::Display::VehiclePages::Classify(
					Buildables[index].BuildableType == RTTI_AIRCRAFTTYPE, tech->ConsideredAircraft, tech->Naval));
#endif
			continue;
		}
#endif
		if (!ok) {
			if (Buildables[index].Factory != NULL) {
				RTTIType object_type = Buildables[index].BuildableType;
				int object_id = Buildables[index].BuildableID;
				OutList.Add(EventClass(PlayerPtr->HeapID, EventClass::ABANDON,
					object_type, object_id, tech->Naval));
				if (Buildables[index].BuildableType == RTTI_BUILDINGTYPE ||
					Buildables[index].BuildableType == RTTI_BUILDING) {
					Map.PendingObjectPtr = NULL;
					Map.PendingObject = NULL;
					Map.PendingHouse = HOUSE_NONE;
					Map.Set_Cursor_Shape(NULL);
				}
			}
			int lane = 0;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (tech && tech->Fetch_RTTI() == RTTI_BUILDINGTYPE && GameExtensions::QueueBuildings())
				lane = Buildables[index].IsAlt;
			// Another producer may still have this order even when the
			// currently selected factory cannot offer it. An unrelated shared
			// factory is not evidence of a shared order for this type.
			auto* shared = tech ? PlayerPtr->Fetch_Factory(GameExtensions::Airport::Kind(*tech), tech->Naval, lane) : nullptr;
			if (shared && (
				!GameExtensions::RulesActive() || !GameExtensions::Lines::Supported() || shared->Total(tech))) {
#else
			if (tech != NULL && PlayerPtr->Fetch_Factory(tech->Fetch_RTTI(), tech->Naval, lane)) {
#endif
				OutList.Add(EventClass(PlayerPtr->HeapID, EventClass::ABANDON_ALL,
					Buildables[index].BuildableType, Buildables[index].BuildableID, tech->Naval));
			}

			for (int i = 0; i < max_visible; i++) {
				if (unshifted[i] == Buildables[index]) {
					unshifted[i] = BuildType(0, RTTI_NONE);
				}
			}

			if (BuildableCount > 1 && index < BuildableCount-1) {
				memmove(&Buildables[index], &Buildables[index+1], sizeof(Buildables[0])*((BuildableCount-index)-1));
			}
			redraw = true;
			scroll = true;
			int last = BuildableCount - 1;
			Buildables[last].Factory = NULL;
			Buildables[last].BuildableID = 0;
			Buildables[last].BuildableType = RTTI_NONE;
			Buildables[last].IsAlt = 0;
			Buildables[last].unknown_10 = 0;
			Buildables[last].Progress.Set_Stage(0);
			Buildables[last].Progress.Set_Rate(0);
			Buildables[last].FlashEndFrame = 0;
			IsToRedraw = true;
			BuildableCount--;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			Buildables.pop_back();
#if defined(YR_X64_DX11)
			YR::Display::quickBar.Shift(ID, index, -1);
#endif
#endif
			index--;
		}
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#if defined(YR_X64_DX11)
	GameExtensions::Collections::GroupTab(*this);
#endif
	if (!LineUI::selectionOnly)
#endif
	Map.FUN_006A6820(ID);

	if (scroll) {
		BuildType const * previous = unshifted;
		bool got_old = false;
		bool got_new = false;

		int oldpos;
		for (oldpos = 0; oldpos < max_visible; oldpos++) {
			if (previous[oldpos] != BuildType(0, RTTI_NONE)) {
				got_old = true;
				break;
			}
		}

		int newpos;
		if (got_old && BuildableCount != 0) {
			for (newpos = 0; newpos < BuildableCount; newpos++) {
				if (Buildables[newpos] == previous[oldpos]) {
					got_new = true;
					break;
				}
			}
		}

		if (got_old && got_new) {
			TopIndex -= (oldpos - newpos) / columns;
			TopIndex = MAX(0, MIN(TopIndex, (BuildableCount - max_visible) / columns));
		} else {
			TopIndex = 0;
		}
		Map.IsForceCompleteRedraw = true;
	}

	delete[] unshifted;
	return(redraw);
}

// FUNCTION: GAMEMD 0x006AACB0
SidebarClass::StripClass::SelectClass::SelectClass(void) :
	ControlClass(0, 0, 0, 60, 48, LEFTPRESS|RIGHTPRESS|LEFTUP),
	Strip(0),
	Index(0)
{
}

// FUNCTION: GAMEMD 0x006AACE0
void SidebarClass::StripClass::SelectClass::Set_Owner(StripClass & strip, int index)
{
	Strip = &strip;
	Index = index;
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
static void Activate_Sidebar_Special(int spc)
{
	if ((unsigned)spc < (unsigned)PlayerPtr->SuperWeapon.Count()) {
		VocClass::PlayGlobal(Rule->GUIBuildSound, 1.0f, 0x2000, NULL);
		SuperClass *super = PlayerPtr->SuperWeapon[spc];
		if (super->CanFire()) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (super->Class->Action == ACTION_NONE || AresSW::Instant(*super->Class)) {
				Map.IsTargettingMode = SUPER_NONE;
#else
			if (PlayerPtr->SuperWeapon[spc]->Class->Action == ACTION_NONE) {
#endif
				Cell cell;
				cell.X = 0;
				cell.Y = 0;
				OutList.Add(EventClass(
					PlayerPtr->HeapID, EventClass::SPECIAL_PLACE,
					PlayerPtr->SuperWeapon[spc]->Class->HeapID, cell));
			} else {
				Map.PendingObjectPtr = 0;
				Map.PendingObject = 0;
				Map.PendingHouse = HOUSE_NONE;
				Map.Set_Cursor_Shape(NULL);
				Map.Repair_Mode_Control(0);
				Map.Sell_Mode_Control(0);
				Map.IsPowerMode = false;
				Map.IsWaypointMode = false;
				Map.PlaceBeaconMode = false;
				GameExtensions::Heading::Cancel();
				Map.IsTargettingMode = SuperWeaponType(spc);
				Unselect_All();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (!AresSW::Notify(*super, AresSW::Select))
					VoxClass::Play("EVA_SelectTarget", -1, -1);
#else
				VoxClass::Play("EVA_SelectTarget", -1, -1);
#endif
			}
		} else {
			super->Impatient_Click();
		}
	}
}
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
void GameExtensions::SWBar::Activate(int spc)
{
	if (PlayerPtr && (unsigned)spc < (unsigned)PlayerPtr->SuperWeapon.Count() &&
		PlayerPtr->SuperWeapon[spc] && PlayerPtr->SuperWeapon[spc]->IsPresent)
		Activate_Sidebar_Special(spc);
}
const ShapeSet* GameExtensions::SWBar::Effect(bool clock)
{
	return static_cast<const ShapeSet*>(clock ? FileSystem::GCLOCK2_SHP : FileSystem::DARKEN_SHP);
}
#endif

// FUNCTION: GAMEMD 0x006AAD00
// SidebarClass::StripClass::SelectClass::Action
int SidebarClass::StripClass::SelectClass::Action(
	unsigned flags, KeyNumType &key, int modifier)
{
	if (Strip == 0) {
		return 1;
	}

	auto* owner = Strip;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	int index = owner->TopIndex * Sidebar_Grid_Columns() + Index;
#else
	int index = owner->TopIndex * 2 + Index;
#endif
#if defined(YR_X64_DX11)
	if (YR::Display::buildGrid.columns) {
		const auto& grid = YR::Display::buildGrid;
		const auto item = grid.Entry(Index);
		if (item.tab < 0 || (Index < grid.upper.count && (flags & RIGHTPRESS))) return 1;
		owner = &Map.Column[item.tab];
		index = item.index;
	}
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#if defined(YR_X64_DX11)
	if (!YR::Display::buildGrid.columns || Index >= YR::Display::buildGrid.upper.count)
#endif
		index = LineUI::Source(owner->ID,index,owner->BuildableCount);
	if (index < 0 || index >= owner->BuildableCount) return 1;
#endif
#if defined(YR_X64_DX11)
	const auto& item = owner->Buildables[index];
	if (!PlayerPtr || !YR::Display::Battlefield_Cameo_Allowed(Index,
		{PlayerPtr->ID,owner->ID,int(item.BuildableType),item.BuildableID,item.IsAlt},true)) return 1;
#endif
	ActivateProduct(owner,index,flags,modifier);
	ControlClass::Action(flags,key,0);
	return 1;
}

// Both the gadget and the flyout have verified the presented item. Share all
// production, placement, pre-order, modifier and cancellation decisions.
static void ActivateProduct(SidebarClass::StripClass* owner,int index,unsigned& flags,int modifier)
{
	constexpr auto LEFTUP=GadgetClass::LEFTUP, LEFTPRESS=GadgetClass::LEFTPRESS, RIGHTPRESS=GadgetClass::RIGHTPRESS;
	const TechnoTypeClass* choice = nullptr;
	int spc = -1;
	RTTIType kind = owner->Buildables[index].BuildableType;
	int id = owner->Buildables[index].BuildableID;
	int arg = owner->Buildables[index].IsAlt;
	FactoryClass *factory = owner->Buildables[index].Factory;

	Map.Override_Mouse_Shape(MOUSE_NORMAL, false);
	bool multiple = (modifier & 1) != 0;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	auto enqueue = [&](bool naval) {
		// Reuse the normal synchronized queue and per-item build-limit checks.
		const EventClass order(PlayerPtr->HeapID, EventClass::PRODUCE, kind, id, naval);
		const int count = multiple && ((kind != RTTI_BUILDINGTYPE && kind != RTTI_BUILDING)
			|| GameExtensions::QueueBuildings()) ? 5 : 1;
		for (int n = 0; n < count; ++n) if (!OutList.Add(order)) break;
	};
#endif

	if (index < owner->BuildableCount) {
		if (kind != RTTI_SPECIAL) {
			choice = Fetch_Techno_Type(kind, id);
		} else {
			spc = id;
		}
	}

	RTTIType laneKind=kind;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (choice && GameExtensions::Airport::Native(*choice)) laneKind=RTTI_AIRCRAFTTYPE;
#endif
	if (spc != -1) {
		if (flags & LEFTUP) {
			flags &= ~LEFTUP;
		}
		if (flags & RIGHTPRESS) {
			Map.IsTargettingMode = SUPER_NONE;
		}
		if (flags & LEFTPRESS) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			Activate_Sidebar_Special(spc);
#else
			if ((unsigned)spc < (unsigned)PlayerPtr->SuperWeapon.Count()) {
				VocClass::PlayGlobal(Rule->GUIBuildSound, 1.0f, 0x2000, NULL);
				SuperClass *super = PlayerPtr->SuperWeapon[spc];
				if (super->CanFire()) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					if (super->Class->Action == ACTION_NONE || AresSW::Instant(*super->Class)) {
						Map.IsTargettingMode = SUPER_NONE;
#else
					if (PlayerPtr->SuperWeapon[spc]->Class->Action == ACTION_NONE) {
#endif
						Cell cell;
						cell.X = 0;
						cell.Y = 0;
						OutList.Add(EventClass(
							PlayerPtr->HeapID, EventClass::SPECIAL_PLACE,
							PlayerPtr->SuperWeapon[spc]->Class->HeapID, cell));
					} else {
						Map.PendingObjectPtr = 0;
						Map.PendingObject = 0;
						Map.PendingHouse = HOUSE_NONE;
						Map.Set_Cursor_Shape(NULL);
						Map.Repair_Mode_Control(0);
						Map.Sell_Mode_Control(0);
						Map.IsPowerMode = false;
						Map.IsWaypointMode = false;
						Map.PlaceBeaconMode = false;
						Map.IsTargettingMode = SuperWeaponType(spc);
						Unselect_All();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						if (!AresSW::Notify(*super, AresSW::Select))
							VoxClass::Play("EVA_SelectTarget", -1, -1);
#else
						VoxClass::Play("EVA_SelectTarget", -1, -1);
#endif
					}
				} else {
					super->Impatient_Click();
				}
			}
#endif
		}
	} else if (choice != 0) {
		if (flags & LEFTUP) {
			flags &= ~LEFTUP;
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if ((flags & (LEFTPRESS | RIGHTPRESS)) &&
			(LineUI::Selection() != LineUI::selected || LineUI::Click(*choice,factory,(flags & RIGHTPRESS) != 0,multiple))) {
			return;
		}
#endif

		if (flags & RIGHTPRESS) {
			if (factory != 0) {
				if (Map.PendingObjectPtr
					&& Dynamic_Cast<TechnoClass *>(Map.PendingObjectPtr)) {
					Map.PendingObjectPtr = 0;
					Map.PendingObject = 0;
					Map.PendingHouse = HOUSE_NONE;
					Map.Set_Cursor_Shape(NULL);
				}
				if (!factory->Is_Building()) {
					VocClass::PlayGlobal(
						Rule->GUIBuildSound, 1.0f, 0x2000, NULL);
					VoxClass::Play("EVA_Canceled", -1, -1);
					if (multiple) {
						OutList.Add(EventClass(
							PlayerPtr->HeapID, EventClass::ABANDON_ALL,
							kind, id, choice->Naval));
					} else {
						OutList.Add(EventClass(
							PlayerPtr->HeapID, EventClass::ABANDON,
							kind, id, choice->Naval));
					}
				} else {
					VocClass::PlayGlobal(
						Rule->GUIBuildSound, 1.0f, 0x2000, NULL);
					VoxClass::Play("EVA_OnHold", -1, -1);
					OutList.Add(EventClass(
						PlayerPtr->HeapID, EventClass::SUSPEND,
						kind, id, choice->Naval));
					Map.Column[owner->ID].IsToRedraw = true;
				}
			} else {
				if (owner->Buildables[index].unknown_10 == 1) {
					owner->Buildables[index].unknown_10 = 2;
					owner->Flag_To_Redraw();
					VocClass::PlayGlobal(
						Rule->GUIBuildSound, 1.0f, 0x2000, NULL);
					VoxClass::Play("EVA_OnHold", -1, -1);
					OutList.Add(EventClass(
						PlayerPtr->HeapID, EventClass::SUSPEND,
						kind, id, choice->Naval));
				}
				FactoryClass *fptr =
					PlayerPtr->Fetch_Factory(laneKind, choice->Naval, arg);
				if (fptr != 0 && fptr->Is_Queued(choice)) {
					VocClass::PlayGlobal(
						Rule->GUIBuildSound, 1.0f, 0x2000, NULL);
					if (multiple) {
						OutList.Add(EventClass(
							PlayerPtr->HeapID, EventClass::ABANDON_ALL,
							kind, id, choice->Naval));
					} else {
						OutList.Add(EventClass(
							PlayerPtr->HeapID, EventClass::ABANDON,
							kind, id, choice->Naval));
					}
				}
			}
		}

		if (flags & LEFTPRESS) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (kind==RTTI_BUILDINGTYPE && ((factory && GameExtensions::Core::AwaitingExit(*factory)) ||
				GameExtensions::Site::Prompt(factory,id))) {
				return;
			}
#endif
			if (factory != 0 && (!factory->Is_Building())) {
				if (factory->Has_Completed()) {
					TechnoClass *pending =
						factory->Get_Object();
					if (!pending) {
						if (factory->Get_Special_Item() != -1) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
							const int slot = factory->Get_Special_Item();
							if (unsigned(slot) < unsigned(PlayerPtr->SuperWeapon.Count()))
								Map.IsTargettingMode = SuperWeaponType(slot);
#else
							Map.IsTargettingMode = SUPER_ANY;
#endif
						}
					} else {
						VocClass::PlayGlobal(
							Rule->GUIBuildSound, 1.0f, 0x2000, NULL);
						BuildingClass *builder =
							pending->Who_Can_Build_Me(false, false);
						if (!builder) {
							OutList.Add(EventClass(
								pending->Owner(), EventClass::ABANDON,
								kind, id, choice->Naval));
							VoxClass::Play("EVA_UnableToComply", -1, -1);
						} else if (pending->Fetch_RTTI() == RTTI_BUILDING) {
							PlayerPtr->Manual_Place(
								builder, (BuildingClass *)pending);
						} else {
							OutList.Add(EventClass(
								pending->Owner(), EventClass::PLACE,
								laneKind, -1, choice->Naval, CELL_NONE));
						}
					}
				} else {
					VocClass::PlayGlobal(
						Rule->GUIBuildSound, 1.0f, 0x2000, NULL);
					if (kind == RTTI_INFANTRYTYPE) {
						VoxClass::Play("EVA_Training", -1, -1);
					} else {
						VoxClass::Play("EVA_Building", -1, -1);
					}
					TechnoTypeClass const *type = Fetch_Techno_Type(
						owner->Buildables[index].BuildableType,
						owner->Buildables[index].BuildableID);
					bool naval = type && type->Naval;
					PlayerPtr->FUN_005005B0(laneKind, choice->Naval, arg);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					enqueue(naval);
#else
					OutList.Add(EventClass(
						PlayerPtr->HeapID, EventClass::PRODUCE,
						owner->Buildables[index].BuildableType,
						owner->Buildables[index].BuildableID, naval));
#endif
					owner->Buildables[index].unknown_10 = 1;
					owner->Buildables[index].Progress.Set_Stage(
						owner->FUN_006A94F0(index));
					int rate = factory->Build_Rate() + 1;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					if (Uses_Site_Clock(type)) rate = 0;
#endif
					owner->Buildables[index].Progress.Set_Rate(rate);
					owner->Flag_To_Redraw();
					Map.IsForceCompleteRedraw = true;
				}
			} else {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				// No optimistic progress clock for a rejected new click.
				// Ready placement, resume and cancellation were handled above.
				const auto decision=GameExtensions::Preorder::Check(*PlayerPtr,*choice);
				if (decision==GameExtensions::Preorder::Decision::Reject) {
					VoxClass::Play("EVA_UnableToComply", -1, -1);
					return;
				}
				if (GameExtensions::Core::Full(*PlayerPtr,*choice,true)) {
					return;
				}
#endif
				factory = PlayerPtr->Fetch_Factory(
					laneKind, choice->Naval, arg);
				TechnoTypeClass const *type = Fetch_Techno_Type(
					owner->Buildables[index].BuildableType,
					owner->Buildables[index].BuildableID);
				bool naval = type && type->Naval;
				bool limited = PlayerPtr->FUN_0050B370(type);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (decision==GameExtensions::Preorder::Decision::Wait) {
					// Send normal synchronized production events, without the
					// predicted clock, construction voice or placement cursor.
					if (!limited && !(kind==RTTI_BUILDINGTYPE && factory &&
						(factory->Has_Completed() || (!GameExtensions::QueueBuildings() && factory->Get_Object())))) {
						VocClass::PlayGlobal(Rule->GUIBuildSound,1.0f,0x2000,nullptr);
						enqueue(naval);
					} else VoxClass::Play("EVA_UnableToComply",-1,-1);
					return;
				}
#endif
				bool busy;
				bool produce = false;
				if (factory != 0
					&& (factory->Is_Building()
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						|| (kind==RTTI_BUILDINGTYPE && !GameExtensions::QueueBuildings()
							? factory->Get_Object()!=nullptr : factory->Has_Production_Target()))) {
#else
						|| factory->Has_Production_Target())) {
#endif
					busy = true;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					if (kind == RTTI_BUILDINGTYPE && (!GameExtensions::QueueBuildings() || factory->Has_Completed())) {
#else
					if (kind == RTTI_BUILDINGTYPE) {
#endif
						VoxClass::Play("EVA_UnableToComply", -1, -1);
					} else {
						produce = true;
					}
				} else {
					busy = false;
					if (kind == RTTI_INFANTRYTYPE) {
						if (!limited) {
							VoxClass::Play("EVA_Training", -1, -1);
						}
					} else {
						if (!limited) {
							VoxClass::Play("EVA_Building", -1, -1);
						}
					}
					produce = true;
				}

				if (produce) {
					unsigned char queued =
						PlayerPtr->FUN_00500700(laneKind, choice->Naval, arg);
					bool started = false;
					if (!limited) {
						VocClass::PlayGlobal(
							Rule->GUIBuildSound, 1.0f, 0x2000, NULL);
						if (factory == 0 && !queued) {
							PlayerPtr->FUN_005005B0(laneKind, choice->Naval, arg);
							started = true;
						}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						enqueue(naval);
#else
						OutList.Add(EventClass(
							PlayerPtr->HeapID, EventClass::PRODUCE,
							owner->Buildables[index].BuildableType,
							owner->Buildables[index].BuildableID, naval));
#endif
					}
					if (started || !queued) {
						if (!busy && !limited) {
							owner->Buildables[index].unknown_10 = 1;
							owner->Flag_To_Redraw();
							TechnoTypeClass const *tech = Fetch_Techno_Type(
								kind, owner->Buildables[index].BuildableID);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
							if (Uses_Site_Clock(tech)) {
								owner->Buildables[index].Progress.Set_Stage(0);
								owner->Buildables[index].Progress.Set_Rate(0);
							} else
#endif
							if (tech) {
								int ahead = Session.MaxAhead;
								if (PlayerPtr->Available_Money()
										>= tech->Cost_Of(PlayerPtr) * ahead / 54
									&& tech->Who_Can_Build_Me(
										true, false, false,
										PlayerPtr)) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
									int time = tech->Build_Time_For(*PlayerPtr);
#else
									int time = tech->Time_To_Build();
									if (tech->Fetch_RTTI() == RTTI_BUILDINGTYPE
										&& ((BuildingTypeClass const *)tech)->IsWall) {
										time = time
											* Rule->WallBuildSpeedCoefficient;
									}
#endif
									int least = ahead + 15;
									if (time <= least) {
										time = least;
									}
									int steps = time / 54;
									if (steps * 54 < least) {
										steps++;
									}
									if (steps < 1) {
										steps = 1;
									} else if (steps > 255) {
										steps = 255;
									}
									owner->Buildables[index].Progress.Set_Stage(0);
									owner->Buildables[index].Progress.Set_Rate(steps);
								}
							}
						}
					}
				}
			}
		}
	} else {
		flags = 0;
	}

}

// FUNCTION: GAMEMD 0x006AB990
void SidebarClass::StripClass::SelectClass::OnMouseEnter(void)
{
	ToolTips->Save_Timer_Delay();
	ToolTips->Set_Timer_Delay(0);
	IsMouseOver = true;
	Strip->IsToRedraw = true;
	Map.Flag_To_Redraw();
	Map.IsForceCompleteRedraw = true;
	IsToBlitSidebar = true;
}

// FUNCTION: GAMEMD 0x006AB9E0
void SidebarClass::StripClass::SelectClass::OnMouseLeave(void)
{
	ToolTips->Restore_Timer_Delay();
	IsMouseOver = false;
	Strip->IsToRedraw = true;
	Map.Flag_To_Redraw();
	Map.IsForceCompleteRedraw = true;
	IsToBlitSidebar = true;
}

// FUNCTION: GAMEMD 0x006ABA20
bool SidebarClass::StripClass::SelectClass::Is_Hover_Live(void)
{
	return IsMouseOver && !UserInputLocked;
}

// FUNCTION: GAMEMD 0x006ABA40
int SidebarClass::SBGadgetClass::Action(unsigned flags, KeyNumType & key, int modifier)
{
	Map.Override_Mouse_Shape(MOUSE_NORMAL, false);
	return true;
}

// FUNCTION: GAMEMD 0x006ABA60
bool SidebarClass::StripClass::Factory_Link(FactoryClass * factory, RTTIType type, int id)
{
	for (int index = 0; index < BuildableCount; index++) {
		if (Buildables[index].BuildableType == type && Buildables[index].BuildableID == id) {
			Buildables[index].Factory = factory;
			IsBuilding = true;
			IsToRedraw = true;
			Map.Flag_To_Redraw();
			return true;
		}
	}
	return false;
}

// FUNCTION: GAMEMD 0x006ABAC0
bool SidebarClass::StripClass::FUN_006ABAC0(void)
{
	return BuildableCount > 0;
}

// FUNCTION: GAMEMD 0x006ABAD0
bool SidebarClass::Abandon_Production(RTTIType type, int id, FactoryClass * factory)
{
	return Column[GetObjectTabIdx(type, id, false)].Abandon_Production(factory);
}

// FUNCTION: GAMEMD 0x006ABB60
bool SidebarClass::StripClass::Abandon_Production(FactoryClass const * factory)
{
	if (factory && factory->Get_Object() && As_Building(factory->Get_Object())) {
		As_Building(factory->Get_Object())->ClearSidebarTabObject();
	}
	bool abandoned = false;
	bool idle = true;
	for (int index = 0; index < BuildableCount; index++) {
		if (Buildables[index].Factory == factory) {
			((FactoryClass *)factory)->Abandon();
			Buildables[index].Factory = NULL;
			abandoned = true;
			Buildables[index].unknown_10 = 0;
		} else if (Buildables[index].Factory != NULL) {
			idle = false;
		}
	}
	if (abandoned) {
		IsToRedraw = true;
		Map.Flag_To_Redraw();
		Map.IsForceCompleteRedraw = true;
	}
	if (idle) {
		IsBuilding = false;
	}
	return abandoned;
}


// FUNCTION: GAMEMD 0x006ABC40
void SidebarClass::Zoom_Mode_Control(void)
{
	if (Session.Type != GAME_NORMAL) {
		SpecialDialog = SDLG_SPECIAL;
	}
}

// FUNCTION: GAMEMD 0x006ABC60
int SidebarClass::GetObjectTabIdx(RTTIType type, int id, bool naval)
{
	if (type == RTTI_INFANTRY || type == RTTI_INFANTRYTYPE) {
		return 2;
	}
	if (type == RTTI_UNIT || type == RTTI_UNITTYPE || type == RTTI_AIRCRAFT || type == RTTI_AIRCRAFTTYPE) {
		return 3;
	}
	if (type == RTTI_BUILDING || type == RTTI_BUILDINGTYPE) {
		return Build_Category(type, id) == 5;
	}
	if (type == RTTI_SUPERWEAPON || type == RTTI_SUPERWEAPONTYPE || type == RTTI_SPECIAL) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (unsigned(id)<unsigned(SuperWeaponTypes.Count()))
			return GameExtensions::Phase3Rules::SuperTab(SuperWeaponTypes[id]);
#endif
		return 1;
	}
	return -1;
}

// FUNCTION: GAMEMD 0x006ABCD0
int SidebarClass::GetObjectTabIdxByCat(RTTIType type, int buildCat, bool naval)
{
	if (type == RTTI_INFANTRYTYPE) {
		return 2;
	}
	if (type == RTTI_UNITTYPE || type == RTTI_AIRCRAFTTYPE) {
		return 3;
	}
	if (type == RTTI_BUILDINGTYPE) {
		return buildCat == 5;
	}
	return -1;
}

// FUNCTION: GAMEMD 0x006ABD10
int SidebarClass::FUN_006ABD10(void)
{
	for (int index = 0; index < STRIPS; index++) {
		if (Column[index].BuildableCount > 0) {
			return index;
		}
	}
	return -1;
}


int DAT_00B0B508;
int DAT_00B0B50C;
int DAT_00B0B510;

// FUNCTION: GAMEMD 0x006ABD30
void SidebarClass::Reposition_Sidebar(void)
{
	BASECLASS::Reposition_Sidebar();
	FUN_006A5130(false);
	if (!SidebarShape) {
		SidebarShape = (ShapeSet const *)FileSystem::LoadFile("SIDEGDI1.SHP", false);
		SidebarMiddleShape = (ShapeSet const *)FileSystem::LoadFile("SIDEGDI2.SHP", false);
		SidebarBottomShape = (ShapeSet const *)FileSystem::LoadFile("SIDEGDI3.SHP", false);
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	Sidebar_Grid_Reset_Frame();
#endif
	Background.Set_Position(SidebarRect.X + 16, TacticalRect.Y);
	Background.Flag_To_Redraw();
	int x = 0;
	int y = RadarButton.Y + RadarButton.Height;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// The background only catches the mouse, so it stays in screen pixels.
	if (Options.IsSidebarOnRight) {
		Background.Set_Position(TacticalRect.X + YR::Display::Battlefield_Screen_Width(), YR::Display::Sidebar_To_Screen(y));
	} else {
		Background.Set_Position(x, YR::Display::Sidebar_To_Screen(y));
	}
	Background.Set_Size(YR::Display::Sidebar_Screen_Width(),
		VisibleRect.Height - YR::Display::Sidebar_To_Screen(y));
	if (YR::Display::Floating_Radar()) Background.Set_Size(0, 0);
#else
	if (Options.IsSidebarOnRight) {
		Background.Set_Position(TacticalRect.X + TacticalRect.Width, y);
	} else {
		Background.Set_Position(x, y);
	}
	Background.Set_Size(SidebarSurface->Get_Width(), SidebarSurface->Get_Height() - y);
#endif
	Repair.Set_Position(DAT_00B0B4DC, DAT_00B0B4E0);
	Repair.Flag_To_Redraw();
	Repair.DrawOffset.X = -SidebarRect.X;
	int power_x = Repair.X + DAT_00B0B4E4;
	Power.Set_Position(power_x, Repair.Y);
	Power.Flag_To_Redraw();
	Power.DrawOffset.X = -SidebarRect.X;
	for (int index = 0; index < STRIPS; index++) {
		int tab_x = DAT_00B0B4E8 + DAT_00B0B4F0 * index;
		TabButtons[index].Set_Position(tab_x, DAT_00B0B4EC);
		TabButtons[index].Flag_To_Redraw();
		TabButtons[index].DrawOffset.X = -SidebarRect.X;
	}
	Upgrade.Set_Position(DAT_00B0B508, DAT_00B0B50C);
	Upgrade.Flag_To_Redraw();
	Upgrade.DrawOffset.X = -SidebarRect.X;
	int waypoint_x = DAT_00B0B508 + DAT_00B0B510;
	Waypoint.Set_Position(waypoint_x, DAT_00B0B50C);
	Waypoint.Flag_To_Redraw();
	Waypoint.DrawOffset.X = -SidebarRect.X;
	int rows = Max_Visible();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	int columns = Sidebar_Grid_Columns();
#else
	int columns = 2;
#endif
	int count = rows * columns;
	for (int strip = 0; strip < STRIPS; strip++) {
		for (int row = 0; row < rows; row++) {
			for (int col = 0; col < columns; col++) {
				int slot = strip * StripClass::SELECT_STRIDE + row * columns + col;
				StripClass::SelectClass *button = &StripClass::SelectButton[slot];
				int cameo_y = DAT_00B0B4F8 + DAT_00B0B500 * row + 1;
				int cameo_x = DAT_00B0B4F4 + SidebarClass::Cameos_Width(col);
				button->Set_Position(cameo_x, cameo_y);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				button->Width = Sidebar_Cameo_Width(col);
				button->Height = Sidebar_Cameo_Height();
#endif
				button->Flag_To_Redraw();
			}
		}
	}
	if (ToolTips) {
		ToolTip tooltip;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		tooltip.OnSidebar = true;
#endif
		for (int tab = 0; tab < STRIPS; tab++) {
			tooltip.ID = 203 + tab;
			tooltip.Text = 0;
			ShapeButtonClass const &tab_button = TabButtons[tab];
			tooltip.Region.Set(tab_button.X, tab_button.Y, tab_button.Width, tab_button.Height);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			YR::Common::ReplaceTooltip(ToolTips, tooltip);
#else
			ToolTips->Remove(tooltip.ID);
			ToolTips->Add(&tooltip);
#endif
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		for (int index = 0; index < Sidebar_CameoTooltips; index++) {
			ToolTips->Remove(GADGET_CAMEO + index);
		}
		Sidebar_CameoTooltips = count;
#else
		for (int index = 0; index < 60; index++) {
			ToolTips->Remove(GADGET_CAMEO + index);
		}
#endif
		for (int cameo = 0; cameo < count; cameo++) {
			tooltip.ID = GADGET_CAMEO + cameo;
			tooltip.Text = 0;
			StripClass::SelectClass const &cameo_button = StripClass::SelectButton[cameo];
			tooltip.Region.Set(cameo_button.X, cameo_button.Y, cameo_button.Width, cameo_button.Height);
			tooltip.Flag = true;
			ToolTips->Add(&tooltip);
		}
		tooltip.Flag = false;
		tooltip.ID = 102;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		tooltip.Text = "TXT_SELL_MODE";
#else
		tooltip.Text = (int)"TXT_SELL_MODE";
#endif
		tooltip.Region.Set(Power.X, Power.Y, Power.Width, Power.Height);
		ToolTips->Remove(tooltip.ID);
		ToolTips->Add(&tooltip);
		tooltip.ID = 101;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		tooltip.Text = "TXT_REPAIR_MODE";
#else
		tooltip.Text = (int)"TXT_REPAIR_MODE";
#endif
		tooltip.Region.Set(Repair.X, Repair.Y, Repair.Width, Repair.Height);
		ToolTips->Remove(tooltip.ID);
		ToolTips->Add(&tooltip);
		tooltip.ID = 200;
		tooltip.Text = 0;
		tooltip.Region.Set(Waypoint.X, Waypoint.Y, Waypoint.Width, Waypoint.Height);
		ToolTips->Remove(tooltip.ID);
		ToolTips->Add(&tooltip);
		tooltip.ID = 201;
		tooltip.Text = 0;
		tooltip.Region.Set(Upgrade.X, Upgrade.Y, Upgrade.Width, Upgrade.Height);
		ToolTips->Remove(tooltip.ID);
		ToolTips->Add(&tooltip);
	}
}

wchar_t DAT_00B079B0[256];
// FUNCTION: GAMEMD 0x006AC210
char const * SidebarClass::Help_Text(int id)
{
	wchar_t const * text = (wchar_t const *)PowerClass::Help_Text(id);
	if (text) return (char const *)text;
	bool disabled = false;
	if (id == 200) {
		text = StringTable::LoadString("Tip:ScrollUp", NULL, "D:\\ra2mdpost\\Sidebar.CPP", 0x13cd);
		disabled = !Waypoint.Is_Enabled();
	} else if (id == 201) {
		text = StringTable::LoadString("Tip:ScrollDown", NULL, "D:\\ra2mdpost\\Sidebar.CPP", 0x13d3);
		disabled = !Upgrade.Is_Enabled();
	} else if (id >= 203 && id < 207) {
		int tab = id - 203;
		if (tab == 0) text = StringTable::LoadString("Tip:Tab1", NULL, "D:\\ra2mdpost\\Sidebar.CPP", 0x13db);
		else if (tab == 1) text = StringTable::LoadString("Tip:Tab2", NULL, "D:\\ra2mdpost\\Sidebar.CPP", 0x13dd);
		else if (tab == 2) text = StringTable::LoadString("Tip:Tab3", NULL, "D:\\ra2mdpost\\Sidebar.CPP", 0x13df);
		else if (tab == 3) text = StringTable::LoadString("Tip:Tab4", NULL, "D:\\ra2mdpost\\Sidebar.CPP", 0x13e1);
		disabled = !TabButtons[tab].Is_Enabled();
	} else {
		int rows = Max_Visible();
#if defined(YR_X64_DX11)
		if (YR::Display::buildGrid.columns && id >= 1000 && id < 1000 + rows * Sidebar_Grid_Columns()) {
			const int slot = id - 1000;
			const auto item = YR::Display::buildGrid.Entry(slot);
			if (item.tab < 0) return nullptr;
			auto& owner = Column[item.tab];
			return (char const *)owner.Help_Text(item.index - owner.TopIndex * Sidebar_Grid_Columns());
		}
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (id >= 1000 && id < 1000 + rows * Sidebar_Grid_Columns()) return (char const *)Column[ActiveTabIndex].Help_Text(id - 1000);
#else
		if (id >= 1000 && id < 1000 + rows * 2) return (char const *)Column[ActiveTabIndex].Help_Text(id - 1000);
#endif
	}
	if (disabled) {
		swprintf(DAT_00B079B0, L"%s\n(%s)", text, StringTable::LoadString("Tip:Disabled", NULL, "D:\\ra2mdpost\\Sidebar.CPP", 0x13f4));
		return (char const *)DAT_00B079B0;
	}
	return (char const *)text;
}

// FUNCTION: GAMEMD 0x006AC3E0
int SidebarClass::Max_Visible(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	return Sidebar_Visible_Rows();
#else
	int side = Scen->PlayerSideIndex;
	int reserved;
	if (side == 0) {
		reserved = 0x1a;
	} else if (side == 1) {
		reserved = 0x12;
	} else {
		reserved = 0x12;
	}
	return (SidebarRect.Y - DAT_00B0B4F8 - reserved + SidebarRect.Height - 7) / 50;
#endif
}

// FUNCTION: GAMEMD 0x006AC430
int SidebarClass::GetVisibleCameoCount(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	return Sidebar_Visible_Rows() * Sidebar_Grid_Columns();
#else
	int side = Scen->PlayerSideIndex;
	int reserved;
	if (side == 0) {
		reserved = 0x1a;
	} else if (side == 1) {
		reserved = 0x12;
	} else {
		reserved = 0x12;
	}
	return (SidebarRect.Y - DAT_00B0B4F8 - reserved + SidebarRect.Height - 7) / 50 * 2;
#endif
}

#include "bitfont.h"

// FUNCTION: GAMEMD 0x006AC480
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
static void Print_Cameo_Text_On(Surface * surface, wchar_t const * text, Point2D const & point, Rect const & window, int width)
#else
void __fastcall Print_Cameo_Text(wchar_t const * text, Point2D const & point, Rect const & window, int width)
#endif
{
	if (Map.IsCameoText && text != NULL) {
		Point2D xy = point;
		BitFont * font = BitFont::Instance;
		ColorScheme * scheme = Fetch_Scheme_By_Name("DarkRed", 1);
		RGBClass color = scheme->HSV;
		unsigned pixel = DSurface::Build_Hicolor_Pixel(color);
		LTRBStruct box;
		box.Left = window.X;
		box.Top = window.Y;
		box.Right = window.X + window.Width;
		box.Bottom = window.Y + window.Height;
		font->SetClipMode(true);
		font->SetBounds(&box);
		font->SetColor(pixel);
		int text_width;
		int text_height;
		font->GetTextDimension(text, &text_width, &text_height, width);
		xy.Y += font->field_1C - text_height;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		BitText::Instance->DrawText(font, surface, text, xy.X, xy.Y, width, 0, 0, 0, 0);
#else
		BitText::Instance->DrawText(font, SidebarSurface, text, xy.X, xy.Y, width, 0, 0, 0, 0);
#endif
	}
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
void __fastcall Print_Cameo_Text(wchar_t const * text, Point2D const & point, Rect const & window, int width)
{
	Print_Cameo_Text_On(SidebarSurface, text, point, window, width);
}
#endif

// FUNCTION: GAMEMD 0x006AC5D0
HRESULT SidebarClass::Load(IStream * stream)
{
	return BASECLASS::Load(stream);
}

// FUNCTION: GAMEMD 0x006AC5E0
HRESULT SidebarClass::Save(IStream * stream)
{
	return BASECLASS::Save(stream);
}

// FUNCTION: GAMEMD 0x006AC5F0
void SidebarClass::FUN_006AC5F0(TechnoTypeClass const * type, int frames)
{
	int id;
	for (id = 0; id < InfantryTypes.Count(); id++) {
		if ((void const *)InfantryTypes[id] == (void const *)type) {
			goto found;
		}
	}
	for (id = 0; id < UnitTypes.Count(); id++) {
		if ((void const *)type == (void const *)UnitTypes[id]) {
			goto found;
		}
	}
	for (id = 0; id < AircraftTypes.Count(); id++) {
		if ((void const *)type == (void const *)AircraftTypes[id]) {
			goto found;
		}
	}
	for (id = 0; id < BuildingTypes.Count(); id++) {
		if ((void const *)type == (void const *)BuildingTypes[id]) {
			goto found;
		}
	}
	return;
found:
	RTTIType rtti = type->Fetch_RTTI();
	int tab;
	if (rtti == RTTI_INFANTRY || rtti == RTTI_INFANTRYTYPE) {
		tab = 2;
	} else if (rtti == RTTI_UNIT || rtti == RTTI_UNITTYPE || rtti == RTTI_AIRCRAFT || rtti == RTTI_AIRCRAFTTYPE) {
		tab = 3;
	} else if (rtti == RTTI_BUILDING || rtti == RTTI_BUILDINGTYPE) {
		tab = Build_Category(rtti, id) == 5;
	} else if (rtti == RTTI_SUPERWEAPON || rtti == RTTI_SUPERWEAPONTYPE || rtti == RTTI_SPECIAL) {
		tab = GetObjectTabIdx(rtti,id,false);
	} else {
		return;
	}
	Column[tab].FUN_006AC740(id, frames);
	unknown_53A0 = ::Frame + frames + 1;
}

// FUNCTION: GAMEMD 0x006AC740
void SidebarClass::StripClass::FUN_006AC740(int id, int frames)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	for (int index = 0; index < BuildableCount; index++) {
		if (Buildables[index].BuildableID == id) {
#else
	for (int index = 0; index < MAX_BUILDABLES; index++) {
		if (Buildables[index].BuildableID == id) {
#endif
			Buildables[index].FlashEndFrame = ::Frame + frames;
			return;
		}
	}
}

// SYNTHETIC: GAMEMD 0x006AC780
// ??_GSelectClass@StripClass@SidebarClass@@UAEPAXI@Z

// SYNTHETIC: GAMEMD 0x006AC7A0
// ??_GSBGadgetClass@SidebarClass@@UAEPAXI@Z

// FUNCTION: GAMEMD 0x006AC7C0
// SidebarClass::StripClass::BuildType::BuildType

// SYNTHETIC: GAMEMD 0x006AC7F0
// ??_GSidebarClass@@UAEPAXI@Z

// FUNCTION: GAMEMD 0x006AC840
// DisplayClass::DisplayClass

// FUNCTION: GAMEMD 0x006AC870
// StageClass::StageClass

// TEMPLATE: GAMEMD 0x006AC8D0
// ??0?$DynamicVectorClass@VPoint2D@@@@QAE@IPBVPoint2D@@@Z

// FUNCTION: GAMEMD 0x006A6AF0
bool SidebarClass::Page(bool up, int column)
{
	if (column == -1) column = ActiveTabIndex;
	if (Column[column].Page(up)) {
		Flag_To_Redraw();
		return true;
	}
	return false;
}

// FUNCTION: GAMEMD 0x006A8710
void SidebarClass::StripClass::FUN_006A8710(RTTIType type, int id)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	Buildables.emplace_back();
#endif
	BuildableCount++;
	for (int index = 0; index < BuildableCount; index++) {
		RTTIType otherType = Buildables[index].BuildableType;
		int otherID = Buildables[index].BuildableID;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (index == BuildableCount - 1 || SortsBefore(type, id, otherType, otherID)) {
#else
		if (SortsBefore(type, id, otherType, otherID)) {
#endif
			for (int move = BuildableCount - 1; move > index; move--) {
				Buildables[move] = Buildables[move - 1];
			}
#if defined(YR_X64_DX11)
			YR::Display::quickBar.Shift(ID, index, 1);
			if (ID == 3) YR::Display::vehiclePages.ready = false;
#endif
			Buildables[index].BuildableType = type;
			Buildables[index].BuildableID = id;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			Buildables[index].IsAlt = type == RTTI_BUILDINGTYPE ? Build_Category(type, id) : 0;
			// Country bonuses are fixed for the lifetime of a sidebar entry.
			auto *country = PlayerPtr ? PlayerPtr->Class : nullptr;
			auto *choice = type == RTTI_SPECIAL ? nullptr : Fetch_Techno_Type(type, id);
			Buildables[index].InitialVeteran = country && choice && (
				(type == RTTI_BUILDINGTYPE && country->Starts_Veteran(id)) ||
				(type == RTTI_UNITTYPE && country->VeteranUnits.Is_In_List(static_cast<UnitTypeClass const *>(choice))) ||
				(type == RTTI_INFANTRYTYPE && country->VeteranInfantry.Is_In_List(static_cast<InfantryTypeClass const *>(choice))) ||
				(type == RTTI_AIRCRAFTTYPE && country->VeteranAircraft.Is_In_List(static_cast<AircraftTypeClass const *>(choice))));
#else
			if (type == RTTI_BUILDINGTYPE) Buildables[index].IsAlt = Build_Category(type, id);
#endif
			Buildables[index].Factory = NULL;
			Buildables[index].unknown_10 = 0;
			Buildables[index].Progress.Set_Stage(0);
			Buildables[index].Progress.Set_Rate(0);
			Buildables[index].FlashEndFrame = 0;
			return;
		}
	}
}

extern Rect __fastcall FUN_0072AD90(void);
extern int SidebarWidth;
extern int DAT_007F5BFC;
extern int DAT_00B0B508;
extern int DAT_00B0B50C;
extern int DAT_00B0B510;
extern int DAT_00B0B514;

// FUNCTION: GAMEMD 0x006A5130
void SidebarClass::FUN_006A5130(bool full)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// The sidebar keeps its original layout; a scaled one only changes the
	// screen-space anchor and the height available for cameo rows.
	const bool scaled = !YR::Display::Sidebar_Scale_Native();
	const int virtual_height = YR::Display::Sidebar_Virtual_Height(VisibleRect.Height);
#endif
	if (!full) {
		if (Options.IsSidebarOnRight) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			SidebarRect.X = TacticalRect.X + YR::Display::Battlefield_Screen_Width();
#else
			SidebarRect.X = TacticalRect.X + TacticalRect.Width;
#endif
			SidebarRect.Y = 158;
			SidebarRect.Width = SidebarWidth;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			SidebarRect.Height = scaled
				? virtual_height - 158
				: TacticalRect.Y + YR::Display::Battlefield_Screen_Height() + DAT_007F5BFC - 158;
#else
			SidebarRect.Height = TacticalRect.Y + TacticalRect.Height + DAT_007F5BFC - 158;
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		} else if (scaled) {
			SidebarRect.X = VisibleRect.Width;
			SidebarRect.Y = 158;
			SidebarRect.Width = SidebarWidth;
			SidebarRect.Height = virtual_height - 158;
#endif
		}
	} else {
		Rect bounds = FUN_0072AD90();
		SidebarRect.X = bounds.X + bounds.Width;
		SidebarRect.Y = 158;
		SidebarRect.Width = SidebarWidth;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		SidebarRect.Height = scaled
			? virtual_height - 158
			: bounds.Y + DAT_007F5BFC + bounds.Height - 158;
#else
		SidebarRect.Height = bounds.Y + DAT_007F5BFC + bounds.Height - 158;
#endif
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	int side = AresUI::Style(Scen->PlayerSideIndex);
#else
	int side = Scen->PlayerSideIndex;
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	Sidebar_GridColumns = Sidebar_Grid_Resolve_Columns();
	const int row_height = Sidebar_Grid_Row_Height();
	const int rows = Max_Visible();
	DAT_00B0B500 = row_height;
	DAT_00B0B504 = rows * row_height;
	YR::Display::Set_Sidebar_Cameo_Hud_Fits((!GameExtensions::Yard::Layout().enabled || !Sidebar_Grid_Scaled()) &&
		rows * Sidebar_Grid_Columns() <= YR::Display::SidebarCameoHudSlots);
	Sidebar_Grid_Ensure_Screen(rows);
#else
	DAT_00B0B500 = 50;
	DAT_00B0B504 = Max_Visible() * 50;
#endif
	if (side == 0) {
		DAT_00B0B50C = DAT_00B0B4F8 + DAT_00B0B504 + 7;
		DAT_00B0B510 = 46;
	} else if (side == 1) {
		DAT_00B0B50C = DAT_00B0B4F8 + DAT_00B0B504 + 7;
		DAT_00B0B510 = 45;
	} else {
		DAT_00B0B50C = DAT_00B0B4F8 + DAT_00B0B504 + 7;
		DAT_00B0B510 = 45;
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	DAT_00B0B514 = row_height;
#else
	DAT_00B0B514 = 50;
#endif
	DAT_00B0B4F4 = SidebarRect.X + 22;
	if (side == 0) {
		DAT_00B0B4DC = SidebarRect.X + 20;
		DAT_00B0B4E8 = SidebarRect.X + 26;
		DAT_00B0B508 = SidebarRect.X + 39;
	} else if (side == 1) {
		DAT_00B0B4DC = SidebarRect.X + 33;
		DAT_00B0B4E8 = SidebarRect.X + 20;
		DAT_00B0B508 = SidebarRect.X + 39;
	} else {
		DAT_00B0B4DC = SidebarRect.X + 33;
		DAT_00B0B4E8 = SidebarRect.X + 20;
		DAT_00B0B508 = SidebarRect.X + 39;
	}
}

// SYNTHETIC: GAMEMD 0x006AC890
// ??_EBuildType@StripClass@SidebarClass@@QAEPAXI@Z

int DAT_007F5BE0 = 640;
int DAT_007F5BE4 = 800;
int WideScreenThreshold = 1024;
int DAT_007F5BEC = 480;
int DAT_007F5BF0 = 600;
int DAT_007F5BF4 = 768;
int SidebarWidth = 168;
int DAT_007F5BFC = 32;

bool SidebarClass::IsToEraseSidebarMouse = false;

ShapeSet const * SidebarClass::SidebarBottomShape = NULL;

ShapeSet const * SidebarClass::SidebarMiddleShape = NULL;

ShapeSet const * SidebarClass::SidebarShape = NULL;

void const * FileSystem::DARKEN_SHP;
void * FileSystem::GCLOCK2_SHP;
