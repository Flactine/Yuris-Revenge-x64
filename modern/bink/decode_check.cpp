// SPDX-License-Identifier: GPL-3.0-or-later
// Include the implementation to check private queue state and isolate demux cost.
#include <windows.h>
static bool failWork;
static PTP_WORK CreateTestWork(PTP_WORK_CALLBACK callback, void* data, PTP_CALLBACK_ENVIRON env)
{
    return failWork ? nullptr : CreateThreadpoolWork(callback, data, env);
}
#define CreateThreadpoolWork CreateTestWork
#include "client.cpp"
#undef CreateThreadpoolWork
#include "ramfile.h"
#include <cerrno>
#include <cstdlib>
#include <cwchar>
#include <cstring>
#include <float.h>
#include <vector>

namespace {
using namespace LegacyBink;
using Handle = std::unique_ptr<BinkInfo, decltype(&BinkClose)>;
unsigned files;

void Check(bool ok, const char* what)
{
    if (!ok) {
        std::fprintf(stderr, "FAIL %s (%s)\n", what, BinkGetError());
        std::exit(1);
    }
}

struct Stream : RAMFileClass {
    const DWORD owner = GetCurrentThreadId();
    bool fail{};
    explicit Stream(std::vector<unsigned char>& bytes) : RAMFileClass(bytes.data(), int(bytes.size()))
    {
        ++files;
        Check(Open(), "open memory file");
    }
    ~Stream() override { --files; }
    int Read(void* data, int count) override
    {
        Check(owner == GetCurrentThreadId(), "read on owner thread");
        return fail ? 0 : RAMFileClass::Read(data, count);
    }
    int Seek(int offset, int dir) override
    {
        Check(owner == GetCurrentThreadId(), "seek on owner thread");
        return RAMFileClass::Seek(offset, dir);
    }
};

Handle Start(std::vector<unsigned char>& bytes, bool ahead)
{
    SetEnvironmentVariableW(L"YR_X64_BINK_PREDECODE", ahead ? L"1" : L"0");
    Handle movie(Open(std::make_unique<Stream>(bytes), false), BinkClose);
    Check(movie && movie->Frames > 2, "open Bink stream");
    Check(bool(static_cast<Movie*>(movie.get())->next.work) == (ahead && !failWork && YR::Cpu::MultipleProcessors()),
        "worker policy");
    return movie;
}

// The video comparison disables the audio device. Still verify that a
// minimal static SDK can demux and decode a real soundtrack without XAudio.
void CheckAudio(std::vector<unsigned char>& bytes)
{
    auto movie = Start(bytes,false);
    auto* m = static_cast<Movie*>(movie.get());
    Check(avcodec_find_decoder(AV_CODEC_ID_BINKAUDIO_DCT) && avcodec_find_decoder(AV_CODEC_ID_BINKAUDIO_RDFT),
        "both Bink audio codecs available");
    for (unsigned i=0; i<m->input->nb_streams; ++i) {
        const auto* parameters = m->input->streams[i]->codecpar;
        if (parameters->codec_type != AVMEDIA_TYPE_AUDIO) continue;
        auto codec = OpenCodec(parameters);
        Check(bool(codec), "open Bink audio codec");
        while (av_read_frame(m->input,m->packet) >= 0) {
            if (m->packet->stream_index == int(i)) {
                Check(avcodec_send_packet(codec.get(),m->packet) >= 0, "submit audio packet");
                const auto result = avcodec_receive_frame(codec.get(),m->audioFrame);
                if (result >= 0) {
                    Check(m->audioFrame->nb_samples > 0 && m->audioFrame->sample_rate == codec->sample_rate &&
                        m->audioFrame->data[0], "decoded audio samples");
                    std::printf("PASS Bink audio: %d samples at %d Hz\n", m->audioFrame->nb_samples,codec->sample_rate);
                    return;
                }
                Check(result == AVERROR(EAGAIN), "decode audio packet");
            }
            av_packet_unref(m->packet);
        }
        Check(false, "no frames in first Bink audio stream");
    }
}

void Compare(BinkInfo* a, BinkInfo* b)
{
    Check(a->FrameNum == b->FrameNum && a->LastFrameNum == b->LastFrameNum, "frame order");
    VideoPlanes left{}, right{};
    const bool planes = Frame_Planes(a, left);
    Check(planes == Frame_Planes(b, right), "plane availability");
    if (planes) {
        Check(left.serial == right.serial && left.width == right.width && left.height == right.height &&
            left.fullRange == right.fullRange, "frame publication");
        for (int p = 0; p < 3; ++p) {
            const int shift = p != 0;
            for (int y = 0; y < (left.height >> shift); ++y) {
                Check(!std::memcmp(left.data[p] + y * left.pitch[p], right.data[p] + y * right.pitch[p],
                    left.width >> shift), "YUV plane bytes");
            }
        }
    }
    const auto format = a->LastFrameNum % 3 == 0 ? bgr32 : a->LastFrameNum % 3 == 1 ? rgb565 : rgb555;
    int pa, pb;
    const auto* ra = Frame_Pixels(a, format, pa);
    const auto* rb = Frame_Pixels(b, format, pb);
    Check(ra && rb, "converted frame");
    for (int y = 0; y < a->Height; ++y) {
        Check(!std::memcmp(ra + y * pa, rb + y * pb, a->Width * (format == bgr32 ? 4 : 2)), "RGB bytes");
    }
}

void Exercise(std::vector<unsigned char>& bytes)
{
    auto baseline = Start(bytes, false), test = Start(bytes, true);
    auto* a = baseline.get();
    auto* b = static_cast<Movie*>(test.get());
    unsigned queued = 0;
    for (unsigned i = 1; i <= a->Frames; ++i) {
        Check(BinkDoFrame(a) && BinkDoFrame(b) && BinkDoFrame(b) &&
            b->LastFrameNum == i && b->serial == i, "one publication per packet");
        BinkNextFrame(a);
        BinkNextFrame(b);
        BinkNextFrame(b);
        queued += b->queuedFrame != 0;
        if (i == 1 || i == a->Frames / 2) {
            BinkPause(b, 1);
            Check(BinkWait(b) && !BinkDoFrame(b) && b->serial == i && !b->next.packet, "pause and drain");
            Compare(a, b);
            BinkPause(b, 0);
        }
        Compare(a, b); // the worker may be decoding the next packet
    }
    Check(!BinkDoFrame(b) && !b->queuedFrame && (!b->next.work || queued), "no work after last frame");
    for (auto frame : {2u, 1u, a->Frames / 2, 1u, a->Frames + 1}) {
        BinkPause(b, frame == 1);
        BinkGoto(a, frame);
        BinkGoto(b, frame);
        Check(!b->next.packet && !b->queuedFrame && !b->LastFrameNum && !b->videoFrame->data[0], "seek clears output");
        BinkPause(b, 0);
        Check(BinkDoFrame(a) && BinkDoFrame(b), "decode after seek");
        BinkNextFrame(a);
        BinkNextFrame(b);
        Compare(a, b);
    }
    BinkGoto(b, 1);
    Check(BinkDoFrame(b), "restart");
    b->start -= std::chrono::seconds(60);
    BinkNextFrame(b);
    Check(!b->queuedFrame && BinkDoFrame(b), "catch up in sequence");
    std::printf("%dx%d frames=%u queued=%u, planes, pixels, pause and seek passed\n",
        a->Width, a->Height, a->Frames, queued);
}

void FailAndClose(std::vector<unsigned char>& bytes)
{
    failWork = true;
    {
        auto fallback = Start(bytes, true);
        Check(BinkDoFrame(fallback.get()), "serial first frame when work creation fails");
        BinkNextFrame(fallback.get());
        Check(BinkDoFrame(fallback.get()) && fallback->LastFrameNum == 2, "serial fallback");
    }
    failWork = false;
    for (int i = 0; i < 16; ++i) {
        auto test = Start(bytes, true);
        Check(BinkDoFrame(test.get()), "first frame");
        BinkNextFrame(test.get());
    }
    Check(!files, "close after submission");
    auto test = Start(bytes, true);
    auto* movie = static_cast<Movie*>(test.get());
    static_cast<Stream*>(movie->file.get())->fail = true;
    while (movie->FrameNum <= movie->Frames && BinkDoFrame(movie)) {
        BinkNextFrame(movie);
        Check(!movie->failed, "do not fail the preceding frame");
    }
    Check(movie->failed && BinkAtEnd(movie) && !BinkDoFrame(movie) && *BinkGetError(), "read error delivered");
}

void Profile(std::vector<unsigned char>& bytes)
{
    auto test = Start(bytes, false);
    auto* m = static_cast<Movie*>(test.get());
    Clock::duration read{}, decode{};
    for (unsigned i = 0; i < m->Frames; ++i) {
        auto begin = Clock::now();
        Check(m->ReadVideoPacket(), "demux");
        auto mid = Clock::now();
        Check(DecodeVideo(m->videoCodec.get(), m->packet, m->videoFrame), "decode");
        read += mid - begin;
        decode += Clock::now() - mid;
    }
    std::printf("RAM demux %.3f us, decode %.3f us/frame\n",
        std::chrono::duration<double, std::micro>(read).count() / m->Frames,
        std::chrono::duration<double, std::micro>(decode).count() / m->Frames);
}

void Measure(std::vector<unsigned char>& bytes, bool ahead, int round, HANDLE timer)
{
    std::vector<double> costs;
    ULONG64 cycles, after;
    Check(QueryProcessCycleTime(GetCurrentProcess(), &cycles), "process cycles");
    auto test = Start(bytes, ahead);
    auto* m = static_cast<Movie*>(test.get());
    const auto count = m->Frames;
    costs.reserve(count);
    unsigned queued = 0;
    double total = 0;
    for (unsigned i = 0; i < count; ++i) {
        const auto start = Clock::now();
        Check(BinkDoFrame(m), "timed decode");
        BinkNextFrame(m);
        const double us = std::chrono::duration<double, std::micro>(Clock::now() - start).count();
        total += us;
        costs.push_back(us);
        queued += m->queuedFrame != 0;
        if (timer && i + 1 < count) {
            LARGE_INTEGER due;
            due.QuadPart = -20000;
            Check(SetWaitableTimer(timer, &due, 0, nullptr, nullptr, FALSE) &&
                WaitForSingleObject(timer, INFINITE) == WAIT_OBJECT_0, "2 ms scheduling gap");
        }
    }
    test.reset();
    Check(QueryProcessCycleTime(GetCurrentProcess(), &after), "final process cycles");
    std::sort(costs.begin(), costs.end());
    std::printf("video %s %d %s %u mean_us=%.3f p50=%.3f p99=%.3f max=%.3f kcycles=%.1f\n",
        timer ? "gap" : "tight", round, ahead ? "ahead" : "serial", queued, total / count,
        costs[count / 2], costs[count * 99 / 100], costs.back(), (after - cycles) / (1000.0 * count));
}
}

int wmain(int argc, wchar_t** argv)
{
    if (argc==2 && !std::wcscmp(argv[1],L"--missing-runtime")) {
        std::vector<unsigned char> bytes(32);
        for (int i=0;i<2;++i) {
            Handle movie(Open(std::make_unique<Stream>(bytes),false),BinkClose);
            Check(!movie && !files && std::strstr(BinkGetError(),"FFmpeg runtime"),"skip unavailable codecs");
        }
        return 0;
    }
    if (argc != 3 && (argc != 4 || std::wcscmp(argv[3], L"--bench"))) {
        std::fputs("usage: yr_bink_decode_check FILE OFFSET [--bench]\n", stderr);
        return 2;
    }
    wchar_t* end = nullptr;
    errno = 0;
    const auto offset = std::wcstoll(argv[2], &end, 10);
    if (errno == ERANGE || end == argv[2] || *end || offset < 0) {
        std::fputs("expected a nonnegative byte offset\n", stderr);
        return 2;
    }
    unsigned mode;
    Check(!_controlfp_s(&mode, _RC_CHOP, _MCW_RC) && (mode & _MCW_RC) == _RC_CHOP, "game rounding mode");
    auto* file = _wfopen(argv[1], L"rb");
    unsigned header[2];
    Check(file && !_fseeki64(file, offset, SEEK_SET) && std::fread(header, 4, 2, file) == 2 &&
        !std::memcmp(header, "BIK", 3) && header[1] < INT_MAX - 8 &&
        !_fseeki64(file, 0, SEEK_END) && _ftelli64(file) - offset >= header[1] + 8 &&
        !_fseeki64(file, offset, SEEK_SET), "BIK file or archive offset");
    std::vector<unsigned char> bytes(header[1] + 8);
    Check(std::fread(bytes.data(), 1, bytes.size(), file) == bytes.size() && !std::fclose(file), "read BIK");
    av_log_set_level(AV_LOG_ERROR);
    CheckAudio(bytes);
    Exercise(bytes);
    FailAndClose(bytes);
    if (argc == 4) {
        Profile(bytes);
        auto timer = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
        Check(timer, "timer");
        for (int round = 0; round < 6; ++round) {
            for (int pass = 0; pass < 2; ++pass) {
                Measure(bytes, (round + pass) % 2, round, nullptr);
                Measure(bytes, (round + pass) % 2, round, timer);
            }
        }
        CloseHandle(timer);
    }
    Check(!files, "all files released");
    std::puts("Bink decoder checks passed.");
}
