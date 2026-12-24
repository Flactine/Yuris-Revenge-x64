// SPDX-License-Identifier: GPL-3.0-or-later
case YR_B_WIDGET_PICK:
    if (e->kind!=1 || e->position.x!=774) return YR_B_PASS;
    r->value=e->position.y==7 ? 2 : 1;
    r->target.registration=e->position.y==8 ? 0 : 42;
    return YR_B_STOP;
case YR_B_UNDERLAY: {
    const auto* view=e->data.marker.render;
    YR_BPointV1 out{};
    if (e->kind || e->data.marker.measure || e->data.marker.portrait ||
        !view || !view->project || !view->project(e->position,&out)) return YR_B_PASS;
    r->value=YR_B_HIDE_BAR;
    return YR_B_STOP;
}
