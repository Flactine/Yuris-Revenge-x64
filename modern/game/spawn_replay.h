// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/spawn.h"
class EventClass;

namespace YR::Spawn::Replay {
inline bool recording = false, selectionDirty = false;
inline bool Active() { return recording; }
inline void SelectionChanged() { if (recording) selectionDirty = true; }

void Snapshot(const Config* config = Current());
void Begin(const Config* config = Current());
void View();
void Accept(const EventClass& event);
void Checksum(unsigned crc);
void EndFrame(int frame);
void Statistics(std::string packet);
void Finish();
}
