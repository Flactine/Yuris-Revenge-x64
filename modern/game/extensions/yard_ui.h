// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yard_skin.h"
class BuildingClass;
class Surface;

namespace GameExtensions::Yard {
bool Available();
void Configure(const YR_SidebarConfigV2* config);
void Building(const BuildingClass& yard, bool primary);
void MapAction(int side);
void BeginFrame(unsigned now, int height);
int Source(int target);
int Boundary(int previous, int target);
// PCX pieces must agree on geometry. Mismatches use the target immediately.
void Blit(Surface& dst, Surface& next, Surface* previous, int boundary,
    int x, int y, int width, int height, int sourceX = 0, int sourceY = 0, int sourceWidth = 0);
void Decorate(Surface& dst, int x, int y, int width, int height);
}
