// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "../map_limits.h"
#include <algorithm>
#include <cmath>
#include <cstdint>

class TechnoTypeClass;
namespace GameExtensions::FlightPath {
struct Missions {
    bool extended{},smooth{},descend{},rear{},scramble{};
    int damage=-1;
    bool Hover() const { return damage>=0; }
    bool DamageDue(unsigned frame,unsigned fired,unsigned id) const {
        return damage>0 && ((frame-fired+id)&3u)==0;
    }
};
Missions For(const TechnoTypeClass* type);
inline int TurnRadius(int speed,int rot) {
    return rot>0 && speed>0 ? int((std::min)(65536.,double(speed)*40.74366543152521/rot)) : 0;
}
constexpr int ApproachLevel(int cruise,int touchdown,int distance,int slow,bool aligned) {
    if (!aligned || slow<=0 || distance>=slow) return cruise;
    touchdown=std::clamp(touchdown,0,(std::max)(0,cruise));
    return touchdown+int(int64_t(cruise-touchdown)*(std::max)(distance,0)/slow);
}
constexpr bool Aligned(int facing,int desired) {
    const auto turn=unsigned(facing-desired)&65535u;
    return turn<16384 || turn>49152;
}
inline int ArrowFrame(double dx,double dy) noexcept {
    if (!std::isfinite(dx) || !std::isfinite(dy) || (!dx && !dy)) return 0;
    return int(std::lround(std::atan2(dx,-dy)*40.74366543152521))&255;
}
constexpr bool DockAttempt(bool manual,bool automatic,bool orbiting,uint32_t frame,uint32_t id) {
    return (manual || automatic) && (!orbiting || (frame+id)%15u==0);
}
constexpr bool OrbitControl(bool queued,bool docking,bool linked) {
    return !queued && !docking && !linked;
}
// At full speed, one chord must take at least as long as a 16/256 turn.
// ceil(1/(2*sin(pi/16)) * 1e6) bounds the approximation from above.
constexpr int Radius(int radius,int speed,int rot)
{
    if (rot<=0 || speed<=0) return radius;
    const int turn=(std::min)(16,rot);
    const auto need=(int64_t(speed)*((16+turn-1)/turn)*2562916+999999)/1000000;
    return (std::max)(radius,int((std::min)(need,int64_t(65536))));
}
inline int Closest(int x,int y,bool reverse)
{
    if (!x && !y) return 0;
    int index=int(std::lround(std::atan2(double(y),double(x))*2.5464790894703254));
    return (16+(reverse ? -index : index))&15;
}
struct Point { int x,y; };
// A row uses the major axis. Fold excess slots into adjacent rows instead
// of rounding multiple units onto one tile. Inputs are native map cells.
constexpr Point Formation(Point start,Point end,int lane,int count)
{
    const int dx=end.x-start.x,dy=end.y-start.y;
    const bool steep=(dy<0?-dy:dy)>(dx<0?-dx:dx);
    const int u=steep?start.y:start.x,v=steep?start.x:start.y;
    const int du=steep?dy:dx,dv=steep?dx:dy,length=du<0?-du:du;
    const int columns=(std::min)(count,length+1),rows=(count+columns-1)/columns;
    const int row=lane/columns,n=(std::min)(columns,count-row*columns);
    const int t=n>1 ? ((lane%columns)*length+(n-1)/2)/(n-1) : 0;
    const int a=u+(du<0?-t:t);
    const int base=length ? (length*v+t*dv+length/2)/length : v;
    const int b=base+row+(std::min)(0,MapLimits::Pitch-(std::max)(v,v+dv)-rows);
    return steep ? Point{b,a} : Point{a,b};
}
static_assert(Formation({5,7},{8,7},4,6).y==8 && Formation({3,5},{3,9},1,3).y==7);
// Map coordinates and deltas are bounded to MapLimits::Pitch cells. Project against
// the original ray each time, so shallow slopes never accumulate drift.
inline bool Next(Point start,Point exit,Point here,Point previous,int lead,Point& out)
{
    const int dx=exit.x-start.x,dy=exit.y-start.y;
    const int length2=dx*dx+dy*dy;
    if (!length2) return false;
    auto dot=[&](Point p){return (p.x-start.x)*dx+(p.y-start.y)*dy;};
    const double length=std::sqrt(double(length2));
    const double next=(std::max)(dot(previous)+length,dot(here)+lead*length);
    if (next>=length2) return false;
    auto point=[&](int offset,int delta){return offset+int(std::lround(next*delta/length2));};
    out={point(start.x,dx),point(start.y,dy)};
    return dot(out)>dot(previous) && dot(out)<length2;
}
static_assert(Radius(256,100,16)==257 && Radius(256,100,1)==4101);
static_assert(Radius(64000,10,2)==64000 && Radius(500,300,0)==500);
// Keep the requested orbit angle at a map edge. Test the original
// vertex first, then bisect the segment from the moving center.
template<class Inside>
constexpr bool Vertex(Point center,int& dx,int& dy,Inside inside) {
    if (inside(center.x+dx,center.y+dy)) return dx || dy;
    if (!inside(center.x,center.y)) return false;
    int lo=0,hi=65536;
    auto at=[](int offset,int factor) { return int(int64_t(offset)*factor/65536); };
    while (hi-lo>1) {
        const int mid=(hi+lo)/2;
        if (inside(center.x+at(dx,mid),center.y+at(dy,mid))) lo=mid;
        else hi=mid;
    }
    dx=at(dx,lo); dy=at(dy,lo);
    return dx || dy;
}
}

namespace GameExtensions::FlightPath::Ray {
struct Cell {
    std::int32_t x, y;
    constexpr bool operator==(const Cell&) const = default;
};
struct Ends {
    Cell forward, reverse;
    bool valid;
};

// Inside must describe a diamond whose edges follow x+y or x-y.
// Invalid starts and zero directions return the start twice, with valid=false.
template<class Inside>
constexpr Ends ray_ends(Cell start, Cell toward, Inside&& inside) {
    using I = std::int64_t;
    const auto in_box = [](Cell p) constexpr {
        return p.x >= 0 && p.x <= (MapLimits::Pitch-1) && p.y >= 0 && p.y <= (MapLimits::Pitch-1);
    };
    if (!in_box(start) || !inside(start.x, start.y))
        return {start, start, false};
    const I dx = I(toward.x) - start.x, dy = I(toward.y) - start.y;
    const auto abs = [](I v) constexpr { return v < 0 ? -v : v; };
    const I ax = abs(dx), ay = abs(dy), major = ax > ay ? ax : ay;
    if (major == 0) return {start, start, false};
    // Round displacement ties away from zero, symmetrically about the start.
    const auto offset = [&](I v, I k) constexpr {
        const I n = (abs(v) * k + major / 2) / major;
        return v < 0 ? -n : n;
    };
    const auto point = [&](I k, I sign) constexpr {
        return Cell{static_cast<std::int32_t>(start.x + sign * offset(dx, k)),
                    static_cast<std::int32_t>(start.y + sign * offset(dy, k))};
    };
    const auto trace = [&](I sign) constexpr {
        I lo = 0, hi = MapLimits::Pitch;
        // Diamond membership is a prefix; step MapLimits::Pitch always leaves the box.
        while (hi - lo > 1) {
            const I mid = lo + (hi - lo) / 2;
            const Cell p = point(mid, sign);
            if (in_box(p) && inside(p.x, p.y)) lo = mid;
            else hi = mid;
        }
        const Cell p = point(hi, sign);
        return in_box(p) ? p : point(lo, sign);
    };
    return {trace(1), trace(-1), true};
}
constexpr bool self_test() {
    constexpr auto all = [](std::int32_t, std::int32_t) { return true; };
    constexpr auto diamond = [](std::int32_t x, std::int32_t y) {
        return x+y >= 502 && x+y <= 522 && x-y >= -10 && x-y <= 10;
    };
    const auto a = ray_ends({256,256}, {258,257}, diamond);
    const auto b = ray_ends({256,256}, {254,255}, diamond);
    const auto c = ray_ends({256,256}, {2147483647,256}, all);
    return a.valid && a.forward == Cell{263,260} && a.reverse == Cell{249,252}
        && a.forward == b.reverse && a.reverse == b.forward
        && c.forward == Cell{(MapLimits::Pitch-1),256} && c.reverse == Cell{0,256}
        && !ray_ends({0,0}, {0,0}, all).valid
        && !ray_ends({-1,0}, {1,0}, all).valid;
}
static_assert(self_test());
}
