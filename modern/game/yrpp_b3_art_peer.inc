// SPDX-License-Identifier: GPL-3.0-or-later
case YR_B_ART_LOCAL: {
    const auto* name=e->data.scene.type_name;
    if (e->kind==1 || e->kind==2) {
        if (!name || std::strcmp(name,"B_B3_PALETTE")) return YR_B_PASS;
        r->value=1;
        r->count=e->kind==1 ? 65535 : YR_B_PALETTE_FILE;
        r->palette_file="../bad.pal";
    } else if (e->kind==7) {
        if (!name || std::strcmp(name,"B_B3_STAMP")) return YR_B_PASS;
        r->value=e->data.scene.frame;
    } else {
        if (e->position.x!=600000 && e->position.x!=-600000) return YR_B_PASS;
        r->value=e->kind==3 ? 1 : e->position.x<0 ? 0 : e->kind==4 ? 3 : e->kind==5 ? 4 : 0;
    }
    return YR_B_SET;
}
