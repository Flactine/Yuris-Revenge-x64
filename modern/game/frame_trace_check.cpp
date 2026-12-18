// SPDX-License-Identifier: GPL-3.0-or-later
#include "frame_trace.h"
#include "random.h"
#include "skirmish_seed.h"

#include <array>
#include <cstring>
#include <new>
#include <string>

namespace {

bool CheckSkirmishSeed()
{
    if (SkirmishSeed::Parse("0") != 0U || SkirmishSeed::Parse("12345") != 12345U
        || SkirmishSeed::Parse("4294967295") != UINT32_MAX) return false;
    for (const auto text : {"", "-1", "+42", " 4", "12 ", "0x10", "1junk", "4294967296"}) {
        if (SkirmishSeed::Parse(text)) return false;
    }
    return true;
}

bool CheckRandomObservation()
{
    alignas(Random2Class) unsigned char storage[sizeof(Random2Class)];
    std::memset(storage, 0xA5, sizeof(storage));
    auto* observed = new (storage) Random2Class(12345);
    Random2Class control(12345);
    if (observed->Diagnostic_State_Hash() != control.Diagnostic_State_Hash()) return false;
    for (int i = 0; i < 2000; ++i) {
        const auto before = control.Diagnostic_State_Hash();
        // Repeated observation must not change the table, its cursor or output.
        if (observed->Diagnostic_State_Hash() != before
            || observed->Diagnostic_State_Hash() != before
            || (*observed)() != control()
            || (*observed)(-10, 25) != control(-10, 25)) return false;
    }
    observed->unknown_00 = true;
    const auto frozen = observed->Diagnostic_State_Hash();
    if (frozen == control.Diagnostic_State_Hash()) return false;
    for (int i = 0; i < 300; ++i) {
        if ((*observed)() != 0 || observed->Diagnostic_State_Hash() != frozen) return false;
    }
    observed->unknown_00 = false;
    const bool same = observed->Diagnostic_State_Hash() == control.Diagnostic_State_Hash()
        && (*observed)() == control();
    observed->~Random2Class();
    return same;
}

std::string Record(GameTrace::FrameState frame, const std::array<GameTrace::ObjectState, 2>& objects,
    const GameTrace::HouseState& house)
{
    std::FILE* file = nullptr;
    if (tmpfile_s(&file) != 0) return {};
    GameTrace::FrameWriter writer(file);
    const bool ok = writer.Begin(frame) && writer.Object(objects[0])
        && writer.Object(objects[1]) && writer.House(house) && writer.End();
    std::string result;
    if (ok) {
        std::rewind(file);
        char buffer[1024];
        const auto size = std::fread(buffer, 1, sizeof(buffer), file);
        if (!std::ferror(file)) result.assign(buffer, size);
    }
    std::fclose(file);
    return result;
}

bool CheckFrameRecords()
{
    const GameTrace::FrameState frame{123, 0x89abcdef, UINT64_C(0x1122334455667788), 2, 1, 3, 12345};
    const std::array<GameTrace::ObjectState, 2> objects{{
        {7, 8, 2, -10, 20, 30, 100, 5}, {9, 4, -1, 0, 1, -5, 0, 2}}};
    const GameTrace::HouseState house{4, 9550, 400, 8, 3, 8};
    const auto record = Record(frame, objects, house);
    if (record.empty()) return false;
    GameTrace::FrameSummary summary{};
    GameTrace::FrameWriter compact(summary);
    if (!compact.Begin(frame) || compact.End() || !compact.Object(objects[0]) ||
        !compact.Object(objects[1]) || compact.End() || !compact.House(house) ||
        !compact.End() || compact.End()) return false;
    std::FILE* file = nullptr;
    if (tmpfile_s(&file) != 0) return false;
    const bool written = summary.Write(file);
    std::rewind(file);
    char bytes[256];
    const auto size = std::fread(bytes, 1, sizeof bytes, file);
    std::fclose(file);
    if (!written || std::string(bytes, size) != record.substr(0, record.find("O 0")) +
        record.substr(record.find("E "))) return false;
    auto relocated = objects;
    auto relocatedHouse = house;
    if (record != Record(frame, relocated, relocatedHouse)) return false;
    relocated[0].health -= 1;
    if (record == Record(frame, relocated, house)) return false;
    relocated = {objects[1], objects[0]};
    if (record == Record(frame, relocated, house)) return false;
    for (auto field : {&GameTrace::HouseState::credits, &GameTrace::HouseState::buildStructure,
            &GameTrace::HouseState::buildingCount}) {
        relocatedHouse = house;
        ++(relocatedHouse.*field);
        if (record == Record(frame, objects, relocatedHouse)) return false;
    }
    auto otherFrame = frame;
    ++otherFrame.randomState;
    if (record == Record(otherFrame, objects, house)) return false;
    otherFrame = frame;
    otherFrame.outcomeFlags = 0;
    if (record == Record(otherFrame, objects, house)) return false;
    otherFrame = frame;
    ++otherFrame.seed;
    if (record == Record(otherFrame, objects, house)) return false;
    otherFrame = frame;
    otherFrame.objectCount = 1;
    if (!Record(otherFrame, objects, house).empty()) return false;
    otherFrame.objectCount = 3;
    if (!Record(otherFrame, objects, house).empty()) return false;
    otherFrame = frame;
    otherFrame.houseCount = 2;
    if (!Record(otherFrame, objects, house).empty()) return false;
    GameTrace::FrameWriter absent(nullptr);
    if (absent.Begin(frame) || absent.Object(objects[0]) || absent.House(house) || absent.End()) return false;
    // Explicit field text; addresses and compiler layout cannot enter this record.
    return record == "F2 123 89abcdef 1122334455667788 2 1 00000003 12345\n"
        "O 0 7 8 2 -10 20 30 100 00000005\n"
        "O 1 9 4 -1 0 1 -5 0 00000002\n"
        "H 0 4 9550 400 8 3 00000008\nE 64cd6d3321bcda91\n";
}

} // namespace

int main()
{
    static_assert(sizeof(void*) == 8);
    if (!CheckSkirmishSeed() || !CheckRandomObservation() || !CheckFrameRecords()) {
        std::fputs("x64 seed, frame trace or non-mutating RNG observation failed.\n", stderr);
        return 1;
    }
    std::puts("x64 frame trace: seed, stable fields, order, counts and non-mutating RNG observation passed.");
    return 0;
}
