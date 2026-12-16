// SPDX-License-Identifier: GPL-3.0-or-later
#include "ares_tunnels.h"

namespace YR::Tests::Tunnels {
void Run(void (*check)(bool, const char *))
{
    using namespace AresTunnels;
    Reset();
    CCINIClass ini, overlay;
    ini.Put_String("TunnelTypes", "0", "Shared");
    ini.Put_String("TunnelTypes", "1", "Separate");
    ini.Put_String("Shared", "MaxSize", "2.5");
    ini.Put_Int("Shared", "Passengers", 2);
    ini.Put_String("TNORTH", "Tunnel", "shared");
    ini.Put_String("TSOUTH", "Tunnel", "Shared");
    ini.Put_String("TOTHER", "Tunnel", "Separate");
    HouseTypeClass country("THOUSE");
    HouseClass owner(&country), enemy(&country);
    BuildingTypeClass a("TNORTH"), b("TSOUTH"), c("TOTHER");
    a.MaxStrength = b.MaxStrength = c.MaxStrength = 100;
    a.SizeLimit = 3;
    b.SizeLimit = 1;
    Read(ini);
    for (auto *type : { &a, &b, &c }) Configure(*type, ini);
    check(a.Tunnel.ID && a.Tunnel.ID == b.Tunnel.ID && c.Tunnel.ID != a.Tunnel.ID &&
        a.Tunnel.MaxSize == 2.5 && a.MaxPassengers == 2 && !a.IsCaptureable && a.ImmuneToPsionics,
        "TunnelTypes uses case-insensitive names across entrance types and keeps fractional MaxSize");
    check(!c.MaxPassengers && c.Tunnel.MaxSize == 0 && a.Max_Pips() == 2,
        "unconfigured network has no seats and each configured seat has one pip");
    overlay.Put_Int("Shared", "Passengers", 1);
    Read(overlay);
    for (auto *type : { &a, &b }) { Restore(*type); Configure(*type, overlay); }
    check(a.MaxPassengers == 1 && b.MaxPassengers == 1 && b.SizeLimit == 1 && a.Tunnel.MaxSize == 2.5,
        "map overrides network capacity without repeating TunnelTypes or changing entrance limits");
    BuildingClass north(&a, &owner), south(&b, &owner), other(&c, &owner), rival(&a, &enemy);
    for (auto *site : { &north, &south, &other, &rival }) {
        site->IsActive = site->IsDown = true;
        site->IsInLimbo = false;
        site->Strength = 100;
        site->CurrentMission = MISSION_GUARD;
        BuildingIndex::Synchronize(site);
    }
    UnitTypeClass car("TCAR");
    struct Passenger final : UnitClass {
        int losses = 0, removals = 0;
        Passenger(UnitTypeClass &type, HouseClass &owner) { Class = &type; House = &owner; }
        ~Passenger() override { Class = nullptr; House = nullptr; }
        bool Limbo() override { IsInLimbo = true; return true; }
        void RegisterDestruction(TechnoClass*) override { ++losses; }
        void Delete_Me() override { ++removals; }
    } passenger(car, owner);
    car.Size = 2.6;
    check(!north.Accepts_Passenger(&passenger), "network size limit blocks oversized vehicles");
    car.Size = 2.5;
    check(north.Accepts_Passenger(&passenger) && !south.Accepts_Passenger(&passenger) &&
        !rival.Accepts_Passenger(&passenger), "size equality is allowed but smaller entrances and enemies reject entry");
    north.Absorb_Passenger(&passenger);
    check(north.Has_Deploy_Occupants() && south.Has_Deploy_Occupants() &&
        !rival.Has_Deploy_Occupants() && !other.Has_Deploy_Occupants(),
        "Deploy sees shared tunnel riders only at entrances of the same house and network");
    car.Size = 1;
    check(south.Passenger_Cargo().Attached_Object() == &passenger && !south.Accepts_Passenger(&passenger) &&
        !other.Passenger_Cargo().How_Many() && !rival.Passenger_Cargo().How_Many(),
        "shared cargo capacity and contents are isolated by network and house");
    BuildingIndex::Clear();
    BuildingIndex::Synchronize(&south);
    BuildingIndex::Synchronize(&north);
    auto *host = BuildingIndex::TunnelHost(north);
    auto *last = host == &north ? &south : &north;
    check(host && host->Cargo.How_Many() == 1 && last->Cargo.How_Many() == 0,
        "reverse-order rebuild reuses one serialized passenger chain");
    ObjectLinks::Dispatch(&other, true); // publish the original host before the move
    if (host) host->Cargo.OperatorPresent = 1;
    last->Cargo.OperatorPresent = 0;
    if (host) host->Kill_Cargo(nullptr);
    check(host && !host->Cargo.Is_Something_Attached() && last->Pip_Count() == 1 &&
        host->Cargo.OperatorPresent < 0 && last->Cargo.OperatorPresent < 0,
        "explosion at one entrance passes cargo and pips to the surviving building");
    check(ObjectLinks::Dispatch(&passenger, true) == 1 && host && !host->Cargo.How_Many() &&
        !last->Cargo.How_Many() && !last->Cargo.Attached_Object() && !last->Pip_Count() &&
        !ObjectLinks::Dispatch(&passenger, true), "only the new tunnel host retires the transferred passenger");
    if (!last->Cargo.How_Many()) last->Absorb_Passenger(&passenger);
    check(last->Passenger_Cargo().Detach_Object() == &passenger && !last->Cargo.How_Many(),
        "removing the host preserves occupants and allows ejection through another entrance");
    check(!last->Has_Deploy_Occupants(), "empty tunnel no longer offers Deploy");
    if (host) {
        // The saved chain can register either before or after an empty lower ID.
        for (bool occupiedFirst : {false, true}) {
            BuildingIndex::Clear();
            last->Cargo.Attach(&passenger);
            ObjectLinks::Dispatch(&other, true);
            BuildingIndex::Synchronize(occupiedFirst ? last : host);
            BuildingIndex::Synchronize(occupiedFirst ? host : last);
            check(BuildingIndex::TunnelHost(*last) == host && host->Cargo.Attached_Object() == &passenger &&
                !last->Cargo.Attached_Object() && ObjectLinks::Dispatch(&passenger, true) == 1 &&
                !host->Cargo.How_Many() && !last->Cargo.How_Many() && !ObjectLinks::Dispatch(&passenger, true),
                "both tunnel restore orders publish exactly one current passenger owner");
        }
        host->Absorb_Passenger(&passenger);
        ObjectLinks::Dispatch(&other, true);
        last->Kill_Cargo(nullptr);
        check(BuildingIndex::TunnelHost(*host) == host && host->Cargo.How_Many() == 1 &&
            !passenger.losses && !passenger.removals, "removing a non-host preserves the occupied network");
        host->Kill_Cargo(nullptr);
        check(!BuildingIndex::TunnelHost(*host) && !host->Cargo.How_Many() && !last->Cargo.How_Many() &&
            passenger.losses == 1 && passenger.removals == 1 && !ObjectLinks::Dispatch(&passenger, true),
            "the final entrance retires its passenger once and leaves no reverse link");
    }
    for (auto *site : { &north, &south, &other, &rival }) {
        BuildingIndex::Remove(site);
        site->IsDown = false;
        site->IsInLimbo = true;
    }
    overlay.Put_String("TNORTH", "Tunnel", "none");
    Restore(a);
    Configure(a, overlay);
    check(!a.Tunnel.ID && !a.UnitAbsorb && !a.InfantryAbsorb && a.SizeLimit == 3, "removing Tunnel restores native entrance flags");
    overlay.Put_String("TNORTH", "Tunnel", "Shared");
    a.SizeLimit = 0;
    Configure(a, overlay);
    check(a.SizeLimit == 2.5, "omitted entrance limit uses the network threshold");
    Restore(a);
    overlay.Put_Int("TNORTH", "SizeLimit", 0);
    Configure(a, overlay);
    check(a.SizeLimit == 0, "explicit zero entrance limit is not replaced by MaxSize");
    Reset();
}
}
