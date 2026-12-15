// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "../unicode_text.h"
#include <cstring>

namespace YR::PlayerName {
// Keep the full slot name separate from the narrow legacy packet field.
// A replacement by an older lobby invalidates the display copy by value.
struct Handle {
    const char* field{};
    char encoded[20]{};
    wchar_t display[20]{};

    void Set(char (&target)[20], const wchar_t* name)
    {
        wcsncpy_s(display, name ? name : L"", _TRUNCATE);
        const auto n = wcslen(display);
        if (n && IS_HIGH_SURROGATE(display[n-1])) display[n-1] = 0;
        auto bytes = Unicode::Utf8(display);
        size_t size = bytes.size();
        if (size >= sizeof encoded) {
            size = sizeof encoded - 1;
            while (size && (bytes[size] & 0xc0) == 0x80) --size;
        }
        memcpy(encoded, bytes.data(), size);
        encoded[size] = 0;
        strcpy_s(target, encoded);
        field = target;
    }
    bool Matches(const char* value) const
    {
        return field == value && value && !strcmp(encoded, value);
    }
};
inline Handle local;
}
