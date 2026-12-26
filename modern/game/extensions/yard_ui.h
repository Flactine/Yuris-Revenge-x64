// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yard_skin.h"
#include "_rect.h"
#include "game/sidebar_effects.h"
class BuildingClass;
class BuildingTypeClass;
class CCINIClass;
class Surface;
class ShapeSet;
class ConvertClass;

namespace GameExtensions::Yard {
bool Available();
bool FactoryTabsAvailable();
bool BeginFactoryTabs(CCINIClass* map);
void ConfigureFactoryTab(CCINIClass* map, const BuildingTypeClass& type);
int FactoryPage(const BuildingTypeClass& type, int active, bool six);
void Configure(const YR_SidebarConfigV2* config);
const YR::Display::ModularSidebar& Layout();
const YR::Display::SidebarFlash* Effects();
uint64_t SettingsRevision();
bool ExternalPlatformMenu();
void Brighten(Surface& dst, const Rect& region, double factor);
void Building(const BuildingClass& yard, bool primary);
void Lost(const BuildingClass& yard) noexcept;
void MapAction(int side);
void BeginFrame(unsigned now, int height);
// Resolve the actual panel once before any of its consumers draw this frame.
bool PreparePanel(int height);
int Effective(int requested);
const ShapeSet* PanelShape(const ShapeSet* original);
ConvertClass* PanelPalette();
void PaintPanel(const ShapeSet* original, int y);
enum class Part { Addon, Top, Credits, Radar, Sell, Repair, Down, Up, Tab0, Tab1, Tab2, Tab3,
    Diplomacy, Options, Spacer, LeftCap, Tile, RightCap, Command0 };
bool CustomPanel();
bool PaintPart(Part part, Surface& dst, ConvertClass& palette, const ShapeSet* original, int index,
    int x, int y, const Rect& clip, bool faded = false);
bool PaintButton(int id, Surface& dst, const ShapeSet* original, int index, int x, int y, bool faded);
int Source(int target);
int Boundary(int previous, int target);
// PCX pieces must agree on geometry. Mismatches use the target immediately.
void Blit(Surface& dst, Surface& next, Surface* previous, int boundary,
    int x, int y, int width, int height, int sourceX = 0, int sourceY = 0, int sourceWidth = 0);
void Decorate(Surface& dst, int x, int y, int width, int height, int origin = 0);
}
