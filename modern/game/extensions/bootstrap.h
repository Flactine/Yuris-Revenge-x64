// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "extension.h"

// A startup-only provider exports YR_Extension_Bootstrap with the signature
// of YR_ExtensionQuery, and the usual YR_Extension_Services. It runs after
// selection of the game directory, before reading the player profile. The
// isolated group disconnects and unloads before normal extensions start.
#define YR_BOOTSTRAP_QUERY_EXPORT "YR_Extension_Bootstrap"
#define YR_BOOTSTRAP_NAMES_SERVICE "yr.bootstrap.names"
#define YR_BOOTSTRAP_NAMES_ABI 1u
#define YR_NAMES_FALLBACK_MD 1u

enum YR_NameSlot {
    YR_NAME_SETTINGS, YR_NAME_RULES, YR_NAME_ART, YR_NAME_AI, YR_NAME_BATTLE,
    YR_NAME_MISSION, YR_NAME_SOUND, YR_NAME_EVA, YR_NAME_THEME, YR_NAME_UI,
    YR_NAME_KEYBOARD, YR_NAME_COOP_CAMP, YR_NAME_MP_MODES, YR_NAME_MAP_SEL,
    YR_NAME_RMG, YR_NAME_MOVIE, YR_NAME_STRING_TABLE, YR_NAME_EXPAND, YR_NAME_MULTI_MIX,
    YR_NAME_THEME_MIX, YR_NAME_MAPS, YR_NAME_MOVIES,
    YR_NAME_LANGUAGE_MIX, YR_NAME_GAME_MIX, YR_NAME_CACHE_MIX, YR_NAME_LOCAL_MIX,
    YR_NAME_CONQ_MIX, YR_NAME_GENER_MIX, YR_NAME_ISOGEN_MIX, YR_NAME_CAMEO_MIX,
    YR_NAME_LOAD_MIX, YR_NAME_AUDIO_MIX, YR_NAME_NEUTRAL_MIX, YR_NAME_COUNT
};

// Publish the table as immutable data. The host checks the entire prefix,
// copies it synchronously, and retains no module pointers. Empty fields
// inherit the default. File overrides are ASCII basenames. Numbered archive
// templates contain one literal %02d, never an arbitrary printf format.
#pragma pack(push, 8)
typedef struct YR_BootstrapNamesV1 {
    uint32_t struct_size;
    uint32_t flags;
    uint16_t window_title[256]; // UTF-16, NUL terminated
    char suffix[17];           // replaces the expansion marker, up to 16 bytes
    char files[YR_NAME_COUNT][64];
} YR_BootstrapNamesV1;
#pragma pack(pop)
