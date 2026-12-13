// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "builtype.h"
#include "ccini.h"
#include <map>
#include <string>
#include <vector>

// Ares 3.0p1 new/buildings/tunnels. Keep rule declarations across map layers.
// The index is a load-time aid only. The type carries the effective limits.
namespace AresTunnels {
struct Less {
    bool operator()(std::string const &a, std::string const &b) const { return _stricmp(a.c_str(), b.c_str()) < 0; }
};
struct Definition { int Seats = 0; double MaxSize = 0; };
inline std::map<std::string, int, Less> Names;
inline std::vector<Definition> Types;
inline void Reset() { Names.clear(); Types.clear(); }
inline void Read(CCINIClass &ini)
{
    const int count = ini.Entry_Count("TunnelTypes");
    for (int i = 0; i < count; ++i) {
        char name[128]{};
        if (ini.Get_String("TunnelTypes", ini.Get_Entry("TunnelTypes", i), "", name, sizeof(name)) &&
            Names.try_emplace(name, int(Types.size()) + 1).second) Types.emplace_back();
    }
    // A map may override just the network section, leaving the entrances untouched.
    for (auto const &[name, id] : Names) {
        auto &type = Types[id - 1];
        type.Seats = ini.Get_Int(name.c_str(), "Passengers", type.Seats);
        type.MaxSize = ini.Get_Float(name.c_str(), "MaxSize", type.MaxSize);
    }
}
inline void Restore(BuildingTypeClass &type)
{
    auto const &t = type.Tunnel;
    if (!t.ID) return;
    type.SizeLimit = t.OldLimit;
    type.MaxPassengers = t.OldPassengers;
    type.PipScale = t.OldScale;
    type.UnitAbsorb = t.OldUnit;
    type.InfantryAbsorb = t.OldInfantry;
    type.IsCaptureable = t.OldCapture;
    type.ImmuneToPsionics = t.OldImmune;
}
inline void Configure(BuildingTypeClass &type, CCINIClass &ini)
{
    auto &t = type.Tunnel;
    if (ini.Is_Present(type.Name(), "SizeLimit")) type.HasEntranceLimit = true;
    if (ini.Is_Present(type.IniName, "Tunnel")) {
        char name[128]{};
        ini.Get_String(type.IniName, "Tunnel", "", name, sizeof(name));
        auto it = Names.find(name);
        t.ID = it == Names.end() ? 0 : it->second;
    }
    if (t.ID <= 0 || unsigned(t.ID) > Types.size() || type.IsTurretEquipped ||
        type.Weapons[0].Weapon || type.Weapons[1].Weapon || type.EliteWeapons[0].Weapon || type.EliteWeapons[1].Weapon) {
        t = {};
        return;
    }
    auto const &def = Types[t.ID - 1];
    t = { t.ID, def.MaxSize, type.SizeLimit, type.MaxPassengers, type.PipScale, type.UnitAbsorb,
          type.InfantryAbsorb, type.IsCaptureable, type.ImmuneToPsionics };
    type.MaxPassengers = def.Seats > 0 ? def.Seats : 0;
    // Without an explicit entrance limit the network's own threshold applies.
    if (!type.HasEntranceLimit && type.SizeLimit == 0) type.SizeLimit = def.MaxSize;
    type.PipScale = PIPSCALE_PASSENGERS;
    type.UnitAbsorb = type.InfantryAbsorb = type.ImmuneToPsionics = true;
    type.IsCaptureable = false;
}
}
