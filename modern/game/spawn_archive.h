// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "game/spawn_keyframe_file.h"
#include "saveformat.h"
#include <compressapi.h>
#include <wincrypt.h>
#include <dpapi.h>
#include <algorithm>
#include <array>
#include <cstring>
#include <vector>
#pragma comment(lib, "cabinet.lib")
#pragma comment(lib, "crypt32.lib")

namespace YR::Spawn::Replay::Archive {
constexpr unsigned MaxBytes = 32u << 20;
constexpr unsigned MaxImage = 256u << 20;
constexpr unsigned Capacity = 4;
constexpr unsigned Magic = 0x314b5259; // YRK1
constexpr unsigned BindingBytes = 1060; // finalized YRRP prefix before optional offsets

// Never serialize a COM pointer, StreamCursor session, or a C++ container.
struct Entry {
    int frame;
    unsigned size;
};
struct Index {
    unsigned magic = Magic, count = 0;
    Entry entries[Capacity]{};

    bool Valid(unsigned bytes, int last) const noexcept
    {
        if (magic != Magic || !count || count > Capacity || bytes > MaxBytes || bytes < sizeof(Index))
            return false;
        unsigned remaining = bytes - sizeof(Index);
        int prior = 0;
        for (unsigned i = 0; i < count; ++i) {
            const auto [frame, size] = entries[i];
            if (frame <= prior || frame > last || !size || size > remaining) return false;
            prior = frame;
            remaining -= size;
        }
        return !remaining;
    }
};
struct Info {
    std::uint64_t streamOffset{}, randomHash{};
    unsigned magic = Magic, layout = SaveFormat::Layout, rawSize{};
    int version = SaveFormat::Version, frame{}, uniqueID{}, seed{}, speed{}, fps{};
    unsigned maxAhead{}, sendRate{};
    int desiredFPS{}, maxMaxAhead{}, aheadStart{}, aheadEnd{};
    int cosmeticFirst{}, cosmeticSecond{}, cosmetic[250]{};
    int x{}, y{}, selected[4096]{};
    unsigned flags{}, count{}, reserved{};
};
static_assert(sizeof(Index) == 40 && sizeof(Info) == 17488);

struct Image {
    Info info;
    ILockBytesPtr bytes;
};

struct Point {
    Info info;
    KeyframeFile file;
};

using Buffer = std::vector<unsigned char>;
struct ProtectedBlob {
    DATA_BLOB data{};
    ~ProtectedBlob() { LocalFree(data.pbData); }
};

// The native save loader must never be handed an arbitrary save from a
// downloaded replay. Protect the compressed image and the entire sidecar
// under the recorder's Windows account, bound to the recording header.
inline Buffer Encode(const Point& point, const void* header) try
{
    auto bytes = point.file.Read();
    HGLOBAL memory{};
    if (!bytes || !point.info.rawSize || point.info.rawSize > MaxImage ||
        FAILED(GetHGlobalFromILockBytes(bytes, &memory)) || GlobalSize(memory) < point.info.rawSize) return {};
    const auto capacity = (std::min)(MaxBytes, point.info.rawSize + (1u << 20));
    Buffer payload(sizeof(Info) + capacity);
    memcpy(payload.data(), &point.info, sizeof(Info));
    COMPRESSOR_HANDLE codec{};
    if (!CreateCompressor(COMPRESS_ALGORITHM_XPRESS_HUFF, nullptr, &codec)) return {};
    SIZE_T length = 0;
    void* input = GlobalLock(memory);
    const bool ok = input && Compress(codec, input, point.info.rawSize,
        payload.data() + sizeof(Info), capacity, &length);
    if (input) GlobalUnlock(memory);
    CloseCompressor(codec);
    if (!ok || !length) return {};
    DATA_BLOB source{DWORD(sizeof(Info) + length), payload.data()};
    DATA_BLOB entropy{BindingBytes, (BYTE*)header};
    ProtectedBlob sealed;
    if (!CryptProtectData(&source, nullptr, &entropy, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN,
        &sealed.data) || sealed.data.cbData > MaxBytes) return {};
    return Buffer(sealed.data.pbData, sealed.data.pbData + sealed.data.cbData);
} catch (const std::bad_alloc&) { return {}; }

inline bool Decode(Buffer& blob, const void* header, int frame, Info& info, ILockBytesPtr& result)
{
    if (blob.empty() || blob.size() > MaxBytes || result) return false;
    DATA_BLOB source{DWORD(blob.size()), blob.data()};
    DATA_BLOB entropy{BindingBytes, (BYTE*)header};
    ProtectedBlob plain;
    if (!CryptUnprotectData(&source, nullptr, &entropy, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN,
        &plain.data) || plain.data.cbData <= sizeof(Info) || plain.data.cbData > MaxBytes) return false;
    memcpy(&info, plain.data.pbData, sizeof info);
    if (info.magic != Magic || !SaveFormat::Accepts(info.version, info.layout) ||
        info.frame != frame || frame <= 0 || !info.rawSize || info.rawSize > MaxImage ||
        unsigned(info.speed) > 6 || info.count > 4096 || info.flags > 7 ||
        unsigned(info.cosmeticFirst) >= 250 || unsigned(info.cosmeticSecond) >= 250) return false;
    ILockBytesPtr bytes;
    HGLOBAL memory{};
    ULARGE_INTEGER size{};
    size.LowPart = info.rawSize;
    if (FAILED(CreateILockBytesOnHGlobal(nullptr, TRUE, &bytes)) || FAILED(bytes->SetSize(size)) ||
        FAILED(GetHGlobalFromILockBytes(bytes, &memory))) return false;
    DECOMPRESSOR_HANDLE codec{};
    if (!CreateDecompressor(COMPRESS_ALGORITHM_XPRESS_HUFF, nullptr, &codec)) return false;
    SIZE_T length = 0;
    void* output = GlobalLock(memory);
    const bool ok = output && Decompress(codec, plain.data.pbData + sizeof info,
        plain.data.cbData - sizeof info, output, info.rawSize, &length);
    if (output) GlobalUnlock(memory);
    CloseDecompressor(codec);
    if (!ok || length != info.rawSize) return false;
    result = bytes;
    return true;
}

// Keep a bounded, spaced sample as the match grows. At most four neighbours
// are compared per successful capture, never on ordinary simulation ticks.
class Staging {
    std::array<std::unique_ptr<Point>, Capacity> slots;
    unsigned count = 0;
public:
    void Add(std::unique_ptr<Point> point)
    {
        if (count == Capacity) {
            unsigned victim = 0;
            int gap = INT_MAX;
            for (unsigned i = 0; i < count; ++i) {
                const int after = i + 1 == count ? point->info.frame : slots[i+1]->info.frame;
                const int span = after - (i ? slots[i-1]->info.frame : 0);
                if (span < gap) { gap = span; victim = i; }
            }
            for (unsigned i = victim; i + 1 < count; ++i) slots[i] = std::move(slots[i+1]);
            --count;
        }
        slots[count++] = std::move(point);
    }

    Buffer Pack(const void* header, int last) const try
    {
        if (!count) return {};
        Index index;
        Buffer output(sizeof index);
        for (unsigned i = 0; i < count; ++i) {
            const auto& point = *slots[i];
            if (point.info.frame > last) break;
            auto encoded = Encode(point, header);
            if (encoded.empty() || encoded.size() > MaxBytes - output.size()) continue;
            index.entries[index.count++] = {point.info.frame, unsigned(encoded.size())};
            output.insert(output.end(), encoded.begin(), encoded.end());
        }
        if (!index.count) return {};
        memcpy(output.data(), &index, sizeof index);
        return output;
    } catch (const std::bad_alloc&) { return {}; }
};
}
