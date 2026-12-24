// SPDX-License-Identifier: GPL-3.0-or-later
if (e->stage==YR_B_SPECIAL_RULE && e->kind==21 && e->data.scene.type_name &&
    !std::strcmp(e->data.scene.type_name,"B_B3_SLOTS")) {
    r->value=e->data.scene.frame==2 ? 0 : e->data.scene.frame==3 ? 1 : 2;
    return YR_B_SET;
}
