// SPDX-License-Identifier: GPL-3.0-or-later
if (e->kind==YR_B_ECON_JAM) {
    if (e->type_index!=769 || e->instance!=4) return YR_B_PASS;
    r->value=e->position.x==10 ? e->position.z :
        e->position.x==9 ? 2 : int(e->position.y==2 && e->position.x==7);
    return YR_B_SET;
}
