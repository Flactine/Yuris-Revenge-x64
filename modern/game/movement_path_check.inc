// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

static void CheckMovementPath()
{
    using Motion=YR::ECS::MovementPath;
    struct Guarded {
        int before=11;
        Motion::Window steps{};
        int after=17;
    } storage;
    auto& path=storage.steps;
    AStarPathResult work;
    auto& route=work.Path;
    route.Cost=1;
    route.Command=work.Moves;
    auto* const moves=route.Command;
    const auto publish=[&](int length,int keep=0) {
        route.Length=length;
        return Motion::Publish(path,keep,&route);
    };

    path[0]=FACING_E;
    path[1]=FACING_W;
    const auto missed=Motion::Publish(path,1,nullptr);
    Check(!missed.found && missed.behind==FACING_NONE && path[0]==FACING_E && path[1]==FACING_NONE,
        "E9 failed train continuation preserves the prefix and cannot order followers");
    Check(!publish(0,1).found && !publish(-1,1).found && !publish(INT_MAX,1).found &&
        path[0]==FACING_E && path[1]==FACING_NONE,
        "E9 invalid search sizes do not read the uninitialized command array");
    moves[0]=FACING_NONE;
    Check(!publish(1,1).found && path[0]==FACING_E,
        "E9 END alone has no final step for a follower");
    moves[0]=FACING_NE;
    moves[1]=FACING_NONE;
    route.Cost=0;
    Check(!publish(2,1).found && path[0]==FACING_E && path[1]==FACING_NONE,
        "E9 zero-cost search cannot reuse stale suffix commands");
    route.Cost=1;
    route.Command=nullptr;
    Check(!publish(2,1).found,"E9 missing fixed route commands invalidate the suffix");
    route.Command=moves;
    Check(!publish(2,-1).found && !publish(2,CONQUER_PATH_MAX).found && storage.before==11 &&
        storage.after==17 && path[0]==FACING_E,"E9 invalid publication offsets cannot write outside the route");
    const auto resumed=publish(2,1);
    Check(resumed.found && resumed.behind==FACING_SW && path[0]==FACING_E &&
        path[1]==FACING_NE && path[2]==FACING_NONE,
        "E9 train appends the route after the active step and forms behind the final step");

    moves[1]=FACING_N;
    Check(!publish(2).found && path[0]==FACING_NONE,
        "E9 rejects a route missing its final END");
    moves[1]=FACING_NONE;
    moves[0]=FacingType(FACING_COUNT+1);
    Check(!publish(2).found,"E9 out-of-bounds final step cannot become a formation direction");
    moves[0]=FACING_COUNT;
    const auto tunnel=publish(2);
    Check(tunnel.found && tunnel.behind==FACING_NONE && path[0]==FACING_COUNT && path[1]==FACING_NONE,
        "E9 tunnel survives publication without fabricating a compass bearing");

    // Fixture-only exhaustive comparison of the bounded 24-command slice.
    for (int i=0;i<AStarPathResult::MaxLength-1;++i) moves[i]=FacingType(i%FACING_COUNT);
    moves[AStarPathResult::MaxLength-2]=FACING_NW;
    moves[AStarPathResult::MaxLength-1]=FACING_NONE;
    const auto full=publish(AStarPathResult::MaxLength);
    Check(full.found && full.behind==FACING_SE && std::equal(path,path+CONQUER_PATH_MAX,moves) &&
        storage.before==11 && storage.after==17,
        "E9 long route fills all 24 slots and uses the actual final heading for trailing units");
    Motion::Consume<1>(path);
    Check(std::equal(path,path+CONQUER_PATH_MAX-1,moves+1) && path[CONQUER_PATH_MAX-1]==FACING_NONE,
        "E9 one-step movement advances overlapping commands and writes the last END");
    publish(AStarPathResult::MaxLength);
    Motion::Consume<2>(path);
    Check(std::equal(path,path+CONQUER_PATH_MAX-2,moves+2) && path[CONQUER_PATH_MAX-2]==FACING_NONE &&
        path[CONQUER_PATH_MAX-1]==FACING_NONE && storage.before==11 && storage.after==17,
        "E9 turning a vehicle advances two steps and appends two ENDs");
    path[0]=FACING_COUNT;
    const auto extended=publish(AStarPathResult::MaxLength,1);
    Check(extended.found && path[0]==FACING_COUNT && std::equal(path+1,path+CONQUER_PATH_MAX,moves) &&
        storage.after==17,"E9 full continuation keeps the tunnel and all 23 appended steps");
    FacingType fixed[]={FACING_S,FACING_E,FACING_NONE};
    route.Command=fixed;
    const auto corrected=publish(3);
    Check(corrected.found && corrected.behind==FACING_W && path[0]==FACING_S && path[1]==FACING_E &&
        path[2]==FACING_NONE,"E9 corrected length and command stream drive both publication and formation");
    Check(Motion::SimpleZone(MZONE_CRUSHER_ALL)==MZONE_NORMAL &&
        Motion::SimpleZone(MZONE_AMPHIBIOUS_DESTROYER)==MZONE_AMPHIBIOUS &&
        Motion::SimpleZone(MZONE_INFANTRY_DESTROYER)==MZONE_INFANTRY &&
        Motion::SimpleZone(MZONE_WATER_BEACH)==MZONE_WATER_BEACH &&
        Motion::SimpleZone(MZONE_NONE)==MZONE_NONE && Motion::SimpleZone(MZONE_COUNT)==MZONE_NONE,
        "E9 preserves alternative destination zones and guards invalid movement categories");

    const Cell goal(8,9),nearby(6,9);
    int walks=0,cost=8;
    const auto walk=[&] { ++walks; return cost; };
    Check(!Motion::Accept(MOVE_NO,goal,CELL_NONE,0,walk) &&
        !Motion::Accept(MOVE_TEMP,goal,CELL_NONE,1024,walk) && !walks,
        "E9 building and temporary blockage retain their destination when no alternative exists");
    Check(Motion::Accept(MOVE_NO,goal,nearby,0,walk) && !walks,
        "E9 valid building alternative needs no walk query");
    Check(!Motion::Accept(MOVE_TEMP,goal,nearby,2*CELL_LEPTON_W,walk) && !walks,
        "E9 equal-distance temporary alternative does not issue a walk query");
    Check(Motion::Accept(MOVE_TEMP,goal,nearby,3*CELL_LEPTON_W,walk) && walks==1,
        "E9 the original plus-six walk limit is inclusive");
    cost=9;
    Check(!Motion::Accept(MOVE_TEMP,goal,nearby,3*CELL_LEPTON_W,walk) && walks==2,
        "E9 longer detours keep the original goal");
    cost=INT_MAX;
    Check(!Motion::Accept(MOVE_TEMP,goal,nearby,3*CELL_LEPTON_W,walk) && walks==3,
        "E9 an unreachable alternative never changes the original order");
}
