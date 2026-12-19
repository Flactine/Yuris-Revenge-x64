// SPDX-License-Identifier: GPL-3.0-or-later
#include "performance_command.h"
#include "mainloop.h"
extern bool UserInputLocked;

namespace YR::Tests::PerfHud {
void Run(void (*check)(bool, const char *), HouseClass& owner)
{
    using namespace YR::PerfHud;
    Command command;
    check(!strcmp(command.Get_Unique_Name(), "FPSCounter") && KN_GRAVE == VK_OEM_3 &&
          command.ExtraTriggerCondition(KN_GRAVE) && !command.ExtraTriggerCondition(KN_GRAVE | KN_RLSE_BIT),
          "FPSCounter uses the unshifted grave key and ignores key release");
    Reset();
    check(Current() == Mode::Hidden && Read().rows == 0, "FPS panel starts hidden");
    const auto locked = UserInputLocked;
    // Keyboard_Process first routes chat and beacon input for the local player.
    auto* savedPlayer = PlayerPtr;
    const auto savedType = Session.Type;
    Session.Type = GAME_SKIRMISH;
    PlayerPtr = &owner;
    UserInputLocked = false;
    auto key = KN_GRAVE;
    Bind(&command, 0);
    check(!HotkeyCommands.Is_Present(key), "an explicit FPSCounter zero suppresses the default");
    Bind(&command);
    Command other;
    Bind(&other);
    check(HotkeyCommands[key] == &command, "the grave key is bound once without overwriting a prior command");
    Keyboard_Process(key);
    auto up = KeyNumType(KN_GRAVE | KN_RLSE_BIT);
    Keyboard_Process(up);
    HotkeyCommands.Remove_Index(key);
    UserInputLocked = locked;
    Session.Type = savedType;
    PlayerPtr = savedPlayer;
    Pause();
    check(Tick(60) == 0, "HUD resumes without charging a paused interval");
    check(Current() == Mode::Basic && Read().rows == 2, "first press shows current and average FPS");
    command.Execute(KN_GRAVE);
    Tick(60);
    check(Current() == Mode::Lows && Read().rows == 3 && Read().lines[2].level == Level::Unknown,
          "second press adds the warming 1% low");
    command.Execute(KN_GRAVE);
    Tick(60);
    check(Current() == Mode::Hardware && Read().rows == 6 && Read().lines[5].level == Level::Unknown,
          "third press adds hardware readings without assuming an idle GPU");
    command.Execute(KN_GRAVE);
    Tick(60);
    check(Current() == Mode::Hidden && !Read().rows, "fourth press clears all rows even with sampling pending");

    Frames f;
    f.Sample(0);
    for (int i = 1; i <= 99; ++i) f.Sample(i * 10000);
    check(f.Low() < 0 && f.fps < 0, "no fabricated rate before a full sample window");
    check(f.Sample(1000000) && f.fps == 100 && f.Average() == 100 && f.Low() == 100,
          "one hundred uniform ten millisecond intervals report 100 FPS");
    f.last = -1;
    f.Sample(60000000);
    f.Sample(60090000);
    for (int i = 1; i <= 99; ++i) f.Sample(60090000 + i * 10000);
    check(f.count == 200 && f.elapsed == 2080000 && f.Average() > 96 && f.Average() < 97 &&
          f.Low() == 20, "paused time is excluded and low FPS uses the mean duration of the slowest one percent");
    for (int i = 1; i <= 1000; ++i) f.Sample(61080000 + i * 10000);
    check(f.Low() == 100 && f.Average() < 100, "an old hitch leaves the rolling low but stays in the match average");
    check(RateLevel(27,30) == Level::Normal && RateLevel(26,30) == Level::Warning &&
          RateLevel(18,30) == Level::Warning && RateLevel(17,30) == Level::Critical &&
          RateLevel(30,60) == Level::Critical, "frame severity follows the configured target rate");
    Panel p;
    p.Format(Mode::Hardware, 60, f);
    p.UpdateLoad({79,80,95});
    check(p.lines[3].level == Level::Normal && p.lines[4].level == Level::Warning &&
          p.lines[5].level == Level::Critical && wcsstr(p.lines[5].text, L"%"),
          "CPU memory and GPU each get independent percentage and severity");
    p.UpdateLoad({2.5, 4.0, 7.5, 768ull * 1024 * 1024}, L"NVIDIA GeForce RTX 5060 Laptop GPU");
    check(wcslen(p.lines[3].text) > 12 && wcsstr(p.lines[4].text, L"768.0 MiB") &&
          wcsstr(p.lines[5].text, L"RTX 5060 Laptop GPU"), "CPU brand, process working set and active adapter fit the panel");
    p.UpdateLoad({0, 0, 0}, L"AMD Radeon(TM) 610M");
    check(wcsstr(p.lines[5].text, L"610M") && !wcsstr(p.lines[5].text, L"RTX") &&
          !wcsstr(p.lines[4].text, L"MiB"), "adapter replacement and missing working set remove previous readings");
    p.UpdateLoad({});
    check(p.lines[5].level == Level::Unknown && wcsstr(p.lines[5].text, L"--"),
          "unavailable hardware does not retain a stale reading");
    Counter c;
    check(c.Update(100,200) < 0 && c.Update(180,300) == 80 && c.Update(10,350) < 0 &&
          c.Update(15,350) < 0 && c.Update(140,450) == 100, "hardware deltas handle rebaselines and overshoot");
    Reset();
}
}
