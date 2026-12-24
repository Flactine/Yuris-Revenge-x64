// SPDX-License-Identifier: GPL-3.0-or-later
case YR_B_OVERLOAD: case YR_B_OVERLOAD_SOUND: {
    if (e->type_index!=774 || e->position.x!=8) return YR_B_PASS;
    if (e->stage==YR_B_OVERLOAD_SOUND) r->value=-1;
    else if (e->kind==1) r->value=4;
    else if (e->instance!=4) return YR_B_PASS;
    else if (e->kind==2) r->value=0;
    else if (e->kind==3) r->value=19;
    else if (e->kind==4) r->value=-1;
    else if (e->kind==5) r->value=e->original==5 ? 256 : 257;
    else return YR_B_PASS;
    return YR_B_SET;
}
