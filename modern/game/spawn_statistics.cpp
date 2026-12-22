// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "../windows_file.h"
#include "debug_log.h"
#include "game/spawn_statistics.h"
#include "game/spawn_replay.h"
#include "game/spawn_playback.h"
#include "../unicode_text.h"
#include "geometry.h"
#include "globals.h"
#include "house.h"
#include "houstype.h"
#include "infatype.h"
#include "session.h"
#include "scenario.h"
#include "goptions.h"
#include "packet.h"
#include <windows.h>
#include <ctime>
#include <memory>

#include "spawn_results.inc"

namespace YR::Spawn {
namespace {
enum class Phase { Idle, Playing, Completed, Aborted };
Phase phase = Phase::Idle;
int startTime, averageFPS;

unsigned Outcome(const HouseClass& h, bool complete)
{
    if (!complete) return 8; // No final result, including a local early exit.
    if (h.LostConnection) return 2;
    if (h.IsGiverUpper || h.IsResigner) return 512 | 16;
    return h.IsDefeated ? 512 : 256;
}

// The original WOL sender converts live trackers in place and rebuilds them
// by walking world objects. Export network-order copies of the per-house
// counters instead. Only the used prefix of each 512-entry array is on wire.
void AddTotals(PacketClass& packet, HouseClass& h, char digit)
{
    unsigned long data[512];
    auto counts = [&](const char* prefix, int count, auto value) {
        int used = 0;
        for (int i = 0; i < count && i < 512; ++i) {
            const int n = value(i);
            data[i] = htonl(n);
            if (n) used = i + 1;
        }
        const char id[5]{prefix[0], prefix[1], prefix[2], digit};
        packet.Add_Field(id, data, used * 4);
    };
    auto tracker = [&](const char* key, UnitTrackerClass& source) {
        const auto values = source.Get_All_Totals();
        counts(key, source.Get_Unit_Count(), [values](int i) { return values[i]; });
    };
    tracker("INB", h.InfantryTotals);
    tracker("UNB", h.UnitTotals);
    tracker("PLB", h.AircraftTotals);
    tracker("BLB", h.BuildingTotals);
    tracker("INK", h.DestroyedInfantry);
    tracker("UNK", h.DestroyedUnits);
    tracker("PLK", h.DestroyedAircraft);
    tracker("BLK", h.DestroyedBuildings);
    tracker("BLC", h.CapturedBuildings);
    tracker("CRA", h.TotalCrates);
    counts("INL", InfantryTypes.Count(), [&](int i) {
        return InfantryTypes[i] && !InfantryTypes[i]->IsCivilian ? h.QuantityI(i) : 0;
    });
    counts("UNL", UnitTypes.Count(), [&](int i) { return h.QuantityU(i); });
    counts("PLL", AircraftTypes.Count(), [&](int i) { return h.QuantityA(i); });
    counts("BLL", BuildingTypes.Count(), [&](int i) { return h.QuantityB(i); });
}

}

bool SaveStatisticsPacket(const std::string& packet)
{
    if (packet.empty() || packet.size() > UINT16_MAX) return false;
    wchar_t path[48];
    swprintf_s(path, L"stats.%lu.tmp", GetCurrentProcessId());
    HANDLE file = YR::Win::OpenFileW(path, GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    bool ok = WriteFile(file, packet.data(), static_cast<DWORD>(packet.size()), &written, nullptr)
        && written == packet.size();
    CloseHandle(file);
    wchar_t output[48]=L"stats.dmp";
    if (secondaryInstance) swprintf_s(output,L"stats.%lu.dmp",GetCurrentProcessId());
    if (ok && MoveFileExW(path, output, MOVEFILE_REPLACE_EXISTING)) return true;
    DeleteFileW(path);
    return false;
}

std::string StatisticsPacket(const Config& cfg, bool completed, unsigned seconds, int fps, int started)
{
    static_assert(FIELD_HEADER_SIZE == 8 && sizeof(wchar_t) == 2 && sizeof(unsigned long) == 4);
    PacketClass packet;
    packet.Add_Field("IDNO", cfg.gameID);
    packet.Add_Field("GSKU", 0x2901u);
    packet.Add_Field("TRNY", 0u);
    packet.Add_Field("OOSY", static_cast<unsigned char>(Session.OutOfSync));
    packet.Add_Field("FINI", static_cast<unsigned char>(completed));
    packet.Add_Field("DURA", seconds);
    const auto& rules = Session.Options;
    packet.Add_Field("CRED", unsigned(rules.Credits));
    packet.Add_Field("SHRT", unsigned(!!rules.ShortGame));
    packet.Add_Field("SUPR", unsigned(!!rules.SWAllowed));
    packet.Add_Field("MODE", unsigned(rules.MPModeIndex));
    packet.Add_Field("BAMR", (rules.BuildOffAlly ? 2u : 0u) | (rules.MCVRedeploy ? 1u : 0u));
    packet.Add_Field("BASE", static_cast<unsigned char>(!!rules.Bases));
    packet.Add_Field("CRAT", unsigned(!!rules.Goodies));
    packet.Add_Field("AIPL", unsigned(rules.AIPlayers));
    packet.Add_Field("UNIT", unsigned(rules.UnitCount));
    wchar_t title[45]{};
    size_t length = wcsnlen(cfg.mapName, 44);
    if (length && IS_HIGH_SURROGATE(cfg.mapName[length - 1])) --length;
    memcpy(title, cfg.mapName, length * sizeof(wchar_t));
    packet.Add_Field("SCEN", title, sizeof title);
    packet.Add_Field("HASH", cfg.mapHash);
    packet.Add_Field("PNGS", 0u);
    packet.Add_Field("PNGR", 0u);
    packet.Add_Field("TIME", started);
    packet.Add_Field("AFPS", unsigned(fps));
    packet.Add_Field("SPED", unsigned(Options.GameSpeed));

    int starts[8];
    const wchar_t* names[8]{};
    for (int i = 0; i < 8; ++i) {
        starts[i] = cfg.slots[i].start;
        if (i < cfg.playerCount && unsigned(cfg.players[i].house) < 8)
            names[cfg.players[i].house] = cfg.players[i].name;
    }
    if (cfg.mode == Mode::Skirmish) names[0] = cfg.name;
    if (Scen) {
        for (int point = 0; point < 8; ++point) {
            const unsigned slot = Scen->HouseIndices[point];
            if (slot < 8 && starts[slot] < 0) starts[slot] = point;
        }
    }

    unsigned count = 0, local = 0;
    for (int i = 0; i < Houses.Count() && count < 8; ++i) {
        auto* h = Houses[i];
        if (!h || !h->Class || h->Class->IsMultiplayPassive ||
            (cfg.HasRoster() ? cfg.Observer(h->HeapID) : IsInitialObserver(h))) continue;
        const unsigned slot = h->HeapID;
        const char digit = char('0' + count);
        auto add = [&](const char* prefix, auto value) {
            const char key[5]{prefix[0], prefix[1], prefix[2], digit};
            packet.Add_Field(key, value);
        };
        const auto* name = slot < 8 ? names[slot] : nullptr;
        add("NAM", Unicode::Utf8(name && *name ? name : h->UIName).c_str());
        add("SID", unsigned(h->ActLike));
        add("TID", count);
        add("CMP", Outcome(*h, completed));
        add("LCN", static_cast<unsigned char>(h->LostConnection && !h->IsResigner));
        add("COL", unsigned(h->Scheme));
        add("CTY", unsigned(h->Class->House));
        add("CRD", int(h->Available_Money()));
        add("ALY", h->Allied_House_Mask());
        add("BSP", unsigned(slot < 8 ? starts[slot] : -1));
        add("HRV", unsigned(h->HarvestedCredits));
        AddTotals(packet, *h, digit);
        if (h == PlayerPtr) {
            local = count;
            packet.Add_Field("MYID", int(local));
            packet.Add_Field("NKEY", 0u);
            packet.Add_Field("SKEY", 0u);
        }
        ++count;
    }
    packet.Add_Field("PLRS", count);
    packet.Add_Field("SPID", local);
    int size = 0;
    std::unique_ptr<char[]> data(packet.Create_Comms_Packet(size));
    // PacketClass has a 16-bit network length. Never publish a wrapped file.
    if (size > UINT16_MAX) return {};
    return {data.get(), size_t(size)};
}

void BeginStatistics()
{
    // Loaded campaigns and playback must never open the client's result log.
    phase = Phase::Idle;
    if (!Current() || Replay::Playing() || Session.Play || (Session.Type != GAME_SKIRMISH && Session.Type != GAME_IPX)) return;
    const bool text = ClientResultsRequested();
    if (text || StatisticsEnabled() || Replay::Active()) phase = Phase::Playing;
    if (phase == Phase::Playing) startTime = int(std::time(nullptr));
}

void FinishStatistics(bool sawResult)
{
    if (phase != Phase::Playing) return;
    const auto& cfg = *Current();
    const auto ticks = Scen->ElapsedTimer.Value();
    averageFPS = ticks > 0 ? int(60LL * Frame / ticks) : 0;
    const bool completed = sawResult && !Session.OutOfSync;
    phase = completed ? Phase::Completed : Phase::Aborted;
    if (cfg.writeStatistics || Replay::Active()) {
        auto packet = StatisticsPacket(cfg, completed, ticks / 60, averageFPS, startTime);
        if (cfg.writeStatistics && !SaveStatisticsPacket(packet))
            YR::DebugLog::Message("CnCNet: unable to publish stats.dmp (packet size or file error).\n");
        if (Replay::Active()) Replay::Statistics(std::move(packet));
    }
}

void FlushStatistics()
{
    // The score screen has run by now. Aborts bypass the win/loss report.
    if (phase == Phase::Playing) FinishStatistics(false);
    if (phase == Phase::Completed) WriteClientResults(*Current(), averageFPS);
    phase = Phase::Idle;
}
}
