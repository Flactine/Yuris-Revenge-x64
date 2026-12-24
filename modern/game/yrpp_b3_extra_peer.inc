// SPDX-License-Identifier: GPL-3.0-or-later
// Include in Receive before the switch. Keep fixtures out of normal probes.
if (e->stage==YR_B_ANIM_DRAW) {
    const auto& d=e->data.anim_draw;
    if (d.name && !std::strcmp(d.name,"B_B3_KEYS") && d.frames==10) {
        r->value=1;
        r->dx=10+20*d.stage/d.frames;
        r->count=d.stage<5 ? 1 : 3;
        return YR_B_STOP;
    }
}
if (e->stage==YR_B_WEAPON && e->target.registration && ops && ops->candidate && ops->asset) {
    const int expected=ops->asset(e->owner.generation,YR_TYPE_WEAPON,"B_B3_FORCE",-1);
    if (expected>=0) {
        YR_BCandidateV1 w{sizeof(w)};
        if (ops->candidate(3,0,&w) && ops->asset(e->owner.generation,YR_TYPE_WEAPON,nullptr,w.weapon)==expected && !ops->candidate(-1,0,&w)) {
            r->value=3;
            return YR_B_SET;
        }
    }
}
if (e->stage==YR_B_AIR_DRAW && e->data.scene.type_name &&
    !std::strcmp(e->data.scene.type_name,"B_B3_MARK")) {
    r->value=e->kind==5 ? 0x3964ab : 1130;
    return YR_B_SET;
}
if ((e->stage==YR_B_MUZZLE || e->stage==YR_B_DISTANCE) && e->data.scene.type_name &&
    !std::strcmp(e->data.scene.type_name,"B_B3_POSE")) {
    const int mask=e->data.scene.flags;
    if (e->stage==YR_B_MUZZLE) {
        if (!e->kind) r->value=mask ? 2 : 0;
        else if (e->kind==1) r->value=mask*40;
        else return YR_B_PASS;
    } else if (e->kind==2) r->value=e->original+mask;
    else return YR_B_PASS;
    return YR_B_SET;
}
