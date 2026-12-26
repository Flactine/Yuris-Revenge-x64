// SPDX-License-Identifier: GPL-3.0-or-later
#include "upgrade_batch.h"
#include "game/spawn.h"
namespace GameExtensions::UpgradeWork {
namespace {
struct Candidate {
    const BuildingTypeClass* type;
    int chance;
};
struct Spec {
    int x{},y{},delay{};
    bool manual{},explicitAI{},ignoreLevel{},hide{};
    std::string eva,chances;
    std::vector<int32_t> weights;
    uint64_t binding{};
    std::vector<Candidate> buttons,autoList;
};
using Type=const BuildingTypeClass*;
std::unordered_map<Type,Spec> specs;
std::unordered_map<Type,YR_HubLayoutV1> layouts;
std::map<std::string,std::vector<Candidate>,std::less<>> ordinary;
std::set<int> hidden;
std::vector<Type> hosts;
const YR_UpgradeDecisionV1* Planner() {
    const auto* p=Policies::Tail<YR_UpgradeDecisionV1>(YR_UPGRADE_POLICY_SERVICE);
    return p && p->decode && p->select && p->page ? p : nullptr;
}
void Decode(const char* ids,const char* chances,std::vector<Candidate>& result) {
    if (const auto* p=Planner()) p->decode(ids,chances,&result,[](void* ctx,const char* name,int32_t chance) {
        const int id=BuildingTypeClass::From_Name(name);
        if (unsigned(id)<unsigned(BuildingTypes.Count()) && BuildingTypes[id] && unsigned(chance)<=10000)
            static_cast<std::vector<Candidate>*>(ctx)->push_back({BuildingTypes[id],chance});
    });
}
const Spec* Source(const BuildingClass& host)
{
    if (!enabled || !RulesActive() || !host.Class || !host.House) return nullptr;
    auto it=specs.find(host.Class);
    return it!=specs.end() && (it->second.manual || it->second.explicitAI) ? &it->second : nullptr;
}
bool CanInstall(BuildingClass& host,Type part,bool includeQueued=false)
{
    const auto cfg=specs.find(part);
    return cfg!=specs.end() && host.Can_Upgrade(part,host.House) &&
        host.House->Check_Build_Options(part,false,includeQueued,true,false,false,cfg->second.ignoreLevel)>0;
}
int Quote(BuildingClass& host,Type part)
{
    if (host.PluginOrder.type>=0 || !host.IsActive || host.IsInLimbo || host.Strength<=0 ||
        host.Get_Mission()==MISSION_CONSTRUCTION || host.Get_Mission()==MISSION_DECONSTRUCTION ||
        host.MissionQueue==MISSION_DECONSTRUCTION || !CanInstall(host,part)) return -1;
    return part->Cost_Of(host.House);
}
bool Start(BuildingClass& host,Type part,int cost)
{
    if (cost<0) return false;
    auto& w=host.PluginOrder;
    w.type=part->Fetch_Heap_ID();
    w.owner=host.House->Fetch_ID();
    w.cost=cost;
    w.frames=(std::max)(1,part->Time_To_Build());
    return true;
}
}
#include "upgrade_batch.inc"
int Page(int count,int capacity,int& page,int& pages,int& offset) {
    const auto* p=RulesActive() ? Planner() : nullptr;
    if (!p) return 0;
    const int n=p->page(count,capacity,&page,&pages,&offset);
    if (pages<1 || page<0 || page>=pages || offset<0 || n<1 || n>count || offset>count-n || n>capacity) return 0;
    return n;
}
void Clear()
{
    activeBatches.clear();
    layouts.clear(); specs.clear(); hosts.clear(); ordinary.clear(); hidden.clear(); enabled=false;
}
const YR_HubLayoutV1* HubLayout(Type type)
{
    const auto it=layouts.find(type);
    return it==layouts.end() ? nullptr : &it->second;
}
void Configure(const YR_SidebarConfigV2& cfg,YR_EntryExistsV1 has,const BuildingTypeClass& t)
{
    auto* service=Lookup<YR_UpgradePolicyV1>(YR_UPGRADE_POLICY_SERVICE,1);
    YR_UpgradeRulesV1 value{};
    if (!service || !service->read || !service->read(&cfg,has,t.Name(),&value) || value.delay<0 ||
        value.manual[sizeof value.manual-1] || value.automatic[sizeof value.automatic-1] ||
        value.chances[sizeof value.chances-1] || value.eva[sizeof value.eva-1]) return;
    auto* extension=Policies::Tail<YR_UpgradeHubV1>(YR_UPGRADE_POLICY_SERVICE);
    YR_HubLayoutV1 layout{};
    if (extension && extension->layout && extension->layout(&cfg,has,t.Name(),&layout))
        layouts[&t]=layout;
    auto& spec=specs[&t];
    spec.hide=value.hide!=0;
    spec.ignoreLevel=value.ignore_level!=0;
    spec.eva=value.eva;
    if (*t.PowersUpBuilding) {
        const char* baseName=t.PowersUpBuilding;
        std::string key(baseName);
        for (auto& c:key) c=char(std::toupper(static_cast<unsigned char>(c)));
        ordinary[key].push_back({&t,10000});
    }
    if (!Planner() || (!value.enabled && !value.explicit_ai)) return;
    spec.x=std::clamp(value.x,-8192,8192);
    spec.y=std::clamp(value.y,-8192,8192);
    spec.manual=value.enabled!=0;
    spec.explicitAI=value.explicit_ai!=0;
    spec.delay=value.delay;
    if (!spec.explicitAI && BatchService()) spec.chances=value.chances;
    if (spec.manual) Decode(value.manual,"",spec.buttons);
    if (spec.explicitAI) Decode(value.automatic,value.chances,spec.autoList);
    hosts.push_back(&t);
}
void Finalize()
{
    // Reverse links support the default PowersUpBuilding catalogue. Only
    // opted-in hosts and their own entries are joined once, never on redraw.
    for (auto* type:hosts) {
        auto& s=specs.at(type);
        if (s.manual && s.buttons.empty()) {
            std::string key=type->Name();
            for (auto& c:key) c=char(std::toupper(static_cast<unsigned char>(c)));
            if (auto it=ordinary.find(key);it!=ordinary.end()) s.buttons=it->second;
        }
        BindBatch(type,s);
        std::string{}.swap(s.chances);
        for (const auto& opt:s.buttons) {
            auto rule=specs.find(opt.type);
            if (rule!=specs.end() && rule->second.hide) hidden.insert(opt.type->Fetch_Heap_ID());
        }
    }
    enabled=!hosts.empty();
    hosts.clear(); ordinary.clear();
}
bool Hidden(int id)
{
    return enabled && RulesActive() && hidden.contains(id) && unsigned(id)<unsigned(BuildingTypes.Count());
}
bool CardBuildable(BuildingClass& host,const BuildingTypeClass& part)
{
    // Match BuildingPlugin::Buildable for display. A job occupying the
    // queue must not by itself darken the progress indicator.
    return CanInstall(host,&part,true);
}
Row Options(const BuildingClass& host)
{
    const auto* cfg=Source(host);
    if (!cfg || !cfg->manual || host.House!=PlayerPtr || !host.IsSelected ||
        !host.IsActive || !host.Strength || host.IsInLimbo || host.Get_Mission()==MISSION_CONSTRUCTION ||
        host.Get_Mission()==MISSION_DECONSTRUCTION) return {};
    return {cfg->x,cfg->y,int(cfg->buttons.size())};
}
const BuildingTypeClass* Option(const BuildingClass& host,int index)
{
    auto* cfg=Source(host);
    return cfg && unsigned(index)<cfg->buttons.size() ? cfg->buttons[index].type : nullptr;
}
const BuildingTypeClass* DefenseProduct(const HouseClass& owner,int* progress)
{
    if (progress) *progress=-1;
    if (owner.DefensePluginHost<0 || !enabled || !RulesActive()) return nullptr;
    auto* entry=TargetTracker.Find_Index(owner.DefensePluginHost);
    auto* host=entry ? dynamic_cast<BuildingClass*>(entry->Data) : nullptr;
    if (host && host->Fetch_ID()==owner.DefensePluginHost && host->House==&owner &&
        host->PluginOrder.owner==owner.Fetch_ID() && host->PluginOrder.Valid() &&
        unsigned(host->PluginOrder.type)<unsigned(BuildingTypes.Count()) &&
        host->IsActive && host->Strength>0 && !host->IsInLimbo &&
        host->Get_Mission()!=MISSION_DECONSTRUCTION && host->MissionQueue!=MISSION_DECONSTRUCTION) {
        const auto& w=host->PluginOrder;
        auto* part=BuildingTypes[w.type];
        if (part && part->BuildCat==5) {
            if (progress) *progress=int(int64_t(w.elapsed)*FactoryClass::STEP_COUNT/w.frames);
            return part;
        }
    }
    return nullptr;
}
bool DefenseReserved(HouseClass& owner)
{
    if (DefenseProduct(owner)) return true;
    owner.DefensePluginHost=-1;
    return false;
}
static void ReleaseDefense(BuildingClass& host)
{
    if (host.House && host.House->DefensePluginHost==host.Fetch_ID())
        host.House->DefensePluginHost=-1;
}
void Cancel(BuildingClass& host,bool refund)
{
    auto& w=host.PluginOrder;
    const int paid=refund && host.House && w.owner==host.House->Fetch_ID() ? w.paid : 0;
    ReleaseDefense(host);
    Forget(host);
    Units::CancelHubUpgrade(host);
    w=fresh;
    if (paid>0) host.House->Refund_Money(paid);
}
bool Choose(BuildingClass& host,int slot,bool cancel)
{
    if (unsigned(slot)>=unsigned(Options(host).count)) return false;
    auto* part=Option(host,slot);
    if (!part) return false;
    if (cancel) {
        if (host.PluginOrder.type!=part->Fetch_Heap_ID()) return false;
        Cancel(host,true);
        return true;
    }
    return Start(host,part,Quote(host,part));
}
void Tick(BuildingClass& host)
{
    const auto* spec=Source(host);
    if (!spec) return;
    auto& w=host.PluginOrder;
    if (!host.IsActive || host.IsInLimbo || host.Strength<=0) {
        if (w.type>=0 || w.delay>=0 || w.cursor || w.batch) Cancel(host,false);
        return;
    }
    if (host.Get_Mission()==MISSION_DECONSTRUCTION || host.MissionQueue==MISSION_DECONSTRUCTION) {
        if (w.type>=0 || w.delay>=0 || w.batch) Cancel(host,true);
        return;
    }
    // Ownership and malformed restored orders must retire even while unpowered.
    if (w.type>=0 && (w.owner!=host.House->Fetch_ID() || !w.Valid() ||
        unsigned(w.type)>=unsigned(BuildingTypes.Count()))) {
        Cancel(host,false);
        return;
    }
    if (host.Get_Mission()==MISSION_CONSTRUCTION || !LineJob::Powered(host)) return;
    if (w.type<0) {
        if (host.House->Is_Human_Player() || !host.House->Class || host.House->Class->IsMultiplayPassive) return;
        auto& list=spec->explicitAI ? spec->autoList : spec->buttons;
        if (list.empty()) return;
        const auto* cfg=YR::Spawn::Current();
        if (cfg && (cfg->mode==YR::Spawn::Mode::Network || cfg->replayFile[0] ||
            (cfg->recordReplay && cfg->mode!=YR::Spawn::Mode::Load))) return;
        if (w.batch==-2) return;
        const bool useBatch=w.batch!=-1 && !spec->weights.empty();
        if (w.batch>0 && !useBatch) return;
        if (useBatch) {
            if (w.delay<0) w.delay=spec->delay;
            if (w.delay>0 && --w.delay>0) return;
        }
        const auto* planner=Planner();
        if (!planner) return;
        struct Check {
            BuildingClass& host;
            const std::vector<Candidate>& list;
            QuoteState quote{};
            int Fact(int i,bool modern) {
                quote.Reset();
                if (unsigned(i)>=list.size()) return YR_UPGRADE_INVALID;
                auto* side=host.House;
                const auto* t=list[i].type;
                if (!t || !side) return YR_UPGRADE_INVALID;
                if (modern) {
                    static_assert(BUILDING_UPGRADE_MAX==3);
                    if (host.Upgrades[0]==t || host.Upgrades[1]==t || host.Upgrades[2]==t)
                        return YR_UPGRADE_INSTALLED;
                    if (!specs.contains(t) || (t->PowersUpToLevel!=-1 &&
                        (unsigned(t->PowersUpToLevel)-1u)>=BUILDING_UPGRADE_MAX)) return YR_UPGRADE_INVALID;
                }
                if (t->BuildCat==5 && (DefenseReserved(*side) || ProductionIndex::DefenseBusy(*side) ||
                    (side->Primary_ForDefenses && side->Primary_ForDefenses->Get_Object()))) return YR_UPGRADE_BUSY;
                quote.cost=Quote(host,t);
                if (quote.cost<0) return YR_UPGRADE_WAIT;
                quote.slot=i;
                return YR_UPGRADE_READY;
            }
        } check{host,list};
        YR_UpgradeSelectionV1 choice{int(list.size()),spec->explicitAI,spec->delay,w.delay,w.cursor,w.approved,&check,
            [](void* ctx,int32_t i)->int32_t {
                const auto& c=*static_cast<Check*>(ctx);
                return unsigned(i)<c.list.size() ? c.list[i].chance : 0;
            },
            [](void* ctx)->int32_t {
                static_cast<Check*>(ctx)->quote.drew=true;
                return Random_Pick(0,9999);
            },
            [](void* ctx,int32_t i)->int32_t {
                const int result=static_cast<Check*>(ctx)->Fact(i,false);
                return result==YR_UPGRADE_INVALID ? 0 : result;
            }};
        auto fact=[](void* ctx,int32_t i)->int32_t {return static_cast<Check*>(ctx)->Fact(i,true);};
        auto start=[&](int selected,int cost) {
            const auto* part=list[selected].type;
            if (!Start(host,part,cost)) return false;
            if (part->BuildCat==5) host.House->DefensePluginHost=host.Fetch_ID();
            return true;
        };
        if (useBatch) {
            const auto* api=BatchService();
            if (!api) return;
            const int id=host.Fetch_ID();
            if (!w.batch) {
                try {
                    Batch freshBatch{spec->binding,host.House->Fetch_ID(),{}};
                    freshBatch.pending.resize((list.size()+63)/64);
                    activeBatches.insert_or_assign(id,std::move(freshBatch));
                } catch (...) { return; }
            }
            auto it=activeBatches.find(id);
            if (it==activeBatches.end() || it->second.owner!=host.House->Fetch_ID() ||
                it->second.binding!=spec->binding) { Cancel(host,false); return; }
            const bool handled=RunBatch(w,it->second,*api,choice,fact,check.quote,spec->weights.data(),start);
            if (w.batch<=0) activeBatches.erase(it);
            if (handled) return;
            w.batch=-1;
        }
        auto* queue=Policies::Tail<YR_UpgradeQueueV1>(YR_UPGRADE_POLICY_SERVICE);
        Submit(w,choice,queue,*planner,fact,check.quote,start);
        return;
    }
    auto* part=BuildingTypes[w.type];
    if (!part || !host.Can_Upgrade(part,host.House)) { Cancel(host,true); return; }
    const int due=w.Due();
    if (due>0) {
        if (host.House->Available_Money()<due) return;
        int paid=host.House->Spend_Money(due);
        if (paid!=due) {
            if (paid>0) host.House->Refund_Money(paid);
            return;
        }
        w.paid+=due;
    }
    if (w.elapsed<w.frames && ++w.elapsed<w.frames) return;
    // Manual hub placement holds a fully paid product. After a load or a
    // cancelled cursor, no additional payment or progress tick is possible.
    if (Units::HoldHubUpgrade(host,*part)) return;
    // Installation uses the native upgrade path. Success consumes the
    // transient product synchronously. Never touch that pointer afterward.
    auto* player=host.House;
    const int paid=w.paid;
    const bool valid=CanInstall(host,part) && Map[host.PositionCoord].Cell_Building()==&host;
    ReleaseDefense(host);
    w.type=w.owner=-1;
    w.paid=w.elapsed=w.frames=w.cost=0;
    auto* product=valid ? new BuildingClass(part,player) : nullptr;
    if (!product || !product->Unlimbo(host.PositionCoord,DIR_N)) {
        if (product) product->Delete_Me();
        if (paid>0) player->Refund_Money(paid);
        return;
    }
    const auto& voice=specs.at(part).eva;
    if (player==PlayerPtr && !voice.empty()) VoxClass::Play(voice.c_str(),-1,-1);
}
}
