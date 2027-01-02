// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/spawn_replay.h"
#include "game/spawn_replay_format.h"
#include "game/spawn_archive.h"
#include "game/spawn_replay_messages.h"
#include "game/spawn_playback.h"
#include "game/spawn_replay_orders.h"
#include "game/spawn_replay_reader.h"
#include "game/yrpp_module_protocol.h"
#include "saveload.h"

static bool WriteCheckpointFixture()
{
    IStoragePtr storage;
    IStreamPtr stream;
    const std::string sample(72000, 'q');
    ULONG written{};
    return SUCCEEDED(StgCreateDocfile(L"slot.sav", STGM_CREATE | STGM_READWRITE | STGM_SHARE_EXCLUSIVE,
        0, &storage)) && SUCCEEDED(storage->CreateStream(L"CONTENTS",
        STGM_CREATE | STGM_READWRITE | STGM_SHARE_EXCLUSIVE, 0, 0, &stream)) &&
        SUCCEEDED(stream->Write(sample.data(), ULONG(sample.size()), &written)) &&
        written == sample.size() && SUCCEEDED(storage->Commit(0));
}

static bool CheckEmbeddedContents(ILockBytes* bytes)
{
    IStoragePtr storage;
    IStreamPtr stream;
    std::string data(72000, 0);
    ULONG read{};
    return bytes && SUCCEEDED(StgOpenStorageOnILockBytes(bytes, nullptr, STGM_READ | STGM_SHARE_EXCLUSIVE,
        nullptr, 0, &storage)) && SUCCEEDED(storage->OpenStream(L"CONTENTS", nullptr,
        STGM_READ | STGM_SHARE_EXCLUSIVE, 0, &stream)) &&
        SUCCEEDED(stream->Read(data.data(), ULONG(data.size()), &read)) &&
        read == data.size() && data == std::string(72000, 'q');
}

static bool ReadCheckpointFixture()
{
    using namespace YR::Spawn::Replay;
    Metadata meta;
    DecodedFrame decoded;
    StreamCursor cursor;
    Archive::Image image;
    std::wstring error;
    return Open("Replays\\test.yrrp", meta, error) && EmbeddedFrame(1) == 1 &&
        ReadEmbedded(1, image, cursor) && CheckEmbeddedContents(image.bytes) &&
        ResumeCursor(cursor, error) && ReadFrame(1, decoded, error) && decoded.frame == 1;
}

static bool CheckCheckpointProcess()
{
    if (wcsstr(GetCommandLineW(), L"--read-replay-checkpoint")) return false;
    wchar_t executable[MAX_PATH];
    const auto length = GetModuleFileNameW(nullptr, executable, MAX_PATH);
    if (!length || length >= MAX_PATH) return false;
    wchar_t command[] = L"fixture --read-replay-checkpoint";
    STARTUPINFOW startup{};
    startup.cb = sizeof startup;
    PROCESS_INFORMATION child{};
    if (!CreateProcessW(executable, command, nullptr, nullptr, FALSE, CREATE_NO_WINDOW,
        nullptr, nullptr, &startup, &child)) return false;
    CloseHandle(child.hThread);
    DWORD code{};
    const bool exited = WaitForSingleObject(child.hProcess, 30000) == WAIT_OBJECT_0;
    if (!exited) TerminateProcess(child.hProcess, 1);
    const bool ok = exited && GetExitCodeProcess(child.hProcess, &code) && !code;
    CloseHandle(child.hProcess);
    return ok;
}

static void SpawnReplayChecks()
{
    using namespace YR::Spawn;
    Config cfg;
    {
        // Throw during node construction, after the FIFO entry was reserved.
        struct FailingPayload {
            bool fail;
            explicit FailingPayload(bool value) : fail(value) {}
            FailingPayload(FailingPayload&& src) : fail(src.fail) {
                if (fail) throw std::bad_alloc{};
            }
        };
        Replay::KeyframeCache<FailingPayload> cache;
        cache.Reset(8);
        Check(cache.Insert(0, 10, 8, FailingPayload(false)) &&
            !cache.Insert(0, 20, 8, FailingPayload(true)) &&
            cache.Contains(0, 10) && cache.Size() == 1 && cache.Bytes() == 8 &&
            cache.Insert(0, 20, 8, FailingPayload(false)) &&
            !cache.Contains(0, 10) && cache.Contains(0, 20) && cache.Size() == 1,
            "failed keyframe allocation preserves FIFO, budget and next successful insertion");
    }
    {
        using Payload = std::unique_ptr<int>;
        Replay::KeyframeCache<Payload> cache;
        cache.Reset(30);
        auto manual = std::make_unique<int>(77);
        const auto at = [&](int seat, int target, int mark = -1) {
            const auto* value = cache.Best(seat, target, mark, &manual);
            return value ? **value : -1;
        };
        Check(cache.Insert(0, 80, 10, std::make_unique<int>(80)) &&
            cache.Insert(-1, 45, 10, std::make_unique<int>(45)) &&
            cache.Insert(0, 20, 10, std::make_unique<int>(20)) &&
            at(0, 15) == -1 && at(0, 60) == 20 && at(0, 80) == 80 && at(-1, 90) == 45 &&
            at(1, 100) == -1, "replay keyframe predecessor stays on the selected seat");
        Check(at(0, 80, 80) == 77 && at(0, 60, 55) == 77 && at(0, 80, 55) == 80 &&
            at(0, 60, 65) == 20, "newest usable checkpoint wins and manual bookmark breaks ties");
        auto rejected = std::make_unique<int>(7);
        Check(!cache.Insert(0, 20, 4, std::move(rejected)) && !cache.Insert(1, 18, 31, std::move(rejected)) &&
            !cache.Insert(8, 2, 1, std::move(rejected)) && !cache.Insert(0, 0, 1, std::move(rejected)) &&
            rejected && cache.Bytes() == 30 && cache.Size() == 3 && at(0, 80) == 80,
            "duplicate and oversized keyframes leave cache and caller intact");
        Check(cache.Insert(1, 100, 19, std::move(rejected)) && !cache.Contains(0, 80) &&
            !cache.Contains(-1, 45) && cache.Contains(0, 20) && cache.Bytes() == 29,
            "keyframe eviction follows insertion order across seats and rewinds");
        cache.Erase(1, 100);
        cache.Erase(1, 100);
        Check(cache.Bytes() == 10 && cache.Size() == 1 && at(0, 80) == 20,
            "a rejected checkpoint retires once without losing adjacent frames");
        cache.Reset(UINT64_MAX);
        Check(cache.Insert(0, 1, UINT64_MAX, std::make_unique<int>(1)) &&
            cache.Insert(0, 2, 1, std::make_unique<int>(2)) && cache.Bytes() == 1 && cache.Size() == 1,
            "keyframe accounting cannot wrap near the byte limit");
        for (int i = 3; i <= 130; ++i) cache.Insert(0, i, 1, std::make_unique<int>(i));
        Check(cache.Size() == 128 && at(0, 2) == -1 && at(0, 3) == 3 && at(0, 130) == 130,
            "automatic replay cache has a hard entry cap");
        cache.Reset(0);
        Check(!cache.Size() && !cache.Bytes() && !cache.Insert(0, 1, 1, std::make_unique<int>(1)),
            "closed replay releases and disables its cache");
    }
    {
        const int before = Frame;
        const auto rng = Scen->RandomNumber.Diagnostic_State_Hash();
        ILockBytesPtr backing;
        IStoragePtr partial;
        const bool created = SUCCEEDED(CreateILockBytesOnHGlobal(nullptr, TRUE, &backing)) &&
            SUCCEEDED(StgCreateDocfileOnILockBytes(backing, STGM_CREATE | STGM_READWRITE | STGM_SHARE_EXCLUSIVE,
                0, &partial)) && SUCCEEDED(partial->Commit(0));
        if (partial) partial.Release();
        {
            Replay::KeyframeFile file;
            IStoragePtr recovered;
            ILockBytesPtr bytes;
            if (created && file.Store(backing, UINT64_MAX)) bytes = file.Read();
            Check(bytes && SUCCEEDED(StgOpenStorageOnILockBytes(bytes, nullptr,
                STGM_READ | STGM_SHARE_EXCLUSIVE, nullptr, 0, &recovered)),
                "native structured storage reopens from an automatic disk keyframe");
        }
        Check(created && !Load_Replay_Checkpoint(backing) && !Save_Replay_Checkpoint(nullptr) &&
            Frame == before && Scen->RandomNumber.Diagnostic_State_Hash() == rng,
            "incomplete in-memory checkpoint rejected before modifying the scenario");
    }
    Replay::Navigation offlineNav;
    offlineNav.last = 500;
    offlineNav.Seek(24, 24);
    Check(!offlineNav.Seeking() && !offlineNav.restarting && !offlineNav.Switch(24, 1, cfg) &&
        !offlineNav.Switch(24, 8, cfg), "no restart for current frame or nonexistent offline seats");
    offlineNav.Seek(400, 230);
    Check(offlineNav.CanResume(230, 0) && offlineNav.CanResume(100, 0) &&
        !offlineNav.CanResume(250, 0) && !offlineNav.CanResume(100, -1) &&
        !offlineNav.CanResume(-1, 0), "checkpoint must precede the target on the same seat");
    offlineNav.Seek(100, 300);
    Check(!offlineNav.CanResume(200, 0) && !Replay::CaptureCheckpoint(0, 0, 60, false, false, {}) &&
        Replay::CheckpointFrame() == -1 && !Replay::TakeRestoredView(),
        "ordinary forward playback and inactive sessions never restore checkpoints");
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
    {
        // Isolate TMP so we can verify deletion without touching other files.
        wchar_t prior[32768]{}, here[MAX_PATH]{};
        const auto count = GetEnvironmentVariableW(L"TMP", prior, _countof(prior));
        const auto length = GetCurrentDirectoryW(_countof(here), here);
        if (count < _countof(prior) && length && length < _countof(here) &&
            SetEnvironmentVariableW(L"TMP", here)) {
            auto empty = [] {
                WIN32_FIND_DATAW data{};
                HANDLE search = FindFirstFileW(L"{*}", &data);
                if (search == INVALID_HANDLE_VALUE) return GetLastError() == ERROR_FILE_NOT_FOUND;
                FindClose(search);
                return false;
            };
            ILockBytesPtr backing;
            Replay::KeyframeFile file;
            constexpr char sample[] = "native checkpoint";
            constexpr DWORD size = sizeof(sample);
            ULONG written = 0;
            const bool ready = SUCCEEDED(CreateILockBytesOnHGlobal(nullptr, TRUE, &backing)) &&
                SUCCEEDED(backing->WriteAt({}, sample, size, &written)) && written == size;
            Check(ready && !file.Read() && !file.Store(backing, size - 1) && empty(),
                "oversized keyframes never touch disk");
            const auto stored = file.Store(backing, size);
            Check(stored == size && !empty(), "write exactly the lock bytes, not heap capacity");
            SetEnvironmentVariableW(L"TMP", (std::wstring(here) + L"\\missing").c_str());
            Check(!file.Store(backing, size), "missing temp directory rejects new cache image");
            SetEnvironmentVariableW(L"TMP", count ? prior : nullptr);
            if (backing) backing.Release();
            Replay::KeyframeCache<Replay::KeyframeFile> cache;
            cache.Reset(size);
            Check(cache.Insert(0, 10, stored, std::move(file)) && !file.Read(),
                "cache takes sole ownership of a temporary keyframe");
            const auto* saved = cache.Best(0, 10, -1, nullptr);
            for (int attempt = 0; attempt < 2; ++attempt) {
                ILockBytesPtr image;
                if (saved) image = saved->Read();
                char data[size]{};
                ULONG read = 0;
                Check(image && SUCCEEDED(image->ReadAt({}, data, size, &read)) &&
                    read == size && !memcmp(sample, data, size),
                    "repeated seeks rewind the same file after a failed replacement");
            }
            cache.Reset(0);
            Check(empty(), "reset removes temporary replay files");
        } else {
            Check(false, "isolate temporary replay cache");
        }
    }
    auto write = [](const char* path, const std::string& bytes) {
        FILE* f = nullptr;
        if (fopen_s(&f, path, "wb")) return false;
        const auto len = fwrite(bytes.data(), 1, bytes.size(), f);
        return !fclose(f) && len == bytes.size();
    };
    for (DWORD size : {32769u, 262145u}) {
        std::string bytes(size, 'x'), restored(size, '\0');
        bytes.back() = 'y';
        Replay::KeyframeFile copy;
        Check(write("slot.SAV", bytes) && !copy.CopySave(L"slot.SAV", size - 1) &&
            copy.CopySave(L"slot.SAV", size) == size && write("slot.SAV", "replaced") &&
            !copy.CopySave(L"slot.SAV", 1), "recording copies within quota and releases the save slot");
        auto image = copy.Read();
        ULONG read = 0;
        Check(image && SUCCEEDED(image->ReadAt({}, restored.data(), size, &read)) &&
            read == size && bytes == restored, "recording keeps the exact final partial block");
        DeleteFileW(L"slot.SAV");
    }
    auto read = [&] {
        FILE* f = nullptr;
        std::string bytes;
        if (!fopen_s(&f, cfg.replayFileOut, "rb")) {
            bytes.resize(131072);
            bytes.resize(fread(bytes.data(), 1, bytes.size(), f));
            fclose(f);
        }
        return bytes;
    };
    const std::string map = "[Map]\r\nTheater=SNOW\r\n";
    Check(write("spawn.ini", launch) && write("spawnmap.ini", map), "prepare isolated replay inputs");
    const auto savedSession = Session.Type;
    Session.Type = GAME_SKIRMISH;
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
        for (int i = 0; i < 298; ++i) Replay::Accept(order);
        order.Data.MegaMission = {};
        order.Data.MegaMission.Mission = MISSION_GUARD;
        order.Data.MegaMission.IsPlanningEvent = 6;
        order.Data.MegaMission.Whom = {101, RTTI_UNIT};
        order.Data.MegaMission.Follow = {104, RTTI_NONE};
        Replay::Accept(order);
        order.Data.MegaMission.Whom = {102, RTTI_UNIT};
        order.Data.MegaMission.Follow.ID = 103;
        Replay::Accept(order);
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
    const size_t events = first + 8 + sizeof(Replay::NativeMarker);
    const size_t next = events + 300 * 111;
    Check(final && pos == stats && u32(stream, 0) == 0 && u32(stream, 4) == 300 &&
        (flags & ~1u) == (2 | 8 | 16 | 64) && u32(stream, first) == 0x12345678 && u32(stream, first + 4) == 4 &&
        u32(stream, first + 8) == 24 && u32(stream, first + 12) == 0x05343658 &&
        NetworkProtocol::Matches_Build(u32(stream, first + 16)) &&
        stream.size() == next + 24 && stream[events] == EventClass::MEGAMISSION && stream[events + 1] == 0 &&
        stream[events + 2] == 2 && stream[events + 7] == char(0xcd) && stream[events + 30] == 0 &&
        u32(stream, next) == 1 && !u32(stream, next + 8) && u32(stream, next + 12) == 0xffffffffu,
        "raw DEFLATE blocks, sanitized accepted orders, unchanged view and replay terminator");
    Config playback;
    const std::string overlay = "[Settings]\nReplayFile=Replays/test.yrrp\nReplayFreeCamera=1\n"
        "ReplayPlaybackSpeed=60\nReplayShowSelections=0\nEnableReplayRecording=yes\n";
    Check(!ParseConfig(overlay + "LoadSaveGame=yes\n", playback, error) &&
        !ParseConfig("[Settings]\nReplayFile=test.yrrp\nReplayPlaybackSpeed=2001\n", playback, error) &&
        !ParseConfig(overlay + "ReplaySpectator=maybe\n", playback, error) &&
        !ParseConfig(overlay + "ReplayShroudEnabled=maybe\n", playback, error) &&
        !ParseConfig(overlay + "ReplayViewPlayer=one\n", playback, error) &&
        !ParseConfig(overlay + "ReplayKeyframeInterval=-1\n", playback, error) &&
        !ParseConfig(overlay + "ReplayKeyframeStorageLimitMB=oops\n", playback, error) &&
        ParseConfig(overlay, playback, error) && playback.replayKeyframeInterval == 0 &&
        playback.replayKeyframeStorageLimitMB == 512, "parse local replay options only");
    Check(write("spawnmap.ini", map + "x") && !Replay::PreparePlayback(playback, error) &&
        !Replay::Playing() && write("spawnmap.ini", map), "reject stale map without replacing it");
    const bool opened = Replay::PreparePlayback(playback, error);
    Check(opened && Replay::playback==Replay::Playback::Offline && Replay::FullMap() && !Replay::Spectating() && playback.mode == Mode::Skirmish && playback.aiPlayers == 1 &&
        !playback.writeStatistics && !playback.recordReplay && playback.disableSaveLoad && !playback.autoSaveInterval &&
        playback.replayPlaybackSpeed == 60 && playback.replayFreeCamera && !playback.replayShowSelections &&
        playback.gameSpeed == 4, "restore recorded lobby without recording or autosaving playback");
    if (opened) {
        const bool active = GameActive;
        GameActive = true;
        Scen->RandomNumber();
        Replay::RestoreInitialState();
        Check(Scen->RandomNumber.Diagnostic_State_Hash() == hash, "restore recording random state before map load");
        Check(Replay::PrepareFrame(0) && Replay::Events().size() == 300 &&
            Replay::Events().back().Type == EventClass::MEGAMISSION && Replay::FrameData().speed == 4 &&
            Replay::FrameData().crc == 0x12345678, "read recorded commands across block boundary");
        Replay::CompleteFrame();
        // Stand in for a loaded extension in the module-free replay fixture.
        GameExtensions::ModuleProtocol::playback = 123;
        Check(Replay::Playing() && Replay::PrepareFrame(1) && Replay::Events().empty() &&
            Replay::FrameData().speed == -1 && GameExtensions::ModuleProtocol::playback == 123,
            "preserve module binding through the last simulation tick");
        Replay::CompleteFrame();
        Check(!Replay::Playing() && !GameActive && !GameExtensions::ModuleProtocol::playback,
            "release module binding after the last simulation tick");
        GameActive = active;
        Replay::ClosePlayback();
    }
    Replay::Metadata meta;
    Replay::DecodedFrame decoded;
    Replay::StreamCursor cursor;
    Check(Replay::Open(cfg.replayFileOut, meta, error) &&
        !Replay::CaptureCursor(cursor, error) && cursor.NextFrame() == -1 &&
        Replay::ReadFrame(0, decoded, error) && decoded.events.size() == 300 &&
        decoded.events[298].Data.MegaMission.IsPlanningEvent == 6 &&
        decoded.events[299].Data.MegaMission.IsPlanningEvent == 6 &&
        decoded.events[298].Data.MegaMission.Follow.ID == 104 &&
        decoded.events[299].Data.MegaMission.Follow.ID == 103 &&
        Replay::CaptureCursor(cursor, error) && cursor.NextFrame() == 1 &&
        Replay::Rewind(meta, error) && Replay::ResumeCursor(cursor, error) &&
        Replay::ReadFrame(1, decoded, error) && decoded.frame == 1 && decoded.events.empty() &&
        !Replay::ResumeCursor(cursor, error),
        "restore next tick after a multi-block replay frame without repeating orders");
    Replay::StreamCursor empty;
    Check(!Replay::CaptureCursor(empty, error) && Replay::Open(cfg.replayFileOut, meta, error) &&
        !Replay::ResumeCursor(cursor, error) && Replay::ReadFrame(0, decoded, error) &&
        Replay::CaptureCursor(cursor, error) && !Replay::ReadFrame(0, decoded, error) &&
        !Replay::ResumeCursor(cursor, error),
        "end, reopening the same file and failed reads invalidate old bookmarks");
    const auto damage = [&](size_t at) {
        if (at >= bytes.size()) return false;
        auto bad = bytes;
        bad[at] ^= char(0xff);
        const bool rejected = write(cfg.replayFileOut, bad) && !Replay::Open(cfg.replayFileOut, meta, error);
        Replay::Close(); // A missed rejection must not lock the next fixture.
        return rejected;
    };
    const size_t base = 1084 + launch.size() + map.size() + 5;
    {
        auto previous = bytes;
        const unsigned shared = Replay::NativeMarker::Shared;
        if (base + first + 16 <= previous.size())
            memcpy(previous.data() + base + first + 12, &shared, sizeof shared);
        Check(write(cfg.replayFileOut,previous) && ParseConfig(overlay,playback,error) &&
            Replay::PreparePlayback(playback,error) && Replay::playback==Replay::Playback::LegacyOffline,
            "revision 4 uses the original shared-only extension set");
        Replay::ClosePlayback();
        Replay::NativeMarker local;
        local.tag=Replay::NativeMarker::Local;
        Check(local.Compatible(false) && !local.Compatible(true),"local rules forbidden on network recordings");
    }
    Check(damage(base + first + 28) && damage(base + first + 32),
        "reject configuration markers for a replay with no module owners");
    Check(damage(base + first + 20) && damage(base + first + 24),
          "native replay rejects a wrong module manifest before dispatch");
    Check(damage(base + first + 8) && damage(base + first + 16),
        "native replay rejects a wrong extension size or simulation protocol");
    {
        auto legacy = bytes;
        const unsigned oldMarker[]{4, 0x01343658};
        if (base + first + 8 + sizeof oldMarker <= legacy.size())
            memcpy(legacy.data() + base + first + 8, oldMarker, sizeof oldMarker);
        Check(write(cfg.replayFileOut, legacy) && !Replay::Open(cfg.replayFileOut, meta, error) &&
            error.find(L"Incompatible") != std::wstring::npos, "native replay rejects unversioned x64 orders before playback");
        Replay::Close();
    }
    // Both random cursors are in [0, 249]. Flipping the low byte can leave
    // another legal cursor, so corrupt their high bytes independently.
    Check(damage(4) && damage(27) && damage(31) && damage(base - 1) && damage(base + first + 12) &&
        damage(base + events) && damage(base + events + 100) && damage(stats + 4),
        "reject invalid version, cursors, block, native marker, event, padding and statistics");
    if (stats > 12 && stats <= bytes.size()) {
        auto bad = bytes;
        bad[stats - 1] = 1;
        Check(write(cfg.replayFileOut, bad) && Replay::Open(cfg.replayFileOut, meta, error) &&
            Replay::ReadFrame(0, decoded, error) && !Replay::ReadFrame(1, decoded, error),
            "invalid terminator withholds the last frame");
    }
    Check(write(cfg.replayFileOut, bytes) && Replay::Open(cfg.replayFileOut, meta, error) &&
        !Replay::ReadFrame(1, decoded, error), "reject seeking beyond initial frame");
    Replay::ClosePlayback();
    {
        Replay::Archive::Index index;
        index.count = 2;
        index.entries[0] = {10, 24};
        index.entries[1] = {15, 16};
        Check(index.Valid(sizeof index + 40, 15) && !index.Valid(sizeof index + 41, 15) &&
            !index.Valid(sizeof index + 39, 15) && !index.Valid(sizeof index + 40, 14),
            "archive entries exactly fill their envelope and precede the final tick");
        index.entries[1].frame = 10;
        Check(!index.Valid(sizeof index + 40, 15), "duplicate archive ticks rejected");
        index.count = Replay::Archive::Capacity + 1;
        Check(!index.Valid(sizeof index + 40, 15), "archive capacity checked before indexing");
        const auto file = cfg.replayFileOut;
        auto plays = [&](const std::string& data) {
            return write(file, data) && Replay::Open(file, meta, error) &&
                Replay::ReadFrame(0, decoded, error) && Replay::ReadFrame(1, decoded, error);
        };
        auto offsets = [](std::string& data, std::uint64_t start, unsigned size, std::uint64_t stat) {
            memcpy(data.data() + 1060, &start, 8);
            memcpy(data.data() + 1068, &size, 4);
            memcpy(data.data() + 1072, &stat, 8);
        };
        if (stats > 1084 && stats < bytes.size()) {
            auto junk = bytes;
            junk.insert(stats, 48, 'x');
            offsets(junk, stats, 48, stats + 48);
            Check(plays(junk), "unknown checkpoint archive leaves normal playback and statistics intact");
            offsets(junk, stats + 1, 48, stats + 48);
            Check(write(file, junk) && !Replay::Open(file, meta, error), "reject overlapping checkpoint and STAT");
            offsets(junk, stats, Replay::Archive::MaxBytes + 1, stats + 48);
            Check(write(file, junk) && !Replay::Open(file, meta, error), "reject oversized checkpoint archive");
        }
        const int priorFrame = Frame, priorSpeed = Options.GameSpeed;
        Options.GameSpeed = 4;
        // A result can outlive a failed recording. A new writer may even be
        // allocated at the same address and advance to the same frame.
        Replay::Snapshot(&cfg);
        Replay::Begin(&cfg);
        std::unique_ptr<NativeSave::AutoSaveCheckpoint> abandoned;
        if (Replay::Active()) {
            Replay::View();
            Replay::EndFrame(0);
            Frame = 1;
            abandoned = Replay::CaptureAutoSave();
            Check(abandoned && WriteCheckpointFixture(), "capture a checkpoint before recorder failure");
            if (abandoned) abandoned->Copy(L"slot.sav");
            DeleteFileW(L"slot.sav");
            Replay::EndFrame(0);
        }
        Check(!Replay::Active(), "failed recording drops its writer");
        Replay::Snapshot(&cfg);
        Replay::Begin(&cfg);
        if (Replay::Active()) {
            Replay::View();
            Replay::EndFrame(0);
            if (abandoned) abandoned->Publish();
            auto missing = Replay::CaptureAutoSave();
            Check(bool(missing), "an abandoned checkpoint cannot reserve a new recording's frame");
            if (missing) {
                missing->Copy(L"missing-checkpoint.sav");
                missing->Publish();
            }
            Replay::EndFrame(1);
            Replay::Finish();
            const auto clean = read();
            Check(clean.size() > 1084 && !u32(clean, 1068), "no stale or failed checkpoint in new recording");
        }
        Replay::Snapshot(&cfg);
        Replay::Begin(&cfg);
        if (Replay::Active()) {
            Replay::View();
            Replay::EndFrame(0);
            Frame = 1;
            Check(WriteCheckpointFixture(), "write a synchronous recording checkpoint");
            Replay::GameSaved(L"slot.sav");
            Check(write("slot.sav", "replacement"), "release the synchronous slot after staging");
            Replay::GameSaved(L"slot.sav");
            DeleteFileW(L"slot.sav");
            Replay::EndFrame(1);
            Replay::Finish();
            Replay::Archive::Image saved;
            Check(Replay::Open(file, meta, error) && Replay::ReadEmbedded(1, saved, cursor) &&
                CheckEmbeddedContents(saved.bytes), "synchronous recording keeps the first save for a frame");
            Replay::Close();
        }
        Frame = priorFrame;
        Replay::Snapshot(&cfg);
        Replay::Begin(&cfg);
        if (Replay::Active()) {
            Replay::View();
            EventClass order{};
            order.Type = EventClass::MEGAMISSION;
            order.ID = 2;
            order.Frame = 0;
            for (int i = 0; i < 300; ++i) Replay::Accept(order);
            Replay::EndFrame(0);
            if (Replay::Active()) {
                Frame = 1;
                Check(WriteCheckpointFixture(), "write isolated autosave slot");
                auto checkpoint = Replay::CaptureAutoSave();
                Check(bool(checkpoint), "capture replay metadata before advancing the simulation");
                Replay::View();
                Replay::EndFrame(1);
                Frame = 2;
                Options.GameSpeed = 1;
                if (checkpoint) checkpoint->Copy(L"slot.sav");
                Check(write("slot.sav", "replacement"), "release the original save slot after staging");
                if (checkpoint) checkpoint->Publish();
                DeleteFileW(L"slot.sav");
                Options.GameSpeed = 4;
                Replay::Statistics("sample");
                Replay::Finish();
            }
        }
        Frame = priorFrame;
        Options.GameSpeed = priorSpeed;
        const auto packed = read();
        const auto start = u32(packed, 1060), length = u32(packed, 1068);
        Check(start > 1084 && length > sizeof(Replay::Archive::Index) &&
            start + length == u32(packed, 1072) && packed.ends_with("sample"),
            "embedded save before intact STAT chunk");
        Replay::Archive::Image image;
        Check(Replay::Open(file, meta, error) && Replay::EmbeddedFrame(0) < 0 &&
            Replay::EmbeddedFrame(1) == 1 && Replay::ReadEmbedded(1, image, cursor) &&
            cursor.NextFrame() == 1 && Replay::ResumeCursor(cursor, error) &&
            Replay::ReadFrame(1, decoded, error) && decoded.frame == 1 && decoded.events.empty(),
            "resume a reopened replay at the first tick after a multi-block frame");
        Check(image.info.frame == 1 && image.info.speed == 4 && image.info.randomHash == hash &&
            CheckEmbeddedContents(image.bytes), "delayed publication preserves frame, speed, RNG, cursor and slot image");
        Replay::Close();
        Check(CheckCheckpointProcess(), "fresh process opens the embedded structured save and resumes the stream");
        if (length > sizeof(Replay::Archive::Index) && start + size_t(length) < packed.size()) {
            auto broken = packed;
            broken[start + sizeof(Replay::Archive::Index)] ^= 1;
            Replay::Archive::Image bad;
            Check(write(file, broken) && Replay::Open(file, meta, error) &&
                !Replay::ReadEmbedded(1, bad, cursor) && !bad.bytes &&
                Replay::ReadFrame(0, decoded, error) && Replay::ReadFrame(1, decoded, error),
                "damaged checkpoint falls back without consuming replay commands");
            Replay::Close();
            broken = packed;
            broken[1044] ^= 1;
            Check(write(file, broken) && Replay::Open(file, meta, error) &&
                !Replay::ReadEmbedded(1, bad, cursor), "checkpoint is bound to the recording header");
            Replay::Close();
        }
        Check(plays(bytes), "ordinary recording remains playable without checkpoints");
        Replay::Close();
    }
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
    // XNA copies the lobby (including host, peers and tunnel) into the launch
    // overlay. Only the embedded roster may enter the replay session.
    const auto room = std::string("[Settings]\nPlayerCount=3\nHost=True\nGameID=23\nSeed=99\n") +
        "Name=Local\nSide=1\nColor=5\nPort=2\nScenario=spawnmap.ini\nAIPlayers=1\n"
        "EnableReplayRecording=yes\nReplayFileOut=Replays/test.yrrp\nWriteStatistics=yes\n"
        "[Tunnel]\nIp=127.0.0.1\nPort=41000\n"
        "[Other1]\nName=Remote\nSide=0\nColor=1\nPort=4\nIp=0.0.0.0\n"
        "[Other2]\nName=Viewer\nSide=2\nColor=3\nPort=6\nIp=0.0.0.0\n"
        "[HouseCountries]\nMulti4=2\n[HouseColors]\nMulti4=6\n"
        "[IsSpectator]\nMulti2=yes\nMulti3=yes\n"
        "[SpawnLocations]\nMulti1=1\nMulti2=90\nMulti3=90\nMulti4=0\n";
    auto copied = room;
    copied.insert(copied.find("PlayerCount"), "ReplayFile=Replays/test.yrrp\nReplayPlaybackSpeed=30\n"
        "ReplayKeyframeInterval=750\nReplayKeyframeStorageLimitMB=96\n");
    copied.replace(copied.find("Name=Local"), 10, "Name=Stale");
    if (parse(room) && cfg.LiveNetwork() && write("spawn.ini", room) && ParseConfig(copied, playback, error)) {
        Check(!playback.LiveNetwork() && !playback.tunnelPort && !playback.recordReplay,
            "copied network overlay cannot establish a live session");
        Session.Type = GAME_IPX;
        const NativeSave::NetworkRecord stamp{0x12345678abcdef00ull, unsigned(cfg.players[0].house), 122, 1, 0x1234};
        Replay::Snapshot(&cfg);
        Replay::Begin(&cfg);
        if (Replay::Active()) {
            EventClass timing;
            memset(&timing, 0, sizeof timing);
            timing.Type = EventClass::FRAMEINFO;
            Replay::Accept(timing);
            timing.Type = EventClass::TIMING;
            timing.Data.Timing = {60, 15, 5};
            Replay::Accept(timing);
            Replay::Checksum(0x1234);
            Replay::EndFrame(0);
            const int oldFrame = Frame, oldSpeed = Options.GameSpeed;
            Frame = 1;
            Options.GameSpeed = 4;
            Check(WriteCheckpointFixture(), "write network checkpoint fixture");
            auto wrong = stamp;
            wrong.house = unsigned(cfg.players[1].house);
            Replay::GameSaved(L"slot.sav", &wrong);
            Replay::GameSaved(L"slot.sav");
            Replay::GameSaved(L"slot.sav", &stamp);
            DeleteFileW(L"slot.sav");
            Frame = oldFrame;
            Options.GameSpeed = oldSpeed;
            Replay::RecordChat(0, 4, L"\u961f\u53cb", L"\u96c6\u5408!");
            Replay::RecordTaunt(0, 0xf8);
            Replay::Checksum(0x4321);
            Replay::EndFrame(1);
            Replay::Finish();
        }
        Session.Type = GAME_SKIRMISH;
        const auto multiplayer = read();
        Replay::Archive::Image snapshot;
        Check(Replay::Open(cfg.replayFileOut, meta, error) && Replay::EmbeddedFrame(1) == 1 &&
            Replay::ReadEmbedded(1, snapshot, cursor) && snapshot.info.Network() &&
            snapshot.network.house == 2 && snapshot.network.match == stamp.match &&
            snapshot.network.map == stamp.map && snapshot.network.crc == stamp.crc &&
            snapshot.network.frame == 1 && CheckEmbeddedContents(snapshot.bytes) &&
            Replay::ResumeCursor(cursor, error) && Replay::ReadFrame(1, decoded, error) &&
            decoded.checksum && decoded.crc == 0x4321 && decoded.events.empty() && decoded.side.size() == 2,
            "reopen multiplayer recorder checkpoint and resume CRC and side messages exactly once");
        Replay::Close();
        if (multiplayer.size() > 1084 && u32(multiplayer, 1068) > sizeof(Replay::Archive::Index)) {
            auto broken = multiplayer;
            broken.back() ^= 1;
            Replay::Archive::Image rejected;
            Check(write(cfg.replayFileOut, broken) && Replay::Open(cfg.replayFileOut, meta, error) &&
                !Replay::ReadEmbedded(1, rejected, cursor) && !rejected.bytes &&
                Replay::ReadFrame(0, decoded, error) && decoded.crc == 0x1234 &&
                Replay::ReadFrame(1, decoded, error) && decoded.crc == 0x4321,
                "damaged network checkpoint leaves the original synchronized stream playable");
            Replay::Close();
            Check(write(cfg.replayFileOut, multiplayer), "restore network replay after damage test");
        }
        const bool ready = Replay::PreparePlayback(playback, error);
        Check(ready && Replay::PlayingNetwork() && playback.mode == Mode::Network && playback.HasRoster() && !playback.LiveNetwork() &&
            playback.playerCount == 3 && playback.aiPlayers == 1 && playback.gameID == 23 &&
            !wcscmp(playback.players[0].name, L"Local") && playback.players[0].house == 2 &&
            playback.players[1].house == 0 && playback.players[2].house == 1 &&
            playback.Observer(1) && playback.Observer(2) && !playback.Observer(0) &&
            playback.slots[0].start == 1 && playback.slots[3].start == 0 &&
            !playback.host && !playback.tunnelIp[0] && !playback.tunnelPort &&
            !playback.players[0].port && !playback.players[1].ip[0] && !playback.players[2].port &&
            !playback.recordReplay && !playback.writeStatistics && playback.disableSaveLoad &&
            playback.disableChat && playback.replayPlaybackSpeed == 30,
            "restore multiplayer ranks and multiple observers without live endpoints");
        auto& nav = Replay::navigation;
        Check(ready && nav.last == 1 && !nav.visible && !nav.Seeking() &&
            !nav.Switch(0, 0, playback) && !nav.Switch(0, 3, playback) && !nav.Switch(0, -2, playback),
            "only existing replay seats can request a switch");
        const auto beforeSeek = nav;
        Replay::SeekTo(0, 1);
        Check(nav.restarting && nav.CanResume(1, 0), "recorder can jump to embedded network save");
        nav.seat = 1;
        Replay::SeekTo(0, 1);
        Check(!nav.restarting, "other player cannot reuse recorder checkpoint");
        nav.seat = -1;
        Replay::SeekTo(0, 1);
        Check(!nav.restarting, "virtual observer cannot reuse recorder checkpoint");
        nav = beforeSeek;
        nav.Seek(0, INT64_MAX);
        Check(nav.target == 1 && !nav.restarting && !nav.Arrived(0) && nav.Arrived(1) && !nav.Seeking(),
            "forward seek clamps to the last tick and stops once");
        const std::string originalFile = playback.replayFile;
        strcpy_s(playback.replayFile, "unrelated.yrrp");
        nav.overrideFPS = 90;
        nav.paused = true;
        Check(ready && nav.RequestStep(0, true) && nav.TakeTick(true) && Replay::PrepareFrame(0) &&
            Replay::FrameData().crc == 0x1234 && Replay::Events().size() == 1 && !nav.TakeTick(true),
            "stepping through a network replay reads the current orders once without jumping to a saved world");
        Check(nav.RequestStep(1, false) && nav.restarting && nav.target == 0 &&
            Replay::PreparePlayback(playback, error) && nav.paused && nav.overrideFPS == 90,
            "step back reopens the same stream with pause and speed intact");
        nav.restarting = false;
        Check(nav.Arrived(0) && !nav.TakeTick(true) && nav.RequestStep(0, true) &&
            nav.TakeTick(true) && Replay::PrepareFrame(0) && Replay::FrameData().crc == 0x1234 &&
            Replay::Events().size() == 1 && !nav.TakeTick(true),
            "step after rewind reproduces the original tick and command count");
        Check(ready && nav.Switch(1, 1, playback) && nav.restarting &&
            !nav.Arrived(1) && Replay::PreparePlayback(playback, error) && playback.ViewIndex() == 1 &&
            playback.replayFreeCamera && !playback.replayShowSelections && playback.replayPlaybackSpeed == 90 &&
            playback.replayKeyframeInterval == 750 && playback.replayKeyframeStorageLimitMB == 96 &&
            nav.paused && nav.target == 1, "seat switch rewinds the open handle with existing pause and speed");
        nav.restarting = false;
        Check(!nav.Arrived(0) && Replay::PrepareFrame(0) && Replay::FrameData().crc == 0x1234 &&
            Replay::Events().size() == 1 && nav.Arrived(1), "rebuild replays the same commands and checksums");
        nav.Seek(1, INT64_MIN);
        Check(nav.target == 0 && nav.restarting && Replay::PreparePlayback(playback, error) &&
            playback.ViewIndex() == 1, "backward seek retains seat and clamps to scenario start");
        nav.restarting = false;
        Check(nav.Arrived(0) && nav.Switch(0, -1, playback) && Replay::PreparePlayback(playback, error) &&
            Replay::Spectating() && Replay::FullMap(), "switch into the virtual spectator");
        nav.restarting = false;
        Check(nav.Arrived(0) && nav.Switch(0, 0, playback) && Replay::PreparePlayback(playback, error) &&
            !Replay::Spectating() && !playback.ViewIndex() && !playback.replayFreeCamera &&
            playback.replayShowSelections, "return to the recorder restores camera and selection preferences");
        nav.restarting = false;
        nav.Arrived(0);
        strcpy_s(playback.replayFile, originalFile.c_str());
        Check(ready && Replay::PrepareFrame(0) && Replay::CaptureCursor(cursor, error) &&
            Replay::Rewind(meta, error) && Replay::ResumeCursor(cursor, error) &&
            Replay::PrepareFrame(1) && Replay::FrameData().crc == 0x4321 &&
            Replay::FrameData().side.size() == 2 && Replay::Events().empty(),
            "resumed network frame keeps chat, taunt and CRC aligned");
        Check(Replay::PreparePlayback(playback, error), "reopen network fixture after bookmark test");
        Check(ready && Replay::PrepareFrame(0) && Replay::FrameData().crc == 0x1234 &&
            Replay::Events().size() == 1 && Replay::Events()[0].Type == EventClass::TIMING &&
            Replay::Events()[0].Data.Timing.MaxAhead == 15 &&
            Replay::PrepareFrame(1) && Replay::FrameData().crc == 0x4321 && Replay::Events().empty(),
            "read network checksums at their original ticks");
        Replay::ChatLine line;
        Check(ready && playback.replayShowChatAndBeacons && Replay::FrameData().side.size() == 2 &&
            !line.Read(Replay::FrameData().side[0], 4) && line.Read(Replay::FrameData().side[0], 5) &&
            !wcscmp(line.name, L"\u961f\u53cb") && !wcscmp(line.text, L"\u96c6\u5408!") &&
            Replay::FrameData().side[1].aux == 0xf8, "replay preserves UTF-16 chat and custom country taunts");
        Replay::ClosePlayback();
        auto watch = [&](const char* settings) {
            auto options = copied;
            options.insert(options.find("PlayerCount"), settings);
            return ParseConfig(options, playback, error) && Replay::PreparePlayback(playback, error);
        };
        Check(!watch("ReplayControlBar=invalid\n") && watch("ReplayControlBar=yes\n") &&
            playback.replayControlBar && nav.visible && !nav.paused && !nav.Seeking(),
            "control bar flag is validated and new playback clears navigation");
        Check(watch("ReplayShowChatAndBeacons=no\n") && !nav.visible && !playback.replayShowChatAndBeacons &&
            Replay::PrepareFrame(0) && Replay::PrepareFrame(1) && Replay::FrameData().crc == 0x4321,
            "hiding communications does not change frame alignment");
        Check(watch("ReplayViewPlayer=1\nReplayShroudEnabled=yes\n") &&
            playback.ViewIndex() == 1 && playback.players[playback.ViewIndex()].house == 0 &&
            playback.replayFreeCamera && !playback.replayShowSelections &&
            !Replay::FullMap() && !Replay::Spectating() && Replay::PrepareFrame(0) &&
            Replay::Events().size() == 1 && Replay::FrameData().crc == 0x1234,
            "Other1 retains its own shroud and the unmodified recorded orders");
        Check(watch("ReplayViewPlayer=2\nReplayShroudEnabled=yes\n") &&
            playback.ViewIndex() == 2 && Replay::FullMap(), "recorded observer always sees the full map");
        Check(watch("ReplayViewPlayer=3\n") && !playback.ViewIndex() &&
            !playback.replayFreeCamera && playback.replayShowSelections &&
            watch("ReplayViewPlayer=-1\n") && !playback.ViewIndex(),
            "AI and default indexes retain recorder camera and selections");
        Check(watch("ReplaySpectator=yes\nReplayViewPlayer=1\nReplayShroudEnabled=yes\n") &&
            Replay::Spectating() && Replay::FullMap() && !playback.ViewIndex() &&
            playback.replayFreeCamera && !playback.replayShowSelections &&
            playback.ShowOnObserverSidebar(0, true) && playback.ShowOnObserverSidebar(3, false) &&
            !playback.ShowOnObserverSidebar(1, true) && !playback.ShowOnObserverSidebar(2, true),
            "detached spectator overrides view and shroud without taking a slot");
        {
            const int oldLength = Map.Array.Length();
            constexpr int slot = 20 + 20 * MAP_CELL_W;
            if (oldLength <= slot) Map.Array.Resize(slot + 1);
            auto* oldCell = oldLength > slot ? Map.Array[slot] : nullptr;
            CellClass tile;
            tile.CellID = Cell(20, 20);
            tile.IsMapped = tile.IsVisible = false;
            tile.unknown_13C = 1;
            Map.Array[slot] = &tile;
            const Coord location(tile.CellID);
            const auto original = Session.MultiplayerObserver;
            Session.MultiplayerObserver = false;
            Check(Map.Is_Shrouded(location) && Map.Is_Under_Fog(location), "simulation retains visibility checks");
            {
                Replay::RenderScope draw(Session.MultiplayerObserver);
                { Replay::RenderScope nested(Session.MultiplayerObserver); }
                Check(Session.MultiplayerObserver && !Map.Is_Shrouded(location) && !Map.Is_Under_Fog(location) &&
                    !tile.IsMapped && !tile.IsVisible, "nested observer rendering does not reveal the actual cell");
            }
            Check(!Session.MultiplayerObserver && Map.Is_Shrouded(location) && Map.Is_Under_Fog(location),
                "render exit restores observer and shroud before the next simulation tick");
            Session.MultiplayerObserver = original;
            Map.Array[slot] = oldCell;
            if (oldLength <= slot) Map.Array.Resize(oldLength);
        }
        Replay::ClosePlayback();
        Check(!Replay::Spectating() && !Replay::FullMap() && !Replay::drawingFullMap,
            "playback exit restores ordinary visibility");
        if (multiplayer.size() > 1084 + room.size() + map.size() + 13) {
            auto wrongMode = multiplayer;
            wrongMode[12] = GAME_SKIRMISH;
            Check(write(cfg.replayFileOut, wrongMode) && !Replay::PreparePlayback(playback, error) &&
                !Replay::Playing(), "reject mismatched multiplayer header and embedded lobby");
            auto missing = multiplayer;
            missing[1084 + room.size() + map.size() + 5 + 8] &= ~8;
            Check(write(cfg.replayFileOut, missing) && !Replay::Open(cfg.replayFileOut, meta, error),
                "reject multiplayer frame without synchronization sample");
        }
        Replay::ClosePlayback();
    } else {
        Check(false, "prepare multiplayer replay fixture");
    }
    Check(parse(launch) && write("spawn.ini", launch) && write(cfg.replayFileOut, bytes),
        "restore offline recording fixture");

    // Keep the original no-side fixture above: it exercises legacy x64 recordings.
    Replay::RecordSide(Replay::SideRecord{}); // Inactive calls are harmless.
    Replay::Snapshot(&cfg);
    Replay::Begin(&cfg);
    if (Replay::Active()) {
        Replay::SideRecord entry{};
        entry.frame = -77; // The writer stamps the enclosing frame, not caller data.
        entry.type = Replay::SideType::Chat;
        entry.house = 7;
        entry.aux = 2;
        wchar_t name[24], text[128];
        for (auto& c : name) c = L'N';
        for (auto& c : text) c = L'T';
        memcpy(entry.name, name, sizeof name);
        memcpy(entry.text, text, sizeof text);
        Replay::RecordSide(entry);
        entry.type = Replay::SideType::Place;
        entry.aux = 2;
        entry.x = 800 * 256 - 1;
        entry.y = 256;
        entry.z = -123;
        Replay::RecordSide(entry);
        entry.type = Replay::SideType::Delete;
        Replay::RecordSide(entry);
        entry.type = Replay::SideType::Text;
        Replay::RecordSide(entry);
        entry.type = Replay::SideType::Taunt;
        entry.aux = YR::ECS::Country::Taunt(16, 8);
        Replay::RecordSide(entry);
        // Each invalid input must be dropped without poisoning this recording.
        entry.type = static_cast<Replay::SideType>(255);
        Replay::RecordSide(entry);
        entry.type = Replay::SideType::Delete;
        entry.aux = 3;
        Replay::RecordSide(entry);
        entry.aux = -1;
        Replay::RecordSide(entry);
        entry.aux = 0;
        entry.house = 8;
        Replay::RecordSide(entry);
        entry.house = -1;
        Replay::RecordSide(entry);
        entry.house = 0;
        entry.type = Replay::SideType::Place;
        entry.x = -1;
        Replay::RecordSide(entry);
        entry.type = Replay::SideType::Taunt;
        entry.aux = 256;
        Replay::RecordSide(entry);
        EventClass sideOrder;
        memset(&sideOrder, 0, sizeof sideOrder);
        sideOrder.Type = EventClass::MEGAMISSION;
        Replay::Accept(sideOrder);
        Replay::Checksum(0xabcdef01);
        Replay::EndFrame(0);
        entry.type = Replay::SideType::Chat;
        for (unsigned i = 0; i < 65; ++i) Replay::RecordSide(entry);
        Replay::EndFrame(1);
        Replay::EndFrame(2);
        Replay::Finish();
    }
    const auto sideBytes = read();
    bool sideRoundTrip = Replay::Open(cfg.replayFileOut, meta, error) &&
        Replay::ReadFrame(0, decoded, error) && decoded.side.size() == 5 &&
        decoded.crc == 0xabcdef01 && decoded.events.size() == 1 &&
        decoded.events[0].Type == EventClass::MEGAMISSION;
    if (sideRoundTrip) {
        const auto& chat = decoded.side[0];
        const auto& place = decoded.side[1];
        wchar_t name[24], text[128];
        memcpy(name, chat.name, sizeof name);
        memcpy(text, chat.text, sizeof text);
        sideRoundTrip = chat.frame == 0 && chat.house == 7 && chat.aux == 2 &&
            chat.type == Replay::SideType::Chat && name[0] == L'N' && !name[23] &&
            text[0] == L'T' && !text[127] && place.type == Replay::SideType::Place &&
            place.x == 800 * 256 - 1 && place.y == 256 && place.z == -123 &&
            decoded.side[2].type == Replay::SideType::Delete &&
            decoded.side[3].type == Replay::SideType::Text &&
            decoded.side[4].type == Replay::SideType::Taunt && decoded.side[4].aux == 0;
    }
    Check(sideRoundTrip && Replay::ReadFrame(1, decoded, error) && decoded.side.size() == 64 &&
        decoded.side[63].frame == 1 && Replay::ReadFrame(2, decoded, error) && decoded.side.empty(),
        "side channels round trip all types, terminate packed strings, cap at 64 and clear each frame");
    Replay::Close();
    // This fixture fits one stored block. Alter wire fields directly to exercise
    // the production reader independently of the writer's input validation.
    const size_t sideBase = 1084 + launch.size() + map.size() + 5;
    const size_t sideRecord = sideBase + 16;
    const auto invalidSide = [&](size_t offset, int value, bool structural = false) {
        auto bad = sideBytes;
        if (offset > bad.size() || bad.size() - offset < sizeof value) return false;
        memcpy(bad.data() + offset, &value, sizeof value);
        if (!write(cfg.replayFileOut, bad)) return false;
        if (structural) return !Replay::Open(cfg.replayFileOut, meta, error);
        const bool skipped = Replay::Open(cfg.replayFileOut, meta, error) &&
            Replay::ReadFrame(0, decoded, error) && decoded.side.size() == 4 &&
            decoded.crc == 0xabcdef01 && decoded.events.size() == 1 &&
            Replay::ReadFrame(1, decoded, error) && decoded.side.size() == 64;
        Replay::Close();
        return skipped;
    };
    Check(invalidSide(sideBase + 12, 65, true) && invalidSide(sideBase + 12, -1, true),
        "side reader rejects impossible counts");
    Check(invalidSide(sideRecord, 1) && invalidSide(sideRecord + 5, 8) &&
        invalidSide(sideRecord + 5, -1) && invalidSide(sideRecord + 9, -1) &&
        invalidSide(sideRecord + sizeof(Replay::SideRecord) + 9, 3) &&
        invalidSide(sideRecord + sizeof(Replay::SideRecord) + 9, -2) &&
        invalidSide(sideRecord + sizeof(Replay::SideRecord) + 13, MapLimits::Pitch * 256) &&
        invalidSide(sideRecord + 4 * sizeof(Replay::SideRecord) + 9, -1) &&
        invalidSide(sideRecord + 4 * sizeof(Replay::SideRecord) + 9, 0x100),
        "side reader skips invalid frame, house, color, slot, coordinate and taunt without losing alignment");
    auto automatic = sideBytes;
    const int freeSlot = -1;
    const size_t beaconSlot = sideRecord + sizeof(Replay::SideRecord) + 9;
    if (beaconSlot + sizeof freeSlot <= automatic.size())
        memcpy(automatic.data() + beaconSlot, &freeSlot, sizeof freeSlot);
    Check(write(cfg.replayFileOut, automatic) && Replay::Open(cfg.replayFileOut, meta, error) &&
        Replay::ReadFrame(0, decoded, error) && decoded.side.size() == 5 && decoded.side[1].aux == -1,
        "only beacon placement accepts the auto-assign slot");
    Replay::Close();
    auto unknownSide = sideBytes;
    if (sideRecord + 4 < unknownSide.size()) unknownSide[sideRecord + 4] = char(255);
    Check(write(cfg.replayFileOut, unknownSide) && Replay::Open(cfg.replayFileOut, meta, error) &&
        Replay::ReadFrame(0, decoded, error) && decoded.side.size() == 4 &&
        decoded.side[0].type == Replay::SideType::Place,
        "side reader skips unknown event type and retains following valid records");
    Replay::Close();
    auto unterminatedSide = sideBytes;
    const wchar_t nonzero = L'X';
    if (sideRecord + sizeof(Replay::SideRecord) <= unterminatedSide.size()) {
        memcpy(unterminatedSide.data() + sideRecord + 25 + 46, &nonzero, sizeof nonzero);
        memcpy(unterminatedSide.data() + sideRecord + 73 + 254, &nonzero, sizeof nonzero);
    }
    bool terminated = write(cfg.replayFileOut, unterminatedSide) &&
        Replay::Open(cfg.replayFileOut, meta, error) && Replay::ReadFrame(0, decoded, error) &&
        decoded.side.size() == 5;
    if (terminated) {
        wchar_t name[24], text[128];
        memcpy(name, decoded.side[0].name, sizeof name);
        memcpy(text, decoded.side[0].text, sizeof text);
        terminated = !name[23] && !text[127];
    }
    Check(terminated, "side reader terminates untrusted packed UTF-16 strings");
    Replay::Close();
    auto shortSide = sideBytes.substr(0, sideRecord + sizeof(Replay::SideRecord) - 1);
    if (shortSide.size() == sideRecord + sizeof(Replay::SideRecord) - 1) {
        const unsigned zero = 0, one = 1;
        const unsigned short length = static_cast<unsigned short>(shortSide.size() - sideBase);
        const unsigned short inverse = static_cast<unsigned short>(~length);
        // A complete stored block whose only side record is one byte short.
        shortSide[sideBase - 5] = 1;
        memcpy(shortSide.data() + sideBase - 4, &length, 2);
        memcpy(shortSide.data() + sideBase - 2, &inverse, 2);
        memcpy(shortSide.data() + 1052, &zero, 4);
        memset(shortSide.data() + 1072, 0, 12); // No STAT section.
        memcpy(shortSide.data() + sideBase + 12, &one, 4);
    }
    Check(write(cfg.replayFileOut, shortSide) && !Replay::Open(cfg.replayFileOut, meta, error),
        "side reader rejects a structurally truncated packed record");
    auto lateSide = sideBytes;
    const size_t secondSide = sideBase + 12 + 4 + 5 * sizeof(Replay::SideRecord) + 4 + sizeof(Replay::NativeMarker) + sizeof(EventClass);
    const int overflow = 65;
    if (secondSide + 16 <= lateSide.size()) memcpy(lateSide.data() + secondSide + 12, &overflow, 4);
    Check(write(cfg.replayFileOut, lateSide) && Replay::Open(cfg.replayFileOut, meta, error) &&
        Replay::ReadFrame(0, decoded, error) && !Replay::ReadFrame(1, decoded, error) &&
        decoded.frame == 0 && decoded.side.size() == 5 && !Replay::ReadFrame(1, decoded, error),
        "late malformed side block withholds the frame and clears reader state");
    Replay::Close();
    Check(write(cfg.replayFileOut, bytes), "restore original recording after side codec checks");
    DeleteFileW(L"spawnmap.ini");
    Replay::Snapshot(&cfg);
    Replay::Begin(&cfg);
    Check(!Replay::Active() && read() == bytes, "missing required map preserves previous replay");
    Check(write(cfg.replayFileOut, bytes.substr(0, bytes.size() / 2)) &&
        !Replay::Open(cfg.replayFileOut, meta, error), "truncated recording rejected before map load");
    Replay::ClosePlayback();

    // An archive campaign has no loose map or STAT chunk. Feed a real
    // recorded command from the reader to the normal game executor.
    const auto mission = std::string("[Settings]\nScenario=SOV01UMD.MAP\nIsSinglePlayer=yes\n") +
        "EnableReplayRecording=yes\nReplayFileOut=Replays/test.yrrp\n";
    Session.Type = GAME_NORMAL;
    if (parse(mission) && write("spawn.ini", mission) && ParseConfig(overlay, playback, error)) {
        HouseTypeClass country("RPLCAM");
        HouseClass owner(&country);
        owner.IsHuman = true;
        auto* player = PlayerPtr;
        const int savedFrame = Frame;
        PlayerPtr = &owner;
        Frame = 0;
        Replay::Snapshot(&cfg);
        Replay::Begin(&cfg);
        if (Replay::Active()) {
            EventClass order;
            memset(&order, 0, sizeof order);
            order.ID = static_cast<char>(owner.HeapID);
            order.Type = EventClass::DESTRUCT;
            Replay::Accept(order);
            Replay::EndFrame(0);
            Replay::Finish();
        }
        playback.replayViewPlayer = 1;
        playback.replayShroudEnabled = true;
        Check(Replay::PreparePlayback(playback, error) && playback.mode == Mode::Mission &&
            !playback.replayViewPlayer && !Replay::FullMap() &&
            !strcmp(playback.scenario, "SOV01UMD.MAP") && Replay::PrepareFrame(0) &&
            Replay::Inject(Replay::Events()) && owner.IsToDie, "execute native campaign recording without loose map");
        Replay::ClosePlayback();
        Frame = savedFrame;
        PlayerPtr = player;
    } else {
        Check(false, "prepare campaign recording fixture");
    }
    Session.Type = savedSession;
    DeleteFileA(cfg.replayFileOut);
    DeleteFileW(L"spawn.ini");
    RemoveDirectoryW(L"Replays");
    Check(SetCurrentDirectoryW(cwd) && RemoveDirectoryW(dir.c_str()), "clean isolated replay fixture");
}
