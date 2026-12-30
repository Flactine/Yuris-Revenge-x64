// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstddef>
#include <span>
#include "ecs/building_surface.h"

class AnimClass;
class Matrix3D;
class UnitClass;
class TechnoClass;
class TerrainClass;
struct VoxelDataStruct;
class BuildingClass;
class BuildingTypeClass;
class FoggedObjectClass;
class Surface;
class Point2D;
template<class T> class TRect;
typedef TRect<int> Rect;
class SHPStruct;
class ShapeSet;
namespace YR::ECS { struct BuildingRenderOrigin; }
namespace YR::Display {
// Keep locomotor heading/roll/pitch independent of the HVA clock. Preserve
// the five low frame bits for existing short clips, with room for long rotors.
constexpr int Animated_Voxel_Key(int pose,int frame)
{
    if (unsigned(pose)>0xffffu || unsigned(frame)>0x7fffu) return -1;
    return (pose<<5) | (frame&31) | ((frame>>5)<<21);
}
// Borrowed only for the immediate raw shadow blit. The queue snapshots the
// clipped depth rows together with the coverage mask before this scope ends.
struct ShadowReceiver {
    const unsigned char* coverage{};
    const unsigned char* lift{};
    std::size_t size{};
};
inline thread_local ShadowReceiver shadowReceiver{};
struct BuildingProjection;
// The next receiver query reuses the returned scratch storage.
ShadowReceiver Terrain_Receiver(const BuildingProjection& p,int left,int top,int ground,const TerrainClass* caster=nullptr);
// Clipped, tightly packed TMP lift only. Copy before the next receiver query.
std::span<const unsigned char> Ramp_Receiver(const Rect& area,int ground);
struct FactoryArt {
    const ShapeSet* body{};
    const ShapeSet* under{};
    bool roof{};
};
FactoryArt Factory_Art(const BuildingClass&);
ECS::BuildingSurface Building_Surface(const BuildingClass& site);
int Gate_Frame(const BuildingClass& site);
const void* Frozen_Base_Image(const BuildingTypeClass& type, ECS::BuildingSurface state);
struct FacadeLight;
struct FacadeSamples;
struct FacadeView {
    const FacadeLight* map{};
    int left{}, top{};
    const FacadeSamples* samples{};
    unsigned layer{}; // 0 body, 1 foundation, 2 aligned activity layer.
};
inline thread_local FacadeView facade;
struct FacadeScope {
    FacadeView saved=facade;
    explicit FacadeScope(FacadeView next) { facade=next; }
    FacadeScope(const FacadeScope&) = delete;
    FacadeScope& operator=(const FacadeScope&) = delete;
    ~FacadeScope() { facade=saved; }
};
FacadeView Animation_Facade(const AnimClass*, const BuildingClass* owner, int x, int y);
FacadeView Building_Facade(const BuildingClass&, const void* image, int x, int y,
    bool lighting = true, bool height = false);
struct BuildingSilhouette;
bool Read_Building_Silhouette(BuildingSilhouette&, SHPStruct*, int frame, int width, int height);
bool Replaces_Building_Shadow(const BuildingClass&, const void* image, int frame);
const ShapeSet* Building_Depth_Shape(const BuildingTypeClass&, Point2D& origin, bool shifted);
bool Hits_Garrison_Art(const BuildingClass&, const Point2D&);
void Draw_Building_Shadow(const BuildingClass&, Surface&, ECS::BuildingRenderOrigin*);
bool Replaces_Frozen_Shadow(const BuildingTypeClass&, const void* image, int frame, bool buildup = false);
void Draw_Frozen_Shadow(const FoggedObjectClass&, Surface&, Point2D point);
void Draw_Fogged_Shadows(Surface&);
// A null target probes the pose while painting retained terrain.
bool Terrain_Shadow(Surface* target, const Rect& clip, const Point2D& point, int adjust,
    const void* image, int frame,const TerrainClass* caster);
bool Draw_Mobile_Shadow(Surface& surface, const Rect& clip, const Point2D& point, int adjust,
    const void* image, int frame, bool infantry, int turret = -1, const UnitClass* airborne = nullptr);
bool Jumpjet_Caster(const UnitClass&);
int Jumpjet_Shadow_Point(const UnitClass&,Point2D& point,int& adjust);
bool Draw_Aircraft_Shadow(const VoxelDataStruct&,int frame,int key,const Matrix3D& pose,
    const Rect& clip,Point2D groundPoint,int groundZ,int altitude,
    const TechnoClass* actor=nullptr,int defaultLayer=0);
void Begin_Building_Shadows();
// Batches only the contiguous frozen/live shadow pass. Direct draws elsewhere
// (including previews) remain synchronous.
class BuildingShadowScope {
    Surface* previous;
public:
    explicit BuildingShadowScope(Surface&);
    ~BuildingShadowScope();
    BuildingShadowScope(const BuildingShadowScope&) = delete;
    BuildingShadowScope& operator=(const BuildingShadowScope&) = delete;
    void Flush();
};
bool Animated_Shadow_Caster(const AnimClass&);
bool Replaces_Animation_Shadow(const AnimClass*);
void Forget_Animation_Shadow(const AnimClass*);
void Clear_Building_Shadows();
}
