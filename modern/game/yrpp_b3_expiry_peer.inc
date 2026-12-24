// SPDX-License-Identifier: GPL-3.0-or-later
case YR_B_EXPIRY_FX: {
    const auto& s=e->data.scene;
    if (!s.type_name || std::strcmp(s.type_name,"B_BURN") || !e->target.registration)
        return YR_B_PASS;
    switch (e->kind) {
    case 0: r->value=(s.flags&2) ? 65 : 3; break;
    case 1: r->value=s.frame==1 ? 1000001 : 1000000; break;
    case 3: r->value=s.frame==2 ? INT32_MAX :
        ops->asset(e->owner.generation,YR_TYPE_ANIM,"B_SMALL_FX",-1); break;
    case 5: r->value=2; break;
    default: return YR_B_PASS;
    }
    return YR_B_SET;
}
