// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>

class Surface;
template<class T> class TRect;

namespace YR::PerfHud {
// The speed slider stores 6 - speed. Uncapped play uses 60 as the HUD reference.
constexpr double SpeedTarget(int delay) { return 60.0 / (delay > 0 ? delay : 1); }

enum class Mode { Hidden, Basic, Lows, Hardware };
enum class Level { Normal, Warning, Critical, Unknown };

constexpr Mode Next(Mode mode) { return Mode((int(mode) + 1) % 4); }
constexpr int Rows(Mode mode) { return mode == Mode::Hardware ? 6 : mode == Mode::Lows ? 3 : mode == Mode::Basic ? 2 : 0; }
constexpr Level LoadLevel(double percent)
{
    return percent < 0 ? Level::Unknown : percent >= 95 ? Level::Critical :
        percent >= 80 ? Level::Warning : Level::Normal;
}
constexpr Level RateLevel(double rate, double target)
{
    return rate < 0 ? Level::Unknown : rate < target * 0.6 ? Level::Critical :
        rate < target * 0.9 ? Level::Warning : Level::Normal;
}

// The presenter also serves menus, the cursor timer and network waits.
// Accept the first successful submission inside a battlefield draw only.
struct Presentation {
    bool drawing{};
    std::int64_t stamp = -1;
    void Submitted(std::int64_t start, bool shown, bool battleRetry = false) noexcept {
        if ((drawing || battleRetry) && shown && stamp < 0) stamp = start;
    }
    std::int64_t Take() noexcept {
        const auto result = stamp;
        stamp = -1;
        return result;
    }
};
inline thread_local Presentation presentation;
struct BattleDraw {
    BattleDraw() { presentation.drawing = true; }
    ~BattleDraw() { presentation.drawing = false; }
};

struct Frames {
    // Microseconds, counting only active game frames, independent of menu presents.
    static constexpr unsigned Capacity = 1000;
    std::int64_t history[Capacity]{};
    std::int64_t last = -1, elapsed = 0, interval = 0;
    std::uint64_t count = 0;
    unsigned recent = 0;
    double fps = -1;
    bool Sample(std::int64_t now);
    double Average() const { return elapsed ? count * 1000000.0 / elapsed : -1; }
    double Low() const;
};

struct Load {
    double cpu = -1, memory = -1, gpu = -1;
    std::uint64_t workingSet = 0;
};
struct Counter {
    std::uint64_t busy = 0, total = 0;
    bool ready = false;
    double Update(std::uint64_t work, std::uint64_t time);
};
struct Line {
    wchar_t text[176]{};
    Level level = Level::Unknown;
    void Set(const wchar_t* name, double value, Level severity, bool percent = false);
};
struct Panel {
    Line lines[6];
    int rows = 0;
    TRect<int> Draw(Surface& destination, const TRect<int>& view, int bottomInset) const;
    void Format(Mode mode, double target, const Frames& frames);
    void UpdateLoad(const Load& load, const wchar_t* adapter = L"", bool useGPU = true);
private:
    mutable const void* face = nullptr;
    mutable int measured = 0, lineHeight = 0;
};
Mode Current();
void Cycle();
void Reset();
void Pause();
// Input-to-input interval for diagnostics, separate from the presentation history.
std::int64_t Tick(double target);
const Panel& Read();
} // namespace YR::PerfHud
