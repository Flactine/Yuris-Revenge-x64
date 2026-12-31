// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#if defined(YR_X64_DX11)
namespace YR::Display {
// Normal order is screen -> tactical pass -> objects. Starting another
// screen, a peer pass or a second object walk opens a private nested view.
// Only the owner of that nested view restores the caller's draw state.
class RenderContext final {
public:
    enum Stage : unsigned char { Idle, Screen, TacticalPass, Objects };
    struct Saved;
private:
    static inline thread_local Stage current{};
    static inline thread_local Saved* nested{};
    const Stage previous = current;
    Saved* const parent = nested;
    bool ready = true;
public:
    explicit RenderContext(Stage stage) noexcept;
    ~RenderContext();
    RenderContext(const RenderContext&) = delete;
    explicit operator bool() const noexcept { return ready; }
    static Saved* Changes() noexcept { return nested; }
    static bool Active() noexcept { return current != Idle; }
};
}
#endif
