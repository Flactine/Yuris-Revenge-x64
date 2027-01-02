// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "game/engine_scenario.h"
#include "game/spawn_keyframe_file.h"
#include "cstream.h"
#include "persiststream.h"
#include "saveformat.h"
#include "game/extensions/ordered_layers.h"
#include "savever.h"
#include "save_file.h"
#include "network_save.h"
#include "client_save.h"
#include "autosave_job.h"
#include "game/autosave.h"
#include "game/battle_assets.h"
#include "saveload.h"
#include "load_scenario.h"
#include "load_reference.h"
#include "save_stream.h"
#include "policy_block.h"
#include "line_snapshot.h"
#include "game/extensions/yrpp_a_modules.h"
#include "game/extensions/yrpp_a.h"
#include "stream_fixture.h"
#include <array>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <type_traits>
#include <utility>

ULONG COMRefCount = 0;
EXTERN_C const CLSID CLSID_CompressStream = {0xB48FA168, 0x646F, 0x11D2, {0x9B, 0x74, 0x00, 0x10, 0x4B, 0x97, 0x2F, 0xE8}};
EXTERN_C const IID IID_ILinkStream = {0x0D5CD78E, 0x6470, 0x11D2, {0x9B, 0x74, 0x00, 0x10, 0x4B, 0x97, 0x2F, 0xE8}};
EXTERN_C const IID IID_ISwizzle = {0x59D55098, 0xFDD8, 0x4806, {0xA7, 0x0C, 0x6A, 0x82, 0x15, 0x02, 0x5B, 0xDF}};

void Require(bool result, const char *message)
{
    if (!result) { std::fprintf(stderr, "%s\n", message); std::exit(1); }
}

// No MIX or audio catalogue is mounted by the storage fixture. Count calls
// at the real load boundary instead of warming the player's installation.
namespace YR::BattleAssets {
static unsigned preparations{};
void Prepare() { ++preparations; }
}

enum class RejectLinked { None, Layers, World, Modules };
static RejectLinked reject = RejectLinked::None;

// This fixture has no TechnoClass registry or attached layers. Match the
// empty-watermark path and verify that the loader ends each transaction.
namespace GameExtensions::LayerOrder {
static bool loading{};
void Clear() noexcept { loading = false; }
void BeginRestore(uint64_t high, uint64_t weapons) noexcept {
    Require(!loading && high == 0 && weapons == 0, "empty layer and weapon restore starts once");
    loading = true;
}
bool Restore(uint64_t high) noexcept {
    const bool empty = loading && high == 0;
    Clear();
    return empty && reject != RejectLinked::Layers;
}
}

// The storage fixture has no engine tracker or DLLs. Use the production
// codec with an empty registry. Any unexpected saved owner fails preflight.
namespace GameExtensions::Modules {
Hub fixtureHub;
bool restoredModules{};
bool NetworkState() noexcept { return false; }
bool Preflight(const Bytes& bytes,bool offline) noexcept { return fixtureHub.Decode(bytes,offline); }
bool Restore(const Bytes& bytes,bool offline) noexcept {
    if (reject == RejectLinked::Modules) return false;
    return restoredModules=fixtureHub.Restore(bytes,offline,[](YR_SavedActorV1,YR_TechnoRefV1*) -> int32_t { return 0; });
}
}
int Frame = 0;
static NativeSave::AutoSaveJob autoSave;
void NativeSave::WaitForAutoSave(bool)
{
    if (autoSave.Busy()) Require(autoSave.Finish(), "load waits for autosave publication");
}

namespace {
using namespace YR::Common;
std::array<ScenarioNotice, 36> notices;
unsigned recorded{};
void Record(const ScenarioNotice& notice) noexcept {
    Require(recorded < notices.size(), "bounded lifecycle trace");
    const auto now = Scenario();
    Require(now.generation == notice.state.generation && now.phase == notice.state.phase &&
        now.mode == notice.state.mode && now.frame == notice.state.frame, "synchronous scenario snapshot");
    if (notice.event == ScenarioEvent::Clearing)
        Require(now.phase == Phase::Clearing && !now.Accepts(now.generation), "N02 closes queries immediately");
    notices[recorded++] = notice;
}
unsigned calls{};
void Replacement(const ScenarioNotice&) noexcept { calls = 10 * calls + 3; }
void Removed(const ScenarioNotice&) noexcept { calls = 10 * calls + 2; }
void First(const ScenarioNotice& outer) noexcept {
    calls = 10 * calls + 1;
    Require(StopObservingScenario(0, First) && StopObservingScenario(1, Removed) &&
        ObserveScenario(1, Replacement), "remove current and replace next");
    YR::Common::Engine::Notify(ScenarioEvent::LoadRejected);
    Require(outer.event == ScenarioEvent::Ready, "nested notice preserves outer payload");
}
void CheckManagement() {
    Require(ObserveScenario(0, First) && ObserveScenario(1, Removed) &&
        !ObserveScenario(1, Removed) && !ObserveScenario(32, Removed), "fixed priorities");
    YR::Common::Engine::Notify(ScenarioEvent::Ready);
    Require(calls == 13 && StopObservingScenario(1, Replacement) &&
        !StopObservingScenario(1, Replacement), "new listener only runs in nested dispatch");
    Require(ObserveScenario(2, Record), "register lifecycle recorder");
    auto start = [] {
        YR::Common::Engine::Transition start(Phase::Initializing);
        start.Begin(5);
        { YR::Common::Engine::ClearingScope clear;
          Require(Scenario().phase == Phase::Clearing, "clear inside initialization"); }
        Require(Scenario().phase == Phase::Initializing, "continue initialization");
        start.Commit();
    };
    start();
    const auto previous = Scenario();
    start();
    Require(recorded == 3 && notices[0].event == ScenarioEvent::Ready &&
        notices[1].event == ScenarioEvent::Clearing && notices[1].state.generation == previous.generation &&
        notices[2].event == ScenarioEvent::Ready && !Scenario().Accepts(previous.generation),
        "same map restart retires old generation once");
    recorded = 0;
}
}

// A self-made native object graph, using the engine's record and stream code.
// It deliberately contains no game assets or claims to model a full scenario.
struct Node { Node *next; int value; };
struct Graph {
    Node first{}, second{};
    DynamicVectorClass<Node*> references;
};
constexpr ULONG TailSize = 150013; // Cross several compressed block boundaries.
std::array<unsigned char, TailSize> Tail()
{
    std::array<unsigned char, TailSize> data;
    unsigned seed = 42;
    for (auto &byte : data) { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; byte = static_cast<unsigned char>(seed); }
    return data;
}

class SaveFixture {
    std::wstring directory;
public:
    std::string name;
    std::wstring path;
    SaveFixture() {
        wchar_t root[MAX_PATH], folder[MAX_PATH];
        Require(GetTempPathW(MAX_PATH, root) && GetTempFileNameW(root, L"YRR", 0, folder), "temporary save path");
        Require(DeleteFileW(folder) && CreateDirectoryW(folder, nullptr), "temporary save directory");
        directory = folder;
        name = YR::Unicode::Utf8(directory) + "\\" + std::string(90, 'x') + ".sav";
        Require(NativeSave::FilePath(name.c_str(), path) == S_OK, "native save path");
    }
    ~SaveFixture() { DeleteFileW(path.c_str()); RemoveDirectoryW(directory.c_str()); }
};

static uint32_t policyVersion = 1;
static uint32_t variableVersion = 10;
static bool policyMismatch{};
HRESULT WriteGraph(IStream* stream, bool missing)
{
    Node first{}, second{};
    first = {&second, 21}; second = {&first, 34};
    if (missing) second.next = reinterpret_cast<Node*>(0x123400000005ULL);
    DynamicVectorClass<Node*> references;
    if (!references.Add(&second) || !references.Add(&first) || !references.Add(&second) || !references.Add(nullptr)) return E_OUTOFMEMORY;
    // References precede their object announcements, as they can in game saves.
    HRESULT result = Save_Reference_Vector(stream, references);
    if (SUCCEEDED(result)) result = Write_Native_Object(stream, &first, sizeof(first));
    if (SUCCEEDED(result)) result = Write_Native_Object(stream, &second, sizeof(second));
    auto tail = Tail();
    if (SUCCEEDED(result)) result = Write_Exact(stream, tail.data(), static_cast<ULONG>(tail.size()));
    return result;
}

constexpr FILETIME startTime{11, 12}, lastTime{21, 22}, playTime{31, 32};

static void FillPolicy(NativeSave::PolicyBlock& policy, int gameType)
{
    // Skirmish and network fixtures share a policy. The client campaign
    // exercises the empty policy written when no extension rules are active.
    if (gameType == NativeSave::Skirmish || gameType == NativeSave::Network) {
        policy.header.semantics = 1;
        policy.header.counts[1] = 1;
        policy.data.push_back({"P4CARRIER",31u});
        policy.header.mapVersion = 10;
        policy.header.raidFlags = 3;
        policy.header.chronoSphere = 0;
        policy.header.chronoWarp = 3;
        policy.header.scriptGroups = 2;
        policy.header.scriptSlots = 3;
        policy.scripts.ends = {2,3};
        policy.scripts.slots = {0,-1,1};
        for (int i = 0; i < 3; ++i) {
            policy.header.variables[i] = 1;
            policy.variables.scope[i].push_back({1000000, -15+i});
        }
    }
}

bool CaptureGraph(SaveVersionInfo& info, IStream* stream, NativeSave::AutoSaveState& state)
{
    if (!GameExtensions::Modules::fixtureHub.Capture(state.modules.bytes)) return false;
    FillPolicy(state.policy, NativeSave::Skirmish);
    info.Set_Version(SaveFormat::Version);
    info.Set_Internal_Version(SaveFormat::Layout);
    info.Set_Game_Type(5);
    info.Set_Scenario_Description(L"self-made x64 reference graph \u2605");
    info.Set_Player_House(L"\u9635\u8425");
    info.Set_Player_Name("Player");
    info.Set_Executable_Name("engine-x64.exe");
    info.Set_Scenario_Number(42);
    info.Set_Campaign_Number(-3);
    FILETIME start = startTime, last = lastTime, play = playTime;
    info.Set_Start_Time(start);
    info.Set_Last_Time(last);
    info.Set_Play_Time(play);
    return SUCCEEDED(WriteGraph(stream, false));
}

// Check the published file independently of SaveVersionInfo::Load, which
// prefers the summary and does not consume the second player name.
void CheckMetadata(IStorage* storage)
{
    IPropertySetStoragePtr sets(storage);
    IPropertyStoragePtr summary;
    Require(sets->Open(FMTID_SummaryInformation, STGM_READ | STGM_SHARE_EXCLUSIVE, &summary) == S_OK,
        "reopen summary");
    auto check = [&](PROPID id, const wchar_t* name, const auto& expected) {
        PROPSPEC spec{PRSPEC_PROPID, {id}};
        PROPVARIANT value{};
        Require(summary->ReadMultiple(1, &spec, &value) == S_OK, "read required property");
        using T = std::remove_cvref_t<decltype(expected)>;
        if constexpr (std::is_array_v<T>) {
            Require(value.vt == VT_LPWSTR && value.pwszVal && !wcscmp(value.pwszVal, expected), "wide property");
        } else if constexpr (std::is_same_v<T, FILETIME>) {
            Require(value.vt == VT_FILETIME && !CompareFileTime(&value.filetime, &expected), "time property");
        } else {
            Require(value.vt == VT_I4 && value.lVal == LONG(expected), "integer property");
        }
        PropVariantClear(&value);

        IStreamPtr stream;
        STATSTG stat{};
        std::array<BYTE, sizeof(expected)> bytes{};
        Require(storage->OpenStream(name, nullptr, STGM_READ | STGM_SHARE_EXCLUSIVE, 0, &stream) == S_OK &&
            stream->Stat(&stat, STATFLAG_NONAME) == S_OK && stat.cbSize.QuadPart == sizeof(expected) &&
            Read_Exact(stream, bytes.data(), sizeof(expected)) == S_OK &&
            !memcmp(bytes.data(), &expected, sizeof(expected)), "exact independent metadata stream");
    };
    check(PIDSI_SCEN_DESCRIP, L"Scenario Description", L"self-made x64 reference graph \u2605");
    check(PIDSI_PLAYER_HOUSE, L"Player House", L"\u9635\u8425");
    check(PIDSI_G_VERSION, L"Version", SaveFormat::Version);
    check(PIDSI_INTERNAL_VER, L"Internal Version", SaveFormat::Layout);
    check(PIDSI_G_START_TIME, L"Start Time", startTime);
    check(PIDSI_LAST_SAVE_TIME, L"Last Save Time", lastTime);
    check(PIDSI_G_PLAY_TIME, L"Play Time", playTime);
    check(PIDSI_EXEC_NAME, L"Executable Name", L"engine-x64.exe");
    check(PIDSI_PLAYER_NAME1, L"Player Name", L"Player");
    check(PIDSI_PLAYER_NAME2, L"Player Name2", L"Player");
    check(PIDSI_SCENARIO_NUM, L"Scenario Number", 42);
    check(PIDSI_CAMPAIGN_NUM, L"Campaign", -3);
    check(PIDSI_GAME_TYPE, L"GameType", 5);
}

// One stack-owned COM fixture. Reuse the observable stream after each release.
class MetadataStorage final : public IStorage, public IPropertySetStorage, public IPropertyStorage {
public:
    struct FieldStream : StreamFixture {
        unsigned cached{};
        HRESULT STDMETHODCALLTYPE Commit(DWORD flags) override {
            if (flags == STGC_DANGEROUSLYCOMMITMERELYTODISKCACHE) ++cached;
            else Require(flags == STGC_DEFAULT, "known field commit flags");
            return StreamFixture::Commit(flags);
        }
    } stream;
    ULONG refs = 1;
    unsigned opens{}, creates{}, batches{}, summaryCommits{}, streams{}, flushes{}, rejectStream{};
    bool available = true, existing = false, transacted = false, unknownMode = false;
    HRESULT createResult = S_OK, writeResult = S_OK, summaryResult = S_OK, flushResult = S_OK;

    ULONG STDMETHODCALLTYPE AddRef() override { return ++refs; }
    ULONG STDMETHODCALLTYPE Release() override { return --refs; }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void** out) override {
        if (!out) return E_POINTER;
        *out = nullptr;
        if (iid == IID_IUnknown || iid == IID_IStorage) *out = static_cast<IStorage*>(this);
        else if (iid == IID_IPropertySetStorage && available) *out = static_cast<IPropertySetStorage*>(this);
        else if (iid == IID_IPropertyStorage && available) *out = static_cast<IPropertyStorage*>(this);
        else return E_NOINTERFACE;
        AddRef();
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE Open(REFFMTID id, DWORD, IPropertyStorage** out) override {
        Require(id == FMTID_SummaryInformation && ++opens == 1, "open summary only once");
        if (!existing) return STG_E_FILENOTFOUND;
        *out = this; AddRef(); return S_OK;
    }
    HRESULT STDMETHODCALLTYPE Create(REFFMTID id, const CLSID*, DWORD, DWORD, IPropertyStorage** out) override {
        Require(id == FMTID_SummaryInformation && ++creates == 1 && !existing, "create missing summary only");
        if (FAILED(createResult)) return createResult;
        *out = this; AddRef(); return S_OK;
    }
    HRESULT STDMETHODCALLTYPE WriteMultiple(ULONG count, const PROPSPEC*, const PROPVARIANT*, PROPID first) override {
        Require(++batches == 1 && count == 13 && first == PID_FIRST_USABLE, "one complete summary batch");
        return writeResult;
    }
    HRESULT STDMETHODCALLTYPE Commit(DWORD flags) override {
        Require(flags == STGC_DEFAULT, "summary and storage commit with default durability");
        if (!streams) { ++summaryCommits; return summaryResult; }
        Require(!transacted && stream.refs == 1 && stream.commits == 13, "flush after releasing all fields");
        ++flushes;
        return flushResult;
    }
    HRESULT STDMETHODCALLTYPE Stat(STATSTG* stat, DWORD) override {
        if (unknownMode) return E_NOTIMPL;
        *stat = {};
        stat->type = STGTY_STORAGE;
        stat->grfMode = STGM_READWRITE | STGM_SHARE_EXCLUSIVE | (transacted ? STGM_TRANSACTED : STGM_DIRECT);
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE CreateStream(const wchar_t*, DWORD, DWORD, DWORD, IStream** out) override {
        Require(stream.refs == 1 && (!available || summaryCommits == 1), "finish summary before independent fields");
        if (++streams == rejectStream) return STG_E_FILEALREADYEXISTS;
        return stream.QueryInterface(IID_PPV_ARGS(out));
    }
    HRESULT STDMETHODCALLTYPE ReadMultiple(ULONG, const PROPSPEC*, PROPVARIANT*) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE DeleteMultiple(ULONG, const PROPSPEC*) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE ReadPropertyNames(ULONG, const PROPID*, LPOLESTR*) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE WritePropertyNames(ULONG, const PROPID*, const LPOLESTR*) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE DeletePropertyNames(ULONG, const PROPID*) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE SetTimes(const FILETIME*, const FILETIME*, const FILETIME*) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE Stat(STATPROPSETSTG*) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE Delete(REFFMTID) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE Enum(IEnumSTATPROPSTG**) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE Enum(IEnumSTATPROPSETSTG**) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE Revert() override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE SetClass(REFCLSID) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE OpenStream(LPCOLESTR, void*, DWORD, DWORD, IStream**) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE CreateStorage(LPCOLESTR, DWORD, DWORD, DWORD, IStorage**) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE OpenStorage(LPCOLESTR, IStorage*, DWORD, SNB, DWORD, IStorage**) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE CopyTo(DWORD, const IID*, SNB, IStorage*) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE MoveElementTo(LPCOLESTR, IStorage*, LPCOLESTR, DWORD) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE EnumElements(DWORD, void*, DWORD, IEnumSTATSTG**) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE DestroyElement(LPCOLESTR) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE RenameElement(LPCOLESTR, LPCOLESTR) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE SetElementTimes(LPCOLESTR, const FILETIME*, const FILETIME*, const FILETIME*) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE SetStateBits(DWORD, DWORD) override { return E_NOTIMPL; }
};

void CheckMetadataFailures()
{
    SaveVersionInfo info;
    auto save = [&](MetadataStorage& store, HRESULT expected) {
        Require(info.Save(&store) == expected && store.refs == 1 && store.stream.refs == 1,
            "metadata propagates failures and releases all interfaces");
    };
    MetadataStorage create;
    create.createResult = STG_E_ACCESSDENIED;
    save(create, STG_E_ACCESSDENIED);
    Require(!create.batches && !create.streams, "stop on summary creation failure");
    MetadataStorage write;
    write.existing = true;
    write.writeResult = STG_E_MEDIUMFULL;
    save(write, STG_E_MEDIUMFULL);
    Require(!write.summaryCommits && !write.streams, "stop on summary write failure");
    MetadataStorage commit;
    commit.summaryResult = STG_E_CANTSAVE;
    save(commit, STG_E_CANTSAVE);
    Require(!commit.streams, "stop on summary commit failure");
    MetadataStorage duplicate;
    duplicate.rejectStream = 13;
    save(duplicate, STG_E_FILEALREADYEXISTS);
    Require(duplicate.stream.commits == 12 && !duplicate.flushes, "stop on final stream creation failure");
    MetadataStorage shortWrite;
    shortWrite.stream.shortWriteOn = 10;
    save(shortWrite, STG_E_WRITEFAULT);
    Require(shortWrite.streams == 10 && shortWrite.stream.commits == 9 && !shortWrite.flushes, "stop on short field");
    MetadataStorage field;
    field.stream.rejectCommit = true;
    save(field, STG_E_ACCESSDENIED);
    Require(field.streams == 1 && !field.flushes, "stop on field commit failure");
    MetadataStorage flush;
    flush.flushResult = STG_E_WRITEFAULT;
    save(flush, STG_E_WRITEFAULT);
    Require(flush.stream.cached == 13 && flush.flushes == 1, "report deferred file flush failure");
    MetadataStorage transaction;
    transaction.transacted = true;
    save(transaction, S_OK);
    Require(transaction.stream.commits == 13 && !transaction.stream.cached && !transaction.flushes,
        "leave caller transaction open");
    MetadataStorage unknown;
    unknown.unknownMode = true;
    save(unknown, S_OK);
    Require(unknown.stream.commits == 13 && !unknown.stream.cached && !unknown.flushes, "unknown storage mode");
    MetadataStorage fallback;
    fallback.available = false;
    save(fallback, S_OK);
    Require(!fallback.opens && fallback.stream.commits == 13 && !fallback.stream.cached && !fallback.flushes,
        "stream-only storage");
}

HRESULT Save(const SaveFixture &file, int version = SaveFormat::Version,
    unsigned layout = SaveFormat::Layout, bool missing = false, bool abort = false, int gameType = 0,
    const NativeSave::NetworkRecord* network = nullptr, const NativeSave::ClientSave* client = nullptr)
{
    NativeSave::PendingFile pending;
    HRESULT result = pending.Prepare(file.name.c_str());
    if (FAILED(result)) return result;
    IStoragePtr storage;
    result = StgCreateDocfile(pending.Path(), STGM_CREATE | STGM_READWRITE | STGM_SHARE_EXCLUSIVE, 0, &storage);
    if (FAILED(result)) return result;
    SaveVersionInfo metadata;
    metadata.Set_Version(version);
    metadata.Set_Internal_Version(layout);
    metadata.Set_Game_Type(gameType);
    metadata.Set_Scenario_Description(L"self-made x64 reference graph");
    if (network && !network->Write(storage)) return E_FAIL;
    if (client && !client->Write(storage)) return E_FAIL;
    result = metadata.Save(storage);
    if (FAILED(result)) return result;
    NativeSave::PolicyBlock policy;
    FillPolicy(policy, gameType);
    if (!policy.Write(storage)) return E_FAIL;
    NativeSave::ModuleSnapshot modules;
    if (!GameExtensions::Modules::fixtureHub.Capture(modules.bytes) || !modules.Write(storage)) return E_FAIL;
    if (!NativeSave::LineSnapshot{}.Write(storage)) return E_FAIL;
    IStreamPtr contents;
    result = storage->CreateStream(L"CONTENTS", STGM_CREATE | STGM_READWRITE | STGM_SHARE_EXCLUSIVE, 0, 0, &contents);
    if (FAILED(result)) return result;
    CStreamClass writer;
    result = writer.Link_Stream(contents);
    if (FAILED(result)) return result;
    result = WriteGraph(&writer, missing);
    if (FAILED(result)) return result;
    result = writer.Unlink_Stream(nullptr);
    if (FAILED(result)) return result;
    contents.Release();
    result = storage->Commit(0);
    if (FAILED(result)) return result;
    storage.Release();
    if (abort) return STG_E_MEDIUMFULL;
    return pending.Publish();
}

HRESULT ReadGraph(IStream *stream, Graph &graph, unsigned &objectReads)
{
    HRESULT result = Load_Reference_Vector(stream, graph.references);
    if (SUCCEEDED(result)) { ++objectReads; result = Read_Native_Object(stream, &graph.first, sizeof(Node)); }
    if (SUCCEEDED(result)) Swizzle_Pointer(&graph.first.next);
    if (SUCCEEDED(result)) { ++objectReads; result = Read_Native_Object(stream, &graph.second, sizeof(Node)); }
    if (SUCCEEDED(result)) Swizzle_Pointer(&graph.second.next);
    std::array<unsigned char, TailSize> tail{};
    if (SUCCEEDED(result)) result = Read_Exact(stream, tail.data(), static_cast<ULONG>(tail.size()));
    if (SUCCEEDED(result) && tail != Tail()) result = STG_E_INVALIDHEADER;
    return result;
}

HRESULT Load(const std::wstring &path, Graph &graph, unsigned &objectReads)
{
    // Keep this scope alive until every queued slot has been resolved or discarded.
    SwizzleLoadScope scope;
    objectReads = 0;
    IStoragePtr storage;
    HRESULT result = StgOpenStorage(path.c_str(), nullptr, STGM_READ | STGM_SHARE_DENY_WRITE, nullptr, 0, &storage);
    if (FAILED(result)) return result;
    SaveVersionInfo metadata;
    result = metadata.Load(storage);
    if (FAILED(result)) return result;
    if (!metadata.MatchesNativeFormat()) return STG_E_OLDFORMAT;
    IStreamPtr contents;
    result = storage->OpenStream(L"CONTENTS", nullptr, STGM_READ | STGM_SHARE_EXCLUSIVE, 0, &contents);
    if (FAILED(result)) return result;
    CStreamClass reader;
    result = reader.Link_Stream(contents);
    if (FAILED(result)) return result;
    result = ReadGraph(&reader, graph, objectReads);
    HRESULT unlinked = reader.Unlink_Stream(nullptr);
    if (FAILED(result)) return result;
    if (FAILED(unlinked)) return unlinked;
    return Swizzler.Reset();
}

void CheckGraph(Graph &graph)
{
    Require(graph.first.value == 21 && graph.second.value == 34, "native scalar roundtrip");
    Require(graph.first.next == &graph.second && graph.second.next == &graph.first, "native cyclic reference roundtrip");
    Require(graph.references.Count() == 4 && graph.references[0] == &graph.second && graph.references[1] == &graph.first &&
        graph.references[2] == &graph.second && graph.references[3] == nullptr, "forward, alias and null references restored");
}

void TruncateContents(const SaveFixture &file, ULONGLONG size)
{
    IStoragePtr storage;
    Require(StgOpenStorage(file.path.c_str(), nullptr, STGM_READWRITE | STGM_SHARE_EXCLUSIVE, nullptr, 0, &storage) == S_OK, "open save to truncate contents");
    IStreamPtr contents;
    Require(storage->OpenStream(L"CONTENTS", nullptr, STGM_READWRITE | STGM_SHARE_EXCLUSIVE, 0, &contents) == S_OK, "open compressed contents");
    ULARGE_INTEGER length{}; length.QuadPart = size;
    Require(contents->SetSize(length) == S_OK, "truncate contents");
    contents.Release();
    Require(storage->Commit(0) == S_OK, "commit truncated contents");
}


enum class StreamFault { None, Link, Unlink };

class FixtureStream final : public CStreamClass {
    StreamFault fault;
public:
    explicit FixtureStream(StreamFault selected) : fault(selected) {}
    HRESULT STDMETHODCALLTYPE Link_Stream(IUnknown *stream) override {
        if (fault == StreamFault::Link) return E_FAIL;
        return CStreamClass::Link_Stream(stream);
    }
    HRESULT STDMETHODCALLTYPE Unlink_Stream(IUnknown **stream) override {
        HRESULT result = CStreamClass::Unlink_Stream(stream);
        return fault == StreamFault::Unlink ? E_FAIL : result;
    }
};

class FixtureFactory final : public IClassFactory {
    ULONG references = 1;
public:
    StreamFault fault = StreamFault::None;
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void **out) override {
        if (!out) return E_POINTER;
        *out = nullptr;
        if (iid != IID_IUnknown && iid != IID_IClassFactory) return E_NOINTERFACE;
        *out = static_cast<IClassFactory *>(this);
        AddRef();
        return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++references; }
    ULONG STDMETHODCALLTYPE Release() override { return --references; }
    HRESULT STDMETHODCALLTYPE CreateInstance(IUnknown *outer, REFIID iid, void **out) override {
        if (outer) return CLASS_E_NOAGGREGATION;
        auto *stream = new FixtureStream(fault);
        stream->AddRef();
        HRESULT result = stream->QueryInterface(iid, out);
        stream->Release();
        return result;
    }
    HRESULT STDMETHODCALLTYPE LockServer(BOOL) override { return S_OK; }
};

namespace {
constexpr int savedSeed = 7819;
Random2Class SavedGenerator()
{
    Random2Class generator(savedSeed);
    generator();
    generator();
    return generator;
}
int matchSeed = 743;
Random2Class matchRandom(matchSeed);
}

struct ScenarioFixture {
    Graph graph;
    const SaveFixture &file;
    unsigned objectReads = 0;
    int type = 0;
    bool active = true;
    bool paused = false;
    bool finished = false;
    bool wrongCategory = false;
    unsigned rebuilds = 0, discards = 0, radarRebuilds = 0;
    Node *derived = nullptr;
    int priorSeed = matchSeed;
    unsigned long long priorRandom = matchRandom.Diagnostic_State_Hash();
};

ScenarioFixture *scenario;
void GameExtensions::Modules::RebuildRestoredRadar()
{
    Require(restoredModules && scenario->finished && scenario->active &&
        Scenario().phase == Phase::Running && !scenario->radarRebuilds,
        "radar grid restored once after module activation, including empty registries");
    ++scenario->radarRebuilds;
    restoredModules = false;
}
void CheckLoadBoundary(const ScenarioNotice& notice) noexcept
{
    Require(!CommandsAllowed(), "no commands during load callbacks");
    if (notice.event == ScenarioEvent::Clearing) return;
    Require(!COMRefCount, "load outcome follows stream release");
    IStoragePtr reopened;
    Require(StgOpenStorage(scenario->file.path.c_str(), nullptr, STGM_READWRITE | STGM_SHARE_EXCLUSIVE,
        nullptr, 0, &reopened) == S_OK, "file already released at load notification");
    if (notice.event == ScenarioEvent::Restored) {
        Require(matchSeed == savedSeed && matchRandom.Diagnostic_State_Hash() == SavedGenerator().Diagnostic_State_Hash(),
            "restored observers see the saved stream before any activation draws");
        Require(scenario->rebuilds == 1 && !scenario->discards && scenario->derived == &scenario->graph.second &&
            scenario->finished && scenario->active && notice.state.Accepts(notice.state.generation),
            "N05 follows activation");
        CheckGraph(scenario->graph);
        // Unsubscribe this probe first so a regression fails without recursion.
        Require(StopObservingScenario(3, CheckLoadBoundary) && !Load_Game(scenario->file.name.c_str()) &&
            ObserveScenario(3, CheckLoadBoundary) && Scenario().Accepts(notice.state.generation),
            "reentrant load cannot start another transition or emit a rejection");
    } else if (notice.event == ScenarioEvent::RestoreFailed) {
        Require(matchSeed == scenario->priorSeed && matchRandom.Diagnostic_State_Hash() == scenario->priorRandom,
            "failure observers see the previous random stream even after cleanup");
        const unsigned activated = reject == RejectLinked::World || reject == RejectLinked::Modules;
        Require(!scenario->radarRebuilds && scenario->rebuilds == activated && scenario->discards == 1 && !scenario->derived &&
            notice.state.phase == Phase::Idle && notice.state.mode == -1 && !scenario->finished &&
            !scenario->active && !scenario->graph.first.next && !scenario->graph.second.next,
            "N06 leaves failed references unpublished");
    } else {
        Require(matchSeed == scenario->priorSeed && matchRandom.Diagnostic_State_Hash() == scenario->priorRandom,
            "preflight rejection leaves the random stream untouched");
        Require(notice.event == ScenarioEvent::LoadRejected && notice.state.phase == Phase::Running &&
            scenario->active && !scenario->paused, "preflight N06 preserves the running scenario");
    }
}
void __cdecl FUN_004068E0(const char *, ...) {}

uint32_t NativeSave::VariableVersion() { return variableVersion; }
uint32_t NativeSave::PolicyVersion() { return policyVersion; }
bool NativeSave::MatchesPolicyTypes(const PolicyBlock& block)
{
    if (scenario->type == NativeSave::Campaign) {
        return !policyMismatch && !block.header.semantics && !block.header.mapVersion &&
            !block.Count() && block.data.empty() && block.scripts.ends.empty() && block.scripts.slots.empty();
    }
    return !policyMismatch && block.header.mapVersion == 10 &&
        block.header.raidFlags == 3 && block.header.chronoSphere == 0 && block.header.chronoWarp == 3 &&
        block.scripts.ends == std::vector<uint32_t>{2,3} && block.scripts.slots == std::vector<int32_t>{0,-1,1} && block.variables.scope[0].at(0).value == -15 &&
        block.variables.scope[1].at(0).index == 1000000 && block.variables.scope[2].at(0).value == -13 &&
        block.header.semantics == 1 && block.header.counts[1] == 1 &&
        block.data.size() == 1 && !strcmp(block.data[0].name,"P4CARRIER") && block.data[0].flags == 31u;
}

NativeSave::RandomState NativeSave::CaptureRandom()
{
    return {matchRandom, matchSeed};
}

void NativeSave::RestoreRandom(const RandomState &state)
{
    matchRandom = state.generator;
    matchSeed = state.seed;
}

void NativeSave::BeginScenarioLoad(int gameType)
{
    Require(Scenario().phase == Phase::Loading, "preflight complete before load begins");
    matchRandom();
    YR::Common::Engine::ClearingScope clear;
    scenario->type = gameType;
    scenario->paused = true;
    scenario->active = false;
}

bool NativeSave::ReadScenario(IStream *stream, std::optional<RandomState> &saved)
{
    Require(Scenario().phase == Phase::Loading && !Scenario().Accepts(Scenario().generation),
        "internal clear resumes loading with queries closed");
    matchSeed = savedSeed;
    matchRandom = SavedGenerator();
    saved = CaptureRandom();
    matchRandom(); // Simulate an object constructor after the scenario image.
    return SUCCEEDED(ReadGraph(stream, scenario->graph, scenario->objectReads));
}

bool NativeSave::ValidateScenarioRoots()
{
    Require(Scenario().phase == Phase::Loading && !COMRefCount, "root validation before activation");
    auto &graph = scenario->graph;
    DynamicVectorClass<Node *> category;
    category.Add(scenario->wrongCategory ? &graph.first : &graph.second);
    return ValidRoot(graph.first.next, category, Presence::Required);
}

void NativeSave::DiscardScenarioRestore(RestoreOwnership ownership)
{
    Require(!GameExtensions::LayerOrder::loading, "incomplete load clears layer restore state");
    Require((ownership == RestoreOwnership::Linked) == (reject != RejectLinked::None),
        "rollback must distinguish pending slots from a linked graph");
    if (ownership == RestoreOwnership::Linked) {
        CheckGraph(scenario->graph);
        Require(scenario->active == (reject == RejectLinked::Modules),
            "only the module fixture refuses the load after the world is active");
        scenario->graph.first.next = scenario->graph.second.next = nullptr;
        scenario->finished = scenario->active = false;
    } else {
        Require(!scenario->graph.first.next && !scenario->graph.second.next,
            "the load barrier revokes resolved references before world cleanup");
        for (int i = 0; i < scenario->graph.references.Count(); ++i)
            Require(!scenario->graph.references[i], "no reference-vector entry survives root rejection");
    }
    ++scenario->discards;
    matchSeed = 0;
    matchRandom = Random2Class(0);
    scenario->derived = nullptr;
    scenario->graph.references.Clear();
}

namespace GameExtensions::Lines { bool Supported() { return false; } }
bool NativeSave::FinishScenarioLoad(const LineSnapshot& lines)
{
    Require(!GameExtensions::LayerOrder::loading, "layer restore completed before activation");
    Require(lines.words.empty(), "unmodded save needs no order provider");
    Require(restoringPolicy && MatchesPolicyTypes(*restoringPolicy), "validated policy survives to activation");
    Require(COMRefCount == 0, "finishing releases compressed stream interfaces");
    Require(Scenario().phase == Phase::Loading, "no queries during reference restoration");
    Frame = 74;
    matchRandom(); // Activation must not advance the simulation stream.
    matchSeed = 0;
    CheckGraph(scenario->graph);
    ++scenario->rebuilds;
    scenario->derived = scenario->graph.first.next;
    if (reject == RejectLinked::World) return false;
    scenario->finished = true;
    scenario->active = true;
    return true;
}

void CheckReferenceRead()
{
    const SwizzleID saved = 0x123455667788ULL;
    int previous = 13;
    int target = 27;
    for (ULONG size = 1; size <= sizeof(saved); ++size) {
        IStreamPtr contents;
        Require(CreateStreamOnHGlobal(nullptr, TRUE, &contents) == S_OK, "create reference contents");
        CStreamClass filter;
        Require(filter.Link_Stream(contents) == S_OK, "link reference writer");
        Require(Write_Exact(&filter, &saved, size) == S_OK && filter.Unlink_Stream(nullptr) == S_OK,
            "write complete compressed block with a reference record");
        Require(NativeSave::ValidateCompressedContents(contents) == S_OK, "reference fixture passes block preflight");
        Require(filter.Link_Stream(contents) == S_OK, "link reference reader");

        int *slot = &previous;
        SwizzleLoadScope scope;
        Require(Swizzler.Here_I_Am(saved, &target) == S_OK, "register reference target");
        const HRESULT result = NativeSave::ReadSwizzledReference(&filter, slot);
        if (size < sizeof(saved)) {
            Require(FAILED(result) && slot == &previous, "partial reference leaves live slot unchanged");
            Require(Swizzler.Reset() == S_OK && slot == &previous, "partial reference queues no fixup");
        } else {
            Require(result == S_OK && slot == nullptr, "complete reference leaves slot pending");
            Require(Swizzler.Reset() == S_OK && slot == &target, "complete reference resolves full x64 ID");
        }
    }

    IStreamPtr nullContents;
    Require(CreateStreamOnHGlobal(nullptr, TRUE, &nullContents) == S_OK, "create null reference contents");
    const SwizzleID nullId = 0;
    Require(Write_Exact(nullContents, &nullId, sizeof(nullId)) == S_OK, "write null reference");
    LARGE_INTEGER start{};
    Require(nullContents->Seek(start, STREAM_SEEK_SET, nullptr) == S_OK, "rewind null reference");
    int *slot = &previous;
    SwizzleLoadScope scope;
    Require(NativeSave::ReadSwizzledReference(nullContents, slot) == S_OK && slot == nullptr,
        "complete null reference clears the slot");
    Require(Swizzler.Reset() == S_OK && slot == nullptr, "null reference queues no fixup");
    DynamicVectorClass<int *> roots;
    Require(NativeSave::ValidRoot(slot, roots, NativeSave::Presence::Optional) &&
        !NativeSave::ValidRoot(slot, roots, NativeSave::Presence::Required), "root nullability");
}


void CheckProductionLoad(const SaveFixture &file)
{
    CheckManagement();
    const auto preparedBeforeLoad = YR::BattleAssets::preparations;
    const auto initial = Scenario();
    FixtureFactory factory;
    DWORD cookie = 0;
    Require(CoRegisterClassObject(CLSID_CompressStream, &factory, CLSCTX_INPROC_SERVER,
        REGCLS_MULTIPLEUSE, &cookie) == S_OK, "register test compression class");
    constexpr int savedType = 5;
    auto save = [&](bool missing = false) {
        Require(Save(file, SaveFormat::Version, SaveFormat::Layout, missing, false, savedType) == S_OK,
            "publish production entry fixture");
    };

    ScenarioFixture early{{}, file};
    scenario = &early;
    Require(ObserveScenario(3, CheckLoadBoundary), "observe production load boundaries");
    SwizzleID id = 1;
    int actual = 27;
    void *slot = reinterpret_cast<void *>(id);
    Swizzler.Here_I_Am(id, &actual);
    Swizzler.Swizzle(&slot);

    const auto rejectVersion = [&](int version, unsigned layout) {
        const auto before = recorded;
        Require(Save(file, version, layout, false, false, savedType) == S_OK &&
            !Load_Game(file.name.c_str()) && recorded == before + 1 &&
            notices[before].event == ScenarioEvent::LoadRejected && Scenario().Accepts(initial.generation) &&
            Scenario().mode == initial.mode && Frame == initial.frame && !early.objectReads,
            "version mismatch emits exactly one preflight N06 without changing the current game");
    };
    rejectVersion(110, 0x6400009EU);
    rejectVersion(109, 0x6400009DU);
    rejectVersion(108, 0x6400009CU);
    rejectVersion(107, 0x6400009BU);
    rejectVersion(106, 0x6400009AU);
    rejectVersion(105, 0x64000093U); // isolated AE layout
    rejectVersion(105, 0x64000099U); // before shield clock and identity state
    rejectVersion(106, 0x64000099U);
    rejectVersion(83, 0x64000081U); // before the default projectile in the saved type vector
    rejectVersion(82, 0x64000080U); // before dynamic variables and module state budgets
    rejectVersion(77, 0x6400006FU); // before persistent debris trailer phase
    rejectVersion(SaveFormat::Version, SaveFormat::Layout - 1);
    rejectVersion(SaveFormat::Version - 1, SaveFormat::Layout);
    rejectVersion(4, 0x64000022U);
    rejectVersion(5, 0x64000024U);
    rejectVersion(6, 0x64000026U);
    rejectVersion(7, 0x64000027U);
    rejectVersion(8, 0x64000028U);
    rejectVersion(9, 0x64000029U);
    rejectVersion(10, 0x6400002AU);
    rejectVersion(11, 0x6400002BU);
    rejectVersion(12, 0x6400002CU);
    rejectVersion(15, 0x6400002FU);
    rejectVersion(56, 0x64000059U); // before split airstrike links
    rejectVersion(55, 0x64000058U); // before parking dispatches
    save();
    auto rejectPolicy = [&] {
        const auto before = recorded;
        Require(!Load_Game(file.name.c_str()) && recorded == before+1 &&
            notices[before].event == ScenarioEvent::LoadRejected && Scenario().Accepts(initial.generation) &&
            !NativeSave::restoringPolicy && early.active && !early.objectReads,
            "bad rules rejected before touching the live world");
    };
    variableVersion = 0;
    rejectPolicy();
    variableVersion = 1;
    rejectPolicy();
    variableVersion = 2;
    rejectPolicy();
    variableVersion = 11;
    rejectPolicy();
    variableVersion = 10;
    policyVersion = 0;
    rejectPolicy();
    policyVersion = 2;
    rejectPolicy();
    policyVersion = 1;
    for (int fault = 0; fault < 3; ++fault) {
        save();
        {
            IStoragePtr storage;
            Require(StgOpenStorage(file.path.c_str(),nullptr,STGM_READWRITE|STGM_SHARE_EXCLUSIVE,
                nullptr,0,&storage) == S_OK,"open policy container");
            if (!fault) {
                Require(storage->DestroyElement(NativeSave::PolicyStream) == S_OK,"remove mandatory policy");
            } else {
                IStreamPtr stream;
                Require(storage->OpenStream(NativeSave::PolicyStream,nullptr,STGM_READWRITE|STGM_SHARE_EXCLUSIVE,
                    0,&stream) == S_OK,"open policy stream");
                if (fault == 1) {
                    ULARGE_INTEGER length{};
                    length.QuadPart = sizeof(NativeSave::PolicyHeader);
                    Require(stream->SetSize(length) == S_OK,"truncate policy data");
                } else {
                    LARGE_INTEGER offset{};
                    offset.QuadPart = sizeof(NativeSave::PolicyHeader);
                    Require(stream->Seek(offset,STREAM_SEEK_SET,nullptr) == S_OK &&
                        Write_Exact(stream,"X",1) == S_OK,"change name without checksum");
                }
            }
            Require(storage->Commit(0) == S_OK,"commit broken policy");
        }
        rejectPolicy();
    }
    rejectVersion(SaveFormat::Version + 1, SaveFormat::Layout);
    rejectVersion(SaveFormat::Version, SaveFormat::Layout + 1);
    Require(recorded == notices.size(), "one rejection per version and policy preflight");
    recorded = 0;
    Require(Save(file, SaveFormat::Version, SaveFormat::Layout - 1, false, false, savedType) == S_OK,
        "publish previous layout with an otherwise valid stream");
    Require(!Load_Game(file.name.c_str()) && early.active && !early.paused && !early.finished &&
        early.type == 0 && early.objectReads == 0, "reject previous layout before touching the active game");
    Require(Save(file, SaveFormat::Version, SaveFormat::Layout, false, false, 4) == S_OK &&
        !Load_Game(file.name.c_str()) && early.active && !early.paused && !early.finished &&
        early.type == 0 && early.objectReads == 0, "reject a network save before offline deserialization");
    save();
    {
        IStoragePtr storage;
        Require(StgOpenStorage(file.path.c_str(), nullptr, STGM_READWRITE | STGM_SHARE_EXCLUSIVE,
            nullptr, 0, &storage) == S_OK, "open fixture to remove contents");
        Require(storage->DestroyElement(L"CONTENTS") == S_OK, "remove fixture contents");
        Require(storage->Commit(0) == S_OK, "commit container without contents");
    }
    Require(!Load_Game(file.name.c_str()), "production rejects missing contents");
    save();
    TruncateContents(file, 0);
    Require(!Load_Game(file.name.c_str()), "production rejects empty contents");
    save();
    TruncateContents(file, 70000);
    Require(!Load_Game(file.name.c_str()), "production rejects a truncated later block before touching the scenario");
    const auto corruptTail = [&](bool large) {
        save();
        IStoragePtr storage;
        Require(StgOpenStorage(file.path.c_str(), nullptr, STGM_READWRITE | STGM_SHARE_EXCLUSIVE,
            nullptr, 0, &storage) == S_OK, "open fixture to corrupt final LZO block");
        IStreamPtr contents;
        Require(storage->OpenStream(L"CONTENTS", nullptr, STGM_READWRITE | STGM_SHARE_EXCLUSIVE,
            0, &contents) == S_OK, "open fixture contents to corrupt");
        if (large) {
            // Append seven pairs of full blocks after the original partial tail.
            // The corrupt final token will then be in the second slot of a large preflight.
            Require(contents->Seek({}, STREAM_SEEK_END, nullptr) == S_OK, "append compressed test blocks");
            const auto data = Tail();
            CStreamClass writer;
            Require(writer.Link_Stream(contents) == S_OK, "link fixture extension");
            for (unsigned i = 0; i < 7; ++i) {
                Require(Write_Exact(&writer, data.data(), 2 * CStreamClass::BUFFER_SIZE) == S_OK, "append block pair");
            }
            Require(writer.Unlink_Stream(nullptr) == S_OK, "close fixture extension");
            STATSTG stat{};
            Require(contents->Stat(&stat, STATFLAG_NONAME) == S_OK && stat.cbSize.QuadPart >= 1024 * 1024,
                "large production preflight fixture");
        }
        LARGE_INTEGER lastByte{};
        lastByte.QuadPart = -1;
        Require(contents->Seek(lastByte, STREAM_SEEK_END, nullptr) == S_OK, "seek to final LZO byte");
        const unsigned char invalid = 0xff;
        Require(Write_Exact(contents, &invalid, sizeof(invalid)) == S_OK, "corrupt final LZO byte");
        contents.Release();
        Require(storage->Commit(0) == S_OK, "commit corrupt block");
    };
    corruptTail(false);
    Require(!Load_Game(file.name.c_str()), "production rejects a malformed final block in a small stream");
    corruptTail(true);
    Require(!Load_Game(file.name.c_str()), "production rejects a malformed final block in a large stream");
    save();
    factory.fault = StreamFault::Link;
    Require(!Load_Game(file.name.c_str()), "production rejects compression link failure");
    Require(early.active && !early.paused && !early.finished && early.type == 0 && early.objectReads == 0,
        "file and link failures preserve the current scenario");
    Require(Swizzler.Reset() == S_OK && slot == &actual, "early failures preserve prior swizzle state");
    Require(COMRefCount == 0, "early failures release their stream interfaces");

    Require(recorded == 8 && Scenario().Accepts(initial.generation), "preflight preserves the live generation");
    Require(YR::BattleAssets::preparations == preparedBeforeLoad, "rejected load must not warm battle assets");
    for (unsigned i = 0; i < recorded; ++i)
        Require(notices[i].event == ScenarioEvent::LoadRejected, "one rejection per failed preflight");
    factory.fault = StreamFault::None;
    Require(autoSave.Start(file.name.c_str(), {0, 2}, CaptureGraph), "submit before production load");
    Require(Load_Game(file.name.c_str()) && early.finished && early.radarRebuilds == 1 && early.type == savedType && early.active && early.objectReads == 2,
        "retry after early failures loads a same-version scenario");
    Require(!autoSave.Busy(), "no writer left after production load");
    Require(YR::BattleAssets::preparations == preparedBeforeLoad + 1, "prepare assets once on successful file load");

    Require(recorded == 10 && notices[8].event == ScenarioEvent::Clearing &&
        notices[9].event == ScenarioEvent::Restored && notices[9].state.frame == 74 &&
        notices[9].state.mode == savedType && !Scenario().Accepts(initial.generation), "successful restore boundary");
    Require(!NativeSave::restoringPolicy, "no snapshot escapes restore");
    const auto restored = Scenario();
    ScenarioFixture repeat{{}, file};
    scenario = &repeat;
    {
        YR::Common::Engine::InputScope input;
        Require(Load_Game(file.name.c_str()) && recorded == 12 && notices[10].event == ScenarioEvent::Clearing &&
            notices[11].event == ScenarioEvent::Restored && !Scenario().Accepts(restored.generation) &&
            !StopObservingScenario(3, CheckLoadBoundary),
            "repeat load from input permits listener renewal only inside Restored");
    }
    auto expectIncomplete = [&](bool wrongCategory = false) {
        const unsigned before = recorded;
        const auto prior = Scenario();
        const bool running = prior.phase == Phase::Running;
        matchSeed = 382;
        matchRandom = Random2Class(matchSeed);
        matchRandom();
        ScenarioFixture late{{}, file};
        late.wrongCategory = wrongCategory;
        late.derived = &late.graph.first;
        scenario = &late;
        const auto warmed = YR::BattleAssets::preparations;
        Require(!Load_Game(file.name.c_str()),
            "a failed reference restore, unlink or activation is reported after load started");
        Require(YR::BattleAssets::preparations == warmed && !GameExtensions::Modules::restoredModules &&
            !NativeSave::restoringPolicy, "an aborted world cannot publish module state or warm assets");
        Require(recorded == before + (running ? 2 : 1) && notices[recorded - 1].event == ScenarioEvent::RestoreFailed &&
            (!running || (notices[before].event == ScenarioEvent::Clearing &&
                notices[before].state.generation == prior.generation)) &&
            Scenario().generation != prior.generation && Scenario().phase == Phase::Idle,
            "late failure closes queries and never publishes restoration");
        Require(late.paused && !late.active && !late.finished && late.objectReads == 2,
            "an incomplete scenario leaves no active world");
        Require(late.graph.first.next == nullptr && late.graph.second.next == nullptr,
            "an incomplete load does not publish queued references");
        Require(COMRefCount == 0 && Swizzler.Reset() == S_OK,
            "an incomplete load releases streams and queued references");
        IStoragePtr reopened;
        Require(StgOpenStorage(file.path.c_str(), nullptr, STGM_READWRITE | STGM_SHARE_EXCLUSIVE,
            nullptr, 0, &reopened) == S_OK, "an incomplete load releases the file");
    };

    save(true);
    expectIncomplete();
    save();
    expectIncomplete(true);
    policyMismatch = true;
    expectIncomplete();
    policyMismatch = false;
    factory.fault = StreamFault::Unlink;
    expectIncomplete();
    factory.fault = StreamFault::None;
    for (auto stage : {RejectLinked::Layers, RejectLinked::World, RejectLinked::Modules}) {
        reject = stage;
        expectIncomplete();
    }
    reject = RejectLinked::None;
    std::puts("E12 linked layer, activation and module failures roll back without publication");

    const auto failed = Scenario();
    const auto beforeRetry = recorded;
    ScenarioFixture retry{{}, file};
    scenario = &retry;
    factory.fault = StreamFault::None;
    Require(Load_Game(file.name.c_str()) && retry.objectReads == 2 && recorded == beforeRetry + 1 &&
        notices[beforeRetry].event == ScenarioEvent::Restored && !Scenario().Accepts(failed.generation),
        "retry from Idle publishes only N05 and cannot reactivate the failed generation");
    Require(StopObservingScenario(3, CheckLoadBoundary) && StopObservingScenario(2, Record),
        "remove management recorders");
    ScenarioFixture campaign{{}, file};
    scenario = &campaign;
    const NativeSave::ClientSave saved{777, 0};
    NativeSave::ClientSave loaded{19, 2};
    Require(Save(file, SaveFormat::Version, SaveFormat::Layout, false, false,
        NativeSave::Campaign, nullptr, &saved) == S_OK, "publish client mission and fastest speed");
    {
        IStoragePtr storage;
        Require(StgOpenStorage(file.path.c_str(), nullptr, STGM_READWRITE | STGM_SHARE_EXCLUSIVE,
            nullptr, 0, &storage) == S_OK, "open client metadata fixture");
        NativeSave::ClientSave check;
        Require(check.Read(storage, false) && !check.mission && check.speed == 0,
            "skirmish ignores campaign IDs and retains speed zero");
        Require(check.WriteNumber(storage, L"GameSpeed", 7) && check.Read(storage, true) &&
            check.speed == -1 && check.mission == 777, "invalid speed falls back independently");
        IStreamPtr truncated;
        Require(storage->CreateStream(L"CustomMissionID", STGM_CREATE | STGM_WRITE | STGM_SHARE_EXCLUSIVE,
            0, 0, &truncated) == S_OK, "create incomplete mission id");
    }
    Require(!NativeSave::LoadLocal(file.name.c_str(), loaded) && !campaign.paused &&
        loaded.mission == 19 && loaded.speed == 2, "bad client metadata cannot change the active mission");
    Require(Save(file, SaveFormat::Version, SaveFormat::Layout, false, false,
        NativeSave::Campaign, nullptr, &saved) == S_OK && NativeSave::LoadLocal(file.name.c_str(), loaded) &&
        campaign.finished && loaded.mission == 777 && loaded.speed == 0, "restore client mission and speed");
    ScenarioFixture ordinary{{}, file};
    scenario = &ordinary;
    save();
    Require(NativeSave::LoadLocal(file.name.c_str(), loaded) && ordinary.finished &&
        loaded.mission == 0 && loaded.speed == -1, "missing client streams clear the prior mission and speed");
    ScenarioFixture multiplayer{{}, file};
    scenario = &multiplayer;
    NativeSave::NetworkRecord stamp{0x12345678abcdef00ull, 1, 122, 9900, 77};
    NativeSave::NetworkLoad request{stamp, [](std::uint32_t frame) { return frame == 9900; }};
    const auto resume = [&] { return NativeSave::LoadNetwork(file.name.c_str(), request); };
    const auto publish = [&](const NativeSave::NetworkRecord* record) {
        Require(Save(file, SaveFormat::Version, SaveFormat::Layout, false, false, NativeSave::Network,
            record) == S_OK, "publish network save");
    };
    Require(!resume(), "network reader refuses offline payloads");
    publish(nullptr);
    Require(!resume(), "missing network stream");
    auto incompatible = stamp;
    --incompatible.revision;
    publish(&incompatible);
    Require(!resume(), "reject old network layout");
    incompatible = stamp;
    ++incompatible.protocol;
    publish(&incompatible);
    Require(!resume(), "reject incompatible network protocol");
    publish(&stamp);
    request.record.house = 0;
    Require(!resume(), "another local player");
    request.record = stamp;
    ++request.record.match;
    Require(!resume() && !Load_Game(file.name.c_str()) && !multiplayer.paused && !multiplayer.objectReads,
        "wrong match and wrong mode rejected before retiring the current world");
    request.record = stamp;
    incompatible = stamp;
    ++incompatible.frame;
    publish(&incompatible);
    Require(!resume() && !multiplayer.finished && Scenario().phase == Phase::Idle,
        "inconsistent restored frame cannot activate");
    ScenarioFixture resumed{{}, file};
    scenario = &resumed;
    publish(&stamp);
    Require(resume() && resumed.finished && resumed.radarRebuilds == 1 && resumed.type == NativeSave::Network &&
        request.record.frame == 9900 && request.record.crc == 77 && request.record.map == 122,
        "network save retry restores the graph, map and synchronization point");

    const auto preparedBeforeReplay = YR::BattleAssets::preparations;
    ScenarioFixture replay{{}, file};
    scenario = &replay;
    YR::Spawn::Replay::KeyframeFile copy;
    Require(copy.CopySave(file.path.c_str(), 256u << 20) != 0, "stage published network save");
    auto image = copy.Read();
    Require(image && !Load_Replay_Checkpoint(image), "ordinary replay loader refuses network saves");
    const auto restore = [&](NativeSave::NetworkRecord expected) {
        NativeSave::NetworkLoad load{expected, request.checkPlayers};
        return NativeSave::LoadNetworkCheckpoint(image, load);
    };
    auto wrong = stamp;
    ++wrong.house;
    Require(!restore(wrong), "checkpoint player mismatch");
    wrong = stamp;
    ++wrong.match;
    Require(!restore(wrong), "checkpoint match mismatch");
    wrong = stamp;
    ++wrong.map;
    Require(!restore(wrong), "checkpoint map mismatch");
    wrong = stamp;
    ++wrong.frame;
    Require(!restore(wrong), "checkpoint frame mismatch");
    wrong = stamp;
    ++wrong.crc;
    Require(!restore(wrong) && !replay.paused && !replay.objectReads, "checkpoint CRC mismatch before world load");
    Require(restore(stamp) && replay.finished && replay.type == NativeSave::Skirmish,
        "restore a verified network recording strictly offline");
    Require(YR::BattleAssets::preparations == preparedBeforeReplay, "checkpoint restores reuse the current assets");
    scenario = nullptr;
    Require(CoRevokeClassObject(cookie) == S_OK, "revoke test compression class");
    std::puts("x64 Load_Game: file and compression failures preserve the scenario, same-version retry succeeds, incomplete loads release streams and requests");
}

void CheckFreshProcess(const SaveFixture &file)
{
    wchar_t executable[MAX_PATH];
    DWORD length = GetModuleFileNameW(nullptr, executable, MAX_PATH);
    Require(length && length < MAX_PATH, "test executable path");
    std::wstring command = std::wstring(L"\"") + executable + L"\" --load-fixture \"" + file.path + L"\"";
    STARTUPINFOW startup{}; startup.cb = sizeof(startup);
    PROCESS_INFORMATION process{};
    Require(CreateProcessW(nullptr, command.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &startup, &process), "start fresh save reader");
    DWORD waited = WaitForSingleObject(process.hProcess, 10000);
    DWORD exitCode = 1;
    bool exited = waited == WAIT_OBJECT_0 && GetExitCodeProcess(process.hProcess, &exitCode);
    CloseHandle(process.hThread); CloseHandle(process.hProcess);
    Require(exited && exitCode == 0, "fresh process restores saved graph");
}

void CheckAutoSave(const SaveFixture& file)
{
    const char* name = file.name.c_str();
    struct CheckpointLog {
        DWORD copyThread{}, publishThread{};
        bool readable{};
        unsigned discarded{};
    } log;
    struct TestSidecar final : NativeSave::AutoSaveSidecar {
        unsigned& published;
        explicit TestSidecar(unsigned& count) : published(count) {}
        void Publish() noexcept override { ++published; }
    };
    unsigned published=0;
    struct TestCheckpoint final : NativeSave::AutoSaveCheckpoint {
        CheckpointLog& log;
        explicit TestCheckpoint(CheckpointLog& l) : log(l) {}
        ~TestCheckpoint() override { ++log.discarded; }
        void Copy(const wchar_t* path) noexcept override {
            log.copyThread = GetCurrentThreadId();
            HANDLE f = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
            if (f != INVALID_HANDLE_VALUE) {
                log.readable = GetFileSize(f, nullptr) > 0;
                CloseHandle(f);
            }
        }
        void Publish() noexcept override { log.publishThread = GetCurrentThreadId(); }
    };
    auto capture = [&](SaveVersionInfo& info, IStream* stream, NativeSave::AutoSaveState& state) {
        state.sidecar=std::make_unique<TestSidecar>(published);
        state.checkpoint = std::make_unique<TestCheckpoint>(log);
        return CaptureGraph(info, stream, state);
    };
    Require(autoSave.Start(name, {27, 2}, capture) && autoSave.Busy(), "submit autosave");
    Require(!autoSave.Start(name, {0, 2}, CaptureGraph), "reject overlapping capture");
    Require(autoSave.Finish() && autoSave.Ready() && !COMRefCount, "publish without engine COM references");
    Require(published==1,"one optional thumbnail after successful publication");
    Require(log.readable && log.copyThread && log.copyThread != GetCurrentThreadId() &&
        log.publishThread == GetCurrentThreadId() && log.discarded == 1,
        "copy the sealed image on the worker and publish its checkpoint on the owner");
    log = {};
    CheckFreshProcess(file);
    {
        IStoragePtr storage;
        IStreamPtr mission;
        int id = 0;
        Require(SUCCEEDED(StgOpenStorage(file.path.c_str(), nullptr, STGM_READ | STGM_SHARE_DENY_WRITE, nullptr, 0, &storage)) &&
            SUCCEEDED(storage->OpenStream(L"CustomMissionID", nullptr, STGM_READ | STGM_SHARE_EXCLUSIVE, 0, &mission)) &&
            SUCCEEDED(Read_Exact(mission, &id, sizeof(id))) && id == 27, "preserve mission metadata");
        mission.Release(); // ClientSave reopens this stream with exclusive sharing.
        NativeSave::ClientSave client;
        Require(client.Read(storage, true) && client.mission == 27 && client.speed == 2,
            "autosave preserves client mission and speed");
        CheckMetadata(storage);
    }
    Require(!autoSave.Start(name, {0, 2}, [](SaveVersionInfo&, IStream* stream, NativeSave::AutoSaveState&) {
        int value = 1;
        return SUCCEEDED(Write_Exact(stream, &value, sizeof(value))) && FAILED(stream->Write(nullptr, 1, nullptr));
    }) && !autoSave.Busy(), "ignored write error invalidates capture");
    Require(!autoSave.Start(name, {0, 2}, [](SaveVersionInfo&, IStream*, NativeSave::AutoSaveState&) { return false; }), "reject failed capture");
    HANDLE lock = CreateFileW(file.path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    Require(lock != INVALID_HANDLE_VALUE, "lock previous slot");
    Require(autoSave.Start(name, {0, 2}, [&](SaveVersionInfo&, IStream* stream, NativeSave::AutoSaveState& state) {
        state.sidecar=std::make_unique<TestSidecar>(published);
        state.checkpoint = std::make_unique<TestCheckpoint>(log);
        if (!GameExtensions::Modules::fixtureHub.Capture(state.modules.bytes)) return false;
        int value = 5;
        return SUCCEEDED(Write_Exact(stream, &value, sizeof(value)));
    }) && !autoSave.Finish(), "publication failure reported");
    Require(published==1,"locked autosave leaves thumbnail intact");
    Require(log.readable && !log.publishThread && log.discarded == 1,
        "locked autosave slot discards the staged checkpoint without publication");
    CloseHandle(lock);
    CheckFreshProcess(file);

    // A discarded image must never seed the next stream's first delta.
    Require(!autoSave.Start(name, {0, 2}, [](SaveVersionInfo&, IStream* stream, NativeSave::AutoSaveState&) {
        BYTE seed[128]{};
        Require(SUCCEEDED(Write_Exact(stream, seed, sizeof(seed))), "seed abandoned image");
        return false;
    }), "discard partial snapshot");
    std::vector<BYTE> bytes(2 * 1024 * 1024 + 7, 41);
    bytes[1024 * 1024] = 23;
    bytes.back() = 59;
    Require(autoSave.Start(name, {0, 2}, [&](SaveVersionInfo&, IStream* stream, NativeSave::AutoSaveState& state) {
        if (!GameExtensions::Modules::fixtureHub.Capture(state.modules.bytes)) return false;
        if (FAILED(Write_Exact(stream, bytes.data(), 5)) ||
            FAILED(Write_Exact(stream, bytes.data() + 5, ULONG(bytes.size() - 5)))) return false;
        // Interleaved IDs, changing record lengths, unaligned source, empty,
        // sparse and dense masks on both sides of the 64-word boundary.
        std::vector<BYTE> record(16386);
        auto append = [&](const BYTE* data, ULONG n) {
            bytes.insert(bytes.end(), data, data + n);
            return SUCCEEDED(Write_Exact(stream, data, n));
        };
        for (ULONG n : {120, 128, 408, 512, 520, 9880, 16384, 16385}) {
            BYTE* data = record.data() + 1;
            memset(data, 0, n);
            if (!append(data, n) || !append(reinterpret_cast<const BYTE*>(&n), sizeof(n)) ||
                !append(data, n)) return false;
            // Exercise both 32-bit halves of all eight SIMD lanes in isolation.
            for (unsigned lane = 0; lane < 16; ++lane) {
                data[lane * 4 + 3] ^= 0x80;
                if (!append(data, n)) return false;
            }
            data[0] = 7;
            data[n - 1] = 9;
            if (n >= 520) data[511] = 61;
            if (!append(data, n)) return false;
            for (unsigned int j = 0; j < 20; ++j) {
                memset(data, j + 1, n);
                if (!append(data, n)) return false;
            }
        }
        return true;
    }) && autoSave.Finish(), "retry with split writes and repeated records across pages");
    std::vector<BYTE> actual(bytes.size());
    IStoragePtr storage;
    IStreamPtr contents;
    CStreamClass reader;
    Require(SUCCEEDED(StgOpenStorage(file.path.c_str(), nullptr, STGM_READ | STGM_SHARE_DENY_WRITE, nullptr, 0, &storage)) &&
        SUCCEEDED(storage->OpenStream(L"CONTENTS", nullptr, STGM_READ | STGM_SHARE_EXCLUSIVE, 0, &contents)) &&
        SUCCEEDED(reader.Link_Stream(contents)) && SUCCEEDED(Read_Exact(&reader, actual.data(), ULONG(actual.size()))) &&
        actual == bytes, "recover all snapshot bytes");
}

int wmain(int argc, wchar_t **argv)
{
    static_assert(sizeof(void*) == 8);
    Require(SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED)), "initialize COM");
    if (argc == 3 && wcscmp(argv[1], L"--load-fixture") == 0) {
        Graph graph;
        unsigned reads;
        Require(Load(argv[2], graph, reads) == S_OK && reads == 2, "fresh process reopens save");
        CheckGraph(graph);
        CoUninitialize();
        return 0;
    }
    {
        SaveFixture file;
        unsigned reads;
        NativeSave::PolicyBlock policy{};
        Require(policy.header.schema == 32 && policy.ValidHeader(0), "current empty policy header");
        for (auto schema : {30U, 31U, 33U}) {
            policy.header.schema = schema;
            Require(!policy.ValidHeader(0), "reject prior, isolated and unknown policy schemas");
        }
        CheckMetadataFailures();
        CheckAutoSave(file);
        Require(Save(file) == S_OK, "publish native save");
        CheckFreshProcess(file);
        Graph first;
        Require(Load(file.path, first, reads) == S_OK && reads == 2, "reopen native save");
        CheckGraph(first);
        Require(Save(file, SaveFormat::Version, SaveFormat::Layout, false, true) == STG_E_MEDIUMFULL, "abort replacement");
        Graph preserved;
        Require(Load(file.path, preserved, reads) == S_OK, "aborted save preserves published file");
        CheckGraph(preserved);
        for (auto [version, layout] : {std::pair{1, 178328U}, std::pair{2, 0x64000001U},
                 std::pair{2, 0x64000015U}, std::pair{2, 0x64000016U}, std::pair{2, 0x64000017U}, std::pair{2, 0x64000018U}, std::pair{2, 0x64000019U}, std::pair{2, 0x6400001AU}, std::pair{2, 0x6400001BU},
                 std::pair{2, 0x6400001EU}, std::pair{2, 0x6400001FU}, std::pair{2, 0x64000021U},
                 std::pair{5, 0x64000023U}, std::pair{5, 0x64000024U},
                 std::pair{2, 0x64000020U}, std::pair{2, SaveFormat::Layout},
                 std::pair{3, 0x64000021U}, std::pair{3, SaveFormat::Layout},
                 std::pair{4, 0x64000022U}, std::pair{4, SaveFormat::Layout},
                 std::pair{108, 0x6400009CU}, std::pair{108, SaveFormat::Layout},
                 std::pair{107, 0x6400009BU}, std::pair{106, 0x6400009AU},
                 std::pair{105, 0x64000093U}, // isolated AE layout
                 std::pair{84, 0x64000083U}, // before delayed rounds retained their original houses
                 std::pair{SaveFormat::Version, SaveFormat::Layout - 1},
                 std::pair{SaveFormat::Version, SaveFormat::Layout + 1},
                 std::pair{SaveFormat::Version + 1, SaveFormat::Layout}}) {
            Require(Save(file, version, layout) == S_OK, "publish incompatible fixture");
            Graph rejected;
            Require(Load(file.path, rejected, reads) == STG_E_OLDFORMAT && reads == 0, "reject incompatible metadata before object reads");
        }
        Require(Save(file, SaveFormat::Version, SaveFormat::Layout, true) == S_OK, "publish unresolved fixture");
        Graph unresolved;
        Require(FAILED(Load(file.path, unresolved, reads)) && reads == 2, "reject unresolved object graph");
        Require(unresolved.first.next == nullptr && unresolved.second.next == nullptr && unresolved.references[0] == nullptr, "failed resolution publishes no partial references");
        for (ULONGLONG size : {0ULL, 1ULL, 7ULL, 8ULL, 9ULL, 32ULL}) {
            Require(Save(file) == S_OK, "publish truncation fixture");
            TruncateContents(file, size);
            Graph rejected;
            Require(FAILED(Load(file.path, rejected, reads)), "reject truncated compressed contents");
        }
        Require(Save(file) == S_OK, "publish missing contents fixture");
        {
            IStoragePtr storage;
            Require(StgOpenStorage(file.path.c_str(), nullptr, STGM_READWRITE | STGM_SHARE_EXCLUSIVE, nullptr, 0, &storage) == S_OK, "open missing contents fixture");
            Require(storage->DestroyElement(L"CONTENTS") == S_OK && storage->Commit(0) == S_OK, "remove contents");
        }
        Graph absent;
        Require(FAILED(Load(file.path, absent, reads)) && reads == 0, "reject missing contents before object reads");
        {
            HANDLE invalid = CreateFileW(file.path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
            Require(invalid != INVALID_HANDLE_VALUE, "open invalid container fixture");
            DWORD written;
            const char bytes[] = "bad save";
            Require(WriteFile(invalid, bytes, sizeof(bytes), &written, nullptr) && written == sizeof(bytes), "write invalid container");
            CloseHandle(invalid);
        }
        Graph invalid;
        Require(FAILED(Load(file.path, invalid, reads)) && reads == 0, "reject invalid compound file before object reads");
        // Truncate late enough that both object mappings and reference slots are queued.
        Require(Save(file) == S_OK, "publish late truncation fixture");
        TruncateContents(file, 70000);
        Graph incomplete;
        Require(FAILED(Load(file.path, incomplete, reads)) && reads == 2, "reject late stream failure");
        incomplete.first.next = &incomplete.first;
        Require(Swizzler.Reset() == S_OK && incomplete.first.next == &incomplete.first, "failed load discards stale queued slots");
        Require(Save(file) == S_OK && Load(file.path, incomplete, reads) == S_OK, "valid load succeeds after failed load");
        CheckGraph(incomplete);
        Require(COMRefCount == 0, "compressed stream interfaces balanced");
        CheckReferenceRead();
        CheckProductionLoad(file);
    }
    CoUninitialize();
    std::puts("x64 save file roundtrip: metadata, compressed graph, cycles, aliases, version rejection, abort and failure cleanup passed");
}
