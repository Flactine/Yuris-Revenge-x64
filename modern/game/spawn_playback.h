// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/spawn.h"
#include <span>

class EventClass;
namespace YR::Spawn::Replay {
struct DecodedFrame;
enum class Playback { Inactive, Offline, Multiplayer };
inline Playback playback = Playback::Inactive;
inline bool Playing() noexcept { return playback != Playback::Inactive; }
inline bool PlayingNetwork() noexcept { return playback == Playback::Multiplayer; }
bool PreparePlayback(Config& request, std::wstring& error);
void RestoreInitialState();
bool PrepareFrame(int frame);
const DecodedFrame& FrameData();
std::span<const EventClass> Events();
void CompleteFrame();
void Abort(const wchar_t* reason);
void ClosePlayback();
}
