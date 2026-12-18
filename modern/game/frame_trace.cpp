// SPDX-License-Identifier: GPL-3.0-or-later
#include "frame_trace.h"

namespace GameTrace {

static bool WriteHeader(std::FILE* output, const FrameState& frame)
{
    return std::fprintf(output, "F2 %d %08x %016llx %u %u %08x %u\n", frame.frame,
        frame.scenarioCrc, frame.randomState, frame.objectCount, frame.houseCount,
        frame.outcomeFlags, frame.seed) >= 0;
}

static bool WriteHash(std::FILE* output, std::uint64_t hash)
{
    return std::fprintf(output, "E %016llx\n", hash) >= 0;
}

bool FrameSummary::Write(std::FILE* file) const
{
    return WriteHeader(file, state) && WriteHash(file, hash);
}

void FrameWriter::Add(std::uint32_t value)
{
    for (unsigned byte = 0; byte < 4; ++byte) {
        hash = (hash ^ ((value >> (8 * byte)) & 0xff)) * UINT64_C(1099511628211);
    }
}

bool FrameWriter::Begin(const FrameState& frame)
{
    if ((!output && !summary) || active) return false;
    hash = UINT64_C(14695981039346656037);
    expectedObjects = frame.objectCount;
    expectedHouses = frame.houseCount;
    writtenObjects = 0;
    writtenHouses = 0;
    Add(2); // Schema version.
    Add(static_cast<std::uint32_t>(frame.frame));
    Add(frame.scenarioCrc);
    Add(static_cast<std::uint32_t>(frame.randomState));
    Add(static_cast<std::uint32_t>(frame.randomState >> 32));
    Add(frame.objectCount);
    Add(frame.houseCount);
    Add(frame.outcomeFlags);
    Add(frame.seed);
    if (summary) summary->state = frame;
    active = summary || WriteHeader(output, frame);
    return active;
}

bool FrameWriter::Object(const ObjectState& object)
{
    if (!active || writtenObjects >= expectedObjects) return false;
    Add(static_cast<std::uint32_t>(object.id));
    Add(static_cast<std::uint32_t>(object.type));
    Add(static_cast<std::uint32_t>(object.owner));
    Add(static_cast<std::uint32_t>(object.x));
    Add(static_cast<std::uint32_t>(object.y));
    Add(static_cast<std::uint32_t>(object.z));
    Add(static_cast<std::uint32_t>(object.health));
    Add(object.flags);
    if (!summary) active = std::fprintf(output, "O %u %d %d %d %d %d %d %d %08x\n", writtenObjects,
        object.id, object.type, object.owner, object.x, object.y, object.z,
        object.health, object.flags) >= 0;
    if (active) ++writtenObjects;
    return active;
}

bool FrameWriter::House(const HouseState& house)
{
    if (!active || writtenObjects != expectedObjects || writtenHouses >= expectedHouses) return false;
    Add(static_cast<std::uint32_t>(house.id));
    Add(static_cast<std::uint32_t>(house.credits));
    Add(house.harvestedCredits);
    Add(static_cast<std::uint32_t>(house.buildStructure));
    Add(static_cast<std::uint32_t>(house.buildingCount));
    Add(house.flags);
    if (!summary) active = std::fprintf(output, "H %u %d %d %u %d %d %08x\n",
        writtenHouses, house.id, house.credits, house.harvestedCredits,
        house.buildStructure, house.buildingCount, house.flags) >= 0;
    if (active) ++writtenHouses;
    return active;
}

bool FrameWriter::End()
{
    if (!active || writtenObjects != expectedObjects || writtenHouses != expectedHouses) return false;
    active = false;
    if (summary) {
        summary->hash = hash;
        return true;
    }
    return WriteHash(output, hash) && std::fflush(output) == 0;
}

} // namespace GameTrace
