// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
class TActionClass;
class TriggerClass;
class TechnoClass;
class TechnoTypeClass;

namespace GameExtensions::DropCrate {
bool Available();
int Parse(const char* name);
int Default(const TechnoTypeClass* type) noexcept;
int Selected(const TechnoClass& object);
void Execute(const TActionClass& action, TriggerClass* trigger);
void OnDeath(const TechnoClass& object);
}
