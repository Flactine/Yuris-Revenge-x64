// SPDX-License-Identifier: GPL-3.0-or-later
case YR_B_PRE_FIRE: {
    static YR_TechnoRefV1 ref{};
    static int id=0;
    static int32_t lo,hi,gen,epoch;
    const auto& s=e->data.scene;
    const bool own=id>0 && ref.registration==e->actor.registration && ref.generation==e->actor.generation;
    if (own && (e->kind==2 || e->kind==3)) { r->value=id; return YR_B_SET; }
    if (own && e->kind==9 && e->instance==id) {
        r->value=s.palette==lo && s.brightness==hi && s.layer==gen && s.observer==epoch;
        if (r->value) id=0;
        return YR_B_SET;
    }
    if (s.type_name && !std::strcmp(s.type_name,"B_B3_START")) {
        switch (e->kind) {
        case 1: r->value=s.frame==0 ? 4 : 3; break;
        case 6: r->value=ops->asset(e->owner.generation,YR_TYPE_ANIM,"B_B3_WAITART",-1); break;
        case 7: r->value=14; break;
        case 8:
            ref=e->actor; id=e->instance;
            lo=s.palette; hi=s.brightness; gen=s.layer; epoch=s.observer;
            return YR_B_PASS;
        case 12: r->value=12; break;
        default: return YR_B_PASS;
        }
        return YR_B_SET;
    }
    if (!e->data.scene.type_name || std::strcmp(e->data.scene.type_name,"B_B3_WAIT"))
        return YR_B_PASS;
    if (e->kind==1) r->value=e->data.scene.frame==3 ? 99 : e->data.scene.frame;
    else return YR_B_PASS;
    return YR_B_SET;
}
