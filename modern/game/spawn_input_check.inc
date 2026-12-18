// SPDX-License-Identifier: GPL-3.0-or-later
#include "_keyboar.h"
#include "mainloop.h"
#include "queue.h"

extern bool UserInputLocked;

namespace YR::Tests::SpawnerInput {
inline void Run(void (*check)(bool, const char*), HouseClass& owner)
{
    const auto previousDialog = SpecialDialog;
    const auto previousGame = Session.Type;
    auto* previousPlayer = PlayerPtr;
    auto* previousKeyboard = Keyboard;
    const bool previousLock = UserInputLocked;
    KeyboardClass keys;
    Keyboard = &keys;
    PlayerPtr = &owner;
    Session.Type = GAME_NORMAL;
    SpecialDialog = SDLG_NONE;
    UserInputLocked = true;
    auto pop = [&] { return keys.Has_Queued_Input() ? keys.Get() : KN_NONE; };
    keys.Message_Handler(nullptr, WM_KEYDOWN, VK_LEFT, 0);
    keys.Message_Handler(nullptr, WM_KEYUP, VK_LEFT, 0);
    check(!keys.Has_Queued_Input(), "locked game still rejects movement keys");
    keys.Message_Handler(nullptr, WM_KEYDOWN, VK_TAB, 0);
    keys.Message_Handler(nullptr, WM_KEYDOWN, VK_TAB, 1L << 30);
    keys.Message_Handler(nullptr, WM_KEYUP, VK_TAB, 0);
    auto tab = pop();
    check((tab & 0xff) == VK_TAB && !(tab & KN_RLSE_BIT) && !keys.Has_Queued_Input(),
        "locked Tab queues a single press without repeat or release");
    Keyboard_Process(tab);
    check(SpecialDialog == 9, "locked campaign Tab opens the briefing");

    SpecialDialog = SDLG_NONE;
    keys.Message_Handler(nullptr, WM_KEYDOWN, VK_ESCAPE, 0);
    keys.Message_Handler(nullptr, WM_KEYUP, VK_ESCAPE, 0);
    auto down = pop(), up = pop();
    check((down & 0xff) == VK_ESCAPE && !(down & KN_RLSE_BIT) &&
        (up & (0xff | KN_RLSE_BIT)) == (VK_ESCAPE | KN_RLSE_BIT),
        "locked movies retain both Escape events");
    const int before = OutList.Count;
    Keyboard_Process(up);
    check(OutList.Count == before && SpecialDialog == SDLG_NONE,
        "locked Escape release does not queue game options");
    Keyboard_Process(down);
    check(OutList.Count == before + 1 && OutList.First().Type == EventClass::OPTIONS,
        "locked Escape press still queues game options");
    OutList.Init();

    UserInputLocked = false;
    tab = KN_TAB;
    Keyboard_Process(tab);
    check(SpecialDialog == 9, "campaign Tab also opens the briefing when unlocked");
    Session.Type = GAME_SKIRMISH;
    SpecialDialog = SDLG_NONE;
    tab = KN_TAB;
    Keyboard_Process(tab);
    check(SpecialDialog == SDLG_SPECIAL, "skirmish Tab retains the player panel");
    SpecialDialog = SDLG_NONE;
    auto release = KeyNumType(KN_TAB | KN_RLSE_BIT);
    Keyboard_Process(release);
    check(SpecialDialog == SDLG_NONE, "Tab release does not reopen a closed panel");
    UserInputLocked = previousLock;
    Keyboard = previousKeyboard;
    PlayerPtr = previousPlayer;
    SpecialDialog = previousDialog;
    Session.Type = previousGame;
}
}
