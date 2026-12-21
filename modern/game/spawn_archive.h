// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "game/spawn_keyframe_file.h"
#include "saveformat.h"
#include "persistence/network_save.h"
#include <compressapi.h>
#include <wincrypt.h>
#include <dpapi.h>
#include <algorithm>
#include <array>
#include <cstring>
#include <vector>
#pragma comment(lib, "crypt32.lib")

namespace YR::Spawn::Replay::Archive {
// Cabinet exists on Windows 7 but its compression entry points do not.
// Only the optional seek index uses them. Pin the system copy for as long
// as the cached functions can be called, including replay teardown.
struct CompressionApi {
    decltype(&::CreateCompressor) create{};
    decltype(&::Compress) compress{};
    decltype(&::CloseCompressor) close{};
    decltype(&::CreateDecompressor) open{};
    decltype(&::Decompress) decompress{};
    decltype(&::CloseDecompressor) release{};
    explicit operator bool() const noexcept {
        return create && compress && close && open && decompress && release;
    }
};
inline const CompressionApi& Compression() noexcept
{
    static const auto api=[]() -> CompressionApi {
        wchar_t path[MAX_PATH]{};
        const auto n=GetSystemDirectoryW(path, MAX_PATH);
        if (!n || n>=MAX_PATH || wcscat_s(path,L"\\cabinet.dll")) return {};
        const auto dll=LoadLibraryW(path);
        if (!dll) return {};
        return {
            reinterpret_cast<decltype(CompressionApi::create)>(GetProcAddress(dll,"CreateCompressor")),
            reinterpret_cast<decltype(CompressionApi::compress)>(GetProcAddress(dll,"Compress")),
            reinterpret_cast<decltype(CompressionApi::close)>(GetProcAddress(dll,"CloseCompressor")),
            reinterpret_cast<decltype(CompressionApi::open)>(GetProcAddress(dll,"CreateDecompressor")),
            reinterpret_cast<decltype(CompressionApi::decompress)>(GetProcAddress(dll,"Decompress")),
            reinterpret_cast<decltype(CompressionApi::release)>(GetProcAddress(dll,"CloseDecompressor"))};
    }();
    return api;
}
constexpr unsigned MaxBytes = 32u << 20;
constexpr unsigned MaxImage = 256u << 20;
constexpr unsigned Capacity = 4;
constexpr unsigned Magic = 0x314b5259; // YRK1
constexpr unsigned NetworkMagic = 0x314e5259; // YRN1 protected payload with a NetworkRecord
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

    bool Network() const noexcept { return magic == NetworkMagic; }
    size_t Prefix() const noexcept { return sizeof(Info) + (Network() ? sizeof(NativeSave::NetworkRecord) : 0); }
};
static_assert(sizeof(Index) == 40 && sizeof(Info) == 17488);

struct Image {
    Info info;
    NativeSave::NetworkRecord network{};
    ILockBytesPtr bytes;
};

struct Point {
    Info info;
    NativeSave::NetworkRecord network{};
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
    const auto& api=Compression();
    if (!api) return {};
    auto bytes = point.file.Read();
    HGLOBAL memory{};
    if (!bytes || !point.info.rawSize || point.info.rawSize > MaxImage ||
        FAILED(GetHGlobalFromILockBytes(bytes, &memory)) || GlobalSize(memory) < point.info.rawSize) return {};
    const auto capacity = (std::min)(MaxBytes, point.info.rawSize + (1u << 20));
    if (point.info.Network() && point.network.frame != unsigned(point.info.frame)) return {};
    const auto prefix = point.info.Prefix();
    Buffer payload(prefix + capacity);
    memcpy(payload.data(), &point.info, sizeof(Info));
    if (point.info.Network()) memcpy(payload.data() + sizeof(Info), &point.network, sizeof point.network);
    COMPRESSOR_HANDLE codec{};
    if (!api.create(COMPRESS_ALGORITHM_XPRESS_HUFF, nullptr, &codec)) return {};
    SIZE_T length = 0;
    void* input = GlobalLock(memory);
    const bool ok = input && api.compress(codec, input, point.info.rawSize,
        payload.data() + prefix, capacity, &length);
    if (input) GlobalUnlock(memory);
    api.close(codec);
    if (!ok || !length) return {};
    DATA_BLOB source{DWORD(prefix + length), payload.data()};
    DATA_BLOB entropy{BindingBytes, (BYTE*)header};
    ProtectedBlob sealed;
    if (!CryptProtectData(&source, nullptr, &entropy, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN,
        &sealed.data) || sealed.data.cbData > MaxBytes) return {};
    return Buffer(sealed.data.pbData, sealed.data.pbData + sealed.data.cbData);
} catch (const std::bad_alloc&) { return {}; }

inline bool Decode(Buffer& blob, const void* header, int frame, Image& image)
{
    const auto& api=Compression();
    if (!api) return false;
    auto& info = image.info;
    auto& result = image.bytes;
    if (blob.empty() || blob.size() > MaxBytes || result) return false;
    DATA_BLOB source{DWORD(blob.size()), blob.data()};
    DATA_BLOB entropy{BindingBytes, (BYTE*)header};
    ProtectedBlob plain;
    if (!CryptUnprotectData(&source, nullptr, &entropy, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN,
        &plain.data) || plain.data.cbData <= sizeof(Info) || plain.data.cbData > MaxBytes) return false;
    memcpy(&info, plain.data.pbData, sizeof info);
    if ((info.magic != Magic && !info.Network()) || !SaveFormat::Accepts(info.version, info.layout) ||
        info.frame != frame || frame <= 0 || !info.rawSize || info.rawSize > MaxImage ||
        unsigned(info.speed) > 6 || info.count > 4096 || info.flags > 7 ||
        unsigned(info.cosmeticFirst) >= 250 || unsigned(info.cosmeticSecond) >= 250) return false;
    const auto prefix = info.Prefix();
    if (plain.data.cbData <= prefix) return false;
    if (info.Network()) {
        memcpy(&image.network, plain.data.pbData + sizeof(Info), sizeof image.network);
        if (image.network.frame != unsigned(frame) || image.network.house >= 8) return false;
    }
    ILockBytesPtr bytes;
    HGLOBAL memory{};
    ULARGE_INTEGER size{};
    size.LowPart = info.rawSize;
    if (FAILED(CreateILockBytesOnHGlobal(nullptr, TRUE, &bytes)) || FAILED(bytes->SetSize(size)) ||
        FAILED(GetHGlobalFromILockBytes(bytes, &memory))) return false;
    DECOMPRESSOR_HANDLE codec{};
    if (!api.open(COMPRESS_ALGORITHM_XPRESS_HUFF, nullptr, &codec)) return false;
    SIZE_T length = 0;
    void* output = GlobalLock(memory);
    const bool ok = output && api.decompress(codec, plain.data.pbData + prefix,
        plain.data.cbData - prefix, output, info.rawSize, &length);
    if (output) GlobalUnlock(memory);
    api.release(codec);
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
