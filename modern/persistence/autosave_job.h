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
#include "game/save_cost.h"
#include "game/autosave.h"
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

    static bool Candidate(ULONG n) {
        return n >= 128 && n <= MaxRecord && n % sizeof(Word) == 0;
    }

    BYTE* Capture(BYTE* dst, const BYTE* src, ULONG n) {
        memcpy(dst, &n, sizeof(n));
        dst += sizeof(n);
        if (!Candidate(n) || previousSize != n) {
            if (Candidate(n)) {
                memcpy(previous, src, n);
                previousSize = n;
            }
            memcpy(dst, src, n);
            return dst + n;
        }

        // Reserve the worst case up front so even the last speculative
        // word store is inside this page. Source writes may be unaligned.
        const ULONG words = n / sizeof(Word);
        for (ULONG i = 0; i < words;) {
            BYTE* header = dst;
            dst += sizeof(Word);
            Word mask = 0;
            for (unsigned bit = 0; bit < 64 && i < words; ++bit, ++i) {
                Word value;
                memcpy(&value, src + i * sizeof(Word), sizeof(value));
                const bool changed = previous[i] != value;
                previous[i] = value;
                mask |= Word(changed) << bit;
                memcpy(dst, &value, sizeof(value));
                dst += sizeof(value) * changed;
            }
            memcpy(header, &mask, sizeof(mask));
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
struct AutoSaveState {
    PolicyBlock policy;
    LineSnapshot lines;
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
        if (!state->policy.Write(storage) || !state->lines.Write(storage) || !state->client.Write(storage)) return false;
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
        return SUCCEEDED(pending->Publish());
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
