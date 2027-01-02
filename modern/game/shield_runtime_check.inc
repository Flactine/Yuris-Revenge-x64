// SPDX-License-Identifier: GPL-3.0-or-later
// Live host with the loaded P provider. Do not inject profile handles or
// synthetic deadlines into this test. Only incoming hits and AI advance HP.
{
    const int savedFrame=Frame;
    auto checkSupply=[&] {
        auto client=std::make_unique<UnitTypeClass>("P6_TIMER_D");
        client->MaxStrength=100;
        ConfigureRuleType(view,*client);
        ConfigureRuleType(view,grinder);
        {
            // ShieldClass::EnabledByCheck consults the live building state.
            // Run the consumer first on both power edges, with no building
            // AI or index synchronization between the outage and the check.
            const auto blackout=owner.PowerBlackoutTimer;
            const bool recalc=owner.RecalcPower,needsPower=grinder.PoweredSpecial;
            const bool enabled=site.IsOn,active=site.IsActive,limbo=site.IsInLimbo;
            const auto mission=site.CurrentMission;
            const int health=site.Strength;
            grinder.PoweredSpecial=true;
            site.IsOn=site.IsActive=true;
            site.IsInLimbo=false;
            site.CurrentMission=MISSION_GUARD;
            site.Strength=100;
            owner.Buildings.Add(&site);
            auto& patient=shieldVisualVictim;
            patient.Class=client.get();
            patient.House=&owner;
            patient.Strength=100;
            patient.IsInLimbo=false;
            SeedScenarioObservations();
            Shield::Tick(patient);
            const bool started=site.IsPowerOnline() && patient.ShieldData.HP==60 &&
                patient.ShieldDeadline()==Frame+90;
            Frame+=90;
            owner.CreatePowerOutage(2);
            const bool offline=!site.IsPowerOnline();
            Shield::Tick(patient);
            const int during=patient.ShieldData.HP;
            const auto& timer=patient.ShieldData.Timers.SelfHealing;
            const bool paused=!patient.ShieldData.IsSelfHealingEnabled && timer.StartTime==-1 &&
                !timer.TimeLeft && !patient.ShieldDeadline();
            Frame+=2;
            Shield::Tick(patient);
            const bool restored=site.IsPowerOnline() && patient.ShieldData.IsSelfHealingEnabled &&
                patient.ShieldData.HP==70 && patient.ShieldDeadline()==Frame+90;
            std::printf("SHIELD_LIFE outage started/offline/hp/paused/restored=%d/%d/%d/%d/%d expected=1/1/60/1/1\n",
                int(started),int(offline),during,int(paused),int(restored));
            lifeResult("outage",started && offline && during==60 && paused && restored);
            if (std::getenv("YR_P6_SHIELD_PERF")) {
                // The only configured provider is P6_RECYCLE. Removing it
                // must leave no supply. Fixed Frame keeps the next heal due
                // in 90 frames across every pause/resume and timing pass.
                using BenchClock=std::chrono::steady_clock;
                constexpr int calls=100000,pairs=5000;
                const auto power=owner.PowerBlackoutTimer;
                const bool dirty=owner.RecalcPower;
                const auto ready=[&](bool on) {
                    return patient.ShieldData.HP==70 && bool(patient.ShieldData.IsSelfHealingEnabled)==on &&
                        timer.GetTimeLeft()==90 && patient.ShieldDeadline()==(on ? Frame+90 : 0);
                };
                Verify(restored && ready(true),"EnabledBy benchmark begins after genuine power recovery");
                BuildingIndex::Remove(&site);
                Verify(Shield::Tick(patient) && ready(false),"removing the only provider disables healing");
                BuildingIndex::Synchronize(&site);
                const auto ticks=[&](bool on) {
                    Verify(site.IsPowerOnline()==on && Shield::Tick(patient) && ready(on),
                        "EnabledBy power transition takes effect before timing");
                    const auto begin=BenchClock::now();
                    for (int i=0;i<calls;++i) Shield::Tick(patient);
                    const auto end=BenchClock::now();
                    Verify(ready(on),"EnabledBy timed ticks preserve the recovery interval");
                    return std::chrono::duration<double,std::nano>(end-begin).count();
                };
                for (int pass=0;pass<5;++pass) {
                    const double online=ticks(true);
                    owner.CreatePowerOutage(2);
                    const double blackoutNs=ticks(false);
                    owner.PowerBlackoutTimer=power;
                    owner.RecalcPower=dirty;
                    const auto begin=BenchClock::now();
                    for (int i=0;i<pairs;++i) {
                        BuildingIndex::Remove(&site);
                        BuildingIndex::Synchronize(&site);
                    }
                    const auto end=BenchClock::now();
                    const double upkeep=std::chrono::duration<double,std::nano>(end-begin).count();
                    Verify(Shield::Tick(patient) && ready(true),"re-added provider resumes the same timer");
                    // Includes allocator time inside the real index pair.
                    // No separate heap byte/allocation counts or object creation.
                    std::printf("SHIELD_ENABLED_BY_PERF pass=%d candidates=1 ticks_per_state=%d pairs=%d "
                        "online_tick_ns=%.2f all_off_tick_ns=%.2f remove_add_ns=%.2f total_ms=%.3f\n",
                        pass,calls,pairs,online/calls,blackoutNs/calls,upkeep/pairs,
                        (online+blackoutNs+upkeep)/1e6);
                }
            }
            owner.Buildings.Delete(&site);
            BuildingIndex::Remove(&site);
            site.IsOn=enabled;
            site.IsActive=active;
            site.IsInLimbo=limbo;
            site.CurrentMission=mission;
            site.Strength=health;
            grinder.PoweredSpecial=needsPower;
            owner.PowerBlackoutTimer=blackout;
            owner.RecalcPower=recalc;
            patient.IsInLimbo=true;
            patient.Class=nullptr;
            patient.House=nullptr;
            patient.ShieldProfile=0;
            patient.ShieldData.Initialize();
            Frame-=92;
        }
        consumer.Class=client.get();
        consumer.House=&owner;
        consumer.IsInLimbo=false;
        consumer.Strength=100;
        consumer.IsActive=true;
        supply.IsActive=true;
        supply.IsInLimbo=false;
        supply.Class=&grinder;
        supply.House=&owner;
        supply.Strength=100;
        Verify(Shield::WatchBuilding(grinder.HeapID),"preplaced provider type registered");
        SeedScenarioObservations();
        Shield::Tick(consumer);
        Verify(consumer.ShieldData.HP==60 && consumer.ShieldDeadline()==Frame+90,
            "preplaced provider enables first AI before building tick");
        supply.online=false;
        BuildingIndex::Synchronize(&supply);
        ++Frame;
        Shield::Tick(consumer);
        Verify(!consumer.ShieldData.IsSelfHealingEnabled && !consumer.ShieldDeadline(),
            "lost power disables self healing on the next tick");
        consumer.BeingWarpedOut=true;
        Shield::Temporal(consumer,true);
        int frozen=10;
        consumer.TechnoClass::Take_Damage(frozen,0,&normal,&actor,false,true,&owner);
        const bool paused=consumer.ShieldData.Temporal && consumer.ShieldData.HP==60 && consumer.Strength==100 &&
            consumer.ShieldData.Timers.SelfHealing_CombatRestart.GetTimeLeft()==25;
        consumer.BeingWarpedOut=false;
        Shield::Temporal(consumer,false);
        ++Frame;
        Shield::Tick(consumer);
        consumer.BeingWarpedOut=true;
        int incoming=10;
        consumer.TechnoClass::Take_Damage(incoming,0,&normal,&actor,false,true,&owner);
        std::printf("SHIELD_WARP frozenReset=%d hp=%d shield=%d damage=%d\n",
            int(paused),int(consumer.Strength),consumer.ShieldData.HP,incoming);
        Verify(paused && consumer.ShieldData.HP==50 && consumer.Strength==100,
            "temporal freeze restarts combat without absorption, ordinary warp still absorbs");
        consumer.BeingWarpedOut=false;
        int repairShield=-10;
        consumer.TechnoClass::Take_Damage(repairShield,0,&normal,&actor,false,true,&owner);
        Verify(consumer.ShieldData.HP==60,"passenger starts with sixty shield points");
        BuildingIndex::Remove(&supply);
        supply.IsInLimbo=true;
        supply.Class=nullptr;
        supply.House=nullptr;
        supply.online=true;
        consumer.IsInLimbo=true;
        int aboard=65;
        const auto result=consumer.TechnoClass::Take_Damage(aboard,0,&normal,&actor,false,true,&owner);
        std::printf("SHIELD_PASSENGER result=%d hp=%d shield=%d damage=%d\n",
            int(result),int(consumer.Strength),consumer.ShieldData.HP,aboard);
        Verify(!consumer.ShieldData.HP && consumer.Strength==95 && result!=RESULT_ALREADY_DESTROYED,
            "ordinary passenger hit applies five hull damage after breaking a sixty-point shield");
        WarheadTypeClass strip("P6_CLEAR");
        Shield::Warhead(view,strip.Name());
        TechnoClass* from=&actor;
        consumer.IsInLimbo=false;
        Shield::DetonationBreak(consumer,from,strip,0,0);
        Verify(!consumer.ShieldProfile,"passenger clears its dynamic state before the next map");
        consumer.ShieldOverride=0;
        consumer.IsInLimbo=true;
        consumer.Class=nullptr;
        consumer.House=nullptr;
        Frame=savedFrame;
    };
    auto a=std::make_unique<UnitTypeClass>("P6_TIMER_A");
    auto b=std::make_unique<UnitTypeClass>("P6_TIMER_B");
    auto bare=std::make_unique<UnitTypeClass>("P6_TIMER_OFF");
    auto c=std::make_unique<UnitTypeClass>("P6_TIMER_C");
    c->MaxStrength=100;
    ConfigureRuleType(view,*c);
    a->MaxStrength=b->MaxStrength=bare->MaxStrength=100;
    ConfigureRuleType(view,*a);
    ConfigureRuleType(view,*b);
    ConfigureRuleType(view,*bare);
    auto& unit=shieldRuntime;
    unit.Class=a.get();
    unit.House=&owner;
    unit.IsActive=true;
    unit.IsInLimbo=false;
    unit.Strength=100;
    WarheadTypeClass clock("P6_CLOCK"),clear("P6_CLEAR"),force("P6_RECEIPT");
    Shield::Warhead(view,clock.Name());
    Shield::Warhead(view,clear.Name());
    Shield::Warhead(view,force.Name());
    auto* cause=&actor;
    TechnoClass* shooter=cause;
    Shield::Tick(unit);
    // The surrounding matrix finalizes the full map later. Use the same
    // warhead binding entry as FinalizeRules, after the real vehicle pass.
    const auto* direction=Directional::Service();
    Verify(direction!=nullptr,"directional service is registered");
    direction->warhead(&view,shrink.Name());
    Verify(direction->directional(shrink.Name())!=0,"directional warhead is bound");
    Directional::Shot shot{};
    shot.incoming=unit.PrimaryFacing.Current().As_Int()&65535;
    Verify(Directional::Apply(&shot,unit,&shrink,40,0,false).amount==80 &&
        Directional::Apply(&shot,unit,&shrink,40,65,false).amount==40,
        "directional shield hit uses the vehicle type binding inside the contact radius");
    const int start=Frame;
    Verify(unit.ShieldData.HP==60 && unit.ShieldDeadline()==start+90 && Shield::Restore(unit),
        "shield runtime starts with partial capacity and a measured deadline");
    Shield::DetonationBreak(unit,shooter,clock,0,0);
    Verify(unit.ShieldData.SelfHealing_Warhead==double(10.f*.01f) && unit.ShieldData.SelfHealing_Rate_Warhead==90 &&
        unit.ShieldData.Timers.SelfHealing_WHModifier.GetTimeLeft()==150 && Shield::Restore(unit),
        "timed modifier resolves its original rule before conversion");
    Frame+=5;
    unit.Class=b.get();
    Shield::Convert(unit,unit,*a);
    Verify(unit.ShieldData.HP==120 && unit.ShieldDeadline()==start+90 && Shield::Restore(unit),
        "conversion preserves ratio and the live override interval");
    Frame=start+90;
    Shield::Tick(unit);
    Verify(unit.ShieldData.HP==140 && unit.ShieldDeadline()==start+180,
        "converted override keeps the original 10 percent on the new maximum");
    Frame=start+150;
    Shield::Tick(unit);
    Verify(!unit.ShieldData.Timers.SelfHealing_WHModifier.HasStarted() && unit.ShieldData.HP==190 && unit.ShieldDeadline()==start+195,
        "expiry keeps F90 StartTime and writes 15 left so F150 heals immediately");
    Frame+=5;
    unit.Deactivated=true;
    Shield::Tick(unit);
    Shield::Temporal(unit,true);
    Frame+=10;
    Shield::Temporal(unit,false);
    Verify(!unit.ShieldData.Online && !unit.ShieldDeadline() && unit.ShieldData.Timers.SelfHealing.TimeLeft==40,
        "temporal release cannot undo a power pause");
    ++Frame;
    unit.Deactivated=false;
    Shield::Tick(unit);
    Verify(unit.ShieldDeadline()==start+206 && unit.ShieldData.HP==190,
        "overlapping pauses preserve the 40 remaining frames exactly once");
    Frame=start+206;
    Shield::Tick(unit);
    Verify(unit.ShieldData.HP==200 && !unit.ShieldData.Timers.SelfHealing.HasStarted(),"overshooting max stops the timer");
    Verify(!Shield::DetonationBreak(unit,shooter,force,1,0) && unit.ShieldData.HP==200 &&
        !Shield::DetonationBreak(unit,shooter,force,0,0,nullptr,true) && unit.ShieldData.HP==200 &&
        Shield::DetonationBreak(unit,shooter,force,1,0,nullptr,true) && !unit.ShieldData.HP,
        "receipt-only shatter runs once on a nonzero contact");
    Shield::DetonationBreak(unit,shooter,clear,0,0);
    Verify(!unit.ShieldProfile && !unit.ShieldData.Timers.SelfHealing_WHModifier.HasStarted() && !unit.ShieldDeadline() && Shield::Restore(unit),
        "remove-all releases timers and profile");
    unit.Class=a.get();
    Shield::Convert(unit,unit,*b);
    Shield::Tick(unit);
    Verify(!unit.ShieldProfile && !unit.ShieldData.HP,"removed shield stays removed across in-place conversion");
    // A declared zero-strength shield occupies a slot. An unknown ID does not.
    WarheadTypeClass add("P6_ADD_B"),pairs("P6_PAIRS");
    Shield::Warhead(view,add.Name());
    Shield::Warhead(view,pairs.Name());
    Shield::DetonationBreak(unit,shooter,add,0,0);
    Verify(unit.ShieldData.HP==200,"restore a shield using the attach rule");
    Shield::DetonationBreak(unit,shooter,pairs,0,0);
    Verify(unit.ShieldData.HP==50,"second replacement selects A after filtering the unknown ID");
    Shield::DetonationBreak(unit,shooter,pairs,0,0);
    Verify(!unit.ShieldProfile && !unit.ShieldData.HP && unit.ShieldOverride==INT_MIN,
        "first replacement removes A without skipping the declared empty slot");
    WarheadTypeClass delay("P6_ADD_C"),timed("P6_KEEP_TIMER"),replace("P6_REPLACE");
    Shield::Warhead(view,delay.Name());
    Shield::Warhead(view,timed.Name());
    Shield::Warhead(view,replace.Name());
    Shield::DetonationBreak(unit,shooter,delay,0,0);
    int lethal=500;
    const int broken=Frame;
    Verify(unit.ShieldData.HP==100 && Shield::PrepareReceipt(unit) && Shield::Receive(unit,shooter,normal,lethal,0,&owner) && !unit.ShieldData.HP,
        "ordinary damage breaks a regenerating shield");
    bool accurate=true;
    for (int elapsed=1;elapsed<=150;++elapsed) {
        ++Frame;
        Shield::Tick(unit);
        const int expected=elapsed<45 ? 0 : elapsed<150 ? 50 : 60;
        accurate&=unit.ShieldData.HP==expected;
    }
    std::printf("SHIELD_CLOCK elapsed=%d hp=%d next=%d\n",Frame-broken,unit.ShieldData.HP,unit.ShieldDeadline()-broken);
    Shield::DetonationBreak(unit,shooter,timed,0,0);
    Shield::DetonationBreak(unit,shooter,force,1,0,nullptr,true);
    unit.Class=b.get();
    Shield::Convert(unit,unit,*a);
    Verify(!unit.ShieldData.HP && unit.ShieldData.Timers.Respawn_WHModifier.InProgress() && Shield::Restore(unit),
        "timed respawn and original type survive conversion");
    Shield::DetonationBreak(unit,shooter,replace,1,0);
    const bool preserved=!unit.ShieldData.HP && unit.ShieldData.Timers.Respawn_WHModifier.InProgress();
    std::printf("SHIELD_REPLACE timed-respawn hp=%d preserved=%d\n",unit.ShieldData.HP,int(preserved));
    Shield::DetonationBreak(unit,shooter,clear,0,0);
    Shield::DetonationBreak(unit,shooter,add,0,0);
    Shield::DetonationBreak(unit,shooter,timed,0,0);
    Shield::DetonationBreak(unit,shooter,force,1,0,nullptr,true);
    unit.Class=c.get();
    Shield::Convert(unit,unit,*b);
    YR_BShieldV1 afterConversion{sizeof(afterConversion)};
    Verify(Shield::Inspect(unit,nullptr,afterConversion) && !std::strcmp(afterConversion.name,"P6_DELAY") &&
        !unit.ShieldData.HP && unit.ShieldData.Timers.Respawn_WHModifier.InProgress(),
        "zero override is active on the regenerating destination");
    Shield::DetonationBreak(unit,shooter,replace,1,0);
    std::printf("SHIELD_REPLACE timed-zero hp=%d\n",unit.ShieldData.HP);
    Verify(accurate,"F45 respawn, F60 end of healing delay, F150 exact first healing");
    Verify(preserved,"a live inherited respawn excludes ReplaceNonRespawning");
    Verify(unit.ShieldData.HP==50 && !unit.ShieldData.Timers.Respawn_WHModifier.InProgress(),
        "a zero inherited respawn allows replacement on a regenerating destination");
    Shield::DetonationBreak(unit,shooter,clear,0,0);
    unit.Class=bare.get();
    Shield::Convert(unit,unit,*c);
    // WarheadType/Detonate.cpp:552-559, inherited replacements start the
    // new primary timer, both when damaged and when already broken.
    WarheadTypeClass inherit("P6_INHERIT");
    Shield::Warhead(view,inherit.Name());
    Shield::DetonationBreak(unit,shooter,add,0,0);
    int half=100;
    Verify(Shield::PrepareReceipt(unit) && Shield::Receive(unit,shooter,normal,half,0,&owner) &&
        unit.ShieldData.HP==100,"replace fixture begins with a genuinely damaged shield");
    Shield::DetonationBreak(unit,shooter,inherit,0,0);
    Shield::Tick(unit);
    Verify(unit.ShieldData.HP==50 && unit.ShieldDeadline()==Frame+90,
        "inherited half shield waits a full interval after ReplaceOnly");
    Shield::Warhead(view,repairReceipt.Name());
    int repair=-20;
    Verify(Shield::PrepareReceipt(unit) && Shield::Receive(unit,shooter,repairReceipt,repair,0,&owner) &&
        repair==-20 && unit.ShieldData.HP==50,"negative pass result leaves the incoming repair untouched");
    int reverse=10;
    unit.TechnoClass::Take_Damage(reverse,0,&negativeHealth,shooter,false,true,&owner);
    Verify(unit.ShieldData.HP==60 && unit.Strength==100,
        "target health factor minus two reverses a ten-point hit at full hull");
    int rookie=10,forced=10,elite=10;
    unit.TechnoClass::Take_Damage(rookie,0,&rankGate,shooter,false,true,&owner);
    unit.TechnoClass::Take_Damage(forced,0,&rankGate,shooter,true,true,&owner);
    Verify(!rookie && !forced && unit.ShieldData.HP==60 && unit.Strength==100,
        "elite-only warhead excludes rookie on normal and forced receipt before shield combat");
    unit.Veterancy.Set_Elite(true);
    unit.TechnoClass::Take_Damage(elite,0,&rankGate,shooter,false,true,&owner);
    Verify(unit.ShieldData.HP==50 && unit.Strength==100,"elite recipient takes ten shield damage");
    unit.Veterancy.Set_Rookie(true);
    int remainderRepair=-50,damageHull=25;
    unit.TechnoClass::Take_Damage(remainderRepair,0,&normal,shooter,false,true,&owner);
    unit.TechnoClass::Take_Damage(damageHull,0,&normal,shooter,true,true,&owner);
    Verify(unit.ShieldData.HP==100 && unit.Strength==75,"full shield over a damaged hull");
    // Detonate.cpp:552 uses two binary64 operations, not an integer
    // fraction. 29/100 * 200 under round-to-nearest truncates to 57.
    WarheadTypeClass toB("P6_TO_B");
    Shield::Warhead(view,toB.Name());
    auto inheritPoints=[&](int points,int expected) {
        int amount=100-points;
        Verify(Shield::PrepareReceipt(unit) && Shield::Receive(unit,shooter,normal,amount,0,&owner) &&
            unit.ShieldData.HP==points,"inherit from measured partial shield");
        const unsigned saved=_mm_getcsr();
        _mm_setcsr((saved&~_MM_ROUND_MASK)|_MM_ROUND_TOWARD_ZERO);
        Shield::DetonationBreak(unit,shooter,toB,1,0);
        const bool restored=(_mm_getcsr()&_MM_ROUND_MASK)==_MM_ROUND_TOWARD_ZERO;
        _mm_setcsr(saved);
        std::printf("SHIELD_RATIO from=%d expected=%d actual=%d restored=%d\n",
            points,expected,unit.ShieldData.HP,int(restored));
        Verify(restored && unit.ShieldData.HP==expected,"inherit Mix binary64 ratio and restore host rounding");
        Shield::DetonationBreak(unit,shooter,clear,0,0);
        Shield::DetonationBreak(unit,shooter,add,0,0);
        Shield::DetonationBreak(unit,shooter,inherit,0,0);
        Verify(unit.ShieldData.HP==100 && unit.Strength==75,"next exchange starts from a full A shield");
    };
    inheritPoints(20,40);
    inheritPoints(29,57);
    inheritPoints(1,2);
    inheritPoints(30,60);
    int inverted=10;
    unit.TechnoClass::Take_Damage(inverted,0,&negativeHealth,shooter,false,true,&owner);
    std::printf("SHIELD_REVERSE hull=%d shield=%d receipt=%d\n",int(unit.Strength),unit.ShieldData.HP,inverted);
    Verify(unit.ShieldData.HP==100 && unit.Strength==80,
        "full shield passes a health-reversed minus five through to the hull");
    // Foot sees the positive original amount. Only after the hit policy
    // has run does ShieldClass::ReceiveDamage see a repair (Mix:177-189).
    int scratch=5;
    unit.TechnoClass::Take_Damage(scratch,0,&normal,shooter,true,true,&owner);
    Verify(unit.Strength==75 && unit.ShieldData.HP==100,"infected repair starts from the same hull and shield");
    {
        ParasiteClass link(&leech);
        leech.Class=a.get();
        leech.House=&owner;
        leech.IsInLimbo=true;
        leech.IsActive=true;
        leech.Strength=100;
        leech.exits=0;
        leech.ParasiteImUsing=&link;
        link.Victim=&unit;
        unit.ParasiteEatingMe=&leech;
        int heal=10;
        unit.FootClass::Take_Damage(heal,0,&negativeHealth,nullptr,false,true,&owner);
        std::printf("SHIELD_PARASITE hull=%d shield=%d exits=%d remaining=%d\n",
            int(unit.Strength),unit.ShieldData.HP,leech.exits,int(link.SuppressionTimer));
        Verify(unit.Strength==80 && unit.ShieldData.HP==100 && leech.exits==1 &&
            !unit.ParasiteEatingMe && !link.Victim && link.SuppressionTimer==50,
            "health-reversed repair expels parasite exactly once before full shield passes repair");
        leech.ParasiteImUsing=nullptr;
        leech.Class=nullptr;
        leech.House=nullptr;
    }
    {
        // Hooks.cpp:112-129 calls AI_Temporal from the target's temporal
        // AI. Firing immediately after F89 must not freeze the last frame.
        auto& target=shieldVisualVictim;
        const auto savedType=third.Class;
        const auto slot=third.CurrentWeaponNumber;
        const bool warpable=a->Warpable;
        auto caster=std::make_unique<UnitTypeClass>("P6_WARP_OWNER");
        WarheadTypeClass fieldWH("P6_WARP_WH");
        WeaponTypeClass fieldGun("P6_WARP_GUN");
        fieldWH.Temporal=true;
        fieldGun.WarheadPtr=&fieldWH;
        fieldGun.Attack=1;
        caster->Weapons[0].Weapon=&fieldGun;
        caster->WeaponCount=1;
        third.Class=caster.get();
        third.CurrentWeaponNumber=0;
        TemporalClass field(&third);
        third.TemporalImUsing=&field;
        a->Warpable=true;
        target.Class=a.get();
        target.House=&owner;
        target.IsInLimbo=false;
        target.Strength=100;
        const int begin=Frame;
        Shield::Tick(target);
        Frame+=89;
        Shield::Tick(target);
        const auto& timer=target.ShieldData.Timers.SelfHealing;
        const bool started=target.ShieldData.HP==60 && target.ShieldDeadline()==begin+90;
        field.Fire(&target);
        const bool linked=target.TemporalTargetingMe==&field && field.Target==&target && target.BeingWarpedOut;
        const bool early=target.ShieldData.Temporal;
        const bool running=timer.IsTicking() && timer.GetTimeLeft()==1;
        const int remaining=field.WarpRemaining;
        ++Frame;
        if (linked) target.UnitClass::AI();
        const int left=timer.GetTimeLeft();
        const bool frozen=target.ShieldData.Temporal && timer.StartTime==-1 &&
            target.ShieldData.HP==60 && field.WarpRemaining==remaining-1;
        field.LetGo();
        ++Frame;
        Shield::Tick(target);
        std::printf("SHIELD_LIFE temporal linked/early/running/frozen/left/hp=%d/%d/%d/%d/%d/%d expected=1/0/1/1/0/70\n",
            int(linked),int(early),int(running),int(frozen),left,target.ShieldData.HP);
        lifeResult("temporal",started && linked && !early && running && frozen && !left &&
            !target.TemporalTargetingMe && !target.BeingWarpedOut && !target.ShieldData.Temporal &&
            target.ShieldData.HP==70 && target.ShieldDeadline()==Frame+90);
        target.IsInLimbo=true;
        target.Class=nullptr;
        target.House=nullptr;
        target.ShieldProfile=0;
        target.ShieldData.Initialize();
        third.TemporalImUsing=nullptr;
        third.Class=savedType;
        third.CurrentWeaponNumber=slot;
        a->Warpable=warpable;
        Frame=begin;
    }
    checkSupply();
    Shield::DetonationBreak(unit,shooter,clear,0,0);
    // Each matrix row is an independent session. Restore the fixture to
    // its pre-session state after verifying that the previous removal holds.
    unit.ShieldOverride=0;
    unit.IsInLimbo=true;
    unit.Class=nullptr;
    unit.House=nullptr;
    Frame=savedFrame;
}
