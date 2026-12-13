// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/ares_slot_colors.h"
#include "scheme.h"
#include <cwchar>

void Init_Color_Entries();
int __fastcall Combo_Color(int id);
bool __fastcall FUN_004E4580(int index);
wchar_t const * __fastcall FUN_004E42A0(int color);

namespace YR::Tests::SlotColors {
void Run(void (*check)(bool, const char *))
{
    auto &colors = AresUI::PlayerColors;
    const auto saved = colors;
    const auto owners = AresUI::LobbyColors;
    CCINIClass ui;
    ui.Put_Int("Colors", "Count", 99);
    ui.Put_String("Colors", "Slot1.DisplayColor", "17, 99, 255");
    ui.Put_String("Colors", "Slot2.DisplayColor", "256, 0, 0");
    ui.Put_String("Colors", "Slot16.ColorScheme", "colorcheck");
    ui.Put_String("Colors", "Slot16.Tooltip", "NOSTR:last color");
    ui.Put_String("Colors", "Observer.DisplayColor", "0,0,0");
    ui.Put_String("Colors", "Observer.ColorScheme", "SpectatorCheck");
    ui.Put_String("Colors", "Observer.Tooltip", "NOSTR:observer");
    colors.Read(ui);
    check(colors.Count == 16 && colors[0] == 0xff6311 && colors[1] == 0x1919ff &&
        !std::strcmp(colors.Slots[0].Scheme, "Gold"), "color count maximum, RGB bounds and partial overrides");
    check(colors[8] == 0xef5d94 && colors[13] == 0x808080 && colors[15] == 0xffffff &&
        colors[16] == 0, "extra color defaults and separate black observer preview");
    check(!std::wcscmp(FUN_004E42A0(15), L"last color") &&
        !std::wcscmp(FUN_004E42A0(16), L"observer") && !FUN_004E42A0(-1) && !FUN_004E42A0(17) &&
        !std::strcmp(colors.Tooltip(-2), "STT:PlayerColorRandom"), "color tooltip uses item ID and rejects invalid rows");
    Init_Color_Entries();
    AresUI::LobbyColors.Assign(0, 15);
    AresUI::LobbyColors.Assign(1, 15);
    check(Combo_Color(0x6a2) == 15 && Combo_Color(0x522) == -1 && FUN_004E4580(15),
        "two players cannot claim the last color simultaneously");
    AresUI::LobbyColors.Assign(0, 16);
    AresUI::LobbyColors.Assign(1, 15);
    check(Combo_Color(0x6a2) == -1 && Combo_Color(0x522) == 15 && !FUN_004E4580(-2),
        "observer and random choices do not consume playable slots");
    Init_Color_Entries();
    check(!FUN_004E4580(15) && FUN_004E4580(16), "lobby reset frees all player colors but excludes observer");
    const int first = ColorSchemes.Count();
    auto set = [](ColorScheme &s, const char *name, int levels) {
        s.Name = _strdup(name);
        s.IntensityLevels = levels;
    };
    {
        ColorScheme flat, gray, shaded, spectator;
        set(flat, "ColorCheck", 1);
        set(gray, "LightGrey", 53);
        set(shaded, "ColorCheck", 53);
        set(spectator, "SpectatorCheck", 53);
        check(Session.Color_Index_To_Scheme(15) == first + 2 &&
            Session.Color_Index_To_Scheme(14) == first + 1, "shaded scheme resolves by name even when the twin is not adjacent");
        check(Session.Color_Index_To_Scheme(-2) == first + 3 &&
            Session.Color_Index_To_Scheme(16) == first + 3, "session maps observer and loading placeholder consistently");
    }
    {
        ColorScheme shaded, gray, flat, spectator;
        set(shaded, "ColorCheck", 53);
        set(gray, "LightGrey", 53);
        set(flat, "ColorCheck", 1);
        set(spectator, "SpectatorCheck", 53);
        check(Session.Color_Index_To_Scheme(15) == first, "same-size rules rebuild invalidates the cached scheme index");
    }
    auto &choices = Session.Options.AISlots.Colors;
    int original[8];
    std::memcpy(original, choices, sizeof(original));
    for (int i = 0; i < 8; ++i) choices[i] = i;
    const auto rng = Scen ? Scen->RandomNumber : Random2Class{};
    check(Session.Random_Color() >= 8, "random selection can choose an extended slot when 0 through 7 are reserved");
    ui.Clear();
    ui.Put_Int("Colors", "Count", 2);
    colors.Read(ui);
    check(colors.Count == 8 && colors[8] == 0x606060 && colors[0] == 0x0de2dd &&
        Session.Random_Color() == 0, "count lower bound, menu reload and full lobby terminate safely");
    std::memcpy(choices, original, sizeof(original));
    if (Scen) Scen->RandomNumber = rng;
    colors = saved;
    AresUI::LobbyColors = owners;
}
}
