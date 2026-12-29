// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#include "always.h"
#include "cctooltip.h"
#include "_map.h"
#include "_rect.h"
#include "_surface.h"
#include "_xmouse.h"
#include "dialog.h"
#include "dsurface.h"
#include "goptions.h"
#include "scheme.h"
#include "geometry.h"
#include "wwfont.h"
#include "color.hh"
#include <math.h>
#include "bitfont.h"
#if defined(YR_X64_DX11)
#include "display/game_movie.h"
#include "game/gpu_panel.h"
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/sidebar_scale.h"
#include "game/extensions/extension_ui.h"
#endif
#if defined(YR_X64_DX11)
#include "game/battlefield_camera.h"
#include "game/extensions/tooltip_ui.h"
#include "game/vector_font.h"
extern Rect * DAT_00B0FC58;
#endif

CCToolTip * ToolTips;

extern RGBClass DAT_00B0FA1C;

// SYNTHETIC: GAMEMD 0x00478990 SYMBOL
// _$E2
// SYNTHETIC: GAMEMD 0x004789B0 SYMBOL
// _$E64
// SYNTHETIC: GAMEMD 0x004789E0 SYMBOL
// _$E67
// SYNTHETIC: GAMEMD 0x00478A00 SYMBOL
// _$E70
// SYNTHETIC: GAMEMD 0x00478A20 SYMBOL
// _$E73
// SYNTHETIC: GAMEMD 0x00478A40 SYMBOL
// _$E76
// SYNTHETIC: GAMEMD 0x00478A60 SYMBOL
// _$E79
// SYNTHETIC: GAMEMD 0x00478A80 SYMBOL
// _$E82
// SYNTHETIC: GAMEMD 0x00478AC0 SYMBOL
// _$E85
// SYNTHETIC: GAMEMD 0x00478AF0 SYMBOL
// _$E88
// SYNTHETIC: GAMEMD 0x00478B20 SYMBOL
// _$E91
// SYNTHETIC: GAMEMD 0x00478B50 SYMBOL
// _$E94
// SYNTHETIC: GAMEMD 0x00478B60 SYMBOL
// _$E97
// SYNTHETIC: GAMEMD 0x00478B80 SYMBOL
// _$E100

// FUNCTION: GAMEMD 0x00478BA0
bool CCToolTip::Update(ToolTipText * text)
{
	if (Get_Mouse_State() >= 0) {
		BitFont *font = BitFont::Instance;
		Rect *trect;
#if defined(YR_X64_DX11)
		Rect screen(YR::Display::Battlefield_Screen_Left(), 0,
			YR::Display::Battlefield_Screen_Width(), YR::Display::Battlefield_Screen_Height());
#endif
		POINT &position = text->Pos;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// A sidebar tooltip lives in the sidebar's own layout and is drawn on
		// its surface, so a scaled sidebar positions it in that layout.
		Rect sidebar_design;
		if (text->OnSidebar && YR::Display::Floating_Radar()) {
			sidebar_design.Set(0, 0, VisibleRect.Width, VisibleRect.Height);
			trect = &sidebar_design;
		} else if (text->OnSidebar && !YR::Display::Sidebar_Scale_Native()) {
			int designX, designY;
			YR::Display::Sidebar_Screen_To_Design(position.x, position.y, designX, designY);
			position.x = designX;
			position.y = designY;
			sidebar_design.Set(0, 0, YR::Display::SidebarDesignWidth,
				YR::Display::Sidebar_Virtual_Height(VisibleRect.Height));
			trect = &sidebar_design;
		} else
#endif
		if (Options.IsSidebarOnRight == true) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#if defined(YR_X64_DX11)
			if (position.x < screen.X + screen.Width) {
#else
			if (position.x < TacticalRect.X + TacticalRect.Width) {
#endif
#else
			if (position.x <= TacticalRect.X + TacticalRect.Width) {
#endif
				trect = &TacticalRect;
			} else {
				trect = &SidebarRect;
				Map.SidebarClass::IsToRedraw = true;
			}
		} else {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (position.x < SidebarRect.X + SidebarRect.Width) {
#else
			if (position.x <= SidebarRect.X + SidebarRect.Width) {
#endif
				trect = &SidebarRect;
				Map.SidebarClass::IsToRedraw = true;
			} else {
				trect = &TacticalRect;
			}
		}

		if (trect) {
#if defined(YR_X64_DX11)
			if (trect == &TacticalRect && YR::Display::Battlefield_Active()) trect = &screen;
#endif
			int width;
			int height;
			font->GetTextDimension(text->Text, &width, &height, trect->Width);
			width += 4;
			height += 3;
			text->TextWidth = max(width, text->TextWidth);
			text->TextHeight = max(height, text->TextHeight);
			if (text->TextWidth >= trect->Width) {
				font->GetTextDimension(text->Text, &width, &height, trect->Width - 4);
				width += 4;
				height += 3;
				text->TextWidth = max(width, text->TextWidth);
				text->TextHeight = max(height, text->TextHeight);
			}
			if (CurrentToolTip && CurrentToolTip->Flag) {
				Rect owner = CurrentToolTip->Region;
				if (owner.X < trect->X + trect->Width / 2) {
					position.x = owner.X + owner.Width - 5;
				} else {
					position.x = owner.X - width + 5;
				}
				position.x = MAX(trect->X, position.x);
				if (owner.Y < trect->Y + trect->Height / 2) {
					position.y = owner.Y + owner.Height - 5;
				} else {
					position.y = owner.Y - height + 5;
				}
				position.y = MAX(trect->Y, position.y);
			} else {
				int x = position.x + text->TextWidth - trect->Width - trect->X;
				if (x > 0) {
					position.x -= x;
				}

				position.y += 16;
				if (position.y + text->TextHeight - trect->Height - trect->Y > 0) {
					position.y = position.y - text->TextHeight - 16;
				}
			}
#if defined(YR_X64_DX11)
			if (text->OnSidebar && YR::Display::Floating_Radar()) {
				const int edge = YR::Display::buildGrid.columns ? YR::Display::buildGrid.left :
					YR::Display::floatingRadar.left;
				position.x = MAX(0, edge - text->TextWidth - 10);
				position.y = MIN(YR::Display::floatingRadar.height + 2,
					VisibleRect.Height - text->TextHeight - 5);
			}
			// Draw uses four pixels of vertical padding, layout uses three.
			// Process runs on hover and again after Tab draws, so the first
			// clean frame after the tooltip goes away also restores the bar.
			if (trect == &TacticalRect && DAT_00B0FC58 &&
				position.y < DAT_00B0FC58->Y + DAT_00B0FC58->Height &&
				position.y + text->TextHeight + 1 > DAT_00B0FC58->Y) {
				Map.Redraw_Tab();
			}
#endif
		}
		return(true);
	}

	return(false);
}

// FUNCTION: GAMEMD 0x00478DB0
void CCToolTip::Reset(const ToolTipText * text)
{
	bool redraw = false;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (text->OnSidebar && !YR::Display::Sidebar_Scale_Native()) {
		redraw = true;
	} else
#endif
	if (Options.IsSidebarOnRight == true) {
#if defined(YR_X64_DX11)
		if (text->Pos.x >= TacticalRect.X + YR::Display::Battlefield_Screen_Width()) {
#else
		if (text->Pos.x >= TacticalRect.X + TacticalRect.Width) {
#endif
			redraw = true;
		}
	} else {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (text->Pos.x < SidebarRect.X + SidebarRect.Width) {
#else
		if (text->Pos.x <= SidebarRect.X + SidebarRect.Width) {
#endif
			redraw = true;
		}
	}

	if (redraw) {
		Map.SidebarClass::IsToRedraw = true;
		Map.SidebarClass::IsForceCompleteRedraw = true;
	}
	Map.Flag_To_Redraw();
	BASECLASS::Reset(text);
}

// FUNCTION: GAMEMD 0x00478E10
void CCToolTip::Draw_Current(bool sidebar)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (GameExtensions::ProtocolPanelOpen()) {
		if (IsToolTipShowing()) Hide();
		return;
	}
#endif
#if defined(YR_X64_DX11)
	if (IsActive && Get_Mouse_State() >= 0 && GameExtensions::Tips::Draw(sidebar,
		CurrentToolTip && CurrentToolTip->OnSidebar ? int(CurrentToolTip->ID) : -1)) return;
#endif
	UseSidebarSurface = sidebar;
	BASECLASS::Draw_Current(sidebar == 0);
}

namespace Drawing { extern RGBClass TooltipColor; }

// FUNCTION: GAMEMD 0x00478E30
void CCToolTip::Draw(ToolTipText const * text)
{
	Rect drawrect;
	Point2D point(text->Pos.x, text->Pos.y);
	Surface * surface = NULL;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// A scaled sidebar has already converted the tooltip into its own layout.
	if (text->OnSidebar && YR::Display::Floating_Radar()) {
		surface = CompositeSurface;
	} else if (text->OnSidebar && !YR::Display::Sidebar_Scale_Native()) {
		surface = SidebarSurface;
		Map.IsToBlitSidebar = true;
	} else
#endif
	if (Options.IsSidebarOnRight == true) {
		int offset = TacticalRect.X + TacticalRect.Width;
#if defined(YR_X64_DX11)
		offset = TacticalRect.X + YR::Display::Battlefield_Screen_Width();
#endif
		if (point.X + text->TextWidth <= offset) {
			surface = CompositeSurface;
		} else if (UseSidebarSurface == true && point.X >= offset) {
			surface = SidebarSurface;
			point.X -= offset;
			Map.IsToBlitSidebar = true;
		}
	} else {
		int offset = SidebarRect.X + SidebarRect.Width;
		if (point.X >= offset) {
			surface = CompositeSurface;
			point.X -= offset;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		} else if (UseSidebarSurface == true && point.X + text->TextWidth <= offset) {
#else
		} else if (UseSidebarSurface == true && point.X + text->TextWidth < offset) {
#endif
			surface = SidebarSurface;
			Map.IsToBlitSidebar = true;
		}
	}
	if (surface) {
#if defined(YR_X64_DX11)
		if (surface == CompositeSurface && YR::Display::Battlefield_Active())
			surface = YR::Display::Battle_Hud_Surface();
#endif
		LTRBStruct bounds;
		bounds.Right = bounds.Left = point.X;
		bounds.Bottom = bounds.Top = point.Y;
		BitFont * font = BitFont::Instance;
		int textwidth;
		int textheight;
		int wrap = surface->Get_Width();
#if defined(YR_X64_DX11)
		const auto* legacy = YR::Text::Legacy();
		// PowerClass::GADGET_POWER. Reserve the actual margins in the
		// wrap calculation so long localized values fit the power panel.
		const bool power = CurrentToolTip && CurrentToolTip->ID == 999 && legacy && legacy->tipBox;
		if (power && wrap>8) wrap-=8;
#endif
		font->GetTextDimension(text->Text, &textwidth, &textheight, wrap);
		bounds.Right = bounds.Left + textwidth;
		bounds.Bottom = bounds.Top + textheight;
		int width = bounds.Right - bounds.Left + 8;
		int height = bounds.Bottom - bounds.Top + 4;
		if (bounds.Left + width > surface->Get_Width()) bounds.Left = surface->Get_Width() - width;
#if defined(YR_X64_DX11)
		if (power) {
			bounds.Left = MAX(0,bounds.Left);
			bounds.Top = MAX(0,MIN(bounds.Top,surface->Get_Height()-height));
		}
#endif
		bounds.Right = bounds.Left + width;
		bounds.Bottom = bounds.Top + height;
		int color = DSurface::Build_Hicolor_Pixel(DAT_00B0FA1C);
		drawrect.Set(bounds.Left, bounds.Top, width, height);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (surface == SidebarSurface) {
			YR::Display::Set_Sidebar_Tooltip_Bounds(drawrect.X, drawrect.Y, drawrect.Width, drawrect.Height);
		}
#endif
#if defined(YR_X64_DX11)
		if (surface == SidebarSurface) {
			YR::Display::Cover_Radar_Movie(drawrect.X, drawrect.Y, drawrect.Width, drawrect.Height);
		}
		// Keep the opaque background, outline and clipped BitFont glyphs in
		// one ordered update after the strip and controls.
		YR::Display::SidebarPanelScope tip(YR::Display::SidebarPanelScope::Tooltip);
		if (GameExtensions::Tips::DrawNative(*surface,drawrect.X,drawrect.Y,width,height,text->Text)) return;
#endif
		surface->Fill_Rect(drawrect, TBLACK);
		surface->Draw_Rect(drawrect, color);
		font->SetClipMode(true);
		font->SetBounds(&bounds);
		font->SetColor(color);
		BitText::Instance->DrawText(font, surface, text->Text, bounds.Left + 4, bounds.Top + 2,
			bounds.Right - bounds.Left, bounds.Bottom - bounds.Top, 0, 0, 0);
#if defined(YR_X64_DX11)
		if (surface == YR::Display::Battle_Hud_Surface())
			YR::Display::Publish_Battle_Hud(drawrect.X, drawrect.Y, drawrect.Width, drawrect.Height, 3);
#endif
	}
}

// FUNCTION: GAMEMD 0x00479050
const char * CCToolTip::ToolTip_Text(int id)
{
	if (Get_Mouse_State() < 0) {
		return(NULL);
	}
	return(Map.Help_Text(id));
}
