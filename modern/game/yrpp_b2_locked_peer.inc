// SPDX-License-Identifier: GPL-3.0-or-later
case YR_B_UI_LOCKED:
    if (e->instance!=774) return YR_B_PASS;
    r->value=e->type_index==8 ? 1 : 2;
    return YR_B_SET;
