// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "phobos_rule_views.h"
#include "production_gate.h"
#include "control_policy.h"
#include "engineer_rules.h"

#ifdef __cplusplus
extern "C" {
#endif
#pragma pack(push,8)
// Optional ABI 1 tails on the named services below. Game thread only.
// All inputs (including config and strings) are borrowed for the call.
// Outputs are host-owned, zeroed, capacity in bytes. Return 1 for a
// complete answer, 0 for legacy handling. Never retain an output address.
// Only the control policy operates on simulation, in offline play only.
enum {
    YR_CLIENT_SIDEBAR=1, YR_CLIENT_OBSERVER=2, YR_CLIENT_TIPS=4, YR_CLIENT_LOG=8,
    YR_PANEL_ENABLED=1, YR_PANEL_OVERLAY=2, YR_PANEL_EDGE=4, YR_PANEL_RADAR_ONLY=8,
    YR_PANEL_KEEP_RADAR=16, YR_PANEL_CYCLE=32, YR_PANEL_AUTO_HIDE=64, YR_PANEL_SUPPORT=128,
    YR_PANEL_RADAR_FIT=256, YR_PANEL_SHELL_FIT=512, YR_PANEL_SIX=1024, YR_PANEL_PROGRESS=2048,
    YR_PANEL_CAMEOS=4096, YR_PANEL_SUPERS=8192, YR_PANEL_DEBUG=16384, YR_PANEL_CALIBRATED=32768,
    YR_PANEL_FULL=0, YR_PANEL_ROWS=1, YR_PANEL_RATIO=2,
    YR_WATCH_PANEL=1, YR_WATCH_TIPS=2, YR_WATCH_SIGHT=4, YR_WATCH_MULTI_FIX=8,
    YR_LOG_RECORD=1, YR_LOG_PLAIN_NAMES=2
};
typedef struct YR_PanelPlanV1 {
    uint32_t flags, mode;
    int32_t columns, rows; // 1..7, 0..40
    double ratio; // fraction (0,1], never a percentage
    int32_t show_ms, hide_ms, progress_x, progress_y; // offsets -192..192 px
    int32_t period_ms, pulses, boost; // 200..5000, 1..6, 0..100 percent
    int32_t x, y, width, height; // SW anchor in pixels, size 16..120
} YR_PanelPlanV1;
typedef struct YR_ClientPlanV1 {
    uint32_t present, observer, logging; // independent groups, explicit zero disables
    int32_t radius, fade_in, fade_out; // 0..24 px, 0..60 ticks
    YR_PanelPlanV1 panel;
} YR_ClientPlanV1;
typedef struct YR_ObserverGroupV1 {
    int32_t hidden; // 0/1, cannot unhide ineligible objects
    char alias[128]; // terminated type ID, empty means own group
} YR_ObserverGroupV1;
// Kaleidoscope.HUD. One plan at scenario start/restore. Group lookup
// piggybacks on type binding only when the observer panel is enabled.
typedef struct YR_ClientHudV1 {
    KaleidoscopeHudV1 base;
    int32_t (__cdecl *client)(const YR_SidebarConfigV2*,YR_ClientPlanV1*,uint32_t);
    int32_t (__cdecl *group)(const YR_SidebarConfigV2*,const char*,YR_ObserverGroupV1*,uint32_t);
} YR_ClientHudV1;

typedef struct YR_SaveShotPlanV1 {
    int32_t enabled, width, preview; // 0/1, 96..640 px, 120..420 px
} YR_SaveShotPlanV1;
// Phobos.HUD. factory(NULL type) writes 0/1 to disable/enable. Per type,
// write the merged configured index (-1 default, 0..5), not a selection.
// factory_page still selects against the live four/six-page facts.
typedef struct YR_ClientFactoryV1 {
    PhobosHudRulesV1 base;
    int32_t (__cdecl *factory)(const YR_SidebarConfigV2*,const char* type,int32_t* value);
    int32_t (__cdecl *save_shot)(const YR_SidebarConfigV2*,YR_SaveShotPlanV1*,uint32_t);
} YR_ClientFactoryV1;

// Local presentation, optional tails on Kaleidoscope.HUD and Phobos.HUD.
// The client elects the provider at configure time. The renderer only receives
// geometry and returns a bounded layout. No renderer pointers cross the ABI.
typedef struct YR_PlatformClientV1 {
    YR_ClientHudV1 base;
    int32_t (__cdecl *external_menu)(const YR_SidebarConfigV2*);
} YR_PlatformClientV1;
typedef struct YR_MenuLayoutV1 {
    int32_t x,y,sub_x,sub_y,button,gap,row,width;
    uint32_t edge,panel,normal,highlight,text,accent; // 0xRRGGBB
    char icons[3][64]; // zero-terminated PCX names; empty uses text
} YR_MenuLayoutV1;
typedef struct YR_PlatformHudV1 {
    YR_ClientFactoryV1 base;
    // category -1 closed submenu, 0 sidebar, 1 protocols, 2 zoom.
    // grip_x < 0 when the grip is not visible. All dimensions in HUD pixels.
    int32_t (__cdecl *menu_layout)(int32_t width,int32_t height,int32_t grip_x,int32_t grip_y,
        int32_t category,YR_MenuLayoutV1* out,uint32_t bytes);
} YR_PlatformHudV1;
// yr.control.policy. Only TEST_ENABLED and TAKE_ENABLED are writable.
// Neither session permissions nor the decision itself are supplied here.
typedef struct YR_ControlOptionsV1 {
    YR_ControlPolicyV1 base;
    int32_t (__cdecl *options)(const YR_SidebarConfigV2*,uint32_t* flags);
} YR_ControlOptionsV1;
typedef struct YR_AlertPlanV1 {
    char voice[128]; // terminated EVA ID, empty explicitly disables
    int32_t interval; // nonnegative frames
} YR_AlertPlanV1;
// yr.engineer.rules. Local alert only, independent of capture eligibility.
typedef struct YR_EngineerAlertV1 {
    YR_EngineerRulesV1 base;
    int32_t (__cdecl *alert)(void*,const YR_SidebarConfigV2*,YR_EntryExistsV1,YR_AlertPlanV1*,uint32_t);
} YR_EngineerAlertV1;

// Optional local presentation service, ABI 1. Synchronous, game thread,
// read-only. Strings are borrowed for the call. Null callbacks decline.
// Never use a local decision for game logic or simulation state.
#define YR_CLIENT_PRESENTATION_SERVICE "yr.client.presentation"
enum { YR_INTEL_DEFAULT=0, YR_INTEL_TEXT=1, YR_INTEL_HIDE=2 };
typedef struct YR_ClientPresentationV1 {
    uint32_t struct_size;
    // Only after observer/spy authorization. DEFAULT tries a product first.
    // TEXT skips the product. HIDE suppresses both. No additional access.
    int32_t (__cdecl *intel)(int32_t observer,const char* building_type);
} YR_ClientPresentationV1;
enum {
    YR_WORK_EMP=1, YR_WORK_DISABLED=2, YR_WORK_SLAVES=4, YR_WORK_POWERED=8,
    YR_WORK_LOADED=16, YR_WORK_MOVING=32, YR_WORK_RETURNING=64, YR_WORK_USELESS=128,
    YR_WORK_LINKED=256, YR_WORK_BUILDING=512, YR_WORK_TEMPORAL=1024
};
typedef struct YR_ClientLayoutV1 {
    YR_ClientPresentationV1 base;
    // Own live candidates only. Raw mission, YR_WORK flags and legacy
    // classification. 0 idle, 1 working, any other answer keeps legacy.
    int32_t (__cdecl *working)(const char* type,int32_t mission,uint32_t flags,int32_t legacy);
    // First unrevealed row, 0..height. Invalid answers keep legacy wipe.
    int32_t (__cdecl *wipe)(int32_t from,int32_t to,int32_t progress,int32_t height);
    // Called for available pause art. Return 1 with a visible origin to
    // override the legacy position, otherwise leave it untouched.
    int32_t (__cdecl *pause_origin)(int32_t width,int32_t height,int32_t art_w,int32_t art_h,
                                    int32_t* x,int32_t* y);
} YR_ClientLayoutV1;
// Optional tail on the same service. Synchronous, read-only, local only.
// Return -1 or an out-of-range value to preserve legacy. Unused inputs 0.
enum {
    YR_UI_FRAME=1, // frame, fps, threshold. 0 draw / 1 skip ordinary low-FPS redraw
    YR_UI_WIDGET, // already sole selection, selectable. 0 legacy / 1 locate / 2 select only
    YR_UI_CLEAR, // cancelled mouse action, selection count. 0 retain / 1 clear
    YR_UI_FIRE_COLUMN, // column count. Zero-based hotkey column at layout time
    YR_UI_BAR_RGB, // 0 healthy, 1 yellow, 2 red. Return 0xRRGGBB
    YR_UI_SHIELD_TOP, // 0 iron curtain last / 1 shield last
    YR_UI_PROTOCOL_SOURCE, // both providers present. 0 companion first / 1 native Choices only
    YR_UI_NOTE_RGB, // lines, width. Return border and text 0xRRGGBB
    YR_UI_NOTE_INSET, // lines, width, available height. Bottom inset in pixels
    YR_UI_GROUP_ENTER, // candidate action. 0 keep action / 1 offer eligible enter
    YR_UI_EMPTY_ENTER, // no eligible passenger. 0 resume native click / 1 consume
    YR_UI_CHAT_OPEN, // eligible chat virtual key. 0 decline / 1 allow
    YR_UI_LOCK_HINT // type index, RTTI, missing prerequisite. 0 hide / 1 show lock explanation
};
typedef struct YR_ClientVisualsV1 {
    YR_ClientLayoutV1 base;
    int32_t (__cdecl *choose)(int32_t kind,int32_t a,int32_t b,int32_t c,int32_t legacy);
} YR_ClientVisualsV1;
#pragma pack(pop)
#ifdef __cplusplus
}
#endif
