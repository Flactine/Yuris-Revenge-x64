// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "random.h"
#include <optional>

struct IStream;

namespace NativeSave {

// Persisted GameType values. The file reader runs independently of the lobby
// and can reject network records before any game objects have been touched.
inline constexpr int Campaign = 0;
inline constexpr int Skirmish = 5;
inline constexpr bool IsOffline(int gameType)
{
    return gameType == Campaign || gameType == Skirmish;
}

// This is a transient copy of the two existing save fields. Capturing the
// table by value never draws a number or constructs a new seeded generator.
struct RandomState {
    Random2Class generator;
    int seed;
};
RandomState CaptureRandom();
void RestoreRandom(const RandomState &state);

void BeginScenarioLoad(int gameType);
bool ReadScenario(IStream *stream, std::optional<RandomState> &saved);
// Validate after fixups but before the load batch transfers ownership.
// This callback must not change the graph or invalidate any registered slots.
bool ValidateScenarioRoots();
// Batch aborts leave caller-owned objects alone. The file loader also owns
// the world created by ReadScenario and must dispose of the remaining registries.
void DiscardScenarioReferences();
// Until ResolveChecked succeeds, the registries own disconnected records.
// After it succeeds the owning objects must go first. Any orphan left in
// the registries can then be destroyed exactly once.
enum class RestoreOwnership { Pending, Linked };
void DiscardUnownedRecords();
template<class Dispose>
void DiscardWorldRecords(RestoreOwnership ownership, Dispose dispose)
{
    if (ownership == RestoreOwnership::Pending) DiscardUnownedRecords();
    dispose();
    if (ownership == RestoreOwnership::Linked) DiscardUnownedRecords();
}
void DiscardScenarioRestore(RestoreOwnership ownership);
// Post_Load_Game invokes this once, after resolving and validating roots.
// Production state must exist while rules bind. Building roles (including
// supply stations and factory exclusions) need the completed rule tables.
// A caller with already-bound rules can omit the synchronous setup step.
void RebuildScenarioIndexes(void (*bindRules)() = nullptr);
struct LineSnapshot;
bool FinishScenarioLoad(const LineSnapshot&);

}
