// SPDX-License-Identifier: GPL-3.0-or-later
case YR_B_SETTLED:
    r->value=0;
    return YR_B_STOP;
case YR_B_GRIND_AUDIO:
    r->value=e->kind==1 ? 0 : e->original==778 ? -1 : 4;
    return YR_B_SET;
