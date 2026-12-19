// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "extension.h"

#define YR_SCENARIO_DISPLAY_SERVICE "yr.scenario.display"
#define YR_CREDIT_TEXT_SERVICE "yr.credits.text"
#define YR_SELECTION_SERVICE "yr.selection.filter"
#pragma pack(push, 8)
typedef struct YR_ScenarioDisplayV1 {
    uint32_t struct_size;
    void* state;
    // Only local presentation. The view expires on return. Null clears the session.
    void (__cdecl *configure)(void*, const YR_SidebarConfigV2*);
} YR_ScenarioDisplayV1;
// Optional tail of yr.scenario.display v1. Strings and output storage are
// borrowed for one call. A negative time means no live sample is available.
typedef struct YR_ObserverTipV1 {
    const wchar_t *name, *description, *cost_label, *time_label, *power_label;
    int32_t cost, seconds, power;
} YR_ObserverTipV1;
typedef struct YR_ObserverTipTextV1 { wchar_t text[2048]; } YR_ObserverTipTextV1;
typedef struct YR_ScenarioObserverV1 {
    YR_ScenarioDisplayV1 base;
    // Return 1 for plain, terminated text or 0 for the host fallback.
    int32_t (__cdecl *observer_tip)(const YR_ObserverTipV1*, YR_ObserverTipTextV1*);
} YR_ScenarioObserverV1;
typedef struct YR_CreditTextV1 {
    uint32_t struct_size;
    void* state;
    // 0 keeps the native number. Positive returns plain text, never a format.
    int32_t (__cdecl *format)(void*, int32_t amount, wchar_t* output, uint32_t capacity);
} YR_CreditTextV1;
typedef struct YR_SelectionV1 {
    uint32_t struct_size;
    void* state;
    // Type names are borrowed for one call, never retained by the host.
    void (__cdecl *configure_type)(void*, const YR_SidebarConfigV2*, const char* type);
    int32_t (__cdecl *deny)(void*, const char* type, int32_t zero_foundation);
} YR_SelectionV1;
#pragma pack(pop)
