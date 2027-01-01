// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "battle_hud_frame.h"
#include "cursor_frame.h"
#include <atomic>

namespace YR::Display {
struct BattleOverlayEpoch {
    std::uint64_t window{}, world{}, device{}, cover{}, viewport{};
    bool operator==(const BattleOverlayEpoch&) const = default;
    bool Valid() const noexcept { return window && world && device; }
};

// Window-thread single slot. A ticket grants one submission, never a borrowed
// pointer into the producer. Cancellation retains the existing pixel caches.
class BattleOverlayFrame {
public:
    struct Ticket {
        std::uint64_t content{};
        explicit operator bool() const noexcept { return content != 0; }
    };
private:
    inline static std::atomic<std::uint64_t> nextContent{};
    BattleHudFrame hud;
    CursorFrame cursor;
    BattleOverlayEpoch epoch{};
    SIZE logical{};
    Ticket published{}, captured{};
    bool consuming{}, resetAfterConsume{};
public:
    Ticket Capture(BattleOverlayEpoch current, SIZE size, const BattleHudView& source,
        const CursorView& mouse, std::size_t budget = BattleHudFrame::MaxBytes) noexcept
    {
        if (consuming) return {};
        published = {};
        if (!current.Valid() || size.cx <= 0 || size.cy <= 0 ||
            (source.mask && (source.logical.cx != size.cx || source.logical.cy != size.cy)) ||
            !hud.Capture(source, budget) || !cursor.Capture(mouse)) {
            Reset();
            return {};
        }
        epoch = current;
        logical = size;
        captured = published = {nextContent.fetch_add(1, std::memory_order_relaxed) + 1};
        return published;
    }
private:
    friend class BattleOverlayExchange;
    // Reborrow only a completed, immutable HUD. A new ticket is required
    // even if the last submission reached the back buffer but not the screen.
    Ticket Reissue(BattleOverlayEpoch current, SIZE size) noexcept
    {
        if (consuming || published || !current.Valid() || current!=epoch ||
            size.cx!=logical.cx || size.cy!=logical.cy) return {};
        published = {nextContent.fetch_add(1, std::memory_order_relaxed) + 1};
        return published;
    }
public:
    bool Current(Ticket ticket, BattleOverlayEpoch current) const noexcept
    {
        return ticket.content && ticket.content == published.content && current == epoch && current.Valid();
    }
    void Cancel(Ticket ticket) noexcept
    {
        if (ticket.content == published.content) published = {};
    }
    void Reset() noexcept
    {
        captured = published = {};
        epoch = {};
        if (consuming) { resetAfterConsume = true; return; }
        resetAfterConsume = false;
        logical = {};
        hud.Reset();
        cursor.Capture({});
    }
    std::size_t CopiedBytes() const noexcept { return hud.CopiedBytes(); }
    std::size_t AllocatedBytes() const noexcept { return hud.AllocatedBytes(); }

    template<class Consumer>
    HRESULT Submit(Ticket ticket, BattleOverlayEpoch current, const Consumer& consume)
    {
        if (!Current(ticket, current)) {
            Cancel(ticket); // An obsolete ticket must not revoke its successor.
            return E_ABORT;
        }
        published = {};
        consuming = true;
        struct End {
            BattleOverlayFrame& frame;
            ~End() {
                frame.consuming = false;
                if (frame.resetAfterConsume) frame.Reset();
            }
        } end{*this};
        const HRESULT result = consume(hud.View(), cursor.View(), logical);
        return resetAfterConsume && SUCCEEDED(result) ? E_ABORT : result;
    }
};

// The owner may produce a replacement HUD while the GPU submission still
// holds the current pixels. Only that overlap needs a second slot. Normal
// paints reuse the same allocations. Neither slot owns a surface or a world.
class BattleOverlayExchange {
public:
    using Ticket = BattleOverlayFrame::Ticket;
private:
    BattleOverlayFrame first;
    std::unique_ptr<BattleOverlayFrame> second;
    BattleOverlayFrame* current = &first;
    BattleOverlayFrame* staged{};
    Ticket lease{}, pending{};
    BattleOverlayEpoch retained{};
    std::uint64_t pixels{};
    bool submitting{};
    std::size_t copied{};

    void Release() noexcept
    {
        current->Cancel(lease);
        lease = {};
        if (!retained.Valid() && staged && staged != current) {
            current->Reset();
            current = staged;
        }
    }
public:
    BattleOverlayExchange() = default;
    BattleOverlayExchange(const BattleOverlayExchange&) = delete;
    BattleOverlayExchange& operator=(const BattleOverlayExchange&) = delete;
    bool Active() const noexcept { return bool(lease); }
    bool Current(Ticket ticket, BattleOverlayEpoch epoch) const noexcept
    {
        return !submitting && ticket.content == lease.content && current->Current(ticket, epoch);
    }
    bool Pending() const noexcept { return bool(pending); }

    // Drawing the HUD consumes its ticket. Only a successful window flip
    // retires the pairing with the primary. While waiting, Stage still has
    // the spare slot and both images share the same allocation limit.
    bool Retained() const noexcept { return retained.Valid(); }
    void Retain(Ticket ticket, BattleOverlayEpoch epoch, std::uint64_t revision) noexcept
    {
        if (Current(ticket,epoch)) { retained=epoch; pixels=revision; }
    }
    bool Matches(BattleOverlayEpoch epoch, std::uint64_t revision) const noexcept
    {
        return Retained() && retained==epoch && pixels==revision;
    }
    void Retire() noexcept
    {
        if (!Retained()) return;
        retained={};
        if (!lease) Release();
    }
    Ticket Replay(BattleOverlayEpoch epoch, std::uint64_t revision, SIZE logical) noexcept
    {
        if (lease || !Matches(epoch,revision)) return {};
        lease=current->Reissue(epoch,logical);
        return lease;
    }
    std::size_t CopiedBytes() const noexcept { return copied; }
    // Reissue the same immutable HUD only while the original slot is
    // still current. Neither reserve an extra layer copy nor keep the
    // normal retry lease open across a timer wait.
    Ticket Sample(Ticket image, BattleOverlayEpoch epoch, SIZE logical) noexcept
    {
        if (!image || lease || submitting || pending || Retained() ||
            current->captured.content != image.content) return {};
        lease = current->Reissue(epoch, logical);
        return lease;
    }
    std::size_t AllocatedBytes() const noexcept
    {
        return first.AllocatedBytes() + (second ? second->AllocatedBytes() : 0);
    }
    void DropPending() noexcept
    {
        if (staged) staged->Reset();
        pending = {};
        staged = nullptr;
    }
    void Reset() noexcept
    {
        DropPending();
        retained={};
        current->Reset();
        if (!submitting) lease = {};
        copied = 0;
    }
    // Only the owner reads the HUD. The cursor is captured separately under
    // its mutex on the actual paint. Never take the primary to stage a HUD.
    Ticket Stage(BattleOverlayEpoch epoch, SIZE size, const BattleHudView& hud) noexcept
    {
        auto* slot = current;
        auto budget = BattleHudFrame::MaxBytes;
        if (lease || Retained()) {
            if (!second) second.reset(new (std::nothrow) BattleOverlayFrame);
            if (!second) return {};
            slot = current == &first ? second.get() : &first;
            budget -= current->AllocatedBytes();
        }
        if (pending && !slot->Current(pending, epoch)) DropPending();
        pending = slot->Capture(epoch, size, hud, {}, budget);
        staged = pending ? slot : nullptr;
        return pending;
    }
    std::size_t StagedBytes() const noexcept { return staged ? staged->CopiedBytes() : 0; }

    Ticket Capture(BattleOverlayEpoch epoch, SIZE size, const BattleHudView& hud,
        const CursorView& mouse) noexcept
    {
        if (lease || Retained()) return {};
        // The mask, layout, opacity and cursor may have changed during logic.
        // Refresh the metadata while reusing pixels with matching revisions.
        if (pending && !current->Current(pending, epoch)) DropPending();
        staged = nullptr;
        pending = {};
        lease = current->Capture(epoch, size, hud, mouse);
        copied = current->CopiedBytes();
        return lease;
    }
    void Cancel(Ticket ticket) noexcept
    {
        if (ticket && ticket.content == lease.content && !submitting) Release();
        else if (ticket && ticket.content == pending.content) DropPending();
    }
    template<class Consumer>
    HRESULT Submit(Ticket ticket, BattleOverlayEpoch epoch, const Consumer& consume)
    {
        if (!ticket || ticket.content != lease.content || submitting) return E_ABORT;
        submitting = true;
        struct End {
            BattleOverlayExchange& exchange;
            ~End() { exchange.submitting = false; exchange.Release(); }
        } end{*this};
        return current->Submit(ticket, epoch, consume);
    }
};
}
