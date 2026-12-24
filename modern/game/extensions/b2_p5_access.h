// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "b2_p5.h"
#include "yrpp_b2_access.h"
#include "service_lookup.h"
namespace GameExtensions::Pipeline {
inline const YR_PipelineV1* Get(bool binding=false) {
    if (busy || !(binding ? B2::Binding() : RulesActive())) return nullptr;
    const auto* p=Lookup<YR_PipelineV1>(YR_B2_PIPELINE_SERVICE,1);
    return Valid(p) ? p : nullptr;
}
}
