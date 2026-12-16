// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors

#include "always.h"
#include "game/sidebar_scale.h"
#if defined(YR_X64_DX11)
#include "display/battle_presentation.h"
#endif
#include "dbgprint.h"
#include "globals.h"
#include "goptions.h"
#include "_rect.h"

namespace YR::Display {

void Apply_Sidebar_Scale(int requested, int screenWidth, int screenHeight)
{
	const int fitted = Fit_Sidebar_Scale(requested, screenWidth, screenHeight);
	Set_Sidebar_Scale_Percent(fitted);
	DebugString("Sidebar scale %d%% (requested %d%%, screen %dx%d)\n",
		fitted, requested, screenWidth, screenHeight);
}

int Sidebar_Screen_Left()
{
	if (Floating_Radar()) return floatingRadar.left;
	return Options.IsSidebarOnRight ? SidebarRect.X : 0;
}

int Sidebar_Screen_Anchor()
{
	return SidebarRect.X;
}

void Sidebar_Screen_To_Design(int x, int y, int& designX, int& designY)
{
	if (Floating_Radar()) {
		if (buildGrid.Contains(x, y)) {
			buildGrid.ToDesign(x, y, Sidebar_Screen_Anchor(), designX, designY);
			return;
		}
#if defined(YR_X64_DX11)
		y += int(battlePresentation.radarLift);
#endif
		floatingRadar.ToDesign(x, y, Sidebar_Screen_Anchor(), designX, designY);
		return;
	}
	if (Sidebar_Scale_Native()) {
		designX = x;
		designY = y;
		return;
	}

	// The anchor places the controls in the layout; the sidebar's left edge is
	// where its visible strip starts. They differ only on the left side.
	const int left = Sidebar_Screen_Left();
	designX = Sidebar_Screen_Anchor() + Sidebar_To_Design(x - left);
	designY = Sidebar_To_Design(y);
}

} // namespace YR::Display
