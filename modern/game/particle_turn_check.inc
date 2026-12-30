// SPDX-License-Identifier: GPL-3.0-or-later
static void CheckParticleTurns()
{
    namespace P = YR::ECS::ParticleTurn;
    bool cadence = true, smoke = true, fire = true, state = true, wind = true;
    for (int period = 1; period <= 17; ++period) {
        for (int frame = 0; frame < 300; ++frame) {
            cadence &= P::Due(frame, period) == (frame % period == 0);
            const float growing = float(period) + float(frame) * .125f;
            smoke &= P::Due(frame, growing) == (frame % int(growing) == 0);
            for (bool reaimed : {false, true})
                fire &= P::FireDue(frame, period, reaimed) ==
                    (!(frame % period) || (!(frame % 3) && reaimed));
        }
    }
    Check(cadence && smoke && fire, "E11 emission, fractional smoke and fire reaim match native cadence");
    for (int id = 0; id < 8; ++id)
        for (int advance = 1; advance < 8; ++advance)
            for (int remaining = 0; remaining < 50; ++remaining)
                state &= P::StateDue(id, 40, remaining, advance) ==
                    ((40 - remaining + id) % (advance + (id & 1)) == 0);
    for (int effect = 1; effect <= 10; ++effect)
        for (int frame = 0; frame < 40; ++frame)
            wind &= P::WindDue(frame, effect) == (frame % (10 / effect) == 0);
    Check(state && wind, "E11 native particle state and wind cadences");
    Check(!P::Due(0, 0) && !P::Due(0, .5f) && !P::Due(0, INFINITY) &&
        !P::Due(0, NAN) && !P::WindDue(0, 11) && !P::StateDue(0, 10, 5, 0),
        "E11 invalid intervals never divide by zero");
    Check(P::Modulo(37, 0) == 0 && P::Modulo(INT_MIN, -1) == 0 &&
        P::SpawnOffset(37, -1) == 0, "E11 invalid random spans remain defined");
    int lifetime = INT_MIN;
    Check(!P::Tick(lifetime) && lifetime == INT_MIN, "E11 negative lifetime does not overflow");
    lifetime = 1;
    Check(P::Tick(lifetime) && lifetime == 0 && !P::Tick(lifetime) && lifetime == -1,
        "E11 system expires on native turn only");

    // Exercise the actual dispatcher, not just a copy of its counter formula.
    const auto savedRandom = Scen->RandomNumber;
    {
        ParticleSystemTypeClass gas("E11_EMPTY_GAS");
        gas.BehavesLike = PSYS_BEHAVIOR_GAS;
        ParticleSystemClass system;
        system.Class = &gas;
        system.OwnerHouse = nullptr;
        system.IsActive = false; // Keep deferred destruction owned by this scope.
        system.IsMarkedForDeletion = false;
        system.Lifetime = 2;
        const auto hash = Scen->RandomNumber.Diagnostic_State_Hash();
        system.AI();
        Check(system.Lifetime == 1 && !system.IsMarkedForDeletion,
            "E11 real empty gas system waits for lifetime");
        system.AI();
        Check(system.Lifetime == 0 && system.IsMarkedForDeletion &&
            hash == Scen->RandomNumber.Diagnostic_State_Hash(),
            "E11 real empty gas expiry has no extra RNG");
    }
    bool draws = true;
    for (int span = 1; span < 20; ++span) {
        const auto start = Scen->RandomNumber;
        const int expected = Scen->RandomNumber() % span;
        const auto hash = Scen->RandomNumber.Diagnostic_State_Hash();
        Scen->RandomNumber = start;
        const int actual = P::Modulo(Scen->RandomNumber(), span);
        draws &= actual == expected && hash == Scen->RandomNumber.Diagnostic_State_Hash();
    }
    Check(draws, "E11 legal random spans preserve value and draw count");
    {
        ParticleSystemTypeClass sparks("E11_EMPTY_SPARKS");
        sparks.BehavesLike = PSYS_BEHAVIOR_SPARK;
        sparks.HoldsWhat = static_cast<ParticleType>(ParticleTypes.Count());
        ParticleSystemClass system;
        system.Class = &sparks;
        system.IsActive = false;
        system.IsMarkedForDeletion = false;
        system.SparkSpawnFrames = 1;
        system.SparkRadius = 17;
        system.Lifetime = 5;
        const int before = Particles.Count();
        const auto hash = Scen->RandomNumber.Diagnostic_State_Hash();
        Check(!system.Spawn_Held_Particle(COORD_NONE, COORD_NONE) &&
            !system.Spawn_Held_Particle_Random(COORD_NONE, COORD_NONE, 4) &&
            !system.Spawn_Particle(nullptr, COORD_NONE) && hash == Scen->RandomNumber.Diagnostic_State_Hash(),
            "E11 missing particle type rejects all spawn entries before consuming RNG");
        system.AI();
        Check(system.SparkSpawnFrames == 0 && system.IsMarkedForDeletion && Particles.Count() == before,
            "E11 missing spark definition finishes the emitter without an orphan");
    }
    ParticleTypeClass none("E11_NONE"), rail("E11_RAIL");
    none.BehavesLike = BEHAVIOR_NONE;
    rail.BehavesLike = BEHAVIOR_RAILGUN;
    rail.ColorSpeed = .075;
    for (int i=0; i<4; ++i) rail.ColorList.Add(RGBClass(i, i, i));
    ParticleClass particle, reference;
    particle.Class = &none;
    for (unsigned initial : {0u, 1u, 2u, 65535u}) {
        particle.RemainingEC = static_cast<unsigned short>(initial);
        particle.IsToDie = false;
        const auto hash = Scen->RandomNumber.Diagnostic_State_Hash();
        particle.Behavior_AI();
        Check(particle.RemainingEC == static_cast<unsigned short>(initial - 1) &&
            particle.IsToDie == (initial == 1), "E11 real particle unsigned expiry and zero wrap");
        Check(hash == Scen->RandomNumber.Diagnostic_State_Hash(), "E11 expiry consumes no random numbers");
    }
    particle.Class = reference.Class = &rail;
    particle.Speed = reference.Speed = 1.25f;
    particle.MovementDirection = reference.MovementDirection = Vector3(.25f, -.5f, .75f);
    particle.PrecisePosition = reference.PrecisePosition = Vector3(12.f, 34.f, 56.f);
    particle.ColorAccum = reference.ColorAccum = .25;
    particle.ColorIndex = reference.ColorIndex = 0;
    particle.RemainingEC = reference.RemainingEC = 3;
    particle.IsToDie = reference.IsToDie = false;
    for (int turn = 0; turn < 4; ++turn) {
        const auto start = Scen->RandomNumber;
        reference.Railgun_Behavior_AI();
        if (!--reference.RemainingEC) reference.IsToDie = true;
        const auto expected = Scen->RandomNumber.Diagnostic_State_Hash();
        Scen->RandomNumber = start;
        particle.Behavior_AI();
        Check(expected == Scen->RandomNumber.Diagnostic_State_Hash() &&
            particle.RemainingEC == reference.RemainingEC && particle.IsToDie == reference.IsToDie &&
            particle.Speed == reference.Speed && particle.ColorAccum == reference.ColorAccum &&
            particle.PrecisePosition.X == reference.PrecisePosition.X &&
            particle.PrecisePosition.Y == reference.PrecisePosition.Y &&
            particle.PrecisePosition.Z == reference.PrecisePosition.Z,
            "E11 real rail dispatcher keeps native motion RNG and expiry order");
    }
    Scen->RandomNumber = savedRandom;
}

static void CheckParticleContacts(HouseClass& owner)
{
    const auto before = std::array{Particles.Count(), ParticleSystems.Count(), ObjectsToDelete.Count()};
    const auto savedRandom = Scen->RandomNumber;
    const auto oldFrame = Frame;
    Frame = 5; // No gas drift this turn.
    const int length = Map.Array.Length();
    if (!length) Map.Array.Resize(1);
    auto* previous = length ? Map.Array[0] : nullptr;
    {
        CellClass tile;
        tile.CellID = Cell(0, 0);
        tile.IsUnderBridge = false;
        Map.Array[0] = &tile;
        WarheadTypeClass warhead("E11HIT");
        UnitTypeClass type("E11TARGET");
        ParticleTypeClass effect("E11CONTACT");
        effect.Warhead = &warhead;
        effect.Damage = 9;
        effect.DamageRange = 0;
        effect.MaxDC = 3;
        effect.MaxEC = 8;
        effect.FinalDamageState = 7;
        effect.EndStateAI = 9;
        effect.StateAIAdvance = 1;
        effect.IsNormalized = false;
        const Coord origin(0, 0, 64);
        struct Target final : UnitClass {
            int hits = 0;
            bool replaced = false;
            UnitClass* renew = nullptr;
            ParticleSystemClass* clear = nullptr;
            ParticleSystemClass* destroy = nullptr;
            ResultType Take_Damage(int& value, int, WarheadTypeClass const*, TechnoClass*, bool, bool, HouseClass*) override {
                if (value == 9) ++hits;
                if (renew) {
                    Next = nullptr;
                    const int id = renew->Fetch_ID();
                    replaced = TargetTracker.Remove_Index(id) && TargetTracker.Add_Index(id, renew);
                }
                if (clear) clear->Clear_System();
                if (destroy) { delete destroy; destroy = nullptr; }
                return RESULT_NONE;
            }
            ~Target() override {
                Next = nullptr;
                IsInLimbo = true;
                IsDown = false;
                Class = nullptr;
                House = nullptr;
            }
        } head, recycled, tail;
        for (auto* t : {&head, &recycled, &tail}) {
            t->Class = &type;
            t->House = &owner;
            t->Position = origin;
            t->IsActive = t->IsDown = true;
            t->IsInLimbo = false;
            t->Strength = 100;
        }
        auto setup = [&](ParticleClass& particle) {
            particle.Class = &effect;
            particle.Position = origin;
            particle.StateAIAdvance = 1;
            particle.StateAI = 0;
            particle.Speed = 1.0f;
            particle.MovementDirection = Vector3(1,0,0);
            particle.RemainingDC = 1;
            particle.RemainingEC = 6;
        };
        tile.OccupierPtr = &head;
        for (bool fire : {false, true}) {
            effect.BehavesLike = fire ? BEHAVIOR_FIRE : BEHAVIOR_GAS;
            head.Next = &recycled;
            recycled.Next = &tail;
            head.hits = recycled.hits = tail.hits = 0;
            head.replaced = false;
            head.renew = &recycled;
            ParticleClass particle;
            setup(particle);
            Check(particle.Behavior_AI() && head.replaced && head.hits == 1 &&
                !recycled.hits && tail.hits == 1 && particle.RemainingEC == 5 && particle.RemainingDC == 3,
                fire ? "E11 fire preserves remaining cell order across unlink and same-address replacement" :
                       "E11 gas ignores a replaced next target and delivers to the original tail");
        }
        head.renew = nullptr;
        head.Next = &tail;
        recycled.Next = nullptr;
        ParticleSystemTypeClass emitter("E11BATCH");
        emitter.BehavesLike = PSYS_BEHAVIOR_FIRE;
        emitter.HoldsWhat = PARTICLE_NONE;
        for (bool destroy : {false, true}) {
            auto* system = new ParticleSystemClass;
            system->Class = &emitter;
            system->OwnerHouse = &owner;
            system->Lifetime = 6;
            auto* current = system->Spawn_Particle(&effect, origin);
            setup(*current);
            head.hits = tail.hits = 0;
            if (destroy) head.destroy = system;
            else head.clear = system;
            system->AI();
            if (destroy) {
                Check(!head.destroy && head.hits == 1 && !tail.hits &&
                    Particles.Count() == before[0] && ParticleSystems.Count() == before[1],
                    "E11 a hit may delete its emitter without ticking freed particle or system state");
            } else {
                Check(head.hits == 1 && !tail.hits && current->RemainingEC == 6 &&
                    !current->System && system->Lifetime == 5 && !system->Delete_Particle(0),
                    "E11 clearing the firing system stops the old turn before motion or lifetime debit");
                head.clear = nullptr;
                delete current;
                delete system;
            }
        }
        tile.OccupierPtr = nullptr;
        head.Next = nullptr;
        Map.Array[0] = previous;
    }
    if (!length) Map.Array.Resize(0);
    Scen->RandomNumber = savedRandom;
    Frame = oldFrame;
    Check(before == std::array{Particles.Count(), ParticleSystems.Count(), ObjectsToDelete.Count()},
        "E11 interrupted particle turns leave no queued objects or system registrations");
}
