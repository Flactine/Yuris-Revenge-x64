// SPDX-License-Identifier: GPL-3.0-or-later
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "music_catalog.h"
#include <windows.h>
#include <chrono>
#include <cmath>
#include <cstring>
#include <string>
#include <vector>
#include "always.h"
#include "ccfile.h"
#include "game/instance_state.h"
#if !defined(YR_MUSIC_CHECK)
#include "game/debug_log.h"
#endif

namespace YR::Music {
// No file names, offsets used for opening, or codecs are trusted from disk.
// Only reuse seconds after the real, currently selected member has matched.
struct Identity {
    DWORD volume, fileHigh, fileLow, sizeHigh, sizeLow;
    FILETIME created, modified;
    DWORD changeHigh, changeLow, offset, length, ogg;
};
struct Source {
    std::wstring path;
    Identity id{};
};
#if defined(YR_MUSIC_CHECK)
ScanStats lastScan;
void (*beforeOpen)();
#endif
namespace {
constexpr wchar_t CacheName[] = L"Cache\\music-duration-v1.bin";
constexpr int MaxTracks = 16384;
struct Record {
    Identity id;
    float seconds;
};
struct Header {
    DWORD magic = 0x3144554d; // MUD1
    DWORD count{}, checksum{};
};
static_assert(sizeof(Record) == 60 && sizeof(Header) == 12);
using Clock = std::chrono::steady_clock;
Clock::time_point scanStarted;
ScanStats stats;
std::vector<Snapshot> sources;
std::vector<Record> saved, current;

struct File {
    HANDLE value = INVALID_HANDLE_VALUE;
    ~File() { if (value != INVALID_HANDLE_VALUE) CloseHandle(value); }
    explicit operator bool() const { return value != INVALID_HANDLE_VALUE; }
    File(const File&) = delete;
    explicit File(HANDLE handle) : value(handle) {}
};

bool Identify(HANDLE handle, DWORD offset, DWORD length, bool ogg, Identity& id)
{
    BY_HANDLE_FILE_INFORMATION info{};
    FILE_BASIC_INFO basic{};
    if (!length || handle == INVALID_HANDLE_VALUE || !GetFileInformationByHandle(handle, &info) ||
        !GetFileInformationByHandleEx(handle, FileBasicInfo, &basic, sizeof(basic)) ||
        (!info.nFileIndexHigh && !info.nFileIndexLow) ||
        std::uint64_t(offset) + length > (std::uint64_t(info.nFileSizeHigh) << 32 | info.nFileSizeLow))
        return false;
    id = { info.dwVolumeSerialNumber, info.nFileIndexHigh, info.nFileIndexLow,
           info.nFileSizeHigh, info.nFileSizeLow, info.ftCreationTime, info.ftLastWriteTime,
           DWORD(basic.ChangeTime.HighPart), basic.ChangeTime.LowPart, offset, length, DWORD(ogg) };
    return true;
}

// Check the bounded metadata block once on read/write, never the songs.
DWORD Checksum(const std::vector<Record>& records)
{
    DWORD value = 2166136261u;
    const auto* bytes = reinterpret_cast<const unsigned char*>(records.data());
    for (size_t i = 0; i < records.size() * sizeof(Record); ++i)
        value = (value ^ bytes[i]) * 16777619u;
    return value;
}

void ReadCache()
{
    File file(CreateFileW(CacheName, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE,
                          nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr));
    Header h;
    DWORD bytes = 0;
    LARGE_INTEGER size{};
    if (!file || !GetFileSizeEx(file.value, &size) ||
        !ReadFile(file.value, &h, sizeof(h), &bytes, nullptr) || bytes != sizeof(h) ||
        h.magic != Header{}.magic || !h.count || h.count > MaxTracks ||
        size.QuadPart != sizeof(h) + h.count * sizeof(Record)) return;
    saved.resize(h.count);
    const DWORD length = DWORD(h.count * sizeof(Record));
    if (!ReadFile(file.value, saved.data(), length, &bytes, nullptr) ||
        bytes != length || Checksum(saved) != h.checksum) saved.clear();
}

bool WriteCache()
{
    if (Spawn::secondaryInstance || !stats.recorded || current.empty()) return false;
    const DWORD length = DWORD(current.size() * sizeof(Record));
    if (saved.size() == current.size() && !std::memcmp(saved.data(), current.data(), length)) return false;
    if (!CreateDirectoryW(L"Cache", nullptr) && GetLastError() != ERROR_ALREADY_EXISTS) return false;
    wchar_t temp[128];
    swprintf_s(temp, L"%s.%lu.%llu.tmp", CacheName, GetCurrentProcessId(), GetTickCount64());
    bool ok = false;
    {
        File file(CreateFileW(temp, GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr));
        if (!file) return false;
        Header h;
        h.count = DWORD(current.size());
        h.checksum = Checksum(current);
        DWORD bytes = 0;
        ok = WriteFile(file.value, &h, sizeof(h), &bytes, nullptr) && bytes == sizeof(h) &&
             WriteFile(file.value, current.data(), length, &bytes, nullptr) && bytes == length;
    }
    if (ok && MoveFileExW(temp, CacheName, MOVEFILE_REPLACE_EXISTING)) return true;
    DeleteFileW(temp);
    return false;
}

// RawFileClass::Read mutates Game::IsReadingAudioFile and CCFileClass calls
// game-owned resolvers. Neither is safe to use on the preparation thread.
class Member final : public FileClass {
    File file;
    DWORD base, length;
    int cursor{};
public:
    explicit Member(const Source& source)
        : file(CreateFileW(source.path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE,
                           nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr)),
          base(source.id.offset), length(source.id.length)
    {
        Identity now{};
        if (!file || !Identify(file.value, base, length, source.id.ogg != 0, now) ||
            std::memcmp(&source.id, &now, sizeof(now)) || Seek(0, SEEK_SET) != 0) Close();
        SkipCDCheck = true;
    }
    bool Is_Open() const override { return bool(file); }
    bool Is_Available(int) override { return Is_Open(); }
    int Size() override { return int(length); }
    int Seek(int pos, int dir) override {
        if (!file || (dir != SEEK_CUR && dir != SEEK_SET && dir != SEEK_END)) return -1;
        const auto next = std::int64_t(pos) + (dir == SEEK_CUR ? cursor : dir == SEEK_END ? Size() : 0);
        if (next < 0 || next > length) return -1;
        LARGE_INTEGER where{};
        where.QuadPart = base + next;
        if (!SetFilePointerEx(file.value, where, nullptr, FILE_BEGIN)) return -1;
        return cursor = int(next);
    }
    int Read(void* dest, int amount) override {
        if (!file || amount <= 0 || cursor >= Size()) return 0;
        DWORD got = 0;
        if (!ReadFile(file.value, dest, DWORD((std::min)(amount, Size() - cursor)), &got, nullptr)) return 0;
        cursor += int(got);
        return int(got);
    }
    void Close() override {
        if (file) CloseHandle(file.value);
        file.value = INVALID_HANDLE_VALUE;
    }
    const char* File_Name() const override { return "Music"; }
    const char* Set_Name(const char*) override { return nullptr; }
    int Create() override { return 0; }
    int Delete() override { return 0; }
    int Open(const char*, int) override { return 0; }
    int Open(int) override { return 0; }
    int Write(const void*, int) override { return 0; }
    void Error(int, int, const char*) override {}
};
}

void Clear()
{
    sources.clear();
    saved.clear();
    current.clear();
}

void BeginScan(int tracks)
{
    Clear();
    stats = {};
    scanStarted = Clock::now();
    if (tracks <= 0 || tracks > MaxTracks) return;
    try {
        sources.resize(tracks);
        current.resize(tracks);
        ReadCache();
    } catch (const std::bad_alloc&) { Clear(); }
}

// One lookup in the existing catalogue pass. A changed entry or a reordered
// playlist safely falls through to the original duration reader.
bool Capture(int index, CCFileClass& file, bool ogg, float& seconds)
{
    ++stats.probes;
    if (unsigned(index) >= sources.size()) return false;
    sources[index].reset();
    if (!file.Is_Open() || file.Is_Resident() || file.BiasStart < 0) return false;
    const auto handle = file.Get_File_Handle();
    const int size = file.Size();
    Identity id{};
    if (size <= 0 || !Identify(handle, file.BiasStart, size, ogg, id)) return false;
    try {
        auto source = std::make_shared<Source>();
        source->id = id;
        wchar_t path[1024];
        const DWORD n = GetFinalPathNameByHandleW(handle, path, DWORD(std::size(path)), FILE_NAME_OPENED);
        if (!n || n >= std::size(path)) return false;
        source->path.assign(path, n);
        sources[index] = std::move(source);
    } catch (const std::bad_alloc&) { return false; }
    if (unsigned(index) >= saved.size() || std::memcmp(&saved[index].id, &id, sizeof(id)) ||
        !std::isfinite(saved[index].seconds) || saved[index].seconds < 0 ||
        saved[index].seconds >= static_cast<float>(INT_MAX)) return false;
    seconds = saved[index].seconds;
    current[index] = saved[index];
    ++stats.hits;
    ++stats.recorded;
    return true;
}

void Remember(int index, float seconds)
{
    if (unsigned(index) >= sources.size() || !sources[index] || !std::isfinite(seconds) ||
        seconds < 0 || seconds >= static_cast<float>(INT_MAX)) return;
    current[index] = {sources[index]->id, seconds};
    ++stats.recorded;
}

ScanStats EndScan()
{
    stats.wrote = WriteCache();
    saved.clear();
    current.clear();
#if defined(YR_MUSIC_CHECK)
    lastScan = stats;
#else
    if (stats.probes) DebugLog::Write("music-catalog: probed=%u cached=%u parsed=%u recorded=%u wrote=%d elapsed_us=%lld",
        stats.probes, stats.hits, stats.probes - stats.hits, stats.recorded, int(stats.wrote),
        std::chrono::duration_cast<std::chrono::microseconds>(Clock::now() - scanStarted).count());
#endif
    return stats;
}

Snapshot GetSource(int index)
{
    return unsigned(index) < sources.size() && current.empty() ? sources[index] : nullptr;
}

std::unique_ptr<FileClass> Open(const Source& source, bool& ogg)
{
#if defined(YR_MUSIC_CHECK)
    if (beforeOpen) beforeOpen();
#endif
    ogg = source.id.ogg != 0;
    auto file = std::make_unique<Member>(source);
    if (!file->Is_Open()) return {};
    return file;
}

void ReportPlayback(const PlaybackStats& s)
{
#if !defined(YR_MUSIC_CHECK)
    if (s.queued) DebugLog::Write("music-prepare: queued=%u started=%u discarded=%u failed=%u busy=%u "
        "max_queue_us=%llu max_worker_us=%llu max_publish_us=%llu start_retries=%u", s.queued, s.started,
        s.discarded, s.failed, s.busy, s.maxQueueUs, s.maxPrepareUs, s.maxPublishUs, s.retries);
#endif
}
}
