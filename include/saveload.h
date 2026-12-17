// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).
#pragma once

#include <stddef.h>
#include "win.h"

struct IStream;
class SaveVersionInfo;

int Load_Misc_Values(IStream * stream);
int Save_Misc_Values(IStream * stream);
bool Get_Savefile_Info(char const * name, SaveVersionInfo * info);
bool Load_Game(const char *file_name);
bool Save_Game(const char *file_name, wchar_t const * descr, bool bargraph=false);

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
struct ILockBytes;
// Internal same-process replay snapshots. Never read a path from a replay.
bool Save_Replay_Checkpoint(ILockBytes *memory);
bool Load_Replay_Checkpoint(ILockBytes *memory);
#endif

extern unsigned int ExpectedGameVersion;
