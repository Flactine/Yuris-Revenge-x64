// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "extensions/bootstrap_names.hpp"
#include <cstdio>
#include <cstring>
#include <initializer_list>

namespace YR::Files {
// This state is fixed for the process before any game INI/MIX is opened.
// It contains no extension-owned pointers. Normal file requests never pass
// through it: the engine selects a name only at the logical resource sites.
struct Startup {
    wchar_t title[256]{};
    char suffix[17]{};
    char profile[66] = ".\\RA2MD.INI";
    char names[YR_NAME_COUNT][64]{};
    bool fallback = true;

    bool Has(int slot) const { return names[slot][0] != 0; }
    bool AllowDefault(int slot) const { return !Has(slot) || fallback; }
    const char* Get(int slot) const { return Has(slot) ? names[slot] : Bootstrap::Specs[slot].original; }
    template<class Available>
    const char* Resolve(int slot, Available available) const {
        if (Has(slot) && fallback && !available(names[slot])) return Bootstrap::Specs[slot].original;
        return Get(slot);
    }
    bool Configure(const YR_BootstrapNamesV1& policy) {
        *this = {};
        if (!policy.struct_size) return true;
        if (!Bootstrap::Valid(policy)) return false;
        static_assert(sizeof(title) == sizeof(policy.window_title));
        std::memcpy(title, policy.window_title, sizeof(title));
        strcpy_s(suffix, policy.suffix);
        fallback = (policy.flags & YR_NAMES_FALLBACK_MD) != 0;
        // Expand only the documented slots, once. Validate the *result*
        // too: suffixes may produce a reserved name such as Rename.ini.
        for (int i = 0; i < YR_NAME_COUNT; ++i) {
            if (policy.files[i][0]) {
                strcpy_s(names[i], policy.files[i]);
            } else if (suffix[0] && i < YR_NAME_LANGUAGE_MIX) {
                const char* original = Bootstrap::Specs[i].original;
                const char* marker = std::strstr(original, "MD");
                if (!marker || sprintf_s(names[i], "%.*s%s%s", int(marker-original), original,
                        suffix, marker + 2) < 0 || !Bootstrap::ValidFile(i, names[i])) {
                    *this = {};
                    return false;
                }
            }
        }
        // Reject a profile or writable hotkey file aliasing another resource,
        // including the MD fallback. Do not let a settings save replace rules.
        for (int writable : {YR_NAME_SETTINGS, YR_NAME_KEYBOARD}) {
            for (int i = 0; i < YR_NAME_STRING_TABLE; ++i) {
                if (writable != i && (Bootstrap::Equal(Get(writable), Get(i)) ||
                    Bootstrap::Equal(Get(writable), Bootstrap::Specs[i].original))) {
                    *this = {};
                    return false;
                }
            }
        }
        sprintf_s(profile, ".\\%s", Get(YR_NAME_SETTINGS));
        return true;
    }
};
inline Startup startup;
inline const char* Settings() { return startup.Get(YR_NAME_SETTINGS); }
inline const char* Keyboard() { return startup.Get(YR_NAME_KEYBOARD); }

// The accepted suffix is exactly "%02d.MIX". Never pass a mod string as a
// format. '?' patterns are limited to the two decimal expansion digits.
inline void Series(char (&out)[64], const char* pattern, const char* number) {
    const auto length = std::strlen(pattern);
    sprintf_s(out, "%.*s%s.MIX", int(length)-8, pattern, number);
}
inline void Numbered(char (&out)[64], const char* pattern, unsigned index) {
    const char digits[] = {char('0' + index / 10), char('0' + index % 10), 0};
    Series(out, pattern, digits);
}

// Local installations use the disc-03 filename. A disc swap changes just
// those two digits, regardless of the length of the chosen archive prefix.
template<size_t N>
inline void DiscName(char (&out)[N], const char* local, int disc) {
    strcpy_s(out, local);
    if (disc < 0 || disc > 99) return;
    const size_t digit = std::strlen(out) - 6;
    out[digit] = char('0' + disc / 10);
    out[digit + 1] = char('0' + disc % 10);
}
} // namespace YR::Files
