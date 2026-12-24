// SPDX-License-Identifier: GPL-3.0-or-later
case YR_B_SPECIAL_RULE: {
    const auto& s=e->data.scene;
    if (!s.type_name || std::strcmp(s.type_name,"B_B3_RULE")) return YR_B_PASS;
    switch (e->kind) {
    case 1: r->value=(s.flags&1) ? 2 : 1; break;
    case 2: r->value=INT32_MAX; break;
    case 3: r->value=s.flags&2 ? INT32_MAX : 0; break;
    case 4: r->value=(s.flags&1) ? 0 : 1; break;
    case 5: r->value=0; break;
    case 6: r->value=0; break;
    case 7: r->value=s.frame==1 ? 0 : 2; break;
    default: return YR_B_PASS;
    }
    return YR_B_SET;
}
