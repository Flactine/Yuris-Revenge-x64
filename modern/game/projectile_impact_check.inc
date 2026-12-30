// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/ecs/projectile_impact.h"
#include <limits>

static void CheckProjectileImpact()
{
    using Impact=YR::ECS::ProjectileImpact;
    using Path=Impact::Path;
    Check(Impact::Damage(256,17)==17 && Impact::Damage(0,INT_MIN)==0,
        "E8 neutral and zero multipliers");
    Check(Impact::Damage(384,11)==16 && Impact::Damage(384,-11)==-17,
        "E8 fixed point preserves arithmetic shift for negative values");
    Check(Impact::Damage(32768,131072)==16777216,"E8 wide prism product before shift");
    Check(Impact::Damage(INT_MIN,INT_MIN)==INT_MAX && Impact::Damage(INT_MAX,INT_MIN)==INT_MIN,
        "E8 signed saturation after shift");
    Check(Impact::OccupantDamage(-11,1.5,false,75)==-16,
        "E8 fractional garrison damage truncates toward zero");
    Check(Impact::OccupantDamage(INT_MIN,2.,false,75)==-INT_MAX &&
        Impact::OccupantDamage(INT_MAX,2.,false,75)==INT_MAX,
        "E8 symmetric garrison bounds");
    Check(Impact::OccupantDamage(-1,0.,true,75)==75 &&
        Impact::OccupantDamage(1,std::numeric_limits<double>::quiet_NaN(),false,75)==0,
        "E8 fatal hit takes current health and invalid multiplier yields zero");

    struct Host {
        bool attribute=true,notify=true,policy=true;
        int sequence=0, stop=0, reach=-1;
        bool occupied=false;
        bool Attribute() { sequence=sequence*10+1; return stop!=1; }
        bool Notify(int) { sequence=sequence*10+2; return stop!=2; }
        int DirectReach(int) { sequence=sequence*10+3; return reach; }
        bool Live() const { return stop!=3; }
        bool HitOccupant(int) { sequence=sequence*10+4; return occupied; }
    } host;
    Check(Impact::Select(host,10).path==Path::Area && host.sequence==1234,
        "E8 attribution and hit notification precede blast selection and occupant test");
    host={};
    host.occupied=true;
    Check(Impact::Select(host,10).path==Path::Occupant && host.sequence==1234,
        "E8 accepted occupant hit consumes the blast");
    host.sequence=0;
    host.reach=0;
    const auto direct=Impact::Select(host,-1);
    Check(direct.path==Path::Direct && direct.reach==0 && host.sequence==123,
        "E8 zero reach still selects direct without trench RNG");
    host.sequence=0;
    host.reach=37;
    Check(Impact::Select(host,15).reach==37 && host.sequence==123,
        "E8 direct reach forwarded to target check");
    host.sequence=0;
    Check(Impact::Select(host,0).path==Path::Occupant && host.sequence==124,
        "E8 zero damage bypasses direct policy but retains garrison behavior");
    host={false,false,false};
    Check(Impact::Select(host,10).path==Path::Area && host.sequence==4,
        "E8 disabled extension stages skip all policy and observer calls");
    host={};
    host.stop=1;
    Check(Impact::Select(host,1).path==Path::Interrupted && host.sequence==1,
        "E8 retired during attribution suppresses hit notification");
    host.sequence=0;
    host.stop=2;
    Check(Impact::Select(host,1).path==Path::Interrupted && host.sequence==12,
        "E8 retired during notification suppresses blast policy");
    host.sequence=0;
    host.stop=3;
    host.reach=40;
    Check(Impact::Select(host,1).path==Path::Interrupted && host.sequence==123,
        "E8 retired during policy suppresses even a selected direct hit");

    struct Body {
        unsigned generation=1;
        bool IsActive=true,IsDown=true,IsInLimbo=false;
        int Strength=100;
    } receiver,firer;
    struct Identity {
        unsigned generation;
        explicit Identity(const Body* body) : generation(body ? body->generation : 0) {}
        bool Matches(const Body* body) const { return body->generation==generation; }
    };
    auto* source=&firer;
    const YR::ECS::ImpactParticipants<Identity> pair(&receiver,source);
    firer.IsInLimbo=true;
    Check(pair.Refresh(&receiver,source) && source==&firer,"E8 valid transported firer remains attributable");
    ++firer.generation;
    Check(pair.Refresh(&receiver,source) && !source,"E8 recycled source clears firer without losing victim");
    receiver.IsDown=false;
    Check(!pair.Refresh(&receiver,source),"E8 withdrawn receiver cannot receive second hit");
    receiver.IsDown=true;
    receiver.IsInLimbo=true;
    Check(!pair.Refresh(&receiver,source),"E8 suspended receiver stops direct damage");
    receiver.IsInLimbo=false;
    receiver.Strength=0;
    Check(!pair.Refresh(&receiver,source),"E8 lethal nested damage stops outer hit");
    receiver.Strength=100;
    ++receiver.generation;
    Check(!pair.Refresh(&receiver,source),"E8 new object in victim slot never inherits impact");

    using Direction=YR::ECS::ImpactDirection;
    const Coord start(100,150,0),end(115,140,0);
    const TVelocity3D<double> velocity(1.25,2.75,0.);
    const auto ray=Direction::Read(true,start,end,velocity);
    const auto flight=Direction::Read(false,start,end,velocity);
    Check(ray.x==15. && ray.y==-10. && flight.x==1.25 && flight.y==2.75,
        "E8 invisible rounds use aim delta and moving rounds use incoming velocity");
    Check(Direction::Contact(Coord(1,1,0),Coord(245,245,0)) &&
        Direction::Contact(Coord(255,128,0),Coord(319,128,0)) &&
        !Direction::Contact(Coord(255,128,0),Coord(325,128,0)),
        "E8 kinetic contact requires same cell or near boundary");
}
