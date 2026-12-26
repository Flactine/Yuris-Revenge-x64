// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "_command.h"
#include "_keyboar.h"
#include "command.h"
#include "globals.h"
#include "keyboard.h"
#include "msglist.h"
#include "session.h"
#include "vector.h"
#include "ares_csf.h"
#include "hotkey_settings.h"
#include "distribution.h"
#include "extensions/selection_visuals.h"
#include <string>
#include <unordered_set>

void FUN_00731AF0(void);
extern bool UserInputLocked;
namespace YR::Input {
namespace {
std::unordered_set<std::string> configured;
std::unordered_map<const CommandClass*,int> defaultBindings;
const CommandClass* attackMoveModifier{};
class SelectionVisualCommand final : public CommandClass {
    bool colors;
public:
    explicit SelectionVisualCommand(bool value) : colors(value) {}
    const char* Get_Unique_Name() const override {
        return colors ? "Unify techno color" : "Toggle Cameos";
    }
    const wchar_t* Get_Display_Name() const override {
        return colors ? AresCSF::CommandText("TXT_UNIFY_TECHNO_COLOR",L"Unify unit colors",L"\u7edf\u4e00\u5355\u4f4d\u989c\u8272") :
            AresCSF::CommandText("TXT_TOGGLE_CAMEOS",L"Toggle passenger icons",L"\u5207\u6362\u4e58\u5458\u56fe\u6807");
    }
    const wchar_t* Get_Category() const override {
        return AresCSF::CommandText("TXT_CONTROL",L"Control",L"\u63a7\u5236");
    }
    const wchar_t* Get_Description() const override { return Get_Display_Name(); }
    void Execute(int) const override { GameExtensions::SelectionVisuals::Toggle(colors); }
};

class DistributionCommand final : public CommandClass {
    int option;
public:
    explicit DistributionCommand(int value) : option(value) {}
    const char* Get_Unique_Name() const override {
        return option==0 ? "Distribution Mode Hold Down" :
            option==1 ? "Distribution Mode Spread" : "Distribution Mode Filter";
    }
    const wchar_t* Get_Display_Name() const override {
        return option==0 ? AresCSF::CommandText("TXT_DISTRIBUTION_HOLD",L"Distribute orders (hold)",L"分配模式（按住）") :
            option==1 ? AresCSF::CommandText("TXT_DISTRIBUTION_SPREAD",L"Cycle distribution radius",L"切换分配范围") :
            AresCSF::CommandText("TXT_DISTRIBUTION_FILTER",L"Cycle distribution filter",L"切换分配筛选条件");
    }
    const wchar_t* Get_Category() const override {
        return AresCSF::CommandText("TXT_CONTROL",L"Control",L"控制");
    }
    const wchar_t* Get_Description() const override { return Get_Display_Name(); }
    bool ExtraTriggerCondition(int key) const override {
        return option!=0 && CommandClass::ExtraTriggerCondition(key);
    }
    void Execute(int) const override {
        auto& d=GameExtensions::Distribution::mode;
        if (!d.enabled || Session.MultiplayerObserver) return;
        if (option==1 && d.changeSpread) d.spread=(d.spread+1)&3;
        if (option==2 && d.changeFilter) d.filter=(d.filter+1)&3;
    }
};
class AttackMoveCommand final : public CommandClass {
    const bool hold;
public:
    explicit AttackMoveCommand(bool held) : hold(held) {}
    const char* Get_Unique_Name() const override { return hold ? "AttackMoveModifier" : "AttackMove"; }
    const wchar_t* Get_Display_Name() const override {
        return hold ? AresCSF::CommandText("TXT_ATTACK_MOVE_HOLD_X64",L"Attack move (hold)",L"移动攻击（按住）") :
            AresCSF::CommandText("TXT_ATTACK_MOVE_X64",L"Attack move",L"移动攻击");
    }
    const wchar_t* Get_Category() const override {
        return AresCSF::CommandText("TXT_CONTROL",L"Control",L"控制");
    }
    const wchar_t* Get_Description() const override {
        return hold ? AresCSF::CommandText("TXT_ATTACK_MOVE_HOLD_X64_DESC",
            L"Hold this key or modifier combination while clicking a destination to attack move.",
            L"按住此键或修饰键组合，点击目标位置执行移动攻击。默认 Ctrl+Shift；设为未绑定可关闭此操作。") :
            AresCSF::CommandText("TXT_ATTACK_MOVE_X64_DESC",
            L"Press once, then click a destination to attack move. Right-click cancels targeting.",
            L"按一下后，点击目标位置执行移动攻击；右键取消目标选择。可与按住式移动攻击分别设置。");
    }
    bool ExtraTriggerCondition(int key) const override {
        return !hold && CommandClass::ExtraTriggerCondition(key);
    }
    void Execute(int) const override { if (!hold) FUN_00731AF0(); }
};
}
void Register_Hotkey_Commands()
{
    configured.clear();
    defaultBindings.clear();
    auto* distribution=new DistributionCommand(0);
    GameExtensions::Distribution::holdCommand=distribution;
    AllCommands.Add(distribution);
    AllCommands.Add(new DistributionCommand(1));
    AllCommands.Add(new DistributionCommand(2));
    AllCommands.Add(new SelectionVisualCommand(false));
    AllCommands.Add(new SelectionVisualCommand(true));
    AllCommands.Add(new AttackMoveCommand(false));
    attackMoveModifier=new AttackMoveCommand(true);
    AllCommands.Add(attackMoveModifier);
    defaultBindings.emplace(attackMoveModifier,WWKEY_CTRL_BIT|WWKEY_SHIFT_BIT);
}
void Clear_Configured_Hotkeys() { configured.clear(); }
void Clear_Hotkey_State() { configured.clear(); defaultBindings.clear(); attackMoveModifier=nullptr; GameExtensions::Distribution::holdCommand=nullptr; HotkeyCommands.Clear(); }
void Mark_Configured_Hotkey(const CommandClass* command) { configured.emplace(command->Get_Unique_Name()); }
bool Was_Hotkey_Configured(const CommandClass* command) { return configured.contains(command->Get_Unique_Name()); }
void Set_Default_Hotkey(const CommandClass* command,int key) { defaultBindings[command]=key; }
int Default_Hotkey(const CommandClass* command) {
    const auto found=defaultBindings.find(command);
    return found==defaultBindings.end() ? 0 : found->second;
}
const CommandClass* Attack_Move_Modifier() { return attackMoveModifier; }
bool Attack_Move_Held() { return Binding_Held(attackMoveModifier); }
bool Binding_Held(const CommandClass* command)
{
    if (!command || !Keyboard || !GameInFocus || UserInputLocked || Session.Messages.Is_Edit()) return false;
    const int key=HotkeyCommands.Key(command);
    if (!key || (key & ~0x7ff)) return false;
    if ((key & WWKEY_SHIFT_BIT) && !Keyboard->Down(KeyNumType(VK_SHIFT))) return false;
    if ((key & WWKEY_CTRL_BIT) && !Keyboard->Down(KeyNumType(VK_CONTROL))) return false;
    if ((key & WWKEY_ALT_BIT) && !Keyboard->Down(KeyNumType(VK_MENU))) return false;
    return !(key & 0xff) || Keyboard->Down(KeyNumType(key & 0xff));
}
}
