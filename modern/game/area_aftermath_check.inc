// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/ecs/area_aftermath.h"

static void CheckAreaAftermath()
{
    using namespace YR::ECS;
    using Ore=SpreadOverlay::Ore;
    Check(SpreadOverlay::Action(0,true,true,true,true)==Ore::Leave &&
          SpreadOverlay::Action(2,true,true,false,false)==Ore::Replace,
          "E8 explicit ore removal including zero excludes random chaining");
    Check(SpreadOverlay::Action(-1,true,true,true,true)==Ore::Chain &&
          SpreadOverlay::Action(-1,true,true,false,true)==Ore::Leave &&
          SpreadOverlay::Action(-1,true,true,true,false)==Ore::Leave &&
          SpreadOverlay::Action(3,false,true,false,true)==Ore::Chain,
          "E8 chain permission and non-ore overlay eligibility");
    int draws=0,roll=24;
    auto draw=[&](int lo,int hi) {
        ++draws;
        return lo==0 && hi==99 ? roll : lo==15 && hi==120 ? 63 : -1;
    };
    Check(!SpreadOverlay::Consume(1,draw) && !SpreadOverlay::Delay(false,draw) && !draws,
          "E8 inactive ore and ineligible neighbors spend no random draws");
    Check(SpreadOverlay::Consume(5,draw)==2 && draws==1,"E8 ore consumes half rounded down");
    roll=25;
    Check(!SpreadOverlay::Consume(5,draw) && draws==2,"E8 ore probability has a strict upper bound");
    roll=80;
    Check(!SpreadOverlay::Delay(true,draw) && draws==3,"E8 failed propagation skips delay draw");
    roll=79;
    Check(SpreadOverlay::Delay(true,draw)==63 && draws==5,"E8 accepted propagation draws delay second");
    Check(SpreadOverlay::Power(INT_MAX,2)==INT_MAX && SpreadOverlay::Power(-5,3)==0 &&
          SpreadOverlay::ArtPower(INT_MAX/4+1)==INT_MAX && SpreadOverlay::ArtPower(7)==28,
          "E8 damage and scaled ore animation power saturate independently");

    int visits=0,center=0;
    bool ordered=true;
    auto visit=[&](Cell pos,bool directed) {
        ordered=ordered && pos.X==7+visits/7 && pos.Y==9+visits%7;
        ++visits;
        if (directed) center=visits;
    };
    BlastRock::Cells(Cell(10,12),false,false,visit);
    Check(!visits,"E8 no source and no spread skip all rocking lookups");
    BlastRock::Cells(Cell(10,12),true,true,visit);
    Check(ordered && visits==49 && center==25,"E8 spread rock visits x-major with one directed center");
    Check(BlastRock::Force(30)<=.3 && BlastRock::Force(31)>.3 && BlastRock::Force(490)==4.,
          "E8 base rocking threshold and cap");

    Check(BridgeStrike::Middle(13,10,16) && !BridgeStrike::Middle(14,10,16) &&
          BridgeStrike::Middle(16,10,16) && !BridgeStrike::Middle(20,10,16),
          "E8 bridge middle tile groups each have four parts");
    const int lower=BRIDGE_LEPTON_HEIGHT+LEVEL_LEPTON_H*2;
    const int upper=BRIDGE_LEPTON_HEIGHT+LEVEL_LEPTON_H*5;
    Check(!BridgeStrike::InHeight(lower,4) && BridgeStrike::InHeight(lower+1,4) &&
          BridgeStrike::InHeight(upper,4) && !BridgeStrike::InHeight(upper+1,4),
          "E8 elevated bridge blast interval excludes lower and includes upper limit");
    auto span=[](bool forced,bool high,int threshold,int success) {
        int random=0,attempts=0,cleared=0,dirty=0;
        BridgeStrike{forced,10}.Apply(high,[&] {++random;return threshold;},
            [&] {return ++attempts==success;},[&] {++cleared;},[&] {++dirty;});
        return random*1000+attempts*100+cleared*10+dirty;
    };
    Check(span(false,true,10,1)==1000 && span(false,true,9,1)==1111,
          "E8 normal bridge strike spends one draw and requires damage above roll");
    Check(span(true,true,10,3)==311 && span(true,true,10,5)==401,
          "E8 forced elevated strike skips roll and retries up to four times with one redraw");
    Check(span(true,false,10,2)==100 && span(false,false,9,1)==1110,
          "E8 low bridge never retries or requests elevated span redraw");

    struct WaterCell {
        bool IsUnderBridge{},IsBridgeDeck{},IsFogged{},shrouded{};
        LandType land=LAND_WATER;
        LandType Land_Type() const {return land;}
        bool Is_Shrouded() const {return shrouded;}
    } water;
    auto wave=[&](int z=0) {return BlastAftermath::Wave(water,z,0);};
    Check(wave() && !wave(2*LEVEL_LEPTON_H),"E8 water impulse excludes high airbursts");
    water.IsFogged=true;
    Check(!wave(),"E8 fog hides water impulse");
    water.IsFogged=false;
    water.shrouded=true;
    Check(!wave(),"E8 shroud hides water impulse");
    water.shrouded=false;
    water.IsUnderBridge=true;
    Check(!wave(),"E8 water under a bridge is excluded");
    water.IsUnderBridge=false;
    water.IsBridgeDeck=true;
    Check(!wave(),"E8 bridge deck is excluded");
    water.IsBridgeDeck=false;
    water.land=LAND_CLEAR;
    Check(!wave(),"E8 water impulse skips land");

    struct World {
        std::string trace;
        bool barrel=true;
        int tries=0;
        void Rock() {trace+='R';}
        void Cliff() {trace+='C';}
        void Water() {trace+='W';}
        void Bridges() {trace+='B';}
        bool Explosive() const {return barrel;}
        void RemoveBarrel() {barrel=false;trace+='-';}
        void DetonateBarrel() {
            trace+='!';
            if (!barrel) BlastAftermath::Apply(*this,false,false,1,false);
        }
        int DebrisCount() const {return 3;}
        bool Chance(int n) {
            if (n==15) {trace+='d';return ++tries==2;}
            trace+=n==25 ? 's' : '?';
            return true;
        }
        void Debris(int i) {trace+=char('0'+i);}
        void Smoke() {trace+='S';}
        void Particles() {trace+='P';}
    } world;
    Check(BlastAftermath::Apply(world,true,true,10,true)==2 && world.trace.empty(),
          "E8 blocked blast stops before any aftermath");
    Check(BlastAftermath::Apply(world,false,true,0,false)==0 && world.trace.empty(),
          "E8 effect-only hit preserves return without physical aftermath");
    Check(BlastAftermath::Apply(world,false,false,10,false)==1 && world.trace=="RCWB-!RCWBPdd1sSP",
          "E8 remove before recursion, stop on first debris, smoke independently, particles last");
    world.trace.clear();
    Check(BlastAftermath::Apply(world,false,true,0,true)==0 && world.trace=="RCWBP",
          "E8 explicit zero damage still allows aftermath");
}
