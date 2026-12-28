// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <memory>

class CCFileClass;
class FileClass;
struct AudioStreamer;

namespace YR::Music {
// The engine owns name resolution. The worker gets a physical, bounded range
// with its own cursor and never touches a mounted archive, mod DLL or Theme.
struct Source;
using Snapshot = std::shared_ptr<const Source>;
Snapshot GetSource(int index);
std::unique_ptr<FileClass> Open(const Source& source, bool& ogg);

struct ScanStats {
    unsigned hits{}, probes{}, recorded{};
    bool wrote{};
};
void BeginScan(int tracks);
bool Capture(int index, CCFileClass& file, bool ogg, float& seconds);
void Remember(int index, float seconds);
ScanStats EndScan();
void Clear();

enum class State { Legacy, Preparing, Started, Failed };
State Advance(AudioStreamer* stream, int index);
bool Cancel(AudioStreamer* stream);
bool TryStopFaded(AudioStreamer* stream);
void Shutdown();

struct PlaybackStats {
    unsigned queued{}, started{}, discarded{}, failed{}, busy{}, retries{};
    std::uint64_t maxQueueUs{}, maxPrepareUs{}, maxPublishUs{};
};
void ReportPlayback(const PlaybackStats& stats);
#if defined(YR_MUSIC_CHECK)
extern ScanStats lastScan;
extern void (*beforeOpen)();
#endif
}
