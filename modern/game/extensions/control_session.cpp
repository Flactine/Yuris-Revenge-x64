// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "../debug_log.h"
#include "geometry.h"
#include "control_session.h"
#include "client_binding.h"
#include "loose_assets.h"
#include "archive_file.h"
#include "resource_files.h"
#include "archive_asset_kind.h"
#include "mixfile.h"
#include "achievement.h"
#include "techno_ref.h"
#include "game/common_house.h"
#include "optional_policies.h"
#include "anim.h"
#include "animtype.h"
#include "techno.h"
#include "techtype.h"
#include "building.h"
#include "builtype.h"
#include "unittype.h"
#include "infatype.h"
#include "airctype.h"
#include "game/common_lifetime.h"
#include <set>
#include <sstream>
#include <objbase.h>
#include <cstring>
#include <vector>
#include "loose_asset_index.h"
#include "extension_ui.h"
#include "service_lookup.h"
#include "rules_session.h"
#include "yard_ui.h"
#include "game/ares_csf.h"
#include "game/spawn.h"
#include "globals.h"
#include "_map.h"
#include "_rules.h"
#include "_command.h"
#include "command.h"
#include "advanced_drive.h"
#include "map.h"
#include "house.h"
#include "houstype.h"
#include "session.h"
#include "scenario.h"
#include "ccini.h"
#include "xstraw.h"
#include <memory>
#include "conquer.h"
#include "counter_runtime.h"
#include <map>
#include <array>
#include <cstddef>

namespace GameExtensions::LooseAssets {
static int ResolveAsset(const char* path,void* dst,int capacity) noexcept
{
    if (!path || !*path || YR::ArchiveAssets::Classify(path)==YR::ArchiveAssets::Kind::NativeOnly) return 0;
    const auto* files=Lookup<YR_ResourceFilesV1>(YR_RESOURCE_FILES_SERVICE,1);
    if (!files || !files->begin || !files->size || !files->read) return 0;
    if (dst) return capacity>0 && capacity<=YR_RESOURCE_LIMIT ?
        files->read(path,static_cast<uint8_t*>(dst),capacity) : 0;
    const auto bytes=files->size(path);
    return bytes>0 && bytes<=YR_RESOURCE_LIMIT ? -bytes : 0;
}
static const YR_ResourceBatchV1* BatchReader() noexcept
{
    if (resolve!=ResolveAsset) return nullptr;
    const auto* api=static_cast<const YR_ResourceBatchV1*>(
        GameModule().FindService(YR_RESOURCE_FILES_SERVICE,1,sizeof(YR_ResourceBatchV1)));
    return api && api->base.struct_size>=sizeof(*api) && api->preload ? api : nullptr;
}
bool CanPreload() noexcept { return BatchReader()!=nullptr; }
void Preload(const char* const* names,unsigned count) noexcept
{
    // Only at load boundaries. A callback may have reloaded the service.
    const auto* batch=BatchReader();
    if (!batch || !names || count<2 || count>32) return;
    const char* assets[32];
    unsigned n=0;
    for (unsigned i=0;i<count;++i)
        if (names[i] && YR::ArchiveAssets::Classify(names[i])!=YR::ArchiveAssets::Kind::NativeOnly)
            assets[n++]=names[i];
    if (n>=2) batch->preload(assets,n);
}
void MountArchives()
{
    // Rule selection precedes Configure. Reuse the same authenticated file
    // service and index across startup passes, never a borrowed service pointer.
    static thread_local uint64_t mountedRevision{};
    const auto revision=GameModule().ServiceRevision();
    if (resolve==ResolveAsset && mountedRevision==revision) return;
    mountedRevision=revision;
    resolve=nullptr;
    const auto* files=Lookup<YR_ResourceFilesV1>(YR_RESOURCE_FILES_SERVICE,1);
    if (files && files->begin && files->size && files->read) {
        wchar_t path[32768]{};
        const auto n=GetModuleFileNameW(nullptr,path,32768);
        auto* split=n && n<32768 ? wcsrchr(path,L'\\') : nullptr;
        if (split) *split=0;
        if (files->begin(split ? reinterpret_cast<const uint16_t*>(path) : nullptr) && split)
            resolve=ResolveAsset;
    }
}

void Configure(CCINIClass& ini,bool first)
{
    if (first) MountArchives();
    const auto* api=Lookup<YR_LooseAssetsV1>(YR_LOOSE_ASSETS_SERVICE,1);
    if (!api || !api->parse) { if (first && active.load()) Publish(); return; }
    constexpr auto section="GlobalControls",key="Files.IgnoreRoot";
    ini.Reset();
    if (!ini.Is_Present(section,key)) {
        if (first) Publish();
        ini.Reset();
        return;
    }
    try {
        auto index=std::make_shared<Index>();
        auto& root=index->directory;
        root.resize(32768);
        const auto n=GetModuleFileNameW(nullptr,root.data(),DWORD(root.size()));
        if (!n || n>=root.size()) { Publish(); return; }
        root.resize(n);
        root.resize(root.find_last_of(L"\\/")+1);
        std::string values(32768,0);
        const int size=ini.Get_String(section,key,"",values.data(),int(values.size()));
        ini.Reset();
        if (size<0 || size>=int(values.size()-1) || !api->parse(values.c_str(),index.get(),
            [](void* ctx,const char* file) noexcept -> int32_t {
                if (!file || !*file) return 0;
                try {
                    auto value=YR::Unicode::Wide(file);
                    if (value.empty() || value.find_first_of(L"\\/:*?\"")!=std::wstring::npos) return 0;
                    static_cast<Index*>(ctx)->names.insert(std::move(value));
                    return 1;
                } catch (...) { return 0; }
            })) { Publish(); return; }
        Publish(std::move(index));
    } catch (...) { Publish(); }
}
}

namespace GameExtensions::Control {
namespace {
const YR_ControlPolicyV1* Policy()
{
    const auto* p=Lookup<YR_ControlPolicyV1>(YR_CONTROL_POLICY_SERVICE,1);
    return p && p->decide ? p : nullptr;
}
HouseClass* At(int id)
{
    return id>=0 && id<Houses.Count() ? Houses[id] : nullptr;
}
HouseClass* ProfileOwner()
{
    return PlayerPtr && PlayerPtr->LocalControl.Mode ? At(PlayerPtr->LocalControl.Home) : PlayerPtr;
}
bool Eligible(const HouseClass* h)
{
    return h && h->Class && !h->Class->IsMultiplayPassive && !h->IsDefeated &&
        !h->DebugControl.Active && !YR::Spawn::IsInitialObserver(h);
}
void Pause(HouseClass& h)
{
    h.LocalControl.Saved=16u | unsigned(h.IsHuman) | unsigned(h.IsPlayerControl)*2u |
        unsigned(h.IsAITriggersOn)*4u | unsigned(h.IsBaseBuilding)*8u;
    h.IsHuman=h.IsPlayerControl=true;
    h.IsAITriggersOn=h.IsBaseBuilding=false;
}
void Resume(HouseClass& h)
{
    const unsigned flags=h.LocalControl.Saved;
    if (!flags) return;
    h.IsHuman=(flags&1)!=0;
    h.IsPlayerControl=(flags&2)!=0;
    h.IsAITriggersOn=(flags&4)!=0;
    h.IsBaseBuilding=(flags&8)!=0;
    h.LocalControl.Saved=0;
}
void Switch(HouseClass& next,int mode)
{
    auto& old=*PlayerPtr;
    auto& s=old.LocalControl;
    const int home=s.Mode ? s.Home : int(old.HeapID);
    const int side=s.Mode ? s.Side : int(Scen->PlayerSideIndex);
    const bool changed=&next!=&old;
    const bool skin=s.Mode==YR_CONTROL_TAKE || mode==YR_CONTROL_TAKE;
    if (changed) Unselect_All();
    if (s.Mode==YR_CONTROL_TAKE) Resume(old);
    if ((s.Mode==YR_CONTROL_TEST)!=(mode==YR_CONTROL_TEST)) {
        // Only on test-mode entry/exit. Every eligible house must pause
        // once; resume also covers those defeated since entry.
        for (int i=0;i<Houses.Count();++i) if (auto* h=Houses[i]) {
            if (!mode) Resume(*h);
            else if (Eligible(h)) Pause(*h);
        }
    }
    s.Mode=s.Home=s.Side=0;
    if (mode) {
        if (mode==YR_CONTROL_TAKE) Pause(next);
        next.LocalControl.Mode=mode;
        next.LocalControl.Home=home;
        next.LocalControl.Side=side;
    }
    if (!changed) return;
    PlayerPtr=&next;
    Map.IsRepairMode=Map.IsSellMode=Map.IsPowerMode=false;
    // Each of the four independent columns owns its own product references.
    // Let the native house rebuild valid offers on the next logic tick.
    for (auto& column : Map.Column) column.Init_Clear();
    Map.ActiveTabIndex=0;
    Map.IsForceCompleteRedraw=Map.IsToRedrawCredits=true;
    next.RecalcRadar=next.IsToLook=true;
    next.Production_Status_Changed();
    ResetUI();
    if (skin) Yard::MapAction(mode ? int(next.Class->Side) : side);
    Map.Flag_To_Redraw(GS_REDRAW_ALL);
}
struct ReverseKey final : CommandClass {
    const char* Get_Unique_Name() const override { return "ReversingStance"; }
    const wchar_t* Get_Category() const override { return AresCSF::CommandText("TXT_CONTROL",L"Control",L"\u63a7\u5236"); }
    const wchar_t* Get_Display_Name() const override { return AresCSF::CommandText("TXT_REVERSING_STANCE",L"Reversing Stance",L"\u5012\u8f66\u59ff\u6001"); }
    const wchar_t* Get_Description() const override {
        return AresCSF::CommandText("TXT_REVERSING_STANCE_DESC",L"Reversing Stance",L"\u5207\u6362\u5012\u8f66\u59ff\u6001");
    }
    void Execute(int) const override { AdvancedDrive::Selection(); }
};
struct PlatformKey final : CommandClass {
    const char* Get_Unique_Name() const override {return "Toggle Platform Menu";}
    const wchar_t* Get_Category() const override {return AresCSF::CommandText("TXT_CONTROL",L"Control",L"\u63a7\u5236");}
    const wchar_t* Get_Display_Name() const override {return AresCSF::CommandText("TXT_TOGGLE_PLATFORM_MENU",L"Toggle Platform Menu",L"\u5207\u6362\u5e73\u53f0\u83dc\u5355");}
    const wchar_t* Get_Description() const override {return Get_Display_Name();}
    void Execute(int) const override {TogglePlatformMenu();}
};
struct Key final : CommandClass {
    int id;
    const char* name;
    const wchar_t* en;
    const wchar_t* zh;
    Key(int i,const char* n,const wchar_t* e,const wchar_t* z):id(i),name(n),en(e),zh(z) {}
    const char* Get_Unique_Name() const override { return name; }
    const wchar_t* Get_Category() const override { return AresCSF::CommandText("TXT_CONTROL",L"Control",L"\u63a7\u5236"); }
    const wchar_t* Get_Display_Name() const override { return AresCSF::CommandText(name,en,zh); }
    const wchar_t* Get_Description() const override { return Get_Display_Name(); }
    void Execute(int) const override { Control::Execute(id); }
};
}
namespace {
struct PendingRecord {
    char id[32];
    int32_t when,parameter;
    uint32_t sequence;
};
std::vector<PendingRecord> queued;
constexpr uint32_t maxQueued=4096;
struct ResultState {
    YR_AchievementSnapshotV1 value{}; // only scalar prefix is serialized below
    char tag[32]{};
    std::map<std::string,int64_t,std::less<>> flags;
    bool frozen{};
    int32_t owner=-1;
} resultState;
bool recordsReady{};
uint64_t recordsRevision{};
const YR_AchievementOutcomeV1* OutcomeAPI() {
    return recordsReady && recordsRevision==GameModule().ServiceRevision() && ProfileOwner() && resultState.owner==int(ProfileOwner()->HeapID) && RulesActive() && !Session.MultiplayerObserver ? Policies::Tail<YR_AchievementOutcomeV1>(YR_ACHIEVEMENT_SERVICE) : nullptr;
}
bool RecordID(const char* id) {
    if (!id || !*id || strnlen(id,32)>=32 || !strcmp(id,".") || !strcmp(id,"..")) return false;
    for (const char* c=id;*c;++c) if (!((*c>='a' && *c<='z') || (*c>='A' && *c<='Z') || (*c>='0' && *c<='9') || *c=='_' || *c=='.' || *c=='-')) return false;
    return true;
}
YR_AchievementSnapshotV1 CaptureResult(HouseClass& h) {
    auto value=resultState.value;
    value.struct_size=sizeof(value);
    std::memcpy(value.match,h.LocalRecords.Match,sizeof value.match);
    value.session=Session.Type==GAME_NORMAL?YR_SESSION_CAMPAIGN:Session.Type==GAME_SKIRMISH?YR_SESSION_SKIRMISH:YR_SESSION_MULTIPLAYER;
    if (!resultState.frozen) {
        if (PlayerPtr && (PlayerPtr->DebugControl.Active || PlayerPtr->LocalControl.Mode)) resultState.flags["DebugMode"]=1;
        value.frames=Frame;value.cash=h.Available_Money();value.net_cash=Counters::NetCash(h);value.points=h.PointTotal;
    }
    return value;
}
std::vector<YR_AchievementFlagV1> BindResult(YR_AchievementSnapshotV1& value) {
    std::vector<YR_AchievementFlagV1> flags;flags.reserve(resultState.flags.size());
    for (const auto& [id,n]:resultState.flags) flags.push_back({id.c_str(),n});
    value.outcome_tag=resultState.tag;value.flag_count=uint32_t(flags.size());value.flags=flags.data();
    return flags;
}
void NotifyResult(unsigned phase) {
    const auto* api=OutcomeAPI();auto* h=ProfileOwner();
    if (!api || !api->outcome || !h || YR::Spawn::IsInitialObserver(h) ||
        (phase==2 && (!api->options || !(api->options()&YR_ACH_EVENT_RULES)))) return;
    auto value=CaptureResult(*h);value.phase=phase;
    const auto flags=BindResult(value);
    if (!api->outcome(&value)) YR::DebugLog::Message("Achievement outcome was not saved.\n");
}
long SaveResult(IStream* stream) {
    ULONG bytes{};
    constexpr ULONG prefix=offsetof(YR_AchievementSnapshotV1,outcome_tag);
    const uint32_t frozen=resultState.frozen,count=uint32_t(resultState.flags.size());
    const auto write=[&](const void* p,ULONG n) {return stream->Write(p,n,&bytes)==S_OK && bytes==n;};
    if (!write(&resultState.value,prefix) || !write(resultState.tag,sizeof resultState.tag) ||
        !write(&frozen,sizeof frozen) || !write(&resultState.owner,sizeof resultState.owner) || !write(&count,sizeof count)) return STG_E_WRITEFAULT;
    for (const auto& [id,n]:resultState.flags) {
        char key[32]{};strcpy_s(key,id.c_str());
        if (!write(key,sizeof key) || !write(&n,sizeof n)) return STG_E_WRITEFAULT;
    }
    return S_OK;
}
long LoadResult(IStream* stream) {
    ResultState pending;ULONG bytes{};uint32_t frozen{},count{};
    constexpr ULONG prefix=offsetof(YR_AchievementSnapshotV1,outcome_tag);
    const auto read=[&](void* p,ULONG n) {return stream->Read(p,n,&bytes)==S_OK && bytes==n;};
    if (!read(&pending.value,prefix) || !read(pending.tag,sizeof pending.tag) || !memchr(pending.tag,0,sizeof pending.tag) ||
        (*pending.tag && !RecordID(pending.tag)) || !read(&frozen,sizeof frozen) || frozen>1 || !read(&pending.owner,sizeof pending.owner) || pending.owner< -1 || pending.owner>255 || !read(&count,sizeof count) || count>65536 ||
        pending.value.result>4 || pending.value.session>YR_SESSION_SKIRMISH || pending.value.frames<0 ||
        pending.value.unit_kills<0 || pending.value.building_kills<0 || pending.value.unit_losses<0 || pending.value.building_losses<0 || pending.value.kill_value<0 ||
        (frozen && !pending.value.result)) return STG_E_INVALIDHEADER;
    for (uint32_t i=0;i<count;++i) {
        char key[32]{};int64_t n{};
        if (!read(key,sizeof key) || !memchr(key,0,sizeof key) || !RecordID(key) || !read(&n,sizeof n) ||
            !pending.flags.emplace(key,n).second) return STG_E_INVALIDHEADER;
    }
    pending.frozen=frozen!=0;resultState=std::move(pending);return S_OK;
}
const YR_AchievementTimingV1* Timing(const YR_AchievementV1* api)
{
    if (!api) return nullptr;
    auto* ext=Policies::Tail<YR_AchievementTimingV1>(YR_ACHIEVEMENT_SERVICE);
    if (!ext || &ext->base.base!=api) return nullptr;
    return ext->timing && ext->finish ? ext : nullptr;
}
}
long SaveRecords(IStream* s)
{
    if (TrackingEvents()) resultState.flags["SaveUsed"]=1;
    const uint32_t n=uint32_t(queued.size());
    ULONG bytes{};
    if (!s || s->Write(&n,sizeof n,&bytes)!=S_OK || bytes!=sizeof n) return STG_E_WRITEFAULT;
    const ULONG size=ULONG(n*sizeof(PendingRecord));
    if (size && (s->Write(queued.data(),size,&bytes)!=S_OK || bytes!=size)) return STG_E_WRITEFAULT;
    return SaveResult(s);
}
long LoadRecords(IStream* s)
{
    queued.clear();
    resultState={};
    uint32_t n{};
    ULONG bytes{};
    if (!s || s->Read(&n,sizeof n,&bytes)!=S_OK || bytes!=sizeof n || n>maxQueued) return STG_E_INVALIDHEADER;
    try {
        std::vector<PendingRecord> pending(n);
        const ULONG size=ULONG(n*sizeof(PendingRecord));
        if (size && (s->Read(pending.data(),size,&bytes)!=S_OK || bytes!=size)) return STG_E_INVALIDHEADER;
        uint32_t previous=0;
        // Validate the saved requests before publishing any of them.
        for (const auto& row:pending) {
            if (!row.id[0] || !memchr(row.id,0,sizeof row.id) || row.when<YR_RECORD_WIN ||
                row.when>YR_RECORD_END || row.sequence<=previous) return STG_E_INVALIDHEADER;
            previous=row.sequence;
        }
        const auto loaded=LoadResult(s);if (loaded!=S_OK) return loaded;
        resultState.flags["SaveUsed"]=1;
        queued.swap(pending);
        return S_OK;
    } catch (...) { return E_OUTOFMEMORY; }
}
void FinishRecords(bool won)
{
    if (!resultState.frozen) {
        if (auto* h=ProfileOwner();h && OutcomeAPI()) {
            resultState.value=CaptureResult(*h);resultState.value.result=won?1:2;
            resultState.value.outcome_tag=nullptr;resultState.value.flags=nullptr;resultState.value.flag_count=0;
            resultState.frozen=true;
            NotifyResult(0);
        }
    }
    std::vector<PendingRecord> pending;
    pending.swap(queued);
    if (!RulesActive() || Session.MultiplayerObserver) return;
    auto* h=ProfileOwner();
    auto* api=Timing(Lookup<YR_AchievementV1>(YR_ACHIEVEMENT_SERVICE,1));
    if (!h || !api || YR::Spawn::IsInitialObserver(h)) return;
    YR_ImmediateRecordV1 snapshot{};
    std::memcpy(snapshot.match,h->LocalRecords.Match,sizeof snapshot.match);
    snapshot.frames=Frame;
    snapshot.cash=h->Available_Money();
    // Complete only queued actions. Aborts and restarts never visit this path.
    for (const auto& op:pending) {
        if (op.sequence>h->LocalRecords.Sequence || api->timing(op.id)!=op.when ||
            (op.when!=YR_RECORD_END && op.when!=(won ? YR_RECORD_WIN : YR_RECORD_LOSS))) continue;
        snapshot.sequence=op.sequence;
        snapshot.parameter=op.parameter;
        auto context=CaptureResult(*h);context.sequence=op.sequence;context.parameter=op.parameter;
        const auto flags=BindResult(context);
        const auto* extended=OutcomeAPI();
        const bool saved=extended && extended->record_context ? extended->record_context(op.id,&context)!=0 :
            api->finish(op.id,&snapshot,h->PointTotal,h->UnitsLost,h->BuildingsLost,won)!=0;
        if (!saved)
            YR::DebugLog::Message("Achievement result was not saved.\n");
    }
}
static YR_SpawnMetricV1 spawnMetric{};
static uint64_t spawnRevision{};
static bool SpawnRecords() {
    return spawnRevision && spawnRevision==GameModule().ServiceRevision();
}
namespace {
uint32_t challenges{};
uint64_t challengeEpoch{};
const YR_AchievementBattleV1* Challenges(uint32_t bit)
{
    if (!(challenges&bit) || challengeEpoch!=GameModule().ServiceRevision() ||
        !RulesActive() || Session.MultiplayerObserver) return nullptr;
    return Policies::Tail<YR_AchievementBattleV1>(YR_ACHIEVEMENT_SERVICE);
}
int Observe(const YR_AchievementBattleV1& sink,uint32_t bit,const HouseClass& home,
            const TechnoClass& unit,int identity,int value)
{
    if (!unit.TClass || unit.House!=&home || identity<=0 || !sink.challenge) return 0;
    YR_ChallengeEventV1 event{sizeof(event),bit,{},identity,value,unit.TClass->Name(),nullptr};
    std::memcpy(event.match,home.LocalRecords.Match,sizeof(event.match));
    char text[256]{};
    if (bit!=YR_CHALLENGE_BUFFS) {
        const int key=YR::Common::TypeKey::From(*unit.TClass).UnscoredIndex();
        uint32_t flags{};
        if (key<0 || TechnoRefs::TypeInfo(key%4,key/4,text,sizeof(text),&flags)!=YR_TECHNO_OK)
            flags=0;
        if (bit==YR_CHALLENGE_WING && (flags&(YR_TYPE_FIXED_WING_VALID|YR_TYPE_FIXED_WING))!=
            (YR_TYPE_FIXED_WING_VALID|YR_TYPE_FIXED_WING)) return 0;
        if (flags&YR_TYPE_LABEL_VALID) event.description=text;
    }
    return sink.challenge(&event);
}
}
namespace {
void EventProduced(const TechnoClass&,const HouseClass*);
void EventEnemyKilled(const TechnoClass&,const TechnoClass&);
}
void Produced(const TechnoClass& unit,const HouseClass* producer)
{
    EventProduced(unit,producer);
    const auto kind=unit.Fetch_RTTI();
    const auto bit=kind==RTTI_AIRCRAFT ? YR_CHALLENGE_WING : kind==RTTI_UNIT ? YR_CHALLENGE_TANK : 0;
    const auto* sink=Challenges(bit);
    if (!sink || !producer || producer!=ProfileOwner()) return;
    if (Observe(*sink,bit,*producer,unit,unit.Fetch_ID(),1)!=0 && !resultState.frozen) {
        NotifyResult(2);
    }
}
void EnemyKilled(const TechnoClass& victim,const TechnoClass& attacker)
{
    EventEnemyKilled(victim,attacker);
    const auto* sink=Challenges(YR_CHALLENGE_HERO);
    if (!sink || victim.Fetch_RTTI()==RTTI_BUILDING || !victim.House ||
        !victim.House->Class || victim.House->Class->IsMultiplayPassive) return;
    auto* home=ProfileOwner();
    if (!home || home!=attacker.House || home==victim.House || home->Is_Ally(victim.House)) return;
    // A spawned attack may belong to the hero. Follow only this confirmed
    // kill's direct parent links, with the same four-level limit as the mod.
    const TechnoClass* source=&attacker;
    for (int depth=0;source && depth<4;++depth) {
        if (Observe(*sink,YR_CHALLENGE_HERO,*home,*source,victim.Fetch_ID(),1)!=0) {
            if (!resultState.frozen) NotifyResult(2);
            return;
        }
        if (source->SpawnOwner==source) break;
        source=source->SpawnOwner;
    }
}
void ObserveBuffs(const TechnoClass& unit,int count)
{
    const auto* sink=Challenges(YR_CHALLENGE_BUFFS);
    if (!sink || observedBuffPeak<0 || count<=observedBuffPeak || unit.Fetch_RTTI()==RTTI_BUILDING ||
        !unit.IsActive || unit.IsInLimbo || unit.Strength<=0 || !unit.House || unit.House!=ProfileOwner()) return;
    const auto result=Observe(*sink,YR_CHALLENGE_BUFFS,*unit.House,unit,unit.Fetch_ID(),count);
    if (!resultState.frozen) resultState.flags["MaxBuffTypes"]=(std::max)(resultState.flags["MaxBuffTypes"],int64_t(count));
    NotifyResult(2);
    // Do not retry profile I/O each tick on a failed write. Match the legacy
    // ten-type challenge cutoff. The profile's Max operation owns the record.
    if (result<0 || count>=10) observedBuffPeak=-1;
    else observedBuffPeak=count;
}
// Event state uses the existing persisted Flags map; no private DLL layout.
#include "achievement_events.inc"

#include "campaign_records.inc"

void ConfigureRecords(const YR_SidebarConfigV2* cfg)
{
    recordsReady=false;recordsRevision=0;
    challenges=0;
    challengeEpoch=0;
    observedBuffPeak=-1;
    spawnRevision=0;
    spawnMetric={};
    if (!cfg) {queued.clear();resultState={};eventProfile={};}
    const auto* api=Lookup<YR_AchievementV1>(YR_ACHIEVEMENT_SERVICE,1);
    if (!api || !api->configure || !api->accept || !api->record) return;
    auto* h=ProfileOwner();
    if (!cfg || !RulesActive() || !h || Session.MultiplayerObserver || YR::Spawn::IsInitialObserver(h)) {
        api->configure(nullptr,nullptr);
        return;
    }
    const auto* session=Policies::Tail<YR_AchievementSessionV1>(YR_ACHIEVEMENT_SERVICE);
    if (session && session->session && &session->base.base.base.base.base.base==api) {
        // Before configure: the module applies the kind during profile setup.
        // Loading a campaign save keeps GAME_NORMAL for the whole match.
        session->session(Session.Type==GAME_NORMAL ? uint32_t(YR_SESSION_CAMPAIGN) :
            Session.Type==GAME_SKIRMISH ? uint32_t(YR_SESSION_SKIRMISH) : uint32_t(YR_SESSION_MULTIPLAYER));
    }
    // Only this synchronous configuration call sees client campaign overrides.
    CampaignRecords records(*cfg);
    if (!records.Load()) {
        api->configure(nullptr,nullptr);
        YR::DebugLog::Message("Achievement campaign rules could not be read. Recording disabled.\n");
        return;
    }
    cfg=&records.view;
    if (!api->configure(cfg,CampaignRecords::Visit)) return;
    if (resultState.owner>=0 && resultState.owner!=int(h->HeapID)) {api->configure(nullptr,nullptr);return;}
    recordsReady=true;recordsRevision=GameModule().ServiceRevision();
    const auto* battle=Policies::Tail<YR_AchievementBattleV1>(YR_ACHIEVEMENT_SERVICE);
    if (battle && &battle->base.base.base.base.base==api && battle->challenge && battle->challenge_mask) {
        challenges=battle->challenge_mask();
        challengeEpoch=GameModule().ServiceRevision();
        if (challenges&YR_CHALLENGE_BUFFS) observedBuffPeak=0;
    }
    const auto* spawn=Policies::Tail<YR_AchievementSpawnV1>(YR_ACHIEVEMENT_SERVICE);
    if (spawn && spawn->observe_spawn && Timing(api)) {
        // Compatibility only for the pre-metric observer.
        spawnMetric=YRpp::Client::SpawnMetric(Policies::Tail<YR_AchievementMetricV1>(YR_ACHIEVEMENT_SERVICE),
                                               {"SoulGhosts",1});
        if (spawnMetric.id[0] && spawn->base.timing(spawnMetric.id))
            spawnRevision=GameModule().ServiceRevision();
    }
    ConfigureEventProfile(cfg);
    // Allocate the local receipt namespace before any save can be made.
    // Loading that save again must not apply the same Add operation twice.
    auto& identity=h->LocalRecords.Match;
    if (identity[0]|identity[1]|identity[2]|identity[3]) return;
    resultState.owner=h->HeapID;
    // One bounded house-roster pass per fresh local match. Save/load keeps
    // these context facts in ResultState; no per-tick world-object scans.
    int participants=0,allies=0,humanAllies=0,enemyAI=0,hardAI=0;
    for (int i=0;i<Houses.Count();++i) {
        const auto* other=Houses[i];
        if (!other || !other->Class || other->Class->IsMultiplayPassive || YR::Spawn::IsInitialObserver(other) || other->IsDefeated) continue;
        ++participants;if (other==h) continue;
        if (h->Is_Ally(other)) {++allies;if (other->IsHuman) ++humanAllies;}
        else if (!other->IsHuman) {++enemyAI;if (int(other->AI_Difficulty())==2) ++hardAI;}
    }
    auto& flags=resultState.flags;
    flags["Participants"]=(std::max)(1,participants);flags["Allies"]=allies;flags["HumanAllies"]=humanAllies;
    flags["EnemyAI"]=enemyAI;flags["HardEnemyAI"]=hardAI;flags["Side"]=h->Class->Side;
    flags["IsCampaign"]=Session.Type==GAME_NORMAL;
    flags["HouseIndex"]=int(h->HeapID);
    flags["DebugMode"]=PlayerPtr->DebugControl.Active || (RuleINI && RuleINI->Get_Bool("General","TestMode.Enabled",false));
    for (const char* key:{"CampaignMission","CampaignHard","ChallengeSettings","AllRandomAI","HellAI","SmartAI"}) {
        char field[64]{},text[64]{};std::snprintf(field,sizeof field,"Context.%s",key);
        if (!cfg->read(cfg->context,YR_INI_MAP,"AchievementSystem",field,text,sizeof text))
            cfg->read(cfg->context,YR_INI_RULES,"AchievementSystem",field,text,sizeof text);
        char* end=nullptr;const auto n=_strtoi64(text,&end,10);if (end && !*end) flags[key]=n;
    }
    StartEventProfile(*h);
    GUID guid{};
    static_assert(sizeof(identity)==sizeof(guid));
    if (SUCCEEDED(CoCreateGuid(&guid))) std::memcpy(identity,&guid,sizeof guid);
}
// These notifications are local-only. The animation owns the pending key
// until a successful placement or destruction, never the infantry pointer.
static uint64_t SpawnKey(const AnimClass& anim)
{
    return uint64_t(uint32_t(anim.Fetch_ID()))+1;
}
void SpawnSource(const AnimClass& anim,const TechnoClass* source)
{
    if (!SpawnRecords() || !anim.Owner) return;
    PlanSpawn(anim,source,anim.Owner->HeapID);
}
void PlanSpawn(const AnimClass& anim,const TechnoClass* source,int owner)
{
    if (!SpawnRecords() || !anim.Type || !source || !source->TClass) return;
    auto* h=ProfileOwner();
    if (!h || source->House!=h || owner!=h->HeapID) return;
    if (TrackingEvents() && EventTypeInGroup("GhostAnimations",anim.Type->IniName) &&
        EventTypeInGroup("SoulCitizenTypes",source->Techno_Type_Class()->IniName))
        resultState.flags["SoulAnim."+std::to_string(anim.Fetch_ID())]=1;
    Policies::ObserveSpawn({sizeof(YR_SpawnObservationV1),YR_SPAWN_SOURCE,SpawnKey(anim),
        h->HeapID,h->HeapID,h->HeapID,anim.Type->IniName,source->Techno_Type_Class()->IniName});
}
void SpawnLanded(const AnimClass& anim,const TechnoClass& result)
{
    SpawnPlaced(anim.Fetch_ID(),result);
}
void SpawnPlaced(int animation,const TechnoClass& result)
{
    if (!SpawnRecords() || animation<0 || !result.TClass) return;
    auto* h=ProfileOwner();
    if (!h || result.House!=h) return;
    const auto key="SoulAnim."+std::to_string(animation);
    const bool restored=TrackingEvents() && ReadEventFlag(key.c_str()) && EventTypeInGroup("GhostTypes",result.Techno_Type_Class()->IniName);
    const bool observed=Policies::ObserveSpawn({sizeof(YR_SpawnObservationV1),YR_SPAWN_LANDED,uint64_t(uint32_t(animation))+1,
        h->HeapID,h->HeapID,-1,result.Techno_Type_Class()->IniName,nullptr})!=0;
    if (restored || observed) {
        resultState.flags.erase(key);
        AddEventFlag("SoulGhosts");
        Record(spawnMetric.id,h->HeapID,spawnMetric.parameter);
    }
}
void ReleaseSpawn(const AnimClass& anim)
{
    resultState.flags.erase("SoulAnim."+std::to_string(anim.Fetch_ID()));
    if (SpawnRecords()) Policies::ObserveSpawn({sizeof(YR_SpawnObservationV1),YR_SPAWN_RELEASE,
        SpawnKey(anim),-1,-1,-1,nullptr,nullptr});
}
void Record(const char* id,int owner,int parameter)
{
    if (!RulesActive() || Session.MultiplayerObserver || !id || !*id) return;
    auto* h=ProfileOwner();
    if (!h || (owner!=-1 && owner!=h->HeapID) || YR::Spawn::IsInitialObserver(h)) return;
    auto& history=h->LocalRecords;
    if (history.Sequence==UINT32_MAX || !(history.Match[0]|history.Match[1]|history.Match[2]|history.Match[3])) return;
    const auto* api=Lookup<YR_AchievementV1>(YR_ACHIEVEMENT_SERVICE,1);
    if (!api || !api->configure || !api->accept || !api->record) return;
    if (!api->accept(id)) {
        const auto* ext=Timing(api);
        const auto when=ext ? ext->timing(id) : 0;
        if (when<YR_RECORD_WIN || when>YR_RECORD_END || queued.size()>=maxQueued || strnlen(id,32)>=32) return;
        PendingRecord row{};
        strcpy_s(row.id,id);
        row.when=when;
        row.parameter=parameter;
        row.sequence=history.Sequence+1;
        try { queued.push_back(row); ++history.Sequence; } catch (...) {}
        return;
    }
    YR_ImmediateRecordV1 event{};
    std::memcpy(event.match,history.Match,sizeof event.match);
    event.sequence=++history.Sequence;
    event.parameter=parameter;
    event.frames=Frame;
    event.cash=h->Available_Money();
    const auto* extended=Policies::Tail<YR_AchievementStatsV1>(YR_ACHIEVEMENT_SERVICE);
    auto context=CaptureResult(*h);context.sequence=event.sequence;context.parameter=parameter;
    const auto flags=BindResult(context);const auto* contextual=OutcomeAPI();
    const auto ok=contextual && contextual->record_context ? contextual->record_context(id,&context) :
        extended && extended->record_stats ? extended->record_stats(id,&event,h->PointTotal,h->UnitsLost,h->BuildingsLost) : api->record(id,&event);
    if (!ok) YR::DebugLog::Message("Achievement record was not saved.\n");
}
void AbortRecords(bool restarted) {
    if (!resultState.frozen) {
        if (auto* h=ProfileOwner();h && OutcomeAPI()) {
            resultState.value=CaptureResult(*h);resultState.value.result=restarted?4:3;
            resultState.value.outcome_tag=nullptr;resultState.value.flags=nullptr;resultState.value.flag_count=0;
            resultState.frozen=true;NotifyResult(0);
        }
    }
    queued.clear();
}
void ScoreRecords(const HouseClass& house,int score) {
    if (&house!=ProfileOwner() || !resultState.frozen || !resultState.value.result) return;
    resultState.value.score=score;resultState.value.has_score=1;NotifyResult(1);
}
void SetRecordFlag(const char* id,int owner,int64_t value) {
    auto* h=ProfileOwner();
    if (!h || !OutcomeAPI() || resultState.frozen || !RecordID(id) ||
        (owner!=-1 && owner!=h->HeapID) || YR::Spawn::IsInitialObserver(h)) return;
    if (resultState.flags.size()>=65536 && !resultState.flags.contains(id)) return;
    resultState.flags[id]=value;NotifyResult(2);
}
void SetOutcomeTag(const char* id,int owner) {
    auto* h=ProfileOwner();
    if (!h || !OutcomeAPI() || resultState.frozen || !RecordID(id) ||
        (owner!=-1 && owner!=h->HeapID) || YR::Spawn::IsInitialObserver(h)) return;
    strcpy_s(resultState.tag,id);NotifyResult(2);
}
void ConfirmedDeath(const TechnoClass& victim,const HouseClass* killer,const TechnoClass* attacker) {
    EventDeath(victim,killer,attacker);
    const auto* api=OutcomeAPI();auto* h=ProfileOwner();
    if (!api || !h || resultState.frozen || !victim.House || YR::Spawn::IsInitialObserver(h)) return;
    auto& value=resultState.value;
    const bool building=victim.Fetch_RTTI()==RTTI_BUILDING;
    if (victim.House==h) ++(building?value.building_losses:value.unit_losses);
    const uint32_t options=api->options?api->options():0;
    if (killer==h && killer!=victim.House && victim.House->Class &&
        (victim.House->Class->IsMultiplayPassive ? (options&YR_ACH_COUNT_NEUTRAL)!=0 :
            (options&YR_ACH_COUNT_ALLIES)!=0 || !h->Is_Ally(victim.House))) {
        ++(building?value.building_kills:value.unit_kills);
        if (victim.TClass) value.kill_value+=(std::max)(0,victim.TClass->Cost_Of(victim.House));
    }
    // Only registered Event rules are evaluated on a confirmed local outcome,
    // never a per-frame scan. All profile results remain outside simulation.
    if (victim.House==h || killer==h) NotifyResult(2);
}
void Register()
{
    SubscribeEventProfile();
    AllCommands.Add(new PlatformKey);
    AllCommands.Add(new ReverseKey);
    if (!Policy()) return;
    AllCommands.Add(new Key(YR_TEST_TOGGLE,"Toggle Test Mode",L"Toggle Test Mode",L"\u5207\u6362\u6d4b\u8bd5\u6a21\u5f0f"));
    AllCommands.Add(new Key(YR_TEST_NEXT,"Test Next House",L"Test Next House",L"\u6d4b\u8bd5\uff1a\u5207\u6362\u4e0b\u4e00\u9635\u8425"));
    AllCommands.Add(new Key(YR_TEST_HOME,"Test Return Home",L"Test Return Home",L"\u6d4b\u8bd5\uff1a\u8fd4\u56de\u81ea\u5df1\u7684\u9635\u8425"));
    AllCommands.Add(new Key(YR_TAKE_NEXT,"Control Next House",L"Control Next House",L"\u63a7\u5236\u6743\uff1a\u5207\u6362\u4e0b\u4e00\u9635\u8425"));
    AllCommands.Add(new Key(YR_TAKE_HOME,"Control Return Home",L"Control Return Home",L"\u63a7\u5236\u6743\uff1a\u5f52\u8fd8\u539f\u9635\u8425"));
}
static int Decide(const YR_ControlPolicyV1& policy,int action,int current)
{
    unsigned flags=YR_CONTROL_OFFLINE;
    if (Session.Type==GAME_NORMAL) flags|=YR_CONTROL_CAMPAIGN;
    if (!Client::ControlOptions(Policies::Tail<YR_ControlOptionsV1>(YR_CONTROL_POLICY_SERVICE),
                                ConfigView(nullptr,""),flags)) {
        if (RuleINI->Get_Bool("General","TestMode.Enabled",false)) flags|=YR_TEST_ENABLED;
        if (RuleINI->Get_Bool("General","CampaignControl.Enabled",false)) flags|=YR_TAKE_ENABLED;
    }
    return policy.decide(action,current,flags);
}
bool Execute(int action,int index)
{
    if (!RulesActive() || !RuleINI || !Scen || !Eligible(PlayerPtr) || Session.MultiplayerObserver ||
        Map.PendingObjectPtr || Map.PendingObject || Map.IsTargettingMode!=SUPER_NONE) return false;
    const auto* policy=Policy();
    if (!policy) return false;
    const int current=PlayerPtr->LocalControl.Mode;
    const int mode=Decide(*policy,action,current);
    if (unsigned(mode)>YR_CONTROL_TAKE) return false;
    auto* home=current ? At(PlayerPtr->LocalControl.Home) : PlayerPtr;
    if (!Eligible(home) || home->IsToWin || home->IsToLose) return false;
    auto* target=home;
    if (action==YR_TAKE_ACTION) target=At(index);
    else if (action==YR_TAKE_NEXT || action==YR_TEST_NEXT) {
        // One bounded roster search per explicit next-house key.
        target=nullptr;
        for (int step=1; step<Houses.Count(); ++step) {
            auto* h=At((int(PlayerPtr->HeapID)+step)%Houses.Count());
            if (Eligible(h)) { target=h; break; }
        }
    }
    if (!Eligible(target)) return false;
    Switch(*target,mode==YR_CONTROL_TAKE && target==home ? YR_CONTROL_OFF : mode);
    return true;
}
bool FocusTest(HouseClass* target)
{
    // Single clicks may move the current command context only to a house
    // already paused by this test session. Never change unit ownership.
    if (!PlayerPtr || PlayerPtr->LocalControl.Mode!=YR_CONTROL_TEST || !RulesActive() ||
        !Eligible(target) || !target->LocalControl.Saved || Session.MultiplayerObserver ||
        Map.IsTargettingMode!=SUPER_NONE || Map.PendingObject || Map.PendingObjectPtr ||
        Map.IsRepairMode || Map.IsSellMode || Map.IsPowerMode || !Scen) return false;
    const auto* policy=Policy();
    if (!policy) return false;
    if (target==PlayerPtr) return true;
    // A restored test session may still return home after testing is disabled.
    // For every other new focus, apply the same admission rule as the Next key.
    if (target!=At(PlayerPtr->LocalControl.Home) &&
        (!RuleINI || Decide(*policy,YR_TEST_NEXT,YR_CONTROL_TEST)!=YR_CONTROL_TEST)) return false;
    Switch(*target,YR_CONTROL_TEST);
    return true;
}
bool Validate()
{
    const int mode=PlayerPtr ? PlayerPtr->LocalControl.Mode : 0;
    if (mode && (unsigned(mode)>YR_CONTROL_TAKE || !RulesActive() || !Policy() ||
        !Eligible(PlayerPtr) || !Eligible(At(PlayerPtr->LocalControl.Home)) ||
        !PlayerPtr->LocalControl.Saved)) return false;
    if (mode) {
        auto* home=At(PlayerPtr->LocalControl.Home);
        if ((mode==YR_CONTROL_TAKE && home==PlayerPtr) ||
            (mode==YR_CONTROL_TEST && !home->LocalControl.Saved) ||
            Session.MultiplayerObserver) return false;
    }
    // One pass after swizzling. Reject orphan flags on an unrelated house.
    for (int i=0;i<Houses.Count();++i) if (const auto* h=Houses[i]) {
        const auto& s=h->LocalControl;
        if (s.Mode && h!=PlayerPtr) return false;
        if (s.Saved && (!h->IsHuman || !h->IsPlayerControl || h->IsAITriggersOn || h->IsBaseBuilding)) return false;
        if (s.Saved && (s.Saved<16 || s.Saved>=32 || !mode ||
            (mode==YR_CONTROL_TAKE && h!=PlayerPtr))) return false;
    }
    return true;
}
void Defeated(HouseClass& defeated)
{
    EventDefeated(defeated);
    if (!PlayerPtr || !PlayerPtr->LocalControl.Mode || Session.Type!=GAME_SKIRMISH) return;
    auto* home=At(PlayerPtr->LocalControl.Home);
    if (home && (&defeated==home || &defeated==PlayerPtr)) Switch(*home,YR_CONTROL_OFF);
}
}

#include "heading.inc"
#include "environment_runtime.inc"
