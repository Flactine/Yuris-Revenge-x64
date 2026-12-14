// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
#include "sidebar_scale.h"

#include <cstdio>
#include <cstdlib>

namespace {

void Require(bool ok, const char* message)
{
	if (!ok) {
		std::fprintf(stderr, "%s\n", message);
		std::exit(1);
	}
}

} // namespace

int main()
{
	using namespace YR::Display;

	Set_Sidebar_Scale_Percent(SidebarScaleNormal);
	Require(Sidebar_Scale_Native(), "default must be native");
	Require(Sidebar_Screen_Width() == SidebarDesignWidth, "native width");
	for (int x = 0; x <= 800; ++x) {
		Require(Sidebar_To_Screen(x) == x && Sidebar_To_Design(x) == x, "native identity");
	}

	// Every supported size is a one-to-one partition of the screen, so the
	// mouse mapping returns the exact design pixel it was taken from.
	for (int percent = SidebarScaleMin; percent <= SidebarScaleMax; ++percent) {
		Set_Sidebar_Scale_Percent(percent);
		Require(Sidebar_Scale_Percent() == percent, "stored percent");
		int previous = -1;
		for (int x = 0; x <= 3000; ++x) {
			const int screen = Sidebar_To_Screen(x);
			Require(screen > previous, "screen mapping must keep every pixel");
			previous = screen;
			Require(Sidebar_To_Design(screen) == x, "hit mapping must invert the screen mapping");
		}
		const int width = Sidebar_Screen_Width();
		Require(width == (SidebarDesignWidth * percent + SidebarScaleNormal / 2) / SidebarScaleNormal,
			"screen width rounds once");
	}

	Set_Sidebar_Scale_Percent(150);
	Require(Sidebar_Screen_Width() == 252, "large width");
	Require(Sidebar_Virtual_Height(600) == 400, "large virtual height");
	Require(Sidebar_To_Screen(158) == 237, "header starts at its scaled row");
	Require(Sidebar_To_Screen(227) == 341, "first cameo row starts at its scaled row");
	Require(Sidebar_To_Design(341) == 227, "first cameo row is hit");
	Require(Sidebar_To_Screen(276) == 414, "last cameo row starts at its scaled row");
	Require(Sidebar_To_Design(415) == 277, "row after the last one starts at 277");
	Require(Sidebar_To_Design(414) == 276, "last cameo row is hit");

	Set_Sidebar_Scale_Percent(200);
	Require(Sidebar_Screen_Width() == 336, "extra large width");
	Require(Sidebar_Virtual_Height(1080) == 540, "extra large virtual height");
	Require(Sidebar_To_Screen(300) == 600, "double height");

	Set_Sidebar_Scale_Percent(1000);
	Require(Sidebar_Scale_Percent() == SidebarScaleMax, "clamp high");
	Set_Sidebar_Scale_Percent(1);
	Require(Sidebar_Scale_Percent() == SidebarScaleMin, "clamp low");

	// Picking a size for a screen keeps two cameo rows and a usable battlefield.
	Require(Fit_Sidebar_Scale(200, 800, 600) < 200, "XL cannot fit six hundred lines");
	Require(Fit_Sidebar_Scale(150, 800, 600) == 150, "large fits six hundred lines");
	Require(Fit_Sidebar_Scale(200, 1280, 720) == 200, "XL fits seven hundred twenty lines");
	Require(Fit_Sidebar_Scale(200, 1920, 1080) == 200, "XL fits a thousand eighty lines");
	Require(Fit_Sidebar_Scale(150, 640, 480) < 150, "large cannot fit four hundred eighty lines");
	Require(Fit_Sidebar_Scale(100, 800, 600) == 100, "original size always fits");
	Require(Fit_Sidebar_Scale(0, 800, 600) == 100, "unknown request stays original");
	Require(Fit_Sidebar_Scale(200, 800, 0) == 100, "missing screen stays original");

	// A fitted size must satisfy both limits it was chosen for.
	for (int height = 360; height <= 2160; height += 120) {
		for (int width = 640; width <= 3840; width += 320) {
			const int fitted = Fit_Sidebar_Scale(200, width, height);
			Set_Sidebar_Scale_Percent(fitted);
			const int virtualHeight = Sidebar_Virtual_Height(height);
			const int rows = (virtualHeight - SidebarCameoBase - SidebarAlliedReserve) / SidebarRowHeight;
			Require(rows >= SidebarMinRows, "fitted size keeps the cameo rows");
			Require(width - Sidebar_Screen_Width() >= SidebarMinFieldWidth, "fitted size keeps the field");
		}
	}

	std::printf("sidebar scale checks passed\n");
}
