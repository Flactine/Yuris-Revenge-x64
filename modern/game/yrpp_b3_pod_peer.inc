// SPDX-License-Identifier: GPL-3.0-or-later
case YR_B_POD_RULE: {
    const auto* name=e->data.scene.type_name;
    if (!name || std::strcmp(name,"B_B3_POD")) return YR_B_PASS;
    switch (e->kind) {
    case 1: r->value=1000000; break;
    case 2: r->value=1200; break;
    case 3: r->value=-1; break;
    case 4: r->value=0; break;
    case 5: r->value=1; break;
    case 6: r->value=-1; break;
    case 9: r->value=ops->asset(e->owner.generation,YR_TYPE_ANIM,"B_SMALL_FX",-1); break;
    case 10: r->value=-1; break;
    case 11: r->value=1; break;
    default: return YR_B_PASS;
    }
    return YR_B_SET;
}
