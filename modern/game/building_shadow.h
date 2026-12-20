// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

class BuildingClass;
class Surface;
class SHPStruct;
namespace YR::Display {
struct BuildingSilhouette;
bool Read_Building_Silhouette(BuildingSilhouette&, SHPStruct*, int frame, int width, int height);
bool Replaces_Building_Shadow(const BuildingClass&, const void* image, int frame);
void Draw_Building_Shadow(const BuildingClass&, Surface&);
void Clear_Building_Shadows();
}
