// SPDX-License-Identifier: GPL-3.0-or-later
if (e->kind==YR_B_ECON_SHARE) {
    if (e->instance!=771 && e->instance!=772) return YR_B_PASS;
    r->value=e->instance==771 ? 1 : 2;
    return YR_B_SET;
}
