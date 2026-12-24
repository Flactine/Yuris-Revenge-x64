// SPDX-License-Identifier: GPL-3.0-or-later
// In Receive's stage switch. Deliberately return invalid values on two paths.
#include "yrpp_b2_marker_peer.inc"
#include "yrpp_b2_cameo_peer.inc"
case YR_B_UI_OPTION:
    switch (e->kind) {
#include "yrpp_b2_labels_peer.inc"
#include "yrpp_b2_radar_peer.inc"
#include "yrpp_b2_locked_peer.inc"
    case YR_B_UI_CHAT:
    case YR_B_UI_CSF_SPACES:
        r->value = 1;
        return YR_B_SET;
    case YR_B_UI_TIMER_SECONDS:
        if (e->instance == 0 && e->position.x == 1) r->value = e->original / 4;
        else if (e->instance == 0 && e->type_index == 30) r->value = e->original / 2;
        else r->value = -1;
        return YR_B_SET;
    case YR_B_UI_TIMER_BLINK:
        r->value = e->instance == 8 ? 2 : e->instance;
        return YR_B_SET;
    default: return YR_B_PASS;
    }
