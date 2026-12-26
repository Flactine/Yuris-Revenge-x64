// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
class CommandClass;
namespace YR::Input {
void Register_Hotkey_Commands();
void Clear_Hotkey_State();
void Clear_Configured_Hotkeys();
void Mark_Configured_Hotkey(const CommandClass* command);
bool Was_Hotkey_Configured(const CommandClass* command);
void Set_Default_Hotkey(const CommandClass* command,int key);
int Default_Hotkey(const CommandClass* command);
const CommandClass* Attack_Move_Modifier();
bool Attack_Move_Held();
bool Binding_Held(const CommandClass*);
}
