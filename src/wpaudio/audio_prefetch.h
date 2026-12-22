// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <windows.h>
#include <atomic>
#include <utility>

class AudioIDXData;

namespace AudioPrefetch {
inline constexpr DWORD ReadLimit = 64 * 1024;
// ReOpenFile gives each packed bank an independent seek position, including
// when the BAG is embedded in a MIX. Resident and loose sources are skipped.
class Source {
    HANDLE handle;
public:
    Source(HANDLE file, bool enable) noexcept :
        handle(enable && file && file != INVALID_HANDLE_VALUE ?
            ReOpenFile(file, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                FILE_FLAG_RANDOM_ACCESS) : INVALID_HANDLE_VALUE) {}
    Source(Source&& other) noexcept : handle(std::exchange(other.handle, INVALID_HANDLE_VALUE)) {}
    ~Source() { if (handle != INVALID_HANDLE_VALUE) CloseHandle(handle); }
    HANDLE Get() const noexcept { return handle; }
};

// One producer (the event owner), one consumer per bank set. Keep only
// immutable file ranges. No event, type or audio-cache pointers cross threads.
struct Counts {
    unsigned long long submitted{}, completed{}, bytes{};
};

class Warmer {
    struct Range { HANDLE file; LARGE_INTEGER start; DWORD length; };
    static constexpr unsigned Capacity = 64;
    Range queue[Capacity]{};
    unsigned head{}, tail{};
    std::atomic<unsigned> pending{};
    std::atomic<bool> stopping{};
    Counts counts;
    PTP_WORK work = nullptr;

    static void CALLBACK Read(PTP_CALLBACK_INSTANCE, void* opaque, PTP_WORK) noexcept {
        auto& self = *static_cast<Warmer*>(opaque);
        unsigned char scratch[ReadLimit];
        // The producer schedules only the 0 -> 1 transition. Once we
        // decrement to zero a new callback can immediately own the cursor.
        do {
            if (self.stopping.load(std::memory_order_acquire)) return;
            const Range r = self.queue[self.head++ % Capacity];
            DWORD bytes;
            if (SetFilePointerEx(r.file, r.start, nullptr, FILE_BEGIN) &&
                ReadFile(r.file, scratch, r.length, &bytes, nullptr) && bytes == r.length) {
                ++self.counts.completed;
                self.counts.bytes += bytes;
            }
        } while (self.pending.fetch_sub(1, std::memory_order_acq_rel) > 1);
    }
public:
    Warmer() = default;
    Warmer(const Warmer&) = delete;
    // A periodic log flush must not wait for disk I/O. While pending
    // is zero no worker can mutate counts until this owner submits again.
    Counts Snapshot() const noexcept {
        return pending.load(std::memory_order_acquire) ? Counts{} : counts;
    }
    // Explicit test barrier only.
    Counts Drain() noexcept {
        if (work) WaitForThreadpoolWorkCallbacks(work, FALSE);
        return counts;
    }
    ~Warmer() {
        if (work) {
            stopping.store(true, std::memory_order_release);
            WaitForThreadpoolWorkCallbacks(work, TRUE);
            CloseThreadpoolWork(work);
        }
    }
    bool Hint(const Source& file, int bias, int offset, int size) noexcept {
        if (file.Get() == INVALID_HANDLE_VALUE || bias < 0 || offset < 0 || size <= 0 ||
            pending.load(std::memory_order_acquire) >= Capacity) return false;
        if (!work) {
            work = CreateThreadpoolWork(Read, this, nullptr);
            if (!work) return false;
        }
        auto& r = queue[tail++ % Capacity];
        r.file = file.Get();
        r.start.QuadPart = static_cast<LONGLONG>(bias) + offset;
        r.length = DWORD(size) < ReadLimit ? DWORD(size) : ReadLimit;
        ++counts.submitted;
        if (!pending.fetch_add(1, std::memory_order_acq_rel)) SubmitThreadpoolWork(work);
        return true;
    }
};

void PrimeMove(int voc) noexcept;
bool Enabled(const AudioIDXData* bank) noexcept;
bool EventHints(const AudioIDXData* bank) noexcept;
bool DiskSample(const AudioIDXData& bank) noexcept;
Counts Drain(AudioIDXData* bank) noexcept;
Counts Snapshot(AudioIDXData* bank) noexcept;
void Request(AudioIDXData& bank, int id) noexcept;
}
