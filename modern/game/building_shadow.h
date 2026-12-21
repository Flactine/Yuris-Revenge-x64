// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

class AnimClass;
class BuildingClass;
class Surface;
class Point2D;
template<class T> class TRect;
typedef TRect<int> Rect;
class SHPStruct;
class ShapeSet;
namespace YR::Display {
struct FactoryArt {
    const ShapeSet* body{};
    const ShapeSet* under{};
    bool roof{};
};
FactoryArt Factory_Art(const BuildingClass&);
struct FacadeLight;
struct FacadeView {
    const FacadeLight* map{};
    int left{}, top{};
};
inline thread_local FacadeView facade;
struct FacadeScope {
    FacadeView saved=facade;
    explicit FacadeScope(FacadeView next) { facade=next; }
    FacadeScope(const FacadeScope&) = delete;
    FacadeScope& operator=(const FacadeScope&) = delete;
    ~FacadeScope() { facade=saved; }
};
FacadeView Animation_Facade(const AnimClass*);
FacadeView Building_Facade(const BuildingClass&, const void* image, int x, int y);
struct BuildingSilhouette;
bool Read_Building_Silhouette(BuildingSilhouette&, SHPStruct*, int frame, int width, int height);
bool Replaces_Building_Shadow(const BuildingClass&, const void* image, int frame);
void Draw_Building_Shadow(const BuildingClass&, Surface&);
// A null target probes the pose while painting retained terrain.
bool Terrain_Shadow(Surface* target, const Rect& clip, const Point2D& point, int adjust,
    const void* image, int frame);
bool Draw_Mobile_Shadow(Surface& surface, const Rect& clip, const Point2D& point, int adjust,
    const void* image, int frame, bool infantry, int turret = -1);
void Begin_Building_Shadows();
bool Animated_Shadow_Caster(const AnimClass&);
bool Replaces_Animation_Shadow(const AnimClass*);
void Forget_Animation_Shadow(const AnimClass*);
void Clear_Building_Shadows();
}
