// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/ecs/area_delivery.h"

static void CheckAreaDelivery()
{
    using YR::ECS::AreaDelivery;
    using YR::ECS::AreaPresence;
    struct Target {
        int order=0, stop=0;
        bool changed=true, destroyed=false;
        void Record(int n) { order=order*10+n; }
        void Timing() { Record(1); }
        bool Fracture() { Record(2); return changed; }
        bool Trigger() { Record(3); return changed; }
        bool Release() { Record(4); return changed; }
        bool Ammo() { Record(5); return changed; }
        bool Emp() { Record(6); return destroyed; }
        bool Damage() { Record(7); return destroyed; }
        void Curtain() { Record(8); }
        bool Refresh() const { return order%10!=stop; }
    } target;
    const AreaDelivery all{true,true,true,true,true,true,false,true};
    const AreaDelivery plain{false,false,false,false,false,false,false,true};
    Check(all.NeedsPulse() && !plain.NeedsPulse(),"E8 ordinary damage without callbacks needs no pulse bucket");
    Check(all.Commit(target,true,true,true,true) && target.order==12345678,
        "E8 timing, fracture, triggers, release, ammo, EMP and damage precede curtain");
    target={};
    Check(all.Commit(target,false,true,true,true) && target.order==78,
        "E8 final footprint receives damage and curtain without repeated pulses");
    target={};
    Check(all.Commit(target,false,true,true,false) && target.order==7,
        "E8 intermediate footprint only applies damage");
    target={};
    Check(all.Commit(target,true,false,true,true) && target.order==68,
        "E8 native sphere can deliver EMP and curtain to shape-excluded units");
    target={};
    Check(all.Commit(target,true,true,false,false) && target.order==123457,
        "E8 projected-only hit excludes native EMP and curtain");
    target={};
    auto shield=all;
    shield.onlyBreak=true;
    Check(shield.Commit(target,true,true,true,true) && target.order==2,
        "E8 shield-only plan suppresses other callbacks and damage");
    target={};
    target.changed=false;
    Check(!shield.Commit(target,true,true,true,true) && target.order==2,
        "E8 unsuccessful shield-only attempt reports no effect");
    target={};
    target.stop=2;
    Check(all.Commit(target,true,true,true,true) && target.order==12,
        "E8 removal by break weapon stops subsequent callbacks");
    target={};
    target.stop=3;
    Check(all.Commit(target,true,true,true,true) && target.order==123,
        "E8 lethal critical action consumes the outer hit");
    target={};
    target.stop=4;
    Check(all.Commit(target,true,true,true,true) && target.order==1234,
        "E8 release that detaches the target suppresses ammo and damage");
    target={};
    target.stop=6;
    Check(all.Commit(target,true,true,true,true) && target.order==123456,
        "E8 retired EMP target receives no later damage");
    target={};
    target.stop=7;
    Check(plain.Commit(target,false,true,true,true) && target.order==7,
        "E8 withdrawn target cannot gain curtain after damage");
    target={};
    target.destroyed=true;
    Check(plain.Commit(target,false,true,true,true) && target.order==7,
        "E8 destroyed target cannot gain curtain");
    target={};
    auto curtain=plain;
    curtain.damage=false;
    Check(curtain.Commit(target,false,true,true,true) && target.order==8,
        "E8 curtain remains independent of AllowZeroDamage");

    struct Cargo {
        int LiftedUnit=-1;
        bool IsActive=true, IsDown=true, IsInLimbo=false;
        int Strength=30;
        bool Class=true;
        const Cargo* Transporter=nullptr;
        int Fetch_ID() const { return 10; }
    } cargo,carrier,other;
    carrier.LiftedUnit=10;
    cargo.Transporter=&carrier;
    cargo.IsInLimbo=true;
    const auto allowed=[](const Cargo&) { return true; };
    Check(AreaPresence::Suspended(cargo,carrier,allowed),
        "E8 externally suspended cargo is eligible even in limbo");
    Check(!AreaPresence::Suspended(cargo,carrier,[](const Cargo&) {return false;}),
        "E8 ordinary internal passenger excluded");
    carrier.LiftedUnit=11;
    Check(!AreaPresence::Suspended(cargo,carrier,allowed),"E8 changed cargo invalidates queued entry");
    carrier.LiftedUnit=10;
    cargo.Transporter=&other;
    Check(!AreaPresence::Suspended(cargo,carrier,allowed),"E8 transferred cargo cannot receive former carrier hit");
    cargo.Transporter=&carrier;
    carrier.IsDown=false;
    Check(!AreaPresence::Suspended(cargo,carrier,allowed),"E8 removed carrier invalidates suspended cargo");
    carrier.IsDown=true;
    cargo.IsInLimbo=false;
    Check(!AreaPresence::Suspended(cargo,carrier,allowed),"E8 dropped cargo no longer uses sling position");

    const Coord origin(800,800,200);
    const Coord at=origin+Coord(3,4,12);
    Check(AreaPresence::DepthDistance(origin,at,13.,false)==13 &&
        AreaPresence::DepthDistance(origin,at,12.99,false)==-1,
        "E8 underground spherical boundary checked before truncation");
    Check(AreaPresence::DepthDistance(origin,at,5.,true)==5 &&
        AreaPresence::DepthDistance(origin,at,4.99,true)==-1,
        "E8 cylindrical underground distance ignores height");
}
