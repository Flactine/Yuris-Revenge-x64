// SPDX-License-Identifier: GPL-3.0-or-later
#include "yrpp_b2_share_peer.inc"
#include "yrpp_b2_jam_peer.inc"
if (e->kind>=YR_B_ECON_DEFEND) {
    if (e->type_index!=774 && e->type_index!=775) return YR_B_PASS;
    r->value=e->type_index==775 ? 3 : e->instance;
    return YR_B_SET;
}
