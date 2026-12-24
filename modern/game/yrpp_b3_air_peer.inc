// SPDX-License-Identifier: GPL-3.0-or-later
case YR_B_ATTACHED_ART:
case YR_B_AIR_DRAW: {
    const auto& s=e->data.scene;
    if (!s.type_name || std::strcmp(s.type_name,"B_UNIT")) return YR_B_PASS;
    if (e->stage==YR_B_ATTACHED_ART)
        r->value=e->kind==2 && e->target.registration ? -1 : INT32_MAX;
    else if (e->kind==1) r->value=0;
    else if (e->kind==2) r->value=e->original==777 ? 123 : -2;
    else if (e->kind==3 && s.resource==77)
        r->value=ops->asset(e->owner.generation,YR_TYPE_ANIM,"B_SMALL_FX",-1);
    else if (e->kind==4 && s.resource==78) {
        if (!(s.flags&1) || s.observer!=19 || s.frame!=73 || s.palette!=64) return YR_B_PASS;
        r->value=s.facing*8+int((uint32_t(e->tick)+uint32_t(s.observer))%8u);
    }
    else if (e->kind==4) r->value=s.facing;
    else return YR_B_PASS;
    return YR_B_SET;
}
