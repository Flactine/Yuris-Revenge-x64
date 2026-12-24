// SPDX-License-Identifier: GPL-3.0-or-later
case YR_B_MARKER: {
    const auto& m=e->data.marker;
#include "yrpp_b2_details_peer.inc"
    if (!m.render || !m.render->project || m.strength!=6 || m.maximum!=12 ||
        (m.flags&~YR_B_MARKER_DETAILS)!=(YR_B_MARKER_NATIVE|YR_B_MARKER_SELECTED)) return YR_B_PASS;
    YR_BPointV1 out{};
    if (!m.render->project(e->position,&out)) return YR_B_PASS;
    r->value=out.x;
    return YR_B_SET;
}
