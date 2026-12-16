// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <bit>

namespace YR::Display {

// The sidebar keeps its 168-pixel layout; the finished surface is composited
// at an integer percentage, and only screen-space boundaries convert.
constexpr int SidebarDesignWidth = 168;
constexpr int SidebarScaleMin = 100;
constexpr int SidebarScaleMax = 200;
constexpr int SidebarScaleNormal = 100;

// Build pictures per row. The original two columns keep their span; a larger
// count shrinks each cell so the grid stays inside the same sidebar width.
constexpr int SidebarColumnsMin = 2;
constexpr int SidebarColumnsMax = 5;
// Cameo panel parts the deferred sidebar HUD resolves against each other.
constexpr int SidebarCameoHudSlots = 60;

// SidebarClass::Max_Visible derives the cameo rows from the sidebar height as
// (height - 252) / 50, and the Allied tabs leave eight pixels less.
constexpr int SidebarCameoBase = 252;
constexpr int SidebarAlliedReserve = 8;
constexpr int SidebarRowHeight = 50;
constexpr int SidebarMinRows = 2;
constexpr int SidebarMinFieldWidth = 200;
constexpr int SidebarMinVirtualHeight =
	SidebarCameoBase + SidebarAlliedReserve + SidebarMinRows * SidebarRowHeight;

inline int sidebarScalePercent = SidebarScaleNormal;
inline int sidebarConfiguredColumns = SidebarColumnsMin;
// The deferred sidebar HUD identifies cameos by a 60-slot panel part.
inline bool sidebarCameoHudFits = true;

inline bool Sidebar_Scale_Native() noexcept
{
	return sidebarScalePercent == SidebarScaleNormal;
}

inline int Sidebar_Scale_Percent() noexcept
{
	return sidebarScalePercent;
}

inline void Set_Sidebar_Scale_Percent(int percent) noexcept
{
	sidebarScalePercent = percent < SidebarScaleMin ? SidebarScaleMin
		: percent > SidebarScaleMax ? SidebarScaleMax : percent;
}

// Round a design coordinate to the screen pixel it starts at. At or above the
// original size this is a one-to-one partition, so the inverse is exact.
inline int Sidebar_To_Screen(int design) noexcept
{
	return (design * sidebarScalePercent + SidebarScaleNormal / 2) / SidebarScaleNormal;
}

// The screen pixel this design coordinate starts at maps back to the same
// design pixel, so the mouse hits the part the player sees.
inline int Sidebar_To_Design(int screen) noexcept
{
	return (screen * SidebarScaleNormal + sidebarScalePercent / 2) / sidebarScalePercent;
}

inline int Sidebar_Screen_Width() noexcept
{
	return Sidebar_To_Screen(SidebarDesignWidth);
}

// Keep the original art through Repair and Sell. The first build tab is
// excluded. Neither the power gauge nor the lower bevel is interactive.
struct RadarPanelLayout {
	int left{}, width{}, height{}, gauge{}, bevel{}, sourceHeight{};
	constexpr int ContentHeight() const noexcept { return height - gauge - bevel; }
	constexpr bool Contains(int x, int y) const noexcept
	{
		return x >= left && x < left + width && y >= 0 && y < height;
	}
	bool ToDesign(int x, int y, int anchor, int& dx, int& dy) const noexcept
	{
		if (!Contains(x, y) || y < gauge || y >= height - bevel) {
			dx = dy = -1;
			return false;
		}
		dx = anchor + (x - left) * SidebarDesignWidth / width;
		dy = (y - gauge) * sourceHeight / ContentHeight();
		return true;
	}
};

inline RadarPanelLayout Floating_Radar_Layout(int screenWidth, int firstTabY) noexcept
{
	const int width = Sidebar_Screen_Width(), gauge = Sidebar_To_Screen(6), bevel = Sidebar_To_Screen(3);
	return {screenWidth - width, width, Sidebar_To_Screen(firstTabY) + gauge + bevel,
		gauge, bevel, firstTabY};
}

inline RadarPanelLayout floatingRadar{};
inline bool Floating_Radar() noexcept { return floatingRadar.width != 0; }

// Both sections share the original strip's registered gadget slots. Each
// visible icon maps to exactly one slot, regardless of the displayed stride.
struct GridPane {
	int tab{-1}, first{}, rows{}, offset{}, count{}, y{};
	bool operator==(const GridPane&) const = default;
};
// The four category counts already include prerequisites and special powers.
// Never infer tab availability from a particular factory or from old artwork.
constexpr unsigned Grid_Tabs(int buildings, int defenses, int infantry, int vehicles) noexcept
{
	return (buildings > 0 ? 1u : 0u) | (defenses > 0 ? 2u : 0u) |
		(infantry > 0 ? 4u : 0u) | (vehicles > 0 ? 8u : 0u);
}
constexpr int Next_Grid_Tab(unsigned available, int after) noexcept
{
	if (!available) return -1;
	const unsigned rest = available & (0xfu << (after + 1));
	return std::countr_zero(rest ? rest : available);
}
struct GridEntry {
	int tab{-1}, index{-1};
	bool operator==(const GridEntry&) const = default;
};

// Match-local references into sorted strips, never pointers into their vectors.
// Only edits and strip mutations touch the list (at most eight entries).
// Maintaining a reverse map for every mod item would cost more storage.
struct QuickBar {
	static constexpr int Capacity = 8;
	GridEntry items[Capacity]{};
	int count{}, offset{}, drag{-1};
	unsigned revision{}, tabs{};
	bool enabled{};

	int LastPage(int columns) const noexcept
	{
		return count ? (count - 1) / columns * columns : 0;
	}
	void Page(int columns, int direction) noexcept
	{
		const int target = offset / columns * columns + direction * columns;
		const int last = LastPage(columns);
		offset = target < 0 ? 0 : target > last ? last : target;
	}
	bool Add(GridEntry item) noexcept
	{
		if (count == Capacity || unsigned(item.tab) >= 4 || item.index < 0) return false;
		for (int i = 0; i < count; ++i) if (items[i] == item) return false;
		items[count++] = item;
		tabs |= 1u << item.tab;
		++revision;
		return true;
	}
	void Remove(int at) noexcept
	{
		if (unsigned(at) >= unsigned(count)) return;
		--count;
		tabs = 0;
		for (int i = 0; i < count; ++i) {
			if (i >= at) items[i] = items[i + 1];
			tabs |= 1u << items[i].tab;
		}
		items[count] = {};
		drag = -1;
		++revision;
	}
	void Shift(int tab, int index, int delta) noexcept
	{
		if (!count || unsigned(tab) >= 4 || !(tabs & (1u << tab))) return;
		for (int i = count - 1; i >= 0; --i) {
			auto& item = items[i];
			if (item.tab != tab || item.index < index) continue;
			if (delta < 0 && item.index == index) Remove(i);
			else item.index += delta;
		}
	}
	void Drop(int at) noexcept
	{
		if (unsigned(drag) < unsigned(count) && unsigned(at) < unsigned(count) && at != drag) {
			const auto old = items[drag];
			items[drag] = items[at];
			items[at] = old;
			++revision;
		}
		drag = -1;
	}
};
inline QuickBar quickBar{};

// Reserve only the slots actually needed by the shorter pane. If both
// overflow, each must still have room for one complete scrollable row.
constexpr int Grid_Columns(int requested, int upper, int lower, int slots) noexcept
{
	const int smaller = upper < lower ? upper : lower;
	const int larger = upper > lower ? upper : lower;
	const int capacity = slots - (smaller < slots / 2 ? smaller : slots / 2);
	const int useful = larger < 3 ? 3 : larger;
	const int wanted = requested < useful ? requested : useful;
	return wanted < capacity ? wanted : capacity;
}
inline int Sidebar_Grid_Row_Height(int columns) noexcept;
inline int Sidebar_Column_Position(int baseStep, int columns, int column) noexcept;
inline int Sidebar_Cameo_Width(int baseStep, int columns, int column) noexcept;
inline int Sidebar_Cameo_Height(int cellHeight) noexcept;
struct BuildGrid {
	int buttonColumns{2};
	int columns{}, left{}, top{}, width{}, height{}, pitch{}, sourceY{}, header{}, rowHeight{}, slide{}, footer{};
	GridPane upper{}, lower{};
	unsigned revision{};
	GridEntry Entry(int slot) const noexcept
	{
		if (slot < 0 || slot >= lower.first + lower.count) return {};
		if (slot >= lower.first) return {lower.tab, lower.offset + slot - lower.first};
		const int i = upper.offset + slot;
		return revision == quickBar.revision && i < quickBar.count ? quickBar.items[i] : GridEntry{};
	}
	bool operator==(const BuildGrid&) const = default;
	bool Contains(int x, int y) const noexcept
	{
		return columns && x >= left + slide && x < left + width && y >= top && y < top + height &&
			(x >= TabLeft() + slide || (y >= top + (upper.rows ? 0 : header - Sidebar_To_Screen(24)) &&
				y < top + height - footer + Sidebar_To_Screen(24)));
	}
	const GridPane& Pane(int slot) const noexcept
	{
		return slot >= lower.first ? lower : upper;
	}
	const GridPane& At(int y) const noexcept
	{
		return y >= top + lower.y ? lower : upper;
	}
	// Keep the three rightmost cells at exactly the same positions, including
	// the one-pixel remainder at non-integer UI scales.
	static int Width(int step, int cols) noexcept
	{
		const int base = Sidebar_To_Screen(22 + 2 * step) - Sidebar_To_Screen(22);
		if (cols <= 3) return Sidebar_Screen_Width();
		return Sidebar_Screen_Width() + (base * (cols - 3) + 2) / 3;
	}
	int Span() const noexcept { return width - Sidebar_Screen_Width() + Sidebar_To_Screen(22 + 2 * pitch) - Sidebar_To_Screen(22); }
	int X(int col) const noexcept
	{
		const int base = Sidebar_To_Screen(22 + 2 * pitch) - Sidebar_To_Screen(22);
		if (columns == 2) return Sidebar_To_Screen(22) + base * col / 2;
		return width - Sidebar_Screen_Width() + Sidebar_To_Screen(22 + 2 * pitch)
			- ((columns - col) * base + 2) / 3;
	}
	int CellWidth(int col) const noexcept { return X(col + 1) - X(col); }
	int IconWidth(int col) const noexcept { return (60 * CellWidth(col) + pitch - 1) / pitch; }
	int IconInset() const noexcept { return (rowHeight + 49) / 50; }
	int IconHeight() const noexcept { return (49 * rowHeight + 49) / 50 - IconInset(); }
	int RowHeight() const noexcept
	{
		return Sidebar_To_Screen(columns == 2 ? 50 : 33);
	}
	int TabLeft() const noexcept { return left + width - Sidebar_Screen_Width(); }
	int FooterAt(int y) const noexcept
	{
		const int local = y - top;
		if (upper.rows && local >= rowHeight && local < lower.y) return rowHeight;
		if (local >= height - footer && local < height) return height - footer;
		return -1;
	}
	int SlotAt(int x, int y) const noexcept
	{
		if (slide || !Contains(x, y)) return -1;
		const auto& pane = At(y);
		const int local = y - top - pane.y - (pane.tab < 0 ? 0 : header);
		const int inside = x - left - X(0);
		if (local < 0 || unsigned(inside) >= unsigned(Span())) return -1;
		const int base = Sidebar_To_Screen(22 + 2 * pitch) - Sidebar_To_Screen(22);
		const int col = columns - 1 - (Span() - inside - 1) * (columns == 2 ? 2 : 3) / base;
		const int n = local / rowHeight * columns + col;
		return n < pane.count ? pane.first + n : -1;
	}
	bool ToDesign(int x, int y, int anchor, int& dx, int& dy) const noexcept
	{
		dx = dy = -1;
		if (slide || !Contains(x, y)) return false;
		const int local = y - top - lower.y;
		if (local >= 0 && local < header) {
			if (unsigned(x - TabLeft()) >= unsigned(Sidebar_Screen_Width())) return false;
			dx = anchor + Sidebar_To_Design(x - TabLeft());
			dy = floatingRadar.sourceHeight + local * (sourceY - floatingRadar.sourceHeight) / header;
			return true;
		}
		const int slot = SlotAt(x, y);
		if (slot < 0) return false;
		const int col = (slot - Pane(slot).first) % columns;
		const int u = x - left - X(col), v = (local < 0 ? y - top : local - header) % rowHeight;
		// The floating atlas keeps native 60x48 art, while the registered
		// gadgets follow the docked SidebarColumns layout.
		const int button = slot % buttonColumns;
		const int step = Sidebar_Grid_Row_Height(buttonColumns);
		dx = anchor + 22 + Sidebar_Column_Position(pitch, buttonColumns, button)
			+ u * Sidebar_Cameo_Width(pitch, buttonColumns, button) / CellWidth(col);
		dy = sourceY + 1 + slot / buttonColumns * step + v * Sidebar_Cameo_Height(step) / rowHeight;
		return true;
	}
};
inline BuildGrid buildGrid{};

inline int Sidebar_Virtual_Height(int screenHeight) noexcept
{
	return Sidebar_To_Design(screenHeight);
}

inline int Sidebar_Columns_Configured() noexcept
{
	return sidebarConfiguredColumns;
}

inline void Set_Sidebar_Columns(int columns) noexcept
{
	sidebarConfiguredColumns = columns < SidebarColumnsMin || columns > SidebarColumnsMax
		? SidebarColumnsMin : columns;
}

inline bool Sidebar_Columns_Native() noexcept
{
	return sidebarConfiguredColumns == SidebarColumnsMin;
}

inline bool Sidebar_Cameo_Hud_Fits() noexcept
{
	return sidebarCameoHudFits;
}

inline void Set_Sidebar_Cameo_Hud_Fits(bool fits) noexcept
{
	sidebarCameoHudFits = fits;
}

// A shorter row holds fewer cameos vertically; the gap under each cameo stays.
inline int Sidebar_Grid_Row_Height(int columns) noexcept
{
	if (columns < SidebarColumnsMin) columns = SidebarColumnsMin;
	if (columns > SidebarColumnsMax) columns = SidebarColumnsMax;
	return SidebarRowHeight * SidebarColumnsMin / columns;
}

// Left edge of a column inside the original two-column span. The caller adds
// the grid's own origin; the final column ends at baseStep * SidebarColumnsMin.
inline int Sidebar_Column_Position(int baseStep, int columns, int column) noexcept
{
	if (columns < SidebarColumnsMin) columns = SidebarColumnsMin;
	if (columns > SidebarColumnsMax) columns = SidebarColumnsMax;
	return baseStep * SidebarColumnsMin * column / columns;
}

inline int Sidebar_Cell_Span(int baseStep, int columns, int column) noexcept
{
	return Sidebar_Column_Position(baseStep, columns, column + 1)
		- Sidebar_Column_Position(baseStep, columns, column);
}

// The cameo keeps its 60x48 artwork proportion inside any cell height and
// width; these match the pixels a scaled cell copy actually shows.
inline int Sidebar_Cameo_Width_In_Cell(int cellWidth, int sourceWidth) noexcept
{
	if (sourceWidth <= 0) return 60;
	return (60 * cellWidth + sourceWidth - 1) / sourceWidth;
}

inline int Sidebar_Cameo_Width(int baseStep, int columns, int column) noexcept
{
	if (baseStep <= 0) return 60;
	return Sidebar_Cameo_Width_In_Cell(Sidebar_Cell_Span(baseStep, columns, column), baseStep);
}

inline int Sidebar_Cameo_Height(int cellHeight) noexcept
{
	const int top = (cellHeight + 49) / 50;
	const int end = (49 * cellHeight + 49) / 50;
	return end - top;
}

// Design-space box of the latest sidebar tooltip drawn on the sidebar surface.
// The hires cameo grid leaves that box alone so the tooltip stays visible.
struct SidebarTooltipBox { int X, Y, Width, Height; bool Valid; };
inline SidebarTooltipBox sidebarTooltipBox{};

inline void Set_Sidebar_Tooltip_Bounds(int x, int y, int width, int height) noexcept
{
	sidebarTooltipBox = {x, y, width, height, true};
}

inline void Clear_Sidebar_Tooltip_Bounds() noexcept
{
	sidebarTooltipBox.Valid = false;
}

// Largest requested size that keeps two cameo rows and a usable battlefield;
// screens too small for that keep the original size.
inline int Fit_Sidebar_Scale(int requested, int screenWidth, int screenHeight) noexcept
{
	if (requested > SidebarScaleMax) requested = SidebarScaleMax;
	if (requested < SidebarScaleMin) requested = SidebarScaleMin;
	if (screenHeight <= 0 || screenWidth <= 0) return SidebarScaleNormal;
	const int rowLimit = screenHeight * SidebarScaleNormal / SidebarMinVirtualHeight;
	const int widthLimit = (screenWidth - SidebarMinFieldWidth - 1) * SidebarScaleNormal / SidebarDesignWidth;
	const int limit = rowLimit < widthLimit ? rowLimit : widthLimit;
	if (limit < SidebarScaleMin) return SidebarScaleNormal;
	return requested < limit ? requested : limit;
}

// Fit and store the scale for the current screen. Defined by the game port,
// which owns the visible screen and the sidebar anchor.
void Apply_Sidebar_Scale(int requested, int screenWidth, int screenHeight);
// Screen x where the sidebar begins and the origin its controls are laid out
// from. They differ only when the sidebar is on the left.
int Sidebar_Screen_Left();
int Sidebar_Screen_Anchor();
// Convert a screen point over or beside the sidebar into the design space its
// controls use. Points outside it stay outside.
void Sidebar_Screen_To_Design(int x, int y, int& designX, int& designY);

} // namespace YR::Display
