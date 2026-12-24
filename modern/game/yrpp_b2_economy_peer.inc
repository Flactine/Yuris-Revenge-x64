// SPDX-License-Identifier: GPL-3.0-or-later
case YR_B_ECONOMY:
#include "yrpp_b2_advice_peer.inc"
    if (e->type_index==704) { r->value=9; return YR_B_SET; }
    if (e->type_index!=703) return YR_B_PASS;
    if (e->kind==YR_B_ECON_REPAIR && (e->original!=0 || e->position.x!=1)) return YR_B_PASS;
    r->value=e->kind==YR_B_ECON_STORAGE ? 2 : 1;
    return YR_B_SET;
