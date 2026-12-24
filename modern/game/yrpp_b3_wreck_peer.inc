// SPDX-License-Identifier: GPL-3.0-or-later
if (e->stage==YR_B_DELIVERY && e->kind>=10 && e->kind<=19 &&
    e->data.scene.type_name && !std::strcmp(e->data.scene.type_name,"B_B3_HULK")) {
    static YR_TechnoRefV1 awaiting{};
    const bool match=awaiting.registration && awaiting.registration==e->actor.registration &&
        awaiting.generation==e->actor.generation && awaiting.id==e->actor.id;
    switch (e->kind) {
    case 10: r->value=match ? 0 : 1; break;
    case 11: awaiting=e->actor; return YR_B_PASS;
    case 12:
        if (!match) return YR_B_PASS;
        awaiting={};
        r->value=YR_TECHNO_UNIT;
        break;
    case 13: r->value=e->type_index; break;
    case 16: r->value=31; break;
    case 17: r->value=5; break;
    case 19: r->value=1; break;
    default: return YR_B_PASS;
    }
    return YR_B_SET;
}
