// SPDX-License-Identifier: GPL-3.0-or-later
case YR_B_STANCE:
    if (e->instance!=778 && e->instance!=779) return YR_B_PASS;
    r->value=e->instance==779 ? 2 : !e->original;
    return YR_B_STOP;
case YR_B_CLICK:
    if (!e->data.click.test || !e->data.click.test(&e->target)) return YR_B_PASS;
    r->value=1;
    r->target=e->target;
    return YR_B_STOP;
