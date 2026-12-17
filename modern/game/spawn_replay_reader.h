// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "event.h"
#include "game/spawn_replay_side.h"
#include <string>
#include <vector>

namespace YR::Spawn::Replay {
struct Metadata {
    int mode{}, uniqueID{}, seed{}, first{}, second{}, table[250]{}, speed{}, lastFrame{};
    std::string ini, map;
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
bool ReadFrame(int expectedFrame, DecodedFrame& out, std::wstring& error);
void Close();
}
