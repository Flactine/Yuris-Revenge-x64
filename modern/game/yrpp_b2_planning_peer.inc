// SPDX-License-Identifier: GPL-3.0-or-later
case YR_B_LAND_SITE:
    ++landSiteCalls;
    r->value=1;
    r->dx=INT32_MAX;
    r->dy=10;
    return YR_B_STOP;
