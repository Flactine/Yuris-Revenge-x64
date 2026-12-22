// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <chrono>
namespace PathBench::Traffic {
inline bool active=false, original=false, prior=false;
inline unsigned plans=0, retries=0, blocks=0, waits=0;
inline long long logicNs=0;
struct Timer {
    std::chrono::steady_clock::time_point start;
    Timer() { if (active) start=std::chrono::steady_clock::now(); }
    ~Timer() {
        if (active) logicNs=std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::steady_clock::now()-start).count();
    }
};
}
