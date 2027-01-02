// SPDX-License-Identifier: GPL-3.0-or-later
// Phobos-Recya 314a8b2 with YRpp-Mix 240f599. Exercise the actual projectile,
// damage and AE callbacks. Report all four groups before asserting the result.
{
    const auto savedRandom=Scen->RandomNumber;
    const bool oldInvisible=shotType.IsInvisible;
    bool receipts=true;
    const auto fire=[&](WarheadTypeClass& wh,HouseClass& firing,bool instant,
                        int dx,int dy,int facing,int expected) {
        Actor target(*guard,*owner),attacker(type,firing);
        place(target,0);place(attacker,1);
        target.PrimaryFacing.Set(DirType(facing));
        G::Shield::Tick(target);
        CHECK(target.ShieldData.HP==100);
        shotType.IsInvisible=instant;
        // Only suppress graphics and heap disposal of this stack projectile.
        // The target has the normal UnitClass damage entry and full defenses.
        struct Shot final:BulletClass {
            bool Mark(MarkType) override {return true;}
            void Delete_Me() override {IsActive=false;IsInLimbo=true;}
        } round;
        round.Construct(&shotType,&target,&attacker,10,&wh,20,false);
        round.IsActive=true;
        round.PositionCoord=round.TargetCoords=target.PositionCoord;
        round.SourceCoords=round.TargetCoords-Coord(dx*256,dy*256,0);
        round.Velocity.X=instant ? 0. : dx*20.;
        round.Velocity.Y=instant ? 0. : dy*20.;
        round.Velocity.Z=0.;
        round.Detonate(round.PositionCoord);
        const auto& clocks=target.ShieldData.Timers;
        const int heal=clocks.SelfHealing_CombatRestart.GetTimeLeft();
        const int respawn=clocks.Respawn_CombatRestart.GetTimeLeft();
        const int hp=target.ShieldData.HP;
        ++Frame;
        G::Shield::Tick(target);
        const int nextHeal=clocks.SelfHealing_CombatRestart.GetTimeLeft();
        const int nextRespawn=clocks.Respawn_CombatRestart.GetTimeLeft();
        std::printf("shield shot %s ally=%d instant=%d delta=(%d,%d) facing=%d shield=%d/%d hull=%d clocks=%d,%d -> %d,%d\n",
            wh.Name(),&firing==ally.get(),instant,dx,dy,facing,hp,expected,target.Strength,heal,respawn,nextHeal,nextRespawn);
        receipts&=hp==expected && target.ShieldData.HP==expected && target.Strength==800 &&
            heal==13 && respawn==17 && nextHeal==12 && nextRespawn==16;
        detach(target,attacker);
    };
    // Bullet/Hooks.DetonateLogics.cpp:87-117 takes velocity for a moving shot
    // but source minus target for an invisible one. ReceiveDamage.cpp:92-105
    // uses the absolute 16-bit difference, including its asymmetric wrap.
    fire(bearing,*enemy,false, 1,0,49152,80);
    fire(bearing,*enemy,true, -1,0,49152,80);
    fire(bearing,*enemy,false,-1,0,49152,90);
    fire(bearing,*enemy,true,  1,0,49152,90);
    fire(bearing,*enemy,false,0,-1,53248,70); // 49152 + 0.25 * 16384 is side.
    fire(bearing,*enemy,false,0,-1,53249,90);
    // Mix Hooks.DetonateLogics.cpp:91-115 excludes Engrave and Tracing
    // even with velocity. Repeat the side shot with their nonphysical flags.
    const auto oldFlags=shotType.TrajectoryFlags;
    shotType.TrajectoryFlags=YR_SHOT_CUSTOM;
    std::puts("shield virtual trajectory (custom, nonphysical)");
    fire(bearing,*enemy,false,0,-1,53248,90);
    shotType.TrajectoryFlags=oldFlags;
    // ShieldClass.cpp:204-244 clamps outside CanTargetHouse. Even a fully
    // blocked positive receipt starts both clocks (ReceiveDamage.cpp:190-216).
    fire(allied,*ally,false,1,0,49152,97);
    fire(bearing,*ally,false,1,0,49152,100);
    shotType.IsInvisible=oldInvisible;

    // Techno/Hooks.cpp:770-817,868-881. Each restricted armor query rolls
    // before the allow-list, even at chance 1. Only the hull starts delay.
    for (const bool allowed:{true,false}) {
        Actor target(*guard,*owner),attacker(type,*enemy);
        place(target,0);place(attacker,1);
        G::Shield::Tick(target);CHECK(target.ShieldData.HP==100);
        const auto* effect=allowed ? "AEC_ARMOR_STACK" : "AEC_ARMOR";
        CHECK(G::ApplyPhobosEffect(target,effect));
        const auto initial=IdentityLayer(target);
        CHECK(initial.serial && !initial.base.remaining);
        Random2Class oracle(123);
        (void)oracle(1,INT_MAX);
        const auto one=oracle.Diagnostic_State_Hash();
        (void)oracle(1,INT_MAX);
        const auto two=oracle.Diagnostic_State_Hash();
        Scen->RandomNumber=Random2Class(123);
        const int loss=Hit(target,attacker,partial,40);
        const auto actual=Scen->RandomNumber.Diagnostic_State_Hash();
        const auto after=IdentityLayer(target);
        std::printf("shield partial %s shield=%d loss=%d delay=%d rng=%llx one=%llx two=%llx\n",
            effect,target.ShieldData.HP,loss,after.base.remaining,actual,one,two);
        receipts&=target.ShieldData.HP==(allowed ? 80 : 60) && loss==(allowed ? 10 : 20) &&
            after.serial==initial.serial && after.base.remaining==(allowed ? 5 : 0) && actual==two;
        detach(target,attacker);
    }
    // Techno/Hooks.ReceiveDamage.cpp:617-625 -> 52-58 and WarheadType/
    // Detonate.cpp:286-318,630-638. A direct reflection changes ownership
    // before CanTargetHouse, so the returned seven points cannot hit the shield.
    {
        Actor holder(type,*enemy),attacker(*guard,*owner);
        place(holder,0);place(attacker,1);
        attacker.LastAdjacencyCell=cells[1].CellID;
        attacker.CurrentMission=MISSION_GUARD;
        owner->Tracking_Add(&attacker);owner->Tracking_Active_Add(&attacker,false);
        G::Shield::Tick(attacker);CHECK(attacker.ShieldData.HP==100);
        CHECK(G::ApplyPhobosEffect(holder,"AEC_REFLECT_CHANGE"));
        const int loss=Hit(holder,attacker,good,20);
        std::printf("shield direct reflection loss=%d captured=%d hull=%d shield=%d\n",
            loss,attacker.House==enemy.get(),attacker.Strength,attacker.ShieldData.HP);
        receipts&=loss==20 && attacker.House==enemy.get() && attacker.Strength==800 && attacker.ShieldData.HP==100;
        attacker.House->Tracking_Active_Remove(&attacker,false);attacker.House->Tracking_Remove(&attacker);
        detach(holder,attacker);
    }
    Scen->RandomNumber=savedRandom;
    CHECK(receipts);
}
