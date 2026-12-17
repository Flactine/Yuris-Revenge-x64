// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <span>

class EventClass;

namespace YR::Spawn::Replay {
// Offline playback only. Replaces local input with this tick's recorded orders.
bool Inject(std::span<const EventClass> orders, bool networkReplay = false);
// Match the network queue's random draws and verify periodic CRC samples.
bool AdvanceNetwork(unsigned expectedCRC);
}
