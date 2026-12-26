// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>
class FootClass;
namespace GameExtensions::AIField::Diagnostics {
void Configure(bool system,bool garrison);
void Clear();
void Record(const FootClass*,int stage,int reason,int target,uint64_t task=0) noexcept;
void Flush();
}
