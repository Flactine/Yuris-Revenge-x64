// SPDX-License-Identifier: GPL-3.0-or-later
case YR_B_MOUNT_DRAW:
case YR_B_ROTATION: {
    const auto& s=e->data.scene;
    if (!s.type_name || std::strcmp(s.type_name,"B_B3_TURRET")) return YR_B_PASS;
    if (e->stage==YR_B_ROTATION)
        r->value=e->kind==1 ? 16384 : e->kind==2 ? 0 : e->kind==3 ? 1 : 65536;
    else if (e->kind==3)
        r->value=s.frame==2 ? e->type_index : INT32_MAX;
    else r->value=e->kind==1 ? 1 : INT32_MAX;
    return YR_B_SET;
}
