// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/spawn.h"
#include "game/spawn_replay_navigation.h"
#include <span>
#include <vector>

class EventClass;
namespace YR::Spawn::Replay {
struct DecodedFrame;
enum class Playback { Inactive, Offline, Multiplayer, LegacyOffline };
inline Playback playback = Playback::Inactive;
inline bool Playing() noexcept { return playback != Playback::Inactive; }
inline bool PlayingNetwork() noexcept { return playback == Playback::Multiplayer; }
inline int ViewNode(int count) noexcept
{
    const auto* config = PlayingNetwork() ? Current() : nullptr;
    const int index = config ? config->ViewIndex() : 0;
    return index < count ? index : 0;
}
inline bool spectator = false, revealMap = false;
inline bool Spectating() noexcept { return Playing() && spectator; }
inline bool FullMap() noexcept { return Playing() && revealMap; }

// Only the render stack may bypass visibility queries. Simulation, triggers
// and recorded commands always see the original cell flags.
inline bool drawingFullMap = false;
class RenderScope {
    bool previous = drawingFullMap;
    int* observer = nullptr;
public:
    explicit RenderScope(int& multiplayerObserver) noexcept
    {
        drawingFullMap = FullMap();
        // Existing cloak and insignia drawing consult this local UI flag.
        // Never promote or defeat a house to create a replay observer.
        if (Spectating() && !multiplayerObserver) {
            observer = &multiplayerObserver;
            multiplayerObserver = 1;
        }
    }
    ~RenderScope()
    {
        if (observer) *observer = 0;
        drawingFullMap = previous;
    }
    RenderScope(const RenderScope&) = delete;
    RenderScope& operator=(const RenderScope&) = delete;
};
// View deltas need a baseline when playback resumes between two changes.
struct CheckpointView {
    int x{}, y{}, fps{};
    bool camera{}, selection{};
    std::vector<int> ids;
};
bool CaptureCheckpoint(int x, int y, int fps, bool camera, bool selection, std::span<const int> ids);
int CheckpointFrame() noexcept;
void SeekTo(int frame, std::int64_t target);
bool CaptureAutoKeyframe(int x, int y, int fps, bool camera, bool selection, std::span<const int> ids);
bool TryRestoreCheckpoint(bool& loaded);
const CheckpointView* TakeRestoredView() noexcept;
bool PreparePlayback(Config& request, std::wstring& error);
void RestoreInitialState();
bool PrepareFrame(int frame);
const DecodedFrame& FrameData();
std::span<const EventClass> Events();
void CompleteFrame();
void Abort(const wchar_t* reason, const char* cause = "error");
void ClosePlayback();
}
