// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/spawn.h"
#include "game/autosave.h"
#include <memory>
#include "game/spawn_replay_side.h"
class EventClass;
namespace NativeSave { struct NetworkRecord; }

namespace YR::Spawn::Replay {
inline bool recording = false, selectionDirty = false;
inline bool Active() { return recording; }
inline void SelectionChanged() { if (recording) selectionDirty = true; }

void Snapshot(const Config* config = Current());
void Begin(const Config* config = Current());
void View();
std::unique_ptr<NativeSave::AutoSaveCheckpoint> CaptureAutoSave() noexcept;
void GameSaved(const wchar_t* path, const NativeSave::NetworkRecord* network = nullptr);
void Accept(const EventClass& event);
void Checksum(unsigned crc);
void EndFrame(int frame);
void Statistics(std::string packet);
void Finish();
}
