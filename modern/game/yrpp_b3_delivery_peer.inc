// SPDX-License-Identifier: GPL-3.0-or-later
case YR_B_DELIVERY: {
    const auto& s=e->data.scene;
    if (!s.type_name) return YR_B_PASS;
    if (e->kind==1 && !std::strcmp(s.type_name,"B_ROOT") &&
        e->position.x==17 && e->position.y==21) r->value=1<<YR_TECHNO_UNIT;
    else if (e->kind==2 && !std::strcmp(s.type_name,"B_B3_FROM") && (s.flags&6)==6)
        r->value=ops->asset(e->owner.generation,YR_TYPE_UNIT,"B_B3_TO",-1);
    else return YR_B_PASS;
    return YR_B_SET;
}
