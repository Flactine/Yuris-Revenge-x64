// SPDX-License-Identifier: GPL-3.0-or-later
// Include at file scope after the native game headers.
#include "wave.h"
#include "bullet.h"
#include "game/spysat_cells.h"

namespace YR::Tests {
struct TemporaryReferences {
    static TechnoClass* Credit(const BulletClass& shot) { return shot.Payback; }
    static void SetCredit(BulletClass& shot, TechnoClass* source) { shot.Payback = source; }

    static void Run(void (*check)(bool, const char*), HouseClass &owner)
    {
        auto make = []<class T>() { return new (new unsigned char[sizeof(T)]{}) T(NoInitClass()); };
        UnitTypeClass unitType("F06OWNER");
        BuildingTypeClass buildingType("F06TARGET");
        auto *source = make.operator()<UnitClass>();
        source->Class = &unitType;
        source->House = &owner;
        source->AbstractFlags = 7;
        source->Strength = 100;
        auto *projectile = make.operator()<BulletClass>();
        projectile->Payback = source;
        projectile->Detach(source, false);
        check(projectile->Payback == source, "F06 temporary detach preserves a projectile's experience source");
        projectile->Detach(source, true);
        check(!projectile->Payback, "F06 final removal clears a projectile's experience source");
        auto *building = make.operator()<BuildingClass>();
        building->Class = &buildingType;
        building->House = &owner;
        building->WhomToRepay = source;
        building->Detach(source, false);
        check(building->WhomToRepay == source, "F06 temporary detach preserves the planted C4 source");
        building->Detach(source, true);
        check(!building->WhomToRepay, "F06 final removal clears the planted C4 source");
        auto *wave = make.operator()<WaveClass>();
        wave->Target = source;
        wave->Detach(source, false);
        check(wave->Target == source, "F06 temporary detach preserves a wave target");
        wave->Detach(source, true);
        check(!wave->Target, "F06 final removal clears a wave target");
        // NoInit fixtures are outside the map and cannot run map-dependent destructors.
        delete [] reinterpret_cast<unsigned char*>(source);
        delete [] reinterpret_cast<unsigned char*>(projectile);
        delete [] reinterpret_cast<unsigned char*>(building);
        delete [] reinterpret_cast<unsigned char*>(wave);
        const Rect bounds(0,0,80,60);
        check(YR::Game::Is_SpySat_Border_Cell(Cell(7,85),bounds) &&
            YR::Game::Is_SpySat_Border_Cell(Cell(13,91),bounds) &&
            YR::Game::Is_SpySat_Border_Cell(Cell(73,125),bounds),
            "F06 gap and reshroud share the three SpySat sentinel coordinates");
        check(!YR::Game::Is_SpySat_Border_Cell(Cell(7,84),bounds) &&
            !YR::Game::Is_SpySat_Border_Cell(Cell(14,91),bounds) &&
            !YR::Game::Is_SpySat_Border_Cell(Cell(72,125),bounds),
            "F06 normal cells next to SpySat sentinels retain their shroud behavior");
    }
};
}
