// SPDX-License-Identifier: GPL-3.0-or-later
#include "yrpp_sdk.hpp"
#include "ui_controls.h"
#include "yrpp_simulation.hpp"
#include "yrpp_space.hpp"
#include "yrpp_target.hpp"
#include "yrpp_timer.hpp"
#include "yrpp_ini.hpp"
#include "yrpp_counter.hpp"
#include "yrpp_state.hpp"
#include <map>
#include <vector>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>

namespace {
int checks{};
void Verify(bool ok, const char* label) {
    if (!ok) {
        std::fprintf(stderr, "FAIL #%d %s\n", checks + 1, label);
        std::exit(EXIT_FAILURE);
    }
    ++checks;
}

#include "yrpp_controls_test.inc"
#include "yrpp_coord_test.inc"
#include "yrpp_timer_test.inc"
#include "yrpp_target_test.inc"
#include "yrpp_cell_test.inc"
#include "yrpp_port_test.inc"
}

int main(int argc,char** argv) {
    CheckControls();
    if (argc==2 && std::strcmp(argv[1],"--controls")==0) {
        std::printf("PASS control SDK and presented input (%d checks).\n",checks);
        return 0;
    }
    CheckYRppCoords();
    CheckYRppTimer();
    CheckYRppTargets();
    CheckCellTargets();
    CheckPortSDK();
    {
        using namespace YRpp;
        Runtime sdk;
        YR_IniKeysV1 keys{sizeof(keys),[](void*,uint32_t,const char*,YR_EntryVisitV1 visit,void* context) {
            visit(context,"X");
        }};
        const YR_ServicesV1 registry{sizeof(registry),YR_SERVICES_ABI_V1,&keys,nullptr,
            [](void* context,const char* key,uint32_t version,uint32_t size)->const void* {
                return !std::strcmp(key,YR_INI_KEYS_SERVICE) && version==1 && size<=sizeof(YR_IniKeysV1) ? context : nullptr;
            }};
        int calls=0;
        const auto visit=[](void* c,const char* key){ if (!std::strcmp(key,"X")) ++*static_cast<int*>(c); };
        const auto enumerate=[&](uint32_t source){return sdk.VisitKeys({},source,"S",visit,&calls);};
        Verify(!enumerate(YR_INI_RULES),"S16 unbound key service");
        sdk.Connect(&registry);
        Verify(enumerate(YR_INI_RULES) && enumerate(YR_INI_MAP) && !enumerate(YR_INI_PLAYER) && calls==2,
            "S16 only binding sources expose keys");
        keys.struct_size--;
        sdk.Connect(&registry);
        Verify(!enumerate(YR_INI_RULES),"S16 short advertised key table clears old binding");
        keys.struct_size++;
        sdk.Connect(&registry);
        sdk.Disconnect();
        Verify(!enumerate(YR_INI_RULES) && calls==2,"S16 keys revoked at disconnect");
        PoseView pose{};
        double ratio=-1.;
        Verify(!pose.GetHealthPercentage(ratio) && ratio==-1.,"S16 no ratio for missing maximum");
        pose.value.techno.strength=150; pose.value.max_strength=100;
        Verify(pose.GetHealthPercentage(ratio) && ratio==1.5,"S16 legacy overstrength not clipped");
        OwnerView control{};
        control.value.flags=YR_OWNER_HUMAN_CONTROL|YR_OWNER_SPECIAL_ID|YR_OWNER_PASSIVE;
        Verify(control.IsControlledByHuman() && !control.IsHumanPlayer() && control.IsPassive() &&
            control.IsSpecialCountry() && !control.IsNeutralCountry(),"S16 independent country and control facts");
    }
    using namespace YRpp;
    static_assert(EnumFunctions::IsTechnoEligible({TargetTechnoKind::Aircraft}, AffectedTarget::Unit));
    static_assert(EnumFunctions::IsCellEligible({false, false, false}, AffectedTarget::Land));
    // Original AdvancedDrive and Patrol compare squared distances. Exercise
    // S1 coordinate delivery and both policies without a live object.
    FootView unit{};
    unit.value.x = 768;
    unit.value.y = 1024;
    unit.value.z = 320;
    const auto pos = unit.GetCoords();
    Verify(pos.DistanceFromSquared({0, 0, 320}) == 1280.0 * 1280.0, "lepton distance at equal height");
    Verify(pos.DistanceFromSquared({0, 0, 0}) > 1280.0 * 1280.0, "3D distance retains elevation");
    // GiftBox copies a live ROF countdown. Pausing the source must not
    // change the destination's expiry or require another clock read.
    CDTimerClass rof{10, 90}, gift;
    if (rof.InProgress(93)) gift.Start(rof.GetTimeLeft(93), 93);
    rof.Pause(94);
    Verify(gift.InProgress(99) && gift.Completed(100) && !rof.Completed(100), "independent ROF transfer");
    std::printf("PASS %d SDK checks\n", checks);
}
