// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "extension.h"
class HouseClass;
class TechnoClass;
class SuperClass;

namespace GameExtensions {
int CreditStep(const HouseClass& player, int distance, int fallback);
void DrawSidebar(const HouseClass& player);
void RefreshHarvesters(const HouseClass& player);
bool HarvestingNow(const TechnoClass& t) noexcept;
void Placed(const HouseClass& owner, const TechnoClass& object);
void Forget(const TechnoClass& object);
void Removed(const HouseClass& owner, const TechnoClass& object);
const YR_SidebarLabelV2& HarvesterLabel();
bool ProgressEnabled(const HouseClass& player);
bool UpdateTabs(const HouseClass& player, YR_TabV2 (&tabs)[4], bool reset);
void TimersChanged();
bool PrepareTimers(const HouseClass& player);
int TimerIndex(int row);
const wchar_t* TimerText(int row, int left, int duration);
bool TimerPercentage(int row);
void ResetDisplay();
}
