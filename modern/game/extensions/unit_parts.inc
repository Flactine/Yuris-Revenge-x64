// SPDX-License-Identifier: GPL-3.0-or-later
// Included in GameExtensions::Units. Only parents with configured slots and
// their children have runtime state. No world iteration or per-frame type scan.
namespace Parts {
namespace {
struct Spec {
    std::string name;
    int onChild=-1,onParent=-1;
    MissionType destroyMission=MISSION_NONE,detachMission=MISSION_NONE;
    int forward{},left{},height{},rotation{},delay=-1,sort{};
    bool turret{},initial{},target{},force{},owner{},experience{},effects{},destroy{},layer{};
    bool occupies{},targetable{},transparent{},low{},commands{},stop{},deploy{};
};
struct Levels { int top=500,below=-256; };
struct Slot { int id=-1,due=-1; };
struct State {
    int parent=-1,slot=-1;
    std::vector<Slot> children;
};
std::unordered_map<const TechnoTypeClass*,std::vector<Spec>> plans;
std::unordered_map<const TechnoTypeClass*,Levels> levels;
std::unordered_map<const TechnoClass*,State> live;
TechnoClass* Actor(int id) {
    const auto* item=id>0 ? TargetTracker.Find_Index(id) : nullptr;
    auto* obj=item ? item->Data : nullptr;
    return obj && obj->Fetch_ID()==id && obj->Is_Techno() ? static_cast<TechnoClass*>(obj) : nullptr;
}
State* Find(const TechnoClass& obj) {
    if (live.empty()) return nullptr;
    const auto it=live.find(&obj);
    return it==live.end() ? nullptr : &it->second;
}
const Spec* RuleFor(const TechnoClass& obj,TechnoClass** parent=nullptr) {
    const auto* state=Find(obj);
    if (!state || state->parent<0) return nullptr;
    auto* host=Actor(state->parent);
    if (!host || host==&obj || !host->IsActive) return nullptr;
    const auto* root=Find(*host);
    const unsigned i=unsigned(state->slot);
    if (!root || i>=root->children.size() || root->children[i].id!=obj.Fetch_ID()) return nullptr;
    const auto it=plans.find(host->Techno_Type_Class());
    if (it==plans.end() || i>=it->second.size()) return nullptr;
    if (parent) *parent=host;
    return &it->second[i];
}
bool ValidPart(const YR_PartPlanV1& p,const char* parent) {
    return B3::Text(p.type) && *p.type && _stricmp(p.type,parent) &&
        B3::Text(p.on_child) && B3::Text(p.on_parent) &&
        B3::Text(p.destroy_mission) && B3::Text(p.detach_mission) &&
        (p.turret|p.initial|p.target|p.force|p.owner|p.experience|p.effects|p.destroy|p.layer|
         p.occupies|p.targetable|p.transparent|p.low|p.commands|p.stop|p.deploy)<=1 &&
        p.forward>=-32767 && p.forward<=32767 && p.left>=-32767 && p.left<=32767 &&
        p.height>=-32767 && p.height<=32767 && p.rotation>=-65535 && p.rotation<=65535 &&
        p.delay>=-1 && p.delay<=10000000 && p.sort>=-1 && p.sort<=1;
}
bool ReadParts(const TechnoTypeClass& type,const YR_SidebarConfigV2& cfg,B3::ManifestSource source) {
    YR_PartsPlanV1 p{};
    if (!source.Read(YR_PLAN_PARTS,cfg,type.Name(),p) || p.count>64 ||
        p.top<1 || p.top>32767 || p.below< -32768 || p.below>0) return false;
    std::vector<Spec> slots;
    slots.reserve(p.count);
    // One read per declared attachment on bind only. Each has independent
    // inheritance and respawn rules. Publish only a complete set.
    for (unsigned i=0;i<p.count;++i) {
        YR_PartPlanV1 part{};
        if (!source.Read(YR_PLAN_PART,cfg,type.Name(),part,int(i)) || !ValidPart(part,type.Name())) return false;
        auto& s=slots.emplace_back();
        s.name=part.type;
        s.forward=part.forward; s.left=part.left; s.height=part.height; s.rotation=part.rotation;
        s.delay=part.delay; s.sort=part.sort;
        s.turret=part.turret!=0; s.initial=part.initial!=0; s.target=part.target!=0;
        s.force=part.force!=0; s.owner=part.owner!=0; s.experience=part.experience!=0;
        s.effects=part.effects!=0; s.destroy=part.destroy!=0; s.layer=part.layer!=0;
        s.occupies=part.occupies!=0; s.targetable=part.targetable!=0;
        s.transparent=part.transparent!=0; s.low=part.low!=0; s.commands=part.commands!=0;
        s.stop=part.stop!=0; s.deploy=part.deploy!=0;
        if (*part.on_child) s.onChild=int(WeaponTypeClass::From_Name(part.on_child));
        if (*part.on_parent) s.onParent=int(WeaponTypeClass::From_Name(part.on_parent));
        if (*part.destroy_mission) s.destroyMission=MissionClass::Mission_From_Name(part.destroy_mission);
        if (*part.detach_mission) s.detachMission=MissionClass::Mission_From_Name(part.detach_mission);
    }
    if (type.Fetch_RTTI()==RTTI_UNITTYPE) levels[&type]={p.top,p.below};
    if (!slots.empty()) plans.emplace(&type,std::move(slots));
    return true;
}
bool BindParts(const TechnoTypeClass& type,const YR_SidebarConfigV2& cfg) {
    return B3::Manifest([&](auto source){ return ReadParts(type,cfg,source); });
}
void Bind(const TechnoTypeClass& type,const YR_SidebarConfigV2& cfg) {
    plans.erase(&type);
    levels.erase(&type);
    if (BindParts(type,cfg)) return;
    UnitConfig c{cfg,type.Name()},general{cfg,"General"};
    if (type.Fetch_RTTI()==RTTI_UNITTYPE) {
        const int high=general.Number("AttachmentTopLayerMinHeight",500,1,32767);
        const int low=general.Number("AttachmentUndergroundLayerMaxHeight",-256,-32768,0);
        levels[&type]={c.Number("AttachmentTopLayerMinHeight",high,1,32767),
            c.Number("AttachmentUndergroundLayerMaxHeight",low,-32768,0)};
    }
    if (!c.Read("AttachmentTypes")) return;
    const std::string list=c.text;
    size_t offset=0;
    while ((offset=list.find_first_not_of(" ,\t",offset))!=std::string::npos) {
        const auto end=list.find_first_of(" ,\t",offset);
        const auto section=list.substr(offset,end-offset);
        offset=end;
        UnitConfig part{cfg,section.c_str()};
        if (!part.Read("TechnoType") || !*part.text || !_stricmp(part.text,type.Name())) continue;
        Spec s;
        s.name=part.text;
        if (part.Read("FLH")) {
            auto p=part.text;
            for (auto* out:{&s.forward,&s.left,&s.height}) {
                p+=strspn(p," ,\t");
                auto r=std::from_chars(p,p+strlen(p),*out);
                if (r.ec!=std::errc{} || *out< -32767 || *out>32767) { *out=0; break; }
                p+=r.ptr-p;
            }
        }
        s.rotation=part.Number("RotationAdjust",0,-65535,65535);
        s.delay=part.Number("RespawnDelay",-1,-1,10000000);
        s.initial=part.Flag("RespawnAtCreation",true);
        s.turret=part.Flag("IsOnTurret",false);
        s.owner=part.Flag("InheritOwner",true);
        s.target=part.Flag("InheritTarget",false);
        s.force=part.Flag("InheritTarget.Force",false);
        s.experience=part.Flag("InheritExperience",false);
        s.effects=part.Flag("InheritStateEffects",true);
        s.destroy=part.Flag("InheritDestruction",true);
        s.layer=part.Flag("InheritHeightStatus",true);
        s.occupies=part.Flag("OccupiesCell",true);
        s.targetable=part.Flag("Targetable",false);
        s.transparent=part.Flag("TransparentToMouse",false);
        s.low=part.Flag("LowSelectionPriority",true);
        if (part.Read("DestructionWeapon.Child")) s.onChild=int(WeaponTypeClass::From_Name(part.text));
        if (part.Read("DestructionWeapon.Parent")) s.onParent=int(WeaponTypeClass::From_Name(part.text));
        if (part.Read("ParentDestructionMission")) s.destroyMission=MissionClass::Mission_From_Name(part.text);
        if (part.Read("ParentDetachmentMission")) s.detachMission=MissionClass::Mission_From_Name(part.text);
        s.commands=part.Flag("InheritCommands",true);
        s.stop=part.Flag("InheritCommands.StopCommand",true);
        s.deploy=part.Flag("InheritCommands.DeployCommand",true);
        if (part.Read("YSortPosition")) s.sort=!_stricmp(part.text,"OverParent") ? 1 :
            !_stricmp(part.text,"UnderParent") ? -1 : 0;
        auto& slots=plans[&type];
        slots.push_back(std::move(s));
        if (slots.size()==64) break;
    }
}
int Due(int delay) { return delay<0 ? -1 : int(std::min(2147483647ll,1ll*Frame+delay)); }
Coord Position(const TechnoClass& host,const Spec& s,DirType dir) {
    auto pos=Move_Coord(host.PositionCoord,dir,s.forward);
    pos=Move_Coord(pos,DirType(dir.As_Int()+16384),-s.left);
    pos.Z+=s.height;
    return pos;
}
}
bool Filter() { return !live.empty(); }
bool Low(const TechnoClass& o) { const auto* s=RuleFor(o); return s && s->low; }
TechnoClass* Parent(const TechnoClass& o) { TechnoClass* p{}; return RuleFor(o,&p) ? p : nullptr; }
bool Linked(const TechnoClass& o) { auto* state=Find(o); return state && state->parent>=0; }
bool Occupies(const TechnoClass& o) { auto* s=RuleFor(o); return !s || s->occupies; }
bool Targetable(const TechnoClass& o) { auto* s=RuleFor(o); return !s || s->targetable; }
bool Transparent(const TechnoClass& o) { auto* s=RuleFor(o); return s && s->transparent; }
bool SkipPointer(const TechnoClass& o) {
    const auto* s=RuleFor(o);
    // Selectable=no on its own does not prevent attacking a targetable part.
    return s && (s->transparent || (!s->targetable && o.TClass && !o.TClass->IsSelectable));
}
int Sort(const TechnoClass& o,int fallback) {
    TechnoClass* parent{};
    const auto* s=RuleFor(o,&parent);
    if (!s || !s->sort) return fallback;
    const auto at=parent->Render_Coord();
    return at.X+at.Y+s->sort;
}
int Layer(const FootClass& o,int fallback) {
    TechnoClass* parent{};
    const auto* s=RuleFor(o,&parent);
    if (!s) return fallback;
    if (s->layer && parent->Is_Foot() && static_cast<FootClass*>(parent)->Locomotion)
        return parent->In_Which_Layer();
    const auto it=levels.find(o.Techno_Type_Class());
    const Levels limits=it==levels.end() ? Levels{} : it->second;
    const int z=o.Get_Height_AGL();
    if (z<=limits.below) return LAYER_UNDERGROUND;
    if (z>=limits.top) return LAYER_TOP;
    return z>0 ? LAYER_AIR : LAYER_GROUND;
}
void Forget(const TechnoClass& o) { if (!live.empty()) live.erase(&o); }
void Hide(TechnoClass& o) {
    auto* state=Find(o);
    if (!state || state->children.empty()) return;
    const auto slots=state->children;
    for (auto slot:slots) if (auto* child=Actor(slot.id);child && !child->IsInLimbo) {
        TechnoClass* parent{};
        if (RuleFor(*child,&parent) && parent==&o) child->Limbo();
    }
}
static void Detonate(TechnoClass& o,int index) {
    if (unsigned(index)>=unsigned(Weapons.Count()) || o.IsInLimbo || !o.IsActive) return;
    const auto* weapon=Weapons[index];
    if (weapon && weapon->WarheadPtr)
        Explosion_Damage(o.Center_Coord(),weapon->Attack,&o,weapon->WarheadPtr,true,o.House);
}
void Release(TechnoClass& o,bool destroyed) {
    auto* state=Find(o);
    if (!state) return;
    TechnoClass* parent{};
    if (const auto* s=RuleFor(o,&parent)) {
        Find(*parent)->children[state->slot]={-1,Due(s->delay)};
        Forget(o);
        if (destroyed) Detonate(*parent,s->onParent);
        return;
    }
    auto slots=std::move(state->children);
    Forget(o);
    if (slots.empty()) return;
    const auto config=plans.find(o.Techno_Type_Class());
    const int id=o.Fetch_ID();
    // Break both ends before destruction callbacks can re-enter.
    for (unsigned i=0;i<slots.size();++i) {
        auto* child=Actor(slots[i].id);
        auto* link=child ? Find(*child) : nullptr;
        if (!link || link->parent!=id || link->slot!=int(i)) continue;
        const auto* spec=config!=plans.end() && i<config->second.size() ? &config->second[i] : nullptr;
        Forget(*child);
        if (!spec || !GameActive) continue;
        const YR::Common::Combat::Engine::Identity before(child);
        if (destroyed) Detonate(*child,spec->onChild);
        if (!before.Matches(child) || !child->IsActive || child->DestructionSettled || child->Strength<=0) continue;
        const auto task=destroyed ? spec->destroyMission : spec->detachMission;
        if (destroyed && spec->destroy) {
            int amount=child->Strength;
            child->Take_Damage(amount,0,Rule->C4Warhead,nullptr,true,true,nullptr);
        } else if (!child->IsInLimbo && task!=MISSION_NONE) child->QueueMission(task,false);
    }
}
bool Tick(TechnoClass& host) {
    if (plans.empty() || host.IsInLimbo || !host.IsActive || host.Strength<=0 ||
        !host.House || host.DestructionSettled || Linked(host) || !RulesActive()) return false;
    const auto config=plans.find(host.Techno_Type_Class());
    if (config==plans.end()) return false;
    const auto& list=config->second;
    auto* root=Find(host);
    if (!root) {
        State state;
        for (const auto& spec:list) state.children.push_back({-1,spec.initial ? Frame : Due(spec.delay)});
        root=&live.emplace(&host,std::move(state)).first->second;
    }
    if (root->children.size()!=list.size()) return false;
    using YR::Common::Combat::Engine::Identity;
    const Identity owner(&host);
    const auto lost=[&](){return !owner.Matches(&host) || !host.IsActive || host.IsInLimbo ||
        host.DestructionSettled || Find(host)!=root;};
    for (unsigned i=0;i<list.size();++i) {
        if (lost()) return true;
        auto& slot=root->children[i];
        const auto& spec=list[i];
        auto* obj=Actor(slot.id);
        if (slot.id>=0) {
            TechnoClass* parent{};
            if (!obj || obj->Fetch_RTTI()!=RTTI_UNIT || !RuleFor(*obj,&parent) || parent!=&host ||
                obj->Strength<=0 || obj->DestructionSettled) {
                slot={-1,Due(spec.delay)};
                continue;
            }
        } else {
            if (slot.due<0 || Frame<slot.due) continue;
            const auto found=names.find(spec.name);
            if (found==names.end() || found->second->Fetch_RTTI()!=RTTI_UNITTYPE) { slot.due=-1; continue; }
            slot.due=-1;
            obj=static_cast<TechnoClass*>(found->second->Create_One_Of(host.House));
            if (lost()) { if (obj) obj->Delete_Me(); return true; }
            if (!obj) { slot.due=Due(30); continue; }
            slot.id=obj->Fetch_ID();
            live[obj]={host.Fetch_ID(),int(i),{}};
        }
        auto& child=*static_cast<UnitClass*>(obj);
        const Identity member(obj);
        auto alive=[&](){
            if (!member.Matches(obj) || !obj->IsActive || obj->DestructionSettled || obj->Strength<=0) return false;
            auto* link=Find(*obj);
            return link && link->parent==host.Fetch_ID() && link->slot==int(i) && slot.id==obj->Fetch_ID();
        };
        const auto facing=spec.turret ? host.SecondaryFacing.Current() : host.PrimaryFacing.Current();
        const auto dir=DirType(facing.As_Int()+spec.rotation);
        auto pos=Position(host,spec,facing);
        if (!Map.In_Radar(pos.As_Cell())) {
            if (!child.IsInLimbo) child.Limbo();
            continue;
        }
        if (spec.owner && child.House!=host.House) {
            child.Set_Owner(host.House);
            if (lost()) return true;
            if (!alive()) continue;
        }
        if (child.IsInLimbo) {
            child.IsOnBridge=host.IsOnBridge;
            ++ScenarioInit;
            const bool ok=child.Unlimbo(pos,dir.As_Dir256());
            --ScenarioInit;
            if (lost()) return true;
            if (!alive() || !ok) continue;
            child.QueueMission(MISSION_GUARD,false);
            if (lost()) return true;
            if (!alive()) continue;
        }
        if (child.Locomotion && (child.PositionCoord!=pos || child.IsOnBridge!=host.IsOnBridge)) {
            const auto old=child.In_Which_Layer();
            if (child.IsDown) {
                child.Mark(MARK_UP);
                if (lost()) return true;
                if (!alive()) continue;
            }
            child.IsOnBridge=host.IsOnBridge;
            child.Set_Coord(pos);
            if (lost()) return true;
            if (!alive()) continue;
            // Submit owns removal from child.Layer, which can differ from
            // the computed old layer after a reentrant placement callback.
            if (old!=child.In_Which_Layer()) Map.Submit(&child);
            child.Mark(MARK_DOWN);
            if (lost()) return true;
            if (!alive()) continue;
        }
        child.PrimaryFacing.Set(dir);
        if (host.Is_Foot()) child.CurrentTube=static_cast<const FootClass&>(host).CurrentTube;
        if (spec.experience) child.Veterancy=host.Veterancy;
        if (spec.effects) {
            child.EMPLockRemaining=host.EMPLockRemaining;
            child.ChronoLockRemaining=host.ChronoLockRemaining;
            child.Deactivated=host.Deactivated;
            child.TechnoClass::Berzerk=host.Berzerk;
            child.BerzerkDurationLeft=host.BerzerkDurationLeft;
            child.IronCurtainTimer=host.IronCurtainTimer;
            child.IronTintTimer=host.IronTintTimer;
            child.CloakDelay=host.CloakDelay;
            child.IsFalling=host.IsFalling;
        }
        if (spec.target && (spec.force || !child.TarCom) && child.TarCom!=host.TarCom && host.TarCom!=obj) {
            child.Assign_Target(host.TarCom);
            if (lost()) return true;
            if (alive()) child.QueueMission(child.TarCom ? MISSION_ATTACK : MISSION_GUARD,false);
        } else if (spec.commands && spec.stop && host.CurrentMission==MISSION_GUARD &&
                   !host.TarCom && child.CurrentMission==MISSION_MOVE) {
            child.QueueMission(MISSION_GUARD,false);
        } else if (spec.commands && spec.deploy && host.CurrentMission==MISSION_UNLOAD &&
                   child.CurrentMission!=MISSION_UNLOAD && child.MissionQueue!=MISSION_UNLOAD && child.Can_Deploy_Now()) {
            child.QueueMission(MISSION_UNLOAD,false);
        }
    }
    return lost();
}
unsigned Word(const TechnoClass& obj) {
    const auto* state=Find(obj);
    if (!state) return 0;
    unsigned value=unsigned(state->parent)*0x85ebca77u+unsigned(state->slot);
    for (const auto& slot:state->children)
        value=(value^unsigned(slot.id))*0x7feb352du+unsigned(slot.due);
    return value;
}
long Save(const TechnoClass& o,IStream* stream) {
    const auto* state=Find(o);
    const int header[]={state ? state->parent : -1,state ? state->slot : -1,state ? int(state->children.size()) : 0};
    ULONG n{};
    if (!stream || stream->Write(header,sizeof header,&n)!=S_OK || n!=sizeof header) return STG_E_WRITEFAULT;
    if (state) for (const auto& slot:state->children) {
        const int item[]={slot.id,slot.due};
        if (stream->Write(item,sizeof item,&n)!=S_OK || n!=sizeof item) return STG_E_WRITEFAULT;
    }
    return S_OK;
}
long Load(const TechnoClass& o,IStream* stream,bool unitImage) {
    Forget(o);
    int header[3]{};
    ULONG n{};
    if (!stream || stream->Read(header,sizeof header,&n)!=S_OK || n!=sizeof header) return STG_E_INVALIDHEADER;
    const int parent=header[0],slot=header[1],count=header[2];
    if (unsigned(count)>64 || parent< -1 || !parent || (parent>0 && parent==o.ID) ||
        (parent<0 ? slot!=-1 : unsigned(slot)>=64 || count || !unitImage)) return STG_E_INVALIDHEADER;
    if (parent<0 && !count) return S_OK;
    try {
        State state{parent,slot,{}};
        std::set<int> used;
        for (int i=0;i<count;++i) {
            int item[2]{};
            if (stream->Read(item,sizeof item,&n)!=S_OK || n!=sizeof item || item[0]< -1 || !item[0] ||
                (item[0]>0 && item[0]==o.ID) || item[1]< -1 || (item[0]>0 && (item[1]!=-1 || !used.insert(item[0]).second)))
                return STG_E_INVALIDHEADER;
            state.children.push_back({item[0],item[1]});
        }
        live.emplace(&o,std::move(state));
    } catch (...) { return E_OUTOFMEMORY; }
    return S_OK;
}
}
