// SPDX-License-Identifier: GPL-3.0-or-later
RunCase([&] {
    namespace F=GameExtensions::FactoryOverlay;
    const auto prefix=std::getenv("YR_B1_TEST_PREFIX");
    const bool full=!prefix || !*prefix;
    UnitTypeClass model("P6_METER");
    model.MaxStrength=100;
    Actor subject;
    subject.Class=&model;
    subject.House=&player;
    subject.IsActive=true;
    subject.IsInLimbo=false;
    subject.Strength=100;
    F::ExtraBars bars;
    const int tick=Frame;
    const auto rng=Scen->RandomNumber.Diagnostic_State_Hash();
    F::Configure(&shieldConfig);
    CHECK(F::HasExtras()==full);
    subject.IronCurtain(100,&player,true);
    Frame=tick+50;
    CHECK(F::Extra(subject,bars)==int(full));
    if (full) {
        CHECK(bars.rows[0].frame==YR_PROGRESS_UNIT_FORCE && bars.rows[0].filled[0]==9);
        subject.ForceShielded=false;
        CHECK(F::Extra(subject,bars)==1 && bars.rows[0].frame==YR_PROGRESS_UNIT_IRON);
        TemporalClass beam(&subject);
        beam.Target=&subject;
        beam.WarpRemaining=250;
        subject.TemporalTargetingMe=&beam;
        CHECK(F::Extra(subject,bars)==2 && bars.rows[1].frame==YR_PROGRESS_UNIT_TEMPORAL &&
            bars.rows[1].filled[0]==5);
        beam.Target=nullptr;
        CHECK(F::Extra(subject,bars)==1);
        subject.TemporalTargetingMe=nullptr;
        subject.IsInLimbo=true;
        CHECK(!F::Extra(subject,bars));
        subject.IsInLimbo=false;
        probe->pulse(6128,0,nullptr);
        F::Configure(&shieldConfig);
        CHECK(!F::Extra(subject,bars));
        subject.ForceShielded=true;
        CHECK(!F::Extra(subject,bars));
        probe->pulse(0,0,nullptr);
        F::Configure(&shieldConfig);
        Frame=tick+100;
        CHECK(!F::Extra(subject,bars));
    }
    Frame=tick;
    F::Configure(nullptr);
    CHECK(!F::HasExtras() && !F::Extra(subject,bars));
    CHECK(rng==Scen->RandomNumber.Diagnostic_State_Hash());
    std::puts("P6 X128 timer plans, expiry, malformed styles and reset OK");
});
