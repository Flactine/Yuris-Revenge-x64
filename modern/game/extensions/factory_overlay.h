// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "factory_bars.h"
class BuildingClass;
class TechnoClass;
class ShapeSet;
namespace GameExtensions::FactoryOverlay {
struct Bars {
    const ShapeSet* shape{};
    int frame{}, x{}, y{}, length{}, count{}, filled[2]{};
};
struct ExtraBars { Bars rows[3]; };
bool HasExtras();
int Extra(const TechnoClass&,ExtraBars&);
bool Available();
void Configure(const YR_SidebarConfigV2*);
bool Plan(const BuildingClass&, Bars&);
}
