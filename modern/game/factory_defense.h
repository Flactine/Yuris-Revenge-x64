// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

class MissionClass;
class BuildingClass;

namespace FactoryDefense {
bool Armed(const MissionClass& actor);
void Tick(BuildingClass& site);
}
