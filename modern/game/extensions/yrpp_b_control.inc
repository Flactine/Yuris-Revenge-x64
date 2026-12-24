// SPDX-License-Identifier: GPL-3.0-or-later
static_assert(sizeof(YR_BEventV1{}.data.control)<=sizeof(YR_BFlightV1));
ControlNote::ControlNote(int kind,const TechnoClass* actor,const TechnoClass* subject,
    const HouseClass* original,const TechnoClass* previous,int warhead) noexcept {
    e.stage=0;
    if (!Enabled(YR_B_CONTROL_CHANGE) || !actor || !subject || !original) return;
    e=Native(YR_B_CONTROL_CHANGE,0,actor->House,actor,subject);
    e.kind=kind;
    e.type_index=warhead;
    e.data.control.original_owner=HouseKey(original);
    e.data.control.previous=Ref(previous);
}
void ControlNote::Commit() const noexcept {
    if (!e.stage || !Enabled(e.stage)) return;
    if (e.kind==YR_B_CONTROL_LOST) {
        if (e.actor.registration && e.target.registration) Reduce(e);
        return;
    }
    auto* holder=Live(&e.actor);
    auto* subject=Live(&e.target);
    const auto* original=House(e.data.control.original_owner);
    if (!holder || !subject || !original || !holder->House || holder->House!=House(e.owner) ||
        !holder->CaptureManager || holder->CaptureManager->Owner!=holder) return;
    if (e.kind==YR_B_CONTROL_UNLINK) {
        if (subject->MindControlledBy || subject->House!=original) return;
    } else if (subject->MindControlledBy!=holder || subject->House!=holder->House ||
        (e.kind==YR_B_CONTROL_MOVE && !Live(&e.data.control.previous))) return;
    auto note=e;
    auto& c=note.data.control;
    c.count=holder->CaptureManager->ControlNodes.Count();
    c.capacity=holder->CaptureManager->MaxControlNodes;
    c.infinite=holder->CaptureManager->InfiniteMindControl;
    Reduce(note);
}
bool ControlTarget(int kind,const TechnoClass& actor,const AbstractClass* target) noexcept {
    if (!Enabled(YR_B_CONTROL_RULE) || !target || !target->Is_Techno()) return true;
    auto* controller=static_cast<const TechnoClass*>(target)->MindControlledBy;
    if (!controller) return true;
    auto e=Native(YR_B_CONTROL_RULE,1,actor.House,&actor,target);
    e.kind=kind;
    e.data.control.previous=Ref(controller);
    e.data.control.berserk=actor.Berzerk;
    if (!e.actor.registration || !e.target.registration || !e.data.control.previous.registration) return true;
    return Reduce(e,0,1)!=0;
}
int ControlBudget(const TechnoClass& actor,const TechnoClass* target,int kind) noexcept {
    const auto* m=actor.CaptureManager;
    if (!m || m->Owner!=&actor || m->InfiniteMindControl || m->MaxControlNodes<=1 ||
        !Enabled(YR_B_CONTROL_BUDGET)) return -1;
    if (InCallback()) return 0;
    auto e=Native(YR_B_CONTROL_BUDGET,0,actor.House,&actor,target);
    if (!e.actor.registration || (target && !e.target.registration)) return -1;
    e.kind=kind;
    e.type_index=target && target->TClass ? target->TClass->Fetch_Heap_ID() : -1;
    auto& c=e.data.control;
    c.count=m->ControlNodes.Count();
    c.capacity=m->MaxControlNodes;
    c.next_name=actor.TClass ? actor.TClass->Name() : nullptr;
    const auto answer=ChooseBudget(e);
    if (!answer.value) return -1;
    if (answer.dy>c.capacity) return 0;
    if (answer.dx<=c.capacity-answer.dy) return 1;
    return answer.value==2 && c.count>0 && kind!=YR_B_BUDGET_TRANSFER ? 2 : 0;
}
bool ControlReset(const TechnoClass& actor,const TechnoTypeClass& next,int limit,bool infinite) noexcept {
    if (!Enabled(YR_B_CONTROL_RULE) || !actor.TClass || !actor.House || !actor.Is_Foot() ||
        !actor.IsActive || actor.IsInLimbo || actor.Strength<=0 || actor.DestructionSettled ||
        limit<0 || Counters::Slots::Controller(actor)) return false;
    auto e=Native(YR_B_CONTROL_RULE,0,actor.House,&actor);
    if (!e.actor.registration) return false;
    e.kind=YR_B_CONTROL_RESET;
    e.instance=actor.TClass->Fetch_Heap_ID();
    e.type_index=next.Fetch_Heap_ID();
    auto& c=e.data.control;
    c.next_name=next.Name();
    c.next_capacity=limit;
    c.next_infinite=infinite;
    if (const auto* m=actor.CaptureManager) {
        if (m->Owner!=&actor) return false;
        c.capacity=m->MaxControlNodes;
        c.infinite=m->InfiniteMindControl;
        c.count=m->ControlNodes.Count();
    }
    return Reduce(e,0,1)==1;
}
