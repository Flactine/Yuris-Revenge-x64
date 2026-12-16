// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/spawn_replay.h"

static void SpawnReplayChecks()
{
    using namespace YR::Spawn;
    Config cfg;
    std::wstring error;
    const std::string settings = "[Settings]\nAIPlayers=1\nScenario=spawnmap.ini\n";
    const auto enabled = settings + "EnableReplayRecording=true\n";
    const auto launch = enabled + "ReplayFileOut=Replays/test.yrrp\n";
    auto parse = [&](const std::string& text) { return ParseConfig(text, cfg, error); };
    Check(parse(settings) && !cfg.recordReplay && parse(enabled) && cfg.recordReplay &&
        !strcmp(cfg.replayFileOut, "replay.yrrp") &&
        parse(enabled + "ReplayFileOut=local.yrpl\n") && !parse(settings + "EnableReplayRecording=maybe\n"),
        "client replay recording is opt-in and has a local default");
    Check(!parse(enabled + "ReplayFileOut=../x.yrrp\n") && !parse(enabled + "ReplayFileOut=CON.yrrp\n") &&
        !parse(enabled + "ReplayFileOut=save.ini\n") && !parse(enabled + "ReplayFileOut=D:/x.yrrp\n") &&
        !parse(enabled + "ReplayFileOut=a.yrrp:stream.yrrp\n") &&
        parse("[Settings]\nLoadSaveGame=yes\nSaveGameName=s.SAV\nEnableReplayRecording=1\n") && !cfg.recordReplay,
        "replay rejects devices, parent paths, alternate streams and unrelated output types, skips saves");
    if (!parse(launch) || strcmp(cfg.replayFileOut, "Replays\\test.yrrp")) {
        Check(false, "normalize replay directory");
        return;
    }

    wchar_t cwd[32768];
    const auto n = GetCurrentDirectoryW(_countof(cwd), cwd);
    const auto dir = L"yr-replay-test-" + std::to_wstring(GetCurrentProcessId());
    if (!n || n >= _countof(cwd) || !CreateDirectoryW(dir.c_str(), nullptr) || !SetCurrentDirectoryW(dir.c_str())) {
        Check(false, "create isolated replay fixture");
        return;
    }
    auto write = [](const char* path, const std::string& bytes) {
        FILE* f = nullptr;
        if (fopen_s(&f, path, "wb")) return false;
        const auto len = fwrite(bytes.data(), 1, bytes.size(), f);
        return !fclose(f) && len == bytes.size();
    };
    auto read = [&] {
        FILE* f = nullptr;
        std::string bytes;
        if (!fopen_s(&f, cfg.replayFileOut, "rb")) {
            bytes.resize(65536);
            bytes.resize(fread(bytes.data(), 1, bytes.size(), f));
            fclose(f);
        }
        return bytes;
    };
    const std::string map = "[Map]\r\nTheater=SNOW\r\n";
    Check(write("spawn.ini", launch) && write("spawnmap.ini", map), "prepare isolated replay inputs");
    const auto savedSpeed = Options.GameSpeed;
    Options.GameSpeed = 4;
    const auto hash = Scen->RandomNumber.Diagnostic_State_Hash();
    Replay::Snapshot(&cfg);
    Replay::Begin(&cfg);
    Check(Replay::Active() && read().empty(), "recording waits for finalization before publishing");
    if (Replay::Active()) {
        Replay::View();
        Replay::Checksum(0x12345678);
        EventClass order;
        memset(&order, 0xcd, sizeof order);
        order.Type = EventClass::FRAMEINFO;
        Replay::Accept(order);
        order.Type = EventClass::ADDPLAYER;
        Replay::Accept(order);
        order.Type = EventClass::MEGAMISSION;
        order.ID = 2;
        order.Frame = 0;
        order.IsExecuted = true;
        for (int i = 0; i < 300; ++i) Replay::Accept(order);
        Replay::EndFrame(0);
        if (Replay::Active()) {
            Replay::View();
            Replay::EndFrame(1);
            Replay::Statistics("sample");
            Replay::Finish();
        }
    }
    Options.GameSpeed = savedSpeed;
    Check(!Replay::Active() && Scen->RandomNumber.Diagnostic_State_Hash() == hash,
        "recording does not advance the simulation generator");
    const auto bytes = read();
    auto u32 = [](const std::string& data, size_t at) {
        unsigned result = 0;
        if (at <= data.size() && data.size() - at >= 4) memcpy(&result, data.data() + at, 4);
        return result;
    };
    const size_t stats = u32(bytes, 1072);
    Check(bytes.size() > 1084 && bytes.starts_with("YRRP") && u32(bytes, 4) == 1 &&
        u32(bytes, 8) == 1084 && u32(bytes, 1032) == launch.size() && u32(bytes, 1036) == map.size() &&
        u32(bytes, 1040) == 4 && u32(bytes, 1052) == 1 && u32(bytes, 1056) == 3 &&
        bytes.compare(1084, launch.size() + map.size(), launch + map) == 0 &&
        stats + 14 == bytes.size() && u32(bytes, 1080) == 14 && u32(bytes, stats) == 0x54415453 &&
        u32(bytes, stats + 4) == 6 && bytes.ends_with("sample"), "YRRP header, embedded launch files and STAT offsets");
    std::string stream;
    size_t pos = 1084 + launch.size() + map.size();
    bool final = false;
    while (!final && pos + 5 <= bytes.size()) {
        const unsigned tag = static_cast<unsigned char>(bytes[pos]);
        const unsigned pair = u32(bytes, pos + 1), len = pair & 65535u;
        if (tag > 1 || (pair >> 16) != (65535u ^ len) || pos + 5 + len > bytes.size()) break;
        stream.append(bytes, pos + 5, len);
        pos += 5 + len;
        final = tag == 1;
    }
    const unsigned flags = u32(stream, 8);
    const size_t selected = 12 + ((flags & 1) ? 8 : 0);
    const size_t first = selected + 4 + u32(stream, selected) * 4ull;
    const size_t events = first + 16;
    const size_t next = events + 300 * 111;
    Check(final && pos == stats && u32(stream, 0) == 0 && u32(stream, 4) == 300 &&
        (flags & ~1u) == (2 | 8 | 16 | 64) && u32(stream, first) == 0x12345678 && u32(stream, first + 4) == 4 &&
        u32(stream, first + 8) == 4 && u32(stream, first + 12) == 0x01343658 &&
        stream.size() == next + 24 && stream[events] == EventClass::MEGAMISSION && stream[events + 1] == 0 &&
        stream[events + 2] == 2 && stream[events + 7] == char(0xcd) && stream[events + 30] == 0 &&
        u32(stream, next) == 1 && !u32(stream, next + 8) && u32(stream, next + 12) == 0xffffffffu,
        "raw DEFLATE blocks, sanitized accepted orders, unchanged view and replay terminator");
    Replay::Snapshot(&cfg);
    Replay::Begin(&cfg);
    if (Replay::Active()) {
        Replay::EndFrame(1);
        Replay::EndFrame(1);
    }
    Check(!Replay::Active() && read() == bytes, "non-monotonic frame cancels only the new recording");
    HANDLE lock = CreateFileA(cfg.replayFileOut, GENERIC_READ, FILE_SHARE_READ, nullptr,
        OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    Replay::Snapshot(&cfg);
    Replay::Begin(&cfg);
    if (Replay::Active()) {
        Replay::EndFrame(0);
        Replay::Finish();
    }
    if (lock != INVALID_HANDLE_VALUE) CloseHandle(lock);
    Check(lock != INVALID_HANDLE_VALUE && read() == bytes, "locked replay target preserves prior match");
    DeleteFileW(L"spawnmap.ini");
    Replay::Snapshot(&cfg);
    Replay::Begin(&cfg);
    Check(!Replay::Active() && read() == bytes, "missing required map preserves previous replay");
    DeleteFileA(cfg.replayFileOut);
    DeleteFileW(L"spawn.ini");
    RemoveDirectoryW(L"Replays");
    Check(SetCurrentDirectoryW(cwd) && RemoveDirectoryW(dir.c_str()), "clean isolated replay fixture");
}
