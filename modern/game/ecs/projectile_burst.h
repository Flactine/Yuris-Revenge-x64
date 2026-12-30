// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "coord.h"
#include "geometry.h"
#include "velocity.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace YR::ECS {
struct ClusterBurst {
    template<class Draw, class Adjust>
    static int Radius(int bounds, Draw draw, Adjust adjust) {
        const int low = bounds & 0xffff, high = bounds >> 16;
        if (bounds >= 0 && low <= high) return low == high ? low : draw(low,high);
        // A scalar override still consumes the native radius draw.
        return adjust(draw(CELL_LEPTON,CELL_LEPTON*2));
    }

    template<class Count, class Hit, class Scatter>
    static void Fire(const Coord& origin, Count count, Hit hit, Scatter scatter) {
        Coord point = origin;
        for (int i = 0; i < count(); ++i) {
            if (!hit(point)) return;
            // Including the final iteration: direction advances the shared RNG.
            point = scatter(origin,i);
        }
    }
};

struct AirburstPattern {
    template<class Draw, class Launch>
    static void Fire(std::vector<Cell>& cells, Cell center, int pattern, int count, Draw draw, Launch launch) {
        const int n = int(cells.size());
        if (!n || count <= 0) return;
        if (pattern == 1) {
            // Mix samples the row-major list, including its two endpoints.
            if (count == 1) { launch(center); return; }
            for (int i = 0; i < count; ++i) {
                const int index = int((std::int64_t(i)*(n-1)+(count-1)/2)/(count-1));
                if (!launch(cells[index])) return;
            }
        } else {
            // Child creation also consumes shared RNG. Pick an entire batch
            // before launching it, then reshuffle the current order on wrap.
            for (int left = count; left > 0;) {
                const int batch = (std::min)(left,n);
                for (int i = 0; i < batch; ++i) std::swap(cells[i],cells[draw(i,n-1)]);
                for (int i = 0; i < batch; ++i) if (!launch(cells[i])) return;
                left -= batch;
            }
        }
    }
};

// Logical empty slots represent fallback cells. No storage scales with the
// configured cluster size when only a few real targets are in range.
struct SplitOrder {
    enum class Kind { Primary, Skip, Take, Repeat };
    struct Choice { Kind kind; int index; };
    bool cycle;
    int available;
    int cursor;

    // Deletion is deferred. A registration can still resolve after a
    // previous child removed the target from the map.
    template<class Target>
    static bool Present(const Target* unit, bool extended) {
        return unit && unit->IsActive && unit->IsDown && !unit->IsInLimbo &&
            unit->Strength > 0 && (!extended || !unit->IsSinking);
    }

    template<class Draw>
    static SplitOrder Begin(int count, int cluster, bool repeat, bool allowCells, Draw draw) {
        const bool cycle = repeat && count > 0;
        const int available = cycle || !allowCells ? count : (std::max)(cluster,count);
        return {cycle,available,cycle ? draw(0,available-1) : 0};
    }

    template<class IsSelf, class Draw, class Chance>
    Choice Next(bool hasPrimary, double accuracy, double acceptSelf, IsSelf isSelf, Draw draw, Chance chance, bool extended=false) {
        // Only native zero accuracy skips the roll. Extended splits still draw.
        if (hasPrimary && !((!extended && accuracy <= 0.) || chance() > accuracy)) return {Kind::Primary,0};
        if (!available) return {Kind::Skip,0};
        int pick = cycle ? cursor : draw(0,available-1);
        if (isSelf(pick) && chance() > acceptSelf)
            pick = cycle ? (pick+1)%available : draw(0,available-1);
        if (cycle) {
            cursor = (pick+1)%available;
            return {Kind::Repeat,pick};
        }
        --available;
        return {Kind::Take,pick};
    }

    template<class Draw, class Valid>
    static bool Fallback(Cell center, int range, Cell& result, Draw draw, Valid valid) {
        if (range < 0) return false;
        const int dx = draw(-range,range);
        const int dy = draw(-range,range);
        const Cell at(center.X+dx,center.Y+dy);
        if (unsigned(at.X) < MAP_CELL_W && unsigned(at.Y) < MAP_CELL_H && valid(at)) {
            result = at;
            return true;
        }
        if (unsigned(center.X) >= MAP_CELL_W || unsigned(center.Y) >= MAP_CELL_H || !valid(center)) return false;
        result = center;
        return true;
    }

    static bool Within(const Coord& at, const Coord& aim, int radius, bool cylinder, bool direct, bool aircraft) {
        const double dx = double(at.X)-aim.X, dy = double(at.Y)-aim.Y, dz = cylinder ? 0. : double(aim.Z)-at.Z;
        const double reach = direct ? radius+LEVEL_LEPTON_H : aircraft ? radius*2 : radius;
        return (direct && dz <= LEVEL_LEPTON_H) || dx*dx+dy*dy+dz*dz <= reach*reach;
    }
};

struct ChildFlight {
    int radial = 0;

    template<class Aim, class Scatter>
    static Coord Start(const Coord& origin, bool atTarget, bool skipHeight, int low, int high, Aim aim, Scatter scatter) {
        Coord start = atTarget ? aim() : origin;
        if (atTarget && skipHeight) start.Z = origin.Z;
        return high > 0 ? scatter(start,low,high) : start;
    }

    template<class Yaw>
    static TVelocity3D<double> Velocity(const Coord& start, const Coord& end, int maxSpeed,
                                       bool arcing, bool lobber, double gravity, bool head, Yaw yaw) {
        const double x=double(end.X)-start.X,y=double(end.Y)-start.Y,z=double(end.Z)-start.Z;
        if (arcing) {
            const double flat=std::sqrt(x*x+y*y);
            const double g=gravity;
            const double scale=lobber || std::trunc(flat)<z ? .45 : z>0. ? .68 : 1.;
            const double speed=scale*std::sqrt(flat*g*1.2);
            if (flat<1.e-10 || speed<1.e-10) return {0.,0.,speed};
            const double factor=speed/flat;
            return {x*factor,y*factor,z*factor+g*flat/(2.*speed)};
        }
        if (head) {
            const double length=std::sqrt(x*x+y*y+z*z);
            const double k=length>0. ? maxSpeed/length:0.;
            return {x*k,y*k,z*k};
        }
        // Mix consumes one scenario draw even if a custom trajectory will
        // replace this downward vector during Unlimbo. Preserve its XY facing.
        const double angle=(8-yaw())*(6.283185307179586/32.);
        const double flat=-2.44921270764e-16*maxSpeed;
        return {std::cos(angle)*flat,std::sin(angle)*flat,-double(maxSpeed)};
    }

    // Only issued shots advance the fan, even if native placement then fails.
    void Fan(TVelocity3D<double>& velocity, double facing, int segments) {
        if (segments <= 0) return;
        const double speed=std::sqrt(velocity.X*velocity.X+velocity.Y*velocity.Y);
        const double angle=facing+3.141592653589793*(double(radial)/segments-.5);
        radial=(radial+1)%segments;
        velocity.X=std::cos(angle)*speed;
        velocity.Y=-std::sin(angle)*speed;
    }
};
}
