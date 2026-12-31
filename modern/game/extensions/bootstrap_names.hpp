// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "bootstrap.h"
#include <string_view>

namespace YR::Bootstrap {
struct FileSpec {
    const char* key;
    const char* original;
};
inline constexpr FileSpec Specs[] = {
    {"Settings", "RA2MD.INI"}, {"Rules", "RULESMD.INI"}, {"Art", "ARTMD.INI"},
    {"AI", "AIMD.INI"}, {"Battle", "BATTLEMD.INI"}, {"Mission", "MISSIONMD.INI"},
    {"Sound", "SOUNDMD.INI"}, {"Eva", "EVAMD.INI"}, {"Theme", "THEMEMD.INI"},
    {"UI", "UIMD.INI"}, {"Keyboard", "KEYBOARDMD.INI"}, {"CoopCamp", "COOPCAMPMD.INI"},
    {"MPModes", "MPMODESMD.INI"}, {"MapSel", "MAPSELMD.INI"}, {"RMG", "RMGMD.INI"},
    {"Movie", "MOVIEMD.INI"}, {"StringTable", "RA2MD.CSF"},
    {"Expand", "EXPANDMD%02d.MIX"}, {"MultiMix", "MULTIMD.MIX"}, {"ThemeMix", "THEMEMD.MIX"},
    {"Maps", "MAPSMD%02d.MIX"}, {"Movies", "MOVMD%02d.MIX"},
    // The following are installation archives. Override them explicitly only.
    {"LanguageMix", "LANGMD.MIX"}, {"GameMix", "RA2MD.MIX"}, {"CacheMix", "CACHEMD.MIX"},
    {"LocalMix", "LOCALMD.MIX"}, {"ConqMix", "CONQMD.MIX"}, {"GenerMix", "GENERMD.MIX"},
    {"IsoGenMix", "ISOGENMD.MIX"}, {"CameoMix", "CAMEOMD.MIX"}, {"LoadMix", "LOADMD.MIX"},
    {"AudioMix", "AUDIOMD.MIX"}, {"NeutralMix", "NTRLMD.MIX"}
};
static_assert(sizeof(Specs) / sizeof(*Specs) == YR_NAME_COUNT);

inline bool Numbered(int slot) {
    return slot == YR_NAME_EXPAND || slot == YR_NAME_MAPS || slot == YR_NAME_MOVIES;
}
inline bool Equal(std::string_view a, std::string_view b) {
    if (a.size() != b.size()) return false;
    const auto upper = [](char c) { return c >= 'a' && c <= 'z' ? c - 32 : int(c); };
    for (size_t i = 0; i < a.size(); ++i) if (upper(a[i]) != upper(b[i])) return false;
    return true;
}
inline bool MarkerChar(char c) {
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
        (c >= '0' && c <= '9') || c == '_' || c == '-';
}
inline bool ValidFile(int slot, std::string_view value) {
    if (value.empty()) return true;
    const std::string_view original = Specs[slot].original;
    if (value.size() <= 4 || value.size() >= 64 ||
        !Equal(value.substr(value.size()-4), original.substr(original.size()-4))) return false;
    auto stem = value.substr(0, value.size()-4);
    if (Numbered(slot)) {
        if (stem.size() <= 4 || stem.substr(stem.size()-4) != "%02d") return false;
        stem.remove_suffix(4);
    }
    if (stem.front() == '.' || stem.front() == ' ' || stem.back() == '.' || stem.back() == ' ') return false;
    for (char c : stem) if (!MarkerChar(c) && c != '.' && c != ' ') return false;
    auto device = stem.substr(0, stem.find('.'));
    while (!device.empty() && device.back() == ' ') device.remove_suffix(1);
    if (Equal(device,"CON") || Equal(device,"AUX") || Equal(device,"NUL") || Equal(device,"PRN") ||
        (device.size() == 4 && device[3] >= '0' && device[3] <= '9' &&
         (Equal(device.substr(0,3),"LPT") || Equal(device.substr(0,3),"COM")))) return false;
    return !Equal(value,"spawn.ini") && !Equal(value,"spawnmap.ini") && !Equal(value,"Rename.ini");
}
// Called only when a table is published. No unbounded reads of provider data.
inline bool Valid(const YR_BootstrapNamesV1& n) {
    if (n.struct_size < sizeof(n) || (n.flags & ~YR_NAMES_FALLBACK_MD)) return false;
    size_t len = 0;
    for (; len < 256 && n.window_title[len]; ++len) {
        auto c = n.window_title[len];
        if (c < 32 || (c >= 0xdc00 && c < 0xe000)) return false;
        if (c >= 0xd800 && c < 0xdc00) {
            if (++len >= 256 || n.window_title[len] < 0xdc00 || n.window_title[len] >= 0xe000) return false;
        }
    }
    if (len == 256) return false;
    for (len = 0; len < sizeof n.suffix && n.suffix[len]; ++len)
        if (!MarkerChar(n.suffix[len])) return false;
    if (len == sizeof n.suffix) return false;
    for (int i = 0; i < YR_NAME_COUNT; ++i) {
        const auto& file = n.files[i];
        for (len = 0; len < sizeof file && file[len]; ++len) {}
        if (len == sizeof file || !ValidFile(i, {file, len})) return false;
    }
    return true;
}
} // namespace YR::Bootstrap
