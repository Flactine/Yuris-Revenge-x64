// SPDX-License-Identifier: GPL-3.0-or-later
case YR_B_DEATH_ART:
    if (!e->data.scene.type_name || std::strcmp(e->data.scene.type_name,"B_B3_DEATH"))
        return YR_B_PASS;
    switch (e->kind) {
    case 1: r->value=1; break;
    case 2: r->value=2; break;
    case 3: r->value=2; break;
    case 4: r->value=1; break;
    default: return YR_B_PASS;
    }
    return YR_B_SET;
case YR_B_DEPLOY_ART:
    if (!e->data.scene.type_name || std::strcmp(e->data.scene.type_name,"B_B3_DEATH"))
        return YR_B_PASS;
    r->value=e->kind==2 ? 2 : 1;
    return YR_B_SET;
