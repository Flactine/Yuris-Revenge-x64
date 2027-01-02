// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
namespace GameExtensions::LooseAssets {
// Only configured on the game thread. Neither file workers nor the file
// library cache an extension address. The resolver itself lives in the host.
// A positive size takes precedence over loose files, a negative size does not.
using ArchiveResolver=int(*)(const char*,void*,int) noexcept;
inline thread_local ArchiveResolver resolve{};
bool CanPreload() noexcept;
void Preload(const char* const* names,unsigned count) noexcept;
}
