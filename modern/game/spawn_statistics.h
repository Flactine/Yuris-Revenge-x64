// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/spawn.h"
#include <vector>

class HouseClass;
class PacketClass;

namespace YR::Spawn {
bool AppendTypeTotals(PacketClass& packet, HouseClass& h, char digit, std::vector<unsigned long>& scratch);
bool SaveStatisticsPacket(const std::string& packet);
bool ClientResultsRequested();
std::string ClientResults(const Config& config, int averageFPS);
void WriteClientResults(const Config& config, int averageFPS);
std::string StatisticsPacket(const Config& config, bool completed, unsigned seconds, int fps, int started);
}
