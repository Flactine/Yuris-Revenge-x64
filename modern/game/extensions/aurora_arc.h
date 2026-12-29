// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "weapon_policy.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <memory>
#include <new>
#include <utility>

namespace GameExtensions::Beams::Aurora {

// One shot, up to five ribbons. Six chords between the two ends and five
// guide joints each subdivide at most five times (192 segments per ribbon).
constexpr int Chords=6;
constexpr int MaxSegments=Chords<<5;
constexpr double Pi=3.14159265358979323846;
struct Point { int X,Y,Z; };
struct Scale { double xy,diagonal,z; };

inline bool Valid(const YR_WeaponBehaviorV1& a,Point from,Point to) noexcept
{
    const double dx=double(to.X)-from.X,dy=double(to.Y)-from.Y,dz=double(to.Z)-from.Z;
    return dx*dx+dy*dy+dz*dz>=64. && a.ribbons>=1 && a.ribbons<=5 &&
        a.generations>=1 && a.generations<=5 && a.thickness>=1 && a.thickness<=32 &&
        a.duration>=1 && a.jitter_interval>=0 && std::isfinite(a.intensity) &&
        std::isfinite(a.spread) && std::isfinite(a.decay) && std::isfinite(a.sharpness) &&
        std::isfinite(a.start_intensity) && std::isfinite(a.end_intensity);
}

// A separate stream for each shot and stroke. A skipped draw or an extra
// present must neither advance the simulation nor change the next shape.
struct Samples {
    uint32_t state;
    static uint32_t Mix(uint32_t x) noexcept
    {
        x^=x>>16; x*=0x7feb352du; x^=x>>15; x*=0x846ca68bu;
        return x^(x>>16);
    }
    Samples(uint32_t shot,int birth) : state(Mix(shot)^Mix(uint32_t(birth)+0x9e3779b9u)) {}
    double operator()() noexcept
    {
        state+=0x9e3779b9u;
        return double(Mix(state)>>8)/8388608.-1.;
    }
};

inline uint32_t Blend(uint32_t a,uint32_t b,double t) noexcept
{
    const auto channel=[&](int shift) {
        const int left=(a>>shift)&255,right=(b>>shift)&255;
        return uint32_t(left+int((right-left)*t))<<shift;
    };
    return channel(16)|channel(8)|channel(0);
}

inline uint32_t StrokeColor(uint32_t rgb,float gain) noexcept
{
    const auto channel=[&](int shift) {
        return uint32_t((std::min)(255.f,((rgb>>shift)&255)*gain))<<shift;
    };
    return channel(16)|channel(8)|channel(0);
}

struct Stroke { int birth,slot; float intensity; };

// Life is in simulation frames. The last frame of the previous short stroke
// coincides with the first of its successor. Reconstruct both directly from
// age, including when rendering resumes on the exact replacement frame.
template<class Draw>
void VisitStrokes(const YR_WeaponBehaviorV1& a,int age,Draw&& draw)
{
    if (age<0 || age>=a.duration) return;
    const int iv=a.jitter_interval;
    const int current=iv>0 ? age-age%iv : 0;
    const auto visit=[&](int birth) {
        const int left=a.duration-birth;
        const int life=iv>0 && iv<left ? iv+1 : left;
        const double t=1.-double(left)/double(a.duration);
        const float scale=birth ? (std::max)(.05f,float(a.start_intensity+(a.end_intensity-a.start_intensity)*t)) : 1.f;
        const float start=float(std::clamp(a.start_intensity*scale,0.,2.));
        const float end=float(std::clamp(a.end_intensity*scale,0.,2.));
        const float light=(start-end)*float(life-(age-birth))/float(life)+end;
        if (light>0.f) draw(Stroke{birth,iv>0 ? (birth/iv)&1 : 0,light});
    };
    // Native LaserDraws is drawn back to front, newest stroke first.
    visit(current);
    if (current>0 && current==age) visit(current-iv);
}

struct Position { double x,y,z; };
inline Position Between(Position a,Position b,double t) noexcept
{
    return {a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t,a.z+(b.z-a.z)*t};
}

// Invert isometric screen XY displacement in the (1,-1,0) and Z axes.
// Interpolate with doubles until the last level. A floor reflection at
// creation suffices because only newly inserted points ever move.
template<class Random,class Floor,class Emit>
void Generate(const YR_WeaponBehaviorV1& a,Point from,Point to,Scale scale,
              Random& random,Floor&& floor,Emit&& emit)
{
    const Position A{double(from.X),double(from.Y),double(from.Z)};
    const Position B{double(to.X),double(to.Y),double(to.Z)};
    const double sx=scale.xy*((B.x-A.x)-(B.y-A.y));
    const double sy=scale.diagonal*((B.x-A.x)+(B.y-A.y))-scale.z*(B.z-A.z);
    const double len=std::hypot(sx,sy);
    const double nx=len>1. ? -sy/len : 0.,ny=len>1. ? sx/len : 1.;
    const double span=(std::max)(len,80.);
    const double spread=std::clamp(a.spread,.05,1.5);
    const double decay=std::clamp(a.decay,0.,1.);
    const double radius=std::clamp(spread*span*.55,48.,140.);
    const double zig=std::clamp(std::clamp(a.intensity,0.,1.5)*(.20+.55*decay)*span*.22,12.,55.);
    const double falloff=.42+.20*(1.-decay);
    const double sharp=.55+.45*std::clamp(a.sharpness,0.,1.);
    const auto displace=[&](Position p,double x,double y) {
        const double offset=x/(2.*scale.xy);
        p.x+=offset;
        p.y-=offset;
        p.z-=y/scale.z;
        const double base=double(floor(int(p.x),int(p.y)))+32.;
        if (p.z<base) p.z=base+(base-p.z);
        return p;
    };
    const double twist=Pi*(.85+.35*random());
    const int step=1<<a.generations;
    const int count=Chords*step;
    // Each node is needed by its children. Fill a fixed scratch ribbon in
    // place in generation order instead of allocating a list at every level.
    std::array<Position,MaxSegments+1> points;
    points[0]=A;
    points[count]=B;
    for (unsigned lane=0;lane<a.ribbons;++lane) {
        const double yaw=2.*Pi/a.ribbons*lane+random()*.18;
        const double open=.85+.15*std::abs(random());
        for (int i=1;i<Chords;++i) {
            const double t=double(i)/Chords,angle=yaw+twist*t;
            const double c=std::cos(angle),s=std::sin(angle);
            const double mag=radius*open*std::sin(Pi*t);
            points[i*step]=displace(Between(A,B,t),(nx*c-ny*s)*mag,(nx*s+ny*c)*mag);
        }
        double amplitude=zig;
        for (int stride=step;stride>1;stride/=2,amplitude*=falloff) {
            const double kick=amplitude*sharp;
            for (int i=0;i<count;i+=stride) {
                // Keep the MSVC Y/X argument order explicit across builds.
                const double y=random()*kick;
                const double x=random()*kick;
                points[i+stride/2]=displace(Between(points[i],points[i+stride],.5),x,y);
            }
        }
        for (int i=0;i<=count;++i) {
            const auto& p=points[i];
            emit(lane,i,Point{int(p.x),int(p.y),int(p.z)});
        }
    }
}

struct Vertex {
    Point world;
    int x,y,depth; // Absolute tactical pixels. Camera movement only translates.
};
struct Bounds {
    int left,top,right,bottom;
    void Include(int x,int y) noexcept {
        left=(std::min)(left,x); top=(std::min)(top,y);
        right=(std::max)(right,x); bottom=(std::max)(bottom,y);
    }
};

// Cache exactly one or two active shapes and one common gradient. No
// references into the extension or the map survive a generation. Destruction
// is tied to the existing laser lifetime, including reset and disconnect.
struct State {
    YR_WeaponBehaviorV1 settings;
    uint32_t serial;
    int segments;
    int birth[2]{-1,-1};
    Bounds bounds[2]{};
    std::unique_ptr<uint32_t[]> colors;
    std::unique_ptr<Vertex[]> vertices;

    State(const YR_WeaponBehaviorV1& a,uint32_t id) :
        settings(a),serial(id),segments(Chords<<a.generations) {}

    bool Prepare()
    {
        if (vertices) return true;
        const auto& a=settings;
        const unsigned slots=(a.jitter_interval>0 && a.jitter_interval<a.duration) ? 2u : 1u;
        auto nodes=std::unique_ptr<Vertex[]>(new(std::nothrow) Vertex[slots*a.ribbons*(segments+1)]);
        if (!nodes) return false;
        colors.reset(new(std::nothrow) uint32_t[a.ribbons*segments]);
        if (!colors) return false;
        // Color does not vary when jitter re-rolls. Compute once per visible
        // arc at each segment midpoint, keeping the legacy integer rounding.
        for (unsigned lane=0;lane<a.ribbons;++lane) {
            const uint32_t start=lane==1 ? a.ribbon2_rgb : lane==2 ? a.ribbon3_rgb : a.intensity_rgb;
            const uint32_t tip=a.arc_inherit_end ? a.intensity_rgb :
                lane==0 ? a.end_rgb : Blend(start,a.end_rgb,.85);
            for (int i=0;i<segments;++i) {
                const auto rgb=Blend(start,tip,(i+.5)/segments);
                colors[lane*segments+i]=a.thickness>3 ? StrokeColor(rgb,2.f) : rgb;
            }
        }
        vertices=std::move(nodes);
        return true;
    }

    template<class Floor,class Project>
    const Vertex* Shape(Stroke stroke,Point a,Point b,Scale scale,Floor&& floor,Project&& project)
    {
        auto* first=vertices.get()+stroke.slot*settings.ribbons*(segments+1);
        if (birth[stroke.slot]==stroke.birth) return first;
        Samples random(serial,stroke.birth);
        auto& box=bounds[stroke.slot];
        Generate(settings,a,b,scale,random,floor,[&](unsigned lane,int i,Point world) {
            auto& v=first[lane*(segments+1)+i];
            v.world=world;
            project(v);
            if (!lane && !i) box={v.x,v.y,v.x,v.y};
            else box.Include(v.x,v.y);
        });
        birth[stroke.slot]=stroke.birth;
        return first;
    }

    // Mirror the native reverse draw order without scanning any other shots.
    // Each visible segment must be submitted once per stroke. Even at the
    // maximum setting this visits only 5 x 192 segments, twice at a handoff.
    template<class Fog,class Submit>
    void Draw(const Vertex* first,Stroke stroke,int left,int top,int width,int height,
              int adjust,Fog&& fog,Submit&& submit) const
    {
        const int pad=settings.thickness+2;
        const auto& box=bounds[stroke.slot];
        if (box.right<left-pad || box.bottom<top-pad ||
            box.left>=left+width+pad || box.top>=top+height+pad) return;
        for (int lane=int(settings.ribbons)-1;lane>=0;--lane) {
            const auto* path=first+lane*(segments+1);
            bool endFog=fog(path[segments].world);
            for (int i=segments-1;i>=0;--i) {
                const auto& a=path[i];
                const auto& b=path[i+1];
                const bool startFog=fog(a.world);
                const bool hidden=startFog && endFog;
                endFog=startFog;
                if (hidden || (a.x==b.x && a.y==b.y)) continue;
                auto rgb=colors[lane*segments+i];
                // Native opacity stops at 1. Preserve any excess intensity
                // as luminance rather than clipping both values to one.
                if (stroke.intensity>1.f) rgb=StrokeColor(rgb,stroke.intensity);
                submit(a.x-left,a.y-top,b.x-left,b.y-top,a.depth+adjust,b.depth,
                       settings.thickness,rgb,(std::min)(1.f,stroke.intensity));
            }
        }
    }
};
}
