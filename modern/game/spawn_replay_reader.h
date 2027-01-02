// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "event.h"
#include "game/spawn_replay_side.h"
#include <string>
#include <vector>
#include <cstdint>

namespace YR::Spawn::Replay {
struct Metadata {
    int mode{}, uniqueID{}, seed{}, first{}, second{}, table[250]{}, speed{}, lastFrame{};
    std::string ini, map;
    bool localRules{};
};

struct DecodedFrame {
    int frame{};
    bool camera{}, selection{}, checksum{};
    int x{}, y{}, speed = -1;
    unsigned crc{};
    std::vector<int> ids;
    std::vector<EventClass> events;
    std::vector<SideRecord> side;
};

// Open validates and buffers frame zero before returning the launch metadata.
// Read each frame exactly once in order. No partial frame is published on error.
bool Open(const char* relativeUtf8, Metadata& out, std::wstring& error);
// Rewind the same read-only file handle, without resolving a new path.
bool Rewind(Metadata& out, std::wstring& error);
// During simulation the final tick still needs its module binding until CompleteFrame.
bool ReadFrame(int expectedFrame, DecodedFrame& out, std::wstring& error, bool retainFinalBinding = false);
namespace Archive { struct Image; }
int EmbeddedFrame(int target) noexcept;
// In-memory stream bookmark, valid only in the current reader session. Capture
// after ReadFrame; restore the matching game checkpoint separately before resume.
// Fixed storage and constant work; no decoded events or game objects are retained.
class StreamCursor {
    friend bool ReadEmbedded(int, Archive::Image&, StreamCursor&);
    friend bool CaptureCursor(StreamCursor&, std::wstring&);
    friend bool ResumeCursor(const StreamCursor&, std::wstring&);
    std::uint64_t session{}, position{}, remaining{};
    size_t index{}, length{};
    int next{};
    bool final{};
public:
    int NextFrame() const noexcept { return session ? next : -1; }
};
bool ReadEmbedded(int frame, Archive::Image& image, StreamCursor& cursor);
bool CaptureCursor(StreamCursor& out, std::wstring& error);
bool ResumeCursor(const StreamCursor& cursor, std::wstring& error);
void Close();
}
