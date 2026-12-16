// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/passenger_limbo.h"
#include "bullet.h"
#include "bomb.h"
#include "bomblist.h"

namespace YR::Tests {
struct PassengerReferences {
    static void Run(void (*check)(bool, const char*), HouseClass& owner)
    {
        // Replace map removal with the same full expiry notices sent during
        // ObjectClass::Limbo. Actual consumers decide what must be forgotten.
        struct Passenger final : UnitClass {
            BulletClass* shot;
            BuildingClass* site;
            BombListClass* list;
            Passenger(UnitTypeClass& type, HouseClass& house) {
                Class = &type; House = &house; Strength = 100; IsActive = true; IsInLimbo = false;
            }
            ~Passenger() override { Class = nullptr; House = nullptr; IsInLimbo = true; }
            bool Limbo() override {
                shot->Detach(this, true);
                site->Detach(this, true);
                list->PointerGotInvalid(this);
                return IsInLimbo = true;
            }
        };
        UnitTypeClass type("F06RIDER");
        BuildingTypeClass building("F06SITE");
        Passenger passenger(type, owner);
        auto make = []<class T>() { return new (new unsigned char[sizeof(T)]{}) T(NoInitClass()); };
        auto* shot = passenger.shot = make.operator()<BulletClass>();
        auto* site = passenger.site = make.operator()<BuildingClass>();
        site->Class = &building;
        site->House = &owner;
        BombListClass list;
        passenger.list = &list;
        BombClass planted;
        list.Bombs.Add(&planted);
        planted.Owner = &passenger;
        planted.Target = site;
        TemporaryReferences::SetCredit(*shot, &passenger);
        site->WhomToRepay = &passenger;
        site->SpawnOwner = &passenger;
        site->ArchivedTarget = &passenger;
        site->QueueUpToEnter = &passenger;
        check(Game::PassengerLimbo::Enter(passenger) && passenger.IsInLimbo &&
            !Game::PassengerLimbo::Boarding(&passenger), "F06 boarding context ends with passenger limbo");
        check(TemporaryReferences::Credit(*shot) == &passenger && site->WhomToRepay == &passenger,
            "F06 boarding preserves projectile and planted C4 credit");
        check(site->SpawnOwner == &passenger && planted.Owner == &passenger && planted.Target == site,
            "F06 boarding preserves spawner and timed bomb credit");
        check(!site->ArchivedTarget && !site->QueueUpToEnter, "F06 boarding still clears orders and queue pointers");
        passenger.Limbo();
        check(!TemporaryReferences::Credit(*shot) && !site->WhomToRepay && !site->SpawnOwner && !planted.Owner,
            "F06 subsequent full removal clears all four credit references");
        list.Bombs.Delete(&planted);

        // A full detach can leave the object alive. The next list update
        // reclaims the expired entry before that object returns to the map.
        auto* expired = new BombClass;
        expired->Target = &passenger;
        expired->TickSound = -1;
        passenger.AttachedBomb = expired;
        passenger.BombVisible = true;
        list.Add_Bomb(expired);
        list.PointerGotInvalid(&passenger);
        check(!passenger.AttachedBomb && !passenger.BombVisible &&
            !expired->Target && expired->Harmless, "expiry unlinks both ends before the list frees the attachment");
        list.Update();
        check(!passenger.AttachedBomb && !list.Bombs.Count(),
            "a returning unit has no stale attachment after reclamation");
        passenger.AttachedBomb = nullptr;
        passenger.BombVisible = false;

        BombClass replacement;
        planted.Target = &passenger;
        replacement.Target = &passenger;
        passenger.AttachedBomb = &replacement;
        passenger.BombVisible = true;
        planted.Disarm();
        check(passenger.AttachedBomb == &replacement && passenger.BombVisible,
            "cleanup of an old entry cannot unlink a newer attachment");
        replacement.Disarm();
        Technos.Delete(site);
        delete [] reinterpret_cast<unsigned char*>(site);
        delete [] reinterpret_cast<unsigned char*>(shot);
    }
};
}
