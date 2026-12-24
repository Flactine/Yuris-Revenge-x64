// SPDX-License-Identifier: GPL-3.0-or-later
case YR_B_UI_STEALTH: case YR_B_UI_RADAR: case YR_B_UI_REMAP:
    if (e->kind==YR_B_UI_STEALTH && e->type_index>0 && (e->type_index&YR_B_STEALTH_FACTS)) {
        const auto& a=e->data.audience;
        if (!a.subject.generation || a.viewer.generation!=a.subject.generation ||
            a.subject.id!=e->owner.id || a.viewer.slot!=e->instance || a.relation!=1 ||
            a.viewer.id!=a.subject.id) return YR_B_PASS;
        r->value=!e->original;
        return YR_B_SET;
    }
    if (e->instance!=774 && e->instance!=775) return YR_B_PASS;
    r->value=e->kind==YR_B_UI_STEALTH ? !e->original : e->kind==YR_B_UI_RADAR ? 0xffffff : 7;
    if (e->instance==775) r->value=0x1000000;
    return YR_B_SET;
