// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <stdint.h>
#include <stddef.h>

#define YR_EXTENSION_ABI_V1 1u
#define YR_EXTENSION_ABI_V2 2u
#define YR_EXTENSION_QUERY_EXPORT "YR_Extension_Query"

#ifdef __cplusplus
extern "C" {
#endif

#pragma pack(push, 8)
typedef struct YR_ExtensionHostV1 {
    uint32_t struct_size;
    uint32_t abi_version;
    void* log_context;
    void (__cdecl *log)(void* log_context, const char* message);
} YR_ExtensionHostV1;

typedef struct YR_ExtensionApiV1 {
    uint32_t struct_size;
    uint32_t abi_version;
    // Return 0 on success. On failure, release any state created during start.
    int32_t (__cdecl *start)(const YR_ExtensionHostV1* host, void** state);
    void (__cdecl *stop)(void* state);
    // Optional. Called on the game thread after offline simulation logic.
    void (__cdecl *after_logic)(void* state, uint32_t frame);
} YR_ExtensionApiV1;

// V2 keeps the V1 prefix and start signature. Both version fields are 2.
// Configuration views and strings are borrowed only during configure_sidebar.
enum { YR_INI_UI, YR_INI_PLAYER, YR_INI_RULES, YR_INI_MAP, YR_INI_ART = 0x53504152,
       YR_INI_AI = 0x53504149 /* aimd.ini only. Read MAP separately. */ };
typedef struct YR_SidebarConfigV2 {
    const char* side;
    void* context;
    int32_t (__cdecl *read)(void*, uint32_t source, const char* section, const char* key,
        char* buffer, uint32_t capacity);
    const wchar_t* (__cdecl *localize)(void*, const char* key);
} YR_SidebarConfigV2;

enum { YR_UI_CREDITS = 1, YR_UI_POWER = 2, YR_UI_WEEDS = 4 };
typedef struct YR_SidebarValuesV2 {
    int32_t output, drain, blackout, has_buildings, weeds;
} YR_SidebarValuesV2;
enum { YR_ALIGN_LEFT, YR_ALIGN_CENTER, YR_ALIGN_RIGHT };
#define YR_TOOLTIP_RGB 0xffffffffu
typedef struct YR_SidebarLabelV2 {
    wchar_t text[96]; // UTF-16, empty hides the label
    int32_t x, y; // design pixels from top center
    uint32_t rgb, alignment; // 0xRRGGBB or YR_TOOLTIP_RGB
} YR_SidebarLabelV2;
typedef struct YR_SidebarLabelsV2 {
    YR_SidebarLabelV2 power, weeds;
} YR_SidebarLabelsV2;

typedef struct YR_ExtensionApiV2 {
    YR_ExtensionApiV1 base; // struct_size covers the full V2 table
    // Optional. Returns a mask of requested local display inputs.
    uint32_t (__cdecl *configure_sidebar)(void*, const YR_SidebarConfigV2*);
    int32_t (__cdecl *credit_step)(void*, int32_t distance);
    void (__cdecl *sidebar_labels)(void*, const YR_SidebarValuesV2*, YR_SidebarLabelsV2*);
} YR_ExtensionApiV2;
// Optional V2 tail. Both older hosts and shorter V2 tables keep their prefix.
enum { YR_UI_HARVEST = 8, YR_UI_PROGRESS = 16 };
typedef struct YR_TabV2 {
    int32_t frames, stage; // stage -1 means no order
    int32_t x, y, frame;   // result -1 means hidden
} YR_TabV2;
typedef struct YR_TimerStyleV2 {
    int32_t priority, percentage;
} YR_TimerStyleV2;
typedef struct YR_DisplayExtrasV2 {
    int32_t (__cdecl *counted)(void*, const YR_SidebarConfigV2*, const char* type, int32_t default_value);
    void (__cdecl *harvester)(void*, int32_t active, int32_t total, YR_SidebarLabelV2*);
    void (__cdecl *progress)(void*, int32_t side, YR_TabV2* four_tabs);
    void (__cdecl *timer_style)(void*, const YR_SidebarConfigV2*, const char* type, YR_TimerStyleV2*);
    void (__cdecl *timer_text)(void*, int32_t remaining, int32_t duration, wchar_t* text, uint32_t capacity);
} YR_DisplayExtrasV2;
typedef struct YR_ExtensionApiV2Display {
    YR_ExtensionApiV2 prefix;
    YR_DisplayExtrasV2 extras;
} YR_ExtensionApiV2Display;
#pragma pack(pop)

// The returned table must remain valid until the extension is unloaded.
typedef const YR_ExtensionApiV1* (__cdecl *YR_ExtensionQuery)(uint32_t abi_version);

// Optional export YR_Extension_Services(version). Independent of the V1/V2
// extension prefix. All callbacks run synchronously on the game thread.
#define YR_SERVICES_ABI_V1 1u
#define YR_SERVICES_QUERY_EXPORT "YR_Extension_Services"
#pragma pack(push, 8)
typedef struct YR_ServicesV1 {
    uint32_t struct_size;
    uint32_t abi_version;
    void* context;
    // Only during publish. Table and its contents remain provider-owned and
    // valid through disconnect. Duplicate (case-sensitive name, version) fails.
    int32_t (__cdecl *publish)(void*, const char* name, uint32_t version, const void* table, uint32_t bytes);
    // Only during connect. Missing, mismatched or short tables return NULL.
    const void* (__cdecl *find)(void*, const char* name, uint32_t version, uint32_t minimum_bytes);
} YR_ServicesV1;

typedef struct YR_ServiceHooksV1 {
    uint32_t struct_size;
    uint32_t abi_version;
    // Both callbacks are optional. Return zero on success. Do not retain the
    // registry. Bind other tables in connect; only use them after all connect.
    int32_t (__cdecl *publish)(void* state, const YR_ServicesV1* registry);
    int32_t (__cdecl *connect)(void* state, const YR_ServicesV1* registry);
    // Required if connect is present. Drop peer references, never call peers
    // here. Invoked even if connect partially bound and then returned failure.
    void (__cdecl *disconnect)(void* state);
} YR_ServiceHooksV1;
#pragma pack(pop)
typedef const YR_ServiceHooksV1* (__cdecl *YR_ExtensionServicesQuery)(uint32_t version);

#ifdef __cplusplus
}
#endif
