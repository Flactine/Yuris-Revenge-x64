// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_timer.hpp"

namespace YRpp {
struct AmmoView {
    int32_t current, capacity;
    constexpr bool Limited() const noexcept { return capacity>0; }
    constexpr bool NeedsReload() const noexcept { return Limited() && current<capacity; }
    constexpr bool Empty() const noexcept { return Limited() && current<=0; }
};

// Borrow the host cursor for one synchronous script step. Only Next can
// select a recipient. Each successful Next authorizes one decision, including
// selection of the leader. A second pass is still controlled by the script.
template<class Ops, class Member>
class MemberOrders final {
    const Ops& ops_;
    bool selected_{};
public:
    explicit MemberOrders(const Ops& ops) noexcept : ops_(ops) {}
    MemberOrders(Ops&&) = delete;
    MemberOrders(const MemberOrders&) = delete;
    MemberOrders& operator=(const MemberOrders&) = delete;
    bool Next(bool rewind, Member& out) noexcept {
        selected_=false;
        if (!ops_.next || !ops_.issue || ops_.next(ops_.context,rewind,&out)!=1) {
            out={};
            return false;
        }
        return selected_=true;
    }
    bool Issue(int32_t order) noexcept {
        if (!selected_) return false;
        selected_=false;
        ops_.issue(ops_.context,order);
        return true;
    }
};

// Successful mount shots update one layer. A dry fire must not start a
// cooldown. The previous deadline may already include burst completion.
struct ShotReceipt {
    int32_t fired, frame, delay;
    int64_t ready;
    bool checkROF;
    constexpr bool NextReady(int64_t& out) const noexcept {
        if (fired<=0 || frame<0 || delay<0 || ready<0) return false;
        const auto due=FrameDeadline(frame,delay);
        out=checkROF && due>ready ? due : ready;
        return true;
    }
};
} // namespace YRpp
