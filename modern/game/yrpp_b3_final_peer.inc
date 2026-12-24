// SPDX-License-Identifier: GPL-3.0-or-later
if ((e->stage == YR_B_INITIAL || e->stage == YR_B_PATH) && selection == 44045) {
    if (e->current != YR_B_ROLLS_READY) {
        r->value = YR_B_REQUEST_ROLLS;
        r->count = blocked < 0 ? 1u : unsigned(blocked);
        if (blocked == -2) r->selection = &e->actor;
        return blocked == -1 ? YR_B_SET : YR_B_STOP;
    }
    const auto& rolls = e->data.rolls;
    if (!rolls.samples || rolls.count != (blocked < 0 ? 1u : unsigned(blocked))) return YR_B_PASS;
    if (blocked == -3) return YR_B_PASS;
    if (blocked == -4) { r->value = YR_B_REQUEST_ROLLS; r->count = 1; return YR_B_STOP; }
    if (blocked == -5) r->struct_size = 0;
    r->value = YR_B_MANAGED;
    r->dx = e->position.x + 19;
    r->dy = e->position.y;
    r->count = 98;
    r->vx = blocked == -6 ? 65536.0 : rolls.samples[0];
    r->vy = rolls.samples[rolls.count - 1];
    return YR_B_STOP;
}
if (e->stage == YR_B_UNIT_RULE) {
    const auto& u = e->data.unit_rule;
    if ((selection == 188 && e->kind == YR_B_RULE_ABDUCT_DRIVER && u.high == 3) ||
        (selection == 414 && e->kind == YR_B_RULE_SCATTER_DEFAULT && u.high == 1)) {
        if (u.low != 0 || u.a < 0) return YR_B_PASS;
        r->value = blocked;
        return YR_B_SET;
    }
}
