// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <span>

class EventClass;

namespace YR::Spawn::Replay {
// Offline playback only. Replaces local input with this tick's recorded orders.
bool Inject(std::span<const EventClass> orders);
}
