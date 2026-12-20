// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

class AnimClass;
class BuildingClass;
class Surface;
class Point2D;
template<class T> class TRect;
typedef TRect<int> Rect;
class SHPStruct;
namespace YR::Display {
struct BuildingSilhouette;
bool Read_Building_Silhouette(BuildingSilhouette&, SHPStruct*, int frame, int width, int height);
bool Replaces_Building_Shadow(const BuildingClass&, const void* image, int frame);
void Draw_Building_Shadow(const BuildingClass&, Surface&);
bool Draw_Mobile_Shadow(Surface& surface, const Rect& clip, const Point2D& point, int adjust,
    const void* image, int frame, bool infantry, int turret = -1);
void Begin_Building_Shadows();
bool Animated_Shadow_Caster(const AnimClass&);
bool Replaces_Animation_Shadow(const AnimClass*);
void Forget_Animation_Shadow(const AnimClass*);
void Clear_Building_Shadows();
}
