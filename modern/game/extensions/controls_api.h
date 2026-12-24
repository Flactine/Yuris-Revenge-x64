// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>
#include <stddef.h>

#define YR_CONTROLS_SERVICE "yr.ui.controls"

// Local HUD only. Never change simulation state from input callbacks.
// Game thread only, from connect to disconnect. Each extension must use
// its own context. Handles expire on close, HUD reset or disconnect.
// Callbacks are synchronous and may close their tree. No recursive dispatch.
// All input records/strings are borrowed only during the call and copied.
// A zero result means rejection. create returns the new nonzero handle.
#pragma pack(push, 8)
typedef uint64_t YR_Control;
enum YR_ControlKind {
    YR_UI_PANEL=1, YR_UI_DIALOG, YR_UI_BUTTON, YR_UI_ICON_BUTTON,
    YR_UI_CHECKBOX, YR_UI_LABEL, YR_UI_STRIP, YR_UI_LIST, YR_UI_PAGES
};
enum YR_ControlModal { YR_UI_PASS, YR_UI_AREA, YR_UI_TACTICAL, YR_UI_SCREEN };
enum YR_ControlAnchor {
    YR_UI_ORIGIN, YR_UI_CENTER, YR_UI_LEFT, YR_UI_RIGHT, YR_UI_TOP, YR_UI_TOP_LEFT,
    YR_UI_TOP_RIGHT, YR_UI_BOTTOM, YR_UI_BOTTOM_LEFT, YR_UI_BOTTOM_RIGHT
};
enum YR_ControlEvent { YR_UI_CLICK, YR_UI_RIGHT_CLICK, YR_UI_TOGGLE, YR_UI_CLOSE };
enum YR_ControlLayout { YR_UI_FREE, YR_UI_ROW, YR_UI_COLUMN, YR_UI_GRID };
enum YR_ControlMask {
    YR_UI_POS=1, YR_UI_SIZE=2, YR_UI_ANCHOR=4, YR_UI_VISIBLE=8, YR_UI_ENABLED=16,
    YR_UI_BORDER=32, YR_UI_COLORS=64
};
typedef struct YR_ControlDescV1 {
    uint32_t struct_size, kind;
    int32_t x, y, width, height; // relative pixels, initially visible and enabled
    const wchar_t* text; // UTF-16, up to 1024 code units per string
} YR_ControlDescV1;

typedef struct YR_ControlViewV1 {
    uint32_t struct_size, mask;
    int32_t x, y, width, height;
    uint32_t anchor, visible, enabled, border, hover_border, border_rgb;
    uint32_t normal_rgb, hover_rgb, disabled_rgb, text_rgb, opacity; // RRGGBB and 0..100
} YR_ControlViewV1;

typedef struct YR_ControlTextV1 {
    uint32_t struct_size, delegate_tip, tip_width; // 0 keeps explicit line breaks only
    const wchar_t *text, *tip_title, *tip;
} YR_ControlTextV1;

typedef struct YR_ControlSkinV1 {
    uint32_t struct_size, frame, anchor;
    int32_t x, y;
    const char *file, *palette; // SHP or PCX basename, optional PAL for SHP. Empty clears.
} YR_ControlSkinV1;

typedef struct YR_ControlLayoutV1 {
    uint32_t struct_size, mode, columns, rows; // pages use grid, columns*rows per page
    int32_t width, height, gap_x, gap_y;
    const int32_t* widths; // optional list column widths, exactly columns entries (1..32)
} YR_ControlLayoutV1;

typedef void (__cdecl *YR_ControlEventV1)(void*, YR_Control, uint32_t event, int32_t checked);
typedef struct YR_ControlsV1 {
    uint32_t struct_size;
    void* context;
    uint64_t (__cdecl *create)(void*, const YR_ControlDescV1*);
    int32_t (__cdecl *open)(void*, YR_Control, uint32_t modal);
    int32_t (__cdecl *close)(void*, YR_Control); // 0 closes all owned controls, including detached
    int32_t (__cdecl *set_parent)(void*, YR_Control child, YR_Control parent); // 0 detaches
    int32_t (__cdecl *set_view)(void*, YR_Control, const YR_ControlViewV1*);
    int32_t (__cdecl *set_text)(void*, YR_Control, const YR_ControlTextV1*);
    int32_t (__cdecl *set_skin)(void*, YR_Control, const YR_ControlSkinV1*);
    int32_t (__cdecl *bind_input)(void*, YR_Control, uint32_t event, uint32_t vk,
                                 YR_ControlEventV1 callback, void* user); // null unbinds
    int32_t (__cdecl *activate)(void*, YR_Control, uint32_t right);
    int32_t (__cdecl *set_checked)(void*, YR_Control, uint32_t checked);
    int32_t (__cdecl *layout)(void*, YR_Control, const YR_ControlLayoutV1*);
    int32_t (__cdecl *select_page)(void*, YR_Control, int32_t index, uint32_t relative);
    int32_t (__cdecl *page_info)(void*, YR_Control, int32_t* index, int32_t* count); // zero-based
    int32_t (__cdecl *refresh)(void*, YR_Control);
} YR_ControlsV1;
#pragma pack(pop)
