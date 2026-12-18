// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "game/spawn.h"
#include "geometry.h"
#include "globals.h"
#include "houstype.h"
#include "infatype.h"
#include "unittype.h"
#include "airctype.h"
#include "builtype.h"
#include "terrtype.h"
#include "smudtype.h"
#include "overtype.h"
#include "animtype.h"
#include "vanimtype.h"
#include "ptype.h"
#include "psystype.h"
#include "weapon.h"
#include "_weapon.h"
#include "suprtype.h"
#include "warhead.h"
#include "_warhead.h"
#include "bullettype.h"
#include <cstdio>
#include <cstring>
#include <windows.h>

namespace YR::Spawn {
namespace {
bool WriteType(FILE* file, int index, const AbstractTypeClass& type)
{
    const char* id = type.Name();
    const char* name = type.Full_Name();
    // A multiline display name must not introduce another INI entry.
    if (!*id || std::strpbrk(id, "\r\n")) return false;
    if (!*name || !std::strcmp(id, name))
        return std::fprintf(file, "%d=%s\n", index, id) >= 0;
    const int length = static_cast<int>(std::strcspn(name, "\r\n"));
    return std::fprintf(file, "%d=%s ;%.*s\n", index, id, length, name) >= 0;
}

bool WriteTypes(FILE* file)
{
    // Only for an explicit dump. Visit each registry once in engine order.
    // Keep one-based positions, including gaps left by missing objects.
    const auto section = [file](const char* key, const auto& types) {
        if (std::fprintf(file, "[%s]\n", key) < 0) return false;
        for (int i = 0; i < types.Count(); ++i) {
            if (types[i] && !WriteType(file, i + 1, *types[i])) return false;
        }
        return std::fputc('\n', file) != EOF;
    };
    return section("Countries", HouseTypes) &&
        section("InfantryTypes", InfantryTypes) &&
        section("VehicleTypes", UnitTypes) &&
        section("AircraftTypes", AircraftTypes) &&
        section("BuildingTypes", BuildingTypes) &&
        section("TerrainTypes", TerrainTypes) &&
        section("SmudgeTypes", SmudgeTypes) &&
        section("OverlayTypes", OverlayTypes) &&
        section("Animations", AnimTypes) &&
        section("VoxelAnims", VoxelAnimTypes) &&
        section("Particles", ParticleTypes) &&
        section("ParticleSystems", ParticleSystemTypes) &&
        section("WeaponTypes", Weapons) &&
        section("SuperWeaponTypes", SuperWeaponTypes) &&
        section("Warheads", Warheads) &&
        section("Projectiles", BulletTypes);
}
}

bool DumpRulesTypes()
{
    // Publish only complete files. An unwritable destination must not abort
    // the game, truncate an earlier export or remove another process's file.
    wchar_t pending[64];
    swprintf_s(pending, L"DumpRulesTypes.%lu.tmp", GetCurrentProcessId());
    FILE* file = nullptr;
    if (_wfopen_s(&file, pending, L"wbx") != 0) return false;
    const bool written = WriteTypes(file) && !std::ferror(file);
    const bool closed = std::fclose(file) == 0;
    if (written && closed && MoveFileExW(pending, L"DumpRulesTypes.ini", MOVEFILE_REPLACE_EXISTING))
        return true;
    DeleteFileW(pending);
    return false;
}
}
