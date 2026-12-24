// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>
struct YR_BLayerRecordV1;
namespace GameExtensions::LayerOrder {
uint64_t Watermark() noexcept;
void Clear() noexcept;
void FinishDeaths() noexcept;
void BeginRestore(uint64_t high) noexcept;
bool AcceptSerial(uint64_t serial) noexcept;
bool Restore(uint64_t high) noexcept;
int32_t __cdecl Read(int32_t ordinal,YR_BLayerRecordV1* out) noexcept;
}
