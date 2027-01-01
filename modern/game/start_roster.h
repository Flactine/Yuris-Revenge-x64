// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#pragma once
#include <vector>
class HouseClass;
class Coord;
class TechnoClass;
class TechnoTypeClass;

struct StartRoster {
    std::vector<TechnoTypeClass const *> Vehicles, Infantry;
    void Collect(HouseClass const &owner);
    TechnoTypeClass const *Pick(long long spent, long long budget) const;
    static int Average(std::vector<StartRoster> const &rosters, int fixed);
    static TechnoTypeClass const *Base(HouseClass const &owner);
    static TechnoClass *SpawnBase(HouseClass &owner, Coord const &waypoint);
};
