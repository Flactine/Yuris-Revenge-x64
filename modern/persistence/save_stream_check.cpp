// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "cstream.h"
#include "lzo1x.h"
#include "persistence/lzo_decode.h"
#include "persistence/save_stream.h"
#include "game/save_cost.h"
#include <vector>
#include <cstdio>
#include <cstdlib>
#include <array>
#include "stream_fixture.h"

ULONG COMRefCount = 0;
EXTERN_C const IID IID_ILinkStream = {0x0D5CD78E,0x6470,0x11D2,{0x9B,0x74,0x00,0x10,0x4B,0x97,0x2F,0xE8}};
void Check(bool value) { if (!value) { std::puts("save stream check failed"); std::exit(1); } }
void CheckLifecycle() {
    StreamFixture first, second;
    CStreamClass stream;
    const char input[] = "stream reuse";
    Check(stream.Link_Stream(&first) == S_OK);
    ULONG count = 99;
    Check(stream.Write(input, 0, &count) == S_OK && count == 0);
    Check(stream.Write(input, sizeof(input), &count) == S_OK && count == sizeof(input));
    Check(stream.Unlink_Stream(nullptr) == S_OK);
    LARGE_INTEGER zero{}; first.Seek(zero, STREAM_SEEK_SET, nullptr);
    first.rejectCommit = true;
    Check(stream.Link_Stream(&first) == S_OK);
    char output[sizeof(input)]{};
    Check(stream.Read(output, 2, &count) == S_OK && count == 2);
    unsigned commits = first.commits;
    Check(stream.Unlink_Stream(nullptr) == S_OK && first.commits == commits);
    Check(stream.Link_Stream(&second) == S_OK);
    Check(stream.Write(input, sizeof(input), &count) == S_OK);
    Check(stream.Unlink_Stream(nullptr) == S_OK);
    second.Seek(zero, STREAM_SEEK_SET, nullptr);
    Check(stream.Link_Stream(&second) == S_OK);
    Check(stream.Read(output, sizeof(output), &count) == S_OK && !std::memcmp(input, output, sizeof(input)));
    Check(stream.Unlink_Stream(nullptr) == S_OK);
    Check(first.refs == 1 && second.refs == 1);

    for (unsigned shortOn : {1U, 2U}) {
        StreamFixture failing;
        failing.shortWriteOn = shortOn;
        {
            CStreamClass writer; Check(writer.Link_Stream(&failing) == S_OK);
            Check(writer.Write(input, sizeof(input), &count) == S_OK);
            Check(FAILED(writer.Commit(0)));
            unsigned writes = failing.writes;
            Check(FAILED(writer.Write(input, 1, &count)) && count == 0);
            Check(FAILED(writer.Commit(0)) && failing.writes == writes);
            IUnknown *returned = reinterpret_cast<IUnknown*>(1);
            Check(FAILED(writer.Unlink_Stream(&returned)) && returned == nullptr && failing.refs == 1);
            Check(writer.Link_Stream(&second) == S_OK && writer.Unlink_Stream(nullptr) == S_OK);
        }
        Check(failing.writes == shortOn && failing.commits == 0);
    }
    StreamFixture truncated;
    unsigned header[2]{5, 1}; truncated.Write(header, sizeof(header), nullptr);
    truncated.Seek(zero, STREAM_SEEK_SET, nullptr);
    Check(stream.Link_Stream(&truncated) == S_OK);
    Check(FAILED(stream.Read(output, 1, &count)) && count == 0);
    Check(FAILED(stream.Commit(0)) && FAILED(stream.Unlink_Stream(nullptr)) && truncated.commits == 0);
}
// Mutate only the copy returned to the validator, then retry on the same stream.
class PreflightFixture : public StreamFixture {
public:
    const DWORD owner = GetCurrentThreadId();
    unsigned reads{}, seeks{}, corruptOn{}, shortOn{}, failOn{}, rejectSeek{};
    HRESULT STDMETHODCALLTYPE Read(void *data, ULONG size, ULONG *count) override {
        Check(GetCurrentThreadId() == owner);
        if (++reads == failOn) return STG_E_ACCESSDENIED;
        if (reads == shortOn) {
            Check(StreamFixture::Read(data, size - 1, count) == S_OK);
            return S_OK; // A successful HRESULT does not guarantee an exact read.
        }
        const HRESULT hr = StreamFixture::Read(data, size, count);
        if (reads == corruptOn) std::memset(data, 0, *count);
        return hr;
    }
    HRESULT STDMETHODCALLTYPE Seek(LARGE_INTEGER offset, DWORD origin, ULARGE_INTEGER *position) override {
        Check(GetCurrentThreadId() == owner);
        if (++seeks == rejectSeek) return STG_E_SEEKERROR;
        return StreamFixture::Seek(offset, origin, position);
    }
    void Expect(bool parallel, HRESULT expected, unsigned blocks) {
        reads = seeks = 0;
        FrameCost::FileSample sample{};
        FrameCost::fileSample = &sample;
        const HRESULT actual = NativeSave::ValidateCompressedContents(this, parallel);
        FrameCost::fileSample = nullptr;
        Check(expected == actual && sample.checked == blocks && sample.decoded == 0);
        Check(refs == 1);
        if (SUCCEEDED(actual)) {
            ULARGE_INTEGER position{};
            Check(backing->Seek({}, STREAM_SEEK_CUR, &position) == S_OK && position.QuadPart == 0);
        }
        corruptOn = shortOn = failOn = rejectSeek = 0;
    }
};

void CheckPreflight() {
    PreflightFixture stream;
    stream.Expect(true, STG_E_INVALIDHEADER, 0);
    // Incompressible full blocks cross the parallel threshold, plus an odd tail.
    std::vector<unsigned char> input(16 * CStreamClass::BUFFER_SIZE + 41);
    unsigned seed = 382;
    for (auto &c : input) { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; c = static_cast<unsigned char>(seed); }
    CStreamClass writer;
    Check(writer.Link_Stream(&stream) == S_OK);
    ULONG count = 0;
    Check(writer.Write(input.data(), static_cast<ULONG>(input.size()), &count) == S_OK && count == input.size());
    Check(writer.Unlink_Stream(nullptr) == S_OK);
    STATSTG stats{};
    Check(stream.Stat(&stats, STATFLAG_NONAME) == S_OK && stats.cbSize.QuadPart >= 1024 * 1024);
    for (bool parallel : {false, true}) {
        stream.rejectSeek = 1;
        stream.Expect(parallel, STG_E_SEEKERROR, 0);
        stream.rejectSeek = 2;
        stream.Expect(parallel, STG_E_SEEKERROR, 17);
        stream.corruptOn = 2;
        stream.failOn = 3;
        stream.Expect(parallel, STG_E_READFAULT, 0); // First decode beats next header I/O.
        stream.failOn = 4;
        stream.Expect(parallel, STG_E_ACCESSDENIED, 1);
        stream.corruptOn = 3;
        stream.Expect(parallel, STG_E_INVALIDHEADER, 1);
        for (unsigned n : {1u, 2u, 3u, 4u}) {
            stream.shortOn = n;
            stream.Expect(parallel, STG_E_READFAULT, (n - 1) / 2);
        }
        for (unsigned n : {2u, 4u, 6u, 8u, 34u}) {
            stream.corruptOn = n;
            stream.Expect(parallel, STG_E_READFAULT, n / 2 - 1);
        }
        stream.Expect(parallel, S_OK, 17);
    }
    --stats.cbSize.QuadPart;
    Check(stream.SetSize(stats.cbSize) == S_OK);
    stream.Expect(true, STG_E_READFAULT, 16);
}

int main() {
    static_assert(sizeof(void*) == 8);
    CheckLifecycle();
    CheckPreflight();
    for (int pattern = 0; pattern < 3; ++pattern)
    for (size_t size : {size_t(1), size_t(13), size_t(4096), size_t(65536), size_t(150013)}) {
        std::vector<unsigned char> input(size), output(size);
        unsigned seed = 42;
        for (auto &c : input) { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; c = static_cast<unsigned char>(seed); }
        if (pattern == 1) std::fill(input.begin(), input.end(), 42);
        if (pattern == 2) for (size_t i = 0; i < size; ++i) input[i] = static_cast<unsigned char>(i % 251);
        IStreamPtr stream; Check(CreateStreamOnHGlobal(nullptr, TRUE, &stream) == S_OK);
        {
            CStreamClass writer; Check(writer.Link_Stream(stream) == S_OK);
            ULONG written = 0; size_t split = size / 3;
            Check(writer.Write(input.data(), static_cast<ULONG>(split), &written) == S_OK);
            Check(writer.Write(input.data() + split, static_cast<ULONG>(size - split), &written) == S_OK && written == size - split);
            Check(writer.Commit(0) == S_OK);
            STATSTG first{}, second{}; stream->Stat(&first, STATFLAG_NONAME);
            Check(writer.Commit(0) == S_OK && writer.Unlink_Stream(nullptr) == S_OK);
            stream->Stat(&second, STATFLAG_NONAME); Check(first.cbSize.QuadPart == second.cbSize.QuadPart);
        }
        Check(NativeSave::ValidateCompressedContents(stream) == S_OK);
        {
            CStreamClass reader; Check(reader.Link_Stream(stream) == S_OK);
            ULONG read = 0; Check(reader.Read(output.data(), static_cast<ULONG>(size), &read) == S_OK && read == size && input == output);
        }
    }
    std::array<unsigned char, 5> literal{18, 'A', 17, 0, 0};
    std::array<unsigned char, 8> decoded{};
    Check(SaveLZO::Decode(literal, decoded) == 1 && decoded[0] == 'A');
    for (size_t n = 0; n < literal.size(); ++n) Check(SaveLZO::Decode(std::span(literal).first(n), decoded) < 0);
    Check(SaveLZO::Decode(literal, std::span(decoded).first(0)) < 0);
    std::array<unsigned char, 3> bad{64,255,17}; Check(SaveLZO::Decode(bad, decoded) < 0);
    for (unsigned size : {0U, 65537U, 0xffffffffU}) {
        IStreamPtr stream; Check(CreateStreamOnHGlobal(nullptr, TRUE, &stream) == S_OK);
        unsigned header[2]{size, 1}; stream->Write(header, sizeof(header), nullptr);
        LARGE_INTEGER zero{}; stream->Seek(zero, STREAM_SEEK_SET, nullptr);
        CStreamClass reader; Check(reader.Link_Stream(stream) == S_OK);
        ULONG read = 99; Check(FAILED(reader.Read(decoded.data(), 1, &read)) && read == 0);
    }
    std::puts("x64 save stream: full/partial/multiple blocks, commit, ordered preflight, malformed headers and bounded LZO passed");
}
