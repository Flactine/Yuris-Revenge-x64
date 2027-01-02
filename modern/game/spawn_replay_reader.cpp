// SPDX-License-Identifier: GPL-3.0-or-later
#define INCLUDE_COM
#include "always.h"
#include "../windows_file.h"
#include "game/spawn_archive.h"
#include "game/spawn_replay_format.h"
#include "geometry.h"
#include "session.h"
#include "game/spawn_replay_reader.h"
#include "../unicode_text.h"
#include <climits>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <string_view>
#include <utility>

namespace YR::Spawn::Replay {
namespace {
#pragma pack(push, 1)
struct Header {
    unsigned magic, version, size;
    int mode, uniqueID, seed, first, second, table[250];
    unsigned iniBytes, mapBytes, speed;
    std::int64_t timestamp;
    unsigned lastFrame, flags;
    std::uint64_t checkpointOffset;
    unsigned checkpointBytes;
    std::uint64_t statsOffset;
    unsigned statsBytes;
};
#pragma pack(pop)
struct FrameHeader { int frame, count; unsigned flags; };
static_assert(sizeof(Header) == 1084 && sizeof(FrameHeader) == 12);
static_assert(sizeof(EventClass) == 111 && offsetof(EventClass, Data) == 7);

enum : unsigned { Camera = 1, Selection = 2, Side = 4, CRC = 8, Extension = 16, Speed = 64 };

// ParseConfig has already validated the local name. Pin each parent against
// rename until the leaf is open. A nested junction must not escape the game.
HANDLE OpenLocal(const char* relative)
{
    if (!relative || !*relative || strlen(relative) >= MAX_PATH) return INVALID_HANDLE_VALUE;
    auto path = Unicode::Wide(relative);
    if (path.find_first_of(L":*?\"<>|\r\n\t") != path.npos) return INVALID_HANDLE_VALUE;
    const auto dot = path.rfind(L'.');
    if (dot == path.npos || (_wcsicmp(path.c_str() + dot, L".yrrp") &&
        _wcsicmp(path.c_str() + dot, L".yrpl"))) return INVALID_HANDLE_VALUE;
    struct Parents {
        HANDLE handles[MAX_PATH / 2];
        unsigned count = 0;
        ~Parents() { while (count) CloseHandle(handles[--count]); }
    } parents;
    for (size_t start = 0;;) {
        const auto end = path.find_first_of(L"\\/", start);
        const bool leaf = end == path.npos;
        const auto part = std::wstring_view(path).substr(start, end - start);
        if (part.empty() || part.front() == L'.' || part.back() == L'.' || part.back() == L' ')
            return INVALID_HANDLE_VALUE;
        if (!leaf) path[end] = 0;
        const HANDLE handle = YR::Win::OpenFileW(path.c_str(), leaf ? GENERIC_READ : FILE_READ_ATTRIBUTES,
            FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT |
            (leaf ? FILE_FLAG_SEQUENTIAL_SCAN : FILE_FLAG_BACKUP_SEMANTICS), nullptr);
        if (handle == INVALID_HANDLE_VALUE) return handle;
        BY_HANDLE_FILE_INFORMATION info{};
        if (GetFileType(handle) != FILE_TYPE_DISK || !GetFileInformationByHandle(handle, &info) ||
            (info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) ||
            bool(info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == leaf ||
            (leaf && info.nNumberOfLinks != 1)) {
            CloseHandle(handle);
            return INVALID_HANDLE_VALUE;
        }
        if (leaf) return handle;
        parents.handles[parents.count++] = handle;
        path[end] = L'\\';
        start = end + 1;
    }
}

// Only the transport envelope is checked here. Scenario-dependent validation
// (house, type and target IDs) belongs to the game queue after map loading.
bool ValidEnvelope(const EventClass& event, int frame, bool network)
{
    switch (event.Type) {
    case EventClass::TIMING:
        if (!network) return false;
        break;
    case EventClass::EMPTY: case EventClass::FRAMEINFO: case EventClass::FRAMESYNC:
    case EventClass::RESPONSE_TIME: case EventClass::PROCESS_TIME:
    case EventClass::MEGAFRAMEINFO: case EventClass::PACKET_TIMING: case EventClass::OPTIONS:
    case EventClass::ADDRESS_CHANGE: case EventClass::ADDPLAYER: case EventClass::PAGEUSER:
        return false;
    }
    if (event.Type >= EventClass::LAST_EVENT || reinterpret_cast<const unsigned char*>(&event)[1] ||
        event.Frame < 0 || event.Frame > frame) return false;
    static constexpr char zeros[sizeof(EventClass::EventData)]{};
    const unsigned n = EventClass::EventLength[event.Type];
    return n <= sizeof zeros && !memcmp(event.Data.DataBuffer + n, zeros, sizeof zeros - n);
}

struct Reader {
    HANDLE file = INVALID_HANDLE_VALUE;
    std::uint64_t remaining{};
    unsigned char block[32768];
    size_t index{}, length{};
    bool final{}, network{}, incompatible{}, localRules{};
    int next{}, last{};
    std::uint64_t session{},loadedModules{};
    DecodedFrame staged;
    Header header{};
    Archive::Index archive{};

    ~Reader() { if (file != INVALID_HANDLE_VALUE) CloseHandle(file); }

    bool Raw(void* data, DWORD size)
    {
        DWORD got;
        return ReadFile(file, data, size, &got, nullptr) && got == size;
    }

    bool HeaderAndInputs(Metadata& meta)
    {
        LARGE_INTEGER size{};
        auto& h = header;
        if (!GetFileSizeEx(file, &size) || !Raw(&h, sizeof h) || h.magic != 0x50525259 ||
            h.version != 1 || h.size != sizeof h || h.flags != 3 ||
            (h.mode != GAME_NORMAL && h.mode != GAME_IPX && h.mode != GAME_SKIRMISH) || h.uniqueID < 0 || h.uniqueID == INT_MAX ||
            unsigned(h.first) >= 250 || unsigned(h.second) >= 250 || h.speed > 6 || h.lastFrame >= INT_MAX ||
            !h.iniBytes || h.iniBytes > (1u << 20) || h.mapBytes > (32u << 20)) return false;

        const auto bytes = std::uint64_t(size.QuadPart);
        const auto offset = sizeof h + h.iniBytes + h.mapBytes;
        if (h.statsBytes > 32776 || bytes < offset + h.statsBytes ||
            h.statsOffset != (h.statsBytes ? bytes - h.statsBytes : 0)) return false;
        const auto end = bytes - h.statsBytes;
        if (h.checkpointBytes > Archive::MaxBytes || h.checkpointBytes > end - offset ||
            h.checkpointOffset != (h.checkpointBytes ? end - h.checkpointBytes : 0)) return false;
        remaining = end - offset - h.checkpointBytes;
        // An unknown or broken optional index does not invalidate a bounded frame stream.
        if (h.checkpointBytes >= sizeof archive) {
            LARGE_INTEGER at{};
            at.QuadPart = h.checkpointOffset;
            if (!SetFilePointerEx(file, at, nullptr, FILE_BEGIN) || !Raw(&archive, sizeof archive) ||
                !archive.Valid(h.checkpointBytes, int(h.lastFrame))) archive = {};
            at.QuadPart = sizeof h;
            if (!SetFilePointerEx(file, at, nullptr, FILE_BEGIN)) return false;
        }
        // At least one 12-byte header per frame, X64 marker, terminator and one stored block.
        if (remaining < 12ull * (h.lastFrame + 1) + sizeof(NativeMarker) + 12 + 5) return false;
        if (h.statsBytes) {
            LARGE_INTEGER pos{};
            pos.QuadPart = h.statsOffset;
            unsigned stat[2];
            if (h.statsBytes <= sizeof stat || !SetFilePointerEx(file, pos, nullptr, FILE_BEGIN) ||
                !Raw(stat, sizeof stat) || stat[0] != 0x54415453 || stat[1] != h.statsBytes - sizeof stat)
                return false;
            pos.QuadPart = sizeof h;
            if (!SetFilePointerEx(file, pos, nullptr, FILE_BEGIN)) return false;
        }
        network = h.mode == GAME_IPX; // The multiplayer queue records a pre-command CRC on every tick.
        meta.mode = h.mode;
        meta.uniqueID = h.uniqueID;
        meta.seed = h.seed;
        meta.first = h.first;
        meta.second = h.second;
        memcpy(meta.table, h.table, sizeof h.table);
        meta.speed = int(h.speed);
        last = meta.lastFrame = int(h.lastFrame);
        meta.ini.resize(h.iniBytes);
        meta.map.resize(h.mapBytes);
        return Raw(meta.ini.data(), h.iniBytes) && (!h.mapBytes || Raw(meta.map.data(), h.mapBytes));
    }

    // The x64 writer emits only byte-aligned, uncompressed RFC 1951 blocks.
    // The final one may be empty if the terminator filled the previous block.
    bool Refill()
    {
        unsigned char wire[5];
        if (final || remaining < sizeof wire || !Raw(wire, sizeof wire) || wire[0] > 1) return false;
        final = wire[0] != 0;
        const unsigned count = wire[1] | (unsigned(wire[2]) << 8);
        const unsigned inverse = wire[3] | (unsigned(wire[4]) << 8);
        remaining -= sizeof wire;
        if ((count ^ inverse) != 65535 || count > sizeof block || count > remaining ||
            (final ? count != remaining : count != sizeof block)) return false;
        remaining -= count;
        index = 0;
        length = count;
        return !count || Raw(block, count);
    }

    bool Take(void* out, size_t bytes)
    {
        auto* p = static_cast<unsigned char*>(out);
        while (bytes) {
            if (index == length && !Refill()) return false;
            const size_t available = length - index;
            const size_t n = bytes < available ? bytes : available;
            memcpy(p, block + index, n);
            index += n;
            p += n;
            bytes -= n;
        }
        return true;
    }

    bool Decode()
    {
        FrameHeader h;
        if (!Take(&h, sizeof h) || h.frame != next || unsigned(h.count) > 16384 ||
            (h.flags & ~(Camera | Selection | Side | CRC | Speed | Extension)) ||
            bool(h.flags & Extension) != (next == 0)) return false;
        staged.frame = next;
        staged.camera = (h.flags & Camera) != 0;
        staged.selection = (h.flags & Selection) != 0;
        staged.checksum = (h.flags & CRC) != 0;
        if (network && !staged.checksum) return false;
        staged.speed = -1;
        staged.x = staged.y = 0;
        staged.crc = 0;
        staged.ids.clear();
        staged.side.clear();
        if (staged.camera) {
            int xy[2];
            if (!Take(xy, sizeof xy) || xy[0] < -65536 || xy[0] > 65536 || xy[1] < -65536 || xy[1] > 65536)
                return false;
            staged.x = xy[0];
            staged.y = xy[1];
        }
        if (staged.selection) {
            unsigned count;
            if (!Take(&count, 4) || count > 4096) return false;
            staged.ids.resize(count);
            if (!Take(staged.ids.data(), count * 4)) return false;
            for (int id : staged.ids) if (id < 0) return false;
        }
        if (h.flags & Side) {
            unsigned count;
            if (!Take(&count, 4) || count > SideDetail::Limit) return false;
            staged.side.reserve(count);
            // Every untrusted record must be validated before publishing the frame.
            // The wire count bounds this necessary parse to 64 records per frame.
            for (unsigned i = 0; i < count; ++i) {
                SideRecord entry{};
                if (!Take(&entry, sizeof entry)) return false;
                // Cosmetic payload failures do not discard deterministic orders.
                if (entry.frame != next || !SideDetail::Valid(entry)) continue;
                SideDetail::Terminate(entry);
                staged.side.push_back(entry);
            }
        }
        if (staged.checksum && !Take(&staged.crc, 4)) return false;
        if ((h.flags & Speed) && (!Take(&staged.speed, 4) || unsigned(staged.speed) > 6)) return false;
        if (next == 0) {
            NativeMarker marker;
            if (!Take(&marker, sizeof marker)) return false;
            loadedModules=marker.Loaded();
            localRules = marker.tag == NativeMarker::Local;
            if (!marker.Compatible(network)) {
                incompatible = true;
                return false;
            }
        }
        staged.events.resize(h.count);
        if (!Take(staged.events.data(), staged.events.size() * sizeof(EventClass))) return false;
        for (const auto& ev : staged.events) if (!ValidEnvelope(ev, next, network)) return false;
        if (next != last) return true;
        FrameHeader stop;
        if (!Take(&stop, sizeof stop) || stop.frame != -1 || stop.count || stop.flags || index != length)
            return false;
        return final || (Refill() && final && !length);
    }
};
std::unique_ptr<Reader> current;
std::uint64_t sessionCounter{};
}

static bool StartReader(HANDLE file, Metadata& out, std::wstring& error)
{
    Close();
    error.clear();
    auto reader = std::make_unique<Reader>();
    reader->file = file;
    // Never recycle a bookmark identity, including after failed opens.
    if (sessionCounter == UINT64_MAX) {
        error = L"Replay reader session identities exhausted.";
        return false;
    }
    reader->session = ++sessionCounter;
    if (reader->file == INVALID_HANDLE_VALUE) {
        error = L"Cannot open the local replay. Check ReplayFile and avoid links and junctions.";
        return false;
    }
    Metadata meta;
    if (!reader->HeaderAndInputs(meta) || !reader->Decode()) {
        error = reader->incompatible
            ? L"Incompatible x64 replay protocol. Use the engine build that recorded this match."
            : L"Invalid or incomplete x64 YRRP recording. Only native x64 recordings are supported.";
        return false;
    }
    meta.localRules = reader->localRules;
    out = std::move(meta);
    current = std::move(reader);
    GameExtensions::ModuleProtocol::playback=current->loadedModules;
    return true;
}

bool Open(const char* relativeUtf8, Metadata& out, std::wstring& error)
{
    Close();
    return StartReader(OpenLocal(relativeUtf8), out, error);
}

bool Rewind(Metadata& out, std::wstring& error)
{
    if (!current || !SetFilePointerEx(current->file, LARGE_INTEGER{}, nullptr, FILE_BEGIN)) {
        Close();
        error = L"Cannot rewind the active replay.";
        return false;
    }
    const auto session = current->session;
    const auto handle = current->file;
    current->file = INVALID_HANDLE_VALUE;
    if (!StartReader(handle, out, error)) return false;
    current->session = session;
    return true;
}

bool ReadFrame(int expectedFrame, DecodedFrame& out, std::wstring& error, bool retainFinalBinding)
{
    error.clear();
    if (!current || expectedFrame != current->next || (expectedFrame && !current->Decode())) {
        Close();
        error = L"Invalid or out-of-sequence x64 replay frame " + std::to_wstring(expectedFrame) + L".";
        return false;
    }
    std::swap(out, current->staged);
    if (current->next++ == current->last) {
        if (retainFinalBinding) current.reset();
        else Close();
    }
    return true;
}

int EmbeddedFrame(int target) noexcept
{
    if (current && current->archive.count && Archive::Compression()) {
        for (unsigned i = current->archive.count; i; --i) {
            const auto frame = current->archive.entries[i-1].frame;
            if (frame <= target) return frame;
        }
    }
    return -1;
}

bool ReadEmbedded(int frame, Archive::Image& image, StreamCursor& cursor) try
{
    if (!current || frame <= 0 || frame > current->last || image.bytes) return false;
    auto& r = *current;
    auto pos = r.header.checkpointOffset + sizeof(Archive::Index);
    unsigned size = 0;
    for (unsigned i = 0; i < r.archive.count; ++i) {
        const auto& entry = r.archive.entries[i];
        if (entry.frame == frame) { size = entry.size; break; }
        pos += entry.size;
    }
    if (!size) return false;
    Archive::Buffer blob(size);
    LARGE_INTEGER original{}, at{};
    if (!SetFilePointerEx(r.file, {}, &original, FILE_CURRENT)) return false;
    at.QuadPart = pos;
    bool ok = SetFilePointerEx(r.file, at, nullptr, FILE_BEGIN) && r.Raw(blob.data(), size);
    Archive::Image candidate;
    if (!SetFilePointerEx(r.file, original, nullptr, FILE_BEGIN) || !ok ||
        !Archive::Decode(blob, &r.header, frame, candidate) || (candidate.info.Network() && !r.network)) return false;

    // Rebuild a session-local cursor from a logical offset. The x64 codec
    // stores full 32 KiB blocks with five-byte headers except for the last.
    const auto offset = candidate.info.streamOffset;
    const auto start = sizeof(Header) + r.header.iniBytes + r.header.mapBytes;
    const auto end = r.header.checkpointOffset;
    if (offset < 12ull * frame || offset >= end - start) return false;
    const auto blockStart = start + (offset / sizeof r.block) * (sizeof r.block + 5);
    if (blockStart >= end) return false;
    at.QuadPart = blockStart;
    Reader probe;
    probe.file = r.file;
    probe.remaining = end - blockStart;
    ok = SetFilePointerEx(r.file, at, nullptr, FILE_BEGIN) && probe.Refill();
    probe.index = size_t(offset % sizeof r.block);
    StreamCursor local;
    local.position = end - probe.remaining;
    local.remaining = probe.remaining;
    local.length = probe.length;
    local.index = probe.index;
    local.final = probe.final;
    local.session = r.session;
    local.next = frame;
    int tick{};
    ok = ok && probe.index < probe.length && probe.Take(&tick, sizeof tick) && tick == frame;
    probe.file = INVALID_HANDLE_VALUE;
    if (!SetFilePointerEx(r.file, original, nullptr, FILE_BEGIN) || !ok) return false;
    image = std::move(candidate);
    cursor = local;
    return true;
} catch (const std::bad_alloc&) { return false; }

bool CaptureCursor(StreamCursor& out, std::wstring& error)
{
    error.clear();
    out.session = 0;
    LARGE_INTEGER position{};
    if (!current || current->next == 0 ||
        !SetFilePointerEx(current->file, LARGE_INTEGER{}, &position, FILE_CURRENT)) {
        error = L"Cannot capture the active replay stream after a decoded frame.";
        return false;
    }
    out.position = std::uint64_t(position.QuadPart);
    out.remaining = current->remaining;
    out.index = current->index;
    out.length = current->length;
    out.next = current->next;
    out.final = current->final;

    out.session = current->session;
    return true;
}

bool ResumeCursor(const StreamCursor& cursor, std::wstring& error)
{
    error.clear();
    if (!current || !cursor.session || cursor.session != current->session ||
        cursor.next <= 0 || cursor.next > current->last ||
        cursor.index > cursor.length || cursor.length > sizeof current->block ||
        cursor.position > INT64_MAX) {
        error = L"Invalid or expired replay stream cursor.";
        return false;
    }
    LARGE_INTEGER position{};
    position.QuadPart = static_cast<LONGLONG>(cursor.position);
    position.QuadPart -= static_cast<LONGLONG>(cursor.length);
    if (cursor.position < cursor.length ||
        !SetFilePointerEx(current->file, position, nullptr, FILE_BEGIN) ||
        !current->Raw(current->block, static_cast<DWORD>(cursor.length))) {
        Close();
        error = L"Cannot resume the active replay stream.";
        return false;
    }
    current->remaining = cursor.remaining;
    current->index = cursor.index;
    current->length = cursor.length;
    current->next = cursor.next;
    current->final = cursor.final;

    return true;
}

void Close() { current.reset(); GameExtensions::ModuleProtocol::playback=0; }
}
