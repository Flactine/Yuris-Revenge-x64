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

	// Build-grid columns keep the same two-column span and shrink the rows.
	Set_Sidebar_Columns(2);
	Require(Sidebar_Columns_Configured() == 2 && Sidebar_Columns_Native(), "columns default");
	Set_Sidebar_Columns(3);
	Require(!Sidebar_Columns_Native() && Sidebar_Columns_Configured() == 3, "three columns");
	Set_Sidebar_Columns(SidebarColumnsMax);
	Require(Sidebar_Columns_Configured() == SidebarColumnsMax, "five columns");
	Set_Sidebar_Columns(6);
	Require(Sidebar_Columns_Configured() == 2, "unknown columns read as original");
	Set_Sidebar_Columns(1);
	Require(Sidebar_Columns_Configured() == 2, "too few columns read as original");
	Set_Sidebar_Cameo_Hud_Fits(false);
	Require(!Sidebar_Cameo_Hud_Fits(), "hud scope limit");
	Set_Sidebar_Cameo_Hud_Fits(true);

	Require(Sidebar_Grid_Row_Height(2) == 50, "two-column row height");
	Require(Sidebar_Grid_Row_Height(3) == 33, "three-column row height");
	Require(Sidebar_Grid_Row_Height(4) == 25, "four-column row height");
	Require(Sidebar_Grid_Row_Height(5) == 20, "five-column row height");

	for (int base = 63; base <= 64; ++base) {
		for (int columns = SidebarColumnsMin; columns <= SidebarColumnsMax; ++columns) {
			int previous = 0;
			for (int column = 0; column <= columns; ++column) {
				const int position = Sidebar_Column_Position(base, columns, column);
				if (column) Require(position > previous, "column positions must grow");
				previous = position;
				if (column < columns) {
					const int span = Sidebar_Cell_Span(base, columns, column);
					Require(span >= 1, "every column has a cell");
					Require(Sidebar_Cameo_Width(base, columns, column) >= 1, "every cameo has a pixel");
				}
			}
			Require(previous == base * 2, "columns keep the original grid span");
			const int rowHeight = Sidebar_Grid_Row_Height(columns);
			Require(Sidebar_Cameo_Height(rowHeight) >= 1, "every row has a cameo");
		}
	}
	Require(Sidebar_Column_Position(63, 2, 1) == 63, "two columns keep the original step");
	Require(Sidebar_Column_Position(64, 2, 1) == 64, "Soviet two columns keep the original step");
	Require(Sidebar_Cell_Span(63, 3, 0) == 42, "three columns share the allied span");
	Require(Sidebar_Column_Position(63, 3, 3) == 126, "three columns end at the allied span");
	Require(Sidebar_Cameo_Width(63, 3, 0) == 40, "three-column cameo width");
	Require(Sidebar_Cameo_Width(63, 2, 0) == 60, "original cameo width");
	Require(Sidebar_Cameo_Width(0, 2, 0) == 60, "missing layout step keeps the cameo width");
	Require(Sidebar_Cameo_Width_In_Cell(63, 63) == 60, "native cell cameo width");
	Require(Sidebar_Cameo_Width_In_Cell(48, 63) == 46, "scaled cell cameo width");
	Require(Sidebar_Cameo_Height(50) == 48, "original cameo height");
	Require(Sidebar_Cameo_Height(33) == 32, "three-column cameo height");

	// 150% scales the three-column cells back to their native screen size, so
	// the hires grid keeps the cameo at its original 60x48 pixels.
	Set_Sidebar_Scale_Percent(150);
	{
		const int origin = Sidebar_To_Screen(22);
		const int cell = Sidebar_To_Screen(22 + Sidebar_Cell_Span(63, 3, 0)) - origin;
		Require(cell == 63, "three-column cell is native width at 150%");
		Require(Sidebar_Cameo_Width_In_Cell(cell, 63) == 60, "three-column cameo is native width at 150%");
		const int rowOrigin = Sidebar_To_Screen(227);
		const int row = Sidebar_To_Screen(227 + Sidebar_Grid_Row_Height(3)) - rowOrigin;
		Require(row == 49, "three-column row is native height at 150%");
		Require(Sidebar_Cameo_Height(row) == 48, "three-column cameo is native height at 150%");
	}
	Set_Sidebar_Scale_Percent(SidebarScaleNormal);

	Set_Sidebar_Tooltip_Bounds(3, 4, 5, 6);
	Require(sidebarTooltipBox.Valid && sidebarTooltipBox.X == 3 && sidebarTooltipBox.Width == 5,
		"tooltip bounds are recorded");
	Clear_Sidebar_Tooltip_Bounds();
	Require(!sidebarTooltipBox.Valid, "tooltip bounds are cleared");

	std::printf("sidebar scale checks passed\n");
}
