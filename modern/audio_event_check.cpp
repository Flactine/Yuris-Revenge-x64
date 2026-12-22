// SPDX-License-Identifier: GPL-3.0-or-later
// Exercise the private DirectSound prefill path without a device or game files.
#include "drv_dsnd.cpp"
#include "audcache.h"
#include "audio_prefetch.h"
#include "voc.h"
#include "unit_voice.h"
#include "random.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <algorithm>
#include <vector>

HWND MainWindow;
AudioAttribs *Audio_Global_Levels, *AudioVoiceAttribs, *AudioScoreAttribs, *AudioSoundAttribs;
AudioAttribs *DAT_0087E74C, *AudioGroupAttribs2, *AudioFadeAttribs, *AudioGroupAttribs1;
AudioDevice* AudioGetDevice() { return nullptr; }
namespace fastmath {
double sqrt(double x) { return std::sqrt(x); }
double tan(double x) { return std::tan(x); }
double atan(double x) { return std::atan(x); }
}
Random2Class NonCriticalRandomNumber(382);
int Audio_Static_Sound_Count, Audio_Static_Sound_Maximum;
int AudioEventSetUp(AudioDevice*, AudioIDXData*);
void AudioEventCloseDown();
void AudioServiceAllEvents();
void AudioEventSetVolume(AudioEvent*, int);
extern int AudioEventsCount;

static AudioFormat testFormat;
static int sampleId;
static long long openDelay, readDelay;
namespace FrameCost { static long long now = 1; }
static int hintedId = -1;
static bool diskSample;
static HANDLE sampleFile = INVALID_HANDLE_VALUE;
static int fileBytes, fileOffset, readCalls;
static unsigned char* alignedRead;
bool AudioPrefetch::DiskSample(const AudioIDXData&) noexcept { return diskSample; }
bool AudioPrefetch::Enabled(const AudioIDXData*) noexcept { return true; }
bool AudioPrefetch::EventHints(const AudioIDXData*) noexcept { return true; }
void AudioPrefetch::Request(AudioIDXData&, int id) noexcept { hintedId = id; }
static unsigned drainCalls;
AudioPrefetch::Counts AudioPrefetch::Snapshot(AudioIDXData*) noexcept { ++drainCalls; return {2, 1, 4}; }
int AudioIDXData::FindSampleIndex(const char*) { return -1; }
int AudioIDXData::OpenSample(int id)
{
    FrameCost::now += openDelay;
    sampleId = id;
    if (sampleFile != INVALID_HANDLE_VALUE) {
        CurrentSampleSize = fileBytes;
        return SetFilePointerEx(sampleFile, LARGE_INTEGER{DWORD(fileOffset)}, nullptr, FILE_BEGIN);
    }
    CurrentSampleSize = testFormat.BlockSize;
    return 1;
}
int AudioIDXData::ReadSample(void* data, int bytes)
{
    FrameCost::now += readDelay;
    if (sampleFile != INVALID_HANDLE_VALUE) {
        ++readCalls;
        DWORD count;
        if (bytes <= 0 || bytes > int(AudioPrefetch::ReadLimit) || bytes > CurrentSampleSize ||
            !ReadFile(sampleFile, alignedRead ? alignedRead : data, bytes, &count, nullptr)) return 0;
        if (alignedRead) std::memcpy(data, alignedRead, count);
        CurrentSampleSize -= count;
        return int(count);
    }
    std::memset(data, 0, bytes);
    *static_cast<unsigned char*>(data) = static_cast<unsigned char>(sampleId);
    return bytes;
}
AudioFormat* AudioIDXData::GetSampleInformation(int, AudioFormat* format)
{
    *format = testFormat;
    return format;
}
void AudioIDXData::ClearCurrentSample() { CurrentSampleSize = 0; }

namespace FrameCost {
static unsigned frame;
long long Now() { return ++now; }
long long Record(Stage, long long, long long) { return Now(); }
void RecordAudioMiss(int, long long) {}
SceneSample CaptureScene() { return {2, frame, 0}; }
}

namespace {
void Require(bool ok, const char* reason)
{
    if (!ok) {
        std::fprintf(stderr, "FAIL: %s\n", reason);
        std::exit(1);
    }
}

void CheckReadAhead()
{
    wchar_t path[MAX_PATH]{};
    Require(GetTempFileNameW(L".", L"bag", 0, path), "reserve bank fixture");
    HANDLE original = CreateFileW(path, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
        nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    DWORD written;
    Require(original != INVALID_HANDLE_VALUE &&
        WriteFile(original, "prefixDATApadding", 17, &written, nullptr) && written == 17, "bank fixture");
    {
        AudioPrefetch::Source disabled(original, false), source(original, true);
        Require(disabled.Get() == INVALID_HANDLE_VALUE && source.Get() != INVALID_HANDLE_VALUE,
            "independent file only when enabled");
        LARGE_INTEGER zero{}, pos{};
        {
            AudioPrefetch::Warmer warmer;
            Require(!warmer.Hint(disabled, 0, 0, 1) && !warmer.Hint(source, -1, 0, 1) &&
                !warmer.Hint(source, 0, -1, 1) && !warmer.Hint(source, 0, 0, 0), "invalid hints skipped");
            Require(warmer.Hint(source, 4, 2, 4), "submit indexed hint");
            warmer.Drain();
            Require(SetFilePointerEx(source.Get(), zero, &pos, FILE_CURRENT) && pos.QuadPart == 10 &&
                SetFilePointerEx(original, zero, &pos, FILE_CURRENT) && pos.QuadPart == 17,
                "MIX bias included without moving live cursor");
            Require(warmer.Hint(source, 0, 16, 32), "submit short read");
            const auto counts = warmer.Drain();
            Require(counts.submitted == 2 && counts.completed == 1 && counts.bytes == 4,
                "short reads not counted as successful warmups");
            // One burst fits even when no worker has started. Check wrap,
            // queue reuse, and that the foreground cursor never moves.
            for (unsigned round = 1; round <= 4; ++round) {
                for (unsigned i = 0; i < 64; ++i)
                    Require(warmer.Hint(source, 0, int(i % 14), 4), "queue independent sample");
                const auto burst = warmer.Drain();
                const auto snapshot = warmer.Snapshot();
                Require(burst.submitted == 2 + round * 64 && burst.completed == burst.submitted - 1 &&
                    burst.bytes == 4 * burst.completed && snapshot.bytes == burst.bytes &&
                    SetFilePointerEx(original, zero, &pos, FILE_CURRENT) && pos.QuadPart == 17,
                    "all queued hints consumed once, sample cursor isolated");
            }
            for (int i = 0; i < 64; ++i)
                Require(warmer.Hint(source, 0, 0, 4), "close with outstanding reads");
        }
        Require(CloseHandle(original), "live bank closes");
    }
    Require(DeleteFileW(path), "bank destruction drains work and releases independent handle");
}

void CheckSampleReads(bool measure)
{
    constexpr int page = 8192, block = AudioPrefetch::ReadLimit, length = block * 128;
    wchar_t path[MAX_PATH]{};
    Require(GetTempFileNameW(L".", L"bag", 0, path), "reserve sample fixture");
    sampleFile = CreateFileW(path, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ, nullptr,
        OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
    std::vector<unsigned char> source(length);
    for (int i = 0; i < length; ++i) source[i] = static_cast<unsigned char>((i * 13) ^ (i / 211));
    DWORD written;
    Require(sampleFile != INVALID_HANDLE_VALUE &&
        WriteFile(sampleFile, source.data(), length, &written, nullptr) && written == length, "sample fixture");
    AudioIDXData bank{};
    bank.SampleCount = 128;
    auto* cache = AudioCacheCreate(&bank, 4 * block, 4, page);
    Require(cache, "sample cache");
    diskSample = true;
    fileOffset = 37;
    auto verify = [&](int size, int expectedReads) {
        fileBytes = size;
        readCalls = 0;
        auto* item = AudioCacheLoadItem(cache, 1);
        Require(item && item->sample.Bytes == size && !bank.CurrentSampleSize &&
            AudioCacheLoadItem(cache, 1) == item && readCalls == expectedReads, "bounded read count and cache hit");
        int offset = 0;
        for (auto* frame = AudioSampleFirstFrame(&item->sample); frame;
             frame = reinterpret_cast<AudioFrame*>(ListNodeNext(&frame->nd))) {
            const int bytes = (std::min)(cache->frameSize, size - offset);
            Require(bytes > 0 && frame->Bytes == bytes && frame->sample == &item->sample &&
                !std::memcmp(source.data() + fileOffset + offset, frame->Data, bytes), "page order and bytes");
            offset += bytes;
        }
        Require(offset == size, "complete sample");
        AudioCacheInvalidate(cache);
    };
    verify(page, 1);
    verify(page + 1, 1);
    verify(block, 1);
    verify(block + page, 2);
    verify(2 * block + 173, 3);
    diskSample = false;
    verify(page * 3 + 1, 4);
    diskSample = true;
    fileBytes = block + 2 * page;
    fileOffset = length - fileBytes + 1;
    Require(!AudioCacheLoadItem(cache, 1) && !AudioCacheGetItem(cache, 1) && !bank.CurrentSampleSize,
        "short final batch never published");
    fileOffset = 39;
    verify(fileBytes, 2);
    AudioCacheDestroy(cache);

    // A non-divisor page size must never split the destination page across reads.
    cache = AudioCacheCreate(&bank, 4 * block, 4, 6144);
    Require(cache, "non-divisor cache");
    verify(block * 2 + 11, 3);
    AudioCacheDestroy(cache);

    cache = AudioCacheCreate(&bank, 3 * (page + sizeof(AudioFrame)), 3, page);
    Require(cache, "three-page cache");
    fileBytes = 2 * page;
    auto* locked = AudioCacheLoadItem(cache, 1);
    Require(locked, "lockable sample");
    AudioCacheItemLock(locked);
    AudioCacheInvalidate(cache);
    Require(!AudioCacheLoadItem(cache, 1) && !AudioCacheGetItem(cache, 1) && !bank.CurrentSampleSize,
        "insufficient unlocked pages release a partially scattered batch");
    fileOffset += 3;
    fileBytes = page;
    auto* replacement = AudioCacheLoadItem(cache, 1);
    Require(replacement && replacement != locked &&
        !std::memcmp(AudioSampleFirstFrame(&replacement->sample)->Data, source.data() + fileOffset, page),
        "fresh bytes after failed load");
    AudioCacheItemUnlock(locked);
    Require(AudioCacheFreeOldestItem(cache) && AudioCacheGetItem(cache, 1) == replacement,
        "evicting invalidated generation preserves replacement");
    AudioCacheDestroy(cache);
    if (measure) {
        LARGE_INTEGER hz, start, end;
        QueryPerformanceFrequency(&hz);
        for (const bool direct : {false, true}) {
            if (direct) {
                Require(FlushFileBuffers(sampleFile) && CloseHandle(sampleFile), "flush sample fixture");
                sampleFile = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                    FILE_FLAG_NO_BUFFERING, nullptr);
                alignedRead = static_cast<unsigned char*>(VirtualAlloc(nullptr, block, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
                Require(sampleFile != INVALID_HANDLE_VALUE && alignedRead, "uncached read fixture");
            }
            for (const int size : {page, page * 2, block}) {
                fileBytes = size;
                const int iterations = direct ? 128 : 1024;
                for (int round = 0; round < 6; ++round) {
                    for (int pass = 0; pass < 2; ++pass) {
                        diskSample = (round + pass) % 2;
                        cache = AudioCacheCreate(&bank, 5 * block, 4, page);
                        Require(cache, "benchmark cache");
                        readCalls = 0;
                        QueryPerformanceCounter(&start);
                        for (int i = 0; i < iterations; ++i) {
                            const int id = (i * 73 + round * 23) % 128;
                            fileOffset = id * block;
                            Require(AudioCacheLoadItem(cache, id), "cache miss benchmark");
                        }
                        AudioCacheDestroy(cache);
                        QueryPerformanceCounter(&end);
                        std::printf("sample %s %d %d %s %d %.3f us/miss\n", direct ? "direct" : "cached",
                            size, round, diskSample ? "batch" : "page", readCalls / iterations,
                            (end.QuadPart - start.QuadPart) * 1e6 / hz.QuadPart / iterations);
                    }
                }
            }
        }
        Require(VirtualFree(alignedRead, 0, MEM_RELEASE), "free aligned read buffer");
        alignedRead = nullptr;
    }
    Require(CloseHandle(sampleFile) && DeleteFileW(path), "sample fixture released");
    sampleFile = INVALID_HANDLE_VALUE;
    diskSample = false;
}

struct Buffer : IDirectSoundBuffer {
    unsigned char pcm[512]{};
    char trace[64]{};
    unsigned count{};
    bool failPlay{};
    HRESULT lockResult = DS_OK;
    int failures = 0;
    long long delay{};

    HRESULT Step(char op)
    {
        Require(count + 1 < sizeof(trace), "bounded DS trace");
        trace[count++] = op;
        trace[count] = 0;
        return DS_OK;
    }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID, void**) override { return E_NOINTERFACE; }
    ULONG STDMETHODCALLTYPE AddRef() override { return 1; }
    ULONG STDMETHODCALLTYPE Release() override { return 0; }
    HRESULT STDMETHODCALLTYPE GetCaps(LPDSBCAPS) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE GetFormat(LPWAVEFORMATEX, DWORD, DWORD*) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE GetVolume(LONG*) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE GetPan(LONG*) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE GetFrequency(DWORD*) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE GetStatus(DWORD*) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE Initialize(LPDIRECTSOUND, LPCDSBUFFERDESC) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE SetFormat(LPCWAVEFORMATEX) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE Restore() override { return Step('R'); }
    HRESULT STDMETHODCALLTYPE SetCurrentPosition(DWORD) override { return Step('S'); }
    HRESULT STDMETHODCALLTYPE GetCurrentPosition(DWORD* play, DWORD* write) override
    {
        *play = *write = 0;
        return Step('G');
    }
    HRESULT STDMETHODCALLTYPE Lock(DWORD pos, DWORD size, void** p, DWORD* bytes, void** q, DWORD* rest, DWORD) override
    {
        if (failures > 0) {
            --failures;
            Step('L');
            return lockResult;
        }
        Require(!pos && size == sizeof(pcm), "whole buffer prefill");
        *p = pcm;
        *bytes = size;
        *q = nullptr;
        *rest = 0;
        return Step('L');
    }
    HRESULT STDMETHODCALLTYPE Unlock(void*, DWORD, void*, DWORD) override { return Step('U'); }
    HRESULT STDMETHODCALLTYPE SetVolume(LONG) override { return Step('V'); }
    HRESULT STDMETHODCALLTYPE SetPan(LONG) override { return Step('A'); }
    HRESULT STDMETHODCALLTYPE SetFrequency(DWORD) override { return Step('F'); }
    HRESULT STDMETHODCALLTYPE Play(DWORD, DWORD, DWORD) override
    {
        FrameCost::now += delay;
        Step('P');
        return failPlay ? E_FAIL : DS_OK;
    }
    HRESULT STDMETHODCALLTYPE Stop() override { return Step('T'); }
};

struct WarmBuffer final : Buffer {
    unsigned char bytes[2048];
    bool shortLock{}, failUnlock{};
    unsigned releases{};
    ULONG STDMETHODCALLTYPE Release() override { return ++releases; }
    HRESULT STDMETHODCALLTYPE Lock(DWORD offset, DWORD size, void** ptr, DWORD* n,
        void**, DWORD*, DWORD) override
    {
        Require(offset == 0 && size == sizeof(bytes), "warmup covers exactly one buffer");
        Step('L');
        if (FAILED(lockResult)) return lockResult;
        std::memset(bytes, 0x5a, size);
        *ptr = bytes;
        *n = shortLock ? size / 2 : size;
        return DS_OK;
    }
    HRESULT STDMETHODCALLTYPE Unlock(void* ptr, DWORD n, void*, DWORD) override
    {
        Require(ptr == bytes && n == (shortLock ? sizeof(bytes) / 2 : sizeof(bytes)), "unlock acquired span");
        Step('U');
        return failUnlock ? E_FAIL : DS_OK;
    }
    HRESULT STDMETHODCALLTYPE Play(DWORD, DWORD, DWORD flags) override
    {
        Require(flags == 0, "warmup is a one-shot");
        for (auto byte : bytes) Require(!byte, "warmup contains only zero PCM");
        Step('P');
        return failPlay ? E_FAIL : DS_OK;
    }
};

struct WarmDevice final : IDirectSound {
    WarmBuffer voice;
    unsigned creates{};
    bool failCreate{};
    HRESULT STDMETHODCALLTYPE CreateSoundBuffer(LPCDSBUFFERDESC desc, LPDIRECTSOUNDBUFFER* out, LPUNKNOWN) override
    {
        ++creates;
        const auto* f = desc->lpwfxFormat;
        Require((desc->dwFlags & DSBCAPS_LOCSOFTWARE) && f && f->wFormatTag == WAVE_FORMAT_PCM &&
            f->nChannels == 1 && f->nSamplesPerSec == 22050 && f->wBitsPerSample == 16,
            "silent software voice format");
        if (failCreate) return E_FAIL;
        *out = &voice;
        return DS_OK;
    }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID, void**) override { return E_NOINTERFACE; }
    ULONG STDMETHODCALLTYPE AddRef() override { return 1; }
    ULONG STDMETHODCALLTYPE Release() override { return 0; }
    HRESULT STDMETHODCALLTYPE GetCaps(LPDSCAPS) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE DuplicateSoundBuffer(LPDIRECTSOUNDBUFFER, LPDIRECTSOUNDBUFFER*) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE SetCooperativeLevel(HWND, DWORD) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE Compact() override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE GetSpeakerConfig(LPDWORD) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE SetSpeakerConfig(DWORD) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE Initialize(LPCGUID) override { return E_NOTIMPL; }
};

void CheckWarmup()
{
    AUD_start_warmup(nullptr);
    Require(!audioWarmup, "no device, no work");
    auto run = [](WarmDevice& device, const char* expected) {
        AUD_start_warmup(&device);
        Require(audioWarmup != nullptr, "schedule warmup");
        AUD_start_warmup(&device);
        WaitForThreadpoolWorkCallbacks(audioWarmup, FALSE);
        AUD_finish_warmup();
        AUD_finish_warmup();
        Require(!audioWarmup && device.creates == 1 && device.voice.releases == !device.failCreate &&
            !std::strcmp(device.voice.trace, expected), "warmup state and cleanup");
    };
    WarmDevice success, create, lock, partial, unlock, play, closing;
    run(success, "LUPT");
    create.failCreate = true;
    run(create, "");
    lock.voice.lockResult = DSERR_BUFFERLOST;
    run(lock, "L");
    partial.voice.shortLock = true;
    run(partial, "LU");
    unlock.voice.failUnlock = true;
    run(unlock, "LU");
    play.voice.failPlay = true;
    run(play, "LUP");
    AUD_start_warmup(&closing);
    AUD_finish_warmup();
    Require(!audioWarmup && closing.creates == closing.voice.releases, "early close cancels or drains warmup");
}

void CheckLockRecovery()
{
    Buffer buffer;
    AUD_DRV_CHAN channel{};
    channel.dsbuf = &buffer;
    channel.buf_size = sizeof(buffer.pcm);
    channel.src_left = 73;
    auto attempt = [&](HRESULT result, int failures, unsigned bytes, bool success, const char* expected) {
        buffer.lockResult = result;
        buffer.failures = failures;
        buffer.count = 0;
        unsigned char *one = nullptr, *two = nullptr;
        DWORD first = 0, second = 0;
        const bool ok = AUD_lock_buffer(&channel, 0, bytes, &one, &first, &two, &second) != FALSE;
        Require(ok == success && !std::strcmp(buffer.trace, expected) && channel.src_left == 73,
            "retry only lost full buffers and preserve source position");
        if (ok) buffer.Unlock(one, first, two, second);
    };
    attempt(E_FAIL, 1, 512, false, "L");
    attempt(DSERR_BUFFERLOST, 1, 512, true, "LRSL");
    attempt(DSERR_BUFFERLOST, 1, 128, false, "LR");
    attempt(DSERR_BUFFERLOST, 4, 512, false, "LRSLRSLRSL");
}

void CheckEvents(bool capture, const wchar_t* file)
{
    SetEnvironmentVariableW(L"YR_X64_AUDIO_COST", capture ? file : nullptr);
    FrameCost::active = true;
    FrameCost::frame = 100;
    NonCriticalRandomNumber = Random2Class(382);
    Random2Class expected(382);
    AudioDevice device{};
    AudioIDXData bank{};
    bank.SampleCount = 4;
    device.driver = AudioSystemDSD->driver;
    device.maxChannels = 1;
    ListInit(&device.channelList);
    AudioAttribsInit(&device.Attribs);
    testFormat = {mAUDIO_FORMAT_PCM, AUDIO_COMPRESS_IMA_ADPCM, 22050, 1, 2, 0, 256};
    device.DefaultFormat = testFormat;
    InitializeCriticalSection(&thread_access);
    auto* channel = AudioDeviceCreateChannel(&device);
    Require(channel && AudioEventSetUp(&device, &bank), "audio open");
    Buffer buffer;
    LARGE_INTEGER hz;
    QueryPerformanceFrequency(&hz);
    buffer.delay = hz.QuadPart / 250; // Advance the test clock 4 ms only inside Play.
    channel->drvData->dsbuf = &buffer;
    channel->drvData->format = testFormat;
    channel->drvData->frame_bytes = sizeof(buffer.pcm) / 4;
    channel->drvData->buf_size = sizeof(buffer.pcm);
    VocClass type{};
    type.SamplesOK = 1;
    type.Control = AUDIO_EVENT_CTRL_ALL | AUDIO_EVENT_CTRL_RANDOM;
    type.NumSamples = 3;
    type.SampleIndex[0] = 1;
    type.SampleIndex[1] = 2;
    type.SampleIndex[2] = 3;
    type.Priority = 2;
    type.MinFDelta = -2;
    type.MaxFDelta = 2;
    type.VShift = 10;
    AudioLevelInit(&type.Volume, AUDIO_LEVEL_MAX);
    enum class Kind { Effect, PositionalVoice, Response };
    auto request = [&](int adjustment, const char* trace, Kind kind = Kind::Effect) {
        buffer.count = 0;
        buffer.trace[0] = 0;
        auto* event = AudioEventCreate(&type);
        Require(event, "create event");
        event->adjustPriority = adjustment;
        if (kind != Kind::Effect) UnitVoice::Mark(event, kind == Kind::Response);
        AudioEventSetVolume(event, AUDIO_LEVEL_MAX);
        AudioServiceAllEvents();
        Require(!AudioEventCost::current && !std::strcmp(buffer.trace, trace), "DS call order and capture lifetime");
        if (*trace) {
            expected(-2, 2);
            expected(0, 10);
            expected(0, 2); // availability probe consumes a draw too
            Require(buffer.pcm[0] == 1 + expected(0, 2), "selected sample reaches prefill");
        }
        Require(expected.Diagnostic_State_Hash() == NonCriticalRandomNumber.Diagnostic_State_Hash(),
            "priority rejection and starts preserve RNG order");
        ++FrameCost::frame;
    };
    openDelay = hz.QuadPart / 1000;
    readDelay = hz.QuadPart / 500;
    request(0, "SGGLUVAFP");
    openDelay = readDelay = 0;
    Require(hintedId == -1, "multi-variant event does not predict a random sample");
    Require(type.maxVol == NUM_BUCKETS_VOL - 1, "full volume stays in the final bucket");
    request(-1, "");
    Require(AudioEventsCount == 1, "lower priority rejected");
    buffer.failPlay = true;
    request(0, "TSGGLUVAFP");
    Require(!AudioEventsCount && !channel->Data && !(channel->Control.Status & mAUDIO_CTRL_BUSY),
        "equal priority preemption and failed Play release the channel");
    FrameCost::active = false;
    buffer.failPlay = false;
    request(0, "SGGLUVAFP");
    if (capture) {
        AudioEventCost::Flush();
        AudioEventCost::Flush();
        FrameCost::active = true;
        for (unsigned i = 0; i < 130; ++i) request(0, "TSGGLUVAFP");
        FrameCost::active = false;
    }
    // Saturate the single channel with one shared sample definition. Only
    // the specific voice event bypasses compression, including after reuse.
    Require(channel->CompAttribs != nullptr, "effects use compression");
    request(0, "TSGGLUVAFP", Kind::PositionalVoice);
    Require(!channel->CompAttribs && channel->Control.Priority == 2, "positional voice gain");
    request(0, "TSGGLUVAFP");
    Require(channel->CompAttribs != nullptr, "effect restores compression");
    BattleAudio::compressEffects = false;
    request(0, "TSGGLUVAFP");
    Require(!channel->CompAttribs && channel->SfxAttribs && channel->Control.Priority == 2,
        "uncompressed effect retains its own controls and priority");
    BattleAudio::compressEffects = true;
    request(0, "TSGGLUVAFP", Kind::Response);
    auto* response = channel->Data;
    Require(response && !channel->CompAttribs && channel->Control.Priority > 4, "protected response");
    request(2, "");
    Require(channel->Data == response && type.Priority == 2, "critical effect cannot steal response");
    type.NumSamples = 1;
    Require(AudioEventCreate(&type) && hintedId == -1, "already cached sample needs no hint");
    type.SampleIndex[0] = 0;
    Require(AudioEventCreate(&type) && hintedId == 0, "single cold sample can request a read-ahead hint");
    hintedId = -1;
    AudioEventCloseDown();
    Require(!AudioEventsCount && !channel->Data, "shutdown after retry");
    AudioDeviceDestroyAllChannels(&device, AUDIO_CHANNEL_TYPE_ALL);
    DeleteCriticalSection(&thread_access);
    const auto closed = drainCalls;
    Require(!AudioIDXData::Instance && (!capture || closed), "bank detached after final report");
    AudioEventCloseDown();
    AudioEventCost::Flush();
    Require(!AudioEventSetUp(nullptr, &bank), "partial setup fails without device");
    AudioEventCloseDown();
    AudioEventCloseDown();
    AudioEventCost::Flush();
    Require(!AudioIDXData::Instance && drainCalls == closed, "repeated shutdown or failed setup never drains a stale bank");
}

void CheckReport()
{
    wchar_t file[MAX_PATH];
    Require(GetTempFileNameW(L".", L"wpa", 0, file), "reserve test report");
    wchar_t alternate[MAX_PATH + 16], stats[MAX_PATH + 16];
    swprintf_s(alternate, L"%ls.v2.csv", file);
    swprintf_s(stats, L"%ls.prefetch.csv", file);
    Require(GetFileAttributesW(alternate) == INVALID_FILE_ATTRIBUTES &&
        GetFileAttributesW(stats) == INVALID_FILE_ATTRIBUTES, "reserve redirected reports");
    FILE* legacy = _wfopen(file, L"w");
    Require(legacy && std::fputs("pid,match,frame\n", legacy) >= 0 && !std::fclose(legacy), "seed old schema");
    CheckEvents(false, file);
    CheckEvents(true, file);
    char row[512];
    legacy = _wfopen(file, L"r");
    Require(legacy && std::fgets(row, sizeof(row), legacy) && !std::strcmp(row, "pid,match,frame\n")
        && !std::fgets(row, sizeof(row), legacy), "legacy report left unchanged");
    std::fclose(legacy);
    FILE* report = _wfopen(alternate, L"r");
    Require(report && std::fgets(row, sizeof(row), report) && std::strstr(row, "play_us,sample_open_us,sample_cache_us,sample_read_us"), "report header");
    for (unsigned rowIndex = 0; rowIndex < 130; ++rowIndex) {
        // Two explicit flush rows followed by the last 128 of 130 services.
        const unsigned frame = rowIndex < 2 ? 100 + rowIndex * 2 : 104 + rowIndex;
        Require(std::fgets(row, sizeof(row), report), "slow service row");
        unsigned fields[23]{};
        char* field = row;
        for (auto& value : fields) {
            char* end;
            value = std::strtoul(field, &end, 10);
            Require(end != field, "numeric report field");
            field = end + 1;
        }
        Require(fields[1] == 3 && fields[2] == frame && fields[3] == 1 && fields[4] >= 4
            && fields[5] == 1 && !fields[6] && fields[7] == 1 && fields[8] == 512
            && fields[9] >= fields[19] && fields[19] >= 3999, "measured Play delay and channel counters");
        if (!rowIndex)
            // AUDIO_EVENT_CTRL_ALL opens and reads all three variants.
            Require(fields[20] >= 2999 && fields[20] < 3100 && fields[21] < 100 &&
                fields[22] >= 5999 && fields[22] < 6100, "sample open and read delays measured separately");
    }
    Require(!std::fgets(row, sizeof(row), report), "disabled and fast calls excluded");
    std::fclose(report);
    report = _wfopen(stats, L"r");
    Require(report && std::fgets(row, sizeof(row), report) && !std::strcmp(row, "pid,submitted,completed,bytes\n"),
        "prefetch report header");
    // The two explicit flushes and shutdown must all report the stub counters,
    // even if no slow service rows were pending.
    for (int i = 0; i < 3; ++i)
        Require(std::fgets(row, sizeof(row), report) && std::strstr(row, ",2,1,4\n"), "cumulative prefetch counts reported");
    Require(!std::fgets(row, sizeof(row), report), "no report after shutdown or failed setup");
    std::fclose(report);
    Require(DeleteFileW(file) && DeleteFileW(alternate) && DeleteFileW(stats), "release fixture reports");
}

// Independent scalar oracle: truncate each term before summing, then saturate.
short Reference(int code, IMA_DATA& state)
{
    constexpr int changes[] = {-1, -1, -1, -1, 2, 4, 6, 8};
    int step = imaStepSizeTable[state.index];
    int delta = step / 8;
    if (code & 1) delta += step / 4;
    if (code & 2) delta += step / 2;
    if (code & 4) delta += step;
    int sample = state.previousValue + (code >= 8 ? -delta : delta);
    state.previousValue = sample > 32767 ? 32767 : sample < -32768 ? -32768 : sample;
    int index = state.index + changes[code % 8];
    state.index = index > 88 ? 88 : index < 0 ? 0 : index;
    return static_cast<short>(state.previousValue);
}

void CheckCodes()
{
    constexpr int starts[] = {-32768, -32767, -12345, -1, 0, 1, 12345, 32766, 32767};
    for (int index = 0; index < 89; ++index) {
        for (unsigned char code = 0; code < 16; ++code) {
            for (int start : starts) {
                IMA_DATA actual{start, index}, expected = actual;
                Require(ImaAdpcmDecode(code, &actual) == Reference(code, expected)
                        && actual.previousValue == expected.previousValue && actual.index == expected.index,
                    "nibble, predictor and next index");
            }
        }
    }
}

struct Block {
    AUD_DRV_CHAN driver{};
    unsigned char input[512]{};
    short output[1024]{};

    explicit Block(int channels)
    {
        auto& transfer = driver.transfer_data;
        transfer.in = input;
        transfer.in_bytes = 256 * channels;
        transfer.out = reinterpret_cast<unsigned char*>(output);
        transfer.channels = channels;
        input[0] = 0x01;
        input[1] = 0x80;
        input[2] = 88;
        if (channels == 2) {
            input[4] = 0xff;
            input[5] = 0x7f;
        }
        unsigned seed = 382;
        for (int i = 4 * channels; i < transfer.in_bytes; ++i) {
            seed = 1664525 * seed + 1013904223;
            input[i] = static_cast<unsigned char>(seed >> 24);
        }
    }

    void Check()
    {
        auto& transfer = driver.transfer_data;
        const int channels = transfer.channels;
        --transfer.in_bytes;
        Require(!IMA_decode_block(&driver), "incomplete final group");
        ++transfer.in_bytes;
        input[2] = 89;
        Require(!IMA_decode_block(&driver), "bad step index");
        input[2] = 88;
        input[3] = 1;
        Require(!IMA_decode_block(&driver), "reserved field");
        input[3] = 0;
        Require(IMA_decode_block(&driver) && transfer.out_bytes == 505 * channels * 2, "block reset and size");
        IMA_DATA states[] = {{-32767, 88}, {32767, 0}};
        for (int ch = 0; ch < channels; ++ch) {
            Require(output[ch] == states[ch].previousValue, "initial predictor");
            for (int sample = 0; sample < 504; ++sample) {
                const int offset = 4 * channels * (1 + sample / 8) + 4 * ch + sample % 8 / 2;
                const int code = (input[offset] >> (4 * (sample % 2))) & 15;
                Require(output[(sample + 1) * channels + ch] == Reference(code, states[ch]),
                    "interleaved PCM output");
            }
            Require(transfer.ima[ch].index == states[ch].index
                    && transfer.ima[ch].previousValue == states[ch].previousValue, "end of block state");
        }
    }
};

// A warm start resets the transfer cursor, but reuses both scratch buffers.
// Feed 48 different blocks and stop partway through the last decoded block.
void CheckPrefill(int channels, bool measure)
{
    Block block(channels);
    AudioFormat format{};
    format.Channels = channels;
    format.Compression = AUDIO_COMPRESS_IMA_ADPCM;
    format.BlockSize = block.driver.transfer_data.in_bytes;
    AudioSample sample{};
    AudioChannel channel{};
    sample.Format = &format;
    channel.sample = &sample;
    auto& driver = block.driver;
    driver.chan = &channel;
    auto& data = driver.transfer_data;
    data.in_size = sizeof(block.input);
    unsigned char scratch[(512 + 32) * 4]{};
    data.out = scratch;
    data.out_size = sizeof(scratch);
    unsigned char source[48 * 512], pcm[48 * 2020];
    const int srcSize = 48 * format.BlockSize;
    const int outputSize = 48 * 1010 * channels;
    for (int i = 0; i < srcSize; ++i) {
        const int offset = i % format.BlockSize;
        source[i] = block.input[offset];
        if (offset >= 4 * channels) source[i] ^= static_cast<unsigned char>(i / format.BlockSize * 37);
    }
    const int prefillBytes = channels == 1 ? 45056 : 86016;
    auto run = [&] {
        AUD_new_buffer_src(&driver);
        int read = srcSize, written = prefillBytes;
        Require(driver.transfer(&driver, pcm, &written, source, &read) && written == prefillBytes
            && data.pending && data.out_bytes_left > 0, "partial block held across prefill");
        return read;
    };
    const int consumed = run();
    int read = srcSize - consumed, written = outputSize - prefillBytes;
    Require(driver.transfer(&driver, pcm + prefillBytes, &written, source + consumed, &read)
            && read + consumed == srcSize && written + prefillBytes == outputSize, "resume after prefill");
    for (int i = 0; i < 48; ++i) {
        Block expected(channels);
        std::memcpy(expected.input, source + i * format.BlockSize, format.BlockSize);
        expected.Check();
        Require(!std::memcmp(expected.output, pcm + i * 1010 * channels, 1010 * channels),
            "continued PCM matches scalar oracle");
    }
    if (!measure) return;
    LARGE_INTEGER frequency, start, end;
    QueryPerformanceFrequency(&frequency);
    constexpr int iterations = 256;
    QueryPerformanceCounter(&start);
    for (int i = 0; i < iterations; ++i) run();
    QueryPerformanceCounter(&end);
    std::printf("%d channels, %d bytes, %.3f us/prefill\n", channels, prefillBytes,
        (end.QuadPart - start.QuadPart) * 1e6 / frequency.QuadPart / iterations);
}
}

int main(int argc, char** argv)
{
    if (argc != 1 && (argc != 2 || std::strcmp(argv[1], "--bench"))) {
        std::fputs("usage: yr_audio_event_check [--bench]\n", stderr);
        return 2;
    }
    CheckReadAhead();
    CheckWarmup();
    CheckLockRecovery();
    CheckReport();
    CheckCodes();
    Block(1).Check();
    Block(2).Check();
    const bool measure = argc == 2;
    CheckSampleReads(measure);
    CheckPrefill(1, measure);
    CheckPrefill(2, measure);
    std::puts("Audio event, driver timing and decoder checks passed.");
}
