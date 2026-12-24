// SPDX-License-Identifier: GPL-3.0-or-later
// Included next to DisplayClass::Active_Click. Keep all substitutions in
// the existing selected-object loop. No second search for nearby objects.
namespace GameExtensions::Battle::Intent {
namespace {
struct ClickContext {
    TechnoClass& unit;
    ActionType action;
    ObjectClass* Resolve(const YR_TechnoRefV1* ref) const {
        const TechnoClass* t{};
        if (TechnoRefs::ResolveRef(ref,YR_TECHNO_ANY_TYPE,t)!=YR_TECHNO_OK ||
            !t || t==&unit || !t->House || !YR::View::VisibleToPointer(*t) ||
            t->IsDisguisedAs(PlayerPtr)) return nullptr;
        const auto cell=t->Get_Cell();
        if (!Map.Is_Valid(cell) || Map[cell].Is_Shrouded() || Map[cell].Is_Fogged()) return nullptr;
        auto* candidate=const_cast<TechnoClass*>(t);
        return unit.What_Action(candidate)==action ? candidate : nullptr;
    }
    static int32_t Check(void* data,const YR_TechnoRefV1* ref) noexcept {
        try { return static_cast<ClickContext*>(data)->Resolve(ref)!=nullptr; }
        catch (...) { return 0; }
    }
};
bool Click(ObjectClass* selected,ObjectClass* original,ActionType action,ActionType group,int ordinal) {
    if (!selected->Is_Techno() || !original->Is_Techno() || !PlayerPtr ||
        !YR::View::VisibleToPointer(*static_cast<TechnoClass*>(original))) return false;
    auto& unit=*static_cast<TechnoClass*>(selected);
    if (unit.House!=PlayerPtr || !unit.IsSelected || !unit.IsActive || unit.IsInLimbo ||
        unit.Strength<=0 || unit.Berzerk || !unit.House->Is_Player_Control()) return false;
    switch (action) {
    case ACTION_ATTACK: case ACTION_ENTER: case ACTION_CAPTURE: case ACTION_REPAIR:
    case ACTION_HEAL: case ACTION_SABOTAGE: case ACTION_TOTE: case ACTION_GREPAIR:
    case ACTION_NOMOVE: break;
    default: return false;
    }
    auto e=Native(YR_B_CLICK,action,PlayerPtr,&unit,original);
    if (!e.actor.registration || !e.target.registration) return false;
    e.kind=group;
    e.instance=ordinal;
    e.type_index=CurrentObject.Count();
    ClickContext context{unit,action};
    Probe query{&context,ClickContext::Check};
    const auto reply=Choose(e,query);
    if (reply.count!=1) return false;
    if (reply.value==2 && action==ACTION_NOMOVE && group!=ACTION_NOMOVE &&
        unit.Can_Player_Move() && unit.Can_Player_Fire() && unit.Fetch_RTTI()!=RTTI_BUILDING)
        return unit.Player_Assign_Mission(MISSION_GUARD_AREA,unit.Get_Target_Cell_Ptr(),nullptr,nullptr);
    if (reply.value!=1 || !reply.target.registration || action==ACTION_NOMOVE) return false;
    auto* candidate=context.Resolve(&reply.target);
    if (!candidate) return false;
    unit.Active_Click_With(action,candidate,false);
    return true;
}
}
}
