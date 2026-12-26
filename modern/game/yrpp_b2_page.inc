// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/extensions/yrpp_b2_ui.inc"
#include "game/extensions/extension.h"
#include <cstring>
#include <vector>
#include <string>

namespace GameExtensions::Battle::LocalUI {
struct LoadingNote {
    char key[32]{};
    int width{}, lines{};
    std::vector<std::string> next;
};
// Only the game thread can stage a note, during this synchronous request.
inline thread_local LoadingNote* activeNote = nullptr;
inline int32_t __cdecl StageNote(const char* key, int32_t width, int32_t lines) noexcept {
    if (!activeNote || !key || !*key || width < 32 || width > 8192 ||
        (lines != 1 && lines != 2) || !std::strncmp(key,"NOSTR:",6)) return 0;
    const auto length = strnlen(key,sizeof(activeNote->key));
    if (length == sizeof(activeNote->key)) return 0;
    if (activeNote->lines) {
        if (activeNote->lines!=lines || activeNote->width!=width || activeNote->next.size()>=3071) return 0;
        try { activeNote->next.emplace_back(key,length);return 1; } catch (...) { return 0; }
    }
    std::memcpy(activeNote->key,key,length+1);
    activeNote->width = width;
    activeNote->lines = lines;
    return 1;
}
inline LoadingNote RequestNote(const YR_SidebarConfigV2& config, const char* country,
                               bool observer, bool campaign, int width, int height) noexcept {
    LoadingNote note;
    if (activeNote || !Enabled(YR_B_UI_OPTION) || width < 32 || height < 36) return note;
    auto e = Event(YR_B_UI_OPTION);
    e.kind = YR_B_UI_LOADING_NOTE;
    e.position = {width,height,1}; // Multi-note staging, unchanged callback signature.
    e.data.page = {&config,country,observer,campaign,StageNote};
    activeNote = &note;
    Reduce(e);
    activeNote = nullptr;
    return note;
}
inline bool ShowRoutes(bool offline, bool replay) noexcept {
    return offline && !replay && Flag(YR_B_UI_PLAN_PATHS);
}
inline int CenterOffset(int extent,int inset,int art) noexcept {
    return (extent-inset-art)/2;
}
inline bool ClearStart(bool valid, bool hideEmpty, bool occupied) noexcept {
    return valid && (!hideEmpty || occupied);
}
}
