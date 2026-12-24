#pragma once
// SPDX-License-Identifier: GPL-3.0-or-later
// Include before Receive's main switch. Leave earlier UI kinds to their probe.
if (e->stage == YR_B_UI_OPTION) switch (e->kind) {
case YR_B_UI_PLAN_PATHS:
case YR_B_UI_CENTER_PAUSE:
case YR_B_UI_HIDE_EMPTY:
    r->value = 1;
    return YR_B_SET;
case YR_B_UI_LOADING_NOTE: {
    const auto& page = e->data.page;
    if (!page.config || !page.stage || page.observer || !page.campaign || page.country ||
        e->position.x!=640 || e->position.y!=480) return YR_B_PASS;
    if (page.stage("NOSTR:literal",300,1) || page.stage("",300,2) ||
        page.stage("B2",31,1) || page.stage("B2",300,3)) return YR_B_PASS;
    char key[] = "B2:NOTE";
    if (!page.stage(key,500,2)) return YR_B_PASS;
    key[0] = 'Z';
    if (page.stage("B2:SECOND",320,1)) return YR_B_PASS;
    return YR_B_PASS;
}
default: break;
}
