// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
#include "sidebar_scale.h"
#include "sidebar_modules.h"

#include <cstdio>
#include <cstdlib>
#include <initializer_list>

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
	Require(Grid_Columns(8, 3, 3, 16) == 3, "collapse unused extensions");
	Require(Grid_Columns(8, 4, 3, 10) == 4, "expand one cell");
	Require(Grid_Columns(8, 8, 2, 10) == 8 && Grid_Columns(8, 2, 8, 10) == 8, "share slots");
	Require(Grid_Columns(8, 8, 8, 10) == 5 && Grid_Columns(8, 8, 8, 16) == 8, "two full rows");
	Require(Grid_Columns(2, 8, 0, 16) == 2 && Grid_Columns(8, 1, 0, 10) == 3, "retain fixed base");
	Set_Sidebar_Scale_Percent(150);
	for (int pitch : {63, 64}) {
		for (int cols = 3; cols <= 8; ++cols) {
			BuildGrid g;
			g.pitch = pitch;
			g.columns = cols;
			g.width = BuildGrid::Width(pitch, cols);
			g.rowHeight = g.RowHeight();
			for (int col = 0; col < cols; ++col)
				Require(g.IconWidth(col) == 60 && g.IconHeight() == 48, "native icon at 150 percent");
		}
	}
	unsigned char sample[36]{};
	sample[2] = 60; sample[4] = 50; sample[6] = 1;
	sample[12] = 2; sample[14] = 1; sample[28] = 32;
	Require(ValidSidebarPiece(sample, GridPieces[1]), "valid raw grid piece");
	Require(!ValidSidebarPiece(sample, GridPieces[0]), "reject wrong module size");
	sample[16] = 3; sample[32] = 4; sample[35] = 2;
	Require(ValidSidebarPiece(sample, GridPieces[2]), "valid compressed last cell");
	sample[35] = 3;
	Require(!ValidSidebarPiece(sample, GridPieces[2]), "reject run beyond frame");
	sample[32] = 5;
	Require(!ValidSidebarPiece(sample, GridPieces[2]), "reject truncated row");
	const auto both = Grid_Tabs(3, 0, 4, 0);
	Require(quickBar.Add({0, 2}) && quickBar.Add({2, 3}) && !quickBar.Add({0, 2}), "mixed shortcuts and duplicate");
	quickBar.Shift(0, 1, 1);
	Require(quickBar.items[0] == GridEntry{0, 3}, "sorted insertion");
	quickBar.drag = 0;
	quickBar.Drop(1);
	Require(quickBar.items[0] == GridEntry{2, 3}, "swap shortcuts");
	quickBar.Shift(0, 3, -1);
	Require(quickBar.count == 1 && quickBar.tabs == 4, "lost prerequisite removes only affected entry");
	quickBar.Remove(0);
	Require(!quickBar.count && !quickBar.tabs, "right click removes membership");
	for (int i = 0; i < 8; ++i) Require(quickBar.Add({i % 4, i}), "fill quick row");
	Require(!quickBar.Add({1, 10}), "bounded quick row");
	QuickBar four;
	for (int i = 0; i < 4; ++i) four.Add({i, 0});
	four.Page(3, 1);
	Require(four.offset == 3 && four.items[four.offset].tab == 3, "fourth item starts page two");
	four.Page(3, 1);
	Require(four.offset == 3, "stop at last page");
	four.Page(3, -1);
	Require(four.offset == 0, "return to first page");
	four.Page(3, 1);
	four.Remove(3);
	four.Page(3, 0);
	Require(four.offset == 0, "removing last item closes empty page");
	Require(Next_Grid_Tab(Grid_Tabs(0, 0, 4, 0), -1) == 2, "lost construction yard");
	Require(Next_Grid_Tab(Grid_Tabs(0, 0, 0, 0), -1) == -1, "all categories gone");
	Require(quickBar.count == QuickBar::Capacity, "keep all eight shortcuts");
	Require(Next_Grid_Tab(both, 2) == 0, "wrap to first available category");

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
		const auto r = Floating_Radar_Layout(1920, 197);
		floatingRadar = r;
		for (int cols = 2; cols <= 8; ++cols) {
			BuildGrid g;
			g.columns = cols;
			g.pitch = 63;
			g.sourceY = 227;
			g.header = Sidebar_To_Screen(30);
			g.width = BuildGrid::Width(g.pitch, cols);
			g.rowHeight = g.RowHeight();
			if (cols > 3) Require(g.rowHeight == Sidebar_To_Screen(33), "retain three-column height");
			Require(g.X(0) == Sidebar_To_Screen(22) && g.width - g.X(cols) == r.width - Sidebar_To_Screen(148),
				"all column counts must preserve both faction rails");
			Require(cols > 3 ? g.width > r.width : g.width == r.width, "extend only beyond three columns");
			Require(g.CellWidth(0) >= (Sidebar_To_Screen(148) - Sidebar_To_Screen(22)) / 3,
				"wide grids must keep the three column minimum size");
			g.left = 1920 - g.width;
			g.top = r.height;
			Require(g.TabLeft() == r.left, "tabs aligned to radar");
			if (cols > 3) {
				BuildGrid three = g;
				three.columns = 3;
				three.width = r.width;
				for (int i = 0; i <= 3; ++i)
					Require(g.left + g.X(cols - 3 + i) == r.left + three.X(i), "grow only towards the left");
				Require(!g.Contains(g.left, g.top + 1), "map above additional cells");
			}
			g.upper = {-1, 0, 1, 1, cols - 1, 0};
			g.revision = quickBar.revision;
			g.footer = Sidebar_To_Screen(27);
			g.lower = {2, g.upper.count, 2, cols, cols + 1, g.rowHeight + g.footer};
			g.height = g.lower.y + g.header + 2 * g.rowHeight + g.footer;
			const int pageY = g.top + g.rowHeight;
			Require(g.FooterAt(pageY) == g.rowHeight && g.FooterAt(pageY + g.footer - 1) == g.rowHeight &&
				g.At(pageY).tab < 0 && g.SlotAt(g.left + g.X(0), pageY) < 0, "quick footer only pages shortcuts");
			Require(g.FooterAt(pageY - 1) < 0 && g.FooterAt(pageY + g.footer) < 0 &&
				g.FooterAt(g.top + g.height - 1) == g.height - g.footer &&
				g.At(g.top + g.height - 1).tab == 2, "independent original footer");
			int x, y;
			for (int tab = 0; tab < 4; ++tab) {
				const int center = 26 + tab * 29 + 14;
				Require(g.ToDesign(g.TabLeft() + Sidebar_To_Screen(center), g.top + g.lower.y + 5, 800, x, y)
					&& x == 800 + center, "lower category buttons");
			}
			for (int slot = 0; slot < g.upper.count + g.lower.count; ++slot) {
				const auto& pane = g.Pane(slot);
				const int n = slot - pane.first;
				const int px = g.left + g.X(n % cols);
				const int py = g.top + pane.y + (pane.tab < 0 ? 0 : g.header) + (n / cols) * g.rowHeight;
				Require(g.Entry(slot) == (pane.tab < 0 ? quickBar.items[1 + n] : GridEntry{2, cols + n}),
					"single source for action, art and tooltip");
				Require(g.ToDesign(px, py, 800, x, y) && x == 822 + slot % 2 * 63 &&
					unsigned(y - 228 - slot / 2 * 50) < 48, "grid must dispatch the matching original button");
				Require(g.ToDesign(px + g.CellWidth(n % cols) - 1, py + g.rowHeight - 1, 800, x, y) &&
					unsigned(x - 822 - slot % 2 * 63) < 60 &&
					unsigned(y - 228 - slot / 2 * 50) < 48, "last icon pixel");
				for (int buttons = 3; buttons <= SidebarColumnsMax; ++buttons) {
					g.buttonColumns = buttons;
					const int c = slot % buttons, step = Sidebar_Grid_Row_Height(buttons);
					Require(g.ToDesign(px + g.CellWidth(n % cols) - 1, py + g.rowHeight - 1, 800, x, y) &&
						unsigned(x - 822 - Sidebar_Column_Position(g.pitch, buttons, c)) <
							unsigned(Sidebar_Cameo_Width(g.pitch, buttons, c)) &&
						unsigned(y - 228 - slot / buttons * step) < unsigned(Sidebar_Cameo_Height(step)),
						"floating slot maps to configured docked button");
				}
				g.buttonColumns = 2;
			}
			Require(!g.ToDesign(g.left + g.X(cols - 1), g.top + 2,
				800, x, y), "unused upper slot must not activate lower queue");
			Require(!g.Contains(g.left, g.top + g.height), "map below grid");
			g.slide = g.width / 2;
			Require(!g.Contains(g.left, g.top) && !g.ToDesign(1919, g.top, 800, x, y), "sliding grid");
		}
		Require(r.left + r.width == 1920 && r.Contains(1919, 0), "radar flush right");
		Require(!r.Contains(r.left - 1, 0) && !r.Contains(1920, 0) &&
			!r.Contains(1919, r.height), "battlefield below radar");
		int dx, dy;
		Require(!r.ToDesign(1919, r.gauge - 1, 800, dx, dy) && dx == -1 && dy == -1,
			"power strip consumes no sidebar buttons");
		Require(r.ToDesign(r.left, r.gauge, 800, dx, dy) && dx == 800 && dy == 0,
			"credits origin");
		Require(r.ToDesign(1919, r.height - r.bevel - 1, 800, dx, dy) && dx == 967 && dy == 196,
			"last pixel before build tabs");
		Require(!r.ToDesign(1919, r.height - r.bevel, 800, dx, dy), "bottom bevel blocks build tabs");
		for (int x : {48, 116}) {
			Require(r.ToDesign(r.left + Sidebar_To_Screen(x), r.gauge + Sidebar_To_Screen(180),
				800, dx, dy) && dx >= 800 + x - 1 && dx <= 800 + x + 1 && dy >= 179 && dy <= 181,
				"repair and sell centers");
		}
		Require(!r.ToDesign(1919, r.height, 800, dx, dy) && dx == -1 && dy == -1,
			"hidden build buttons cannot intercept clicks");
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
