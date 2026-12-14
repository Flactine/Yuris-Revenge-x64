// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

namespace YR::Display {

// The sidebar keeps its 168-pixel layout; the finished surface is composited
// at an integer percentage, and only screen-space boundaries convert.
constexpr int SidebarDesignWidth = 168;
constexpr int SidebarScaleMin = 100;
constexpr int SidebarScaleMax = 200;
constexpr int SidebarScaleNormal = 100;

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

inline int Sidebar_Virtual_Height(int screenHeight) noexcept
{
	return Sidebar_To_Design(screenHeight);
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
