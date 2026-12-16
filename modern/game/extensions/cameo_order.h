// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "extension.h"
class AbstractTypeClass;

namespace GameExtensions::CameoOrder {
bool Available();
bool Begin(const YR_SidebarConfigV2& config);
void Apply(const YR_SidebarConfigV2& config, const AbstractTypeClass& type);
void Clear();
int Priority(const AbstractTypeClass& left, const AbstractTypeClass& right, int country);
int Name(const AbstractTypeClass& left, const AbstractTypeClass& right);
}
