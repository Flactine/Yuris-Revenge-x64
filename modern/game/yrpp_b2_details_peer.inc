// SPDX-License-Identifier: GPL-3.0-or-later
if (e->position.z==700) {
    if (!(m.flags&YR_B_MARKER_DETAILS) || !m.measure || !m.portrait) return YR_B_PASS;
    int32_t value{},limit{};
    if (!m.measure(YR_B_MARKER_SHIELD,0,&value,&limit) || value!=7 || limit!=11 ||
        !m.portrait(&e->actor,-1,4,8)) return YR_B_PASS;
    r->value=YR_B_HIDE_BOARD;
    return YR_B_SET;
}
