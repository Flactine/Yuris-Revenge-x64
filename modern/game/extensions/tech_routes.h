// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>
#include <vector>
class CCINIClass;
class HouseClass;
class BuildingTypeClass;
namespace GameExtensions::AIIni {
class Layers;
}
namespace GameExtensions::TechRoutes {
void Configure(const AIIni::Layers& config);
void Clear();
int Key(const char* id);
bool Matches(const HouseClass&, int);
bool ValidKey(int);
bool Allows(const HouseClass&, const BuildingTypeClass&);
void Capture(std::vector<uint32_t>&);
bool Restore(const std::vector<uint32_t>&);
bool Validate(const std::vector<uint32_t>&, int&);
} // namespace GameExtensions::TechRoutes
