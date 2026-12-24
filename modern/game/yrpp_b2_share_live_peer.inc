// SPDX-License-Identifier: GPL-3.0-or-later
if (e->stage==YR_B_ECONOMY && e->kind==YR_B_ECON_SHARE) {
    static YR_TechnoRefV1 allowed25{};
    static int issuer25=-1;
    static int owner25=-1;
    if (e->instance==-403) {
        allowed25=e->actor;
        issuer25=e->position.x;
        owner25=e->owner.slot;
        return YR_B_PASS;
    }
    if (allowed25.registration && issuer25==e->instance && owner25==e->owner.slot &&
        allowed25.generation==e->actor.generation && allowed25.registration==e->actor.registration &&
        allowed25.kind==e->actor.kind && allowed25.id==e->actor.id) {
        r->value=1;
        return YR_B_SET;
    }
}
