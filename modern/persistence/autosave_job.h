// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <windows.h>
#include <objidl.h>
#include "cstream.h"
#include "savever.h"
#include "save_file.h"
#include "client_save.h"
#include "policy_block.h"
#include "line_snapshot.h"
#include "module_snapshot.h"
#include "game/save_cost.h"
#include "game/autosave.h"
#include <emmintrin.h>
#include <atomic>
#include <bit>
#include <cstdint>
#include <memory>
#include <optional>
#include <thread>
#include <vector>

namespace NativeSave {
// Temporary transport only. Each record starts with its original byte count.
// Small writes (including IDs between object records) pass through unchanged.
// Repeated sizes use a bitmap and the changed words of the current record.
// Only the worker expands them, before the normal save codec sees the bytes.
class SaveImage final : public IStream {
    using Word = std::uint64_t;
    static constexpr ULONG MaxRecord = 16384;
    static constexpr ULONG PageSize = 256 * 1024;
    struct Page {
        ULONG used = 0;
        BYTE data[PageSize];
    };
    std::vector<std::unique_ptr<Page>> pages;
    size_t used{};
    HRESULT status = S_OK;
    ULONG refs = 1;
    Word previous[MaxRecord / sizeof(Word)];
    ULONG previousSize{};
    unsigned denseBlocks{};

    static bool Candidate(ULONG n) {
        return n >= 128 && n <= MaxRecord && n % sizeof(Word) == 0;
    }

    // SSE2 is baseline on x64. Pack each 32-bit equality result to a
    // byte, then require both halves of a word to match. No tail overread.
    static Word Changes(const Word* base, const BYTE* input, unsigned count) {
        Word mask = 0;
        unsigned j = 0;
        for (; j + 8 <= count; j += 8) {
            const auto equal = [&](unsigned k) {
                return _mm_cmpeq_epi32(
                    _mm_loadu_si128(reinterpret_cast<const __m128i*>(input + (j + k) * sizeof(Word))),
                    _mm_loadu_si128(reinterpret_cast<const __m128i*>(base + j + k)));
            };
            const auto lo = _mm_packs_epi32(equal(0), equal(2));
            const auto hi = _mm_packs_epi32(equal(4), equal(6));
            const auto both = _mm_cmpeq_epi16(_mm_packs_epi16(lo, hi), _mm_set1_epi16(-1));
            const unsigned same = _mm_movemask_epi8(_mm_packs_epi16(both, both));
            mask |= Word(~same & 255u) << j;
        }
        for (; j < count; ++j) {
            Word value;
            memcpy(&value, input + j * sizeof(Word), sizeof(Word));
            mask |= Word(value != base[j]) << j;
        }
        return mask;
    }

    BYTE* Capture(BYTE* dst, const BYTE* src, ULONG n) {
        memcpy(dst, &n, sizeof(n));
        dst += sizeof(n);
        if (!Candidate(n) || previousSize != n) {
            if (Candidate(n)) {
                memcpy(previous, src, n);
                previousSize = n;
                denseBlocks = 0;
            }
            memcpy(dst, src, n);
            return dst + n;
        }

        // Preserve the worker's 64-word masks, including partial blocks
        // such as a 408-byte record. Compare in place, then emit set bits
        // in source order without speculative stores to unchanged fields.
        const ULONG words = n / sizeof(Word);
        for (ULONG i = 0; i < words; i += 64) {
            const unsigned count = words - i < 64 ? words - i : 64;
            const auto* input = src + i * sizeof(Word);
            auto* base = previous + i;
            auto* header = dst;
            dst += sizeof(Word);
            if (denseBlocks) {
                --denseBlocks;
                Word mask = 0;
                for (unsigned bit = 0; bit < count; ++bit) {
                    Word value;
                    memcpy(&value, input + bit * sizeof(Word), sizeof(value));
                    const bool changed = base[bit] != value;
                    base[bit] = value;
                    mask |= Word(changed) << bit;
                    memcpy(dst, &value, sizeof(value));
                    dst += sizeof(value) * changed;
                }
                memcpy(header, &mask, sizeof(mask));
                continue;
            }
            Word mask = Changes(base, input, count);
            memcpy(header, &mask, sizeof(mask));
            // Dense records favor the original branchless copy. Recheck after
            // at most 16 KiB or when a new record size establishes a baseline.
            if (unsigned(std::popcount(mask)) * 3 >= count) denseBlocks = 32;
            while (mask) {
                const auto bit = std::countr_zero(mask);
                memcpy(base + bit, input + bit * sizeof(Word), sizeof(Word));
                memcpy(dst, base + bit, sizeof(Word));
                dst += sizeof(Word);
                mask &= mask - 1;
            }
        }
        return dst;
    }

    const BYTE* Expand(const BYTE* src, ULONG n) {
        if (previousSize != n) {
            memcpy(previous, src, n);
            previousSize = n;
            return src + n;
        }
        for (ULONG i = 0; i < n / sizeof(Word); i += 64) {
            Word mask;
            memcpy(&mask, src, sizeof(mask));
            src += sizeof(mask);
            while (mask) {
                memcpy(previous + i + std::countr_zero(mask), src, sizeof(Word));
                src += sizeof(Word);
                mask &= mask - 1;
            }
        }
        return src;
    }

public:
    void Clear() { pages.clear(); used = previousSize = 0; status = S_OK; }
    bool Complete() const { return used && SUCCEEDED(status); }

    HRESULT STDMETHODCALLTYPE Write(const void* data, ULONG size, ULONG* written) override {
        if (written) *written = 0;
        if (FAILED(status)) return status;
        if (!data && size) return status = STG_E_INVALIDPOINTER;
        if (size && FrameCost::fileSample)
            FrameCost::fileSample->CountWrite(unsigned((used % CStreamClass::BUFFER_SIZE + size) / CStreamClass::BUFFER_SIZE));
        auto src = static_cast<const BYTE*>(data);
        ULONG left = size;
        while (left) {
            constexpr ULONG limit = PageSize - sizeof(ULONG);
            const ULONG n = left < limit ? left : limit;
            const ULONG masks = Candidate(n) ? (n + 511) / 512 : 0;
            const size_t bound = sizeof(n) + n + masks * sizeof(Word);
            if (pages.empty() || PageSize - pages.back()->used < bound) {
                try { pages.emplace_back(std::unique_ptr<Page>(new Page)); }
                catch (const std::bad_alloc&) { return status = E_OUTOFMEMORY; }
            }
            Page& page = *pages.back();
            page.used = ULONG(Capture(page.data + page.used, src, n) - page.data);
            src += n;
            left -= n;
        }
        used += size;
        if (written) *written = size;
        return S_OK;
    }

    bool Emit(CStreamClass& stream) {
        if (!Complete()) return false;
        previousSize = 0;
        for (const auto& page : pages) {
            const BYTE* src = page->data;
            while (src < page->data + page->used) {
                ULONG n;
                memcpy(&n, src, sizeof(n));
                src += sizeof(n);
                const void* data = src;
                if (Candidate(n)) {
                    src = Expand(src, n);
                    data = previous;
                } else {
                    src += n;
                }
                ULONG written = 0;
                if (FAILED(stream.Write(data, n, &written)) || written != n) return false;
            }
        }
        return true;
    }

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void** out) override {
        if (!out) return E_POINTER;
        *out = nullptr;
        if (iid != IID_IUnknown && iid != IID_ISequentialStream && iid != IID_IStream) return E_NOINTERFACE;
        *out = static_cast<IStream*>(this);
        AddRef();
        return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++refs; }
    ULONG STDMETHODCALLTYPE Release() override { return --refs; }
    HRESULT STDMETHODCALLTYPE Commit(DWORD) override { return status; }
    HRESULT STDMETHODCALLTYPE Read(void*, ULONG, ULONG*) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE Seek(LARGE_INTEGER, DWORD, ULARGE_INTEGER*) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE SetSize(ULARGE_INTEGER) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE CopyTo(IStream*, ULARGE_INTEGER, ULARGE_INTEGER*, ULARGE_INTEGER*) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE Revert() override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE LockRegion(ULARGE_INTEGER, ULARGE_INTEGER, DWORD) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE UnlockRegion(ULARGE_INTEGER, ULARGE_INTEGER, DWORD) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE Stat(STATSTG*, DWORD) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE Clone(IStream**) override { return E_NOTIMPL; }
};

// Captured on the simulation thread. The writer owns only value snapshots.
struct AutoSaveSidecar {
    virtual ~AutoSaveSidecar() = default;
    virtual void Publish() noexcept = 0;
};

struct AutoSaveState {
    std::unique_ptr<AutoSaveSidecar> sidecar;
    PolicyBlock policy;
    LineSnapshot lines;
    ModuleSnapshot modules;
    ClientSave client;
    std::unique_ptr<AutoSaveCheckpoint> checkpoint;
};

// One owner (game thread), at most one writer. No engine objects, COM
// interfaces, or pointers into the scenario cross the thread boundary.
class AutoSaveJob {
    SaveImage image;
    SaveVersionInfo info;
    std::optional<AutoSaveState> state;
    std::optional<PendingFile> pending;
    std::unique_ptr<AutoSaveCheckpoint> checkpoint;
    std::thread writer;
    std::atomic<bool> done{false};
    bool success{};
    FrameCost::FileSample sample;
    long long started{};

    bool Store() {
        using FrameCost::FileStage;
        FrameCost::FileTimer timer(FileStage::CreateStorage);
        constexpr DWORD flags = STGM_CREATE | STGM_READWRITE | STGM_SHARE_EXCLUSIVE;
        IStoragePtr storage;
        if (FAILED(StgCreateDocfile(pending->Path(), flags, 0, &storage))) return false;
        timer.Next(FileStage::Metadata);
        if (FAILED(info.Save(storage))) return false;
        timer.Next(FileStage::LinkStream);
        if (!state->policy.Write(storage) || !state->modules.Write(storage) || !state->lines.Write(storage) || !state->client.Write(storage)) return false;
        IStreamPtr content;
        if (FAILED(storage->CreateStream(L"CONTENTS", flags, 0, 0, &content))) return false;
        // Direct ownership avoids the game's COM factory and global COMRefCount.
        CStreamClass packed;
        if (FAILED(packed.Link_Stream(content))) return false;
        timer.Next(FileStage::Serialize);
        if (!image.Emit(packed)) return false;
        timer.Next(FileStage::Unlink);
        if (FAILED(packed.Unlink_Stream(nullptr))) return false;
        content.Release();
        timer.Next(FileStage::Commit);
        if (FAILED(storage->Commit(0))) return false;
        timer.Next(FileStage::Release);
        storage.Release();
        timer.Next(FileStage::Publish);
        // Copy the sealed private file while we still own it. A failed
        // replacement discards this optional copy and leaves the old slot intact.
        checkpoint = std::move(state->checkpoint);
        if (checkpoint) checkpoint->Copy(pending->Path());
        if (FAILED(pending->Publish())) return false;
        if (state->sidecar) state->sidecar->Publish();
        return true;
    }

    void Run() noexcept {
        success = false;
        if (started) FrameCost::fileSample = &sample;
        if (SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED))) {
            try { success = Store(); } catch (...) { success = false; }
            CoUninitialize();
        }
        image.Clear();
        state.reset();
        pending.reset();
        FrameCost::fileSample = nullptr;
        if (started) {
            sample.elapsed = FrameCost::Now() - started;
            sample.success = success;
        }
        done.store(true, std::memory_order_release);
    }

public:
    ~AutoSaveJob() { if (Busy()) writer.join(); }
    bool Busy() const { return writer.joinable(); }
    bool Ready() const { return done.load(std::memory_order_acquire); }

    template<class Capture>
    bool Start(const char* target, ClientSave client, Capture capture) {
        if (Busy()) return false;
        using FrameCost::FileStage;
        FrameCost::FileOperation operation(false);
        FrameCost::FileTimer timer(FileStage::Prepare);
        info = SaveVersionInfo();
        done.store(false, std::memory_order_relaxed);
        try {
            if (SUCCEEDED(pending.emplace().Prepare(target))) {
                timer.Next(FileStage::Serialize);
                state.emplace().client = client;
                if (capture(info, &image, *state) && image.Complete()) {
                    timer.Stop();
                    started = operation.start;
                    if (started) {
                        sample = operation.sample;
                        sample.replay = true; // Count original Put_All writes only.
                    }
                    writer = std::thread(&AutoSaveJob::Run, this);
                    if (started) FrameCost::fileSample = nullptr; // Finish reports the completed file.
                    return true;
                }
            }
        } catch (...) { /* failed capture or thread creation, preserve the old slot */ }
        pending.reset();
        image.Clear();
        state.reset();
        return false;
    }

    bool Finish() {
        if (!Busy()) return false;
        writer.join();
        if (success && checkpoint) checkpoint->Publish();
        checkpoint.reset();
        if (started) FrameCost::RecordFile(sample);
        return success;
    }
};
}
