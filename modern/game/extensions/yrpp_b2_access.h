// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_b2_gate.h"
#include "optional_policies.h"
#include "game/spawn.h"
#include "ccini.h"

namespace GameExtensions::B2 {
// BeginRules configures map policies before assigning the rules revision.
// Exclude launcher recording here as well as native recording and playback.
inline bool Binding() {
    if (!OfflineSession()) return false;
    const auto* cfg=YR::Spawn::Current();
    return !cfg || LauncherAllowed(cfg->mode==YR::Spawn::Mode::Network,cfg->replayFile[0]!=0,
        cfg->recordReplay,cfg->mode==YR::Spawn::Mode::Load);
}
inline int32_t __cdecl ReadBool(void* context,const char* section,const char* key,int32_t fallback) {
    auto* ini=static_cast<CCINIClass*>(context);
    if (!ini || !section || !key) return fallback!=0;
    // The section cache is keyed by address and the provider can unload.
    ini->Reset();
    const bool value=ini->Get_Bool(section,key,fallback!=0);
    ini->Reset();
    return value;
}
inline const YR_AIPlansV1* AI(bool binding=false) {
    if (!(binding ? Binding() : RulesActive())) return nullptr;
    return Checked(Policies::Tail<YR_AIPlansV1>(YR_AI_ROUTES_SERVICE));
}
inline const YR_TeamPlansV1* Team(bool binding=false) {
    if (!(binding ? Binding() : RulesActive())) return nullptr;
    return Checked(Policies::Tail<YR_TeamPlansV1>(YR_AI_ROUTES_SERVICE));
}
inline const YR_MapPlansV1* MapPlan(bool binding=false) {
    if (!(binding ? Binding() : RulesActive())) return nullptr;
    return Checked(Policies::Tail<YR_MapPlansV1>(YR_WORLD_RULES_SERVICE));
}
inline const YR_BuildPlansV1* Build(bool binding=false) {
    if (!(binding ? Binding() : RulesActive())) return nullptr;
    return Checked(Policies::Tail<YR_BuildPlansV1>(YR_WORLD_RULES_SERVICE));
}
inline const YR_SuperPlansV1* Super() {
    return Checked(Policies::Tail<YR_SuperPlansV1>(YR_SUPER_RULES_SERVICE));
}
}
