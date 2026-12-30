// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
template<class T> class TRect;
class ObjectClass;
class AnimClass;
class HouseClass;
class TechnoClass;
namespace GameExtensions::Battle {
bool AllowAlpha(const ObjectClass&) noexcept;
bool ExtendFrame(const ObjectClass&,int,int) noexcept;
void BindOwnedAnimation(AnimClass&,TechnoClass*,HouseClass*) noexcept;
void BindInvoker(AnimClass&,TechnoClass*,HouseClass* origin=nullptr) noexcept;
int RocketPhase(const TechnoClass&,int,int) noexcept;
int TileAnimation(int cached,const char* name) noexcept;
void InvalidateAnimationIndex() noexcept;
class ScaleScope final {
    static inline thread_local ScaleScope* current{};
    ScaleScope* previous{};
    const void* image{};
    int scale{};
    bool accurateGeometry{}; // opt-in AE unit SHP path only
public:
    ScaleScope()=default;
    ScaleScope(const ScaleScope&)=delete;
    ScaleScope& operator=(const ScaleScope&)=delete;
    ~ScaleScope() { if (image) current=previous; }
    void set(const void* shape,int factor,bool accurate=false) noexcept {
        if (!shape || factor<1 || factor==1000 || factor>8000 || image) return;
        previous=current;
        current=this;
        image=shape;
        scale=factor;
        accurateGeometry=accurate;
    }
    struct Settings { int factor; bool accurate; };
    static Settings capture(const void* shape) noexcept {
        return current && current->image==shape ? Settings{current->scale,current->accurateGeometry} : Settings{};
    }
    static bool sampleInto(bool rle,const void*& pixels,int width,int height,int w,int h,int sourceStride=0) noexcept;
    static bool active(const void* shape) noexcept { return current && current->image==shape; }
    static bool accurate(const void* shape) noexcept { return active(shape) && current->accurateGeometry; }
    static bool geometry(TRect<int>&,int&,int&) noexcept;
    static void sample(bool,const void*&,TRect<int>&,int&,int&,int sourceStride=0) noexcept;
    void bounds(TRect<int>& dirty,const TRect<int>& frame,int x,int y,int width,int height) const noexcept;
};
}
