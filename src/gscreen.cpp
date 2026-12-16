// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#define DIRECTDRAW_VERSION 0x0300
#include "always.h"
#include "ftimer.h"
#include <d3d.h>
#include "rect.h"
#include "geometry.h"

extern bool Debug_Map;

// SYNTHETIC: GAMEMD 0x004F4030 SYMBOL
// _$E5
// SYNTHETIC: GAMEMD 0x004F4060 SYMBOL
// _$E8
// SYNTHETIC: GAMEMD 0x004F4080 SYMBOL
// _$E11
// SYNTHETIC: GAMEMD 0x004F40A0 SYMBOL
// _$E14
// SYNTHETIC: GAMEMD 0x004F40C0 SYMBOL
// _$E17
// SYNTHETIC: GAMEMD 0x004F40E0 SYMBOL
// _$E20
// SYNTHETIC: GAMEMD 0x004F4100 SYMBOL
// _$E23
// SYNTHETIC: GAMEMD 0x004F4140 SYMBOL
// _$E26
// SYNTHETIC: GAMEMD 0x004F4170 SYMBOL
// _$E29
// SYNTHETIC: GAMEMD 0x004F41A0 SYMBOL
// _$E32
// SYNTHETIC: GAMEMD 0x004F41D0 SYMBOL
// _$E35
// SYNTHETIC: GAMEMD 0x004F41E0 SYMBOL
// _$E38

#include "gscreen.h"
#include "_bench.h"
#include "_keyboar.h"
#include "_map.h"
#include "_rect.h"
#include "_surface.h"
#include "_tactica.h"
#include "_tooltip.h"
#include "_xmouse.h"
#include "bench.h"
#include "cctooltip.h"
#include "gadget.h"
#include "goptions.h"
#include "keyboard.h"
#include "session.h"
#include "surface.h"
#include "tactical.h"
#include "dsurface.h"
#if defined(YR_X64_DX11)
#include "display/battle_presentation.h"
#include "game/battlefield_camera.h"
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "bitfont.h"
#include "rgb.h"
#include "game/performance_hud.h"
#include "game/frame_cost.h"
#include "game/engine_scenario.h"
#include "game/sidebar_scale.h"
extern const wchar_t *AresReleaseNote;
namespace OwnerDraw {
int __fastcall DrawWideText(Surface *, wchar_t const *, LTRBStruct *, BitFont *, unsigned, int, int, int, int, int);
}

static int Draw_Release_Note(const wchar_t *text, Surface& target, const Rect& view)
{
	auto font = BitFont::Instance;
	if (!font || view.Width <= 8 || view.Height <= 8) return 0;
	int w = 0, h = 0;
	font->GetTextDimension(text, &w, &h, view.Width - 8);
	if (w <= 0 || h <= 0) return 0;
	w = MIN(w, view.Width - 8);
	h = MIN(h, view.Height - 8);
	Rect box(view.X, view.Y + view.Height - h - 4, w + 4, h + 4);
	target.Fill_Rect(view, box, 0);
	LTRBStruct area{box.X + 2, box.Y + 2, box.X + 2 + w, box.Y + 2 + h};
	OwnerDraw::DrawWideText(&target, text, &area, font, 0xff, 0, 0xc, 0, 0, 0);
#if defined(YR_X64_DX11)
	YR::Display::Publish_Battle_Hud(box.X, box.Y, box.Width, box.Height, 0);
#endif
	return box.Height;
}

Rect YR::PerfHud::Panel::Draw(Surface& destination, const Rect& view, int bottomInset) const
{
	auto* font = BitFont::Instance;
	if (!rows || !font || !BitText::Instance) return {0, 0, 0, 0};
	const int step = font->field_1C + 2;
	const int height = rows * step;
	// Measure on a new reading, mode or font, never for each glyph on every frame.
	if (!measured || face != font->InternalPTR || lineHeight != step) {
		measured = 0;
		for (int i = 0; i < rows; ++i) {
			int w = 0, h = 0;
			font->GetTextDimension(lines[i].text, &w, &h, 0);
			measured = MAX(measured, w);
		}
		face = font->InternalPTR;
		lineHeight = step;
	}
	const int width = MIN(measured + 2, view.Width - 20);
	const int top = view.Height - bottomInset - height - 8;
	if (top < 3 || width <= 2 || !measured) return {0, 0, 0, 0};

	const int x = view.X + 10, y = view.Y + top;
	const Rect background(x - 5, y - 3, width + 10, height + 6);
#if defined(YR_X64_DX11)
	if (&destination == YR::Display::Battle_Hud_Surface()) destination.Fill_Rect(background, 0);
	else
#endif
	destination.Fill_Rect_Trans(background, RGBClass(0, 0, 0), 50);
	LTRBStruct bounds{x, y, x + width - 1, y + height - 1};
	auto saved = font->Bounds;
	const auto clip = font->SetClipMode(true);
	const auto color = font->Color;
	const auto shadow = font->DefaultColor2;
	const int origin = font->field_20;
	font->SetBounds(&bounds);
	font->SetShadowColor(0);
	for (int i = 0; i < rows; ++i) {
		const auto& line = lines[i];
		const auto pixel = line.level == Level::Normal ? DSurface::Build_Hicolor_Pixel(72, 255, 96)
			: line.level == Level::Warning ? DSurface::Build_Hicolor_Pixel(255, 224, 32)
			: line.level == Level::Critical ? DSurface::Build_Hicolor_Pixel(255, 64, 48)
			: DSurface::Build_Hicolor_Pixel(208, 208, 208);
		font->SetColor(static_cast<unsigned short>(pixel));
		BitText::Instance->DrawShadow(font, &destination, line.text, x, y + i * step,
			width - 1, step, 0, 0, 0);
	}
	font->Set_Tab_Origin(origin);
	font->SetColor(color);
	font->SetShadowColor(shadow);
	font->SetClipMode(clip);
	font->SetBounds(&saved);
	return background;
}
#endif
#include "bench.hh"
#if defined(YR_X64_DX11)
#include "game/gpu_sprite_batch.h"
#include "game/gpu_chrono.h"
#include "game/menu_blit.h"
#include "globals.h"
#endif

// SYNTHETIC: GAMEMD 0x004F4010 SYMBOL
// _$E2

GadgetClass * GScreenClass::Buttons = NULL;

#include "texture3d.h"

namespace Game { bool bDirect3DIsUseable; }
LPDIRECT3DDEVICE2 DAT_008A0DF8;
extern Texture3D * DAT_008A0E08;
Texture3D * DAT_008A0E0C;
Texture3DCache * DAT_008A0E10;
bool DAT_00A9FA94;

// SYNTHETIC: GAMEMD 0x004F4200 SYMBOL
// _$E41

// FUNCTION: GAMEMD 0x004F4220
GScreenClass::GScreenClass(void) :
	ScreenX(0),
	ScreenY(0),
	DrawFlags(GS_REDRAW_ALL)
{
}

// FUNCTION: GAMEMD 0x004F4240
LONG GScreenClass::QueryInterface(REFIID riid, LPVOID * ppvObject)
{
	if (ppvObject == NULL) {
		return(E_POINTER);
	}

	if (riid != IID_IUnknown && riid != IID_IGameMap) {
		return(E_NOINTERFACE);
	}

	*ppvObject = reinterpret_cast<IGameMap *>(this);

	reinterpret_cast<IUnknown *>(*ppvObject)->AddRef();
	return(S_OK);
}

// FUNCTION: GAMEMD 0x004F42A0
void GScreenClass::One_Time(void)
{
	Buttons = 0;
}

// FUNCTION: GAMEMD 0x004F42B0
void GScreenClass::Init(TheaterType theater)
{
	Init_Clear();
	Init_IO();
}

// FUNCTION: GAMEMD 0x004F42D0
void GScreenClass::Init_Clear(void)
{
	DrawFlags = GS_REDRAW_ALL;
}

// FUNCTION: GAMEMD 0x004F42E0
void GScreenClass::Init_IO(void)
{
	Buttons = 0;
}

// FUNCTION: GAMEMD 0x004F42F0
void GScreenClass::Flag_To_Redraw(GScreenRedrawFlags flags)
{
	if (TacticalMap != NULL) {
		TacticalMap->IsToRedraw = true;
	}

	if (flags != GS_REDRAW_DIRTY) {
		if (DrawFlags != GS_REDRAW_ALL) {
			DrawFlags = flags;
		}
		Map.Increment_Redraw_Counter();
	}
}

// FUNCTION: GAMEMD 0x004F4320
void GScreenClass::Input(KeyNumType & key, int & x, int & y)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	FrameCost::Timer controls(FrameCost::InputControls);
    YR::Common::Engine::InputScope localInput;
#endif
	x = Get_Mouse_X();
	y = Get_Mouse_Y();

	if (Buttons != NULL) {
		if (Buttons->Is_List_To_Redraw()) {
			Flag_To_Redraw();
		}

		Surface * oldpage = LogicalSurface;
		LogicalSurface = HiddenSurface;

		key = Buttons->Input();

		LogicalSurface = oldpage;

	} else {
		key = Keyboard->Check();

		if (key != 0) {
			key = Keyboard->Get();
		}
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	controls.Next(FrameCost::InputScreenAI);
#endif
	AI(key, Point2D(x, y));
}

// FUNCTION: GAMEMD 0x004F43F0
bool GScreenClass::SetButtons(GadgetClass & gadget)
{
	return Buttons == &gadget.Head_Of_List();
}

// FUNCTION: GAMEMD 0x004F4410
bool GScreenClass::Add_A_Button(GadgetClass & gadget)
{
	if (SetButtons(gadget)) {
		return false;
	}

	if (Buttons) {
		gadget.Add_Tail(*Buttons);
	} else {
		Buttons = &gadget;
	}
	return true;
}

// FUNCTION: GAMEMD 0x004F4450
bool GScreenClass::Remove_A_Button(GadgetClass & gadget)
{
	if (!SetButtons(gadget)) {
		return false;
	}

	Buttons = (GadgetClass *)gadget.Remove();
	return true;
}

extern bool FUN_0053BAE0(void);
extern void Multiplayer_Debug_Print(bool);

// FUNCTION: GAMEMD 0x004F4480
void GScreenClass::Render(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    YR::Common::Engine::PresentationScope displayScope;
#endif
#if defined(YR_X64_DX11)
	const bool drawTactical = !FUN_0053BAE0();
	if (YR::Display::Battlefield_Active()) {
		// The radar and sliding strip own snapshots. Text layers are rebuilt below.
		YR::Display::battleHud.mask &= Map.IsSidebarActive && !Debug_Map
			? (1u << YR::Display::BattleHud::RadarSlot) | (1u << YR::Display::BattleHud::DrawerSlot) : 0u;
	}
	// The nested chrono capture draws the new world without presenting it.
	// Transition frames still need the ordered scene queue for later UI draws.
	// Transition frames skip the pan pass that retires the previous foreground.
	// Start their queue empty while retaining the independent frozen scene.
	if (!drawTactical) YR::Display::Invalidate_Terrain_Frame();
	YR::Display::SpriteFrameScope frame(GameActive && ScenarioActive && TacticalActive);
#endif
	Surface * oldpage = LogicalSurface;
	LogicalSurface = CompositeSurface;

	MouseCursor->Erase_Mouse(CompositeSurface);

	bool redraw = DrawFlags != GS_REDRAW_DIRTY;
	bool complete = DrawFlags == GS_REDRAW_ALL;
#if defined(YR_X64_DX11)
	// A frozen chrono frame consumes no terrain, depth or sidebar redraws.
	// Keep requests from campaign actions until a live pass handles them.
	if (drawTactical) {
		DrawFlags = GS_REDRAW_DIRTY;
#else
	DrawFlags = GS_REDRAW_DIRTY;
	if (!FUN_0053BAE0()) {
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		FrameCost::Timer costPan(FrameCost::Pan);
#endif
		TacticalMap->Render(CompositeSurface, redraw, DRAW_PASS_PAN);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		costPan.Stop();
		FrameCost::Timer costBackground(FrameCost::Background);
#endif
		TacticalMap->Render(CompositeSurface, redraw, DRAW_PASS_BACKGROUND);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		costBackground.Stop();
		FrameCost::Timer costSidebar(FrameCost::Sidebar);
#endif
		Draw_It(complete);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		costSidebar.Stop();
		FrameCost::Timer costForeground(FrameCost::Foreground);
#endif
		TacticalMap->Render(CompositeSurface, redraw, DRAW_PASS_FOREGROUND);
#if defined(YR_X64_DX11)
	} else {
		YR::Display::Draw_Chrono(*CompositeSurface, TacticalRect);
#endif
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	FrameCost::Timer overlay_cost(FrameCost::Overlay);
#endif
	if (SidebarClass::IsToEraseSidebarMouse && !Debug_Map) {
		MouseCursor->Erase_Mouse(SidebarSurface, true);
		SidebarClass::IsToEraseSidebarMouse = false;
	}

	if (Buttons) Buttons->Draw_All(false);

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	Surface* hud = CompositeSurface;
	Rect view = TacticalRect;
#if defined(YR_X64_DX11)
	if (auto* overlay = YR::Display::Battle_Hud_Surface()) {
		hud = overlay;
		view.Width = YR::Display::Battlefield_Screen_Width();
		view.Height = YR::Display::Battlefield_Screen_Height();
	}
#endif
	const int noteHeight = AresReleaseNote ? Draw_Release_Note(AresReleaseNote, *hud, view) : 0;
	if (GameActive && ScenarioActive && TacticalActive && TacticalMap && YR::PerfHud::Current() != YR::PerfHud::Mode::Hidden) {
		const Rect panel = YR::PerfHud::Read().Draw(*hud, view, noteHeight);
#if defined(YR_X64_DX11)
		if (hud != CompositeSurface) YR::Display::Publish_Battle_Hud(panel.X, panel.Y, panel.Width, panel.Height, 1);
		else
#endif
		if (panel.Is_Valid()) TacticalMap->Register_Dirty_Area(panel - TacticalRect.TopLeft);
	}
#endif
	Session.Messages.Draw();

	if (ToolTips != NULL) {
		ToolTips->Draw_Current();
	}

	if (Session.EnableMultiplayerDebug) {
		Multiplayer_Debug_Print(false);
	}

	MouseCursor->Draw_Mouse(CompositeSurface);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	overlay_cost.Stop();
	FrameCost::Timer blit_cost(FrameCost::Blit);
#endif
	Blit_Display();
	LogicalSurface = oldpage;
}

// FUNCTION: GAMEMD 0x004F45B0
void GScreenClass::Blit_Display(void)
{
#if !defined(YR_X64_DX11)
	if (Game::bDirect3DIsUseable && DAT_008A0E08 != NULL && DAT_008A0DF8->BeginScene() == 0) {
		if (DAT_008A0E08->FUN_004A33A0(NULL) == 0) {
			if (DAT_008A0E0C == NULL || DAT_008A0E0C->FUN_004A33A0(NULL) == 0) {
				if (DAT_008A0E10 != NULL) {
					if (DAT_008A0E0C != NULL) {
						Triangle3D a;
						Triangle3D b;
						a.Set_Color(0x80, 0x80, 0x80);
						b.Set_Color(0x80, 0x80, 0x80);
						a.Set_Vertex(0, 0.0f, 0.0f, 0.01f, 0.0f, 0.0f);
						a.Set_Vertex(1, 0.0f, 255.0f, 0.01f, 0.0f, 1.0f);
						a.Set_Vertex(2, 255.0f, 255.0f, 0.01f, 1.0f, 1.0f);
						b.Set_Vertex(0, 0.0f, 0.0f, 0.01f, 0.0f, 0.0f);
						b.Set_Vertex(1, 255.0f, 255.0f, 0.01f, 1.0f, 1.0f);
						b.Set_Vertex(2, 255.0f, 0.0f, 0.01f, 1.0f, 0.0f);
						DAT_008A0E10->Add(a);
						DAT_008A0E10->Add(b);
					}
					DAT_008A0E10->Flush(CompositeSurface->Get_DD_Surface());
				}
			}
		}
		DAT_008A0DF8->EndScene();
	}
#endif

	if (!DAT_00A9FA94) {
		Update_Visible_Surface(false, CompositeSurface, NULL);
		DAT_00A9FA94 = false;
	}
}

extern bool TacticalActive;
extern Rect * DAT_00B0FC58;

// FUNCTION: GAMEMD 0x004F4780
void __fastcall Update_Visible_Surface(bool flip_mouse, Surface *surface, Rect *rect)
{
	Rect default_rect;

	if (rect == NULL) {
		default_rect = surface->Get_Rect();
		rect = &default_rect;
	}

	RECT client_rect;

	if (!GetClientRect(MainWindow, &client_rect)) {
		return;
	}

	POINT screen_pt;

	screen_pt.x = client_rect.left;
	screen_pt.y = client_rect.top;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!DSurface::Client_To_Surface(MainWindow, &screen_pt)) {
#else
	if (!ClientToScreen(MainWindow, &screen_pt)) {
#endif
		return;
	}

	Rect dest_rect(screen_pt.x, screen_pt.y, surface->Get_Width(), surface->Get_Height());

	if (Map.ScreenX == 0 && Map.ScreenY == 0) {
	} else {
		if (Map.ScreenX > 0) {
			dest_rect.X += Map.ScreenX;
			dest_rect.Width -= Map.ScreenX;
		} else if (Map.ScreenX < 0) {
			dest_rect.Width += Map.ScreenX;
		}
		if (Map.ScreenY > 0) {
			dest_rect.Y += Map.ScreenY;
			dest_rect.Height -= Map.ScreenY;
		} else if (Map.ScreenY < 0) {
			dest_rect.Height += Map.ScreenY;
		}
	}

	if (!Options.IsSidebarOnRight && !Debug_Map) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		const int sidebar_width = YR::Display::Sidebar_Screen_Width();
#else
		const int sidebar_width = SidebarSurface->Get_Width();
#endif
		dest_rect.X += MAX(MIN(sidebar_width, VisibleRect.Width - dest_rect.Width), 0);
	}

	{
	Rect src_rect = *rect;

	if (TacticalMap && (TacticalMap->ZoomFactor != 1.0)) {
		int zoom_surface_width = surface->Get_Width();
		int zoom_surface_height = surface->Get_Height();

		Rect tmp;
		double zoomed_width = (double)zoom_surface_width / TacticalMap->ZoomFactor;
		tmp.X = (int)(((double)zoom_surface_width - zoomed_width) / 2.0);
		double zoomed_height = (double)zoom_surface_height / TacticalMap->ZoomFactor;
		tmp.Y = (int)(((double)zoom_surface_height - zoomed_height) / 2.0);
		tmp.Width = (int)zoomed_width;
		tmp.Height = (int)zoomed_height;

		src_rect = tmp;

	} else {
		if (src_rect.Width >= dest_rect.Width) {
			src_rect.Width = dest_rect.Width;
		}
		if (src_rect.Height >= dest_rect.Height) {
			src_rect.Height = dest_rect.Height;
		}
	}

	if (Map.ScreenY < 0) {
		src_rect.Y -= Map.ScreenY;
	}

	if (Map.ScreenX < 0) {
		src_rect.X -= Map.ScreenX;
	}

	if (TacticalActive) {
#if defined(YR_X64_DX11)
		// An unchanged command bar may exist only in the retained DX11
		// frame. Only copy its rows from the composite when Tab drew them.
		// A tooltip crossing the bar requests that draw during layout.
		bool showing = surface != CompositeSurface && ToolTips != NULL && ToolTips->IsToolTipShowing();
#else
		bool showing = ToolTips != NULL && ToolTips->IsToolTipShowing();
#endif
		if (!Map.unknown_byte_5546 && Map.ScreenY == 0 && !showing) {
			dest_rect.Height -= DAT_00B0FC58->Height;
			src_rect.Height -= DAT_00B0FC58->Height;
		}
	}

	if (Map.ScreenX != 0) {
		Rect fill_rect(screen_pt.x, screen_pt.y, abs(Map.ScreenX), surface->Get_Height() - DAT_00B0FC58->Height);
		fill_rect.X = Map.ScreenX < 0 ? dest_rect.X + dest_rect.Width : dest_rect.X - Map.ScreenX;

		VisibleSurface->Fill_Rect(VisibleSurface->Get_Rect(), fill_rect, 0);
	}

	if (Map.ScreenY != 0) {
		Rect fill_rect(screen_pt.x, 0, surface->Get_Width(), abs(Map.ScreenY));
		fill_rect.Y = Map.ScreenY < 0 ? dest_rect.Y + dest_rect.Height : dest_rect.Y - Map.ScreenY;

		VisibleSurface->Fill_Rect(VisibleSurface->Get_Rect(), fill_rect, 0);
	}

	if (flip_mouse && MouseCursor != NULL) {
		MouseCursor->Draw_Mouse(surface, false);
	}

#if defined(YR_X64_DX11)
	if (dest_rect.Width == src_rect.Width && dest_rect.Height == src_rect.Height) {
		// Movie_Update_Visible_Surface can switch to AlternateSurface. The
		// primary still holds the previous pixels, whichever source drew them.
		const bool backdrop = !ScenarioActive && !TacticalActive
			&& (surface == HiddenSurface || (surface == AlternateSurface && !flip_mouse && rect == &default_rect));
		// Title_Screen_Restore replaces the last battlefield. Decide before
		// SpriteCopyScope requests the old destination for an ordinary blit.
		if (backdrop && !flip_mouse && surface == HiddenSurface && dest_rect == src_rect
			&& !Session.FUN_0069BBE0()
			&& YR::Display::Try_Replace_Menu_Backdrop(*VisibleSurface, *surface, dest_rect)) return;
		FrameCost::Timer setup(FrameCost::BlitSetup, surface == CompositeSurface);
		YR::Display::SpriteCopyScope copy(VisibleSurface, dest_rect, surface, src_rect);
		setup.Stop();
		// Select_Game copies HiddenSurface again before Session.Resume,
		// sometimes stopping above the command bar.
		const bool starting = surface == HiddenSurface && ScenarioActive && TacticalActive
			&& !::Frame && flip_mouse && rect == &default_rect;
		if ((backdrop || starting) && !Session.FUN_0069BBE0()
			&& surface != VisibleSurface && dest_rect == src_rect && !dest_rect.X && !dest_rect.Y
			&& dest_rect.Width == surface->Get_Width() && dest_rect.Height > 0
			&& dest_rect.Height <= surface->Get_Height() && surface->Get_Rect() == VisibleSurface->Get_Rect()
			&& !surface->Is_Locked() && !VisibleSurface->Is_Locked()
			&& typeid(*surface) == typeid(DSurface) && !surface->Is_Direct_Draw()
			&& typeid(*VisibleSurface) == typeid(DSurface)
			&& static_cast<DSurface *>(VisibleSurface)->Uses_Window_Presentation()) {
			// SpriteCopyScope already guards both surfaces. Prep_For_Blit
			// takes the only pixel locks, released before notification.
			const auto damage = YR::Display::Copy_Menu_Base(*static_cast<DSurface *>(VisibleSurface),
				*surface, dest_rect, src_rect);
			YR::Display::Request_Menu_Present(damage);
			if (damage.edges != UINT64_MAX) copy.Commit();
		} else {
			FrameCost::Timer transfer(FrameCost::BlitCopy, surface == CompositeSurface);
			bool copied = copy.Copy_Visible_Base();
			if (!copied) {
				transfer.Next(FrameCost::BlitFallback);
				if (surface == CompositeSurface) FrameCost::Add(FrameCost::VisibleFallbacks);
				copied = VisibleSurface->Blit_From(dest_rect, *surface, src_rect, false, _dialog_count == 0);
			}
			if (copied) {
				transfer.Next(FrameCost::BlitPublish);
				copy.Commit();
			}
		}
	} else
#endif
	{
		VisibleSurface->Blit_From(dest_rect, *surface, src_rect, false, _dialog_count == 0);
	}

	if (flip_mouse && MouseCursor != NULL) {
		Sleep(50);
		MouseCursor->Erase_Mouse(surface, false);
	}
	}
}


// FUNCTION: GAMEMD 0x004F4BB0
void GScreenClass::AI(KeyNumType &, Point2D const &)
{
	if (!(::Frame & 1)) {
		if (ScreenX < 0) {
			ScreenX = -1 - ScreenX;
		} else if (ScreenX > 0) {
			ScreenX = 1 - ScreenX;
		}
		if (ScreenY < 0) {
			ScreenY = -1 - ScreenY;
		} else if (ScreenY > 0) {
			ScreenY = 1 - ScreenY;
		}
	}
}

// FUNCTION: GAMEMD 0x004F4C00
// GScreenClass::~GScreenClass
