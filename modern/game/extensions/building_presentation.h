// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

class BuildingClass;

namespace GameExtensions::BuildingPresentation {
    int Turret(BuildingClass& site, int facing);
    bool LowPower(const BuildingClass& site);
    bool HideAlpha(const BuildingClass& site);
}
