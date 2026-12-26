// SPDX-License-Identifier: GPL-3.0-or-later
case YR_B_CAMEO:
    if (e->instance!=774) return YR_B_PASS;
    r->value=1;
    if (e->kind==6 && e->position.z==4) {
        r->palette_file=e->type_index==8 ? "../bad.pal" : "test.pal";
        return YR_B_SET;
    }
    if (e->kind==4 && e->position.z==1 && e->type_index>=7) r->dx=1;
    r->shape_file=e->kind==0 ? "miss.shp" : e->kind==1 ? "cover.PCX" :
        e->kind==2 ? "../test.shp" : e->kind==3 ? "bad.ini" : "layer.shp";
    r->count=unsigned(e->type_index);
    return YR_B_SET;
