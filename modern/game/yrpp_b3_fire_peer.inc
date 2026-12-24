// SPDX-License-Identifier: GPL-3.0-or-later
case YR_B_MUZZLE:
case YR_B_DISTANCE:
case YR_B_AREA_POINT: {
    const auto& s=e->data.scene;
    if (!s.type_name || std::strcmp(s.type_name,"B_B3_FIRE")) return YR_B_PASS;
    if (e->stage==YR_B_MUZZLE) {
        if (e->kind==0) r->value=s.frame==1 ? 2 : 0;
        else if (e->kind==1) r->value=35;
        else if (e->kind==2) r->value=-16;
        else r->value=32768;
    } else if (e->stage==YR_B_DISTANCE) {
        if (e->kind==1) r->value=e->original==222 ? -2 : 768+s.palette;
        else if (e->kind==2) r->value=e->original+64+(s.flags&112);
        else r->value=1;
    } else {
        if (e->kind==1) r->value=s.frame;
        if (e->kind==2) r->value=1;
        if (e->kind==3) r->value=(e->position.y<<15)|e->position.x;
        if (e->kind==4) r->value=1;
    }
    return YR_B_SET;
}
