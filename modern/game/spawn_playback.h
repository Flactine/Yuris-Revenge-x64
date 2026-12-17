// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/spawn.h"
#include <span>

class EventClass;
namespace YR::Spawn::Replay {
struct DecodedFrame;
inline bool playing = false;
inline bool Playing() noexcept { return playing; }
bool PreparePlayback(Config& request, std::wstring& error);
void RestoreInitialState();
bool PrepareFrame(int frame);
const DecodedFrame& FrameData();
std::span<const EventClass> Events();
void CompleteFrame();
void Abort(const wchar_t* reason);
void ClosePlayback();
}
