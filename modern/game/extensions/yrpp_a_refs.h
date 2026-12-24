// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_a_refs_api.h"
class ObjectClass;
namespace GameExtensions::References {
const YR_ReferencesV1* Service() noexcept;
int32_t Find(uint32_t,int32_t,YR_ObjectRefV1*) noexcept;
const ObjectClass* Resolve(const YR_ObjectRefV1&) noexcept;
int32_t __cdecl CopyType(YR_WorldTypeV1,char*,uint32_t) noexcept;
int32_t __cdecl Catalog(int32_t,int32_t,char*,uint32_t) noexcept;
void Connecting(bool) noexcept;
void Reset(bool disconnect=false) noexcept;
void Saving(bool) noexcept;
void Restoring(bool) noexcept;
}
