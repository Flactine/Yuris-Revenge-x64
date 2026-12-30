// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/ecs/death_settlement.h"

namespace DeathChecks {
using Policy=YR::ECS::DeathSettlement;
using Path=Policy::Path;
using Kind=Policy::Kind;
struct Target {
    static constexpr char Destroyed='d',DestroyedAny='D',DestroyedAnyX='X',Attacked='a',Discovered='s';
    bool actor=true,credited=true,tagged=true,inherit=false,settled=false,ally=false;
    bool veteran=false,elite=false,insignificant=false,hurt=false,unscored=false;
    Kind kind=Kind::Vehicle;
    char remove=0,disarm=0,consume=0;
    int score=0,xp=0;
    std::string trace;

    bool Claim(Path path) {
        if (settled) return false;
        if (path!=Path::Capture) settled=true;
        return true;
    }
    bool Tagged() const {return tagged;}
    bool Sourced() const {return actor || credited;}
    bool Attacker() const {return actor;}
    bool Inherits() const {return inherit;}
    bool Vehicle() const {return kind==Kind::Vehicle;}
    bool Spring(char code) {
        trace+=code;
        if (code==consume) tagged=false;
        if (code==disarm) actor=false;
        return code!=remove;
    }
    void Confirm() {trace+='c';}
    void ForgetClaims() {trace+='f';}
    bool Expire() {return Spring('e');}
    void Report(Path path) {trace+=path==Path::Capture ? 'C' : 'r';}
    void Reward() {trace+='b';}
    int Cost() const {return 100;}
    void Drop() {trace+='p';}
    Policy::Tally Counts(Path path) const {
        return Policy::Counts(path,kind,credited,unscored,insignificant,hurt);
    }
    bool Allied() const {return ally;}
    bool Veteran() const {return veteran;}
    bool Elite() const {return elite;}
    void Experience(int points,bool) {trace+='x';xp+=points;}
    void Score(int points) {trace+='v';score+=points;}
    void Loss() {trace+='l';}
    void Kill() {trace+='k';}
    void Radar() {trace+='m';}
    void Run(Path path=Path::Registered) {Policy::Resolve(*this,path);}
};
}

static void CheckDeathSettlement()
{
    using namespace DeathChecks;
    Target t;
    t.Run();
    Check(t.trace=="dDXcferbaspxvlkm" && t.settled && t.score==100 && t.xp==100,
        "E8 vehicle destroyed events precede confirmation, rewards and attacked pair");
    t.Run();
    t.Run(Path::House);
    Check(t.trace=="dDXcferbaspxvlkm","E8 repeated destruction cannot run vehicle map actions twice");
    t={};t.inherit=true;t.Run();
    Check(t.trace=="cferbaspxvlkm","E8 inherited vehicle tag suppresses only its destruction prefix");
    t={};t.kind=Kind::Infantry;t.veteran=true;t.Run();
    Check(t.trace=="cferbasdDXpxvlkm" && t.score==200 && t.xp==200,
        "E8 infantry destroyed signals follow discovery, veteran doubles score");
    t={};t.kind=Kind::Aircraft;t.elite=true;t.Run();
    Check(t.trace=="cferbasdDXpxvlkm" && t.score==300 && t.xp==300,
        "E8 elite aircraft counts a single unit and triples points");
    t={};t.actor=false;t.inherit=true;t.Run(Path::House);
    Check(t.trace=="cferasdDXpvlkm" && t.score==100 && !t.xp,
        "E8 explicit house credit still signals a vehicle death without shooter rewards");
    t={};t.actor=t.credited=false;t.Run();
    Check(t.trace=="DXcferplm" && !t.score,"E8 anonymous death loses one unit without credited signals");
    t={};t.actor=t.credited=false;t.Run(Path::Capture);
    Check(t.trace=="DXfClm" && !t.settled,"E8 capture reports a loss without expiry, drop or death claim");
    t.trace.clear();t.actor=t.credited=true;t.Run();
    Check(t.trace=="dDXcferbaspxvlkm" && t.settled,"E8 actual death after capture is independent");
    t={};t.ally=true;t.Run();
    Check(!t.score && !t.xp && t.trace=="dDXcferbaspxvlkm",
        "E8 allied kill follows counter policy but awards zero points");
    t={};t.unscored=true;t.Run();
    Check(t.trace=="dDXcferbasp","E8 registered DontScore retains effects, map signals and drops only");
    t={};t.unscored=true;t.actor=false;t.Run(Path::House);
    Check(t.trace=="cferasdDXpvlm","E8 house-only DontScore preserves native loss and score exception");
    t={};t.kind=Kind::Building;t.Run();
    Check(t.trace=="cferbasdDXpxvkm","E8 untouched building has no loss yet records type kill");
    t={};t.kind=Kind::Building;t.hurt=true;t.Run();
    Check(t.trace=="cferbasdDXpxvlkm","E8 damaged building records building loss");
    t={};t.kind=Kind::Building;t.hurt=t.insignificant=true;t.Run();
    Check(t.trace=="cferbasdDXpxv","E8 insignificant building bypasses statistics and radar");
    t={};t.disarm='d';t.Run();
    Check(t.trace=="dDXcferaspvlkm" && !t.xp && t.score==100,
        "E8 lost attacker preserves house credit without unit rewards");
    t={};t.disarm='e';t.Run();
    Check(t.trace=="dDXcferaspvlkm" && !t.xp,"E8 death weapon may remove the killer before rewards");
    t={};t.consume='d';t.Run();
    Check(t.trace=="dcferbpxvlkm","E8 consumed vehicle tag is never used after the first action");
    t={};t.remove='d';t.Run();
    Check(t.trace=="d","E8 removed vehicle stops before confirmation");
    t={};t.remove='e';t.Run();
    Check(t.trace=="dDXcfe","E8 replacement during expiry cancels remaining death callbacks");
    t={};t.remove='s';t.Run();
    Check(t.trace=="dDXcferbas","E8 removal on discovery prevents crate, XP and statistics on replacement");
}
