// SPDX-License-Identifier: GPL-3.0-or-later
// Ares 3.0p1 ui-features/customizabledropdowncolors.
#pragma once
#include "ares_ui_colors.h"
#include <cstdio>
#include <cstring>
#include <vector>

class CCINIClass;

namespace AresUI {
constexpr unsigned MenuRGB(unsigned red, unsigned green, unsigned blue)
{
    return red | (green << 8) | (blue << 16);
}

struct SlotColors {
    static constexpr int LegacyLimit = 16;
    int Count = 8;
    struct Entry {
        unsigned Display;
        char Scheme[128];
        char Tooltip[128];
        int SchemeIndex = -1;
        unsigned Revision = 0;
    };
    std::vector<Entry> Slots = {
        { MenuRGB(221,226,13), "Gold", "STT:PlayerColorGold" },
        { MenuRGB(255,25,25), "DarkRed", "STT:PlayerColorRed" },
        { MenuRGB(42,116,226), "DarkBlue", "STT:PlayerColorBlue" },
        { MenuRGB(62,209,46), "DarkGreen", "STT:PlayerColorGreen" },
        { MenuRGB(255,160,25), "Orange", "STT:PlayerColorOrange" },
        { MenuRGB(50,215,230), "DarkSky", "STT:PlayerColorSkyBlue" },
        { MenuRGB(149,40,189), "Purple", "STT:PlayerColorPurple" },
        { MenuRGB(255,154,235), "Magenta", "STT:PlayerColorPink" },
        { MenuRGB(148,93,239), "NeonBlue", "STT:PlayerColorLilac" },
        { MenuRGB(115,255,231), "LightBlue", "STT:PlayerColorLightBlue" },
        { MenuRGB(255,239,99), "Yellow", "STT:PlayerColorLime" },
        { MenuRGB(8,195,90), "Green", "STT:PlayerColorTeal" },
        { MenuRGB(189,85,0), "Red", "STT:PlayerColorBrown" },
        { MenuRGB(128,128,128), "Grey", "STT:PlayerColorCharcoal" },
        { MenuRGB(255,255,255), "LightGrey", "NOSTR:" },
        { MenuRGB(255,255,255), "LightGrey", "NOSTR:" }
    };
    Entry Observer { MenuRGB(96,96,96), "LightGrey", "STT:PlayerColorObserver" };

    bool Valid(int id) const { return unsigned(id) < unsigned(Count); }
    unsigned operator[](int id) const { return Valid(id) ? Slots[id].Display : Observer.Display; }

    char const *Tooltip(int id) const
    {
        if (id == -2) return "STT:PlayerColorRandom";
        if (id == Count) return Observer.Tooltip;
        return Valid(id) ? Slots[id].Tooltip : nullptr;
    }

    template<class Ini>
    void Read(Ini const& ini)
    {
        *this = SlotColors{};
        if (!ini.Is_Present("Colors")) return;
        const int n = ini.Get_Int("Colors", "Count", 8);
        Count = n < 8 ? 8 : n > LegacyLimit ? LegacyLimit : n;
        ReadOverrides(ini);
    }

    template<class Ini>
    void ReadOverrides(Ini const& ini)
    {
        // Copy out of the short-lived front-end INI. No INI/CSF pointers retained.
        auto read = [&](Entry& entry, char const *prefix) {
            char key[48];
            std::snprintf(key, sizeof(key), "%s.DisplayColor", prefix);
            if (auto *item = ini.Find_Entry("Colors", key))
                entry.Display = ControlColors::Parse(item->Value, entry.Display);
            auto text = [&](char const *field, auto& output) {
                std::snprintf(key, sizeof(key), "%s.%s", prefix, field);
                char value[sizeof(output) + 1];
                int length = ini.Get_String("Colors", key, "", value, sizeof(value));
                if (length > 0 && size_t(length) < sizeof(output))
                    std::memcpy(output, value, size_t(length) + 1);
            };
            text("ColorScheme", entry.Scheme);
            text("Tooltip", entry.Tooltip);
        };
        for (int i = 0; i < Count; ++i) {
            char name[32];
            std::snprintf(name, sizeof(name), "Slot%d", i + 1);
            read(Slots[i], name);
        }
        read(Observer, "Observer");
    }
};

inline SlotColors PlayerColors;
// Rule loads can replace all schemes without changing the final count.
inline unsigned SchemeRevision = 1;

// Zero denotes a free slot. The player and color IDs in the two indices are
// stored plus one so releasing a color never requires searching other combos.
struct ColorSelection {
    int ByPlayer[8] = {};
    std::vector<int> ByColor;

    int Selected(int player) const { return unsigned(player) < 8 ? ByPlayer[player] - 1 : -1; }
    bool Taken(int color) const { return PlayerColors.Valid(color) && size_t(color)<ByColor.size() && ByColor[color] != 0; }

    void Assign(int player, int color)
    {
        if (unsigned(player) >= 8) return;
        if (ByColor.size()!=size_t(PlayerColors.Count)) {
            ByColor.assign(PlayerColors.Count,0);
            for (auto& slot : ByPlayer) slot=0;
        }
        if (ByPlayer[player]) ByColor[ByPlayer[player] - 1] = 0;
        ByPlayer[player] = 0;
        if (PlayerColors.Valid(color) && !Taken(color)) {
            ByPlayer[player] = color + 1;
            ByColor[color] = player + 1;
        }
    }
};

inline ColorSelection LobbyColors;
void ConfigurePlayerColors(const CCINIClass& ui, const CCINIClass* rules);
}
