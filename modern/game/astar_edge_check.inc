// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/ecs/astar_edge.h"
#include <array>
#include <bit>
#include <cstdint>

namespace YR::Tests::AStarEdgeChecks {
template<class Native>
static void Run(Native native,void (*check)(bool,const char*)) {
    using YR::ECS::AStarEdge;
    // Independent copies of the original scalar formulas are intentional:
    // compare intermediate float rounding and the final promoted score bits.
    constexpr float base[]{1.0f,1000.0f,1.0f,1.0f,60.0f,20.0f,8.0f,10000.0f};
    constexpr float facing[]{0.001f,0.005f,0.002f,0.006f,0.003f,0.007f,0.004f,0.008f};
    const auto bits=[](float value) { return std::bit_cast<std::uint32_t>(value); };
    bool arithmetic=true;
    bool flow=true;
    for (int dir=0;dir<2*FACING_COUNT;++dir)
        flow &= AStarEdge::Flow(dir)==1000u+unsigned(facing[dir&7]*1000+0.5f);
    check(flow,"E9 shared flow retains wrapped direction prices in thousandths");
    for (int move=0;move<MOVE_COUNT;++move) for (int avoidance=0;avoidance<3;++avoidance)
        for (bool clear:{false,true}) for (bool predicted:{false,true}) for (float bridge:{1.0f,2.0f,10.0f}) {
            float original=base[move];
            const AStarEdge edge{static_cast<MoveType>(move),
                AStarEdge::Moving(clear,avoidance!=0,avoidance==2),predicted,bridge};
            const float actual=edge.Cost();
            if (move==MOVE_MOVING_BLOCK) {
                if (!clear || avoidance!=0) original=4.0f;
                if (avoidance==2) original=1000.0f;
            }
            if (predicted) original=original*4.0f;
            const float reference=original*bridge;
            arithmetic &= bits(actual)==bits(reference);
            for (int direction=0;direction<FACING_COUNT;++direction)
                for (float scale:{0.0f,0.1f,1.0f,1.3333334f,10.0f}) {
                    const float score=double(reference)*scale+facing[direction];
                    arithmetic &= bits(AStarEdge::Score(double(actual),scale,static_cast<FacingType>(direction)))==bits(score);
                }
        }
    check(arithmetic,"E9 A* edge arithmetic preserves every base prediction bridge direction and score bit");

    CellClass from,to,first,second,neutral;
    from.CellID=Cell(8,8);
    to.CellID=Cell(9,8);
    to.OccupierPtr=to.BridgeOccupierPtr=nullptr;
    // Only Get_Movement_Cost's bridge-neighbor pointer arithmetic is supplied;
    // these slots are fixture-owned and never installed in the live map.
    constexpr int middle=2*MAP_CELL_W+2;
    std::array<CellClass*,2*middle+1> slots;
    slots.fill(&neutral);
    slots[middle]=&to;
    CellClass* source=&from;
    bool nativeBits=true;
    for (bool eastWest:{false,true}) {
        to.IsBridgeEastWest=eastWest;
        // North on a north/south bridge and east on an east/west bridge.
        from.CellID=eastWest ? Cell(8,8) : Cell(9,9);
        slots[middle+(eastWest ? -2*MAP_CELL_W : -2)]=&first;
        slots[middle+(eastWest ? MAP_CELL_W : 1)]=&second;
        for (bool underFirst:{false,true}) for (bool underSecond:{false,true})
            for (bool bridge:{false,true}) for (bool avoidBridge:{false,true})
                for (int mode=0;mode<3;++mode) for (bool predicted:{false,true})
                    for (int move=0;move<MOVE_COUNT;++move) {
                        first.IsUnderBridge=underFirst;
                        second.IsUnderBridge=underSecond;
                        to.IsPredictedPath=predicted;
                        float expected=base[move];
                        // Empty occupancy terminates the native prediction at
                        // depth zero; soft/hard modes deliberately skip it.
                        if (move==MOVE_MOVING_BLOCK) {
                            if (mode!=0) expected=4.0f;
                            if (mode==2) expected=1000.0f;
                        }
                        if (predicted) expected=expected*4.0f;
                        if (bridge && avoidBridge) {
                            const float multiplier=!underFirst ? 10.0f : underSecond ? 2.0f : 1.0f;
                            const float rounded=expected*multiplier;
                            expected=rounded;
                        }
                        const double cost=native(&source,slots.data()+middle,bridge,static_cast<MoveType>(move),mode,avoidBridge);
                        nativeBits &= std::bit_cast<std::uint64_t>(cost)==std::bit_cast<std::uint64_t>(double(expected));
                    }
    }
    check(nativeBits,"E9 native A* samples current bridge orientation and prediction before pure edge scoring");
}
}
