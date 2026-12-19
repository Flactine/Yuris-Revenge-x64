// SPDX-License-Identifier: GPL-3.0-or-later
namespace GameExtensions::UpgradeWork {
namespace {
struct Candidate {
    const BuildingTypeClass* type;
    int chance;
};
struct Spec {
    int x{},y{},delay{};
    bool manual{},explicitAI{},ignoreLevel{},hide{};
    std::string eva;
    std::vector<Candidate> buttons,autoList;
};
using Type=const BuildingTypeClass*;
std::unordered_map<Type,Spec> specs;
std::unordered_map<Type,YR_HubLayoutV1> layouts;
std::map<std::string,std::vector<Candidate>,std::less<>> ordinary;
std::set<int> hidden;
std::vector<Type> hosts;
void Decode(const char* ids,const char* chances,std::vector<Candidate>& result)
{
    std::string_view names(ids),weights(chances);
    auto next=[](std::string_view& text) {
        const auto end=text.find(',');
        auto token=text.substr(0,end);
        text.remove_prefix(end==text.npos ? text.size() : end+1);
        auto begin=token.find_first_not_of(" \t");
        if (begin==token.npos) return std::string_view{};
        return token.substr(begin,token.find_last_not_of(" \t")-begin+1);
    };
    // Resolve each configured candidate once during rules binding, including
    // the chance paired with an invalid name. Never search type pools on AI ticks.
    while (!names.empty() && result.size()<64) {
        auto name=next(names),weight=next(weights);
        if (name.empty()) continue;
        const int id=BuildingTypeClass::From_Name(std::string(name).c_str());
        if (unsigned(id)>=unsigned(BuildingTypes.Count()) || !BuildingTypes[id]) continue;
        int chance=10000;
        if (!weight.empty()) {
            const bool percent=weight.back()=='%';
            if (percent) weight.remove_suffix(1);
            double value{};
            auto last=weight.data()+weight.size();
            auto parsed=std::from_chars(weight.data(),last,value);
            if (parsed.ec!=std::errc{} || parsed.ptr!=last || !std::isfinite(value)) continue;
            chance=int(std::clamp(value/(percent ? 100. : 1.),0.,1.)*10000.+.5);
        }
        result.push_back({BuildingTypes[id],chance});
    }
}
const Spec* Source(const BuildingClass& host)
{
    if (!enabled || !RulesActive() || !host.Class || !host.House) return nullptr;
    auto it=specs.find(host.Class);
    return it!=specs.end() && (it->second.manual || it->second.explicitAI) ? &it->second : nullptr;
}
bool CanInstall(BuildingClass& host,Type part)
{
    const auto cfg=specs.find(part);
    return cfg!=specs.end() && host.Can_Upgrade(part,host.House) &&
        host.House->Check_Build_Options(part,false,false,true,false,false,cfg->second.ignoreLevel)>0;
}
bool Start(BuildingClass& host,Type part)
{
    auto& w=host.PluginOrder;
    if (w.type>=0 || !host.IsActive || host.IsInLimbo || host.Strength<=0 ||
        host.Get_Mission()==MISSION_CONSTRUCTION || host.Get_Mission()==MISSION_DECONSTRUCTION ||
        host.MissionQueue==MISSION_DECONSTRUCTION || !CanInstall(host,part)) return false;
    const int cost=part->Cost_Of(host.House);
    if (cost<0) return false;
    w.type=part->Fetch_Heap_ID();
    w.owner=host.House->Fetch_ID();
    w.cost=cost;
    w.frames=(std::max)(1,part->Time_To_Build());
    return true;
}
}
void Clear()
{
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
    if (!value.enabled && !value.explicit_ai) return;
    spec.x=std::clamp(value.x,-8192,8192);
    spec.y=std::clamp(value.y,-8192,8192);
    spec.manual=value.enabled!=0;
    spec.explicitAI=value.explicit_ai!=0;
    spec.delay=value.delay;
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
        if (!s.manual) continue;
        if (s.buttons.empty()) {
            std::string key=type->Name();
            for (auto& c:key) c=char(std::toupper(static_cast<unsigned char>(c)));
            if (auto it=ordinary.find(key);it!=ordinary.end()) s.buttons=it->second;
        }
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
    return Start(host,part);
}
void Tick(BuildingClass& host)
{
    const auto* spec=Source(host);
    if (!spec) return;
    auto& w=host.PluginOrder;
    if (!host.IsActive || host.IsInLimbo || host.Strength<=0) {
        if (w.type>=0 || w.delay>=0 || w.cursor) Cancel(host,false);
        return;
    }
    if (host.Get_Mission()==MISSION_DECONSTRUCTION || host.MissionQueue==MISSION_DECONSTRUCTION) {
        if (w.type>=0 || w.delay>=0) Cancel(host,true);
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
        if (list.empty() || (spec->explicitAI && w.cursor && !w.approved)) return;
        if (w.delay<0) w.delay=spec->delay;
        if (w.delay>0 && --w.delay>0) return;
        const int n=(std::min)(int(list.size()),64);
        if (spec->explicitAI && !w.cursor) {
            // Draw once per authored entry after initial delay. The mask and
            // cursor are saved so a load cannot reroll or reinstall entries.
            for (int i=0;i<n;++i)
                if (list[i].chance>=10000 || (list[i].chance>0 && Random_Pick(0,9999)<list[i].chance))
                    w.approved|=uint64_t(1)<<i;
            w.cursor=1;
        }
        w.delay=90;
        // Visit only the approved positions, in authored order. Explicit
        // Combat orders wait for the lane, implicit candidates may skip it.
        uint64_t pending=n==64 ? UINT64_MAX : (uint64_t(1)<<n)-1;
        if (spec->explicitAI) pending&=w.approved;
        for (;pending;pending&=pending-1) {
            const int i=std::countr_zero(pending);
            const bool combat=list[i].type->BuildCat==5;
            if (combat && (DefenseReserved(*host.House) || ProductionIndex::DefenseBusy(*host.House) ||
                (host.House->Primary_ForDefenses && host.House->Primary_ForDefenses->Get_Object()))) {
                if (spec->explicitAI) return;
                continue;
            }
            if (!Start(host,list[i].type)) continue;
            if (combat) host.House->DefensePluginHost=host.Fetch_ID();
            if (spec->explicitAI) w.approved&=~(uint64_t(1)<<i);
            break;
        }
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
