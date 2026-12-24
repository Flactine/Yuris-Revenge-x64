// SPDX-License-Identifier: GPL-3.0-or-later
#ifdef YR_B_PROBE_REFS
if (selection==53003 && e->stage==YR_B_UNIT_RULE && e->kind==YR_B_RULE_PURSUIT) {
    if (!linkOps || linkOps->struct_size<offsetof(YR_BOperationsV1,projectile_link)+sizeof(linkOps->projectile_link) ||
        !linkOps->projectile_link) return YR_B_PASS;
    const auto& source=targetsInField[0];
    const auto& expected=targetsInField[1];
    auto old=source;
    ++old.generation;
    YR_ObjectRefV1 target{};
    target.id=-17;
    int32_t scale=-17;
    if (linkOps->projectile_link(&old,&target,&scale) || target.id!=-17 || scale!=-17) return YR_B_PASS;
    if (!linkOps->projectile_link(&source,&target,&scale) || scale!=385) return YR_B_PASS;
    r->value=blocked ? !target.registration && !target.id :
        target.registration && target.registration==expected.registration && target.id==expected.id &&
        target.generation==expected.generation && target.kind==YR_REF_BULLET;
    return YR_B_SET;
}
#endif
if (selection==53001) {
    static YR_BPointV1 clippedPoint{};
    static bool clipped=false;
    if (e->stage==YR_B_INITIAL) {
        r->value=YR_B_MANAGED;
        r->vx=20.;
        return YR_B_STOP;
    }
    if (e->stage==YR_B_PATH) {
        if (blocked==1 && e->current!=YR_B_ROLLS_READY) {
            r->value=YR_B_REQUEST_ROLLS;
            r->count=1;
            return YR_B_STOP;
        }
        r->value=YR_B_END_SEGMENT;
        r->dx=e->position.x+27;
        r->dy=e->position.y;
        r->count=unsigned(e->position.z);
        r->vx=27.;
        return YR_B_STOP;
    }
    if (e->stage==YR_B_PATH_RESULT) {
        const auto& p=e->data.path;
        clipped=p.exhausted!=0;
        clippedPoint=e->position;
        if (e->kind==YR_B_PROJECTILE && p.forced && !e->original &&
            e->position.x-p.source.x==(blocked ? 27 : 5) && p.vx==27. &&
            p.exhausted==!blocked && (!p.exhausted || !p.range)) blocked=2;
        r->value=YR_B_REMOVE; // observation must not suppress TERMINAL
        return YR_B_STOP;
    }
    if (e->stage==YR_B_TERMINAL) {
        if (blocked==2 && (!clipped || (clippedPoint.x==e->position.x &&
            clippedPoint.y==e->position.y && clippedPoint.z==e->position.z))) blocked=3;
        r->value=2;
        return YR_B_STOP;
    }
    if (e->stage==YR_B_UNIT_RULE && e->kind==YR_B_RULE_PURSUIT) {
        r->value=blocked==3;
        return YR_B_SET;
    }
    return YR_B_PASS;
}
if (selection==53002 && (e->stage==YR_B_PROJECTILE_PALETTE ||
    (e->stage==YR_B_UNIT_RULE && e->kind>=YR_B_RULE_PURSUIT && e->kind<=YR_B_RULE_MOVING_EXEMPTIONS))) {
    r->value=blocked;
    return YR_B_SET;
}
