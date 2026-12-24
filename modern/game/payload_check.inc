// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors

#include "warhead.h"

static void PayloadChecks(RulesClass &rules)
{
    // No locomotor COM registration is needed to exercise the real cargo and occupant lists.
    struct Passenger final : InfantryClass {
        Passenger(InfantryTypeClass *type, HouseClass *owner) : InfantryClass(nullptr, nullptr)
        {
            Class = type;
            House = owner;
        }
        ~Passenger() override {
            if (failed) ++*failed;
            if (CountedAsOwned && House) House->Tracking_Remove(this);
            Class = nullptr; House = nullptr;
        }
        int* failed{};
        bool Limbo() override {
            if (failed) return false;
            IsInLimbo = true;
            return true;
        }
        void Guard() override { CurrentMission = MISSION_GUARD; }
        void Stun() override {}
        void Delete_Me() override { IsActive = false; }
    };
    struct Troop final : InfantryTypeClass {
        using InfantryTypeClass::InfantryTypeClass;
        int* failed{};
        ObjectClass *Create_One_Of(HouseClass *owner) const override
        {
            auto *passenger = new Passenger(const_cast<Troop *>(this), owner);
            passenger->InfantryClass::Init();
            if (failed) {
                passenger->IsInLimbo=false;
                passenger->failed=failed;
            }
            return passenger;
        }
    };
    HouseTypeClass country("PLCOUNTRY");
    HouseClass owner(&country);
    Troop a("PLFIRST"), b("PLSECOND");
    VehicleOrder carrier("PLCAR"), nested("PLNEST");
    AircraftOrder plane("PLANE2");
    BuildingTypeClass fort("PLFORT"), reactor("PLABS");
    CCINIClass ini;
    ini.Put_String(carrier.Name(), "InitialPayload.Types", "PLNEST,PLFIRST,PLBAD,PLSECOND,PLFIRST");
    ini.Put_String(carrier.Name(), "InitialPayload.Nums", "1,1,0,2");
    ini.Put_String(nested.Name(), "InitialPayload.Types", "PLCAR");
    ini.Put_String(plane.Name(), "InitialPayload.Types", "PLFIRST,PLFIRST,PLSECOND");
    ini.Put_String(fort.Name(), "InitialPayload.Types", "PLCAR,PLSECOND,PLFIRST");
    ini.Put_String(reactor.Name(), "InitialPayload.Types", "PLFIRST");
    ini.Put_String(a.Name(), "InitialPayload.Types", "PLSECOND");
    ini.Put_Int(carrier.Name(), "Passengers", 4);
    auto &list = carrier.InitialPayload;
    nested.InitialPayload.Read(ini, nested);
    a.InitialPayload.Read(ini, a);
    Check(carrier.TechnoTypeClass::Read_INI(ini) && list.Types.Count() == 5 &&
        list.Types[0] == &nested && list.Types[2] == nullptr && list.Counts.Count() == 4 &&
        a.InitialPayload.Types.Count()==1, "initial payload preserves count slots before map capacity overrides");
    auto empty = [](TechnoClass &host) {
        while (auto *p = host.Cargo.Detach_Object()) delete p;
    };
    {
        Passenger noSeats(&a,&owner);
        a.InitialPayload.Apply(noSeats);
        Check(!noSeats.Cargo.How_Many(), "D412 infantry with no seats cannot produce a passenger");
        Troop squad("PLSQUAD");
        ini.Put_String(squad.Name(),"InitialPayload.Types","PLSECOND,PLFIRST");
        ini.Put_String(squad.Name(),"InitialPayload.Nums","5,1");
        squad.InitialPayload.Read(ini,squad);
        squad.MaxPassengers=2;
        Passenger leader(&squad,&owner);
        ++ScenarioInit;
        const int depth=ScenarioInit;
        squad.InitialPayload.Apply(leader);
        Check(ScenarioInit==depth && leader.InitialPayloadApplied && leader.Cargo.How_Many()==2,
            "D412 infantry initial load observes later capacity and restores nesting");
        --ScenarioInit;
        auto* member=leader.Cargo.Detach_Object();
        Check(member && member->Transporter==&leader && member->IsInPlayfield && member->IsInLimbo &&
            member->Techno_Type_Class()==&b, "D412 infantry payload records its real host and remains off map");
        delete member;
        empty(leader);
        squad.InitialPayload.Apply(leader);
        Check(!leader.Cargo.How_Many(), "D412 re-entry cannot refill an emptied infantry carrier");
        Passenger blocked(&squad,&owner);
        int discarded=0;
        b.failed=&discarded;
        squad.InitialPayload.Apply(blocked);
        b.failed=nullptr;
        Check(discarded==1 && blocked.Cargo.How_Many()==1 && blocked.Cargo.Attached_Object()->Techno_Type_Class()==&a,
            "D412 failed placement frees only the failed rider and retains the next valid entry");
        empty(blocked);
    }
    Product unit(carrier, owner, RTTI_UNIT);
    BuildingTypeClass school("PLSCHOOL");
    school.FactoryRules.Infantry = 1.5f;
    BuildingClass academy(&school, &owner);
    academy.IsActive = academy.IsOn = true;
    academy.IsInLimbo = false;
    academy.Strength = 100;
    academy.CurrentMission = MISSION_GUARD;
    BuildingIndex::Synchronize(&academy);
    a.IsTrainable = true;
    b.IsTrainable = false;
    ++ScenarioInit;
    list.Apply(unit);
    --ScenarioInit;
    list.Apply(unit);
    auto *first = unit.Cargo.Detach_Object();
    auto *second = unit.Cargo.Detach_Object();
    auto *third = unit.Cargo.Detach_Object();
    auto *fourth = unit.Cargo.Detach_Object();
    Check(first && second && third && fourth && first->TClass == &a && second->TClass == &b &&
        third->TClass == &b && fourth->TClass == &a && first->Transporter == &unit && first->House == &owner &&
        first->IsInLimbo, "payload uses the last count, skips nested types and caps the native LIFO chain");
    Check(first && second && first->Veterancy.Experience == 1.5f && !second->Veterancy.Experience &&
        !unit.Cargo.How_Many(), "academy applies once to eligible payload during scenario placement");
    Check(first && fourth && first->IsInPlayfield && fourth->IsInPlayfield,
        "initial passengers already count as in play across inaccessible movement zones");
    BuildingIndex::Remove(&academy);
    academy.IsInLimbo = true;
    delete first;
    delete second;
    delete third;
    delete fourth;
    list.Apply(unit);
    Check(unit.InitialPayloadApplied && !unit.Cargo.How_Many(), "a second unlimbo after unloading cannot refill cargo");
    empty(unit);

    struct Truck final : UnitClass {
        FootClass *gunner = nullptr;
        void ReceiveGunner(FootClass *who) override { gunner = who; }
        ~Truck() override { Class = nullptr; House = nullptr; }
    } truck;
    truck.Class = &carrier;
    truck.House = &owner;
    truck.Set_Coord(Coord(1280, 1280, 0));
    carrier.OpenTopped = true;
    list.Apply(truck);
    auto *initial = truck.Cargo.Attached_Object();
    Check(initial && initial->PositionCoord == truck.PositionCoord && initial->InOpenToppedTransport &&
        initial->IsInPlayfield && initial->Transporter == &truck,
        "stationary open-topped payload starts at the carrier's position before its first move");
    empty(truck);
    carrier.Gunner = true;
    Passenger front(&a, &owner), rear(&b, &owner);
    front.Next = &rear;
    truck.Cargo.Attach_Team(truck, &front);
    Check(truck.Cargo.How_Many() == 2 && truck.gunner == &rear && front.IsInPlayfield && rear.IsInPlayfield &&
        front.Transporter == &truck && rear.Transporter == &truck && front.InOpenToppedTransport &&
        rear.InOpenToppedTransport && front.IsSubmittedToLayer && rear.IsSubmittedToLayer &&
        front.CurrentMission == MISSION_GUARD && rear.CurrentMission == MISSION_GUARD,
        "Full team initializes each open-topped rider and selects the first-created gunner");
    Check(!front.Edge_Of_World_AI() && !rear.Edge_Of_World_AI(),
        "off-map reinforcement passengers leave edge handling to their carrier");
    truck.Set_Coord(Coord(1024, 1024, 0));
    Check(front.PositionCoord == truck.PositionCoord && rear.PositionCoord == truck.PositionCoord,
        "Full riders move with the transport regardless of their own movement zone");
    truck.MarkPassengersAsExited();
    auto *out1 = truck.Cargo.Detach_Object();
    auto *out2 = truck.Cargo.Detach_Object();
    Check(out1 == &front && out2 == &rear && !front.InOpenToppedTransport && !rear.InOpenToppedTransport,
        "team ejection preserves LIFO order and ends open-topped operation");
    front.Transporter = rear.Transporter = nullptr; // Object destructors remove the logic entries.
    carrier.OpenTopped = carrier.Gunner = false;

    plane.MaxPassengers = 2;
    plane.InitialPayload.Read(ini, plane);
    Product transport(plane, owner, RTTI_AIRCRAFT);
    transport.Cargo.Attach(b.Create_One_Of(&owner)->As_InfantryClass());
    plane.InitialPayload.Apply(transport);
    Check(transport.Cargo.How_Many() == 2 && transport.Cargo.Attached_Object()->TClass == &a,
        "aircraft payload defaults to one and respects an existing passenger");
    empty(transport);

    fort.CanBeOccupied = true;
    fort.MaxNumberOccupants = 1;
    fort.InitialPayload.Read(ini, fort);
    BuildingClass bunker(&fort, &owner);
    fort.InitialPayload.Apply(bunker);
    Check(bunker.Occupants.Count() == 1 && bunker.Occupants[0]->Class == &b &&
        !bunker.Cargo.How_Many(), "initial garrisons use occupant capacity and reject vehicles");
    while (bunker.Occupants.Count()) {
        auto *inf = bunker.Occupants[0];
        bunker.Occupants.Delete(inf);
        delete inf;
    }

    reactor.InfantryAbsorb = true;
    reactor.MaxPassengers = 1;
    reactor.ExtraPower = 10;
    reactor.InitialPayload.Read(ini, reactor);
    BuildingClass plant(&reactor, &owner);
    owner.RecalcPower = false;
    reactor.InitialPayload.Apply(plant);
    Check(plant.Cargo.How_Many() == 1 && plant.Cargo.Attached_Object()->Absorbed && owner.RecalcPower,
        "absorbers use cargo, set absorption and request a power update");
    empty(plant);

    CCINIClass layer;
    layer.Put_String(carrier.Name(), "InitialPayload.Nums", "0,2");
    list.Read(layer, carrier);
    Check(list.Types.Count() == 5 && list.Counts.Count() == 2 && list.Counts[1] == 2,
        "a map can override only the initial counts");
    IStream *stream = nullptr;
    LARGE_INTEGER zero{};
    AresPayload::Manifest restored;
    bool loaded = SUCCEEDED(CreateStreamOnHGlobal(nullptr, TRUE, &stream)) && SUCCEEDED(list.Save(stream)) &&
        SUCCEEDED(stream->Seek(zero, STREAM_SEEK_SET, nullptr)) && SUCCEEDED(restored.Load(stream));
    if (loaded) {
        TechnoTypeClass *types[] = {&a, &b, &nested};
        for (auto *type : types)
            loaded = loaded && SUCCEEDED(Swizzler.Here_I_Am(reinterpret_cast<SwizzleID>(type), type));
        loaded = loaded && SUCCEEDED(Swizzler.Reset());
    }
    if (stream) stream->Release();
    Swizzler.Discard();
    Check(loaded && restored.Types.Count() == 5 && restored.Types[1] == &a && restored.Types[2] == nullptr &&
        restored.Types[3] == &b && restored.Counts.Count() == 2, "payload round trip restores references and short counts");
    Check(carrier.PassengersBySize && rules.TypeSelectUseDeploy &&
        !_stricmp(unit.Selection_Group(), carrier.Name()), "default passenger size, deployment pairing and selection ID");
    carrier.MaxPassengers = 2;
    carrier.SizeLimit = 3;
    a.Size = 2;
    b.Size = 1;
    unit.Cargo.Attach(a.Create_One_Of(&owner)->As_InfantryClass());
    Check(!carrier.Has_Room(unit.Cargo, &b), "size-based boarding accounts for the current cargo");
    CCINIClass options;
    options.Put_String(carrier.Name(), "Passengers.Allowed", "PLFIRST, PLSECOND, PLFORT");
    options.Put_String(carrier.Name(), "Passengers.Disallowed", "PLSECOND");
    options.Put_String(carrier.Name(), "Passengers.BySize", "no");
    options.Put_String(carrier.Name(), "GroupAs", "plfirst");
    options.Put_String(carrier.Name(), "SelfHealing", "yes");
    options.Put_Int(carrier.Name(), "AirRate", 3);
    options.Put_String(carrier.Name(), "SelfHealing.Rate", "0.01");
    options.Put_String(carrier.Name(), "SelfHealing.RookieMax", "50%");
    options.Put_Int(carrier.Name(), "SelfHealing.RookieAmount", 7);
    options.Put_Int(carrier.Name(), "SelfHealing.VeteranAmount", -3);
    options.Put_Int(carrier.Name(), "SelfHealing.EliteAmount", 5);
    options.Put_Int(carrier.Name(), "SelfHealing.CombatDelay", 18);
    Check(carrier.TechnoTypeClass::Read_INI(options) && carrier.AirRate == 3, "air animation rate is independent of idle and walk");
    Check(!carrier.PassengersBySize &&
        carrier.Has_Room(unit.Cargo, &a) && !carrier.Has_Room(unit.Cargo, &b) &&
        !carrier.Passengers.Permits(&plane) && carrier.Passengers.Permits(&fort),
        "one seat per passenger, mixed type allowlist and denial precedence");
    Check(!_stricmp(unit.Selection_Group(), a.Selection_Group()) && _stricmp(unit.Selection_Group(), b.Selection_Group()),
        "custom selection group matches an infantry ID without changing the vehicle ID");
    carrier.SizeLimit = 1;
    Check(!carrier.Has_Room(unit.Cargo, &a), "one-seat boarding still enforces SizeLimit");
    carrier.SizeLimit = 3;
    unit.Cargo.Attach(a.Create_One_Of(&owner)->As_InfantryClass());
    Check(!carrier.Has_Room(unit.Cargo, &a), "one-seat boarding stops at passenger count");
    empty(unit);
    AresPayload::Boarding masks;
    stream = nullptr;
    loaded = SUCCEEDED(CreateStreamOnHGlobal(nullptr, TRUE, &stream)) && SUCCEEDED(carrier.Passengers.Save(stream)) &&
        SUCCEEDED(stream->Seek(zero, STREAM_SEEK_SET, nullptr)) && SUCCEEDED(masks.Load(stream));
    if (stream) stream->Release();
    Check(loaded && masks.Permits(&a) && !masks.Permits(&b) && !masks.Permits(&plane),
        "boarding masks survive a stream round trip");
    masks.Allowed.DetachType(a);
    Check(!masks.Permits(&a), "a detached passenger type loses permission");

    const auto oldFrame = Frame;
    Frame = 90;
    carrier.MaxStrength = 100;
    unit.Strength = 47;
    unit.Veterancy.Experience = 0;
    Check(unit.Self_Heal_Amount() == 3, "rookie self heal cannot overshoot the percentage cap");
    unit.Veterancy.Experience = 1;
    Check(!unit.Should_Self_Heal_Now(), "negative self-heal amounts clamp to zero");
    unit.Veterancy.Experience = 2;
    unit.Strength = 80;
    Check(unit.Self_Heal_Amount() == 5, "elite healing has an independent default maximum");
    WarheadTypeClass hit("PLHIT");
    int damage = 4;
    unit.Take_Damage(damage, 0, &hit, nullptr, true);
    Frame += 9;
    damage = -1;
    unit.Take_Damage(damage, 0, &hit, nullptr, true);
    Check(unit.Strength == 77 && !unit.Should_Self_Heal_Now() && int(unit.SelfHealDelay) == 9,
        "damage interrupts self healing and healing weapons do not restart the delay");
    Frame += 9;
    Check(unit.Self_Heal_Amount() == 5, "self healing resumes on the first eligible interval");
    ++Frame;
    Check(!unit.Should_Self_Heal_Now(), "per-type healing interval uses minutes");
    options.Put_Int(carrier.Name(), "SelfHealing.Amount", 6);
    options.Put_String(carrier.Name(), "SelfHealing.Max", "80%");
    options.Put_String(carrier.Name(), "SelfHealing.Rate", "0");
    carrier.Healing.Read(options, carrier.Name());
    Check(unit.Self_Heal_Amount() == 3 && carrier.Healing.Amount[1] == 6 && carrier.Healing.Limit[0] == 0.8,
        "common settings override rank values and a zero interval heals every frame");
    Frame = oldFrame;
    list.Detach(&a);
    Check(list.Types.Count() == 5 && !list.Types[1] && !list.Types[4] && list.Types[3] == &b,
        "removed payload types leave stable count positions");
}
