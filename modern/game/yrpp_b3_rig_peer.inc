// SPDX-License-Identifier: GPL-3.0-or-later
if ((e->stage==YR_B_ROTATION || e->stage==YR_B_MOUNT_DRAW) &&
    e->data.scene.type_name && !std::strcmp(e->data.scene.type_name,"B_B3_RIG")) {
    const auto& s=e->data.scene;
    switch(e->kind) {
    case 10: r->value=s.frame==4 ? 65535 : 514; break;
    case 11: r->value=s.frame==3 ? 513 : 257; break;
    case 12: r->value=24*s.layer; break;
    case 13: r->value=32768; break;
    case 14: r->value=9; break;
    case 15: r->value=s.observer ? 7 : -7; break;
    case 17: r->value=32768; break;
    case 18: r->value=65536; break;
    default: return YR_B_PASS;
    }
    return YR_B_SET;
}
