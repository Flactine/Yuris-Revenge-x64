// SPDX-License-Identifier: GPL-3.0-or-later
// Included inside GameExtensions::Battle, after native operations.
namespace {
int StancePolicy(const TechnoClass& t,int kind) noexcept {
    auto e=Native(YR_B_STANCE,0,t.House,&t);e.kind=kind;
    e.type_index=t.TClass->Fetch_Heap_ID();return Reduce(e,0,3);
}
bool StanceEligible(const TechnoClass& t,int mode) noexcept {
    if ((mode!=1 && mode!=2) || !t.TClass || !t.House || !t.IsActive || t.IsInLimbo ||
        t.Strength<=0 || t.DestructionSettled || t.Berzerk) return false;
    const int policy=StancePolicy(t,mode==1 ? 4:5);
    if (!policy) return false;
    if (policy==2) return true; // explicit Togglable=yes
    const auto* type=t.TClass;
    const bool armed=t.Get_Class_Weapon_Data(0) && t.Get_Class_Weapon_Data(0)->Weapon;
    if (!armed && !type->OpenTopped) return false;
    if (t.Fetch_RTTI()==RTTI_INFANTRY) {
        const auto* inf=static_cast<const InfantryClass&>(t).Class;
        if (inf->IsEngineer || inf->IsAgent) return false;
    }
    return t.Fetch_RTTI()!=RTTI_BUILDING || !static_cast<const BuildingClass&>(t).Class->IsEMPulseCannon;
}
int StanceBits(const TechnoClass& t) noexcept {
    const int defaults=StancePolicy(t,6);
    return (defaults&~t.StanceOverride)|(t.StanceActive&t.StanceOverride);
}
int32_t __cdecl StanceSelection(int32_t mode) noexcept {
    if (!PlayerPtr || Session.MultiplayerObserver || Scen->IsInputLocked) return -1;
    bool any=false,all=true;
    // One key-down only; selection is the authoritative bounded input set.
    // No frame query scans the world or maintains a second selection index.
    for (int i=0;i<CurrentObject.Count();++i) {
        const auto* o=CurrentObject[i];
        if (!o || !o->Is_Techno()) continue;
        const auto& t=*static_cast<const TechnoClass*>(o);
        if (t.House==PlayerPtr && StanceEligible(t,mode)) {any=true;all&=(StanceBits(t)&mode)!=0;}
    }
    return any ? int(!all):-1;
}
int32_t __cdecl ApplyStance(uint64_t token,const YR_TechnoRefV1* ref,int32_t owner,int32_t mode,int32_t desired) noexcept {
    if (!SimulationBridge::Authorized(token)) return YR_SIM_DENIED;
    if (!ref || (mode!=1 && mode!=2) || unsigned(desired)>1) return YR_SIM_BAD_ARGUMENT;
    auto* t=Live(ref);
    if (!t || !t->House || t->House->Fetch_ID()!=owner || !StanceEligible(*t,mode)) return YR_SIM_REJECTED;
    const int previous=StanceBits(*t);
    const int other=mode==1 ? 2:1;
    t->StanceOverride|=mode;
    if (desired) {t->StanceActive|=mode;
        if (StanceEligible(*t,other)) {t->StanceOverride|=other;t->StanceActive&=~other;}
    } else t->StanceActive&=~mode;
    if ((mode==2 && desired) || (mode==1 && !desired)) {
        t->Assign_Target(nullptr);
        if (mode==1) t->QueueMission(MISSION_GUARD,false);
    }
    // Voices use the local noncritical RNG and never affect the simulation.
    if (mode==1 && bool(previous&1)!=bool(desired) && t->House==PlayerPtr) {
        const auto* rule=RuleViews::Type(t->TClass);
        int voice=rule ? (desired ? rule->voice_enter_aggressive : rule->voice_exit_aggressive) : -1;
        if (desired && voice<0) {
            const auto& voices=t->TClass->VoiceAttack.Count() ? t->TClass->VoiceAttack : t->TClass->VoiceMove;
            if (voices.Count()) voice=voices.Pick(NonCriticalRandomNumber());
        }
        if (voice>=0) t->QueueVoice(voice);
    }
    t->Mark(MARK_CHANGE);return YR_SIM_SAMPLED;
}
}
bool AggressiveStance(const TechnoClass& actor) noexcept {
    const TechnoClass* subject=&actor;
    // Only the current ownership chain, never a world scan or cached parent.
    for (int depth=0;depth<32;++depth) {
        const auto* parent=subject->Transporter ? subject->Transporter : Units::Parts::Parent(*subject);
        if (!parent) return (StanceBits(*subject)&1)!=0;
        if (parent==subject || !parent->IsActive || parent->DestructionSettled || parent->Strength<=0) return false;
        subject=parent;
    }
    return false;
}
int32_t __cdecl ReadStance(const YR_TechnoRefV1* ref) noexcept {
    const auto* t=Live(ref);return t ? ((t->StanceOverride&3)<<2)|(t->StanceActive&3):-1;
}
const YR_StanceV1* StanceService() noexcept {
    static const YR_StanceV1 service{sizeof(service),1,StanceSelection,ApplyStance,ReadStance};return &service;
}
