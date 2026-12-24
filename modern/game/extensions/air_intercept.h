// SPDX-License-Identifier: GPL-3.0-or-later
// Flight geometry adapted from Kaleidoscope Modules/AircraftOrbit/Dogfight.h.
// Trivial storage: the aircraft no-init constructor must preserve loaded legs.
#pragma once
#include <algorithm>
#include <cmath>
#include "unit_policy.h"
namespace GameExtensions::Intercept {
enum class PassPhase : int { Approach, Overrun, TurnOut, TurnIn };
struct Point { int X,Y,Z; };
template<class Point> double DistanceSquared(Point a,Point b) {
    const double x=double(a.X)-b.X,y=double(a.Y)-b.Y;
    return x*x+y*y;
}

struct Motion {
    PassPhase Phase;
    bool Sampled;
    Point Previous,LegStart,Exit,TurnOut,TurnIn;
    int LegFrames;
    static constexpr int LegTimeout=180;

    bool InPass() const {return Phase!=PassPhase::Approach;}

    double ApproachSpeed(Point here,Point target) const {
        if(!Sampled)return 0;
        const double dx=double(here.X)-Previous.X,dy=double(here.Y)-Previous.Y;
        const double tx=double(target.X)-here.X,ty=double(target.Y)-here.Y;
        const double speed=std::hypot(dx,dy);
        const double ahead=dx*tx+dy*ty;
        // Only shoot during a closing pass, with the target within 45 degrees.
        return ahead>0 && 2*ahead*ahead>=speed*speed*(tx*tx+ty*ty)?speed:0;
    }

    void Sample(Point here) {
        Sampled=true;
        Previous=here;
    }

    template<class Allowed>
    void StartPass(Point here,Point target,double speed,double turnRadius,const YR_UnitFlightV1& settings,Allowed allowed) {
        const double dx=double(target.X)-here.X,dy=double(target.Y)-here.Y;
        const double length=std::hypot(dx,dy);
        if (!(length>0)) return;
        const double fx=dx/length,fy=dy/length;
        const double straight=(std::max)({settings.pass_distance*256,speed*settings.pass_frames,turnRadius});
        const double radius=1.5*turnRadius;
        auto offset=[](Point from,double x,double y) {
            return Point{from.X+int(x),from.Y+int(y),from.Z};
        };
        auto fit=[&](Point from,Point to) {
            // Keep every leg inside the map, shortening it at the edge.
            while(!allowed(to) && DistanceSquared(from,to)>64*64)
                to=offset(from,(double(to.X)-from.X)/2,(double(to.Y)-from.Y)/2);
            return allowed(to)?to:from;
        };
        here.Z=target.Z;
        Exit=fit(here,offset(target,fx*straight,fy*straight));
        auto chooseTurn=[&](double side,Point& corner,Point& reentry) {
            const double nx=-side*fy*radius,ny=side*fx*radius;
            corner=fit(Exit,offset(Exit,fx*radius+nx,fy*radius+ny));
            reentry=fit(corner,offset(Exit,2*nx,2*ny));
            return DistanceSquared(Exit,corner)+DistanceSquared(corner,reentry);
        };
        Point otherCorner{},otherReentry{};
        const double firstTurn=chooseTurn(1,TurnOut,TurnIn);
        if(chooseTurn(-1,otherCorner,otherReentry)>firstTurn) {
            TurnOut=otherCorner;
            TurnIn=otherReentry;
        }
        Phase=PassPhase::Overrun;
        LegStart=here;
        LegFrames=0;
    }

    Point AdvancePass(Point here) {
        Point destination=Phase==PassPhase::Overrun?Exit:Phase==PassPhase::TurnOut?TurnOut:TurnIn;
        const double dx=double(destination.X)-LegStart.X,dy=double(destination.Y)-LegStart.Y;
        const double progress=(double(here.X)-LegStart.X)*dx+(double(here.Y)-LegStart.Y)*dy;
        if(DistanceSquared(here,destination)<=64*64 || progress>=dx*dx+dy*dy || ++LegFrames>=LegTimeout) {
            LegStart=here;
            LegFrames=0;
            if(Phase==PassPhase::Overrun) {Phase=PassPhase::TurnOut;destination=TurnOut;}
            else if(Phase==PassPhase::TurnOut) {Phase=PassPhase::TurnIn;destination=TurnIn;}
            else Phase=PassPhase::Approach;
        }
        Sample(here);
        return destination;
    }

    bool Valid() const {
        return Phase>=PassPhase::Approach && Phase<=PassPhase::TurnIn && LegFrames>=0 && LegFrames<LegTimeout;
    }

    bool manual;
};
}
