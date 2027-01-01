// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <cstdio>

namespace GameTrace {

// Optional synchronous diagnostics. Borrowed only for one game-thread event.
inline std::FILE* effectEvents = nullptr;

struct FrameState {
    std::int32_t frame;
    std::uint32_t scenarioCrc;
    std::uint64_t randomState;
    std::uint32_t objectCount;
    std::uint32_t houseCount;
    std::uint32_t outcomeFlags;
    std::uint32_t seed;
};

struct ObjectState {
    std::int32_t id, type, owner, x, y, z, health;
    std::uint32_t flags;
};

struct HouseState {
    std::int32_t id, credits;
    std::uint32_t harvestedCredits;
    std::int32_t buildStructure, buildingCount;
    std::uint32_t flags;
};

// A diagnostic subset of state, not the network sync checksum or a save format.
// Object and house records use the order of their respective game lists.
struct FrameSummary {
    FrameState state;
    std::uint64_t hash;
    bool Write(std::FILE* file) const;
};

class FrameWriter {
public:
    explicit FrameWriter(std::FILE* output) : output(output) {}
    explicit FrameWriter(FrameSummary& result) : summary(&result) {}
    bool Begin(const FrameState& frame);
    bool Object(const ObjectState& object);
    bool House(const HouseState& house);
    bool End();
private:
    void Add(std::uint32_t value);
    std::FILE* output = nullptr;
    FrameSummary* summary = nullptr;
    std::uint64_t hash = 0;
    std::uint32_t expectedObjects = 0, writtenObjects = 0;
    std::uint32_t expectedHouses = 0, writtenHouses = 0;
    bool active = false;
};

// Enabled on first use by YR_X64_FRAME_TRACE=<output path>.
std::uint32_t Outcome();
// Open optional event streams before simulation. Frame snapshots stay at frame end.
void Begin();
void Capture_Frame(std::uint32_t beforeReplayCleanup=UINT32_MAX);
void Flush();

} // namespace GameTrace
