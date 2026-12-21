// SPDX-License-Identifier: GPL-3.0-or-later
// Included in ecs_check's test namespace. Use actual particles and the
// scenario RNG. Only the owning system would delete the expired particles.
using RailList = DynamicVectorClass<ParticleClass*>;

void NativeRail(RailList& list, const ParticleTypeClass* held) {
    for (int i = 0; i < list.Count(); ++i) {
        auto& p = *list[i];
        if (p.Class != held) p.Behavior_AI();
        else {
            p.Railgun_Behavior_AI();
            if (!--p.RemainingEC) p.IsToDie = true;
        }
    }
}

void SeedRail(RailList& list, ParticleTypeClass& held, ParticleTypeClass* alternate) {
    for (int i = 0; i < list.Count(); ++i) {
        auto& p = *list[i];
        p.Class = alternate && i % 11 == 5 ? alternate : &held;
        p.MovementDirection.Set((i % 7 - 4) * .12f, (i % 3 - 1) * .47f, -.39f);
        p.PrecisePosition.Set(i * 13.29f, -i * 1.021f, (i % 17) - 1.001f);
        p.Set_Coord(Coord(0, 0, 0));
        p.Speed = (i % 13 - 5) * .21f;
        p.ColorIndex = i % 3;
        p.ColorAccum = (i % 5) * .25;
        p.RemainingEC = 60000;
        p.IsToDie = false;
    }
}

bool SameRail(const ParticleClass& a, const ParticleClass& b) {
    const auto bits = [](float v) { return std::bit_cast<uint32_t>(v); };
    const auto x = a.Get_Coord(), y = b.Get_Coord();
    return x.X == y.X && x.Y == y.Y && x.Z == y.Z &&
        bits(a.PrecisePosition.X) == bits(b.PrecisePosition.X) &&
        bits(a.PrecisePosition.Y) == bits(b.PrecisePosition.Y) &&
        bits(a.PrecisePosition.Z) == bits(b.PrecisePosition.Z) && bits(a.Speed) == bits(b.Speed) &&
        std::bit_cast<uint64_t>(a.ColorAccum) == std::bit_cast<uint64_t>(b.ColorAccum) &&
        a.ColorIndex == b.ColorIndex && a.RemainingEC == b.RemainingEC && a.IsToDie == b.IsToDie;
}

void CompareRailgun() {
    const auto saved = Scen->RandomNumber;
    ParticleTypeClass held("E4_RAIL"), other("E4_OTHER");
    held.BehavesLike = BEHAVIOR_RAILGUN;
    held.ColorSpeed = .075;
    for (int i = 0; i < 4; ++i) held.ColorList.Add(RGBClass(i, i, i));
    constexpr int capacity = 1024;
    auto storage = std::make_unique<ParticleClass[]>(capacity + 32);
    RailList list(capacity), reference(32);
    using Step = void (*)(RailList&, const ParticleTypeClass*);
    const Step steps[] = {NativeRail, Railgun::Update<false>, Railgun::Update<true>};
    for (int size = 0; size <= 31; ++size) {
        for (int mode = 1; mode <= 2; ++mode) {
            for (bool mixed : {false, true}) {
                list.Reset_Active();
                reference.Reset_Active();
                for (int i = 0; i < size; ++i) {
                    list.Add(&storage[i]);
                    reference.Add(&storage[capacity + i]);
                }
                for (auto* set : {&list, &reference}) {
                    SeedRail(*set, held, mixed ? &other : nullptr);
                    for (int i = 0; i < size; ++i) {
                        (*set)[i]->RemainingEC = i % 10;
                        (*set)[i]->IsToDie = i % 13 == 9;
                    }
                }
                Scen->RandomNumber = Random2Class(12345 + size);
                for (int tick = 0; tick < 12; ++tick) {
                    const auto start = Scen->RandomNumber;
                    NativeRail(reference, &held);
                    const auto expected = Scen->RandomNumber.Diagnostic_State_Hash();
                    Scen->RandomNumber = start;
                    steps[mode](list, &held);
                    Check(expected == Scen->RandomNumber.Diagnostic_State_Hash(), "railgun RNG order");
                    for (int i = list.Count() - 1; i >= 0; --i) {
                        Check(SameRail(*reference[i], *list[i]), "railgun particle bits and expiry");
                        if (list[i]->IsToDie) {
                            reference.Delete_Index(i);
                            list.Delete_Index(i);
                        }
                    }
                }
            }
        }
    }
    std::puts("PASS E4 railgun RNG, exact motion, color, mixed types, tails and reverse expiry");
    for (int count : {8, 64, 256, capacity}) {
        list.Reset_Active();
        for (int i = 0; i < count; ++i) list.Add(&storage[(i * 37) % count]);
        const int ticks = 262144 / count;
        double times[3][5];
        for (int round = -1; round < 5; ++round) {
            for (int n = 0; n < 3; ++n) {
                const int mode = (round + n + 1) % 3;
                SeedRail(list, held, nullptr);
                Scen->RandomNumber = Random2Class(12345);
                const auto step = steps[mode];
                const auto start = std::chrono::steady_clock::now();
                for (int tick = 0; tick < ticks; ++tick) step(list, &held);
                const auto elapsed = std::chrono::steady_clock::now() - start;
                if (round >= 0) times[mode][round] = std::chrono::duration<double, std::micro>(elapsed).count() / ticks;
            }
        }
        for (auto& t : times) std::sort(t, t + 5);
        std::printf("PASS E4 railgun %d particles median us/tick: native %.4f packed %.4f SSE2 %.4f\n",
                    count, times[0][2], times[1][2], times[2][2]);
    }
    Scen->RandomNumber = saved;
}
