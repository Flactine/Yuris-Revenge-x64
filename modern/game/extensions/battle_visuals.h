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
void BindInvoker(AnimClass&,TechnoClass*,HouseClass* origin=nullptr) noexcept;
int RocketPhase(const TechnoClass&,int,int) noexcept;
int TileAnimation(int cached,const char* name) noexcept;
void InvalidateAnimationIndex() noexcept;
class ScaleScope final {
    static inline thread_local ScaleScope* current{};
    ScaleScope* previous{};
    const void* image{};
    int scale{};
public:
    ScaleScope()=default;
    ScaleScope(const ScaleScope&)=delete;
    ScaleScope& operator=(const ScaleScope&)=delete;
    ~ScaleScope() { if (image) current=previous; }
    void set(const void* shape,int factor) noexcept {
        if (!shape || factor<1 || factor==1000 || factor>8000 || image) return;
        previous=current;
        current=this;
        image=shape;
        scale=factor;
    }
    static bool active(const void* shape) noexcept { return current && current->image==shape; }
    static void sample(bool,const void*&,TRect<int>&,int&,int&) noexcept;
    void bounds(TRect<int>& dirty,const TRect<int>& frame,int x,int y,int width,int height) const noexcept;
};
}
