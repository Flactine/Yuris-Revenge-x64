// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <windows.h>
#include "../windows_file.h"
#include <comdef.h>
#include <cstdint>
#include <memory>
#include <new>
#include <utility>

namespace YR::Spawn::Replay {

// One private file per automatic checkpoint. Keep its exclusive handle for
// the whole lifetime of the cache entry. Never reopen a replay-supplied path.
class KeyframeFile {
    struct Close {
        void operator()(HANDLE h) const noexcept { CloseHandle(h); }
    };
    using File = std::unique_ptr<void, Close>;
    File file_;
    DWORD size_ = 0;

    static bool Transfer(HANDLE file, ILockBytes* bytes, DWORD size, bool write) noexcept
    {
        HGLOBAL memory{};
        if (FAILED(GetHGlobalFromILockBytes(bytes, &memory)) || GlobalSize(memory) < size)
            return false;
        void* data = GlobalLock(memory);
        if (!data) return false;
        DWORD count = 0;
        const BOOL ok = write ? WriteFile(file, data, size, &count, nullptr)
                              : ReadFile(file, data, size, &count, nullptr);
        GlobalUnlock(memory);
        return ok && count == size;
    }

    static File Temporary() noexcept
    {
        wchar_t path[MAX_PATH + 1];
        const DWORD n = GetTempPathW(MAX_PATH + 1, path);
        GUID id{};
        if (!n || n > MAX_PATH || FAILED(CoCreateGuid(&id)) ||
            !StringFromGUID2(id, path + n, MAX_PATH + 1 - n)) return {};
        HANDLE raw = YR::Win::OpenFileW(path, GENERIC_READ | GENERIC_WRITE | DELETE, 0, nullptr,
            CREATE_NEW, FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE, nullptr);
        if (raw == INVALID_HANDLE_VALUE) return {};
        return File(raw);
    }

public:
    // Autosave slots may be replaced immediately. Keep no handle to the
    // player's .SAV once the copy is complete.
    DWORD CopySave(const wchar_t* path, DWORD limit) noexcept
    {
        HANDLE raw = YR::Win::OpenFileW(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
            FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
        if (raw == INVALID_HANDLE_VALUE) return 0;
        File source(raw);
        BY_HANDLE_FILE_INFORMATION info{};
        if (!GetFileInformationByHandle(raw, &info) || info.nFileSizeHigh || !info.nFileSizeLow ||
            info.nFileSizeLow > limit || (info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY |
            FILE_ATTRIBUTE_REPARSE_POINT))) return 0;
        auto pending = Temporary();
        if (!pending) return 0;
        // Copy large recordings in fewer synchronous transfers. Keep the old
        // bounded stack path for small saves and allocation failure.
        constexpr DWORD bulk = 256 * 1024;
        unsigned char local[32768];
        std::unique_ptr<unsigned char[]> large;
        if (info.nFileSizeLow >= bulk) large.reset(new (std::nothrow) unsigned char[bulk]);
        auto* block = large ? large.get() : local;
        const DWORD capacity = large ? bulk : DWORD(sizeof local);
        for (DWORD left = info.nFileSizeLow; left;) {
            DWORD count = 0, want = left < capacity ? left : capacity;
            if (!ReadFile(raw, block, want, &count, nullptr) || count != want ||
                !WriteFile(pending.get(), block, want, &count, nullptr) || count != want) return 0;
            left -= want;
        }
        file_ = std::move(pending);
        size_ = info.nFileSizeLow;
        return size_;
    }

    // The caller can drop the serialization buffer as soon as this succeeds.
    // Check the quota before touching disk and publish only a complete image.
    DWORD Store(ILockBytes* bytes, std::uint64_t limit) noexcept
    {
        STATSTG info{};
        if (!bytes || FAILED(bytes->Stat(&info, STATFLAG_NONAME)) ||
            !info.cbSize.QuadPart || info.cbSize.HighPart || info.cbSize.QuadPart > limit)
            return 0;
        auto pending = Temporary();
        if (!pending) return 0;
        if (!Transfer(pending.get(), bytes, info.cbSize.LowPart, true)) return 0;
        file_ = std::move(pending);
        size_ = info.cbSize.LowPart;
        return size_;
    }

    ILockBytesPtr Read() const
    {
        ILockBytesPtr bytes;
        LARGE_INTEGER length{};
        ULARGE_INTEGER size{};
        size.LowPart = size_;
        if (!file_ || !GetFileSizeEx(file_.get(), &length) || length.QuadPart != size_ ||
            !SetFilePointerEx(file_.get(), {}, nullptr, FILE_BEGIN) ||
            FAILED(CreateILockBytesOnHGlobal(nullptr, TRUE, &bytes)) ||
            FAILED(bytes->SetSize(size)) || !Transfer(file_.get(), bytes, size_, false))
            return {};
        return bytes;
    }
};
}
