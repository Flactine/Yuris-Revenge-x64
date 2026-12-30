// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).
#pragma once
#include "geometry.h"
#include "move.hh"
#include "mzone.hh"
#include "sun.h"
#include <cstring>

class FootClass;
class UnitClass;
class TechnoTypeClass;
struct PathStruct;

namespace YR::ECS {
// FootClass owns the durable window. The search owns its full route, including
// the final END. Never retain a pointer into the latter across a callback.
struct MovementPath {
    using Window=FacingType[CONQUER_PATH_MAX];
    struct Result {
        bool found=false;
        FacingType behind=FACING_NONE;
    };

    static bool Prefix(const Window& path,int keep) noexcept {
        if (unsigned(keep)>=CONQUER_PATH_MAX) return false;
        // Usually zero, or one for train continuation. Follow_Path expects
        // exactly keep commands and cannot process an early END.
        for (int i=0;i<keep;++i)
            if (unsigned(path[i])>FACING_COUNT) return false;
        return true;
    }
    static constexpr MZoneType SimpleZone(MZoneType zone) noexcept {
        constexpr MZoneType mapped[]={
            MZONE_NORMAL,MZONE_NORMAL,MZONE_NORMAL,
            MZONE_AMPHIBIOUS,MZONE_AMPHIBIOUS,MZONE_AMPHIBIOUS,
            MZONE_SUBTERANNEAN,MZONE_INFANTRY,MZONE_INFANTRY,
            MZONE_FLYER,MZONE_WATER,MZONE_WATER_BEACH,MZONE_NORMAL
        };
        static_assert(sizeof(mapped)/sizeof(mapped[0])==MZONE_COUNT);
        return unsigned(zone)<MZONE_COUNT ? mapped[zone] : MZONE_NONE;
    }

    // A blocked building can use any valid neighbour. A temporary blockage
    // additionally needs a closer candidate with an acceptable walk cost.
    template<class Walk>
    static bool Accept(MoveType move,Cell goal,Cell candidate,int distance,Walk&& walk) {
        if (candidate==CELL_NONE) return false;
        if (move==MOVE_NO) return true;
        if (move!=MOVE_TEMP || int((Coord(goal)-Coord(candidate)).Length())>=distance) return false;
        const int dx=abs(candidate.X-goal.X),dy=abs(candidate.Y-goal.Y);
        return walk() <= (dx>dy ? dx : dy)+6;
    }
    static bool Follow(UnitClass& leader,Cell goal,FacingType behind);
    static Cell Alternative(FootClass& actor,const TechnoTypeClass& type,Cell goal);
    static Result Publish(Window& path,int keep,const PathStruct* route) noexcept;
    template<unsigned Steps>
    static void Consume(Window& path) noexcept {
        static_assert(Steps==1 || Steps==2);
        // These ranges overlap, including when the original window is full.
        std::memmove(path,path+Steps,sizeof(path)-Steps*sizeof(path[0]));
        if constexpr (Steps==2) path[CONQUER_PATH_MAX-2]=FACING_NONE;
        path[CONQUER_PATH_MAX-1]=FACING_NONE;
    }
};
}
