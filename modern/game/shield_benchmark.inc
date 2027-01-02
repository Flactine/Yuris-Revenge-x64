// SPDX-License-Identifier: GPL-3.0-or-later
// Optional release measurement with the loaded DLLs and a live carrier.
// No timer advances, synthetic health writes or damage callbacks in this loop.
if (std::getenv("YR_P6_SHIELD_PERF")) {
    using BenchClock=std::chrono::steady_clock;
    constexpr int calls=100000;
    const int savedHP=victim.ShieldData.HP,savedDue=victim.ShieldDeadline();
    for (int pass=0;pass<5;++pass) {
        int hits=0,armor=-1;
        const auto begin=BenchClock::now();
        for (int i=0;i<calls;++i) Shield::Tick(victim);
        const auto middle=BenchClock::now();
        for (int i=0;i<calls;++i)
            hits+=Shield::TargetArmor(victim,normal,armor);
        const auto end=BenchClock::now();
        Verify(hits==calls && armor==int(Armor_From_Name("heavy")) && savedHP==100 &&
            victim.ShieldData.HP==savedHP && victim.ShieldDeadline()==savedDue,
            "shield steady-state benchmark exercised armor and tick without mutation");
        std::printf("SHIELD_PERF iteration=%d calls=%d tick_ns=%.2f armor_ns=%.2f techno_bytes=%zu\n",
            pass,calls,std::chrono::duration<double,std::nano>(middle-begin).count()/calls,
            std::chrono::duration<double,std::nano>(end-middle).count()/calls,sizeof(TechnoClass));
    }
}
