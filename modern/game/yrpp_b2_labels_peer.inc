// SPDX-License-Identifier: GPL-3.0-or-later
case YR_B_UI_TEXT:
    if (e->data.ui_text.ticks!=778 || !e->data.ui_text.text ||
        e->data.ui_text.text[0]!=0x4efb || e->data.ui_text.scheme!=3) return YR_B_PASS;
    r->value=e->data.ui_text.locked ? 2 : 1;
    return YR_B_SET;
case YR_B_UI_WHEEL: case YR_B_UI_HOVER:
    if (e->position.x!=778) return YR_B_PASS;
    r->value=e->instance<0 ? 2 : 1;
    return YR_B_SET;
case YR_B_UI_SCHEME:
    if (e->instance!=778) return YR_B_PASS;
    r->value=1557;
    return YR_B_SET;
