// SPDX-License-Identifier: GPL-3.0-or-later
case YR_B_SCHEDULE:
    if (e->instance!=771) return YR_B_PASS;
    if (e->kind==YR_B_SCHED_PRIORITY) r->value=e->type_index;
    else if (e->kind==YR_B_SCHED_UPDATE) r->value=e->data.schedule.total;
    else r->value=2;
    return YR_B_STOP;
