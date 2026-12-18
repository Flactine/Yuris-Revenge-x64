// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "game/frame_cost.h"

// Only the thread servicing events installs a sample. Mixer polls, streaming
// starts and other device users must not contribute to its timings.
namespace AudioEventCost {
enum Stage { Select, Enter, Stop, Buffer, Position, Prefill, BufferLock, AdpcmTransfer, Controls, Play,
	SampleOpen, SampleCache, SampleRead, Count };
struct Sample {
	long long ticks[Count];
	long long elapsed;
	unsigned batch, frame, requests, locks, starts, creates, imaStarts, prefillBytes;
};
inline thread_local Sample *current = nullptr;

struct Timer {
	Stage stage;
	long long start;
	explicit Timer(Stage s) : stage(s), start(current ? FrameCost::Now() : 0) {}
	void Next(Stage next) {
		if (!start) return;
		const auto end = FrameCost::Now();
		current->ticks[stage] += end - start;
		start = end;
		stage = next;
	}
	void Finish() {
		if (start) {
			current->ticks[stage] += FrameCost::Now() - start;
			start = 0;
		}
	}
	~Timer() { Finish(); }
};

// Also usable by an isolated timing harness that exits before audio shutdown.
void Flush();
}
