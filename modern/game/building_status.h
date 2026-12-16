// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

class BuildingClass;
class RadioClass;

namespace BuildingStatus {
bool Can_Grind(const BuildingClass &site, const RadioClass &entrant);
bool Selected_Funds(const BuildingClass &site, int &amount);
}
