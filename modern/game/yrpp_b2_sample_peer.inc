// SPDX-License-Identifier: GPL-3.0-or-later
if (e->kind==YR_B_ECON_JAM_STEP) {
    static uint64_t held21=0;
    if (!e->actor.registration) return YR_B_PASS;
    if (e->instance==-1) {
        if (held21==e->actor.registration) held21=0;
        return YR_B_PASS;
    }
    if (e->position.x==31101 && e->position.y==31102 && e->position.z==3)
        held21=e->actor.registration;
    if (e->actor.registration!=held21 || e->position.x!=33101) return YR_B_PASS;
    r->value=e->instance==0 ? 31101 : e->instance==1 ? 31102 : 3;
    return YR_B_SET;
}
