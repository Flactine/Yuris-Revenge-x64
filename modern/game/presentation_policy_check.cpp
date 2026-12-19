// SPDX-License-Identifier: GPL-3.0-or-later
#include "extensions/presentation_policy.h"
#include <cstdlib>

namespace {
void Require(bool ok) { if (!ok) std::abort(); }
}
int main()
{
    using namespace GameExtensions::Presentation;
    KaleidoscopeHudV1 hud{sizeof(hud)};
    PhobosHudV1 bridge{sizeof(bridge), &hud};
    Require(!Companion(nullptr) && Companion(&bridge) == &hud);
    --hud.struct_size;
    Require(!Companion(&bridge));
    ++hud.struct_size;
    --bridge.struct_size;
    Require(!Companion(&bridge));
    YR_HealthBarStyleV1 style{32, 1, "custom.shp"};
    YR_HealthBarV1 api{sizeof(api), &style, nullptr,
        [](void* context, const char*) { return static_cast<const YR_HealthBarStyleV1*>(context); }};
    Require(!Health(nullptr,"unit") && Health(&api,"unit") == &style);
    --api.struct_size;
    Require(!Health(&api,"unit"));
    ++api.struct_size;
    style.board[127] = 'X';
    Require(!Health(&api,"unit"));
    style.board[127] = 0;
    style.length = 63;
    Require(!Health(&api,"unit"));
    style.length = 17;
    api.style = nullptr;
    Require(!Health(&api,"unit"));
    static_assert(PanelSide(0,0,1,3,true) == 1);
    static_assert(PanelSide(1,0,2,3,false) == 1);
    static_assert(PanelSide(1,0,2,3,true) == 2);
    static_assert(PanelSide(2,0,0,3,false) == 0);
    static_assert(PanelSide(1,0,3,3,true) == 1 && PanelSide(1,0,-2,3,true) == 1);
}
