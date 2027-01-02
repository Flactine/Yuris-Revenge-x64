// SPDX-License-Identifier: GPL-3.0-or-later
#define INCLUDE_COM
#include "always.h"
#include "../windows_file.h"
#include "debug_log.h"
#include "_rand.h"
#include "persistence/load_scenario.h"
#include "game/spawn_archive.h"
#include "game/spawn_replay_format.h"
#include "game/spawn_replay_controls.h"
#include "game/spawn_replay.h"
#include "game/spawn_save.h"
#include "../unicode_text.h"
#include "geometry.h"
#include "globals.h"
#include "goptions.h"
#include "scenario.h"
#include "session.h"
#include "_tactica.h"
#include "tactical.h"
#include "object.h"
#include "eventpacket.h"
#include <windows.h>
#include <array>
#include <ctime>
#include <memory>
#include <vector>

namespace YR::Spawn::Replay {
namespace {
#pragma pack(push, 1)
// YRReplayGame.cs reads this uncompressed v1 header by fixed offsets.
struct Header {
    unsigned magic = 0x50525259, version = 1, size = 1084;
    int mode, uniqueID, seed, first, second, table[250];
    unsigned iniBytes, mapBytes, speed;
    std::int64_t timestamp;
    unsigned lastFrame, flags = 2; // UpdatedStartingPositions, not yet finalized.
    std::uint64_t checkpointOffset;
    unsigned checkpointBytes;
    std::uint64_t statsOffset;
    unsigned statsBytes;
};
struct FrameHeader { int frame, count; unsigned flags; };
#pragma pack(pop)
static_assert(sizeof(Header) == 1084 && sizeof(FrameHeader) == 12);
static_assert(offsetof(Header, iniBytes) == 1032 && offsetof(Header, speed) == 1040 &&
    offsetof(Header, timestamp) == 1044 && offsetof(Header, lastFrame) == 1052 &&
    offsetof(Header, flags) == 1056 && offsetof(Header, statsOffset) == 1072);

enum : unsigned { Camera = 1, Selection = 2, Side = 4, CRC = 8, Extension = 16, Speed = 64 };
Header initial{};
bool ready = false;

struct Handle {
    HANDLE file = INVALID_HANDLE_VALUE;
    ~Handle() { if (file != INVALID_HANDLE_VALUE) CloseHandle(file); }
};

struct Writer {
    Handle output;
    Archive::Staging archive;
    int stagedFrame = 0;
    int recorderHouse = -1;
    std::uint64_t flushed = 0;
    Header header{};
    std::wstring name, pending;
    // RFC 1951 stored blocks. Batch small writes without a new codec DLL,
    // synchronous compression work, or buffering the entire game.
    std::array<unsigned char, 32768 + 5> block;
    unsigned used = 0;
    std::vector<std::array<unsigned char, sizeof(EventClass)>> events;
    std::vector<int> selection;
    std::vector<SideRecord> side;
    std::string stats;
    int last = -1, x = 0, y = 0, speed = -1;
    unsigned flags = 0, crc = 0;

    bool Write(const void* data, DWORD size)
    {
        DWORD written = 0;
        return WriteFile(output.file, data, size, &written, nullptr) && written == size;
    }

    bool Embed(const wchar_t* path, unsigned& size, unsigned limit)
    {
        Handle input{YR::Win::OpenFileW(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
            FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_SEQUENTIAL_SCAN, nullptr)};
        BY_HANDLE_FILE_INFORMATION info{};
        if (!GetFileInformationByHandle(input.file, &info) || info.nFileSizeHigh ||
            (info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) ||
            !info.nFileSizeLow || info.nFileSizeLow > limit) return false;
        size = info.nFileSizeLow;
        for (unsigned left = size; left;) {
            const DWORD want = left < block.size() ? left : DWORD(block.size());
            DWORD count;
            if (!ReadFile(input.file, block.data(), want, &count, nullptr) || count != want ||
                !Write(block.data(), count)) return false;
            left -= count;
        }
        return true;
    }

    bool Open(const Config& cfg)
    {
        if (cfg.LiveNetwork()) recorderHouse = cfg.players[0].house;
        const std::string path = cfg.replayFileOut;
        const auto slash = path.rfind('\\');
        if (slash != path.npos && !CheckClientDirectory(path.substr(0, slash).c_str(), true)) return false;
        name = Unicode::Wide(path);
        if (name.empty()) return false;
        pending = name + L"." + std::to_wstring(GetCurrentProcessId()) + L".part";
        output.file = YR::Win::OpenFileW(pending.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (output.file == INVALID_HANDLE_VALUE) return false;
        header = initial;
        if (!Write(&header, sizeof header) || !Embed(L"spawn.ini", header.iniBytes, 1u << 20)) return false;
        if (!_stricmp(cfg.scenario, "spawnmap.ini") && !Embed(L"spawnmap.ini", header.mapBytes, 32u << 20))
            return false;
        LARGE_INTEGER zero{};
        return SetFilePointerEx(output.file, zero, nullptr, FILE_BEGIN) && Write(&header, sizeof header) &&
            SetFilePointerEx(output.file, zero, nullptr, FILE_END);
    }

    bool Flush(bool final)
    {
        unsigned short length = static_cast<unsigned short>(used), inverse = static_cast<unsigned short>(~length);
        block[0] = final ? 1 : 0;
        memcpy(block.data() + 1, &length, 2);
        memcpy(block.data() + 3, &inverse, 2);
        const bool ok = Write(block.data(), used + 5);
        flushed += used;
        used = 0;
        return ok;
    }

    bool Append(const void* bytes, size_t count)
    {
        auto* data = static_cast<const unsigned char*>(bytes);
        while (count) {
            const size_t room = block.size() - 5 - used;
            const size_t n = count < room ? count : room;
            memcpy(block.data() + 5 + used, data, n);
            used += unsigned(n);
            data += n;
            count -= n;
            if (used == block.size() - 5 && !Flush(false)) return false;
        }
        return true;
    }

    bool FrameRecord(int frame)
    {
        if (frame < 0 || frame <= last) return false;
        if (last < 0) flags |= Extension;
        if (!side.empty()) flags |= Side;
        // Serialization must visit each pending record once to stamp the enclosing
        // frame. At most 64 records per frame; no game collections are queried.
        for (auto& entry : side) entry.frame = frame;
        const FrameHeader record{frame, int(events.size()), flags};
        const int camera[]{x, y}, count = int(selection.size());
        const int sideCount = int(side.size());
        // A standard length-prefixed extension identifies x64 event semantics.
        NativeMarker marker{};
        if (header.mode != GAME_IPX) marker.tag = NativeMarker::Local;
        if (!Append(&record, sizeof record) ||
            ((flags & Camera) && !Append(camera, sizeof camera)) ||
            ((flags & Selection) && (!Append(&count, 4) || !Append(selection.data(), count * 4))) ||
            ((flags & Side) && (!Append(&sideCount, 4) || !Append(side.data(), side.size() * sizeof(SideRecord)))) ||
            ((flags & CRC) && !Append(&crc, 4)) ||
            ((flags & Speed) && !Append(&speed, 4)) ||
            ((flags & Extension) && !Append(&marker, sizeof marker)) ||
            !Append(events.data(), events.size() * sizeof(EventClass))) return false;
        last = frame;
        flags = 0;
        events.clear();
        side.clear();
        return true;
    }

    bool Complete()
    {
        const FrameHeader end{-1, 0, 0};
        if (last < 0 || !Append(&end, sizeof end) || !Flush(true)) return false;
        LARGE_INTEGER zero{}, pos{};
        header.lastFrame = last;
        header.flags |= 1;
        static_assert(offsetof(Header, checkpointOffset) == Archive::BindingBytes);
        const auto packed = archive.Pack(&header, last);
        if (!packed.empty()) {
            if (!SetFilePointerEx(output.file, zero, &pos, FILE_CURRENT)) return false;
            if (Write(packed.data(), DWORD(packed.size()))) {
                header.checkpointOffset = pos.QuadPart;
                header.checkpointBytes = unsigned(packed.size());
            } else if (!SetFilePointerEx(output.file, pos, nullptr, FILE_BEGIN) ||
                !SetEndOfFile(output.file)) return false;
        }
        if (!stats.empty()) {
            const unsigned tag[]{0x54415453, unsigned(stats.size())}; // STAT
            if (!SetFilePointerEx(output.file, zero, &pos, FILE_CURRENT) ||
                !Write(tag, sizeof tag) || !Write(stats.data(), DWORD(stats.size()))) return false;
            header.statsOffset = pos.QuadPart;
            header.statsBytes = unsigned(sizeof tag + stats.size());
        }
        if (!SetFilePointerEx(output.file, zero, nullptr, FILE_BEGIN) || !Write(&header, sizeof header))
            return false;
        CloseHandle(output.file);
        output.file = INVALID_HANDLE_VALUE;
        if (MoveFileExW(pending.c_str(), name.c_str(), MOVEFILE_REPLACE_EXISTING)) return true;
        DeleteFileW(pending.c_str());
        return false;
    }

    ~Writer()
    {
        if (output.file != INVALID_HANDLE_VALUE) {
            CloseHandle(output.file);
            output.file = INVALID_HANDLE_VALUE;
            DeleteFileW(pending.c_str());
        }
    }
};
std::unique_ptr<Writer> writer;
// A failed recording can be replaced while an old save is still in flight.
std::uint64_t recordingId = 0;

void StopOnError()
{
    recording = false;
    writer.reset();
    YR::DebugLog::Message("CnCNet: replay recording stopped. Check the output path, frame limits and free space.\n");
}
}

void Snapshot(const Config* cfg)
{
    ready = false;
    if (!cfg || !cfg->recordReplay || cfg->mode == Mode::Load || Session.Play || !Scen ||
        !Scen->RandomNumber.Valid_State()) return;
    initial = Header{};
    initial.mode = int(Session.Type);
    initial.uniqueID = Scen->UniqueID;
    initial.seed = Seed;
    Scen->RandomNumber.Copy_Replay_State(initial.first, initial.second, initial.table);
    initial.speed = unsigned(Options.GameSpeed) <= 6 ? Options.GameSpeed : cfg->gameSpeed;
    initial.timestamp = std::time(nullptr);
    ready = true;
}

void Begin(const Config* cfg)
{
    recording = false;
    writer.reset();
    if (!ready || !cfg || !cfg->recordReplay || Session.Play) return;
    ready = false;
    writer = std::make_unique<Writer>();
    if (!writer->Open(*cfg)) return StopOnError();
    ++recordingId;
    selectionDirty = recording = true;
}

namespace {
std::unique_ptr<Archive::Point> CapturePoint(const NativeSave::NetworkRecord* network)
{
    // Never re-inject commands already executed in a partially simulated tick.
    if (!writer || !Scen || !Archive::Compression() || writer->header.mode != Session.Type ||
        !writer->events.empty() ||
        Frame <= writer->stagedFrame || writer->last != Frame - 1 ||
        unsigned(Options.GameSpeed) > 6 || !Scen->RandomNumber.Valid_State() ||
        !NonCriticalRandomNumber.Valid_State()) return {};
    if (network) {
        if (Session.Type != GAME_IPX || network->frame != unsigned(Frame) ||
            network->house != unsigned(writer->recorderHouse)) return {};
    } else if (writer->recorderHouse >= 0 ||
        (!NativeSave::IsOffline(Session.Type) && Session.Type != GAME_IPX)) return {};
    auto point = std::make_unique<Archive::Point>();
    auto& info = point->info;
    if (network) {
        point->network = *network;
        info.magic = Archive::NetworkMagic;
    }
    info.frame = Frame;
    info.streamOffset = writer->flushed + writer->used;
    info.randomHash = Scen->RandomNumber.Diagnostic_State_Hash();
    info.uniqueID = Scen->UniqueID;
    info.seed = Seed;
    info.speed = Options.GameSpeed;
    info.fps = Controls::RecordedFPS(info.speed);
    info.maxAhead = Session.MaxAhead;
    info.sendRate = Session.FrameSendRate;
    info.desiredFPS = Session.DesiredFrameRate;
    info.maxMaxAhead = Session.MaxMaxAhead;
    info.aheadStart = NewMaxAheadFrame1;
    info.aheadEnd = NewMaxAheadFrame2;
    NonCriticalRandomNumber.Copy_Replay_State(info.cosmeticFirst, info.cosmeticSecond, info.cosmetic);
    info.x = writer->x;
    info.y = writer->y;
    info.flags = (TacticalMap ? 1u : 0u) | 2u | (ScenarioClass::WasGameSaved ? 4u : 0u);
    info.count = unsigned(writer->selection.size());
    std::copy(writer->selection.begin(), writer->selection.end(), info.selected);
    return point;
}

struct RecordedSave final : NativeSave::AutoSaveCheckpoint {
    const std::uint64_t id = recordingId;
    std::unique_ptr<Archive::Point> point;

    explicit RecordedSave(std::unique_ptr<Archive::Point> captured) : point(std::move(captured)) {}

    void Copy(const wchar_t* path) noexcept override
    {
        point->info.rawSize = point->file.CopySave(path, Archive::MaxImage);
    }

    void Publish() noexcept override
    {
        if (!point || !point->info.rawSize || !writer || id != recordingId ||
            point->info.frame <= writer->stagedFrame) return;
        writer->stagedFrame = point->info.frame;
        writer->archive.Add(std::move(point));
    }
};
}

std::unique_ptr<NativeSave::AutoSaveCheckpoint> CaptureAutoSave() noexcept try
{
    auto point = CapturePoint(nullptr);
    if (!point) return {};
    return std::make_unique<RecordedSave>(std::move(point));
} catch (const std::bad_alloc&) {
    return {};
}

void GameSaved(const wchar_t* path, const NativeSave::NetworkRecord* network) try
{
    if (!path) return;
    auto point = CapturePoint(network);
    if (!point) return;
    RecordedSave staged(std::move(point));
    staged.Copy(path);
    staged.Publish();
} catch (const std::bad_alloc&) {
    // Optional acceleration must not turn a successful save into a failure.
}

void View()
{
    auto& out = *writer;
    if (TacticalMap) {
        const auto pos = TacticalMap->Get_Tactical_Position();
        if (out.last < 0 || out.x != pos.X || out.y != pos.Y) {
            out.flags |= Camera;
            out.x = pos.X;
            out.y = pos.Y;
        }
    }
    if (selectionDirty) {
        selectionDirty = false;
        out.flags |= Selection;
        out.selection.clear();
        // The reader has a 4096-ID visual limit. Never truncate actual orders.
        for (int i = 0; i < CurrentObject.Count() && i < 4096; ++i) {
            if (auto* object = CurrentObject[i]) out.selection.push_back(object->Fetch_ID());
        }
    }
    if (Options.GameSpeed != out.speed && unsigned(Options.GameSpeed) <= 6) {
        out.flags |= Speed;
        out.speed = Options.GameSpeed;
    }
}

void Accept(const EventClass& event)
{
    switch (event.Type) {
    case EventClass::TIMING:
        // Execute_DoList calls us after Execute has removed the fog allowance.
        // Preserve the effective delay for the synchronized win/loss timers.
        if (writer->header.mode != GAME_IPX) return;
        break;
    case EventClass::EMPTY: case EventClass::FRAMEINFO: case EventClass::FRAMESYNC:
    case EventClass::RESPONSE_TIME: case EventClass::PROCESS_TIME:
    case EventClass::MEGAFRAMEINFO: case EventClass::PACKET_TIMING: case EventClass::OPTIONS:
    case EventClass::ADDRESS_CHANGE: case EventClass::ADDPLAYER: case EventClass::PAGEUSER:
        return;
    }
    if (event.Type >= EventClass::LAST_EVENT || writer->events.size() >= 16384) return StopOnError();
    // Serialize only defined payload bytes. Never copy unused union storage,
    // pointer payloads or stale execution bits into a shareable replay.
    auto& bytes = writer->events.emplace_back();
    bytes[0] = event.Type;
    bytes[2] = static_cast<unsigned char>(event.ID);
    memcpy(bytes.data() + 3, &event.Frame, 4);
    memcpy(bytes.data() + 7, &event.Data, EventClass::EventLength[event.Type]);
}

void Checksum(unsigned crc)
{
    writer->flags |= CRC;
    writer->crc = crc;
}
void RecordSide(const SideRecord& record)
{
    if (!recording || !writer || writer->side.size() >= SideDetail::Limit || !SideDetail::Valid(record)) return;
    // Retain only the type's defined payload, never incidental caller storage.
    SideRecord clean{};
    clean.type = record.type;
    clean.house = record.house;
    clean.aux = record.aux;
    if (record.type == SideType::Place) {
        clean.x = record.x;
        clean.y = record.y;
        clean.z = record.z;
    }
    if (record.type == SideType::Chat) memcpy(clean.name, record.name, sizeof clean.name);
    if (record.type == SideType::Chat || record.type == SideType::Text)
        memcpy(clean.text, record.text, sizeof clean.text);
    SideDetail::Terminate(clean);
    writer->side.push_back(clean);
}
void EndFrame(int frame)
{
    if (!writer->FrameRecord(frame)) StopOnError();
}
void Statistics(std::string packet)
{
    // yrpp-spawner limits the optional STAT chunk to 32 KiB. The
    // standalone stats.dmp still supports the packet's full 16-bit length.
    if (packet.size() <= 0x8000) writer->stats = std::move(packet);
}
void Finish()
{
    if (!recording) return;
    recording = false;
    if (!writer->Complete()) return StopOnError();
    writer.reset();
}
}
