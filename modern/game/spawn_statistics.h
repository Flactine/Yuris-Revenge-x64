// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/spawn.h"

namespace YR::Spawn {
bool SaveStatisticsPacket(const std::string& packet);
bool ClientResultsRequested();
std::string ClientResults(const Config& config, int averageFPS);
void WriteClientResults(const Config& config, int averageFPS);
std::string StatisticsPacket(const Config& config, bool completed, unsigned seconds, int fps, int started);
}
