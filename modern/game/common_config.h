// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/common_scenario.h"
#include "ccini.h"
#include "typelist.h"
#include <cerrno>
#include <climits>
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace YR::Common::Config {
// Borrow the current layer only. A key can be bound before declarations,
// then resolved after Do_*Types. Never retain an INI entry or a type ID.
struct Key {
    CCINIClass const &ini;
    char const *section;
    char const *name;

    char const *Text() const {
        if (!Detail::OnThread()) return nullptr;
        auto entry = ini.Find_Entry(section, name);
        return entry ? (entry->Value ? entry->Value : "") : nullptr;
    }
    bool Boolean(bool fallback) const {
        return Detail::OnThread() ? ini.Get_Bool(section, name, fallback) : fallback;
    }

    static char const *Skip(char const *p) { return p + std::strspn(p, " \t"); }
    int Integer(int fallback, int low = INT_MIN, int high = INT_MAX) const {
        auto p = Text();
        if (!p || !*(p = Skip(p))) return fallback;
        char *end;
        const bool dollar = *p == '$';
        if (dollar) ++p;
        errno = 0;
        long value = std::strtol(p, &end, dollar ? 16 : 10);
        if (!dollar && *end && std::strchr("abcdefABCDEFhH", *end)) {
            errno = 0;
            value = std::strtol(p, &end, 16);
            if (end == p || (*end != 'h' && *end != 'H')) return fallback;
            ++end;
        }
        return end == p || *Skip(end) || errno == ERANGE || value < low || value > high ? fallback : int(value);
    }
    int Frames(int fallback) const { return Integer(fallback); } // negative disables TogglePower
    double Ratio(double fallback) const {
        auto p = Text();
        if (!p) return fallback;
        char *end;
        errno = 0;
        float value = std::strtof(p, &end); // CCINI uses single precision before % scaling
        if (end == p || errno == ERANGE || !std::isfinite(value)) return fallback;
        auto suffix = Skip(end);
        if (*suffix == '%' && !*Skip(suffix + 1)) return value / 100.0;
        return *suffix ? fallback : value;
    }
    int Distance(int fallback) const {
        const double cells = Ratio(-1);
        const double units = cells * CELL_LEPTON_W;
        return cells == -1 || units < INT_MIN || units > INT_MAX ? fallback : int(units);
    }
    template<class Enum>
    Enum Enumeration(Enum fallback, Enum invalid, Enum (*parse)(char const *)) const {
        if (!Detail::OnThread()) return fallback;
        char value[64];
        if (!ini.Get_String(section, name, "", value, sizeof(value))) return fallback;
        const auto result = parse(value);
        return result == invalid ? fallback : result;
    }
    template<class T>
    bool Existing(DynamicVectorClass<T *> const &types, T *&out) const {
        if (!Detail::OnThread()) return false;
        char value[128];
        if (!ini.Get_String(section, name, "", value, sizeof(value))) return false;
        const int id = T::From_Name(value);
        out = id >= 0 && id < types.Count() ? types[id] : nullptr;
        return true;
    }
    template<class T>
    T const *Register(T const *fallback) const {
        if (!Detail::CanWriteDirectly()) return fallback;
        char value[128];
        return ini.Get_String(section, name, "", value, sizeof(value)) ? T::Find_Or_Make(value) : fallback;
    }
    // Read at most three difficulty slots per layer. A short list replaces
    // the old list. A hole inherits the previous layer's effective value
    // at that difficulty, including AI_Rule_Value's last-entry fallback.
    bool Difficulties(TypeList<int> &values) const {
        if (!Detail::CanWriteDirectly()) return false;
        auto p = Text();
        if (!p || !*(p = Skip(p))) return false;
        int slots[3], count = 0;
        for (;;) {
            if (*p == ',') {
                const int previous = values.Count();
                if (!previous) return false;
                slots[count] = values[count < previous ? count : previous - 1];
            } else {
                char *end;
                errno = 0;
                const long value = std::strtol(p, &end, 10);
                if (p == end || errno == ERANGE) return false;
                slots[count] = int(value);
                p = Skip(end);
            }
            ++count;
            if (!*p) break;
            if (*p != ',' || count == 3) return false;
            p = Skip(p + 1);
            if (!*p) break;
        }
        if (values.Length() < count && !values.Resize(count)) return false;
        values.Reset_Active();
        for (int i = 0; i < count; ++i) values.Add(slots[i]);
        return true;
    }
};
} // namespace YR::Common::Config
