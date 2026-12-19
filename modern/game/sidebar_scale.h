// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <bit>
#include <vector>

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
// The video option retains its original 2..5 contract. A companion HUD can
// request a different number of columns for just the active scenario.
constexpr int ModularColumnsMax = 7;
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
	bool hidden{};
	int bandY{}, bandHeight{}, bandSource{};
	bool shell{};
	bool customGrip{};
	constexpr int ContentHeight() const noexcept { return height - gauge - bevel; }
	bool InBand(int y) const noexcept {
		return bandHeight && y >= gauge + bandY && y < gauge + bandY + bandHeight;
	}
	int GripWidth() const noexcept { return Sidebar_To_Screen(customGrip ? 48 : 24); }
	int GripHeight() const noexcept { return Sidebar_To_Screen(customGrip ? 20 : 24); }
	bool Grip(int x, int y) const noexcept {
		return hidden && x >= left + width - GripWidth() && x < left + width && y >= 0 && y < GripHeight();
	}
	bool Contains(int x, int y) const noexcept
	{
		if (hidden || x < left || x >= left + width || y < 0 || y >= height) return false;
		return shell || !bandHeight || InBand(y) || y < gauge || y >= height - bevel ||
			x >= left + width - Sidebar_Screen_Width();
	}
	bool ToDesign(int x, int y, int anchor, int& dx, int& dy) const noexcept
	{
		if (!Contains(x, y) || y < gauge || y >= height - bevel) {
			dx = dy = -1;
			return false;
		}
		const bool inside = InBand(y);
		const int w = bandHeight && !inside ? Sidebar_Screen_Width() : width;
		dx = anchor + (x - left - width + w) * SidebarDesignWidth / w;
		if (!bandHeight) dy = (y - gauge) * sourceHeight / ContentHeight();
		else if (inside) dy = 38 + (y - gauge - bandY) * bandSource / bandHeight;
		else if (y < gauge + bandY) dy = (y - gauge) * 38 / bandY;
		else dy = 38 + bandSource + (y - gauge - bandY - bandHeight) * (sourceHeight - 38 - bandSource)
			/ (ContentHeight() - bandY - bandHeight);
		return true;
	}
};

inline RadarPanelLayout Floating_Radar_Layout(int screenWidth, int firstTabY) noexcept
{
	const int width = Sidebar_Screen_Width(), gauge = Sidebar_To_Screen(6), bevel = Sidebar_To_Screen(3);
	return {screenWidth - width, width, Sidebar_To_Screen(firstTabY) + gauge + bevel,
		gauge, bevel, firstTabY};
}

inline int Modular_Grid_Width(int pitch, int cols) noexcept
{
	return cols > 2 ? Sidebar_To_Screen(48 + cols*60) : Sidebar_Screen_Width();
}

// The credits occupy rows [0,38), the radar art [38,158). Preserve those
// exact cuts in both directions. Never sacrifice the last usable build row.
inline RadarPanelLayout Fit_Radar_Layout(RadarPanelLayout r, int screenHeight, int pitch,
	int columns, bool shell, bool radar) noexcept
{
	if ((!shell && !radar) || columns < 3 || columns > 4 || pitch < 1 || r.sourceHeight < 158) return r;
	const int width = Modular_Grid_Width(pitch,columns);
	if (width <= r.width || r.left + r.width - width < SidebarMinFieldWidth) return r;
	const int radarHeight = (120 * width + SidebarDesignWidth/2) / SidebarDesignWidth;
	const int content = shell ? (r.sourceHeight * width + SidebarDesignWidth/2) / SidebarDesignWidth :
		Sidebar_To_Screen(38) + radarHeight + Sidebar_To_Screen(r.sourceHeight-158);
	const int reserve = (shell ? (32*width + 167)/168 : Sidebar_To_Screen(32)) + Sidebar_To_Screen(50);
	if (content + r.gauge + r.bevel + reserve > screenHeight) return r;
	r.left += r.width-width;
	r.width = width;
	r.height = r.gauge+content+r.bevel;
	r.shell = shell;
	if (!shell) {
		r.bandY = Sidebar_To_Screen(38);
		r.bandHeight = radarHeight;
		r.bandSource = 120;
	}
	return r;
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

// The six-page HUD is a projection of the same four native strips. Store
// visible indices, never factory pointers. LineSidebar subsequently maps
// these through its selected-producer view exactly once.
struct VehiclePages {
	std::vector<int> positions[3];
	int page{3}, visible{};
	unsigned revision{};
	bool ready{};
	static constexpr int Classify(bool aircraft, bool consideredAircraft, bool naval) noexcept {
		return aircraft || consideredAircraft ? 5 : naval ? 4 : 3;
	}
	void Begin() noexcept {
		positions[0].clear(); positions[1].clear(); positions[2].clear();
		visible = 0;
		ready = false;
		++revision;
	}
	void Add(int category) {
		if (category >= 3 && category <= 5) positions[category-3].push_back(visible++);
	}
	int Count(int category) const noexcept {
		return category >= 3 && category <= 5 ? int(positions[category-3].size()) : 0;
	}
	int Source(int category, int index) const noexcept {
		return ready && unsigned(index) < unsigned(Count(category)) ? positions[category-3][index] : -1;
	}
	int Next(int current) const noexcept {
		const int first = current == 3 ? 4 : current == 4 ? 5 : 3;
		const int second = first == 5 ? 3 : first + 1;
		const int third = second == 5 ? 3 : second + 1;
		return Count(first) ? first : Count(second) ? second : Count(third) ? third : -1;
	}
	void Finish(int count) noexcept {
		ready = count == visible;
		if (!Count(page)) page = visible ? Next(-1) : 3;
	}
};
inline VehiclePages vehiclePages;

// Per-house aggregate for independent queues. Multiple orders may share
// the leading stage. A completion/cancellation removes just one of them.
struct CategoryProgress {
	struct Slot { int page{-1}, stage{-1}; };
	unsigned counts[6][55]{};
	unsigned long long mask[6]{};
	void Set(Slot& old, int page=-1, int stage=-1) noexcept {
		if (old.page==page && old.stage==stage) return;
		if (old.page>=0 && !--counts[old.page][old.stage])
			mask[old.page] &= ~(1ull<<old.stage);
		old={};
		if (unsigned(page)>=6 || unsigned(stage)>54) return;
		++counts[page][stage];
		mask[page] |= 1ull<<stage;
		old={page,stage};
	}
	int Highest(int page) const noexcept {
		return unsigned(page)<6 ? int(std::bit_width(mask[page]))-1 : -1;
	}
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
	bool support{true};
	bool nativeCells{};
	int shellWidth{};
	bool six{};
	int category{};
	unsigned available{}, categoryRevision{};
	int stages[6]{-1,-1,-1,-1,-1,-1};
	// Map action 114 must never gain new return values from a local HUD
	// setting in multiplayer, recordings or playback.
	bool HandlesTabAction(int page, bool offlineRules) const noexcept {
		return six && offlineRules && unsigned(page) < 6;
	}
	GridEntry Entry(int slot) const noexcept
	{
		if (slot < 0 || slot >= lower.first + lower.count) return {};
		if (six && lower.tab == 3) {
			if (categoryRevision != vehiclePages.revision || category != vehiclePages.page) return {};
			const int index = vehiclePages.Source(category,lower.offset + slot - lower.first);
			return index < 0 ? GridEntry{} : GridEntry{3,index};
		}
		if (slot >= lower.first) return {lower.tab, lower.offset + slot - lower.first};
		const int i = upper.offset + slot;
		return revision == quickBar.revision && i < quickBar.count ? quickBar.items[i] : GridEntry{};
	}
	bool operator==(const BuildGrid&) const = default;
	bool Contains(int x, int y) const noexcept
	{
		if (!columns || x < left + slide || x >= left + width || y < top || y >= top + height) return false;
		if (x >= TabLeft() + slide) return true;
		const int local = y - top;
		if (upper.rows && local < lower.y) return local < rowHeight || support;
		const int band = support ? Sidebar_To_Screen(24) : 0;
		return local >= lower.y + (six ? 0 : header - band) && local < height - footer + band;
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
	int Span() const noexcept {
		if (nativeCells) return Sidebar_To_Screen(60*columns);
		return width - Sidebar_Screen_Width() + Sidebar_To_Screen(22 + 2 * pitch) - Sidebar_To_Screen(22);
	}
	int X(int col) const noexcept
	{
		if (nativeCells) return (columns == 1 ? (width-Span())/2 : Sidebar_To_Screen(22)) + Span()*col/columns;
		const int base = Sidebar_To_Screen(22 + 2 * pitch) - Sidebar_To_Screen(22);
		if (columns == 2) return Sidebar_To_Screen(22) + base * col / 2;
		return width - Sidebar_Screen_Width() + Sidebar_To_Screen(22 + 2 * pitch)
			- ((columns - col) * base + 2) / 3;
	}
	int CellWidth(int col) const noexcept { return X(col + 1) - X(col); }
	int IconWidth(int col) const noexcept { return nativeCells ? CellWidth(col) : (60 * CellWidth(col) + pitch - 1) / pitch; }
	int IconInset() const noexcept { return (rowHeight + 49) / 50; }
	int IconHeight() const noexcept { return (49 * rowHeight + 49) / 50 - IconInset(); }
	int RowHeight() const noexcept
	{
		return Sidebar_To_Screen(nativeCells || columns == 2 ? 50 : 33);
	}
	int TabWidth() const noexcept { return shellWidth ? shellWidth : Sidebar_Screen_Width(); }
	int CategoryAt(int x,int y) const noexcept {
		if (!six || slide || width <= 0 || unsigned(x-left) >= unsigned(width) ||
			unsigned(y-top-lower.y) >= unsigned(header)) return -1;
		return (x-left)*6/width;
	}
	int TabLeft() const noexcept { return left + width - TabWidth(); }
	int ControlX(int x) const noexcept {
		return shellWidth ? x * SidebarDesignWidth / shellWidth : Sidebar_To_Design(x);
	}
	int ControlHeight(int h) const noexcept {
		return shellWidth ? (h * shellWidth + SidebarDesignWidth/2) / SidebarDesignWidth : Sidebar_To_Screen(h);
	}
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
		const int col = nativeCells ? ((inside + 1) * columns - 1) / Span() :
			columns - 1 - (Span() - inside - 1) * (columns == 2 ? 2 : 3) / base;
		const int n = local / rowHeight * columns + col;
		return n < pane.count ? pane.first + n : -1;
	}
	bool ToDesign(int x, int y, int anchor, int& dx, int& dy) const noexcept
	{
		dx = dy = -1;
		if (slide || !Contains(x, y)) return false;
		const int local = y - top - lower.y;
		if (local >= 0 && local < header) {
			if (six) return false;
			if (unsigned(x - TabLeft()) >= unsigned(TabWidth())) return false;
			dx = anchor + ControlX(x - TabLeft());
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
	if (columns < 1 || columns > ModularColumnsMax) columns = SidebarColumnsMin;
	return SidebarRowHeight * SidebarColumnsMin / columns;
}

// Left edge of a column inside the original two-column span. The caller adds
// the grid's own origin; the final column ends at baseStep * SidebarColumnsMin.
inline int Sidebar_Column_Position(int baseStep, int columns, int column) noexcept
{
	if (columns < 1 || columns > ModularColumnsMax) columns = SidebarColumnsMin;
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
