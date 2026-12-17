// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "extension.h"

#define YR_PRODUCTION_CASH_SERVICE "yr.production.cash"
#ifdef __cplusplus
extern "C" {
#endif
#pragma pack(push, 8)
typedef struct YR_CashOrderV1 {
    int32_t amount, free_order;
} YR_CashOrderV1;
typedef void (__cdecl *YR_DrawIncomeV1)(void*, int32_t x, int32_t y, int32_t z, int32_t lift, const wchar_t*);
typedef struct YR_ProductionCashV1 {
    uint32_t struct_size;
    void* state;
    void (__cdecl *reset)(void*);
    void (__cdecl *configure_type)(void*, const YR_SidebarConfigV2*, const char* type);
    // Mobile product types only. A null result selects ordinary delivery.
    // Borrowed until the next configuration or reset.
    const YR_CashOrderV1* (__cdecl *order)(void*, const char* type);
    // Shared transient display for both sale and production income.
    void (__cdecl *post)(void*, int32_t frame, int32_t x, int32_t y, int32_t z, int32_t amount, int32_t production);
    void (__cdecl *draw)(void*, int32_t frame, YR_DrawIncomeV1, void*);
} YR_ProductionCashV1;
#pragma pack(pop)
#ifdef __cplusplus
}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
class TechnoClass;
namespace GameExtensions {
void ShowIncome(TechnoClass* producer, int amount, bool production = false);
}
#endif
#endif
