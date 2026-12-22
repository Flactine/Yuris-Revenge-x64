// SPDX-License-Identifier: GPL-3.0-or-later
// Included by stats.cpp in the native x64 build.
#include "unicode_text.h"
#include "../windows_file.h"
#include "debug_log.h"
#include <cstdio>

namespace YR::Spawn {
namespace {
constexpr std::string_view ResultsBegin = "\r\n[YR x64 client results v1]\r\n";
constexpr std::string_view ResultsEnd = "[End YR x64 client results v1]\r\n";
constexpr wchar_t DebugResultsPath[] = L"Debug\\debug.log";
const wchar_t* resultsPath = nullptr;

struct ResultsHandle {
    HANDLE value = INVALID_HANDLE_VALUE;
    ~ResultsHandle() { if (value && value != INVALID_HANDLE_VALUE) CloseHandle(value); }
};

// Pin the only permitted subdirectory while opening its leaf. OPEN_ALWAYS
// never truncates an existing log, including a link rejected below.
bool OpenResults(const wchar_t* path, ResultsHandle& file)
{
    ResultsHandle directory;
    if (path == DebugResultsPath) {
        if (!CreateDirectoryW(L"Debug", nullptr) && GetLastError() != ERROR_ALREADY_EXISTS) return false;
        directory.value = YR::Win::OpenFileW(L"Debug", FILE_READ_ATTRIBUTES, FILE_SHARE_READ, nullptr,
            OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
        BY_HANDLE_FILE_INFORMATION info{};
        if (!GetFileInformationByHandle(directory.value, &info)
            || !(info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
            || (info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) return false;
    }
    file.value = YR::Win::OpenFileW(path, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ, nullptr,
        OPEN_ALWAYS, FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    BY_HANDLE_FILE_INFORMATION info{};
    return GetFileInformationByHandle(file.value, &info) && info.nNumberOfLinks == 1
        && !(info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT));
}

bool SeekResults(HANDLE file, LONGLONG offset)
{
    LARGE_INTEGER where{};
    where.QuadPart = offset;
    return SetFilePointerEx(file, where, nullptr, FILE_BEGIN) != FALSE;
}

// The XNA parser reads from the beginning and accepts the first matching
// player. Locate our last marked block once per launch, even if another
// logger appended a suffix. Mapping avoids copying an entire debug log.
bool RetireResults(HANDLE file)
{
    LARGE_INTEGER size{};
    if (!GetFileSizeEx(file, &size)) return false;
    if (!size.QuadPart) return true;
    ResultsHandle mapping{CreateFileMappingW(file, nullptr, PAGE_READONLY, 0, 0, nullptr)};
    if (!mapping.value) return false;
    const auto bytes = static_cast<const char*>(MapViewOfFile(mapping.value, FILE_MAP_READ, 0, 0, 0));
    if (!bytes) return false;
    const std::string_view log(bytes, static_cast<size_t>(size.QuadPart));
    const auto footer = log.rfind(ResultsEnd);
    const auto start = footer == log.npos ? log.npos : log.rfind(ResultsBegin, footer);
    UnmapViewOfFile(bytes);
    CloseHandle(mapping.value);
    mapping.value = nullptr;
    if (start == log.npos) return true;
    const auto end = footer + ResultsEnd.size();
    // Eight 63-character names and all counters fit well inside 4 KiB.
    if (end - start > 4096 || !SeekResults(file, start)) return false;
    if (end == log.size()) return SetEndOfFile(file) != FALSE;
    // Preserve every subsequent debug byte and its offset.
    std::string blank(end - start, ' ');
    blank.back() = '\n';
    DWORD written = 0;
    return WriteFile(file, blank.data(), static_cast<DWORD>(blank.size()), &written, nullptr)
        && written == blank.size();
}
}

bool ClientResultsRequested()
{
    resultsPath = nullptr;
    if (secondaryInstance) return false;
    wchar_t name[64]{};
    GetPrivateProfileStringW(L"Settings", L"StatisticsLogFileName", L"", name, 64,
        L".\\Resources\\ClientDefinitions.ini");
    const wchar_t* path = nullptr;
    if (!_wcsicmp(name, DebugResultsPath) || !_wcsicmp(name, L"Debug/debug.log"))
        path = DebugResultsPath;
    else if (!_wcsicmp(name, L"TS.LOG")) path = L"TS.LOG";
    else if (!_wcsicmp(name, L"TI.LOG")) path = L"TI.LOG";
    else if (!_wcsicmp(name, L"DTA.LOG")) path = L"DTA.LOG";
    if (!path) return false;
    YR::DebugLog::Guard guard;
    ResultsHandle file;
    if (!OpenResults(path, file) || !RetireResults(file.value)) return false;
    resultsPath = path;
    return true;
}

std::string ClientResults(const Config& cfg, int averageFPS)
{
    // The client keys humans by their original lobby names and every AI
    // by "Computer". Resolve peer order to MultiN once (at most 8 slots).
    const wchar_t* names[8]{};
    if (cfg.mode == Mode::Network) {
        for (int i = 0; i < cfg.playerCount && i < 8; ++i) {
            const auto& peer = cfg.players[i];
            if (unsigned(peer.house) < 8) names[peer.house] = peer.name;
        }
    } else if (cfg.mode == Mode::Skirmish) {
        names[0] = cfg.name;
    }

    std::string text;
    text.reserve(2048);
    int index = 0;
    // MP_Tally_Scores keeps house order. Reuse its final score, including
    // the victory bonus, without advancing the scenario RNG a second time.
    for (int i = 0; i < Houses.Count() && index < 8; ++i) {
        const auto* h = Houses[i];
        if (!h || !h->Class || h->Class->IsMultiplayPassive ||
            (cfg.HasRoster() ? cfg.Observer(h->HeapID) : IsInitialObserver(h))) continue;
        const auto slot = unsigned(h->HeapID);
        const auto* name = slot < 8 ? names[slot] : nullptr;
        if (!name || !*name) name = h->IsHuman ? h->UIName : L"Computer";
        auto label = Unicode::Utf8(name);
        for (char& ch : label) if (ch == '\r' || ch == '\n') ch = ' ';
        const auto& tally = Session.Score[index++];
        const bool scored = index <= Session.NumScores && tally.Scheme == h->Scheme
            && !wcscmp(tally.Name, h->UIName);
        int kills = 0;
        if (scored) {
            kills = tally.Kills[0];
        } else {
            // Only when no score screen ran: sum its same 20 opponent buckets.
            for (int j = 0; j < 20; ++j) kills += h->UnitsKilled[j] + h->BuildingsKilled[j];
        }
        const int built = scored ? tally.Built[0] : h->PBQuantity.Total() + h->PUQuantity.Total()
            + h->PIQuantity.Total() + h->PAQuantity.Total();
        const int lost = scored ? tally.Lost[0] : h->UnitsLost + h->BuildingsLost;
        const int score = scored ? tally.Score[0] : (h->PointTotal > 0 ? h->PointTotal : 0);
        const bool won = scored ? tally.Wins > 0
            : !h->IsDefeated && !h->IsGiverUpper && !h->IsResigner && !h->LostConnection;
        const int economy = h->HarvestedCredits <= INT_MAX ? int(h->HarvestedCredits) : INT_MAX;
        text += label;
        char row[256];
        sprintf_s(row, ": %s\r\n Scheme: %d\r\n Lost = %d\r\n Kills = %d\r\n"
            " Built = %d\r\n Economy = %d\r\n Score = %d\r\n",
            won ? "Winner" : "Loser", h->Scheme, lost, kills, built, economy, score);
        text += row;
    }
    text += "Game loop finished. Average FPS = ";
    text += std::to_string(averageFPS);
    text += "\r\n";
    return text;
}

void WriteClientResults(const Config& cfg, int averageFPS)
{
    if (!resultsPath) return;
    const auto* path = resultsPath;
    resultsPath = nullptr;
    YR::DebugLog::Guard guard;
    ResultsHandle file;
    if (!OpenResults(path, file)) return;
    std::string block(ResultsBegin);
    block += ClientResults(cfg, averageFPS);
    block += ResultsEnd;
    LARGE_INTEGER size{};
    if (!GetFileSizeEx(file.value, &size) || !SeekResults(file.value, size.QuadPart)) return;
    DWORD written = 0;
    if (!WriteFile(file.value, block.data(), static_cast<DWORD>(block.size()), &written, nullptr)
        || written != block.size()) {
        if (SeekResults(file.value, size.QuadPart)) SetEndOfFile(file.value);
    }
}
}
